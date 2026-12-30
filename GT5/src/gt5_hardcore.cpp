// gt5_hardcore.cpp - the hardcore career (GT5_HARDCORE, the mod "Hardcore career"). Off: nothing is touched.
//
// One switch, three rules, each kept by the game itself, because gt5_modfiles.cpp hands its own files here as they were loaded and
// gt5_hardcore.h changes them in the game's memory:
//   - A-Spec races: TCS, ASM, active steering, driving line and skid recovery are fixed off, as in the races that have their own
//     rules. ABS stays the player's choice.
//   - No Restart in the pause menu of a race. Leaving the race is still there.
//   - A car sells for nothing: the garage says that it cannot be sold and offers to remove it.
// The autopilot does not take the wheel either (gt5_autopilot.cpp).
//
// Read as each file is loaded: a race's rules with the next event page, the pause menu with the next race, the garage when GT Mode
// opens again. Repairs need no rule: the game's overhaul, chassis repair, oil and wash cost credits already and nothing in the port
// gives them for free; what a crash bends is not kept after the race, so there is nothing to pay for.
#include <stdint.h>
#include <stdio.h>

#include <atomic>
#include <mutex>
#include <set>
#include <string>

#include "gt5_hardcore.h"

extern "C" int gt5_setting_bool(const char* key, int def);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

extern "C" int gt5_hardcore_wanted(void) { return gt5_setting_bool("GT5_HARDCORE", 0) ? 1 : 0; }
extern "C" int gt5_hardcore_found(void) { return gt5_ppu_hook_in_build("modfile_load", nullptr, nullptr) ? 1 : 0; }

// A file of the game lies at buf (its path in small letters): what the rules need is changed there.
extern "C" void gt5_hardcore_apply(const char* key, unsigned char* buf, uint64_t size)
{
    const int n = hardcore::file(key, buf, (size_t)size);
    if (n < 0) return;
    static std::mutex mu;
    static std::set<std::string> said;
    std::lock_guard<std::mutex> l(mu);
    if (!said.insert(key).second) return;
    if (n) fprintf(stderr, "[hardcore] %s: %d change(s)\n", key, n);
    else fprintf(stderr, "[hardcore] %s: not the file this knows, the game's own rules stay\n", key);
}
