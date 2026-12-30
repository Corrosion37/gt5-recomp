// [spotter] A spotter: a car on the left, on the right, on both sides, and clear again, from the radar's data
// (gt5_telemetry.cpp: where the race's other cars are around the player's).
//
// GT5_SPOTTER          ""     = off (as always)
//                      light  = a light at the edge of the picture on the side the car is on (menu/gt5_spotter_ui.h): no sound
//                      beep   = soft notes: two going up on the side the car is on, two going down for clear
//                      voice  = "car left", "car right", "three wide", "clear", spoken by a Windows voice (Settings > Time &
//                               language > Speech; the PC's own voices, read at run time: no sound files). Linux: notes.
// GT5_SPOTTER_VOLUME   0-100, unset = 40: its own volume (the game's volume doesn't change it)
// GT5_VOICE            which of the PC's voices speaks, by its name; unset = the first one for the language
//
// The voice sounds as over a team's radio: Windows speaks into memory, what comes out is narrowed to a radio's band, evened
// out in loudness and played with a soft click before and after (radio()), "car left" more from the left.
//
// A car is beside the player's when the two overlap lengthwise (less than 5 m between their middles along the car) and
// it is at most about one lane over (0.8 to 4.2 m between the middles across); it stays beside until it is 6 m ahead
// or behind or 5 m across. Cars on both sides at once: "three wide". "Clear" when nothing has been beside for 0.6 s,
// and only after a car was called. Between two calls at least 0.7 s: a quick change says only the newest. Nothing
// while the race isn't running (the radar's data is stale: paused, a menu, a replay without the player's car) or its display
// isn't there (the menus before and after a race, where the player's car drives by itself).
//
// [engineer] The race engineer speaks with the same voice, so the two never talk at once: GT5_ENGINEER (important, talkative), what
// it says and when is in gt5_engineer.h. A call of the spotter's cuts a sentence off; it is said again if it mattered. With it on,
// both speak the menus' language when Windows has a voice for it (the PC's own voices, those of the Settings app too), else
// English. GT5_ENGINEER_VOICE: unset = its sentences are read, on a card at the right of the picture (menu/gt5_spotter_ui.h), without
// a sound; "voice" = heard; "both". No voice on this PC, and Linux: read.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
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

#include "gt5_engineer.h"
#include "gt5_telemetry.h"

extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_setting_int(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
extern "C" int gt5_race_shown(void);                // gt5_autopilot.cpp
extern "C" int rsx_replay_on(void);                 // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
extern "C" int gt5_race_view_found(void);           // gt5_telemetry.cpp: [engineer] laps, places and tyres can be read here
extern "C" void gt5_telemetry_refresh_wants(void);   // gt5_telemetry.cpp: read the radar's data when anything wants it

namespace {

enum { OFF = 0, VOICE = 1, BEEP = 2, LIGHT = 3 };
enum { SHOWN = 1, HEARD = 2 };        // [engineer] how its sentences come
enum Call { C_NONE = -1, C_CLEAR = 0, C_LEFT = 1, C_RIGHT = 2, C_BOTH = 3 };

std::atomic<int> s_mode{OFF};
std::atomic<int> s_volume{40};
std::atomic<int> s_out{SHOWN};
std::atomic<int> s_light[2];          // [light] a car on the left, on the right: 0 none .. 1000 about to touch
std::atomic<int> s_level{gt5eng::OFF};   // [engineer]
std::atomic<int> s_lang{0};              // [engineer] the menus' language, a column of its words
std::atomic<bool> s_started{false};
std::atomic<int> s_try{-1};          // a call to make now: a setting was changed (the spotter's thread makes every call)

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// ---- the notes: one short sound per call, made here (22050 Hz, 16-bit stereo) ------------------------------------------

const int kRate = 22050;

// A soft wooden note at `at` ms: a sine that dies away, with a little of its fourth harmonic at the start. l, r: how much of it on
// each side; vol 0..1.
void note(std::vector<int16_t>& pcm, float hz, int at, float l, float r, float vol)
{
    const size_t from = (size_t)(kRate * at / 1000), n = (size_t)(kRate * 260 / 1000);
    if (pcm.size() < 2 * (from + n)) pcm.resize(2 * (from + n), 0);
    for (size_t i = 0; i < n; i++) {
        const float t = (float)i / (float)kRate, in = t < 0.004f ? t / 0.004f : 1.0f, out = t > 0.22f ? (0.26f - t) / 0.04f : 1.0f;
        const float v = in * out * vol * 11000.0f * (sinf(6.2831853f * hz * t) * expf(-t / 0.075f) + 0.16f * sinf(6.2831853f * 4.0f * hz * t) * expf(-t / 0.018f));
        for (int k = 0; k < 2; k++) {
            const float x = (float)pcm[2 * (from + i) + k] + v * (k ? r : l);
            pcm[2 * (from + i) + k] = (int16_t)(x > 32000.0f ? 32000.0f : x < -32000.0f ? -32000.0f : x);
        }
    }
}

// PS3_MUTE=1 (a test nobody should hear: cellAudio.c) silences the voice and the beeps too; what would be said goes to the log.
bool muted() { static const bool m = getenv("PS3_MUTE") != nullptr; return m; }

void make_beep(Call c, float vol, std::vector<int16_t>& pcm)
{
    pcm.clear();
    const bool up = c != C_CLEAR;
    const float l = c == C_RIGHT ? 0.12f : up ? 1.0f : 0.6f, r = c == C_LEFT ? 0.12f : up ? 1.0f : 0.6f;
    note(pcm, up ? 440.0f : 587.3f, 0, l, r, vol);
    note(pcm, up ? 587.3f : 440.0f, 95, l, r, vol);
}

#ifdef _WIN32
// PlaySound plays a whole WAV file kept in memory, by itself (SND_ASYNC): the buffer stays until the next one.
std::vector<uint8_t> s_wav[2];
int s_wav_at;

void play_pcm(const std::vector<int16_t>& pcm)
{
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

void play_beep(Call c, int volume)
{
    if (muted()) return;
    std::vector<int16_t> pcm;
    make_beep(c, (float)volume / 100.0f, pcm);
    play_pcm(pcm);
}

// The Windows voice (SAPI's SpVoice), made on the spotter's thread. The class and interface ids, written here so that
// nothing else needs linking.
const CLSID kSpVoice = { 0x96749377, 0x3391, 0x11D2, { 0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96 } };
const IID kISpVoice = { 0x6C44DF74, 0x72B9, 0x4992, { 0xA1, 0xEC, 0xEF, 0x99, 0x6E, 0x04, 0x22, 0xD4 } };
const CLSID kSpTokenCategory = { 0xA910187F, 0x0C7A, 0x45AC, { 0x92, 0xCC, 0x59, 0xED, 0xAF, 0xB7, 0x7B, 0x53 } };
const IID kISpTokenCategory = { 0x2D3D3845, 0x39AF, 0x4850, { 0xBB, 0xF9, 0x40, 0xB4, 0x97, 0x80, 0x01, 0x1D } };
ISpVoice* s_voice;
bool s_voice_tried;
int s_voice_for = -1, s_voice_lang;   // the language asked for last, and the one it speaks (a column of gt5_engineer.h's words)
unsigned s_voice_gen;                 // GT5_VOICE as it was then
std::atomic<unsigned> s_voice_want{0};   // counts its changes
double s_speaks_until;                // what plays now ends then

// A voice for one of the languages ("Language=" names them in hex): the one called `name` if there is one, else the first. The
// voices the Settings app installs first (they sound better, and this interface takes them too), then the older ones.
bool pick_voice(const wchar_t* const* langs, const wchar_t* name)
{
    static const wchar_t* const lists[2] = { L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices", SPCAT_VOICES };
    bool got = false;
    for (int turn = name && *name ? 0 : 1; turn < 2 && !got; turn++)
        for (int k = 0; k < 2 && !got; k++) {
            ISpObjectTokenCategory* cat = nullptr;
            if (FAILED(CoCreateInstance(kSpTokenCategory, nullptr, CLSCTX_ALL, kISpTokenCategory, (void**)&cat)) || !cat) return false;
            if (SUCCEEDED(cat->SetId(lists[k], FALSE)))
                for (int i = 0; langs[i] && !got; i++) {
                    IEnumSpObjectTokens* list = nullptr;
                    ISpObjectToken* tok = nullptr;
                    if (SUCCEEDED(cat->EnumTokens(langs[i], nullptr, &list)) && list) {
                        while (!got && list->Next(1, &tok, nullptr) == S_OK && tok) {
                            bool this_one = turn == 1;
                            LPWSTR called = nullptr;
                            if (!this_one && SUCCEEDED(tok->GetStringValue(nullptr, &called)) && called) {
                                this_one = wcsstr(called, name) != nullptr;
                                CoTaskMemFree(called);
                            }
                            got = this_one && SUCCEEDED(s_voice->SetVoice(tok));
                            tok->Release();
                            tok = nullptr;
                        }
                        list->Release();
                    }
                }
            cat->Release();
        }
    return got;
}

bool voice_ready(int lang)
{
    if (!s_voice_tried) {
        s_voice_tried = true;
        const HRESULT ci = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        HRESULT hr = CoCreateInstance(kSpVoice, nullptr, CLSCTX_ALL, kISpVoice, (void**)&s_voice);
        if (FAILED(hr) || !s_voice) {
            s_voice = nullptr;
            fprintf(stderr, "[spotter] no Windows voice could be started (0x%08lX%s): notes instead\n", (unsigned long)hr,
                    FAILED(ci) ? ", COM" : "");
        }
    }
    if (!s_voice) return false;
    const unsigned gen = s_voice_want.load();
    if (lang == s_voice_for && gen == s_voice_gen) return true;
    s_voice_for = lang;
    s_voice_gen = gen;
    char own[128] = "";
    wchar_t name_w[128] = L"";
    gt5_setting_str("GT5_VOICE", own, sizeof own);
    MultiByteToWideChar(CP_UTF8, 0, own, -1, name_w, 128);
    static const wchar_t* const k[gt5eng::LANGS][5] = {
        { L"Language=409", L"Language=809", L"Language=C09", L"Language=1009", nullptr }, { L"Language=804", nullptr },
        { L"Language=C0A", L"Language=40A", L"Language=80A", nullptr }, { L"Language=416", L"Language=816", nullptr },
        { L"Language=40C", L"Language=C0C", nullptr }, { L"Language=410", nullptr }, { L"Language=407", L"Language=C07", nullptr },
        { L"Language=419", nullptr },
    };
    static const char* const name[gt5eng::LANGS] = { "English", "Chinese", "Spanish", "Portuguese", "French", "Italian", "German", "Russian" };
    s_voice_lang = lang;
    if (pick_voice(k[lang], name_w)) { fprintf(stderr, "[spotter] speaking with %s %s Windows voice\n", lang == 0 || lang == 5 ? "an" : "a", name[lang]); return true; }
    s_voice_lang = 0;                  // the words are English then: an English voice, else the PC's default one
    const bool en = lang != 0 && pick_voice(k[0], name_w);
    fprintf(stderr, "[spotter] no %s Windows voice is installed: %s\n", name[lang], en ? "speaking English" : "speaking with the PC's default voice");
    return true;
}

// What the voice said, as over a radio: a band from 330 to 3200 Hz, the quiet parts brought up, all of it equally loud whatever voice
// it is, the set's soft click before and after. pan -1 .. 1: more from the left, from the right. In: 22050 Hz mono, out: stereo.
void radio(const std::vector<int16_t>& in, float vol, float pan, std::vector<int16_t>& out)
{
    struct Two {                                   // two poles (RBJ's formulas, Q 0.8)
        float b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        Two(float hz, bool high)
        {
            const float w = 6.2831853f * hz / (float)kRate, c = cosf(w), al = sinf(w) / 1.6f, a0 = 1.0f + al, k = high ? 1.0f + c : 1.0f - c;
            b0 = b2 = 0.5f * k / a0; b1 = (high ? -k : k) / a0; a1 = -2.0f * c / a0; a2 = (1.0f - al) / a0;
        }
        float run(float x) { const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
    } low(330.0f, true), low2(330.0f, true), top(3200.0f, false), top2(3200.0f, false);
    size_t from = 0, to = in.size();               // the voice's own silence before and after goes
    while (from < to && abs(in[from]) < 200) from++;
    while (to > from && abs(in[to - 1]) < 200) to--;
    const size_t edge = (size_t)kRate / 25, n = to - from;   // 40 ms of the set alone at each end
    std::vector<float> v(n + 2 * edge, 0.0f);
    float env = 0.0f;
    double sum = 0.0;
    for (size_t i = 0; i < v.size(); i++) {
        const float x = i >= edge && i < edge + n ? (float)in[from + i - edge] / 32768.0f : 0.0f;
        const float y = top2.run(top.run(low2.run(low.run(x))));
        const float m = fabsf(y);
        env += (m - env) * (m > env ? 0.02f : 0.0008f);
        v[i] = y / (0.05f + env);                  // evened out
        sum += (double)v[i] * v[i];
    }
    const float rms = n ? sqrtf((float)(sum / (double)n)) : 1.0f, gain = rms > 1e-6f ? 0.16f / rms : 0.0f;
    unsigned seed = 1;
    out.resize(2 * v.size());
    const float l = pan > 0.0f ? 1.0f - 0.7f * pan : 1.0f, r = pan < 0.0f ? 1.0f + 0.7f * pan : 1.0f;
    for (size_t i = 0; i < v.size(); i++) {
        seed = seed * 1664525u + 1013904223u;
        const float hiss = ((float)(seed >> 16) / 32768.0f - 1.0f);
        const float at_end = i < edge ? 1.0f - (float)i / (float)edge : i >= edge + n ? 1.0f - (float)(i - edge - n) / (float)edge : 0.0f;
        const float x = tanhf(1.3f * gain * v[i]) / 1.3f + hiss * (0.0025f + 0.03f * at_end * at_end);
        const float g = 32000.0f * vol * 1.1f * x;
        const auto put = [](float f) { return (int16_t)(f > 32000.0f ? 32000.0f : f < -32000.0f ? -32000.0f : f); };
        out[2 * i] = put(g * l);
        out[2 * i + 1] = put(g * r);
    }
}

// The PC's voice says it into memory. false: it can't.
const CLSID kSpStream = { 0x715D9C59, 0x4442, 0x11D2, { 0x96, 0x05, 0x00, 0xC0, 0x4F, 0x8E, 0xE6, 0x28 } };
const IID kISpStream = { 0x12E3CCA9, 0x7518, 0x44C5, { 0xA5, 0xE7, 0xBA, 0x5A, 0x79, 0xCB, 0x92, 0x9E } };
const GUID kWaveFormat = { 0xC31ADBAE, 0x527F, 0x4FF5, { 0xA2, 0x30, 0xF6, 0x2B, 0xB6, 0x1F, 0xF7, 0x0C } };
bool speak_into(const wchar_t* text, std::vector<int16_t>& pcm)
{
    IStream* mem = nullptr;
    ISpStream* to = nullptr;
    WAVEFORMATEX f = {};
    f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 1; f.nSamplesPerSec = kRate; f.wBitsPerSample = 16; f.nBlockAlign = 2; f.nAvgBytesPerSec = kRate * 2;
    bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &mem)) && SUCCEEDED(CoCreateInstance(kSpStream, nullptr, CLSCTX_ALL, kISpStream, (void**)&to)) &&
              SUCCEEDED(to->SetBaseStream(mem, kWaveFormat, &f)) && SUCCEEDED(s_voice->SetOutput(to, TRUE));
    if (ok) {
        s_voice->SetVolume(100);
        s_voice->SetRate(1);                       // a little quicker than it reads by itself
        ok = SUCCEEDED(s_voice->Speak(text, SPF_IS_NOT_XML, nullptr));
        s_voice->SetOutput(nullptr, TRUE);
    }
    if (ok) {
        STATSTG st = {};
        HGLOBAL h = nullptr;
        ok = SUCCEEDED(mem->Stat(&st, STATFLAG_NONAME)) && SUCCEEDED(GetHGlobalFromStream(mem, &h)) && st.cbSize.QuadPart > 0;
        const void* p = ok ? GlobalLock(h) : nullptr;
        if (p) { pcm.resize((size_t)(st.cbSize.QuadPart / 2)); memcpy(pcm.data(), p, pcm.size() * 2); GlobalUnlock(h); }
        ok = p != nullptr;
    }
    if (to) to->Release();
    if (mem) mem->Release();
    return ok;
}

bool speak(const char* text, int volume, float pan)
{
    if (muted()) { fprintf(stderr, "[spotter] muted: %s\n", text); return true; }
    wchar_t w[256];
    std::vector<int16_t> pcm, out;
    if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, w, 256) || !speak_into(w, pcm)) return false;
    radio(pcm, (float)(volume < 0 ? 0 : volume > 100 ? 100 : volume) / 100.0f, pan, out);
    play_pcm(out);
    s_speaks_until = now_s() + (double)out.size() / (2.0 * kRate);
    return true;
}

void say(Call c, int volume, int lang)
{
    if (!voice_ready(lang) || !speak(gt5eng::spotter_text(c, s_voice_lang), volume, c == C_LEFT ? -1.0f : c == C_RIGHT ? 1.0f : 0.0f)) play_beep(c, volume);
}

void voice_warm(int lang)
{
    std::vector<int16_t> pcm;
    if (voice_ready(lang)) speak_into(L"1", pcm);
}

// [engineer] A sentence. false: no voice here.
bool say_line(const gt5eng::Line& l, int volume, int lang) { return voice_ready(lang) && speak(gt5eng::text(l, s_voice_lang).c_str(), volume, 0.0f); }
bool speaking() { return now_s() < s_speaks_until; }
#else
SDL_AudioDeviceID s_dev;
bool s_dev_tried;

void play_beep(Call c, int volume)
{
    if (muted()) return;
    if (!s_dev_tried) {
        s_dev_tried = true;
        gt5_sdl_init_lock();
        const bool ok = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;
        gt5_sdl_init_unlock();
        SDL_AudioSpec want, have;
        memset(&want, 0, sizeof want);
        want.freq = kRate; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
        if (ok) s_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!s_dev) fprintf(stderr, "[spotter] no sound device for the notes: %s\n", SDL_GetError());
        else SDL_PauseAudioDevice(s_dev, 0);
    }
    if (!s_dev) return;
    std::vector<int16_t> pcm;
    make_beep(c, (float)volume / 100.0f, pcm);
    SDL_ClearQueuedAudio(s_dev);
    SDL_QueueAudio(s_dev, pcm.data(), (Uint32)(pcm.size() * 2));
}

void say(Call c, int volume, int) { play_beep(c, volume); }   // Linux: notes (no voices to read at run time here)
void voice_warm(int) {}
bool say_line(const gt5eng::Line&, int, int) { return false; }
bool speaking() { return false; }
#endif

void announce(Call c)
{
    const int vol = s_volume.load();
    if (vol <= 0 || s_mode.load() == LIGHT) return;
    if (s_mode.load() == VOICE) say(c, vol, s_level.load() != gt5eng::OFF ? s_lang.load() : 0);
    else play_beep(c, vol);
}

// ---- who is beside -----------------------------------------------------------------------------------------------

struct Side {
    bool left = false, right = false;
    int near_left = 0, near_right = 0;      // how close it is, 1 .. 1000
};

Side beside(const Gt5Radar& rd, const Side& was)
{
    Side s;
    for (int i = 0; i < rd.count; i++) {
        const Gt5RadarCar& o = rd.car[i];
        const bool l = o.right < 0.0f;
        const bool held = l ? was.left : was.right;   // already called: it stays until it is clearly gone
        const float along = held ? 6.0f : 5.0f, across = held ? 5.0f : 4.2f;
        if (fabsf(o.ahead) < along && fabsf(o.right) > 0.8f && fabsf(o.right) < across) {
            (l ? s.left : s.right) = true;
            const float gap = fabsf(o.right) - 1.9f;                       // metres between the two cars' sides
            const int n = gap <= 0.3f ? 1000 : gap >= 2.3f ? 350 : (int)(1000.0f - 325.0f * (gap - 0.3f));
            int& most = l ? s.near_left : s.near_right;
            if (n > most) most = n;
        }
    }
    return s;
}

// The spotter's part of one round. true: it has a car beside the player's, or has just spoken.
struct Spotter {
    Side side;
    Call said = C_NONE;          // the last call made (C_NONE: none since the race went on)
    double said_at = 0.0, clear_since = 0.0;
    bool spoke = false;          // in this round, with the voice: what it was saying is cut off

    void quiet() { said = C_NONE; side = Side(); s_light[0].store(0); s_light[1].store(0); }
    bool step(bool here)
    {
        spoke = false;
        Gt5Radar rd;
        if (!here || !gt5_radar_read(&rd, 12.0f)) {   // not driving now, or by itself behind a menu or before the start, or a replay: start again quietly
            quiet();
            return false;
        }
        side = beside(rd, side);
        const bool lit = s_mode.load() == LIGHT;
        s_light[0].store(lit ? side.near_left : 0);
        s_light[1].store(lit ? side.near_right : 0);
        const Call now = side.left && side.right ? C_BOTH : side.left ? C_LEFT : side.right ? C_RIGHT : C_CLEAR;
        const double t = now_s();
        if (now != C_CLEAR) clear_since = 0.0;
        else if (clear_since == 0.0) clear_since = t;
        Call want = C_NONE;
        if (now != C_CLEAR && now != said) want = now;
        else if (now == C_CLEAR && said != C_NONE && said != C_CLEAR && t - clear_since >= 0.6) want = C_CLEAR;
        if (want != C_NONE && t - said_at >= 0.7) {
            announce(want);
            spoke = s_mode.load() == VOICE;
            said = want;
            said_at = t;
        }
        return now != C_CLEAR || (said != C_NONE && said != C_CLEAR) || t - said_at < 1.2;
    }
};

// ---- [engineer] ----------------------------------------------------------------------------------------------------

// Its sentence on the picture (menu/gt5_spotter_ui.h draws it).
std::mutex s_card_mx;
std::string s_card;
double s_card_at = -100.0, s_card_stay;
int s_card_kind;                             // 1: something to do (box, tyres, fuel), 0: news
double card(const std::string& text, bool act)
{
    // As long as it takes to read: letters of an alphabet, and Chinese ones, three bytes each, twice as slowly.
    const double stay = 2.6 + 0.055 * (double)text.size();
    std::lock_guard<std::mutex> g(s_card_mx);
    s_card = text; s_card_at = now_s(); s_card_stay = stay; s_card_kind = act;
    return stay;
}
void card_off() { std::lock_guard<std::mutex> g(s_card_mx); s_card_at = -100.0; }

struct Talk {
    gt5eng::Engineer head;
    gt5eng::Look look;
    gt5eng::Line now;                // the sentence being spoken, S_NONE: none
    double race_t = 0.0, wall = 0.0, said_at = -10.0, hold = 1.5;
    uint32_t seq = 0, lap_ms = 0;
    bool any = false;

    void reset() { if (any) { head.reset(); any = false; card_off(); } now.say = gt5eng::S_NONE; }

    // taken: the spotter speaks, or a car is beside; cut: it has just spoken over a sentence.
    void step(bool here, bool taken, bool cut)
    {
        const double w = now_s();
        const bool busy = speaking() || w - said_at < 1.0;
        if (cut && any && now.say != gt5eng::S_NONE) { head.cut(now, race_t); now.say = gt5eng::S_NONE; }
        if (!busy) now.say = gt5eng::S_NONE;
        Gt5CarState st;
        static Gt5RaceView v;                // this thread's only
        if (!here || !gt5_car_state_read(&st) || !(st.valid & GT5T_LAP) || !gt5_race_view_read(&v)) {
            wall = w;
            return;
        }
        if (st.seq == seq) return;           // the same moment of the race: paused, or not a new one yet
        // The race's own time: its clock while a lap runs (a pause and a slow PC don't count), else the time that went by.
        const double by = w - wall;
        const uint32_t ms = st.lap_time_ms - lap_ms;
        race_t += any && st.lap == look.lap && ms > 0 && ms <= 250 ? ms / 1000.0 : by < 0.1 ? by : 0.1;
        wall = w; lap_ms = st.lap_time_ms; seq = st.seq;
        if (!any) { head.reset(); any = true; }

        look.t = race_t;
        look.lap = st.lap;
        look.laps_total = (st.valid & GT5T_LAPS_TOTAL) ? st.laps_total : 0;
        look.lap_ms = st.lap_time_ms; look.last_ms = st.last_lap_ms; look.best_ms = st.best_lap_ms;
        look.position = (st.valid & GT5T_POSITION) && st.cars > 1 && v.ahead + v.behind > -2 ? st.position : 0;
        look.finished = st.finished != 0;
        look.speed = st.speed_ms; look.brake = st.brake;
        look.lap_m = (st.valid & GT5T_DISTANCE) ? st.lap_distance_m : -1.0f;
        look.fuel = st.fuel;
        look.fuel_cap = (st.valid & GT5T_FUEL) ? st.fuel_capacity : 0.0f;
        look.wear_ok = v.wear_ok != 0;
        look.me = v.me; look.ahead = v.ahead; look.behind = v.behind; look.cars = v.cars;
        for (int i = 0; i < 4; i++) look.wear[i] = v.wear[i];
        for (int i = 0; i < v.cars; i++) {
            gt5eng::Car& c = look.car[i];
            c.ok = v.car[i].ok != 0;
            for (int k = 0; k < 3; k++) c.pos[k] = v.car[i].pos[k];
            c.lap = v.car[i].lap; c.lap_ms = v.car[i].lap_ms; c.last_ms = v.car[i].last_ms;
        }
        gt5eng::Line l;
        const int vol = s_volume.load();
        if (!head.step(look, s_level.load(), taken || busy || w - said_at < hold, &l)) return;
        said_at = w;
        hold = 1.5;
        now = l;
        const int lang = s_lang.load(), out = s_out.load();
        const bool heard = (out & HEARD) && vol > 0 && say_line(l, vol, lang);
        if (heard && !(out & SHOWN)) return;
        static int told;
        if (told++ < 60) fprintf(stderr, "[engineer] %s\n", gt5eng::text(l, 0, true).c_str());
        hold = card(gt5eng::text(l, lang, true), l.say == gt5eng::S_BOX || l.say == gt5eng::S_TYRES || l.say == gt5eng::S_FUEL || l.say == gt5eng::S_FUEL_END) + 0.8;
    }
};

void loop()
{
    Spotter spot;
    static Talk talk;
    int warm = -1;                           // the voice is made and has read something once: its first sentence took half a second
    for (;;) {
        const int mode = s_mode.load(), level = s_level.load();
        if (mode == OFF) spot.quiet();
        if (level == gt5eng::OFF) talk.reset();
        if (mode == OFF && level == gt5eng::OFF) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const int speaks = mode == VOICE || (level != gt5eng::OFF && (s_out.load() & HEARD)) ? (level != gt5eng::OFF ? s_lang.load() : 0) : -1;
        if (speaks != warm && speaks >= 0 && !muted()) voice_warm(speaks);
        warm = speaks;
        const int tried = s_try.exchange(-1);
        if (tried >= 0) announce((Call)tried);
        const bool here = gt5_race_shown() && rsx_replay_on() != 1;
        const bool taken = mode != OFF && spot.step(here);
        if (level != gt5eng::OFF) talk.step(here, taken, mode != OFF && spot.spoke);
    }
}

// The menus' language as a column of gt5_engineer.h's words; one they don't have is English.
int menu_language()
{
    char b[32] = "";
    gt5_setting_str("PS3_LANG", b, sizeof b);
    if (!b[0]) {                             // not chosen: the PC's
#ifdef _WIN32
        wchar_t w[LOCALE_NAME_MAX_LENGTH];
        if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), w, LOCALE_NAME_MAX_LENGTH, 0) > 0)
            for (int i = 0; i < 31 && w[i]; i++) { b[i] = (char)w[i]; b[i + 1] = 0; }
#else
        for (const char* k : { "LC_ALL", "LC_MESSAGES", "LANG" }) {
            const char* e = getenv(k);
            if (e && *e) { snprintf(b, sizeof b, "%s", e); break; }
        }
#endif
    }
    static const char* const k[gt5eng::LANGS] = { "en", "zh", "es", "pt", "fr", "it", "de", "ru" };
    for (int i = 1; i < gt5eng::LANGS; i++) if ((b[0] | 32) == k[i][0] && (b[1] | 32) == k[i][1]) return i;
    return 0;
}

void refresh()
{
    char v[16];
    gt5_setting_str("GT5_SPOTTER", v, sizeof v);
    int mode = !strcmp(v, "voice") ? VOICE : !strcmp(v, "beep") ? BEEP : !strcmp(v, "light") || !strcmp(v, "1") ? LIGHT : OFF;
    int vol = gt5_setting_int("GT5_SPOTTER_VOLUME", 40);
    s_volume.store(vol < 0 ? 0 : vol > 100 ? 100 : vol);
    if (mode != OFF && !gt5_radar_found()) {
        static bool said;
        if (!said) fprintf(stderr, "[spotter] GT5_SPOTTER is set, but the cars' positions can't be read in this executable:"
                                   " no spotter\n");
        said = true;
        mode = OFF;
    }
    const int was = s_mode.exchange(mode);
    // [engineer]
    gt5_setting_str("GT5_ENGINEER", v, sizeof v);
    int level = !strcmp(v, "important") || !strcmp(v, "1") ? gt5eng::IMPORTANT : !strcmp(v, "talkative") ? gt5eng::TALKATIVE : gt5eng::OFF;
    if (level != gt5eng::OFF && !gt5_race_view_found()) {
        static bool said;
        if (!said) fprintf(stderr, "[engineer] GT5_ENGINEER is set, but the race can't be read in this executable: no engineer\n");
        said = true;
        level = gt5eng::OFF;
    }
    gt5_setting_str("GT5_ENGINEER_VOICE", v, sizeof v);
    s_out.store(!strcmp(v, "voice") ? HEARD : !strcmp(v, "both") ? HEARD | SHOWN : SHOWN);
#ifdef _WIN32
    s_voice_want.fetch_add(1);
#endif
    s_lang.store(menu_language());
    const int level_was = s_level.exchange(level);
    if (level != level_was) fprintf(stderr, "[engineer] %s\n", level == gt5eng::TALKATIVE ? "on, talkative" : level ? "on, what matters" : "off");
    if ((mode != OFF || level != gt5eng::OFF) && !s_started.exchange(true)) std::thread(loop).detach();
    if (was != mode)
        fprintf(stderr, "[spotter] %s\n", mode == VOICE ? "on, spoken" : mode == BEEP ? "on, notes" : mode == LIGHT ? "on, lights" : "off");
    gt5_telemetry_refresh_wants();
}

void changed(const char*, const char*, const char*, void*) { refresh(); }

// Chosen in the menu, or another voice or volume: heard once, on the left (the spotter's thread makes every call).
void changed_heard(const char*, const char*, const char*, void*)
{
    refresh();
    if (s_mode.load() == VOICE || s_mode.load() == BEEP) s_try.store(C_LEFT);
}

}  // namespace

// For gt5_telemetry.cpp: the radar's data is wanted while the spotter is on, the race while the engineer is.
extern "C" int gt5_spotter_wanted(void) { return s_mode.load() != OFF ? 1 : 0; }
extern "C" int gt5_engineer_wanted(void) { return s_level.load() != gt5eng::OFF ? 1 : 0; }
extern "C" int gt5_engineer_found(void) { return gt5_race_view_found(); }   // the menu's row is there only where it works

// Once, when the game is loaded (gt5_telemetry_start, after the radar was looked for).
extern "C" void gt5_spotter_start(void)
{
    refresh();
    gt5_settings_on_change("GT5_SPOTTER", changed_heard, nullptr);
    gt5_settings_on_change("GT5_SPOTTER_VOLUME", changed_heard, nullptr);
    gt5_settings_on_change("GT5_ENGINEER", changed, nullptr);
    gt5_settings_on_change("GT5_ENGINEER_VOICE", changed, nullptr);
    gt5_settings_on_change("GT5_VOICE", changed_heard, nullptr);
}

// For the drawing (menu/gt5_spotter_ui.h). The lights: 0 they are off; left and right 0 (no car there) .. 1 (about to touch).
extern "C" int gt5_spotter_light(float* left, float* right)
{
    *left = (float)s_light[0].load() * 0.001f;
    *right = (float)s_light[1].load() * 0.001f;
    return s_mode.load() == LIGHT;
}
// The engineer's sentence while it is to be read: how long it is there already and how long it stays, seconds. 0: none.
extern "C" int gt5_engineer_card(char* text, size_t cap, float* age, float* stay, int* act)
{
    if (s_level.load() == gt5eng::OFF) return 0;
    std::lock_guard<std::mutex> g(s_card_mx);
    const double t = now_s() - s_card_at;
    if (t < 0.0 || t >= s_card_stay) return 0;
    snprintf(text, cap, "%s", s_card.c_str());
    *age = (float)t; *stay = (float)s_card_stay; *act = s_card_kind;
    return 1;
}
