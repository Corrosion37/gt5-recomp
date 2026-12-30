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
//
// [engineer] The race engineer speaks with the same voice, so the two never talk at once: GT5_ENGINEER (important, talkative), what
// it says and when is in gt5_engineer.h. A call of the spotter's cuts a sentence off; it is said again if it mattered. With it on,
// both speak the menus' language when Windows has a voice for it (the PC's own voices, those of the Settings app too), else
// English. No voice at all, and Linux: a beep and the sentence as a line on the picture.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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
extern "C" void gt5_menu_notice(int id, const char* en, const char* zh, unsigned ms);   // runtime/settings/gt5_menu.h
extern "C" void gt5_telemetry_refresh_wants(void);   // gt5_telemetry.cpp: read the radar's data when anything wants it

namespace {

enum { OFF = 0, VOICE = 1, BEEP = 2 };
enum Call { C_NONE = -1, C_CLEAR = 0, C_LEFT = 1, C_RIGHT = 2, C_BOTH = 3 };

std::atomic<int> s_mode{OFF};
std::atomic<int> s_volume{50};
std::atomic<int> s_level{gt5eng::OFF};   // [engineer]
std::atomic<int> s_lang{0};              // [engineer] the menus' language, a column of its words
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

// PS3_MUTE=1 (a test nobody should hear: cellAudio.c) silences the voice and the beeps too; what would be said goes to the log.
bool muted() { static const bool m = getenv("PS3_MUTE") != nullptr; return m; }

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
    if (muted()) return;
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
int s_voice_for = -1, s_voice_lang;   // the language asked for last, and the one it speaks (a column of gt5_engineer.h's words)

// The first voice for one of the languages ("Language=" names them in hex), from the PC's own voices, then from those the
// Settings app installs, which this interface takes too.
bool pick_voice(const wchar_t* const* langs)
{
    static const wchar_t* const lists[2] = { SPCAT_VOICES, L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices" };
    bool got = false;
    for (int k = 0; k < 2 && !got; k++) {
        ISpObjectTokenCategory* cat = nullptr;
        if (FAILED(CoCreateInstance(kSpTokenCategory, nullptr, CLSCTX_ALL, kISpTokenCategory, (void**)&cat)) || !cat) return false;
        if (SUCCEEDED(cat->SetId(lists[k], FALSE)))
            for (int i = 0; langs[i] && !got; i++) {
                IEnumSpObjectTokens* list = nullptr;
                ISpObjectToken* tok = nullptr;
                if (SUCCEEDED(cat->EnumTokens(langs[i], nullptr, &list)) && list) {
                    while (!got && list->Next(1, &tok, nullptr) == S_OK && tok) {
                        got = SUCCEEDED(s_voice->SetVoice(tok));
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
            fprintf(stderr, "[spotter] no Windows voice could be started (0x%08lX%s): beeps instead\n", (unsigned long)hr,
                    FAILED(ci) ? ", COM" : "");
        }
    }
    if (!s_voice) return false;
    if (lang == s_voice_for) return true;
    s_voice_for = lang;
    static const wchar_t* const k[gt5eng::LANGS][5] = {
        { L"Language=409", L"Language=809", L"Language=C09", L"Language=1009", nullptr }, { L"Language=804", nullptr },
        { L"Language=C0A", L"Language=40A", L"Language=80A", nullptr }, { L"Language=416", L"Language=816", nullptr },
        { L"Language=40C", L"Language=C0C", nullptr }, { L"Language=410", nullptr }, { L"Language=407", L"Language=C07", nullptr },
        { L"Language=419", nullptr },
    };
    static const char* const name[gt5eng::LANGS] = { "English", "Chinese", "Spanish", "Portuguese", "French", "Italian", "German", "Russian" };
    s_voice_lang = lang;
    if (pick_voice(k[lang])) { fprintf(stderr, "[spotter] speaking with %s %s Windows voice\n", lang == 0 || lang == 5 ? "an" : "a", name[lang]); return true; }
    s_voice_lang = 0;                  // the words are English then: an English voice, else the PC's default one
    const bool en = lang != 0 && pick_voice(k[0]);
    fprintf(stderr, "[spotter] no %s Windows voice is installed: %s\n", name[lang], en ? "speaking English" : "speaking with the PC's default voice");
    return true;
}

bool speak(const char* text, int volume)
{
    if (muted()) { fprintf(stderr, "[spotter] muted: %s\n", text); return true; }
    s_voice->SetVolume((USHORT)(volume < 0 ? 0 : volume > 100 ? 100 : volume));
    wchar_t w[256];
    if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, w, 256)) return false;
    return SUCCEEDED(s_voice->Speak(w, SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr));
}

void say(Call c, int volume, int lang)
{
    if (!voice_ready(lang) || !speak(gt5eng::spotter_text(c, s_voice_lang), volume)) play_beep(c, volume);
}

// [engineer] A sentence. false: no voice here.
bool say_line(const gt5eng::Line& l, int volume, int lang) { return voice_ready(lang) && speak(gt5eng::text(l, s_voice_lang).c_str(), volume); }
bool speaking() { return s_voice && s_voice->WaitUntilDone(0) == S_FALSE; }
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
        if (!s_dev) fprintf(stderr, "[spotter] no sound device for the beeps: %s\n", SDL_GetError());
        else SDL_PauseAudioDevice(s_dev, 0);
    }
    if (!s_dev) return;
    std::vector<int16_t> pcm;
    make_beep(c, (float)volume / 100.0f, pcm);
    SDL_ClearQueuedAudio(s_dev);
    SDL_QueueAudio(s_dev, pcm.data(), (Uint32)(pcm.size() * 2));
}

void say(Call c, int volume, int) { play_beep(c, volume); }   // Linux: beeps (no voices to read at run time here)
bool say_line(const gt5eng::Line&, int, int) { return false; }
bool speaking() { return false; }
#endif

void announce(Call c)
{
    const int vol = s_volume.load();
    if (vol <= 0) return;
    if (s_mode.load() == VOICE) say(c, vol, s_level.load() != gt5eng::OFF ? s_lang.load() : 0);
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

// The spotter's part of one round. true: it has a car beside the player's, or has just spoken.
struct Spotter {
    Side side;
    Call said = C_NONE;          // the last call made (C_NONE: none since the race went on)
    double said_at = 0.0, clear_since = 0.0;
    bool spoke = false;          // in this round, with the voice: what it was saying is cut off

    void quiet() { said = C_NONE; side = Side(); }
    bool step(bool here)
    {
        spoke = false;
        Gt5Radar rd;
        if (!here || !gt5_radar_read(&rd, 12.0f)) {   // not driving now, or by itself behind a menu or before the start, or a replay: start again quietly
            quiet();
            return false;
        }
        side = beside(rd, side);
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

struct Talk {
    gt5eng::Engineer head;
    gt5eng::Look look;
    gt5eng::Line now;                // the sentence being spoken, S_NONE: none
    double race_t = 0.0, wall = 0.0, said_at = -10.0, hold = 1.5;
    uint32_t seq = 0, lap_ms = 0;
    bool any = false;

    void reset() { if (any) { head.reset(); any = false; } now.say = gt5eng::S_NONE; }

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
        const int lang = s_lang.load();
        if (vol > 0 && say_line(l, vol, lang)) return;
        const std::string t = gt5eng::text(l, lang);
        hold = 4.5;                              // to read it
        if (vol > 0) play_beep(C_CLEAR, vol);
        gt5_menu_notice(2 /* GT5_NOTICE_HUD */, t.c_str(), t.c_str(), 4000);
    }
};

void loop()
{
    Spotter spot;
    static Talk talk;
    for (;;) {
        const int mode = s_mode.load(), level = s_level.load();
        if (mode == OFF) spot.quiet();
        if (level == gt5eng::OFF) talk.reset();
        if (mode == OFF && level == gt5eng::OFF) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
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
    int mode = !strcmp(v, "voice") ? VOICE : !strcmp(v, "beep") || !strcmp(v, "1") ? BEEP : OFF;
    int vol = gt5_setting_int("GT5_SPOTTER_VOLUME", 50);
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
    s_lang.store(menu_language());
    const int level_was = s_level.exchange(level);
    if (level != level_was) fprintf(stderr, "[engineer] %s\n", level == gt5eng::TALKATIVE ? "on, talkative" : level ? "on, what matters" : "off");
    if ((mode != OFF || level != gt5eng::OFF) && !s_started.exchange(true)) std::thread(loop).detach();
    if (was != mode)
        fprintf(stderr, "[spotter] %s\n", mode == VOICE ? "on, spoken" : mode == BEEP ? "on, beeps" : "off");
    gt5_telemetry_refresh_wants();
}

void changed(const char*, const char*, const char*, void*) { refresh(); }

}  // namespace

// For gt5_telemetry.cpp: the radar's data is wanted while the spotter is on, the race while the engineer is.
extern "C" int gt5_spotter_wanted(void) { return s_mode.load() != OFF ? 1 : 0; }
extern "C" int gt5_engineer_wanted(void) { return s_level.load() != gt5eng::OFF ? 1 : 0; }
extern "C" int gt5_engineer_found(void) { return gt5_race_view_found(); }   // the menu's row is there only where it works

// Once, when the game is loaded (gt5_telemetry_start, after the radar was looked for).
extern "C" void gt5_spotter_start(void)
{
    refresh();
    gt5_settings_on_change("GT5_SPOTTER", changed, nullptr);
    gt5_settings_on_change("GT5_SPOTTER_VOLUME", changed, nullptr);
    gt5_settings_on_change("GT5_ENGINEER", changed, nullptr);
}

// The in-game menu's "Try it": one call now, whatever is beside (not while the spotter is off).
extern "C" void gt5_spotter_try(int which)
{
    if (s_mode.load() == OFF || which < 0 || which > 3) return;
    s_try.store(which);
}
