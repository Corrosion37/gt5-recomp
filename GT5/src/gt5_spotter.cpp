// [spotter] A spotter: "car left", "car right", "three wide" and "clear", spoken or beeped, from the radar's data
// (gt5_telemetry.cpp: where the race's other cars are around the player's).
//
// GT5_SPOTTER          ""     = off (as always)
//                      voice  = spoken by a Windows voice (Settings > Time & language > Speech; the PC's own voices, read
//                               at run time: no sound files). Linux: beeps.
//                      beep   = short beeps: two high ones on the side the car is on, one low one for clear
// GT5_SPOTTER_VOLUME   0-100, unset = 50: its own volume (the game's volume doesn't change it)
//
// A car is beside the player's when the two overlap lengthwise (less than 5 m between their middles along the car) and
// it is at most about one lane over (0.8 to 4.2 m between the middles across); it stays beside until it is 6 m ahead
// or behind or 5 m across. Cars on both sides at once: "three wide". "Clear" when nothing has been beside for 0.6 s,
// and only after a car was called. Between two calls at least 0.7 s: a quick change says only the newest. Nothing
// while the race isn't running (the radar's data is stale: paused, a menu, a replay without the player's car) or its display
// isn't there (the menus before and after a race, where the player's car drives by itself).
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "winmm.lib")
#else
#include <SDL2/SDL.h>
extern "C" void gt5_sdl_init_lock(void);
extern "C" void gt5_sdl_init_unlock(void);
#endif

#include "gt5_telemetry.h"

extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_setting_int(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
extern "C" int gt5_race_shown(void);                // gt5_autopilot.cpp
extern "C" int rsx_replay_on(void);                 // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
extern "C" void gt5_telemetry_refresh_wants(void);   // gt5_telemetry.cpp: read the radar's data when anything wants it

namespace {

enum { OFF = 0, VOICE = 1, BEEP = 2 };
enum Call { C_NONE = -1, C_CLEAR = 0, C_LEFT = 1, C_RIGHT = 2, C_BOTH = 3 };
const char* const k_words[4] = { "Clear", "Car left", "Car right", "Three wide" };

std::atomic<int> s_mode{OFF};
std::atomic<int> s_volume{50};
std::atomic<bool> s_started{false};
std::atomic<int> s_try{-1};          // the menu's "Try it": a call to make now (the spotter's thread makes every call)

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// ---- beeps: one short sound per call, made here (22050 Hz, 16-bit stereo) -------------------------------------------

const int kRate = 22050;

// A tone of hz for ms on the left and/or right channel, with soft ends, at vol (0..1), then gap ms of silence.
void tone(std::vector<int16_t>& pcm, float hz, int ms, bool left, bool right, float vol, int gap)
{
    const int n = kRate * ms / 1000, edge = kRate * 6 / 1000;
    for (int i = 0; i < n; i++) {
        float e = 1.0f;
        if (i < edge) e = (float)i / (float)edge;
        if (n - i < edge) e = (float)(n - i) / (float)edge;
        const float v = sinf(6.2831853f * hz * (float)i / (float)kRate) * e * vol * 12000.0f;
        pcm.push_back(left ? (int16_t)v : 0);
        pcm.push_back(right ? (int16_t)v : 0);
    }
    for (int i = 0; i < kRate * gap / 1000; i++) { pcm.push_back(0); pcm.push_back(0); }
}

void make_beep(Call c, float vol, std::vector<int16_t>& pcm)
{
    pcm.clear();
    if (c == C_CLEAR) { tone(pcm, 520.0f, 140, true, true, vol, 0); return; }
    const bool l = c == C_LEFT || c == C_BOTH, r = c == C_RIGHT || c == C_BOTH;
    tone(pcm, 980.0f, 70, l, r, vol, 50);
    tone(pcm, 980.0f, 70, l, r, vol, 0);
}

#ifdef _WIN32
// PlaySound plays a whole WAV file kept in memory, by itself (SND_ASYNC): the buffer stays until the next one.
std::vector<uint8_t> s_wav[2];
int s_wav_at;

void play_beep(Call c, int volume)
{
    std::vector<int16_t> pcm;
    make_beep(c, (float)volume / 100.0f, pcm);
    const uint32_t data = (uint32_t)(pcm.size() * 2);
    std::vector<uint8_t>& w = s_wav[s_wav_at ^= 1];
    w.resize(44 + data);
    auto put32 = [&](size_t at, uint32_t v) { memcpy(&w[at], &v, 4); };
    auto put16 = [&](size_t at, uint16_t v) { memcpy(&w[at], &v, 2); };
    memcpy(&w[0], "RIFF", 4); put32(4, 36 + data); memcpy(&w[8], "WAVEfmt ", 8);
    put32(16, 16); put16(20, 1); put16(22, 2); put32(24, kRate); put32(28, kRate * 4); put16(32, 4); put16(34, 16);
    memcpy(&w[36], "data", 4); put32(40, data);
    memcpy(&w[44], pcm.data(), data);
    PlaySoundW((LPCWSTR)w.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// The Windows voice (SAPI's SpVoice), made on the spotter's thread. The class and interface ids, written here so that
// nothing else needs linking.
const CLSID kSpVoice = { 0x96749377, 0x3391, 0x11D2, { 0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96 } };
const IID kISpVoice = { 0x6C44DF74, 0x72B9, 0x4992, { 0xA1, 0xEC, 0xEF, 0x99, 0x6E, 0x04, 0x22, 0xD4 } };
const CLSID kSpTokenCategory = { 0xA910187F, 0x0C7A, 0x45AC, { 0x92, 0xCC, 0x59, 0xED, 0xAF, 0xB7, 0x7B, 0x53 } };
const IID kISpTokenCategory = { 0x2D3D3845, 0x39AF, 0x4850, { 0xBB, 0xF9, 0x40, 0xB4, 0x97, 0x80, 0x01, 0x1D } };
ISpVoice* s_voice;
bool s_voice_tried;

bool voice_ready()
{
    if (s_voice_tried) return s_voice != nullptr;
    s_voice_tried = true;
    const HRESULT ci = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HRESULT hr = CoCreateInstance(kSpVoice, nullptr, CLSCTX_ALL, kISpVoice, (void**)&s_voice);
    if (FAILED(hr) || !s_voice) {
        s_voice = nullptr;
        fprintf(stderr, "[spotter] no Windows voice could be started (0x%08lX%s): beeps instead\n", (unsigned long)hr,
                FAILED(ci) ? ", COM" : "");
        return false;
    }
    // The calls are English words: an English voice when the PC has one (US, then British), else its default one.
    const char* which = "the PC's default Windows voice (no English one is installed)";
    ISpObjectTokenCategory* cat = nullptr;
    if (SUCCEEDED(CoCreateInstance(kSpTokenCategory, nullptr, CLSCTX_ALL, kISpTokenCategory, (void**)&cat)) && cat) {
        if (SUCCEEDED(cat->SetId(SPCAT_VOICES, FALSE))) {
            for (const wchar_t* lang : { L"Language=409", L"Language=809" }) {
                IEnumSpObjectTokens* list = nullptr;
                ISpObjectToken* tok = nullptr;
                if (SUCCEEDED(cat->EnumTokens(lang, nullptr, &list)) && list) {
                    if (list->Next(1, &tok, nullptr) == S_OK && tok) {
                        if (SUCCEEDED(s_voice->SetVoice(tok))) which = "an English Windows voice";
                        tok->Release();
                    }
                    list->Release();
                }
                if (strcmp(which, "an English Windows voice") == 0) break;
            }
        }
        cat->Release();
    }
    fprintf(stderr, "[spotter] speaking with %s\n", which);
    return true;
}

void say(Call c, int volume)
{
    if (!voice_ready()) { play_beep(c, volume); return; }
    s_voice->SetVolume((USHORT)(volume < 0 ? 0 : volume > 100 ? 100 : volume));
    wchar_t w[32];
    MultiByteToWideChar(CP_UTF8, 0, k_words[c], -1, w, 32);
    s_voice->Speak(w, SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr);
}
#else
SDL_AudioDeviceID s_dev;
bool s_dev_tried;

void play_beep(Call c, int volume)
{
    if (!s_dev_tried) {
        s_dev_tried = true;
        gt5_sdl_init_lock();
        const bool ok = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;
        gt5_sdl_init_unlock();
        SDL_AudioSpec want, have;
        memset(&want, 0, sizeof want);
        want.freq = kRate; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
        if (ok) s_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!s_dev) fprintf(stderr, "[spotter] no sound device for the beeps: %s\n", SDL_GetError());
        else SDL_PauseAudioDevice(s_dev, 0);
    }
    if (!s_dev) return;
    std::vector<int16_t> pcm;
    make_beep(c, (float)volume / 100.0f, pcm);
    SDL_ClearQueuedAudio(s_dev);
    SDL_QueueAudio(s_dev, pcm.data(), (Uint32)(pcm.size() * 2));
}

void say(Call c, int volume) { play_beep(c, volume); }   // Linux: beeps (no voices to read at run time here)
#endif

void announce(Call c)
{
    const int vol = s_volume.load();
    if (vol <= 0) return;
    if (s_mode.load() == VOICE) say(c, vol);
    else play_beep(c, vol);
}

// ---- who is beside -----------------------------------------------------------------------------------------------

struct Side {
    bool left = false, right = false;
};

Side beside(const Gt5Radar& rd, const Side& was)
{
    Side s;
    for (int i = 0; i < rd.count; i++) {
        const Gt5RadarCar& o = rd.car[i];
        const bool l = o.right < 0.0f;
        const bool held = l ? was.left : was.right;   // already called: it stays until it is clearly gone
        const float along = held ? 6.0f : 5.0f, across = held ? 5.0f : 4.2f;
        if (fabsf(o.ahead) < along && fabsf(o.right) > 0.8f && fabsf(o.right) < across) (l ? s.left : s.right) = true;
    }
    return s;
}

void loop()
{
    Side side;
    Call said = C_NONE;          // the last call made (C_NONE: none since the race went on)
    double said_at = 0.0, clear_since = 0.0;
    for (;;) {
        const int mode = s_mode.load();
        if (mode == OFF) {
            said = C_NONE;
            side = Side();
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const int tried = s_try.exchange(-1);
        if (tried >= 0) announce((Call)tried);
        Gt5Radar rd;
        if (!gt5_radar_read(&rd, 12.0f) || !gt5_race_shown() || rsx_replay_on() == 1) {   // not driving now, or by itself behind a menu or before the start, or a replay: start again quietly
            said = C_NONE;
            side = Side();
            continue;
        }
        side = beside(rd, side);
        const Call now = side.left && side.right ? C_BOTH : side.left ? C_LEFT : side.right ? C_RIGHT : C_CLEAR;
        const double t = now_s();
        if (now != C_CLEAR) clear_since = 0.0;
        else if (clear_since == 0.0) clear_since = t;
        Call want = C_NONE;
        if (now != C_CLEAR && now != said) want = now;
        else if (now == C_CLEAR && said != C_NONE && said != C_CLEAR && t - clear_since >= 0.6) want = C_CLEAR;
        if (want == C_NONE || t - said_at < 0.7) continue;
        announce(want);
        said = want;
        said_at = t;
    }
}

void refresh()
{
    char v[16];
    gt5_setting_str("GT5_SPOTTER", v, sizeof v);
    const int mode = !strcmp(v, "voice") ? VOICE : !strcmp(v, "beep") || !strcmp(v, "1") ? BEEP : OFF;
    int vol = gt5_setting_int("GT5_SPOTTER_VOLUME", 50);
    s_volume.store(vol < 0 ? 0 : vol > 100 ? 100 : vol);
    const int was = s_mode.exchange(mode);
    if (mode != OFF && !gt5_radar_found()) {
        static bool said;
        if (!said) fprintf(stderr, "[spotter] GT5_SPOTTER is set, but the cars' positions can't be read in this executable:"
                                   " no spotter\n");
        said = true;
        s_mode.store(OFF);
        return;
    }
    if (mode != OFF && !s_started.exchange(true)) std::thread(loop).detach();
    if (was != mode)
        fprintf(stderr, "[spotter] %s\n", mode == VOICE ? "on, spoken" : mode == BEEP ? "on, beeps" : "off");
    gt5_telemetry_refresh_wants();
}

void changed(const char*, const char*, const char*, void*) { refresh(); }

}  // namespace

// For gt5_telemetry.cpp: the radar's data is wanted while the spotter is on.
extern "C" int gt5_spotter_wanted(void) { return s_mode.load() != OFF ? 1 : 0; }

// Once, when the game is loaded (gt5_telemetry_start, after the radar was looked for).
extern "C" void gt5_spotter_start(void)
{
    refresh();
    gt5_settings_on_change("GT5_SPOTTER", changed, nullptr);
    gt5_settings_on_change("GT5_SPOTTER_VOLUME", changed, nullptr);
}

// The in-game menu's "Try it": one call now, whatever is beside (not while the spotter is off).
extern "C" void gt5_spotter_try(int which)
{
    if (s_mode.load() == OFF || which < 0 || which > 3) return;
    s_try.store(which);
}
