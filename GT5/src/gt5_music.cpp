// gt5_music.cpp - your own music per situation (GT5_MUSIC=1): tells the runtime's music player
// (ps3recomp libs/codec/music_host.c) which of the game's music choices starts, so menus, races, slideshows and the
// screens before and after a race can each play a folder of their own, and the race finish one more.
//
// GT5_MUSIC_MENU_DIR       menus                     unset = GT5_MUSIC_DIR's folder
// GT5_MUSIC_RACE_DIR       races                     unset = GT5_MUSIC_DIR's folder
// GT5_MUSIC_SLIDESHOW_DIR  slideshows                unset = GT5_MUSIC_DIR's folder
// GT5_MUSIC_PRERACE_DIR    the screens before a race unset = as menus (the game plays its menu choice there)
// GT5_MUSIC_POSTRACE_DIR   the screens after a race  unset = as menus
// GT5_MUSIC_FINISH_DIR     once the player's car has finished a race; unset = the race music plays on
// GT5_MUSIC_FINISH_AT      when that music starts: "line" = as the car goes over the line (the race's lap counter
//                          passes the race's laps), unset or anything else = at the results screen, where the game's
//                          own finish music takes over (what v0.1.200 did; the finished flag of the lap record).
// A folder that is set but holds no music falls back the same way. All of them need GT5_MUSIC=1.
//
// [flow] The player's music plays everywhere, from the first music the game would start: nothing has to be chosen in its
// options (music_host_nonstop_begin). GT5_MUSIC_NONSTOP=0 has it only where the game's own options are set to the player's
// own music (personal BGM) for that choice: menus for menus and for the screens before and after a race, races for races
// and for the race finish.
//
// How the game asks (scripts/gt5/SoundUtil.ad in packed_main_loop.adc, 1.00):
//   sysbgm_group_table = { 'menu':0, 'racing':1, 'slideshow':2, 'quick_before':0, 'quick_after':0 }: three saved
//   selections (one per choice in the options), the screens before and after a race share the menu one.
//   SystemBGMPlay(scene, group) runs MSystemBGM::setContext(saved selection of that choice), which is
//   cellMusicDecodeSetSelectionContext2, and then sysbgm_mmusic.play(group), the native MMusic::play(this, name).
//   It returns early when that choice's music plays already: a change between two names of the same choice
//   ('menu' -> 'quick_before') reaches MMusic::play only when the game stops its music first (BGMPlayGroup does,
//   MenuBGMPlayGroupCue does not; which one the race screens use is in a script not read here).
// So MMusic::play is wrapped (ppu_natives.txt, wrap:music_play): before it runs, the name in r4 is mapped to a
// situation and handed to music_host_situation, which takes it only right after a saved selection was set (the
// game's other MMusic objects, its own music, play names of their own and are left alone). The START command that
// MMusic::play sends then plays that situation's folder.
//
// Race finished: not a choice of the game's. While the race folder plays, the runtime asks race_probe() on the
// game's music thread; it answers from the car data gt5_telemetry.cpp reads (its "finished" flag of the player's lap
// record). gt5_music_wanted() keeps that reading on when GT5_MUSIC_FINISH_DIR is set.
//
// [finishmusic] (7 Dec, Keroppi's second report) The finish folder started at the RESULTS screen, not at the line:
// the game writes the finished flag of the lap record when it ends the race (its result loop, 1.00 00408B0C ->
// 0041AD20 -> 003E73B4), and its own BGMFadeout on the player's music -- the cue the fadeout wrap catches -- comes
// with it. GT5_MUSIC_FINISH_AT=line answers "finished" one step earlier from data the telemetry reads every frame:
// the lap counter passing the race's laps (the counter is the game's own, as its getters keep it). Whether the game's
// counter passes its total at the line -- and so whether "line" differs from the results screen in a given race --
// is to be confirmed by players; with the key unset nothing changes.
//
// [finish2] At the finish the game fades the player's music out itself (SoundUtil::BGMFadeout -> MMusic::fadeout,
// a STOP to the decoder) and starts a finish fanfare of its own ('finish_1'..'finish_6', 'finish_other' through
// RaceBGMPlayGroup -> stream_mmusic.fadeinDirect), so the finish folder never got to play (Keroppi's logs, 7 Dec).
// MMusic::fadeout and MMusic::fadeinDirect are wrapped too: on the object that plays the player's music, a fade while
// the race is finished hands the finish over to the runtime (music_host_finish_take) and the game's fade is left out;
// the game's own music starting while that lasts is left out too as long as the race reads finished, and once the
// race is left it takes over (music_host_finish_end). The next start of the player's music ends it as usual.
//
// After a race: GT5 asks for 'quick_before' on the screen it comes back to after a race (the event screen with
// Retry), never 'quick_after' (not one script names it). So 'quick_before' after a race is the after-race folder,
// until the game starts its menu music or another race.
//
// [aftermusic] (Keroppi, 8 Dec: after a FINISHED race, A-Spec or B-Spec, the screen before a race played the
// before-a-race folder; only a race quit midway gave the after-race one.) The game's own music off the race counted
// as menu music, and the finish fanfare and what follows it come once the car's data has stopped (in B-Spec there
// is none), so a finished race was taken for the menus. The game's own music no longer undoes a race just run; the
// player's next group play decides, as a race quit midway always had it (own_music_seen).
//
// [bspec] (Keroppi, 8 Dec: the finish folder never played in B-Spec races.) There the player's car has no human
// driver, so the telemetry never reads it and the race never reads finished; the game faded the race music out and
// played its fanfare. The sign used instead is the game's own: at the finish its scripts (2.11's race_event:
// onComplete -> onPlayMusicWhenComplete -> SoundUtil::RaceBGMPlayGroup('finish_1'..'finish_6' / 'finish_other') ->
// BGMPlayGroup) fade the player's music out with no fade time (BGMFadeout(0.0): MMusic::fadeout with f1 = 0) and
// start the fanfare through stream_mmusic.fadeinDirect right after it, in the same script call ('GT5_Goal_Win1',
// 'GT5_Goal_Win2' in players' logs). A quit fades over 1 s (race.adc quit: BGMFadeout(1.0)) and plays nothing; a
// restart stops the music first (BGMStop) before its start jingle. So in a race where the car was never seen
// driving, an instant fade of the race music is held (music_host_finish_hold): if the game's fadeinDirect comes
// next, that is the fanfare, the finish folder plays and the fanfare is left out, as at an A-Spec finish; anything
// else lets go of it and the music stops as the game's fade would have stopped it. The race then reads finished
// until the player's music starts again, or the game starts its own music once the race view is gone (as the probe
// going quiet ends an A-Spec finish). Wherever the telemetry sees the car (A-Spec), the runtime refuses the hold:
// nothing there changes. Releases without the wraps never get here.
//
// [musicnext] (KDBNR78, 8 Dec: change the song during a race or practice.) gt5_menu.cpp's key (GT5_MUSIC_NEXT_KEY,
// F5 unless set) calls gt5_music_next_song: the folder that plays goes on with its next song.
//
// [gameskip] (TacticalTurtleneck, 26 Dec: skip a song of the game's own soundtrack.) The game's scripts choose the next
// song when one has ended: MMusic keeps a finish callback (+0x64 its function, +0x68 its argument; both hold the same
// empty value while there is none) and clears it before every stop, fade and new start of its own. So the song's voice
// (+0x4C) is stopped through the sound library with the callback left standing, and the scripts go on as after a song
// that ran out. Only while a callback stands (a jingle has none) and nothing is paused (+0x60). There is no way back:
// the scripts have no call for the song before. The library's stop is read out of MMusic::stop's own code, on the
// releases whose music calls are wrapped. The key's thread only asks; gt5_ticks.cpp's pass, a thread of the game's own
// that runs in menus and races alike, makes the call.
//
// [shops] (Keroppi, 9 Dec: his own music for the GT Mode shops, and a switch per shop that keeps the music that
// plays.) Four GT Mode screens change the music: the new car dealerships, the used car dealership (with the
// Master Mod its Online Collector's Dealership too, the same music), GT Auto and the tuning shop. Their music is
// the game's own even where the menus play the player's: they are no choice in its options. Europe 2.11's
// scripts (and the Master Mod's): CarDealerRoot / UsedCarDealerRoot call SoundUtil::MenuBGMCrossfadeGroup('dealer'
// / 'dealer_used', 0.0, 3.0); the gtauto project 'tuning_shop' (0.0, 3.0) and 'gtauto' (0.0, 0.0), the last after
// GT Mode faded the menu music out itself (BGMFadeout(3.0)) as it started loading GT Auto. 1.00's SoundUtil is
// the same. MenuBGMCrossfadeGroup -> BGMPlayGroup fades the music that plays out (MMusic::fadeout on the player's
// music) and, as none of these groups is a personal-music choice, starts the group's next song on the game's own
// stream: MMusic::fadeinDirect(code). The codes (sound_gt/library/bgm.lib, Europe 1.00): 'dealer' GT5_Menu13 and
// GT5_Menu28 (two menu songs, "After The Rain" and "Night birds"), 'dealer_used' GT5_Shop2, 'gtauto'
// GT5_LangLang_Entertainer ("The Entertainer"), 'tuning_shop' GT5_Shop1.
// Settings, each shop: GT5_MUSIC_DEALER_DIR / _USEDCAR_DIR / _GTAUTO_DIR / _TUNING_DIR (its own folder; unset =
// the game's own music, as before; set but with no music in it = the menu folder) and GT5_MUSIC_DEALER_KEEP /
// _USEDCAR_KEEP / _GTAUTO_KEEP / _TUNING_KEEP=1 (the music that plays goes on there; over the folder). With any
// of them set, the game's fade of the player's menu music is held (music_host_shop_hold; the game's fade is left
// out, so its music stream stays open) and the game's next music call decides: a shop's code -> the shop's
// setting (music_host_shop: the game's shop music is left out), anything else -> the player's music fades out as
// the game's fade would have (music_host_shop_end). Back from a kept shop, the game's new start of the menu music
// is left out and the song plays on (music_host_shop_return). The dealer codes are menu songs too: they count as
// the dealer's only right after the held fade of the player's menu music, where the game's menu choice never
// goes through fadeinDirect.
// The car reward screen (Keroppi, 9 Dec, later: a car bought or a car ticket opened) is handled as a fifth shop:
// CarDeliveryRoot (Europe 2.11, the Master Mod and an older Europe script set alike) fades the music out as it
// starts (BGMFadeout(1.0) in onInitialize), shows the car (the scene script menu_gift_car01), then plays a jingle
// once: MenuBGMCrossfadeGroup('buy_car', or 'buy_car2' for a premium car, 0.0, 1.0, REPEAT_OFF) -> fadeinDirect
// GT5_Car_Get / GT5_Goal_Win2_elec. As a car is shown for a few seconds first, the held music fades out after
// its second and waits, and comes back (or the screen's folder starts) where the jingle would; bought at a
// dealership whose music was taken over, there is no hold (the reward's fade is of the game's stream) and the
// music plays on through. After the screen the game starts the menu music ('menu', 0.0, 3.0).
// Settings: GT5_MUSIC_REWARD_DIR and GT5_MUSIC_REWARD_KEEP, as the shops'.
// Only the player's music (GT5_MUSIC=1, menus set to it in the game's options) can be kept: the game's own menu
// music isn't. Holding its fade would need the game's fade called later from here (no fade with nothing after
// it could ever be let go of, GT Mode has several before loads), and when the kept song ended the game would go on
// with the shop's songs anyway (its finish callback plays the shop group's next song through MMusic::playDirect,
// which nothing here wraps).
// [shops2] (Keroppi, 9 Dec, v0.1.217: with every _KEEP set, GT Auto's music faded away and came back with the
// same song, and the reward screen dipped the volume; with the shop folders, the menu music went on for a while
// before the shop's started, and came back with a cut, not a fade.) The game's music thread queues about 2.5 s of
// what the runtime hands out, so any change made there is heard that much later; the game's own fade is of its
// voice (heard at once), and its start of a music drops the queue (a cut).
//  - GT Auto: GT Mode fades the menu music (BGMFadeout(3.0), right after SequenceUtil::startProject('gtauto',
//    'workshop')) and GT Auto asks for its music only once loaded, about 2 s later: past the hold's second, so
//    the music faded out and came back. Now, with GT Auto kept, the game's file lookups are watched while the fade
//    is held (gt5_modfiles.cpp's path hook -> gt5_music_path_seen): the gtauto project's files
//    (projects/gt5/gtauto/...) say GT Auto is loading, and the music plays on through the load (8 s at most; the
//    held time is 1.5 s for that 3 s fade so the first files come within it). A race or anything else after the
//    fade still ends it at once, as before.
//  - The reward screen from GT Mode (a car ticket): its 1 s fade (CarDeliveryRoot.onInitialize) came a second and
//    a bit before its jingle, so the music had started to fade when the jingle brought it back up. With the reward
//    screen kept that fade is held 1.5 s, and the same watch looks for its gift scene (menu_gift_car01: a path
//    that holds "gift_car"; that the scene is looked up by such a path is not confirmed).
//  - With no shop set to keep the music, a held fade no longer waits its second: the music fades out at once
//    (the game's stream is kept open all the same, for a shop's folder).
//  - A shop's folder fades in; back in the menus, the shop's folder fades out and the menu folder fades in (the
//    game's start of the menu music is left out, as after a kept shop; the menu folder starts one song on, where the
//    game's start would have). A shop left while its folder is still being faded to keeps the menu song.
// Still heard ~2.5 s late: a shop's folder starting and ending (the queue); only a drop of it (a cut) is sooner.
//
// [shops3] (Keroppi, 15 Dec, the GT5 Sound mod 2.0: the shops played the mod's music over his own, now and then his.)
// The mod gives the shops other songs: 'dealer_used' two, 'gtauto' four (The Entertainer is one of them) and
// 'tuning_shop' three, and the game takes the next one each time. The codes above were a fixed list, so GT Auto was
// known one time in four, the used cars never, and a tuning shop song was taken for the dealerships'. Now the songs of
// the four shops are read from the list the game itself loads (sound_gt/library/bgm.lib, gt5_modfiles.cpp hands it
// over), whatever a mod put in it; the fixed list stays for a game whose list isn't read.
//
// Pins: Europe 1.00 00AA7A78 play, 00AA77F0 fadeout, 00AA74D0 fadeinDirect; Europe 2.11 00971508, 00970E9C,
// 00970F38 (found from the script method table "play" .. "fadeout" of pdistd::MMusic; 2.11 pinned on a lift, not
// run). Other releases keep one folder for everything (the runtime says so in the log once).
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "ppu_context.h"
#include "gt5_telemetry.h"

extern "C" unsigned char* vm_base;
extern "C" uint64_t ppu_guest_call_ct(uint32_t code, uint32_t toc, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                      uint64_t a5, uint64_t a6, uint64_t a7);

// ps3recomp libs/codec/music_host.h (the values must stay as there).
extern "C" int music_host_situation(int sit, const char* what);
extern "C" void music_host_set_race_probe(int (*fn)(void));
extern "C" int music_host_finish_wanted(void);
extern "C" int music_host_finish_take(int state);
extern "C" void music_host_finish_end(void);
extern "C" int music_host_current_situation(void);
extern "C" int music_host_finish_hold(void);       // [bspec]
extern "C" int music_host_finish_fanfare(void);
extern "C" void music_host_hold_end(void);
extern "C" int music_host_skip_song(int dir);      // [musicnext] 1 the next song, [musicprev] -1 the one before; 0: nothing of the player's plays
extern "C" void music_host_set_game_skip(int (*fn)(void));   // [gameskip] asked where none of the player's plays
extern "C" int music_host_shop_hold(int wait_ms);  // [shops]
extern "C" void music_host_shop_wait_more(int wait_ms);   // [shops2]
extern "C" int music_host_shop(int sit, int keep);
extern "C" void music_host_shop_end(void);
extern "C" int music_host_shop_return(int sit);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" void music_host_nonstop_ask(int (*can)(void));
extern "C" int music_host_nonstop(void);            // [flow] the player's music plays everywhere and never stops (GT5_MUSIC_NONSTOP=0: not)
extern "C" int music_host_nonstop_begin(int sit, const char* what);   // 1: it plays, the game's own isn't wanted
extern "C" int music_host_nonstop_live(void);
extern "C" void music_host_nonstop_quiet(int quiet);
// gt5_freecam.cpp: milliseconds since the game last drew a race view (-1 = not known).
extern "C" long long gt5_race_view_age_ms(void);
enum {
    kSitMenu = 0, kSitRace = 1, kSitSlideshow = 2, kSitPrerace = 3, kSitPostrace = 4, kSitFinish = 5,
    kSitDealer = 6, kSitUsedCar = 7, kSitGtAuto = 8, kSitTuning = 9, kSitReward = 10,
    kRaceUnknown = 0, kRaceDriving = 1, kRaceFinished = 2,
};

namespace {

// [flow] The player's music everywhere needs both places where the game starts music (gt5_pre_music_play, gt5_pre_music_fadein). The
// Asian copies have neither yet: there it plays where the game's own options ask for it, as with GT5_MUSIC_NONSTOP=0.
const bool s_told_host = (music_host_nonstop_ask([] {
    return gt5_ppu_hook_in_build("music_play", nullptr, nullptr) && gt5_ppu_hook_in_build("music_fadein", nullptr, nullptr) ? 1 : 0; }), true);

bool music_on()
{
    static int v = -1;
    if (v < 0) {
        const char* e = getenv("GT5_MUSIC");
        v = (e && *e && strcmp(e, "0") != 0) ? 1 : 0;
    }
    return v != 0;
}

// [finishmusic] GT5_MUSIC_FINISH_AT=line: the finish folder starts as the car goes over the line (the race's lap
// counter passes the race's laps) instead of at the results screen. Anything else (unset included): the results
// screen, as v0.1.200 did.
bool finish_at_line()
{
    static int v = -1;
    if (v < 0) {
        const char* e = getenv("GT5_MUSIC_FINISH_AT");
        v = (e && strcmp(e, "line") == 0) ? 1 : 0;
    }
    return v != 0;
}

// The game's group names (sysbgm_group_table) and what they are here.
struct Group {
    const char* name;
    int sit;
};
const Group kGroups[] = {
    {"menu", kSitMenu}, {"racing", kSitRace}, {"slideshow", kSitSlideshow},
    {"quick_before", kSitPrerace}, {"quick_after", kSitPostrace},
};

// [shops] The GT Mode shops and their settings.
enum { kShopDealer = 0, kShopUsedCar, kShopGtAuto, kShopTuning, kShopReward, kShopCount };
struct Shop {
    const char* name;
    const char* keep_key;
    const char* dir_key;
    int sit;
};
const Shop kShops[kShopCount] = {
    {"new car dealerships", "GT5_MUSIC_DEALER_KEEP", "GT5_MUSIC_DEALER_DIR", kSitDealer},
    {"used car dealership", "GT5_MUSIC_USEDCAR_KEEP", "GT5_MUSIC_USEDCAR_DIR", kSitUsedCar},
    {"GT Auto", "GT5_MUSIC_GTAUTO_KEEP", "GT5_MUSIC_GTAUTO_DIR", kSitGtAuto},
    {"tuning shop", "GT5_MUSIC_TUNING_KEEP", "GT5_MUSIC_TUNING_DIR", kSitTuning},
    {"car reward screen", "GT5_MUSIC_REWARD_KEEP", "GT5_MUSIC_REWARD_DIR", kSitReward},
};
// The game's own music for them (bgm.lib, Europe 1.00). `menu_too`: a menu song as well (see [shops] above).
struct ShopCode {
    const char* code;
    int shop;
    bool menu_too;
};
const ShopCode kShopCodes[] = {
    {"GT5_Menu13", kShopDealer, true}, {"GT5_Menu28", kShopDealer, true}, {"GT5_Shop2", kShopUsedCar, false},
    {"GT5_LangLang_Entertainer", kShopGtAuto, false}, {"GT5_Shop1", kShopTuning, false},
    // the reward screen: 'buy_car' (and 'prize_car'), 'buy_car2' (and 'car_delivery', the X1 car's)
    {"GT5_Car_Get", kShopReward, false}, {"GT5_Goal_Win2_elec", kShopReward, false},
};
// [shops3] The same, from the game's own list. Written once by the thread that loads it, then only read.
const int kLibMax = 64;
ShopCode s_lib[kLibMax];
char s_lib_text[kLibMax][40];
bool s_lib_has[kShopCount];        // this shop's songs are in s_lib: the fixed ones don't count for it
std::atomic<int> s_lib_n{0};

const ShopCode* shop_code(const char* code)
{
    const int n = s_lib_n.load(std::memory_order_acquire);
    for (int i = 0; i < n; i++)
        if (strcmp(code, s_lib[i].code) == 0) return &s_lib[i];
    for (const ShopCode& c : kShopCodes)
        if (!(n && s_lib_has[c.shop]) && strcmp(code, c.code) == 0) return &c;
    return nullptr;
}

struct ShopCfg {
    bool keep, dir;
};
// Read once, on the game's script thread (where the music hooks run).
const ShopCfg* shop_cfg(bool* any)
{
    static ShopCfg cfg[kShopCount];
    static bool done, any_set;
    if (!done) {
        done = true;
        for (int i = 0; i < kShopCount; i++) {
            const char* k = getenv(kShops[i].keep_key);
            const char* d = getenv(kShops[i].dir_key);
            cfg[i].keep = k && *k && strcmp(k, "0") != 0;
            cfg[i].dir = d && *d;
            any_set = any_set || cfg[i].keep || cfg[i].dir;
        }
    }
    if (any) *any = any_set;
    return cfg;
}

bool shops_any()
{
    bool any = false;
    shop_cfg(&any);
    return any;
}

// The settings, once in the log (only when one is set).
void shops_describe()
{
    static bool said;
    if (said || !shops_any()) return;
    said = true;
    const ShopCfg* cfg = shop_cfg(nullptr);
    char line[512];
    size_t o = 0;
    line[0] = 0;
    for (int i = 0; i < kShopCount && o < sizeof line; i++) {
        const char* what = cfg[i].keep ? (cfg[i].dir ? "the music that plays goes on (its folder is not used)"
                                                     : "the music that plays goes on")
                         : cfg[i].dir ? "its own folder"
                                      : "the game's own music";
        const int w = snprintf(line + o, sizeof line - o, "%s%s: %s", i ? "; " : "", kShops[i].name, what);
        if (w < 0) break;
        o += (size_t)w;
    }
    fprintf(stderr, "[music] GT Mode shops and the car reward screen: %s\n", line);
}

// [shops2] Screens whose music comes only once they have loaded, watched from a held fade on (any thread reads it:
// gt5_music_path_seen runs on the game's file thread).
enum { kWatchGtAuto = 1, kWatchReward = 2 };
std::atomic<int> s_watch{0};
const int kLoadWaitMs = 8000;   // a watched screen seen loading: the music plays on this long at most for its music

int watch_for(double fsecs)
{
    const ShopCfg* cfg = shop_cfg(nullptr);
    int w = 0;
    if (cfg[kShopGtAuto].keep && fsecs > 2.5 && fsecs < 3.5) w |= kWatchGtAuto;
    if (cfg[kShopReward].keep && fsecs > 0.5 && fsecs < 1.5) w |= kWatchReward;
    return w;
}

// [shops2] How long a held fade of the player's menu music lets it play on before it fades out and waits (ms of
// music). No shop set to keep the music: not at all (it fades out at once, as the game's own fade starts at once;
// the stream stays open for a shop's folder). Else a second, as before; a second and a half for the fade of a
// kept screen that loads before its music (GT Auto's music kept and the game's 3 s fade, which GT Mode makes as GT
// Auto starts loading; the reward screen's kept and its 1 s fade), so that the load's first files
// (gt5_music_path_seen) can say which screen it is before the music fades, and a reward jingle that comes within
// it (Keroppi's came within about that) needs no sign at all.
int hold_wait_ms(double fsecs)
{
    const ShopCfg* cfg = shop_cfg(nullptr);
    bool keep = false;
    for (int i = 0; i < kShopCount; i++) keep = keep || cfg[i].keep;
    if (!keep) return 0;
    return watch_for(fsecs) ? 1500 : 1000;
}

// The race as gt5_telemetry.cpp last read it (any thread; it takes the telemetry's own lock).
int race_probe(void)
{
    Gt5CarState st;
    const bool got = gt5_car_state_read(&st) && (st.valid & GT5T_LAP);
    // [finish4] The final lap is watched (finish_at_line only): when the car's data stops coming there, and when it
    // comes back, one line each (at most 6 a session). The telemetry reads the player's car from its human driver's
    // update; if the game hands the car to its own driver at the line, this is where it shows. A pause looks the
    // same, so it is only logged, never taken as the finish.
    static bool fin_watch = false, fin_gap = false;
    static int gap_lines = 0;
    static uint32_t fin_clock = 0;
    if (!got) {
        if (fin_watch && !fin_gap && finish_at_line()) {
            fin_gap = true;
            if (gap_lines < 6) {
                gap_lines++;
                fprintf(stderr, "[music] the final lap's data stopped coming (its clock was at %u ms): the car went over "
                                "the line, or the game paused\n", fin_clock);
            }
        }
        return kRaceUnknown;
    }
    if (fin_gap) {
        fin_gap = false;
        if (gap_lines < 6) {
            gap_lines++;
            fprintf(stderr, "[music] the car's data is back: lap %d, clock %u ms, last lap %u ms, finished %d, total %u ms\n",
                    st.lap, st.lap_time_ms, st.last_lap_ms, st.finished, st.total_any_ms);
        }
    }
    if (st.finished) return kRaceFinished;
    // [finishmusic] GT5_MUSIC_FINISH_AT=line: the game writes the finished flag of the lap record when it ends the
    // race -- the results screen (Keroppi, 7 Dec) -- but the lap counter, the game's own number for the lap the car
    // is on, passes the race's laps as the car goes over the line. The telemetry reads both every frame while the
    // race plays, so the counter passing the total is the earliest "finished" this side can see. It stays passed
    // until the next race resets the record; the runtime's "driving again" reading takes it from there.
    if (finish_at_line() && (st.valid & GT5T_LAPS_TOTAL) && st.lap > st.laps_total) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[music] the lap counter passed the race's laps (%d > %d): the finish folder starts at the line\n",
                    st.lap, st.laps_total);
        }
        return kRaceFinished;
    }
    // [finish3] (v0.1.204, Keroppi's report of 7 Dec: a 2-lap Arcade race, "line" set, and the rule above never
    // acted.) More signs of the car going over the line on the final lap, with the counter staying at the total.
    // [finish4] (v0.1.205, Keroppi's v0.1.204 reports) The clock sign fired at the START of a 3-lap race's final lap:
    // the counter moves at the line a moment before the lap clock starts again (lap 3 came with the clock still at
    // 29 s), so the next reading's restart looked like the end of the lap. A lap's clock is now trusted only once it
    // was seen under 5 s in that lap. In his 2-lap race neither sign came at the line, so the lap record's own fields
    // behind the counter are signs too: its raw lap word (or 2.x's short) passing the total, or a total time
    // appearing. While on the final lap, a change of any of them (and of the override) is logged (at most 24 lines).
    // Every sign only well into the lap (5 s) and holds until the counter changes (the next race). One line per
    // counter change (at most 40 a session) says what the counter, the total and the record's fields were.
    // [finish5] (v0.1.207, Keroppi's v0.1.205 report: a 3-lap race where none of the signs above came at the line, the
    // car's data kept coming, and the finish folder started with the game's own finish cue a few seconds later.) Two
    // more things on the final lap. A sign: its clock standing still for 0.3 s over 8 or more readings of the car while
    // the car still moves (its speed or rpm change) -- the lap clock stops at the line; a pause stops the car's data or
    // freezes all of it, so it can't look like this. And for the next report: every word of the lap record that changes
    // once the lap is 10 s old (the clock's own word left out; words that changed more than twice in the first 10 s,
    // or more than 3 times after, are named once and left out), and the clock, speed and rpm every half second from
    // 8 s before the lap's expected end (the last lap's time), at most 40 lines, the finish included.
    if (finish_at_line()) {
        static int seen_lap = -1, lines = 0, dlines = 0;
        static uint32_t seen_ms = 0, seen_last = 0, seen_total = 0;
        static int32_t seen_word = 0, seen_over = 0, seen_max = 0;
        static bool crossed = false, own_clock = false;
        static uint32_t f5_clock = 0, f5_seq = 0;                    // [finish5]
        static double f5_since = 0.0, f5_trace = 0.0;
        static float f5_speed = 0.0f, f5_rpm = 0.0f;
        static bool f5_moved = false;
        static uint32_t rec_prev[192];
        static uint8_t rec_changes[192];
        static int rec_n = 0, rec_lines = 0, trace_lines = 0;
        const bool tot = (st.valid & GT5T_LAPS_TOTAL) != 0;
        const bool final_lap = tot && st.laps_total >= 1 && st.lap == st.laps_total;
        if (st.lap != seen_lap) {
            rec_n = 0;                                               // [finish5] a new lap: watched afresh
            f5_clock = 0;
            f5_trace = 0.0;
            memset(rec_changes, 0, sizeof rec_changes);
            if (lines < 40) {
                lines++;
                fprintf(stderr, "[music] lap counter %d (the race's laps: %s%d; lap clock %u ms, last lap %u ms; record: "
                                "lap word %d, override %d, short %d, total %u ms)\n", st.lap,
                        tot ? "" : "not read, ", tot ? st.laps_total : 0, st.lap_time_ms, st.last_lap_ms, st.lap_word,
                        st.lap_over, st.lap_max, st.total_any_ms);
            }
            seen_lap = st.lap;
            crossed = false;
            own_clock = st.lap_time_ms < 5000;
        } else {
            if (!own_clock && st.lap_time_ms < 5000) {
                own_clock = true;
                seen_ms = st.lap_time_ms;   // this lap's clock from here on
            }
            if (!crossed && final_lap && own_clock && seen_ms > 5000) {
                const bool clock_again = st.lap_time_ms + 1000 < seen_ms;
                const bool new_last = st.last_lap_ms != 0 && st.last_lap_ms != seen_last;
                const bool raw_past = st.lap_word > st.laps_total || st.lap_max > st.laps_total;
                const bool total_set = st.total_any_ms != 0 && seen_total == 0;
                if (clock_again || new_last || raw_past || total_set) {
                    crossed = true;
                    fprintf(stderr, "[music] the final lap (%d of %d) ended: %s; the finish folder starts at the line\n",
                            st.lap, st.laps_total,
                            clock_again ? "its clock started again" : new_last ? "its lap time was written"
                            : raw_past ? "the record's lap went past the race's laps" : "a total race time was written");
                }
            }
            if (final_lap && dlines < 24
                    && (st.lap_word != seen_word || st.lap_over != seen_over || st.lap_max != seen_max
                        || st.total_any_ms != seen_total || st.last_lap_ms != seen_last)) {
                dlines++;
                fprintf(stderr, "[music] final lap record: lap word %d, override %d, short %d, last lap %u ms, total %u ms "
                                "(clock %u ms)\n", st.lap_word, st.lap_over, st.lap_max, st.last_lap_ms, st.total_any_ms,
                        st.lap_time_ms);
            }
            // [finish5] the clock standing still while the car moves
            if (!crossed && final_lap && own_clock && st.lap_time_ms > 5000) {
                if (st.lap_time_ms != f5_clock) {
                    f5_clock = st.lap_time_ms;
                    f5_since = st.host_time;
                    f5_seq = st.seq;
                    f5_speed = st.speed_ms;
                    f5_rpm = st.rpm;
                    f5_moved = false;
                } else {
                    if (fabsf(st.speed_ms - f5_speed) > 0.02f || fabsf(st.rpm - f5_rpm) > 2.0f) f5_moved = true;
                    if (f5_moved && st.host_time - f5_since >= 0.3 && st.seq - f5_seq >= 8) {
                        crossed = true;
                        fprintf(stderr, "[music] the final lap (%d of %d) ended: its clock stopped at %u ms while the car "
                                        "still moves (%.0f km/h); the finish folder starts at the line\n", st.lap,
                                st.laps_total, st.lap_time_ms, st.speed_ms * 3.6f);
                    }
                }
            }
            // [finish5] the lap record's words that change, and the clock near the lap's end (for the next report)
            if (final_lap && own_clock) {
                uint32_t now[192];
                int cw = -1;
                const int n = gt5_lap_record_words(now, 192, &cw);
                if (n > 0) {
                    if (rec_n == n) {
                        const bool learning = st.lap_time_ms < 10000;
                        for (int i = 0; i < n; i++) {
                            if (i == cw || now[i] == rec_prev[i] || rec_changes[i] == 255) continue;
                            rec_changes[i]++;
                            if (learning) {
                                if (rec_changes[i] > 2) rec_changes[i] = 255;   // busy from the start: never logged
                                continue;
                            }
                            if (rec_lines >= 48) continue;
                            rec_lines++;
                            if (rec_changes[i] > 3) {
                                rec_changes[i] = 255;
                                fprintf(stderr, "[music] final lap record +0x%03X keeps changing (now %08X): left out\n",
                                        i * 4, now[i]);
                            } else {
                                fprintf(stderr, "[music] final lap record +0x%03X: %08X -> %08X (clock %u ms, %.0f km/h)\n",
                                        i * 4, rec_prev[i], now[i], st.lap_time_ms, st.speed_ms * 3.6f);
                            }
                        }
                    }
                    memcpy(rec_prev, now, 4 * (size_t)n);
                    rec_n = n;
                }
                const bool near_end = st.last_lap_ms ? st.lap_time_ms + 8000 > st.last_lap_ms : st.lap_time_ms > 20000;
                if (near_end && trace_lines < 40 && st.host_time - f5_trace >= 0.5) {
                    f5_trace = st.host_time;
                    trace_lines++;
                    fprintf(stderr, "[music] final lap: clock %u ms, %.0f km/h, %.0f rpm (car reading %u)\n",
                            st.lap_time_ms, st.speed_ms * 3.6f, st.rpm, st.seq);
                }
            }
        }
        seen_ms = st.lap_time_ms;
        seen_last = st.last_lap_ms;
        seen_word = st.lap_word;
        seen_over = st.lap_over;
        seen_max = st.lap_max;
        seen_total = st.total_any_ms;
        fin_watch = final_lap && own_clock && st.lap_time_ms > 5000 && !crossed;
        fin_clock = st.lap_time_ms;
        if (crossed) return kRaceFinished;
    }
    return kRaceDriving;
}

// The game's script thread only (MMusic is driven from the scripts): no lock.
uint32_t s_own_obj;     // the MMusic that plays the player's music (the one the group names go to)
int s_last_sit = -1;    // the situation the runtime last took
bool s_finish_held;     // [finish2] the game's fade at the finish was left out; the finish folder plays
bool s_hold;            // [bspec] the game's instant fade of the race music was held: is its fanfare next?
bool s_fanfare_finish;  // [bspec] the finish folder came with the fanfare, in a race with no car data
bool s_in_play;         // [shops] inside MMusic::play (its own stop of the last song may fade it: never held)
bool s_shop_hold;       // [shops] the game's fade of the player's menu music was held: is a shop's music next?
bool s_own_live;        // [shops] the player's music stream is still open (its fade held; no play of it since)
int s_shop_cur = -1;    // [shops] the shop whose music the player's took over (kShop*), or -1
bool s_flow_asked;      // [flow] the game names its choices itself (the player's music is chosen in its options)

// [bspec] The race the fanfare finished is still on: a race view was drawn in the last 2 s (the results are drawn
// over the race). Not known (no race camera found): no, so the game's next music of its own ends the finish folder
// rather than staying left out.
bool fanfare_race_on()
{
    const long long age = gt5_race_view_age_ms();
    return age >= 0 && age < 2000;
}

// [flow] What the game's own music that starts now is for: nothing was chosen in its options, so it names no choice.
int flow_sit(const char* code)
{
    if (const ShopCode* c = shop_code(code))
        if (!c->menu_too) return kShops[c->shop].sit;
    if (strncmp(code, "GT5_Goal", 8) == 0) { s_last_sit = kSitRace; return kSitFinish; }
    const long long age = gt5_race_view_age_ms();
    if (race_probe() != kRaceUnknown || (age >= 0 && age < 700)) { s_last_sit = kSitRace; return kSitRace; }
    if (s_last_sit == kSitRace) { s_last_sit = kSitPostrace; return kSitPostrace; }   // the first one after a race
    return kSitMenu;
}

// [finish2] The game's own music (another MMusic than the player's) starts while the finish folder plays: left out
// while the race still reads finished (its finish fanfare; only where `may_skip`), else the finish folder makes way.
// 1 = leave it out.
int own_music_starts(const char* what, bool may_skip)
{
    if (!s_finish_held) return 0;
    if (may_skip && (race_probe() == kRaceFinished || (s_fanfare_finish && fanfare_race_on()))) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[music] race finished: the game's own finish music ('%s') is left out\n", what);
        }
        return 1;
    }
    s_finish_held = false;
    s_fanfare_finish = false;
    music_host_finish_end();
    return 0;
}

// The game starts its own music (not the player's): in a race (the probe sees the player's car) that is race music,
// for the "after a race" choice below (the game names no group for its own music). Off the race it used to count as
// menu music; [aftermusic] it still does, except right after a race: the fanfare at the finish, the results and
// whatever the game plays before the player's music comes back leave "a race was just run" standing, so the next
// 'quick_before' is the after-race folder (and 'menu', 'racing' or 'slideshow' put it right as before).
void own_music_seen(const char* what)
{
    // The game's finish fanfare ('GT5_Goal_Win1', 'GT5_Goal_Win2' in players' logs) says a race was finished
    // wherever the probe reads nothing (B-Spec with the game's own race music names no group of ours at all).
    if (race_probe() != kRaceUnknown || strncmp(what, "GT5_Goal", 8) == 0) {
        s_last_sit = kSitRace;
        return;
    }
    if (s_last_sit == kSitRace) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[music] the game's own music ('%s') after a race: the race still counts, so the screen "
                            "before a race plays the after-race folder when it comes next\n", what);
        }
        return;
    }
    s_last_sit = kSitMenu;
}

// [gameskip] The game's own music: its MMusic object, the code's TOC, the library's stop; and the key's wish.
std::atomic<uint32_t> s_game_obj{0}, s_game_kind{0};      // its address, and its first word (the class), to know it is still one
std::atomic<int> s_skip_want{0};
uint32_t s_game_toc, s_voice_stop;
uint32_t be32(uint32_t ea)
{
    const unsigned char* p = vm_base + ea;
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
// The song that plays, when the scripts wait to hear of its end; else 0.
uint32_t game_song()
{
    const uint32_t o = s_game_obj.load();
    if (!o || !s_voice_stop || be32(o) != s_game_kind.load() || vm_base[o + 0x60] || be32(o + 0x64) == be32(o + 0x68)) return 0;
    return be32(o + 0x4C);
}
// Asked by a key, a pad's or a wheel's button (any thread): 1 = it will be done.
int game_skip_ask()
{
    if (!game_song()) return 0;
    s_skip_want.store(1);
    return 1;
}
void game_music_seen(ppu_context* ctx)
{
    const uint32_t o = (uint32_t)ctx->gpr[3];
    if (o < 0x10000u || o > 0xFFFFFF00u || o == s_game_obj.load()) return;
    static bool looked;
    if (!looked) {
        looked = true;
        // MMusic::stop: "stw r0, 0x4C(r30)" and then its call of the library (1.00; 2.11; 2.17).
        static const uint32_t kStops[] = {0x00AA7924, 0x00971308, 0x0097344C};
        for (const uint32_t at : kStops) {
            const uint32_t w = be32(at);
            if (be32(at - 4) != 0x901E004Cu || (w & 0xFC000003u) != 0x48000001u) continue;
            s_voice_stop = at + (uint32_t)((int32_t)(w << 6) >> 6 & ~3);
            break;
        }
        s_game_toc = (uint32_t)ctx->gpr[2];
        fprintf(stderr, s_voice_stop ? "[music] the game's own songs can be skipped (%08X)\n"
                                     : "[music] the game's own songs can't be skipped on this version\n", s_voice_stop);
        if (s_voice_stop) music_host_set_game_skip(game_skip_ask);
    }
    s_game_kind.store(be32(o));
    s_game_obj.store(o);
}

// [bspec] The held fade (gt5_pre_music_fadeout) was not the finish's: the runtime stops the music as the game's fade
// would have.
void hold_drop()
{
    if (!s_hold) return;
    s_hold = false;
    music_host_hold_end();
}

// [shops] The game starts music of its own (fadeinDirect, `code`) while the player's music stream is still open
// (s_own_live). 1 = it is a shop's with a setting and is left out; 0 = it plays, and the player's music fades out
// as the game's fade would have.
int shop_music(const char* code)
{
    const bool after_hold = s_shop_hold;
    s_shop_hold = false;
    s_watch.store(0);
    const ShopCode* sc = shop_code(code);
    if (sc) {
        const Shop& sh = kShops[sc->shop];
        const ShopCfg& cfg = shop_cfg(nullptr)[sc->shop];
        static bool said_take[kShopCount], said_none[kShopCount], said_empty[kShopCount];
        if (cfg.keep || cfg.dir) {
            if (music_host_shop(sh.sit, cfg.keep ? 1 : 0)) {
                s_shop_cur = sc->shop;
                if (!said_take[sc->shop]) {
                    said_take[sc->shop] = true;
                    if (cfg.keep)
                        fprintf(stderr, "[music] %s: the game's own music for it ('%s') is left out; your music plays on "
                                        "(%s=1)\n", sh.name, code, sh.keep_key);
                    else
                        fprintf(stderr, "[music] %s: the game's own music for it ('%s') is left out; %s plays\n",
                                sh.name, code, sh.dir_key);
                }
                return 1;
            }
            if (!said_empty[sc->shop]) {
                said_empty[sc->shop] = true;
                fprintf(stderr, "[music] %s: none of your music to play there (%s): the game's own ('%s') plays\n",
                        sh.name, cfg.keep ? "it had stopped" : "no music in its folder, the menu folder or GT5_MUSIC_DIR",
                        code);
            }
        } else if (!said_none[sc->shop]) {
            said_none[sc->shop] = true;
            fprintf(stderr, "[music] %s: no setting of its own, so the game's own music for it ('%s') plays\n", sh.name,
                    code);
        }
    } else if (after_hold) {
        static int lines;
        if (lines < 8) {   // for players' logs: a release whose shop music has other codes shows them here
            lines++;
            fprintf(stderr, "[music] the game's own music ('%s') right after your menu music: not a shop's, so yours "
                            "fades out\n", code);
        }
    }
    s_shop_cur = -1;
    music_host_shop_end();
    return 0;
}

// [shops] The settings need the player's own music: said once when one is set and the shop's music comes without
// it (GT5_MUSIC unset, or the menus set to the game's own music in its options).
void shop_without_own(const char* code)
{
    static bool said;
    if (said || !shops_any()) return;
    const ShopCode* sc = shop_code(code);
    if (!sc || sc->menu_too) return;   // the dealer's songs are menu songs too: no sign of a shop here
    const ShopCfg& cfg = shop_cfg(nullptr)[sc->shop];
    if (!cfg.keep && !cfg.dir) return;
    said = true;
    fprintf(stderr, "[music] %s: its setting needs your own menu music playing as the shop opens (GT5_MUSIC=1, and "
                    "the menus set to it in the game's options); it wasn't, so the game's own music for the shop ('%s') "
                    "plays\n", kShops[sc->shop].name, code);
}

// A guest string for the log (up to 31 bytes; "?" when it isn't one).
void guest_str(uint32_t ea, char* out, size_t size)
{
    size_t n = 0;
    if (ea >= 0x10000u && ea <= 0xFFFFFF00u)
        while (n + 1 < size && vm_base[ea + n] >= 0x20 && vm_base[ea + n] < 0x7F) {
            out[n] = (char)vm_base[ea + n];
            n++;
        }
    if (n == 0) out[n++] = '?';
    out[n] = 0;
}

}  // namespace

// [shops3] gt5_modfiles.cpp, as the game has loaded sound_gt/library/bgm.lib (its bytes, read only, on the game's
// file thread). The file, all little-endian: "BGML", -, size, -, the songs' count and place, the groups' count and
// place. A song: 0x30 bytes, the first word its code's place. A group: its name's place, ..., +0x10 how many songs,
// +0x14 their numbers.
extern "C" int gt5_music_library_wanted(void) { return music_on() && s_lib_n.load(std::memory_order_relaxed) == 0; }

extern "C" void gt5_music_library_seen(const unsigned char* p, uint64_t size)
{
    if (!gt5_music_library_wanted() || size < 0x20 || size > 0x400000 || memcmp(p, "BGML", 4) != 0) return;
    const uint32_t len = (uint32_t)size;
    auto u = [&](uint64_t o) -> uint32_t {
        return o + 4 <= len ? (uint32_t)p[o] | (uint32_t)p[o + 1] << 8 | (uint32_t)p[o + 2] << 16 | (uint32_t)p[o + 3] << 24
                            : 0;
    };
    auto text = [&](uint32_t o) -> const char* {
        return o && o < len && memchr(p + o, 0, len - o) ? (const char*)p + o : "";
    };
    const uint32_t songs = u(0x10), songs_at = u(0x14), groups = u(0x18), groups_at = u(0x1C);
    if (!songs || songs > 4096 || !groups || groups > 1024) return;
    auto group = [&](const char* name) -> uint32_t {
        for (uint32_t i = 0; i < groups; i++) {
            const uint32_t g = u(groups_at + 4ull * i);
            if (g && strcmp(text(u(g)), name) == 0) return g;
        }
        return 0;
    };
    auto song = [&](uint32_t g, uint32_t i) -> const char* {
        const uint32_t k = u(g + 0x14ull + 4ull * i);
        return k < songs ? text(u(songs_at + 0x30ull * k)) : "";
    };
    static const char* const kShopGroups[] = {"dealer", "dealer_used", "gtauto", "tuning_shop"};
    const uint32_t menu = group("menu"), menu_n = menu ? u(menu + 0x10ull) : 0;
    char line[512];
    size_t o = 0;
    line[0] = 0;
    int n = 0;
    for (int s = kShopDealer; s <= kShopTuning; s++) {
        const uint32_t g = group(kShopGroups[s]), cnt = g ? u(g + 0x10ull) : 0;
        for (uint32_t i = 0; i < cnt && i < 64 && n < kLibMax; i++) {
            const char* c = song(g, i);
            if (!*c || strlen(c) >= sizeof s_lib_text[0]) continue;
            bool menu_too = false;
            for (uint32_t m = 0; m < menu_n && m < 1024 && !menu_too; m++) menu_too = strcmp(song(menu, m), c) == 0;
            strcpy(s_lib_text[n], c);
            s_lib[n].code = s_lib_text[n];
            s_lib[n].shop = s;
            s_lib[n].menu_too = menu_too;
            const bool first = !s_lib_has[s];
            s_lib_has[s] = true;
            n++;
            if (o < sizeof line) {
                const int w = first ? snprintf(line + o, sizeof line - o, "%s%s: %s", o ? "; " : "", kShops[s].name, c)
                                    : snprintf(line + o, sizeof line - o, ", %s", c);
                if (w > 0) o += (size_t)w;
            }
        }
    }
    if (!n) return;
    s_lib_n.store(n, std::memory_order_release);
    fprintf(stderr, "[music] the GT Mode shops' songs in the game's list: %s\n", line);
}

// gt5_telemetry.cpp: 1 = read the car's data (the finish folder needs the race's state; the after-race folder whether
// the game's own music starts in a race).
extern "C" int gt5_music_wanted(void)
{
    if (!music_on()) return 0;
    static int post = -1;
    if (post < 0) {
        const char *e = getenv("GT5_MUSIC_POSTRACE_DIR"), *r = getenv("GT5_MUSIC_RACE_DIR");
        post = (e && *e) || (music_host_nonstop() && r && *r) ? 1 : 0;
    }
    return post || music_host_finish_wanted() ? 1 : 0;
}

// Before MMusic::play(this r3, const char* name r4): 0 = the game's play always runs.
extern "C" int gt5_pre_music_play(ppu_context* ctx)
{
    if (!music_on()) return 0;
    s_in_play = false;
    static bool first = true;
    if (first) {
        first = false;
        music_host_set_race_probe(race_probe);
        fprintf(stderr, "[music] the game's music starts pass here (MMusic::play, toc %08X)\n", (uint32_t)ctx->gpr[2]);
        if (music_host_finish_wanted())   // [finishmusic] which finish start a player's log will show
            fprintf(stderr, "[music] the finish folder starts %s (GT5_MUSIC_FINISH_AT=%s)\n",
                    finish_at_line() ? "at the line, when the lap counter passes the race's laps"
                                     : "at the results screen, as before",
                    finish_at_line() ? "line" : "results");
        shops_describe();
    }
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const uint32_t ea = (uint32_t)ctx->gpr[4];
    hold_drop();                                  // [bspec] music, but no fanfare, after the held fade
    char name[16];
    size_t n = 0;
    if (ea >= 0x10000u && ea <= 0xFFFFFF00u)
        while (n < sizeof name && vm_base[ea + n] != 0) {
            name[n] = (char)vm_base[ea + n];
            n++;
        }
    if (n > 0 && n < sizeof name) {               // none of ours is longer: else a track name of the game's own music
        name[n] = 0;
        for (const Group& g : kGroups)
            if (strcmp(name, g.name) == 0) {
                s_own_obj = self;
                s_flow_asked = true;
                if (s_finish_held) {              // the player's music starts again: the finish is over
                    s_finish_held = false;
                    s_fanfare_finish = false;
                    music_host_finish_end();      // a situation the runtime takes selects anew anyway
                }
                int sit = g.sit;
                const bool after = sit == kSitPrerace && (s_last_sit == kSitRace || s_last_sit == kSitPostrace);
                if (after) {
                    sit = kSitPostrace;
                    static bool said;
                    if (!said) {
                        said = true;
                        fprintf(stderr, "[music] back on the screen before a race after one: the after-race folder plays\n");
                    }
                }
                if (s_own_live) {                 // [shops] the stream held open: play() ends it, or it plays on
                    s_own_live = false;
                    s_shop_hold = false;
                    s_watch.store(0);
                    const int was = s_shop_cur;
                    s_shop_cur = -1;
                    const int r = music_host_shop_return(sit);
                    if (r) {
                        s_last_sit = sit;
                        static bool said[2];
                        if (!said[r == 2]) {
                            said[r == 2] = true;
                            if (r == 2)   // [shops2] the shop's folder fades over to the menu folder: no cut
                                fprintf(stderr, "[music] back from a GT Mode screen (%s): its music fades out and your "
                                                "menu music fades in; the game's new start of it ('%s') is left out\n",
                                        was >= 0 ? kShops[was].name : "?", g.name);
                            else
                                fprintf(stderr, "[music] back from a GT Mode screen (%s): your menu music played on "
                                                "there and goes on; the game's new start of it ('%s') is left out\n",
                                        was >= 0 ? kShops[was].name : "?", g.name);
                        }
                        return 1;                 // the stream that plays stays the game's (its handle never let go)
                    }
                }
                s_last_sit = sit;                 // taken or not (the game's choice may be its own music)
                music_host_situation(sit, after ? "quick_before after a race" : g.name);
                s_in_play = true;
                return 0;
            }
    }
    if (self != s_own_obj) {                      // the game's own music: never left out here
        char what[32];
        guest_str(ea, what, sizeof what);
        own_music_seen(what);
        own_music_starts("play", false);
        if (music_host_nonstop_live()) {          // [flow] the game's own choice of music: no two at once
            fprintf(stderr, "[music] nonstop: the game plays its own ('%s'), yours waits\n", what);
            music_host_nonstop_quiet(1);
        }
        if (s_own_live && (s_shop_hold || s_shop_cur >= 0)) {   // [shops] other music: the player's fades out
            s_shop_hold = false;
            s_watch.store(0);
            s_shop_cur = -1;
            music_host_shop_end();
        }
    }
    s_in_play = true;
    return 0;
}

// [finish2] Before MMusic::fadeout(this r3, float seconds f1): the game fading the player's music out while the race
// is finished (at the finish line) hands the finish to the runtime, and the game's fade is left out (1). The
// function returns nothing its callers use (the script thunk and MMusic::stop overwrite r3 after the call).
// [bspec] With no car data in this race, an instant fade (the one before the game's finish fanfare) is held instead,
// and gt5_pre_music_fadein decides what it was.
extern "C" int gt5_pre_music_fadeout(ppu_context* ctx)
{
    if (!music_on()) return 0;
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (!self || self != s_own_obj) return 0;
    if (music_host_nonstop()) return 0;           // [flow] it fades silence
    if (s_finish_held || s_hold) return 1;        // a second fade of the same finish (or of the one held)
    if (!s_in_play && shops_any()) {              // [shops] play() fading its last song out is never held
        if (s_shop_hold) return 1;                // a second fade of the one held
        const double fsecs = ctx->fpr[1];
        if (!s_own_live && fsecs >= 0.01 && music_host_shop_hold(hold_wait_ms(fsecs))) {
            s_shop_hold = true;
            s_own_live = true;
            s_shop_cur = -1;
            s_watch.store(watch_for(fsecs));      // [shops2] a kept screen that loads first may say so
            return 1;
        }
    }
    if (!music_host_finish_wanted()) return 0;
    const int state = race_probe();
    if (music_host_finish_take(state)) {
        s_finish_held = true;
        return 1;
    }
    if (state != kRaceUnknown) return 0;          // [bspec] the car is seen: as before
    const double secs = ctx->fpr[1];
    const bool instant = secs >= 0.0 && secs < 0.01;
    if (instant && music_host_finish_hold()) {
        s_hold = true;
        return 1;
    }
    if (!instant && music_host_current_situation() == kSitRace) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[music] the game fades the race music out over %.2f s with no driver's data: not its finish "
                            "cue (that fade takes no time), so left to the game\n", secs);
        }
    }
    return 0;
}

extern "C" void gt5_hook_music_fadeout(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6)
{
    (void)ctx; (void)r3; (void)r4; (void)r5; (void)r6;
}

// [finish2] Before MMusic::fadeinDirect(this r3, const char* code r4, float seconds f1): how SoundUtil starts the
// game's own music (__BGMFadeinGroup), its finish fanfare too. Returns nothing its caller uses.
extern "C" int gt5_pre_music_fadein(ppu_context* ctx)
{
    if ((uint32_t)ctx->gpr[3] != s_own_obj) game_music_seen(ctx);   // [gameskip]
    if (!music_on()) {
        if (shops_any()) {                        // [shops] the settings need the player's own music
            char c[32];
            guest_str((uint32_t)ctx->gpr[4], c, sizeof c);
            shop_without_own(c);
        }
        return 0;
    }
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (self == s_own_obj) return 0;
    char code[32];
    guest_str((uint32_t)ctx->gpr[4], code, sizeof code);
    own_music_seen(code);
    if (music_host_nonstop()) {                   // [flow] yours instead, from the folder for this moment
        static const bool told = (music_host_set_race_probe(race_probe), true);   // (MMusic::play may never come)
        (void)told;
        const ShopCode* sc = shop_code(code);
        const bool stay = sc && !sc->menu_too && shop_cfg(nullptr)[sc->shop].keep;   // the shop's _KEEP: what plays goes on
        const int sit = stay ? kSitMenu : flow_sit(code);
        if ((!music_host_nonstop_live() || (!stay && (!s_flow_asked || sit >= kSitFinish))) && music_host_nonstop_begin(sit, code)) return 1;
    }
    if (music_host_nonstop_live()) {              // [flow] a shop's song, a fanfare, a jingle: yours plays on
        static int lines;
        if (lines++ < 20) fprintf(stderr, "[music] nonstop: the game's own music ('%s') is left out\n", code);
        return 1;
    }
    if (s_hold) {                                 // [bspec] the game's music right after the held fade: its fanfare
        s_hold = false;
        if (!music_host_finish_fanfare()) return 0;   // the runtime had let go of it already: the game's music plays
        s_finish_held = true;
        s_fanfare_finish = true;
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[music] B-Spec race finished: the game's finish fanfare ('%s') is left out and the finish "
                            "folder plays%s\n", code,
                    finish_at_line() ? "; GT5_MUSIC_FINISH_AT=line can't start it earlier here: with no driver's data "
                                       "the fanfare is the first sign of the finish there is"
                                     : "");
        }
        return 1;
    }
    if (s_own_live) return shop_music(code);      // [shops] the player's music stream is still open
    shop_without_own(code);                       // [shops] (once) a shop with a setting, but none of the player's music
    if (!s_finish_held) return 0;
    return own_music_starts(code, true);
}

extern "C" void gt5_hook_music_fadein(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6)
{
    (void)ctx; (void)r3; (void)r4; (void)r5; (void)r6;
}

// After it: [shops] out of MMusic::play again.
extern "C" void gt5_hook_music_play(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6)
{
    (void)ctx; (void)r3; (void)r4; (void)r5; (void)r6;
    s_in_play = false;
}

// [gameskip] Once a pass of the game's vblank thread (gt5_ticks.cpp).
extern "C" void gt5_music_tick(void)
{
    static uint32_t s_gone;                       // the voice stopped here, until the next song's is seen
    static int s_passes;
    if (s_gone) {
        const uint32_t v = be32(s_game_obj.load() + 0x4C);
        if (v && v != s_gone) {
            fprintf(stderr, "[music] next song (key): the game's list went on after %d passes\n", s_passes);
            s_gone = 0;
        } else if (++s_passes > 600) {
            fprintf(stderr, "[music] next song (key): the game started no other song\n");
            s_gone = 0;
        }
    }
    if (!s_skip_want.load(std::memory_order_relaxed)) return;
    s_skip_want.store(0);
    const uint32_t voice = s_gone ? 0 : game_song();
    if (!voice) return;
    s_gone = voice;
    s_passes = 0;
    ppu_guest_call_ct(s_voice_stop, s_game_toc, voice, 0, 0, 0, 0, 0, 0, 0);
}

// [musicnext] The key was pressed (the window's thread): the folder that plays goes on with its next song, or the
// game's own list does. 0: no song that can be skipped.
extern "C" int gt5_music_next_song(void)
{
    return music_host_skip_song(1);
}
// [musicprev] (Keroppi, 16 Dec) Shift with that key, or GT5_MUSIC_PREV_KEY: the song before, as a wheel's songprev=.
extern "C" int gt5_music_prev_song(void)
{
    return music_on() ? music_host_skip_song(-1) : 0;
}

// [shops2] gt5_modfiles.cpp's hook on the game's path lookup (any thread): nonzero while a held fade of the player's
// menu music watches for a kept screen loading; only then does the hook pass the paths on.
extern "C" int gt5_music_path_watch(void)
{
    return s_watch.load(std::memory_order_relaxed);
}

// [shops2] A path the game looks up while a held fade watches (lower case, '/' between parts, as gt5_modfiles.cpp
// makes them). GT Auto is the gtauto project (projects/gt5/gtauto...), which starts loading about a second after
// GT Mode's fade and a second or more before GT Auto asks for its music; the reward screen's car is shown by the
// scene script menu_gift_car01. Seen, the music plays on through the load (kLoadWaitMs at most) and the screen's
// music request keeps it as before.
extern "C" void gt5_music_path_seen(const char* path)
{
    const int w = s_watch.load();
    if (!w || !path) return;
    struct Sign {
        int bit;
        const char* text;
        bool part;          // true: a path part that starts with `text`; false: `text` anywhere in the path
        int shop;
    };
    static const Sign kSigns[] = {
        {kWatchGtAuto, "gtauto", true, kShopGtAuto},
        {kWatchReward, "gift_car", false, kShopReward},
    };
    for (const Sign& s : kSigns) {
        if (!(w & s.bit)) continue;
        bool hit = false;
        if (!s.part)
            hit = strstr(path, s.text) != nullptr;
        else
            for (const char* p = path; *p && !hit; p = strchr(p, '/') ? strchr(p, '/') + 1 : p + strlen(p))
                hit = strncmp(p, s.text, strlen(s.text)) == 0;
        if (!hit) continue;
        if (!(s_watch.fetch_and(~s.bit) & s.bit)) continue;   // another thread took it
        music_host_shop_wait_more(kLoadWaitMs);
        static std::atomic<bool> said[kShopCount];
        if (!said[s.shop].exchange(true))
            fprintf(stderr, "[music] %s is loading (%s): your music plays on while it does\n", kShops[s.shop].name,
                    path);
    }
}
