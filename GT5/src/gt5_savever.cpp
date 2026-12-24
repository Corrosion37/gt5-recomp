// gt5_savever.cpp - a save from a later version of the game than the 1.00 code that runs it (Day_dreamer1217,
// Discord #bug-reports, 11 Dec 2026).
//
// What happens [V = seen, I = inferred]:
//   A save copied in from RPCS3 is usually from an updated game (2.11 or 2.17), while the port runs the disc's 1.00
//   until the player changes the version (launcher, Help > Game version and DLC). 1.00 reads a plain 2.11 save: its
//   header's first word is 0xF9, as 1.00's own [V: his US 2.11 save]. (A save of 2.11 with the Master Mod starts 0xFA;
//   1.00 does not read that one and starts a new game, which its first autosave writes over the file [V: dd1211 d1].)
//   The career, the credits and the cars show and Arcade works, but going into GT Mode the 1.00 scripts meet the 2.xx
//   data and a script list holds text where an object belongs: "[null-call] ... near lr=0x00B8095C" with r3 = the
//   text ("GTMo", "t_sp"), more null calls after it, and from then on GT Mode takes no input from the pad or the
//   keyboard [V: his play.err of 11 Dec 15:29 and 22:29, the code of Asia 1.00 with his 2.11 save]. A save of Asia
//   2.01 on 1.00 went into GT Mode and took input [V: dd1211 d2], so not every later save stops it [I: what 2.11 adds,
//   such as the GT Academy tables and gifts of kinds 1.00 has no category for, is what the scripts trip over].
//
// How a save shows its version [V on the saves at hand: Europe 1.00 (two), Asia 2.01, Europe 2.11 + Master Mod and
// US 2.11]: the second block of savedata\<title>-GAME\GT5.0 is the game's SQLite database. 1.00's has the tables t_log
// and t_actionlog and no t_seasonal_event; each 2.xx save has t_seasonal_event, and the 2.11 ones also t_academy_event
// and t_key_value. A table's name is plain text in the database's list of its tables (sqlite_master).
//
// What this does: on the 1.00 code only (Europe or Asia 1.00), once the game's title id is known (the runtime reads
// PARAM.SFO after the ps3_on_loaded functions, so a small thread waits for it), it reads the save the game is going to
// load (PS3_GAMEDATA_ROOT, else .\gamedata, then dev_hdd0\home\00000001\savedata\<title id>-GAME\GT5.0) and, when its
// database has t_seasonal_event, says so: one line in the log, and a notice on the screen for 30 seconds. It only
// reads: the save is never changed, and nothing else is either. Not in the collect pass (GT5_COLLECT).
//
// Log:
//   [save] the save the game loads (savedata\<dir>\GT5.0) is from a later version of the game than 1.00 ...
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "gt5_find.h"

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" const char* cellGame_get_title_id(void);
extern "C" void gt5_menu_notice(int id, const char* en, const char* zh, unsigned ms);   // runtime/settings/gt5_menu.h

namespace {

const int kNoticeHud = 2;                 // GT5_NOTICE_HUD (runtime/settings/gt5_menu.h)
const char kPlaceholder[] = "BLES00000";  // cellGame's title id until it has read PARAM.SFO
const long kMaxSave = 64L << 20;          // a GT5.0 is well under 1 MB; anything bigger is not one

uint32_t be32(const unsigned char* p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

bool has(const unsigned char* b, size_t n, const char* text)
{
    const size_t k = strlen(text);
    return std::search(b, b + n, (const unsigned char*)text, (const unsigned char*)text + k) != b + n;
}

// The save's database (its second block) when the file is laid out as a GT5.0 is; empty when it is not.
bool database(const std::vector<unsigned char>& f, size_t* at, size_t* len)
{
    if (f.size() < 32) return false;
    const uint64_t n1 = be32(&f[8]), n2 = be32(&f[12]);
    if (n2 < 26 || 32 + n1 + n2 > f.size()) return false;
    const unsigned char* b = &f[32 + n1];
    if (b[0] != 0x0E || memcmp(b + 10, "SQLite format 3", 16) != 0) return false;
    *at = (size_t)(32 + n1);
    *len = (size_t)n2;
    return true;
}

void check()
{
    std::string tid;
    for (int i = 0; i < 600; i++) {   // up to a minute; the title id normally comes within milliseconds
        const char* t = cellGame_get_title_id();
        if (t && *t && strcmp(t, kPlaceholder) != 0) { tid = t; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (tid.empty() || tid.size() > 16) return;
    const char* root = getenv("PS3_GAMEDATA_ROOT");
    const std::string dir = tid + "-GAME";
    const std::string path = std::string(root && *root ? root : "./gamedata") + "/dev_hdd0/home/00000001/savedata/" + dir + "/GT5.0";
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return;   // no save yet: the game makes a new one
    std::vector<unsigned char> f;
    if (fseek(fp, 0, SEEK_END) == 0) {
        const long n = ftell(fp);
        if (n > 0 && n <= kMaxSave && fseek(fp, 0, SEEK_SET) == 0) {
            f.resize((size_t)n);
            if (fread(f.data(), 1, f.size(), fp) != f.size()) f.clear();
        }
    }
    fclose(fp);
    size_t at = 0, len = 0;
    if (!database(f, &at, &len)) return;
    const unsigned char* db = &f[at];
    if (!has(db, len, "t_seasonal_event")) return;   // 1.00's own save (or one it can use)
    std::string what = "t_seasonal_event";
    if (has(db, len, "t_academy_event")) what += ", t_academy_event";
    fprintf(stderr, "[save] the save the game loads (savedata\\%s\\GT5.0) is from a later version of the game than this one, %s: "
                    "its database has tables 1.00 does not have (%s). 1.00 shows its progress, but GT Mode may stop taking "
                    "input. Bring the game to the version the save is from (RPCS3's game list shows it): launcher, ? > "
                    "Game version. The save is not changed by this check.\n",
            dir.c_str(), gt5_find_release_name(), what.c_str());
    gt5_menu_notice(kNoticeHud,
                    "This save needs a game update.", "此存档需要游戏更新。",
                    30000);
}

void loaded()
{
    const char* c = getenv("GT5_COLLECT");
    if (c && atoi(c) != 0) return;   // the collect pass uses a throwaway save folder
    const int rel = gt5_find_release();
    if (rel != GT5_REL_EU100 && rel != GT5_REL_AS100) return;
    std::thread(check).detach();
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace
