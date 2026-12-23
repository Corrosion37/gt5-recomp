// Thread load: how busy each kind of thread was, written to the log (play.err) every 5 seconds:
//
//   [threads] 5 s, 100 = one core busy: ppu main 87 | spu jobs 152 (6, top 61) | rsx walker 64 | ...
//             | whole game 369 of 1600, busiest thread: ppu main 87
//
// 100 is one CPU core kept busy for the whole period. A kind with several threads shows its total,
// how many threads, and its busiest one. A single thread near 100 is the one holding the frame rate
// back: no other core can take over its work. The kinds come from the names the runtime gives its
// threads ("ppu main", "spurs jc 0", "audio mix", ...): "ppu" are the game's own threads, "spu jobs"
// the PS3's SPU work (GT5 runs it through SPURS), "rsx walker" the thread that turns the game's drawing
// commands into the renderer's and presents the frames, "rsx record" the one that records them for
// DirectX 12; threads without a name (the graphics driver's, Windows') count as "other".
//
// PS3_THREAD_STATS=0 turns it off, PS3_THREAD_STATS=<seconds> sets the period (1 to 60).
// Windows and Linux: the two read the threads' times differently, the line is the same. Linux adds "queued": how long the
// threads were ready to run and waited for a processor. On Linux a second line says what the chips did meanwhile, as far as the
// system tells (AMD graphics, so a Steam Deck does):
//
//   [chip] graphics 78 % busy at 1100 MHz | processor 2795 MHz, fastest core 3480 | 14.6 W | 71 C
//
// Graphics near 100 %: the graphics chip holds the frame rate back, not the processor.
#if defined(_WIN32) || defined(__linux__)
#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_busy.h"
#include "gt5_owncore.h"
#include "gt5_squeeze.h"

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" volatile unsigned long g_gcm_drain_tid;   // cellGcmSys.c: the thread that last walked the FIFO

extern "C" uint8_t* vm_base;
extern "C" void (*g_gt5_busiest)(double);
void (*g_gt5_busiest)(double) = nullptr;   // told each period's busiest thread, 100 = one processor (gt5_extradetail.cpp)

namespace {

struct Kind {
    const char* label;
    const char* prefix;   // thread name starts with this
};
// First match wins.
const Kind kKinds[] = {
    {"ppu main", "ppu main"},
    {"ppu other", "ppu "},
    {"spu jobs", "spu job"},
    {"spu jobs", "spurs "},   // GT5 runs its SPU jobs through SPURS
    {"spu threads", "spu"},
    {"spu threads", "raw spu"},
    {"rsx record", "rsx record"},
    {"rsx vertex", "rsx vertex"},
    {"shader compile", "rsx shader compile"},
    {"shader compile", "vk-shaders"},
    {"shader compile", "vk-prebuild"},
    {"vk present", "vk-present"},
    {"sound", "audio mix"},
    {"decoders", "cellAdec"},
    {"decoders", "cellDmux"},
    {"decoders", "cellVdec"},
};
const int kNumKinds = sizeof kKinds / sizeof kKinds[0];
const char* const kWalker = "rsx walker";
const char* const kOther = "other";

const int kMaxThreads = 1024;

struct Sum {
    const char* label;
    double total, top;
    int n;
    double sys;      // the part of total that the system worked for it
    double queued;   // not in total: ready to run, but every processor it may use was taken (Linux)
};

const char* kind_of(unsigned long tid, const char* name)
{
    if (tid == g_gcm_drain_tid && strncmp(name, "ppu", 3) != 0) return kWalker;
    for (int k = 0; k < kNumKinds; k++)
        if (strncmp(name, kKinds[k].prefix, strlen(kKinds[k].prefix)) == 0) return kKinds[k].label;
    return kOther;
}

void add(Sum* sums, int* nsums, const char* label, double v, double sys, double queued = 0.0)
{
    int i = 0;
    while (i < *nsums && strcmp(sums[i].label, label) != 0) i++;
    if (i == *nsums) {
        if (*nsums >= 32) return;
        sums[i] = Sum{label, 0.0, 0.0, 0, 0.0, 0.0};
        (*nsums)++;
    }
    sums[i].total += v;
    sums[i].sys += sys;
    sums[i].queued += queued;
    sums[i].n++;
    if (v > sums[i].top) sums[i].top = v;
}

// The threads that used the processor in this period, for gt5_busy.cpp.
gt5_busy_thread s_busy[64];
int s_nbusy;
void note_busy(const char* name, const char* kind, unsigned long tid, double v)
{
    if (v < 2.0) return;
    int i = s_nbusy;
    if (i < 64) s_nbusy++;
    else {                          // full: in place of the one that used the least
        i = 0;
        for (int k = 1; k < 64; k++) if (s_busy[k].used < s_busy[i].used) i = k;
        if (s_busy[i].used >= v) return;
    }
    gt5_busy_thread& b = s_busy[i];
    snprintf(b.name, sizeof b.name, "%s", name);
    b.kind = kind;
    b.tid = tid;
    b.used = v;
}

// Every thread of the period, for gt5_owncore.cpp.
gt5_owncore_thread s_all[kMaxThreads];
int s_nall;
double s_walker;
void note_all(const char* kind, const char* name, unsigned long tid, double v)
{
    if (s_nall < kMaxThreads) s_all[s_nall++] = gt5_owncore_thread{tid, kind, v, strncmp(name, "spurs jc", 8) == 0};
    if (tid == g_gcm_drain_tid) s_walker = v;
}

// The game's own thread ("ppu ...") that used the most in the period: named in the line.
struct Top {
    char name[64];
    double v;
};

void print_line(Sum* sums, int nsums, double whole, unsigned long seconds, unsigned long cores, const char* busiest_label,
                double busiest, const Top& top)
{
    // Biggest first.
    for (int a = 0; a < nsums; a++)
        for (int b = a + 1; b < nsums; b++)
            if (sums[b].total > sums[a].total) {
                Sum s = sums[a];
                sums[a] = sums[b];
                sums[b] = s;
            }
    char line[1280];
    int len = snprintf(line, sizeof line, "[threads] %lu s, 100 = one core busy:",
                       seconds);
    int shown = 0;
    for (int i = 0; i < nsums && len < (int)sizeof line - 80; i++) {
        const Sum& s = sums[i];
        if (s.total < 0.5 && s.n == 1) continue;
        char sys[64] = "", what[56] = "";   // sleeps, wakes, yields, files: named from 2 % of a core on
        int w = s.sys >= 2.0 ? snprintf(what, sizeof what, "system %.0f", s.sys) : 0;
        if (s.queued >= 2.0) w += snprintf(what + w, sizeof what - w, "%squeued %.0f", w ? ", " : "", s.queued);
        if (w) snprintf(sys, sizeof sys, s.n == 1 ? " (%s)" : ", %s", what);
        if (s.n == 1)
            len += snprintf(line + len, sizeof line - len, "%s %s %.0f%s", shown ? " |" : "", s.label,
                            s.total, sys);
        else
            len += snprintf(line + len, sizeof line - len, "%s %s %.0f (%d, top %.0f%s)",
                            shown ? " |" : "", s.label, s.total, s.n, s.top, sys);
        shown++;
    }
    len += snprintf(line + len, sizeof line - len, " | whole game %.0f of %lu, busiest thread: %s %.0f",
                    whole, cores * 100, busiest_label, busiest);
    if (top.v >= 10.0 && len < (int)sizeof line - 80) snprintf(line + len, sizeof line - len, " (%s %.0f)", top.name, top.v);
    fprintf(stderr, "%s\n", line);
}

#ifdef _WIN32
typedef HRESULT(WINAPI* get_desc_fn)(HANDLE, PWSTR*);
typedef HRESULT(WINAPI* set_desc_fn)(HANDLE, PCWSTR);

struct Thread {
    DWORD tid;
    HANDLE h;
    uint64_t last;   // kernel + user, 100 ns
    uint64_t sys;    // kernel
    bool seen;
};
Thread s_threads[kMaxThreads];
int s_count;

uint64_t ft64(const FILETIME& f) { return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }

const char* kind_of(DWORD tid, HANDLE h, get_desc_fn get_desc, char (&name)[64])
{
    name[0] = 0;
    PWSTR w = NULL;
    if (get_desc && SUCCEEDED(get_desc(h, &w)) && w) {
        int i = 0;
        for (; w[i] && i < 63; i++) name[i] = (char)(w[i] < 128 ? w[i] : '?');
        name[i] = 0;
        LocalFree(w);
    }
    return kind_of((unsigned long)tid, name);
}

DWORD WINAPI stats_thread(LPVOID arg)
{
    const DWORD period_ms = (DWORD)(uintptr_t)arg;
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    get_desc_fn get_desc = (get_desc_fn)(void*)GetProcAddress(k32, "GetThreadDescription");
    set_desc_fn set_desc = (set_desc_fn)(void*)GetProcAddress(k32, "SetThreadDescription");
    if (set_desc) set_desc(GetCurrentThread(), L"thread stats");
    const DWORD pid = GetCurrentProcessId();
    const DWORD cores = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    fprintf(stderr, "[threads] every %lu s: the CPU each kind of thread used, 100 = one core busy the whole"
                    " time, %lu cores here (PS3_THREAD_STATS=0 turns this off)\n",
            (unsigned long)(period_ms / 1000), (unsigned long)cores);

    LARGE_INTEGER freq, t_last, t_now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t_last);
    const LARGE_INTEGER t_begin = t_last;
    FILETIME now_ft;
    GetSystemTimeAsFileTime(&now_ft);
    uint64_t period_start = ft64(now_ft);

    for (bool first = true;; first = false) {
        Sum sums[32];
        int nsums = 0;
        double whole = 0.0;
        double busiest = 0.0;
        const char* busiest_label = kOther;
        Top top = {"", 0.0};
        s_nbusy = s_nall = 0;
        s_walker = 0.0;
        QueryPerformanceCounter(&t_now);
        const double wall_100ns = (double)(t_now.QuadPart - t_last.QuadPart) * 1e7 / (double)freq.QuadPart;
        t_last = t_now;

        for (int i = 0; i < s_count; i++) s_threads[i].seen = false;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap != INVALID_HANDLE_VALUE) {
            THREADENTRY32 te;
            te.dwSize = sizeof te;
            for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
                if (te.th32OwnerProcessID != pid) continue;
                int i = 0;
                while (i < s_count && s_threads[i].tid != te.th32ThreadID) i++;
                bool is_new = false;
                if (i == s_count) {
                    if (s_count >= kMaxThreads) continue;
                    HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, te.th32ThreadID);
                    if (!h) continue;
                    s_threads[i] = Thread{te.th32ThreadID, h, 0, 0, false};
                    s_count++;
                    is_new = true;
                }
                Thread& t = s_threads[i];
                t.seen = true;
                FILETIME c, e, k, u;
                if (!GetThreadTimes(t.h, &c, &e, &k, &u)) continue;
                const uint64_t used = ft64(k) + ft64(u);
                // A thread started during the period: all of its time is in the period.
                uint64_t delta = 0, dsys = 0;
                if (!is_new) delta = used - t.last, dsys = ft64(k) - t.sys;
                else if (!first && ft64(c) >= period_start) delta = used, dsys = ft64(k);
                t.last = used;
                t.sys = ft64(k);
                if (first) continue;
                const double v = wall_100ns > 0.0 ? 100.0 * (double)delta / wall_100ns : 0.0;
                char name[64];
                const char* label = kind_of(t.tid, t.h, get_desc, name);
                if (v > top.v && strncmp(name, "ppu ", 4) == 0) { memcpy(top.name, name, sizeof name); top.v = v; }
                note_busy(name, label, (unsigned long)t.tid, v);
                note_all(label, name, (unsigned long)t.tid, v);
                add(sums, &nsums, label, v, wall_100ns > 0.0 ? 100.0 * (double)dsys / wall_100ns : 0.0);
                whole += v;
                if (v > busiest) {
                    busiest = v;
                    busiest_label = label;
                }
            }
            CloseHandle(snap);
        }
        // Threads that ended: let their slots go.
        for (int i = 0; i < s_count;) {
            if (s_threads[i].seen) {
                i++;
                continue;
            }
            CloseHandle(s_threads[i].h);
            s_threads[i] = s_threads[--s_count];
        }
        GetSystemTimeAsFileTime(&now_ft);
        period_start = ft64(now_ft);

        if (!first) {
            if (void (*const tell)(double) = g_gt5_busiest) tell(busiest);
            print_line(sums, nsums, whole, (unsigned long)(period_ms / 1000), (unsigned long)cores, busiest_label, busiest, top);
            gt5_owncore_period(s_all, s_nall, s_walker, wall_100ns * 1e-7);
            gt5_squeeze_threads(s_all, s_nall);
            gt5_busy_period(s_busy, s_nbusy, whole, (unsigned long)cores,
                            (double)(t_now.QuadPart - t_begin.QuadPart) / (double)freq.QuadPart);
        }
        for (DWORD left = period_ms; left;) {   // [parked] looks every second
            const DWORD ms = left < 1500 ? left : 1000;
            Sleep(ms);
            left -= ms;
            gt5_squeeze_second();
        }
    }
    return 0;
}

#else   // Linux: /proc/self/task

struct Thread {
    int tid;
    uint64_t last;   // user + system, clock ticks
    uint64_t sys;    // system
    uint64_t queued; // ready, but without a processor, ns
    bool seen;
};
// "ran waited slices", in ns. 0 where the system doesn't keep it.
uint64_t queued_ns(int tid)
{
    char path[64], buf[96];
    snprintf(path, sizeof path, "/proc/self/task/%d/schedstat", tid);
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    unsigned long long ran = 0, waited = 0;
    return sscanf(buf, "%llu %llu", &ran, &waited) == 2 ? waited : 0;
}
Thread s_threads[kMaxThreads];
int s_count;

double now_s()
{
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

// A thread's name and the time it used so far: "tid (name) state ..." with the times in fields 14 and 15.
bool read_thread(int tid, char* name, size_t name_size, uint64_t* used, uint64_t* in_sys)
{
    char path[64], buf[512];
    snprintf(path, sizeof path, "/proc/self/task/%d/stat", tid);
    FILE* f = fopen(path, "r");
    if (!f) return false;
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    const char* a = strchr(buf, '(');
    const char* z = strrchr(buf, ')');
    if (!a || !z || z < a) return false;
    snprintf(name, name_size, "%.*s", (int)(z - a - 1), a + 1);
    unsigned long long user = 0, sys = 0;
    if (sscanf(z + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &user, &sys) != 2) return false;
    *used = user + sys;
    *in_sys = sys;
    return true;
}

// How much of the guest's memory lies on 2 MB pages (runtime/platform/huge_mem.h): one line, a minute and five minutes in.
void huge_line(double minutes)
{
    FILE* f = fopen("/proc/self/smaps", "r");
    if (!f || !vm_base) { if (f) fclose(f); return; }
    const unsigned long lo = (unsigned long)(uintptr_t)vm_base, hi = lo + 0xFFFFFFFFul;
    unsigned long a, b, kb, used = 0, big = 0;
    char l[512];
    bool in = false;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "%lx-%lx ", &a, &b) == 2) in = a < hi && b > lo;
        else if (in && sscanf(l, "Rss: %lu kB", &kb) == 1) used += kb;
        else if (in && sscanf(l, "AnonHugePages: %lu kB", &kb) == 1) big += kb;
    }
    fclose(f);
    fprintf(stderr, "[huge-mem] %.0f min in: %lu MB of guest memory in use, %lu MB of it on 2 MB pages (PS3_HUGE_MEM=0: don't ask"
                    " for them)\n", minutes, used >> 10, big >> 10);
}

// What the graphics chip and the processor did in the period: ten looks, averaged. Paths are found once; what isn't there
// isn't mentioned.
struct Chip {
    char busy[128], clock[160], watt[160], temp[160];
    int cpus;
    double sbusy, sclock, swatt, stemp, scpu, stop;
    int nbusy, nclock, nwatt, ntemp, ncpu;
};
Chip s_chip;

bool read_num(const char* path, double* v)
{
    if (!path[0]) return false;
    FILE* f = fopen(path, "r");
    if (!f) return false;
    const bool ok = fscanf(f, "%lf", v) == 1;
    fclose(f);
    return ok;
}

void chip_find(int cpus)
{
    Chip& c = s_chip;
    memset(&c, 0, sizeof c);
    c.cpus = cpus;
    double v;
    for (int card = 0; card < 8 && !c.busy[0]; card++) {
        char p[128];
        snprintf(p, sizeof p, "/sys/class/drm/card%d/device/gpu_busy_percent", card);
        if (!read_num(p, &v)) continue;
        memcpy(c.busy, p, sizeof c.busy);
        for (int h = 0; h < 32; h++) {
            char base[96];
            snprintf(base, sizeof base, "/sys/class/drm/card%d/device/hwmon/hwmon%d", card, h);
            snprintf(c.temp, sizeof c.temp, "%s/temp1_input", base);
            if (!read_num(c.temp, &v)) { c.temp[0] = 0; continue; }
            snprintf(c.clock, sizeof c.clock, "%s/freq1_input", base);
            if (!read_num(c.clock, &v)) c.clock[0] = 0;
            snprintf(c.watt, sizeof c.watt, "%s/power1_average", base);
            if (!read_num(c.watt, &v)) snprintf(c.watt, sizeof c.watt, "%s/power1_input", base);
            if (!read_num(c.watt, &v)) c.watt[0] = 0;
            break;
        }
    }
}

void chip_look()
{
    Chip& c = s_chip;
    double v;
    if (read_num(c.busy, &v)) c.sbusy += v, c.nbusy++;
    if (read_num(c.clock, &v)) c.sclock += v * 1e-6, c.nclock++;
    if (read_num(c.watt, &v)) c.swatt += v * 1e-6, c.nwatt++;
    if (read_num(c.temp, &v)) c.stemp += v * 1e-3, c.ntemp++;
    double sum = 0.0, top = 0.0;
    int n = 0;
    for (int i = 0; i < c.cpus && i < 64; i++) {
        char p[96];
        snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", i);
        if (!read_num(p, &v)) break;
        sum += v * 1e-3, n++;
        if (v * 1e-3 > top) top = v * 1e-3;
    }
    if (n) c.scpu += sum / n, c.stop += top, c.ncpu++;
}

void chip_line()
{
    Chip& c = s_chip;
    if (!c.nbusy) return;
    char l[256];
    int n = snprintf(l, sizeof l, "[chip] graphics %.0f %% busy", c.sbusy / c.nbusy);
    if (c.nclock) n += snprintf(l + n, sizeof l - n, " at %.0f MHz", c.sclock / c.nclock);
    if (c.ncpu) n += snprintf(l + n, sizeof l - n, " | processor %.0f MHz, fastest core %.0f", c.scpu / c.ncpu, c.stop / c.ncpu);
    if (c.nwatt) n += snprintf(l + n, sizeof l - n, " | %.1f W", c.swatt / c.nwatt);
    if (c.ntemp) n += snprintf(l + n, sizeof l - n, " | %.0f C", c.stemp / c.ntemp);
    fprintf(stderr, "%s\n", l);
    c.sbusy = c.sclock = c.swatt = c.stemp = c.scpu = c.stop = 0.0;
    c.nbusy = c.nclock = c.nwatt = c.ntemp = c.ncpu = 0;
}

void* stats_thread(void* arg)
{
    const long seconds = (long)(intptr_t)arg;
    pthread_setname_np(pthread_self(), "thread stats");
    const long cores = sysconf(_SC_NPROCESSORS_ONLN);
    const double ticks = (double)sysconf(_SC_CLK_TCK);
    fprintf(stderr, "[threads] every %ld s: the CPU each kind of thread used, 100 = one core busy the whole time, %ld cores"
                    " here (PS3_THREAD_STATS=0 turns this off)\n",
            seconds, cores);
    double t_last = now_s(), huge_at = 60.0;
    chip_find((int)cores);
    const double t_begin = t_last;
    for (bool first = true;; first = false) {
        Sum sums[32];
        int nsums = 0;
        double whole = 0.0, busiest = 0.0;
        const char* busiest_label = kOther;
        Top top = {"", 0.0};
        s_nbusy = s_nall = 0;
        s_walker = 0.0;
        const double t_now = now_s(), wall = t_now - t_last;
        t_last = t_now;
        for (int i = 0; i < s_count; i++) s_threads[i].seen = false;
        DIR* d = opendir("/proc/self/task");
        for (dirent* e = d ? readdir(d) : NULL; e; e = readdir(d)) {
            const int tid = atoi(e->d_name);
            char name[64];
            uint64_t used, in_sys;
            if (tid <= 0 || !read_thread(tid, name, sizeof name, &used, &in_sys)) continue;
            const uint64_t queued = queued_ns(tid);
            int i = 0;
            while (i < s_count && s_threads[i].tid != tid) i++;
            if (i == s_count) {
                if (s_count >= kMaxThreads) continue;
                s_threads[s_count++] = Thread{tid, first ? used : 0, first ? in_sys : 0, first ? queued : 0, false};   // new since the last look: all of its time is
            }                                                                   // in the period
            Thread& t = s_threads[i];
            t.seen = true;
            const uint64_t delta = used >= t.last ? used - t.last : used;       // (a number used again by another thread)
            const uint64_t dsys = in_sys >= t.sys ? in_sys - t.sys : in_sys;
            t.last = used;
            t.sys = in_sys;
            const uint64_t dq = queued >= t.queued ? queued - t.queued : queued;
            t.queued = queued;
            if (first) continue;
            const double v = wall > 0.0 ? 100.0 * (double)delta / ticks / wall : 0.0;
            if (tid == (int)getpid()) strcpy(name, "ppu main");
            const char* label = kind_of((unsigned long)tid, name);
            if (v > top.v && strncmp(name, "ppu ", 4) == 0) { memcpy(top.name, name, sizeof name); top.v = v; }
            note_busy(name, label, (unsigned long)tid, v);
            note_all(label, name, (unsigned long)tid, v);
            add(sums, &nsums, label, v, wall > 0.0 ? 100.0 * (double)dsys / ticks / wall : 0.0, wall > 0.0 ? (double)dq * 1e-7 / wall : 0.0);
            whole += v;
            if (v > busiest) {
                busiest = v;
                busiest_label = label;
            }
        }
        if (d) closedir(d);
        for (int i = 0; i < s_count;) {
            if (s_threads[i].seen) i++;
            else s_threads[i] = s_threads[--s_count];
        }
        const double up = now_s() - t_begin;
        if (!first) {
            if (void (*const tell)(double) = g_gt5_busiest) tell(busiest);
            print_line(sums, nsums, whole, (unsigned long)seconds, (unsigned long)cores, busiest_label, busiest, top);
            chip_line();
            gt5_owncore_period(s_all, s_nall, s_walker, wall);
            gt5_busy_period(s_busy, s_nbusy, whole, (unsigned long)cores, up);
        }
        if (up >= huge_at) {
            huge_line(up / 60.0);
            huge_at = huge_at < 300.0 ? 300.0 : 1e18;
        }
        if (!s_chip.busy[0]) sleep((unsigned)seconds);
        else for (int i = 0; i < 10; i++) {
            const timespec tenth = {seconds / 10, (seconds % 10) * 100000000L};
            nanosleep(&tenth, NULL);
            chip_look();
        }
    }
    return NULL;
}
#endif

void gt5_threadstats_start()
{
    long seconds = 5;
    if (const char* e = getenv("PS3_THREAD_STATS")) {
        if (*e) seconds = strtol(e, NULL, 10);
    }
    if (seconds <= 0) return;
    if (seconds > 60) seconds = 60;
#ifdef _WIN32
    HANDLE h = CreateThread(NULL, 64 * 1024, stats_thread, (LPVOID)(uintptr_t)(seconds * 1000), 0, NULL);
    if (h) CloseHandle(h);
#else
    pthread_t h;
    if (pthread_create(&h, NULL, stats_thread, (void*)(intptr_t)seconds) == 0) pthread_detach(h);
#endif
}

const int s_registered = (ps3_on_loaded(gt5_threadstats_start), 0);

}  // namespace
#endif
