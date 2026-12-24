// Shorter endurance races: GT5_ENDURANCE=<minutes> is the longest an endurance race of the career (A-Spec and B-Spec)
// may last; not set = the game's own length. The launcher's and the F1 menu's row offers 240, 120, 60 and 30.
//
// The game reads a race from its event file (textdata/gt5/aspec_race|bspec_race/r<number>.xml) every time the player
// opens the event, so a change counts from the next event opened. gt5_modfiles.cpp hands the file over right after the
// game's own load, before the game's script reads it; it is rewritten in the game's buffer at the same size
// (gt5_eventtext.h), and nothing of the game's files changes.
//
// What an endurance race is: one by time (<complete_type value="BYTIME">: 4, 9 and 24 hours on Europe 1.00) or one of 40
// laps and more (60, 90, 172 and 200 there; the longest other race has 37). Counted before a mod's own numbers go in, so
// a mod that doubles the laps of the Sunday Cup makes no endurance race of it.
//  - By time: <race_limit_minute> becomes the minutes chosen.
//  - By laps: as many laps as go into that time, by the lap times below (about: a slower car takes a little longer).
//  - The clock: the 24 hour races start at 15:00 or 16:00 and run through the night with the day passing as fast as in
//    the real world (<time_progress_speed> 1). It runs as many times faster as the race is shorter, so a race of one
//    hour still has its evening, its night and its sunrise. Races whose clock stands still keep it standing. The game
//    keeps the speed as a whole number in one byte (003EE9D0 on Europe 1.00), so it is written as one.
//  - The weather keeps its own pace: it is counted in seconds of the race and has a speed of its own (weather_accel100);
//    the 1000 km race's clock stands still and its rain comes and goes. Sped up with the day it would change every
//    minute, and nobody could choose tyres for it.
// Everything else stays the game's: cars, tyres, fuel (as much a lap as ever, so there are fewer stops), prize money and
// experience. The engine ends a race by time when its minutes * 60000 ms are over (00405DD0) and works out how far it is
// from the same number (004035DC); no length is written into the code. The game's script keeps the place you finish in
// for the event and asks nothing about its length (race_event.adc, updateRecord -> updateEventResult(event, place)), so
// a short race counts as the long one does.
//
// Never changed: special events, licences, Arcade, LAN rooms and online parties (their races don't come from these
// files), and an event a mod brings its own file for (gt5_modfiles.cpp doesn't come here then).
//
// A race saved in the pits (the updates 2.xx): the save holds the whole race with its length and its clock, so it goes on
// as it was started whatever the setting says by then. The updates offer that save for races of 60 minutes or 50 laps
// and more (race_event.adc, onBeforeSession): at one hour the races by time still have it, at 30 minutes none has.
//
// Log, one line for each event opened: [endurance] aspec_race/r618: 1440 minutes -> 60, the day 24 times as fast
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gt5_eventtext.h"

extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

using gt5event::Value;

const int kLeast = 5, kMost = 24 * 60;   // minutes a race can be asked to last
const int kLaps = 40;                    // from here on a race by laps is an endurance race (the same rule as gt5_modevents.cpp)
const double kClockMost = 60.0;          // the fastest the day may pass: a day in 24 minutes

int asked()   // GT5_ENDURANCE in minutes, 0 = the game's own length
{
    const double v = gt5_setting_float("GT5_ENDURANCE", 0.0);
    if (!(v >= 1.0)) return 0;
    return v < kLeast ? kLeast : v >= kMost ? 0 : (int)v;
}

// Seconds a lap for the cars such a race is driven with, pit stops shared out over the laps. The four tracks of the
// game's own endurance races by laps; any other (a mod's, an update's) counts as 110.
int lap_seconds(std::string_view course)
{
    static const struct { const char* name; int s; } k[] = {
        { "grandvalley", 110 }, { "laguna", 85 }, { "indianapolis", 46 }, { "suzuka", 118 },
    };
    for (const auto& c : k)
        if (course.substr(0, strlen(c.name)) == c.name) return c.s;
    return 110;
}

bool number(std::string_view s, double* v)
{
    const std::string t(s);
    char* end = nullptr;
    *v = strtod(t.c_str(), &end);
    return end != t.c_str() && !*end;
}

// The career's event files: textdata/gt5/aspec_race/r<number>.xml, and bspec_race.
bool career_file(const char* key)
{
    const size_t n = strlen(key);
    return (strncmp(key, "textdata/gt5/aspec_race/r", 25) == 0 || strncmp(key, "textdata/gt5/bspec_race/r", 25) == 0) && n > 29 &&
           strcmp(key + n - 4, ".xml") == 0;
}

struct Race { double minutes = 0.0, laps = 0.0; bool by_time = false, by_laps = false; Value v_minutes, v_laps; };
Race race_of(std::string_view event)
{
    Race r;
    Value type;
    if (!gt5event::value(event, "complete_type", &type)) return r;
    if (gt5event::value(event, "race_limit_minute", &r.v_minutes) && number(r.v_minutes.text, &r.minutes))
        r.by_time = type.text == "BYTIME" && r.minutes >= 1.0;
    if (gt5event::value(event, "race_limit_laps", &r.v_laps) && number(r.v_laps.text, &r.laps))
        r.by_laps = type.text == "BYLAPS" && r.laps >= 1.0;
    return r;
}

// Each <event>...</event> of the text, in order.
template <class F> void events_of(std::string_view s, F f)
{
    size_t at = 0;
    for (int n = 0; (at = s.find("<event>", at)) != std::string_view::npos; n++) {
        size_t to = s.find("</event>", at);
        if (to == std::string_view::npos) to = s.size();
        f(n, at, s.substr(at, to - at));
        at = to;
    }
}

}  // namespace

// Is there anything to do here at all (gt5_modfiles.cpp asks at every file the game loads).
extern "C" int gt5_endurance_wanted(void) { return asked() != 0; }

// Does this build see the game's file loads (the F1 menu shows the row then; every release has the hook)?
extern "C" int gt5_endurance_found(void) { return gt5_ppu_hook_in_build("modfile_load", nullptr, nullptr) != 0; }

// The endurance races of the event file `key` as the game loaded it, before a mod's numbers: bit n = its nth event.
// 0 when the setting is not set, the file is no event of the career or has none.
extern "C" uint64_t gt5_endurance_events(const char* key, const unsigned char* buf, uint64_t size)
{
    if (!key || !buf || size < 32 || size > (8u << 20) || !career_file(key) || !asked()) return 0;
    uint64_t bits = 0;
    events_of(std::string_view((const char*)buf, (size_t)size), [&](int n, size_t, std::string_view e) {
        const Race r = race_of(e);
        if (n < 64 && (r.by_time || (r.by_laps && r.laps >= kLaps))) bits |= 1ull << n;
    });
    return bits;
}

// Shortens those events in the game's buffer (after a mod's numbers: the setting is the most a race may last).
// Returns how many races were made shorter.
extern "C" int gt5_endurance_apply(const char* key, unsigned char* buf, uint64_t size, uint64_t events)
{
    const int most = asked();
    if (!events || !most) return 0;
    const std::string_view s((const char*)buf, (size_t)size);
    struct Edit { size_t at, len; std::string to; };
    std::vector<Edit> edits;
    std::string said;
    int changed = 0;
    events_of(s, [&](int n, size_t at, std::string_view e) {
        if (n >= 64 || !(events >> n & 1)) return;
        const Race r = race_of(e);
        const Value& len = r.by_time ? r.v_minutes : r.v_laps;
        double was = r.by_time ? r.minutes : r.by_laps ? r.laps : 0.0, now = most;
        if (r.by_laps) {
            Value course;
            now = floor(most * 60.0 / lap_seconds(gt5event::value(e, "course_code", &course, "label") ? course.text : "") + 0.5);
            if (now < 1.0) now = 1.0;
        }
        if (was <= now) return;                             // as short already
        const std::string to = std::to_string((int)now);
        edits.push_back(Edit{at + len.at, len.text.size(), to});
        said += (said.empty() ? "" : "; ") + std::string(len.text) + (r.by_time ? " minutes -> " : " laps -> ") + to;
        Value clock;
        double speed = 0.0;
        if (gt5event::value(e, "time_progress_speed", &clock) && number(clock.text, &speed) && speed > 0.0) {
            double fast = floor(speed * was / now + 0.5);
            if (fast > kClockMost) fast = speed > kClockMost ? floor(speed) : kClockMost;
            const std::string f = std::to_string((int)fast);
            edits.push_back(Edit{at + clock.at, clock.text.size(), f});
            said += ", the day " + f + " times as fast";
        }
        changed++;
    });
    if (!changed) return 0;
    for (size_t i = 1; i < edits.size(); i++)               // in the order of the text
        for (size_t j = i; j && edits[j].at < edits[j - 1].at; j--) std::swap(edits[j], edits[j - 1]);
    std::string out;
    out.reserve(s.size() + 16);
    size_t from = 0;
    for (const Edit& e : edits) {
        out.append(s, from, e.at - from);
        out += e.to;
        from = e.at + e.len;
    }
    out.append(s, from, std::string_view::npos);
    const std::string id(key + 13, strlen(key) - 13 - 4);
    if (const size_t over = gt5event::fit(out, s.size())) {
        fprintf(stderr, "[endurance] %s: no room for the new numbers (%zu byte(s) short): the race keeps its length\n", id.c_str(), over);
        return 0;
    }
    memcpy(buf, out.data(), out.size());
    fprintf(stderr, "[endurance] %s: %s (GT5_ENDURANCE=%d)\n", id.c_str(), said.c_str(), most);
    return changed;
}
