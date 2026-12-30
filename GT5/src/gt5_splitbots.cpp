// gt5_splitbots.cpp - opponents in Arcade Mode's 2P Split Screen (GT5_SPLIT_BOTS=N, 1 to 14; off as delivered).
//
// The game's script makes that race with two entries and nothing to fill it up. With the setting on at the start of the game, a changed
// copy of the player's own script is used (what is changed and why: gt5_splitbots.h): gt5_modfiles.cpp loads the script once with the
// game's own load function, writes the copy to gt5own in the game's data folder, and answers the game with that place when it opens the
// script. With the setting off the folder is removed and the game opens its own.
//
// The number can change while the game runs: the script asks for it at every split race (gt5_onemake.cpp, which already sees the two
// fields it goes through). Turning it on for the first time needs a restart, because the script is read once.
//
// Only this one kind of race: split screen over the network and all others go other ways in the script.
//
// Log: [split-bots].
#include "gt5_splitbots.h"

#include <stdio.h>
#include <stdlib.h>

#include <atomic>

#include "../settings/gt5_settings.h"

extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" void ps3_on_loaded(void (*fn)(void));

namespace {

std::atomic<int> s_now{0};      // how many, now
std::atomic<int> s_start{0};    // how many at the start: 0 = the script stays as it is
std::atomic<int> s_races{0};

void changed(const char*, const char*, const char*, void*)
{
    const int n = gt5_setting_int("GT5_SPLIT_BOTS", 0);
    s_now = n < 0 ? 0 : n > splitbots::kMost ? splitbots::kMost : n;
}

void loaded()
{
    const char* const c = getenv("GT5_COLLECT");
    if (c && atoi(c) != 0) return;
    gt5_settings_on_change("GT5_SPLIT_BOTS", changed, nullptr);
    changed(nullptr, nullptr, nullptr, nullptr);
    s_start = s_now.load();
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// The F1 menu's row: the version of the game has the hooks.
extern "C" int gt5_splitbots_found(void)
{
    static const bool in = gt5_ppu_hook_in_build("modfile_load", nullptr, nullptr) && gt5_ppu_hook_in_build("modfile_alias", nullptr, nullptr);
    return in ? 1 : 0;
}

extern "C" int gt5_splitbots_wanted(void) { return s_start.load(std::memory_order_relaxed); }

// The changed script; false: the player's own stays.
bool gt5_splitbots_script(const unsigned char* d, uint64_t size, std::vector<uint8_t>* out)
{
    if (const char* const why = splitbots::change(d, (size_t)size, s_start, out)) {
        fprintf(stderr, "[split-bots] no opponents in split screen: %s\n", why);
        return false;
    }
    return true;
}

// The copy is in its place (gt5_modfiles.cpp).
void gt5_splitbots_ready()
{
    unsigned at;
    const bool live = gt5_ppu_hook_in_build("onemake_type", &at, nullptr) != 0;
    if (live) gt5_setting_set_apply("GT5_SPLIT_BOTS", GT5_APPLY_LIVE);
    fprintf(stderr, "[split-bots] %d opponents in split screen%s\n", s_start.load(), live ? "" : " (another number: after a restart)");
}

// gt5_onemake.cpp, after the script wrote generate_type: entry_num, when it is the split race's question, with the answer in its place.
bool gt5_splitbots_answer(uint32_t entry_num, uint32_t* out)
{
    if (!s_start.load(std::memory_order_relaxed) || !splitbots::answer(entry_num, s_now, out)) return false;
    if (s_races.fetch_add(1) < 20) fprintf(stderr, "[split-bots] a split race is made, with %u opponents\n", (unsigned)(*out - splitbots::kMark));
    return true;
}
