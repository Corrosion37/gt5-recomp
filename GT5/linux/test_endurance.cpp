// test_endurance.cpp -- how long the career's races are: GT5_RACE_LAPS (src/gt5_modevents.cpp [laps]) and GT5_ENDURANCE
// (src/gt5_endurance.cpp). Event files go through the port's own hook of
// the game's file loads (gt5_hook_modfile_load, src/gt5_modfiles.cpp) as the game hands them over, and what comes out is
// compared with what went in.
//
//   test_endurance            made-up event files, no game files needed (check_build.sh)
//   test_endurance mod        the same with a mod on that doubles every race's laps and changes the starts
//   test_endurance FILE...    event files of your own copy (GT5_MODS_DUMP=1 writes them), named
//                             ...aspec_race~r618.xml or .../aspec_race/r618.xml: checked and listed, nothing is written
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "ppu_context.h"

// ---- what the three source files ask of the rest of the port --------------------------------------------------------
static double g_ask;   // GT5_ENDURANCE
static std::string g_laps;   // GT5_RACE_LAPS
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };
extern "C" {
unsigned char* vm_base;
unsigned char g_vm_page_bitmap[65536 / 8];   // vm_pages.h: which pages of the game's memory are there
volatile int g_vm_pages_exact;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
PPU_THREAD_LOCAL ppu_context* g_active_ctx;
extern const gt5_func_entry function_table[] = {{0, nullptr, nullptr}};
extern const uint64_t function_table_count = 0;
double gt5_setting_float(const char* key, double unset) { return !strcmp(key, "GT5_ENDURANCE") && g_ask > 0 ? g_ask : unset; }
size_t gt5_setting_str(const char* key, char* buf, size_t cap)
{
    return (size_t)snprintf(buf, cap, "%s", !strcmp(key, "GT5_RACE_LAPS") ? g_laps.c_str() : "");
}
int gt5_setting_int(const char*, int def) { return def; }
int gt5_hardmode_found(void) { return 0; }
int gt5_hardcore_found(void) { return 0; }
int gt5_ppu_hook_in_build(const char* name, unsigned*, int*) { return !strcmp(name, "modfile_load"); }
int race_cars_events_apply(const char*, unsigned char*, uint64_t) { return 0; }
int race_cars_wanted(void) { return 0; }
int gt5_music_path_watch(void) { return 0; }
void gt5_music_path_seen(const char*) {}
int gt5_music_library_wanted(void) { return 0; }
void gt5_music_library_seen(const unsigned char*, uint64_t) {}
int gt5_heavy_path_watch(void) { return 0; }
void gt5_heavy_path_seen(const char*, size_t) {}
int gt5_rig_path_watch(void) { return 0; }
void gt5_rig_path_seen(const char*) {}
int gt5_texcars_path_watch(void) { return 0; }
void gt5_texcars_path_seen(const char*) {}
int gt5_stdcockpit_on(void) { return 0; }
int gt5_stdcockpit_alias(const char*, char*, size_t) { return 0; }
int gt5_splitbots_wanted(void) { return 0; }
void ps3_freeze_note(int, const char*) {}
void ps3_freeze_file(const char*) {}
void ps3_on_loaded(void (*)(void)) {}
void ps3_indirect_call(ppu_context*) {}
void gt5_hook_modfile_load(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t);
int gt5_endurance_found(void);
}
bool gt5_splitbots_script(const unsigned char*, uint64_t, std::vector<uint8_t>*) { return false; }
void gt5_splitbots_ready() {}
extern "C" int gt5_career_there(void) { return 0; }
extern "C" int gt5_hardcore_wanted(void) { return 0; }
extern "C" void gt5_hardcore_apply(const char*, unsigned char*, uint64_t) {}
std::string gt5_career_races() { return ""; }

static int g_bad;
static void check(bool ok, const char* what, const std::string& more = "")
{
    if (!ok) g_bad++;
    if (!ok || more.empty()) printf("  %s%s%s\n", ok ? "ok    " : "WRONG ", what, more.empty() ? "" : (": " + more).c_str());
}

const uint32_t kPath = 0x00100000, kResult = 0x00101000, kBuf = 0x00200000, kRoom = 0x00400000;

static void be32(uint32_t a, uint32_t v) { for (int i = 0; i < 4; i++) vm_base[a + i] = (unsigned char)(v >> (24 - 8 * i)); }

// The file as the game's load leaves it, with 64 bytes behind it that must stay as they are, through the hook.
static std::string load(const std::string& path, const std::string& text, double ask, uint64_t options = 0)
{
    static ppu_context ctx;
    g_ask = ask;
    memset(vm_base + kResult, 0, 0x3C);
    memcpy(vm_base + kPath, path.c_str(), path.size() + 1);
    memcpy(vm_base + kBuf, text.data(), text.size());
    memset(vm_base + kBuf + text.size(), 0xA5, 64);
    be32(kResult + 0x14, (uint32_t)text.size());
    be32(kResult + 0x20, kBuf);
    gt5_hook_modfile_load(&ctx, kResult, kPath, options, 0);
    for (int i = 0; i < 64; i++)
        if (vm_base[kBuf + text.size() + i] != 0xA5) { check(false, "bytes behind the file written", path); break; }
    return std::string((const char*)vm_base + kBuf, text.size());
}

// Every tag of a file in order, without the space around them: "<race_limit_laps value="60" />" ...
static std::vector<std::string> tags(const std::string& s)
{
    std::vector<std::string> v;
    for (size_t a = s.find('<'); a != std::string::npos; a = s.find('<', a)) {
        const size_t b = s.find('>', a);
        if (b == std::string::npos) break;
        v.push_back(s.substr(a, b + 1 - a));
        a = b;
    }
    return v;
}
static double number(const std::string& tag)
{
    const size_t a = tag.find("=\"");
    return a == std::string::npos ? -1.0 : atof(tag.c_str() + a + 2);
}

struct Race { std::string type, course; double laps = 0, minutes = 0, clock = 0; };
static std::vector<Race> races(const std::string& s)
{
    std::vector<Race> v;
    auto word = [](const std::string& t) { const size_t a = t.find('"'); return t.substr(a + 1, t.rfind('"') - a - 1); };
    for (const std::string& t : tags(s)) {
        if (t == "<event>") v.push_back(Race());
        if (v.empty()) continue;
        Race& r = v.back();
        if (!t.compare(0, 15, "<complete_type ")) r.type = word(t);
        if (!t.compare(0, 13, "<course_code ")) r.course = word(t);
        if (!t.compare(0, 17, "<race_limit_laps ")) r.laps = number(t);
        if (!t.compare(0, 19, "<race_limit_minute ")) r.minutes = number(t);
        if (!t.compare(0, 21, "<time_progress_speed ")) r.clock = number(t);
    }
    return v;
}

// What must hold whatever the file: nothing but the three numbers differs, no race gets longer, one that isn't an
// endurance race stays, one by time never lasts longer than asked, the day is over with the race as in the long one.
static void compare(const std::string& name, const std::string& before, const std::string& after, double ask, bool list)
{
    const std::vector<std::string> a = tags(before), b = tags(after);
    bool same = a.size() == b.size();
    for (size_t i = 0; same && i < a.size(); i++)
        if (a[i] != b[i])
            same = !a[i].compare(0, 16, b[i].substr(0, 16)) && (!a[i].compare(0, 12, "<race_limit_") || !a[i].compare(0, 21, "<time_progress_speed "));
    check(same, "only the race's length and its clock change", name);
    const std::vector<Race> x = races(before), y = races(after);
    for (size_t i = 0; i < x.size() && i < y.size(); i++) {
        const Race &p = x[i], &q = y[i];
        const bool time = p.type == "BYTIME", laps = p.type == "BYLAPS" && p.laps >= 40;
        char s[200];
        snprintf(s, sizeof s, "%s race %d (%s, at most %.0f): %.0f laps %.0f min clock x%g -> %.0f laps %.0f min x%g", name.c_str(), (int)i + 1,
                 p.course.c_str(), ask, p.laps, p.minutes, p.clock, q.laps, q.minutes, q.clock);
        const bool changed = p.laps != q.laps || p.minutes != q.minutes || p.clock != q.clock;
        check(changed ? time || laps : true, "only endurance races change", s);
        check(q.laps <= p.laps && q.minutes <= p.minutes && (p.laps < 1 || q.laps >= 1), "never longer, never nothing", s);
        if (time) check(q.minutes == (p.minutes < ask ? p.minutes : ask), "a race by time lasts what was asked", s);
        check(q.clock == floor(q.clock) || q.clock == p.clock, "the clock's speed is a whole number", s);
        if (time && p.clock > 0) check(fabs(q.clock * q.minutes - p.clock * p.minutes) <= q.minutes * 0.5, "as much of the day passes", s);
        if (p.clock == 0) check(q.clock == 0, "a clock that stands still keeps standing", s);
        if (list && changed) printf("        %s\n", s);
    }
}

// An event file like the game's, made up here. indent: the spaces in front of each line.
static std::string file(const std::vector<Race>& rr, int indent = 2, const char* start = "ROLLING")
{
    const std::string in(indent, ' ');
    std::string s = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<xml>\n" + in + "<GameParameter version=\"106\">\n<events>\n";
    for (const Race& r : rr) {
        char b[600];
        snprintf(b, sizeof b, "%s<event>\n%s<race>\n%s<complete_type value=\"%s\" />\n%s<datetime datetime=\"2009/6/13 16:00\" />\n"
                 "%s<race_limit_laps value=\"%d\" />\n%s<race_limit_minute value=\"%d\" />\n%s<start_type value=\"%s\" />\n"
                 "%s<time_progress_speed value=\"%g\" />\n%s<weather_total_sec value=\"120\" />\n", in.c_str(), in.c_str(), in.c_str(),
                 r.type.c_str(), in.c_str(), in.c_str(), (int)r.laps, in.c_str(), (int)r.minutes, in.c_str(), start, in.c_str(), r.clock, in.c_str());
        s += b;
        s += in + "</race>\n" + in + "<prize value=\"12000\" />\n" + in + "<course_code label=\"" + r.course + "\" />\n" + in + "</event>\n";
    }
    return s + "</events>\n</GameParameter>\n</xml>\n";
}
static Race race(const char* type, const char* course, double laps, double minutes, double clock)
{
    Race r;
    r.type = type; r.course = course; r.laps = laps; r.minutes = minutes; r.clock = clock;
    return r;
}
const Race kDay = race("BYTIME", "sarthe2009_daynight", 0, 1440, 1), kNine = race("BYTIME", "tsukuba", 0, 540, 0),
           kGrand = race("BYLAPS", "grandvalley", 60, 0, 0), kIndy = race("BYLAPS", "indianapolis", 200, 0, 0),
           kCup = race("BYLAPS", "tsukuba", 5, 0, 0), kLong = race("BYLAPS", "daytona", 37, 0, 0);
const char* const kA = "/textdata/gt5/aspec_race/r618.xml";

static void made_up()
{
    printf("made-up event files, through the hook of the game's file loads:\n");
    for (double ask : {240.0, 120.0, 60.0, 30.0}) {
        const std::string t = file({kDay, kNine, kGrand, kIndy, kCup, kLong});
        compare("made up", t, load(kA, t, ask), ask, true);
    }
    const Race one = races(load(kA, file({kDay}), 60))[0];
    check(one.minutes == 60 && one.clock == 24, "24 hours in one: 60 minutes, the day 24 times as fast");
    check(races(load(kA, file({kDay}), 30))[0].clock == 48, "24 hours in 30 minutes: 48 times as fast");
    check(races(load("textdata/gt5/bspec_race/r608.xml", file({kIndy}), 60))[0].laps == 78, "B-Spec: 200 laps of the oval in an hour are 78");
    check(races(load(kA, file({kGrand}), 60))[0].laps == 33, "60 laps of Grand Valley in an hour are 33");
    check(races(load(kA, file({kGrand}), 120))[0].laps == 60, "... and in two hours they stay 60");
    check(races(load(kA, file({race("BYTIME", "x", 0, 540, 1)}), 240))[0].clock == 2, "9 hours in 4: the day twice as fast, no broken number");
    check(races(load(kA, file({kDay}), 1))[0].minutes == 5, "less than 5 minutes is 5");
    check(races(load(kA, file({kDay}), 5))[0].clock == 60, "the day passes 60 times as fast at most");

    const std::string t = file({kDay, kGrand});
    check(load(kA, t, 0) == t, "not set: the file stays as it is, byte for byte");
    check(load(kA, t, 1440) == t, "24 hours asked: nothing to shorten");
    check(load("/textdata/gt5/special_event/x618.xml", t, 60) == t, "a special event stays as it is");
    check(load("/textdata/gt5/license/l001.xml", t, 60) == t, "a licence test stays as it is");
    check(load("/textdata/gt5/aspec_race/gamelist.xml", t, 60) == t, "the list of events stays as it is");
    check(load("/projects/gt5/online_bspec/r618.xml", t, 60) == t, "an online event stays as it is");
    check(load(kA, t, 60, 0x1234) == t, "a load with a key of its own is left alone");
    // the clock's number grows by one digit where the length doesn't get shorter: out of the lines' indentation
    const std::string tight = file({race("BYTIME", "x", 0, 999, 1)}, 0), roomy = file({race("BYTIME", "x", 0, 999, 1)}, 1);
    check(races(load(kA, roomy, 100))[0].clock == 10 && load(kA, roomy, 100).size() == roomy.size(), "a longer number takes its room from the indentation");
    check(load(kA, tight, 100) == tight, "no room at all: the race keeps its length");
    std::string cut = file({kDay});
    cut.resize(cut.find("<time_progress_speed"));
    check(races(load(kA, cut, 60))[0].minutes == 60, "a file that ends in the middle does no harm");
    check(gt5_endurance_found() == 1, "the menu shows the row");
}

static std::string laps_of(const std::string& s)
{
    std::string v;
    for (const Race& r : races(s)) v += (v.empty() ? "" : " ") + std::to_string((int)r.laps) + (r.type == "BYTIME" ? "t" + std::to_string((int)r.minutes) : "");
    return v;
}
static void by_setting()
{
    printf("the laps of every race of the career (GT5_RACE_LAPS):\n");
    const std::string t = file({kCup, kGrand, kNine, race("BYLAPS", "monza", 1, 0, 0), kLong});   // 5, 60, 9 h, 1, 37
    auto with = [&](const char* laps, double ask, const char* path = kA) { g_laps = laps; const std::string r = load(path, t, ask); g_laps = ""; return r; };
    const struct { const char* laps; double ask; const char* want; } k[] = {
        { "", 0, "5 60 0t540 1 37" }, { "1", 0, "1 1 0t540 1 1" }, { "3", 0, "3 3 0t540 3 3" }, { "x0.5", 0, "3 30 0t540 1 19" },
        { "x2", 0, "10 120 0t540 2 74" }, { "+2", 0, "7 62 0t540 3 39" }, { "-2", 0, "3 58 0t540 1 35" }, { "X3", 0, "15 180 0t540 3 111" },
        { "0", 0, "1 1 0t540 1 1" }, { "many", 0, "5 60 0t540 1 37" }, { "x-1", 0, "5 60 0t540 1 37" },
        // with a limit for endurance races: that comes last, and 37 laps doubled are still no endurance race
        { "1", 60, "1 1 0t60 1 1" }, { "x0.5", 60, "3 30 0t60 1 19" }, { "x2", 60, "10 33 0t60 2 74" },
    };
    for (const auto& c : k) {
        const std::string r = with(c.laps, c.ask), got = laps_of(r);
        check(got == c.want && r.size() == t.size(), (std::string("laps \"") + c.laps + "\"" + (c.ask ? ", endurance at most 60 minutes" : "") + ": " + got).c_str());
    }
    check(with("1", 0, "/textdata/gt5/bspec_race/r101.xml") != t, "B-Spec too");
    check(with("1", 0, "/textdata/gt5/special_event/vettel101.xml") == t, "a special event keeps its laps");
    check(with("1", 0, "/textdata/gt5/license/l001.xml") == t, "a licence test keeps its laps");
    check(with("1", 0, "/textdata/gt5/aspec_race/gamelist.xml") == t, "the list of events stays as it is");
}

static void with_mod()
{
    printf("with a mod that doubles the laps and changes the starts:\n");
    const auto dir = std::filesystem::temp_directory_path() / ("gt5_test_endurance_" + std::to_string((unsigned long long)(uintptr_t)vm_base));
    std::filesystem::create_directories(dir / "mods" / "t");
    std::filesystem::current_path(dir);
    std::ofstream(dir / "mods" / "t" / "mod.json") << "{\"name\": \"t\", \"default\": true, \"events\": {\"*\": {\"laps\": \"x2\", \"start\": \"grid\"}, "
        "\"aspec_race/r101\": {\"laps\": 7}, \"bspec_race/*\": {\"laps\": 8}}}";
    const Race twenty = race("BYLAPS", "tsukuba", 22, 0, 0);
    const std::string t = file({twenty, kGrand, kDay}), r = load(kA, t, 60);
    const std::vector<Race> y = races(r);
    check(y[0].laps == 44, "22 laps doubled are 44, no endurance race");
    check(y[1].laps == 33, "60 laps doubled are cut to the 33 of an hour");
    check(y[2].minutes == 60 && y[2].clock == 24, "24 hours are one");
    g_laps = "1";
    check(laps_of(load(kA, t, 0)) == "1 1 0t1440", "the setting comes before a mod's number for every event");
    check(laps_of(load("/textdata/gt5/aspec_race/r101.xml", t, 0)) == "7 7 0t1440", "... and after its number for this one");
    check(laps_of(load("/textdata/gt5/bspec_race/r101.xml", t, 0)) == "8 8 0t1440", "... and after its number for the folder");
    check(laps_of(load("/textdata/gt5/special_event/x.xml", t, 0)) == "44 120 0t1440", "... and it leaves special events to the mod");
    g_laps = "";
    size_t grid = 0, rolling = 0;
    for (const std::string& g : tags(r)) { grid += g == "<start_type value=\"GRID\" />"; rolling += g == "<start_type value=\"ROLLING\" />"; }
    check(grid == 1 && rolling == 2, "an endurance race keeps its own start, short or not");
    std::filesystem::current_path(dir.parent_path());
    std::filesystem::remove_all(dir);
}

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, kBuf + kRoom);
    if (!vm_base) return 2;
    if (argc > 1 && !strcmp(argv[1], "mod")) with_mod();
    else if (argc < 2) { made_up(); by_setting(); }
    int files = 0;
    if (argc > 1 && strcmp(argv[1], "mod")) {
        std::vector<std::string> names;
        for (int i = 1; i < argc; i++) {   // a folder: every event file in it
            if (!std::filesystem::is_directory(argv[i])) { names.push_back(argv[i]); continue; }
            for (const auto& e : std::filesystem::directory_iterator(argv[i]))
                if (e.path().filename().string().find("spec_race~r") != std::string::npos || e.path().filename().string().find("special_event~") != std::string::npos)
                    names.push_back(e.path().string());
        }
        for (const std::string& n : names) {
            std::ifstream f(n, std::ios::binary);
            std::stringstream ss;
            ss << f.rdbuf();
            std::string path = n;
            for (char& c : path) if (c == '~' || c == '\\') c = '/';
            const size_t at = path.rfind("textdata/gt5/");
            path = "/" + (at == std::string::npos ? "textdata/gt5/aspec_race/" + path.substr(path.rfind('/') + 1) : path.substr(at));
            const std::string t = ss.str();
            if (t.size() < 32 || t.size() > kRoom - 64) { check(false, "read the file", n); continue; }
            files++;
            check(load(path, t, 0) == t, "not set: as it is", path);
            for (double ask : {240.0, 120.0, 60.0, 30.0}) compare(path.substr(14), t, load(path, t, ask), ask, true);
        }
    }
    printf("%s%s\n", g_bad ? "FAILED" : "all right", files ? (", " + std::to_string(files) + " files").c_str() : "");
    return g_bad ? 1 : 0;
}
