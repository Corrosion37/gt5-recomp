// gt5_modelfirst.cpp - the jobs the next picture waits for go first (23 Dec 2026).
//
// While one picture is drawn, the game already prepares the next: its thread fills the job list "MdlSetJobArray" (the poses
// and the parts to draw of every car and object), the visibility test ("feArray") waits for the last of those jobs, the car
// jobs ("GPUSyncArray") wait for the visibility test, and the drawing goes in step with the car jobs. The game gives that
// first list the worst priority of its seven (7; the car jobs have 3 and 4). On the PlayStation the car jobs had four of the
// five SPUs. Here they have six of the seven workers, so for most of a picture one worker was left for the list that decides
// when the next picture can start: in players' recordings the car jobs of the next picture began 4 to 15 ms after the last
// picture was finished, on a Steam Deck in every frame.
//
// Here the scheduler (libs/spurs/cellSpurs.c, cellSpurs_list_first) is told to give that list its first workers ahead of the
// car jobs, right behind the visibility test. What the jobs do, and the order inside each list, stays as it is.
//
//   GT5_MODEL_FIRST=N     so many workers for it while car jobs run, 1 to 4 (all of the list's four when none do); 0 = the
//                         game's own order. Not set: 3 on 12 logical processors or more, 2 on 6 or more, else 0
//   GT5_MODEL_WORKERS=5   one more run of the list at once than the game's own 4 (not tried in a race)
//   PS3_AB_WHAT=modelfirst alternates between the game's order and this one in one run
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#  include <windows.h>
#else
#  include <sched.h>
#endif

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void cellSpurs_list_first(const char* name, const char* peer, int first, int max, int behind);

namespace {

int logical_processors()
{
#ifdef _WIN32
    DWORD_PTR own = 0, all = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &own, &all) && own) { int n = 0; for (; own; own &= own - 1) n++; return n; }
    return (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
#else
    cpu_set_t s;
    CPU_ZERO(&s);
    return sched_getaffinity(0, sizeof s, &s) == 0 ? CPU_COUNT(&s) : 0;
#endif
}

void set_rule()
{
    const char* e = getenv("GT5_MODEL_FIRST");
    const char* w = getenv("GT5_MODEL_WORKERS");
    const int lp = logical_processors();
    int n = e && *e ? atoi(e) : lp >= 12 ? 3 : lp >= 6 ? 2 : 0;
    if (n > 4) n = 4;
    if (n < 1) { fprintf(stderr, "[model-first] the game's own order of its job lists (GT5_MODEL_FIRST, %d logical processors)\n", lp); return; }
    cellSpurs_list_first("MdlSetJobArray", "GPUSyncArray", n, w && atoi(w) == 5 ? 5 : 4, 2);
}

const int s_registered = (ps3_on_loaded(set_rule), 0);

}  // namespace
