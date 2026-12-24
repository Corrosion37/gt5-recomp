// A processor core of its own for the drawing thread.
//
// One thread turns the game's drawing commands into the renderer's (the "rsx walker" of the [threads] line). On a fast PC
// it is what a full race waits for. A core's two logical processors share its caches and arithmetic, so an SPU job that
// lands on the other half of that core slows it by a third or more: a made-up race frame took 8.7 ms with SPU-like work on
// four cores and 6.1 ms with the core to itself, and the SPU-like work lost about 5 % at most.
//
// So the game's busy threads (SPU jobs, game threads, shader builders, the recording thread) are kept off one core, and
// the drawing thread is put on it. Threads of the graphics driver, sound and Windows are left alone.
//
// Whether that helps depends on the processor and on what else is running. While the game runs below 57 fps it is switched
// off and on by turns, a [threads] period each, and the faster way stays for the rest of the run:
//
//   [own-core] the drawing thread has processors 6 and 7 to itself ...
//   [own-core] 12 pairs of 5 s below 57 fps: 47.3 fps with it, 44.1 without, +7.2 % (+-1.6): it stays on
//
// Starts on with six or more fast cores with two logical processors each, off with four or five, not at all with fewer.
// GT5_OWN_CORE=1: always on. GT5_OWN_CORE=0: never. It needs the [threads] line (PS3_THREAD_STATS).
#include "gt5_owncore.h"
#include "gt5_squeeze.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint64_t gt5_owncore_pick(const gt5_owncore_cpu* c, int n, int* fast_cores)
{
    int best_cls = -1000;
    for (int i = 0; i < n; i++) if (c[i].cls > best_cls) best_cls = c[i].cls;
    int found = 0, best = -1;
    uint64_t best_mask = 0;
    for (int i = 0; i < n; i++) {
        if (c[i].cls != best_cls || c[i].id < 0 || c[i].id > 63) continue;
        int first = 1, count = 0;
        uint64_t mask = 0;
        for (int k = 0; k < n; k++) {
            if (c[k].core != c[i].core || c[k].id < 0 || c[k].id > 63) continue;
            if (k < i) first = 0;
            count++;
            mask |= 1ull << c[k].id;
        }
        if (!first || count < 2) continue;
        found++;
        if (mask & 1) continue;   // the first core: the system's interrupts go there
        if (best < 0 || c[i].l3_kb > c[best].l3_kb || (c[i].l3_kb == c[best].l3_kb && c[i].pref >= c[best].pref)) {
            best = i;
            best_mask = mask;
        }
    }
    if (fast_cores) *fast_cores = found;
    return found >= 4 ? best_mask : 0;
}

void gt5_owncore_begin(gt5_owncore_measure* m, int preset)
{
    memset(m, 0, sizeof *m);
    m->preset = m->on = preset;
}

void gt5_owncore_result(const gt5_owncore_measure* m, double* mean, double* error)
{
    const int n = m->pairs;
    *mean = n ? m->sum / n : 0.0;
    double var = n > 1 ? (m->sum2 - n * *mean * *mean) / (n - 1) : 1.0;
    if (var < 0.0) var = 0.0;
    *error = n ? sqrt(var / n) : 1.0;
    if (*error < 0.003) *error = 0.003;
}

int gt5_owncore_step(gt5_owncore_measure* m, double fps, double walker_used)
{
    if (m->done) return m->on;
    const bool usable = fps >= 12.0 && walker_used >= 35.0;   // not a loading screen
    const double full = 57.0;
    if (!m->second) {
        // The period that just ended is the pair's first one if it had the state the pair starts with.
        const int start = m->pairs & 1;
        if (!usable || (fps >= full && m->on == m->preset)) {   // nothing to gain at full speed
            m->on = m->preset;
            return m->on;
        }
        if (m->on != start) {
            m->on = start;
            return m->on;
        }
        m->first_fps = fps;
        m->second = 1;
        m->on = !start;
        return m->on;
    }
    m->second = 0;
    const double d = usable ? log(fps / m->first_fps) : 1.0;
    // Another scene, or full speed both ways. (One of the two at full speed counts: a Steam Deck had 56.7 without and 58.8
    // with it, and leaving such pairs out it never came to a result. AlexWooz, #44.)
    if (fabs(d) > 0.45 || (fps >= full && m->first_fps >= full)) {
        m->on = m->preset;
        return m->on;
    }
    const double gain = m->on ? d : -d;
    m->fps[m->on] += fps;
    m->fps[!m->on] += m->first_fps;
    m->sum += gain;
    m->sum2 += gain * gain;
    m->pairs++;
    double mean, error;
    gt5_owncore_result(m, &mean, &error);
    const double sure = fabs(mean) / error;
    if ((m->pairs >= 6 && sure >= 3.5) || (m->pairs >= 12 && sure >= 2.5)) {
        m->done = 1;
        m->on = mean > 0.0;
    } else if (m->pairs >= 36) {
        m->done = 1;
        m->on = m->preset;
    }
    return m->on;   // the next pair starts with what this one ended with
}

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sched.h>
#include <unistd.h>
#endif

extern "C" volatile unsigned long g_gcm_drain_tid;      // cellGcmSys.c: the drawing thread
extern "C" uint32_t cellGcm_flip_present_count(void);   // frames so far

namespace {

const int kMaxCpus = 64;

#ifdef _WIN32
uint64_t allowed()
{
    DWORD_PTR process = 0, system = 0;
    if (GetActiveProcessorGroupCount() != 1 || !GetProcessAffinityMask(GetCurrentProcess(), &process, &system)) return 0;
    return process;
}

int read_cpus(gt5_owncore_cpu* out, uint64_t mask)
{
    static unsigned char buf[32768];
    ULONG len = 0;
    if (!GetSystemCpuSetInformation((PSYSTEM_CPU_SET_INFORMATION)buf, sizeof buf, &len, GetCurrentProcess(), 0)) return 0;
    int n = 0;
    for (ULONG at = 0; at < len && n < kMaxCpus;) {
        const SYSTEM_CPU_SET_INFORMATION* c = (const SYSTEM_CPU_SET_INFORMATION*)(buf + at);
        if (!c->Size) break;
        at += c->Size;
        const int id = c->CpuSet.LogicalProcessorIndex;
        if (c->Type != CpuSetInformation || c->CpuSet.Group != 0 || id > 63 || !(mask >> id & 1)) continue;
        out[n++] = gt5_owncore_cpu{id, c->CpuSet.CoreIndex, c->CpuSet.EfficiencyClass, c->CpuSet.SchedulingClass, 0};
    }
    DWORD bytes = sizeof buf;
    if (GetLogicalProcessorInformationEx(RelationCache, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf, &bytes))
        for (DWORD at = 0; at < bytes;) {
            const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX* e = (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*)(buf + at);
            if (!e->Size) break;
            at += e->Size;
            if (e->Cache.Level != 3 || e->Cache.GroupMask.Group != 0) continue;
            for (int i = 0; i < n; i++)
                if (e->Cache.GroupMask.Mask >> out[i].id & 1) out[i].l3_kb = e->Cache.CacheSize >> 10;
        }
    return n;
}

void place(unsigned long tid, uint64_t mask, uint64_t)
{
    HANDLE h = OpenThread(THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION, FALSE, tid);
    if (!h) return;
    // Threads the port keeps on the fast cores already (sound, films) are light, and a mask would undo that.
    ULONG chosen = 0;
    if (tid == g_gcm_drain_tid || (GetThreadSelectedCpuSets(h, NULL, 0, &chosen) && !chosen)) SetThreadAffinityMask(h, (DWORD_PTR)mask);
    CloseHandle(h);
}
#else
uint64_t allowed()
{
    cpu_set_t s;
    CPU_ZERO(&s);
    if (sched_getaffinity(getpid(), sizeof s, &s) != 0) return 0;
    uint64_t m = 0;
    for (int i = 0; i < CPU_SETSIZE; i++)
        if (CPU_ISSET(i, &s)) { if (i > 63) return 0; m |= 1ull << i; }
    return m;
}

int read_number(int cpu, const char* what, int otherwise)
{
    char path[160];
    snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/%s", cpu, what);
    FILE* f = fopen(path, "r");
    int v = otherwise;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = otherwise; fclose(f); }
    return v;
}

int read_cpus(gt5_owncore_cpu* out, uint64_t mask)
{
    int n = 0;
    for (int id = 0; id < kMaxCpus; id++) {
        if (!(mask >> id & 1)) continue;
        // The first of the core's logical processors stands for the core (core_id repeats from one socket to the next).
        const int core = read_number(id, "topology/thread_siblings_list", -1);
        if (core < 0) return 0;
        out[n++] = gt5_owncore_cpu{id, core, read_number(id, "cpu_capacity", 0), read_number(id, "acpi_cppc/highest_perf", 0),
                                   (unsigned)read_number(id, "cache/index3/size", 0)};
    }
    return n;
}

void place(unsigned long tid, uint64_t mask, uint64_t all)
{
    cpu_set_t s;
    const bool walker = tid == g_gcm_drain_tid;
    for (int pass = 0; pass < (walker ? 2 : 1); pass++) {
        const uint64_t m = pass ? all : mask;   // the drawing thread is moved there, not tied: a thread it starts inherits
        CPU_ZERO(&s);                           // its processors here, and the others' absence keeps it in place
        for (int i = 0; i < kMaxCpus; i++) if (m >> i & 1) CPU_SET(i, &s);
        sched_setaffinity((pid_t)tid, sizeof s, &s);
    }
}
#endif

bool stays_off(const char* kind)
{
    static const char* const k[] = {"spu jobs", "spu threads", "ppu main", "ppu other", "shader compile", "rsx record", "rsx vertex"};
    for (const char* s : k) if (strcmp(kind, s) == 0) return true;
    return false;
}

void name_cpus(uint64_t mask, char* s, size_t size)
{
    int len = 0;
    for (int i = 0; i < kMaxCpus; i++)
        if (mask >> i & 1) len += snprintf(s + len, size - len, "%s%d", len ? " and " : "", i);
}

uint64_t s_away;   // the drawing thread's processors while it has them to itself
uint64_t s_chosen; // the same, also in the periods without

}  // namespace

uint64_t gt5_owncore_away(void) { return s_away; }
uint64_t gt5_owncore_chosen(void) { return s_chosen; }
int gt5_owncore_cpus(gt5_owncore_cpu* out, uint64_t* mask) { *mask = allowed(); return *mask ? read_cpus(out, *mask) : 0; }

void gt5_owncore_period(const gt5_owncore_thread* t, int n, double walker_used, double seconds)
{
    static int mode = -2;   // -1 measured, 0 never, 1 always
    static uint64_t core, all;
    static gt5_owncore_measure m;
    static int applied;
    static uint32_t last_flips;
    if (!mode || !g_gcm_drain_tid || seconds <= 0.0) return;
    if (mode == -2) {
        const char* e = getenv("GT5_OWN_CORE");
        mode = !e || !*e ? -1 : atoi(e) ? 1 : 0;
        if (!mode) return;
        gt5_owncore_cpu cpus[kMaxCpus];
        all = allowed();
        int fast = 0;
        core = all ? gt5_owncore_pick(cpus, read_cpus(cpus, all), &fast) : 0;
        if (!core) {
            fprintf(stderr, "[own-core] not used: needs four fast cores with two logical processors each, %d here\n", fast);
            mode = 0;
            return;
        }
        s_chosen = core;
        const bool on = mode == 1 || fast >= 6;
        char who[64];
        name_cpus(core, who, sizeof who);
        fprintf(stderr, "[own-core] processors %s (1 of %d fast cores) for the drawing thread alone: %s (GT5_OWN_CORE=1 always, 0 never)\n",
                who, fast, mode == 1 ? "on" : on ? "on; measured against off while the game runs below 57 fps"
                                                 : "off; measured against on while the game runs below 57 fps");
        const char* ab = getenv("PS3_AB_PERIOD");
        if (mode == -1 && ab && atof(ab) > 0.0) mode = on ? 1 : 0;   // one comparison at a time
        gt5_owncore_begin(&m, on);
        last_flips = cellGcm_flip_present_count();
        if (!mode) return;
    } else {
        const uint32_t flips = cellGcm_flip_present_count();
        const double fps = (double)(flips - last_flips) / seconds;
        last_flips = flips;
        static bool held;                                       // [parked] would be measured instead
        const bool hold = gt5_squeeze_active() || (!m.on && gt5_squeeze_uses(core)), change = hold != held;
        held = hold;
        if (change && mode == -1 && !m.done) { m.on = m.preset; m.second = 0; }   // that pair doesn't count
        if (mode == -1 && !m.done && !hold && !change) {
            const int before = m.pairs;
            gt5_owncore_step(&m, fps, walker_used);
            if (m.done || (m.pairs != before && m.pairs % 6 == 0)) {
                double mean, error;
                gt5_owncore_result(&m, &mean, &error);
                fprintf(stderr, "[own-core] %d pairs of %.0f s below 57 fps: %.1f fps with it, %.1f without, %+.1f %% (+-%.1f)%s\n",
                        m.pairs, seconds, m.fps[1] / m.pairs, m.fps[0] / m.pairs, mean * 100.0, error * 100.0,
                        !m.done ? "" : m.on ? ": it stays on" : ": it stays off");
                if (m.done && !m.on) s_chosen = 0;
            }
        }
    }
    if (mode == -1 && !m.done && !m.preset && !m.on) s_chosen = 0; else if (m.on) s_chosen = core;
    if (!m.on && !applied) return;
    applied = m.on;
    s_away = m.on ? core : 0;
    for (int i = 0; i < n; i++) {
        if (t[i].tid == g_gcm_drain_tid) place(t[i].tid, m.on ? core : all, all);
        else if (stays_off(t[i].kind) && !gt5_squeeze_holds(t[i].tid)) place(t[i].tid, m.on ? all & ~core : all, all);
    }
}
#else
void gt5_owncore_period(const gt5_owncore_thread*, int, double, double) {}
#endif
