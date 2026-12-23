// Windows runs the whole game on two processors and lets the others sleep.
//
// To save power Windows puts cores to sleep ("parks" them) and wakes them when the awake ones are full. On one player's PC
// (12 processors) it didn't: replays ran at 8 to 20 fps for a minute or for good, all threads of the game together used
// exactly two processors, and only changing the power plan in Windows helped. The drawing thread, which has processors of
// its own (gt5_owncore.cpp), ran on them all the same: a thread tied to a sleeping core wakes it.
//
// The same PC started a race on 2 processors, then 25 s on 4, before Windows woke the rest.
//
// So this looks every second for that state: under 50 fps, a few processors full, at least a third of them idle, and no
// single thread at its limit, so the threads stand in line for the full ones. Two seconds of it, and the busiest job
// threads are tied to the idle cores, one for each processor, for 30 s; the second time for 5 minutes, after that for
// good (until the game is closed). All other threads stay free to go where Windows puts them, and the sound's own job
// thread is left alone. If the game stands on a few processors all the same, the threads that are busy then are picked.
//
//   [parked] Windows ran the game on 2 of 10 processors at 8.4 fps, 8 idle (8 asleep): 7 job threads go to the idle ones
//   [parked] 3 s later: 58.9 fps, 0 of 10 processors idle
//
// GT5_UNPARK=0: never. It needs the [threads] line (PS3_THREAD_STATS), which knows the threads. Windows only: Linux doesn't put cores to sleep.
#include "gt5_squeeze.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gt5_squeeze_rule(const double* busy, int n, double game, double top, double fps)
{
    if (n < 4 || fps < 1.0 || fps >= 50.0) return 0;
    int idle = 0, full = 0;
    for (int i = 0; i < n; i++) {
        if (busy[i] < 10.0) idle++;
        else if (busy[i] > 85.0) full++;
    }
    if (full < 2 || idle * 3 < n || idle + full < n - 2) return 0;
    // The game is what fills them, and it runs nowhere else: its threads add up to that many processors. And one thread that
    // never stops fills one processor on any PC.
    return game >= 85.0 * full && game <= 110.0 * full + 15.0 && top < 75.0 ? full : 0;
}

int gt5_squeeze_step(gt5_squeeze_state* s, int squeezed)
{
    if (s->on) {
        if (s->left > 0 && --s->left == 0) s->on = 0;
        // Still on a few processors, 3 s in a row: other threads are the busy ones now.
        s->again = s->on && squeezed && ++s->seen == 3;
        if (!squeezed || s->again || !s->on) s->seen = 0;
        return s->on;
    } else if (squeezed && ++s->seen == 2) {
        s->on = 1;
        s->left = s->times == 0 ? 30 : s->times == 1 ? 300 : -1;
        s->times++;
    }
    if (!squeezed || s->on) s->seen = 0;
    s->again = 0;
    return s->on;
}

uint64_t gt5_squeeze_place(const gt5_owncore_cpu* c, const double* busy, int n, int k)
{
    // The idle cores of the fastest kind first, one thread for each, then their second halves, then the slower kinds.
    int fastest = 0;
    for (int i = 0; i < n; i++) if (c[i].cls > fastest) fastest = c[i].cls;
    for (int cls = fastest; cls >= 0; cls--)
        for (int half = 0; half < 4; half++)
            for (int i = 0; i < n; i++) {
                if (c[i].cls != cls) continue;
                uint64_t mask = 0;
                int before = 0, idle = 1;
                for (int j = 0; j < n; j++) {
                    if (c[j].core != c[i].core) continue;
                    mask |= 1ull << c[j].id;
                    if (busy[j] >= 10.0) idle = 0;
                    if (j < i) before++;
                }
                if (idle && before == half && k-- == 0) return mask;
            }
    return 0;
}

#ifdef _WIN32
#include <windows.h>

extern "C" volatile unsigned long g_gcm_drain_tid;      // cellGcmSys.c: the drawing thread
extern "C" uint32_t cellGcm_flip_present_count(void);   // frames so far
uint64_t gt5_owncore_away(void);                        // gt5_owncore.cpp: the drawing thread's own processors now, 0 = none
uint64_t gt5_owncore_chosen(void);                      // the ones it has or may get
int gt5_owncore_cpus(gt5_owncore_cpu* out, uint64_t* allowed);
int (*gt5_squeeze_test_look)(double* busy, int* parked);   // linux/test_squeeze.cpp
double (*gt5_squeeze_test_used)(unsigned long tid, double real);

namespace {

const int kMax = 64;
unsigned long s_held[kMax];
int s_nheld;
bool s_active;                                          // for a while, not for good
const int kThreads = 512;
struct Thread { unsigned long tid; bool job, seen; uint64_t time; double used; };
Thread s_threads[kThreads];                             // the game's, as of the last [threads] line
int s_nthreads;

uint64_t now_ns(void)
{
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (uint64_t)((double)t.QuadPart * 1e9 / (double)f.QuadPart);
}

// % of a core this thread used since the last look at it (0 at the first).
double used(Thread* t, double seconds)
{
    HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, t->tid);
    if (!h) return 0.0;
    FILETIME c, e, k, u;
    const BOOL ok = GetThreadTimes(h, &c, &e, &k, &u);
    CloseHandle(h);
    if (!ok) return 0.0;
    const uint64_t time = ((uint64_t)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((uint64_t)u.dwHighDateTime << 32 | u.dwLowDateTime);
    const double v = t->time ? (double)(time - t->time) * 1e-5 / seconds : 0.0;
    t->time = time;
    return gt5_squeeze_test_used ? gt5_squeeze_test_used(t->tid, v) : v;
}

// % busy of every processor since the last call; *parked: how many Windows says are asleep. 0 = not known.
int look(double* busy, uint64_t mask, int* parked)
{
    if (gt5_squeeze_test_look) return gt5_squeeze_test_look(busy, parked);
    struct Perf { LARGE_INTEGER idle, kernel, user, dpc, interrupt; ULONG count; };
    typedef LONG(WINAPI* Query)(int, void*, ULONG, ULONG*);
    static const Query query = (Query)(void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    static Perf now[kMax], last[kMax];
    static bool have;
    ULONG len = 0;
    if (!query || query(8 /* processor performance */, now, sizeof now, &len) != 0) return 0;
    const int n = (int)(len / sizeof(Perf));
    for (int i = 0; i < n; i++) {
        const double all = (double)(now[i].kernel.QuadPart - last[i].kernel.QuadPart + now[i].user.QuadPart - last[i].user.QuadPart);
        busy[i] = all > 0.0 ? 100.0 - 100.0 * (double)(now[i].idle.QuadPart - last[i].idle.QuadPart) / all : 100.0;
    }
    memcpy(last, now, sizeof last);
    const bool first = !have;
    have = true;
    *parked = 0;
    static unsigned char buf[32768];
    len = 0;
    if (GetSystemCpuSetInformation((PSYSTEM_CPU_SET_INFORMATION)buf, sizeof buf, &len, GetCurrentProcess(), 0))
        for (ULONG at = 0; at < len;) {
            const SYSTEM_CPU_SET_INFORMATION* c = (const SYSTEM_CPU_SET_INFORMATION*)(buf + at);
            if (!c->Size) break;
            at += c->Size;
            if (c->Type == CpuSetInformation && c->CpuSet.Group == 0 && (mask >> (c->CpuSet.LogicalProcessorIndex & 63) & 1) && c->CpuSet.Parked &&
                c->CpuSet.LogicalProcessorIndex < n && busy[c->CpuSet.LogicalProcessorIndex] < 10.0) ++*parked;
        }
    return first ? 0 : n;
}

void tie(unsigned long tid, uint64_t mask)
{
    HANDLE h = OpenThread(THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION, FALSE, tid);
    if (!h) return;
    SetThreadAffinityMask(h, (DWORD_PTR)mask);
    CloseHandle(h);
}

}  // namespace

bool gt5_squeeze_active(void) { return s_active; }
bool gt5_squeeze_holds(unsigned long tid)
{
    for (int i = 0; i < s_nheld; i++) if (s_held[i] == tid) return true;
    return false;
}

void gt5_squeeze_threads(const gt5_owncore_thread* t, int n)
{
    // Those that are still there keep their times.
    for (int i = 0; i < s_nthreads; i++) s_threads[i].seen = false;
    for (int i = 0; i < n; i++) {
        int k = 0;
        while (k < s_nthreads && s_threads[k].tid != t[i].tid) k++;
        if (k == kThreads) continue;
        if (k == s_nthreads) s_threads[s_nthreads++] = Thread{t[i].tid, false, false, 0, 0.0};
        s_threads[k].seen = true;
        s_threads[k].job = strcmp(t[i].kind, "spu jobs") == 0 && !t[i].sound;
    }
    for (int k = 0; k < s_nthreads;) {
        if (s_threads[k].seen) k++;
        else s_threads[k] = s_threads[--s_nthreads];
    }
}

void gt5_squeeze_second(void)
{
    static int off = -1;
    static gt5_squeeze_state s;
    static uint32_t last_flips;
    static uint64_t last_ns;
    static int lines, later;
    if (off < 0) { const char* e = getenv("GT5_UNPARK"); off = e && *e && !atoi(e); }
    if (off || !s_nthreads || !g_gcm_drain_tid) return;

    const uint64_t now = now_ns();
    const double seconds = (double)(now - last_ns) * 1e-9;
    last_ns = now;
    const uint32_t flips = cellGcm_flip_present_count();
    const double fps = (double)(flips - last_flips) / seconds;
    last_flips = flips;
    const uint64_t away = gt5_owncore_away();

    double game = 0.0, top = 0.0;
    for (int i = 0; i < s_nthreads; i++) {
        s_threads[i].used = used(&s_threads[i], seconds);
        if (away && s_threads[i].tid == g_gcm_drain_tid) continue;
        game += s_threads[i].used;
        if (s_threads[i].used > top) top = s_threads[i].used;
    }
    gt5_owncore_cpu all[kMax], mine[kMax];
    double busy_all[kMax], busy[kMax];
    uint64_t allowed = 0;
    int parked = 0, np = 0, idle = 0;
    const int nall = gt5_owncore_cpus(all, &allowed), seen = look(busy_all, allowed & ~away, &parked);
    if (!seen || !nall || seconds > 3.0) return;             // the first one, or the PC slept
    for (int i = 0; i < nall; i++)
        if (all[i].id < seen && !(away >> all[i].id & 1)) { mine[np] = all[i]; busy[np++] = busy_all[all[i].id]; }
    for (int i = 0; i < np; i++) idle += busy[i] < 10.0;
    if (later && --later == 0)
        fprintf(stderr, "[parked] 3 s later: %.1f fps, %d of %d processors idle\n", fps, idle, np);

    const int before = s.on, squeezed = gt5_squeeze_rule(busy, np, game, top, fps);
    gt5_squeeze_step(&s, squeezed);
    if (s.on == before && !s.again) return;
    const uint64_t free_mask = allowed & ~away;
    if (before) {                                            // over, or picked anew
        for (int i = 0; i < s_nheld; i++)
            for (int k = 0; k < s_nthreads; k++) if (s_threads[k].tid == s_held[i]) tie(s_held[i], free_mask);
        s_nheld = 0;
        if (!s.on) {
            s_active = false;
            if (lines++ < 20) fprintf(stderr, "[parked] the job threads are free again\n");
            return;
        }
    }
    // The busiest job threads first.
    int order[kMax], jobs = 0;
    for (int i = 0; i < s_nthreads && jobs < kMax; i++) if (s_threads[i].job && s_threads[i].used >= 2.0) order[jobs++] = i;
    for (int i = 1; i < jobs; i++)
        for (int k = i; k > 0 && s_threads[order[k]].used > s_threads[order[k - 1]].used; k--) { const int x = order[k]; order[k] = order[k - 1]; order[k - 1] = x; }
    for (int i = 0; i < np; i++) if (gt5_owncore_chosen() >> mine[i].id & 1) busy[i] = 100.0;   // not there: the drawing thread may come back
    for (int k = 0; k < jobs; k++) {
        const uint64_t mask = gt5_squeeze_place(mine, busy, np, k);
        if (!mask) break;
        tie(s_threads[order[k]].tid, mask);
        s_held[s_nheld++] = s_threads[order[k]].tid;
    }
    if (!s_nheld) {                                          // nothing to move: it doesn't count
        if (!before) { s.on = 0; s.times--; }
        return;
    }
    s_active = s.left > 0;
    if (before) return;
    later = 3;
    if (lines++ < 20)
        fprintf(stderr, "[parked] Windows ran the game on %d of %d processors at %.1f fps, %d idle (%d asleep): %d job threads go to the idle ones"
                " (GT5_UNPARK=0: never)\n", squeezed, np, fps, idle, parked, s_nheld);
}
#else
void gt5_squeeze_threads(const gt5_owncore_thread*, int) {}
void gt5_squeeze_second(void) {}
bool gt5_squeeze_holds(unsigned long) { return false; }
bool gt5_squeeze_active(void) { return false; }
#endif
