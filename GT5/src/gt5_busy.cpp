// gt5_busy.cpp -- what the busy threads do while the processor holds the frame rate back, in the log.
//
//   [busy] ppu gFKsE: 99 % of a core, 31 fps; 402 looks in 1.6 s, in %. In: 00C69A34 4.2 | 00CF9050 3.1 | vm_read32 2.0 |
//          waiting 9.5 ...
//   [busy] called from: 008D0640 99.1 | 0095B2C4 41.0 | ...  outside the game's code: 00ABA098 6.2 | ...
//   [busy] spu jobs (13 threads): 439 % of a core, 31 fps; 1790 looks in 1.6 s, in %. In: waiting 55.0 | spu_... 4.0 | ...
//   [busy] spu jobs by program: waiting 43.1 | w018CAD00 21.0 | w01599C80 9.2 | the port 8.0 | ...
//   [busy] w01599C80 ran in 18.2 % of them: its own code 9.1, the port 4.0, waiting 5.1. Waiting: cv_wait < spu_rdch from
//          w01599C80:00018F04 3.0 | ... The port: spu_mfc_cmd from w01599C80:000049C8 1.1 | ...
//   [busy] rsx walker: ...
//   [busy] rsx walker, places: rsx_live_draw_sink_end_impl+1a40 1.3 | ...  waits in: gcm_fifo_kick_wait_inner 9.0 | ...
//          libraries called by: ld_upload_pixel_constants 1.1 | ...
//
// [threads] says which thread is the limit, not why. Eight digits are the game's own code: in the first line the function
// the thread was in, in the second the places it was called from (return addresses, found through the frames the game keeps
// in its own memory). Names are the port's own functions (gt5_names.cpp; "exe+" where there is none) or a system library's
// ("ntdll!RtlQueryPerformanceCounter"; "ntdll+1A2B0" for one it does not name; Linux: "(in the system)" when the thread was
// in a call to the system there, or ready to go on after one and waiting for a processor). "waiting" is asleep; work the system does for
// a thread has its call's name ("ntdll!NtAlertThreadByThreadId": waking another thread); "outside" lists where the game's code called those from. The drawing thread is
// looked at longer, and its places are the 16 bytes of code it was in (hexadecimal, from the function's start). Where it
// waits has a line of its own, the function that waited first and then the ones that called it.
//
// The fourth kind of look is gt5_timeline.cpp's: a few frames step by step, the [tl] lines.
//
// A look stops a thread for some millionths of a second. Only while a "ppu" thread uses 85 % of a core, or half of one
// while the whole processor is three quarters busy, or the picture is slow (under 57 a second) with nearly half the
// processor busy; twice in a row, not in the first minute, 25 s apart, 22 times a run, one kind of look each time.
// PS3_BUSY=0 turns it off, PS3_BUSY=<n> sets how many times a run.

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))

#ifdef _WIN32
#include <windows.h>
#else
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <link.h>
#include <errno.h>
#include <signal.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#endif
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_busy.h"
#include "gt5_names.h"
#include "gt5_timeline.h"
#include "spu_waits.h"
#include "sys_ppu_thread.h"

extern "C" uint8_t* vm_base;
extern "C" uint32_t ppu_prof_resolve_host(void* host);        // ppu_loader.cpp: the last converted function at or before it
extern "C" uint32_t cellGcm_flip_present_count(void);
extern "C" unsigned long long spurs_run_nojob(void);          // cellSpurs.c: requested runs that found every job taken
extern "C" void spurs_run_totals(unsigned long long out[6]);   // cellSpurs.c: runs, sleeps, wakes, passes, direct passes, probes
extern "C" void spu_wwsprof_window(int on);                   // spu_drain.c: note which job runs on a thread
extern "C" uint32_t spu_wwsprof_job_of(unsigned long tid);    // ... and which one that is: its program's address, 0 = none

namespace {

// ---- counting -------------------------------------------------------------------------------------------------------
struct Count {
    uint64_t key;
    unsigned n;
};
const int kSlots = 2048;   // a second and a half in a race: some 300 functions and 500 return addresses

struct Table {
    Count c[kSlots];
    void clear() { memset(c, 0, sizeof c); }
    void add(uint64_t key)
    {
        if (!key) return;
        uint32_t i = (uint32_t)((key ^ (key >> 17)) * 2654435761u) % kSlots;
        for (int k = 0; k < kSlots; k++, i = (i + 1) % kSlots) {
            if (c[i].key == key) { c[i].n++; return; }
            if (!c[i].key) { c[i].key = key; c[i].n = 1; return; }
        }
    }
    bool take_top(Count* out)   // the biggest, taken out
    {
        int b = -1;
        for (int i = 0; i < kSlots; i++)
            if (c[i].n && (b < 0 || c[i].n > c[b].n)) b = i;
        if (b < 0) return false;
        *out = c[b];
        c[b].n = 0;
        return true;
    }
};
Table s_in, s_from, s_out, s_place;

// ---- where an address of the program lies ----------------------------------------------------------------------------
const uint64_t kSys = 1ull << 59;   // with a library function: in a call to the system there
const uint64_t kGame = 1ull << 62, kExe = 1ull << 61, kWait = 1ull << 60;   // what a key of s_in is; without: a module

#ifdef _WIN32
uintptr_t function_start(uintptr_t pc)
{
    DWORD64 base = 0;
    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(pc, &base, NULL);
    for (int i = 0; f && i < 8; i++) {   // a part of a function that lies elsewhere names the rest of it
        const uint8_t* u = (const uint8_t*)base + f->UnwindData;
        if (!((u[0] >> 3) & 4 /* UNW_FLAG_CHAININFO */)) break;
        f = (PRUNTIME_FUNCTION)(u + 4 + 2 * ((u[2] + 1) & ~1));
    }
    if (f) return (uintptr_t)base + f->BeginAddress;
    // A function that calls nothing and keeps nothing on the stack has no entry: the converted function before it, when
    // no function with an entry lies in between.
    const uint32_t g = ppu_prof_resolve_host((void*)pc);
    if (!g) return 0;
    uintptr_t lo = pc > 0x20000 ? pc - 0x20000 : 1, hi = pc;   // g's code starts in (lo, hi], or further down
    if (ppu_prof_resolve_host((void*)lo) == g) return 0;
    while (hi - lo > 1) {
        const uintptr_t mid = lo + (hi - lo) / 2;
        if (ppu_prof_resolve_host((void*)mid) == g) hi = mid; else lo = mid;
    }
    for (uintptr_t a = hi & ~(uintptr_t)15; a < pc; a += 16)
        if (RtlLookupFunctionEntry(a, &base, NULL)) return 0;
    return hi;
}
uintptr_t module_of(uintptr_t pc)
{
    HMODULE m = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pc, &m);
    return (uintptr_t)m;
}
uintptr_t own_module() { return (uintptr_t)GetModuleHandleA(NULL); }
// The library's own table of names: the nearest name at or before pc, and where it starts. 0: none.
uintptr_t export_before(uintptr_t m, uintptr_t pc, const char** name)
{
    const IMAGE_NT_HEADERS64* const nt = (const IMAGE_NT_HEADERS64*)(m + ((const IMAGE_DOS_HEADER*)m)->e_lfanew);
    const IMAGE_DATA_DIRECTORY d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!d.VirtualAddress || !d.Size) return 0;
    const IMAGE_EXPORT_DIRECTORY* const e = (const IMAGE_EXPORT_DIRECTORY*)(m + d.VirtualAddress);
    const DWORD* const at = (const DWORD*)(m + e->AddressOfFunctions);
    const DWORD* const names = (const DWORD*)(m + e->AddressOfNames);
    const WORD* const which = (const WORD*)(m + e->AddressOfNameOrdinals);
    const DWORD want = (DWORD)(pc - m);
    DWORD best = 0;
    for (DWORD i = 0; i < e->NumberOfNames; i++) {
        const DWORD a = at[which[i]];
        if (a > want || a < best || (a >= d.VirtualAddress && a < d.VirtualAddress + d.Size)) continue;   // the last: another library's
        if (a == best && *name && strncmp((const char*)(m + names[i]), "Nt", 2) != 0) continue;           // NtX and ZwX are one
        best = a;
        *name = (const char*)(m + names[i]);
    }
    return best ? m + best : 0;
}
// The start of the library function pc is in: a named one, or one of its own (then *name stays NULL). 0: not known.
uintptr_t library_function(uintptr_t m, uintptr_t pc, const char** name)
{
    const char* n = NULL;
    const uintptr_t x = export_before(m, pc, &n), f = function_start(pc);
    if (x && f <= x) { *name = n; return x; }
    return f;
}
void module_name(uintptr_t m, char* out, size_t n)
{
    char p[MAX_PATH] = "?";
    GetModuleFileNameA((HMODULE)m, p, sizeof p);
    const char* b = strrchr(p, '\\');
    snprintf(out, n, "%s", b ? b + 1 : p);
    if (char* dot = strrchr(out, '.')) *dot = 0;
}
#else
struct eh_bases { void *tbase, *dbase, *func; };
extern "C" const void* _Unwind_Find_FDE(void* pc, struct eh_bases* b) __attribute__((weak));   // libgcc
uintptr_t function_start(uintptr_t pc)
{
    eh_bases b = {NULL, NULL, NULL};
    if (!_Unwind_Find_FDE || !_Unwind_Find_FDE((void*)pc, &b)) return 0;
    return (uintptr_t)b.func;
}
uintptr_t module_of(uintptr_t pc)
{
    Dl_info i;
    return dladdr((void*)pc, &i) ? (uintptr_t)i.dli_fbase : 0;
}
uintptr_t own_module()
{
    static const uintptr_t m = module_of((uintptr_t)(void*)&own_module);
    return m;
}
// The functions a C library has in several versions and picks one of by the processor: dladdr doesn't know the versions' names
// (AlexWooz: a fifth of the SPU jobs' time on a Steam Deck was "libc"), dlsym gives the one picked.
const char* picked_function(uintptr_t f)
{
    static const char* const name[] = {"memcpy", "memmove", "memset", "memcmp", "memchr", "strlen", "strcmp", "strncmp", "strchr", "strrchr"};
    static uintptr_t at[sizeof name / sizeof *name];
    static const bool asked = [] {
        for (size_t i = 0; i < sizeof name / sizeof *name; i++) at[i] = (uintptr_t)dlsym(RTLD_DEFAULT, name[i]);
        return true;
    }();
    (void)asked;
    for (size_t i = 0; f && i < sizeof name / sizeof *name; i++) if (at[i] == f) return name[i];
    // memcpy and memmove are entries into one stretch of code that starts a little before them (libc+176380 in AlexWooz's
    // log of test build 50)
    for (size_t i = 0; f && i < 3; i++) if (at[i] > f && at[i] - f <= 0x100) return name[i];
    return NULL;
}
uintptr_t library_function(uintptr_t, uintptr_t pc, const char** name)
{
    Dl_info i;
    if (dladdr((void*)pc, &i) && i.dli_sname && i.dli_saddr) {
        *name = i.dli_sname;
        return (uintptr_t)i.dli_saddr;
    }
    const uintptr_t f = function_start(pc);
    *name = picked_function(f);
    return f;
}
// The C library's build, for looking up afterwards what "libc+1A2B0" is.
int build_id(dl_phdr_info* i, size_t, void* out)
{
    if (!i->dlpi_name || !strstr(i->dlpi_name, "libc.so")) return 0;
    for (int k = 0; k < i->dlpi_phnum; k++) {
        if (i->dlpi_phdr[k].p_type != PT_NOTE) continue;
        const uint8_t* p = (const uint8_t*)(i->dlpi_addr + i->dlpi_phdr[k].p_vaddr);
        const uint8_t* const end = p + i->dlpi_phdr[k].p_memsz;
        while (p + 12 <= end) {
            uint32_t h[3];              // the name's size, the note's, its type
            memcpy(h, p, sizeof h);
            const uint8_t* const d = p + 12 + ((h[0] + 3u) & ~3u);
            if (h[2] == 3 && h[0] == 4 && memcmp(p + 12, "GNU", 4) == 0 && h[1] <= 32 && d + h[1] <= end) {
                for (uint32_t b = 0; b < h[1]; b++) snprintf((char*)out + b * 2, 3, "%02x", d[b]);
                return 1;
            }
            p = d + ((h[1] + 3u) & ~3u);
        }
    }
    return 1;
}
void module_name(uintptr_t m, char* out, size_t n)
{
    Dl_info i;
    const char* p = m && dladdr((void*)m, &i) && i.dli_fname ? i.dli_fname : "?";
    const char* b = strrchr(p, '/');
    snprintf(out, n, "%s", b ? b + 1 : p);
    if (char* dot = strstr(out, ".so")) *dot = 0;
}
#endif

uint64_t key_of(uintptr_t pc)
{
    const uintptr_t m = module_of(pc);
    if (m != own_module()) {
        const char* n = NULL;
        const uintptr_t f = m ? library_function(m, pc, &n) : 0;
#ifndef _WIN32
        const uint8_t* const b = (const uint8_t*)pc;
        if (f && (!n || strcmp(n, "syscall") == 0) && pc >= f + 2 && b[-2] == 0x0F && b[-1] == 0x05) return kSys | (uint64_t)f;   // after a `syscall`
#endif
        return f ? (uint64_t)f : m ? (uint64_t)m : 1;
    }
    const uintptr_t f = function_start(pc);
    if (!f) return kExe | (pc - m);
    // Exactly a converted function's start: the answer changes from the byte before it to it.
    const uint32_t g = ppu_prof_resolve_host((void*)f);
    if (g && g != ppu_prof_resolve_host((void*)(f - 1))) return kGame | g;
    return kExe | (f - m);
}

void name_of(uint64_t key, char* out, size_t n)
{
    if (key == kWait) snprintf(out, n, "waiting");
    else if ((key & (kSys | kGame | kExe)) == kSys) {
        name_of(key & ~kSys, out, n);
        const size_t l = strlen(out);
        snprintf(out + l, n - l, " (in the system)");
    }
    else if (key & kGame) snprintf(out, n, "%08X", (uint32_t)key);
    else if (key & kExe) snprintf(out, n, "exe+%llX", (unsigned long long)(key & ~kExe));
    else {
        const uintptr_t m = module_of((uintptr_t)key);
        const char* f = NULL;
        module_name(m ? m : (uintptr_t)key, out, n);
        if (!m || (uintptr_t)key == m) return;
        library_function(m, (uintptr_t)key, &f);
        const size_t l = strlen(out);
        if (f) snprintf(out + l, n - l, "!%s", f);
        else snprintf(out + l, n - l, "+%llX", (unsigned long long)(key - m));
    }
}

// The calls a thread is in, the last first: where each returns to, in this program's code only.
const int kChain = 10;
#ifdef _WIN32
// From a copy of the top of its stack, taken while it was stopped, with the system's own unwinder. c: its registers then.
// The registers that point into the stack are moved into the copy, before the first step and after each.
const size_t kStack = 16384;
alignas(16) uint8_t s_copy[(1 << 20) + kStack];   // a frame larger than the copy ends in the empty rest (never touched, never paid for)
void unwind(CONTEXT* c, size_t have, uintptr_t* chain)
{
    const DWORD64 low = c->Rsp, high = low + have, to = (DWORD64)s_copy + (low & 15), end = to + have;
    auto fix = [&](DWORD64& v) { if (v >= low && v < high) v += to - low; };
    auto all = [&] { fix(c->Rsp); fix(c->Rbx); fix(c->Rbp); fix(c->Rsi); fix(c->Rdi); fix(c->R12); fix(c->R13); fix(c->R14); fix(c->R15); };
    const uintptr_t m = own_module();
    all();
    for (int d = 0, n = 0; d < 40 && n < kChain && c->Rsp >= to && c->Rsp + 8 <= end && c->Rip; d++) {
        DWORD64 base;
        const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c->Rip, &base, NULL);
        if (f) {
            void* data;
            DWORD64 frame;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c->Rip, f, c, &data, &frame, NULL);
        } else {   // a function without a frame
            memcpy(&c->Rip, (const void*)c->Rsp, 8);
            c->Rsp += 8;
        }
        all();
        if (c->Rip && module_of((uintptr_t)c->Rip) == m) chain[n++] = (uintptr_t)c->Rip;
    }
}
#else
// The words on its stack that lie behind a call in this program's code. A left-over from an earlier call can look like one
// too, so now and then it is wrong.
const int kWords = 256;
void unwind(const uintptr_t* stack, uintptr_t* chain)
{
    const uintptr_t m = own_module();
    for (int i = 0, n = 0; i < kWords && n < kChain; i++) {
        const uintptr_t v = stack[i];
        if (v < m + 0x1000 || v > m + 0x40000000 || module_of(v) != m || !function_start(v)) continue;
        const uint8_t* const p = (const uint8_t*)v;
        if (p[-5] == 0xE8 || p[-2] == 0xFF || p[-3] == 0xFF || p[-6] == 0xFF || p[-7] == 0xFF) chain[n++] = v;
    }
}
#endif

// ---- what a job does outside its own code ----------------------------------------------------------------------------
// One look at a thread that runs a job: the job, whether the thread was asleep, where it was (0: in a system library), and
// what its calls return to, the last call first. Offsets from where the program was loaded.
const int kJobLooks = 2400;
struct JobLook {
    uint32_t job;
    bool asleep;
    uint64_t at[1 + kChain];
};
JobLook s_look[kJobLooks];
int s_looks;

void add_job(uint32_t job, bool asleep, uintptr_t pc, const uintptr_t* chain)
{
    if (!job || s_looks == kJobLooks) return;
    JobLook& l = s_look[s_looks++];
    memset(&l, 0, sizeof l);
    l.job = job;
    l.asleep = asleep;
    const uintptr_t m = own_module();
    if (pc && module_of(pc) == m) l.at[0] = pc - m;
    for (int i = 0; i < kChain && chain[i]; i++) l.at[1 + i] = chain[i] - 1 - m;
}

// "gt5_w01599C80_spu_func_00018F04_sv" -> "w01599C80:00018F04"
void short_name(const char* s, char* out, size_t n)
{
    const char* f = strstr(s, "_spu_func_");
    if (strncmp(s, "gt5_", 4) == 0 && f && f - s == 13) snprintf(out, n, "%.9s:%.8s", s + 4, f + 10);
    else snprintf(out, n, "%s", s);
}

// A line for each of the jobs that ran in the most looks.
void say_jobs(unsigned looks)
{
    static uint64_t at[GT5_NAMES_MOST];
    static char name[GT5_NAMES_MOST][64], prog[GT5_NAMES_MOST][12];
    int n = 0;
    auto place = [&](uint64_t a) {     // by the function it lies in, so that there are few
        const uintptr_t f = function_start(own_module() + (uintptr_t)a);
        return f ? (uint64_t)(f - own_module()) : a;
    };
    for (int i = 0; i < s_looks; i++)
        for (uint64_t& a : s_look[i].at) {
            if (!a) continue;
            a = place(a);
            int k = 0;
            while (k < n && at[k] != a) k++;
            if (k == n && n < GT5_NAMES_MOST) at[n++] = a;
        }
    if (!n || !gt5_names(at, n, name, prog)) return;
    for (int row = 0; row < 4; row++) {
        uint32_t job = 0;
        unsigned most = 0;
        for (int i = 0; i < s_looks; i++) {
            if (!s_look[i].job) continue;
            unsigned c = 0;
            for (int j = i; j < s_looks; j++) c += s_look[j].job == s_look[i].job;
            if (c > most) { most = c; job = s_look[i].job; }
        }
        if (!job || most * 100 < looks) return;
        struct Text { char s[172]; unsigned n; };
        static Text text[2][160];     // the port, asleep
        int m[2] = {0, 0};
        unsigned own = 0, sum[2] = {0, 0};
        for (int i = 0; i < s_looks; i++) {
            JobLook& l = s_look[i];
            if (l.job != job) continue;
            l.job = 0;
            const char *first = NULL, *last = NULL, *from = NULL;     // the port's innermost and outermost function, the job's
            bool here = false;
            for (int k = 0; k <= kChain && !from; k++) {
                if (!l.at[k]) continue;
                int q = 0;
                while (q < n && at[q] != l.at[k]) q++;
                if (q == n || !name[q][0]) continue;
                if (prog[q][0]) { from = name[q]; here = k == 0; }
                else { if (!first) first = name[q]; last = name[q]; }
            }
            if (here && !l.asleep) { own++; continue; }
            const int w = l.asleep;
            sum[w]++;
            if (!l.at[0] && !l.at[1]) continue;     // Linux: woken before its stack was read
            char s[172], f[64];
            short_name(from ? from : "?", f, sizeof f);
            if (!first) snprintf(s, sizeof s, "a library from %s", f);
            else if (first == last) snprintf(s, sizeof s, "%.40s from %s", first, f);
            else snprintf(s, sizeof s, "%.40s < %.40s from %s", first, last, f);
            int q = 0;
            while (q < m[w] && strcmp(text[w][q].s, s) != 0) q++;
            if (q == m[w]) { if (q == 160) continue; memcpy(text[w][q].s, s, sizeof s); text[w][q].n = 0; m[w]++; }
            text[w][q].n++;
        }
        static char line[2600];
        const double per = 100.0 / looks;
        size_t len = (size_t)snprintf(line, sizeof line, "[busy] w%08X ran in %.1f %% of them: its own code %.1f, the port %.1f, waiting %.1f.",
                                      job, most * per, own * per, sum[0] * per, sum[1] * per);
        for (int w = 1; w >= 0; w--) {
            if (!m[w]) continue;
            len += (size_t)snprintf(line + len, sizeof line - len, " %s", w ? "Waiting:" : "The port:");
            for (int k = 0; k < 9 && len + 240 < sizeof line; k++) {
                int b = 0;
                for (int q = 1; q < m[w]; q++) if (text[w][q].n > text[w][b].n) b = q;
                if (!text[w][b].n || text[w][b].n * per < 0.1) break;
                len += (size_t)snprintf(line + len, sizeof line - len, "%s %s %.1f", k ? " |" : "", text[w][b].s, text[w][b].n * per);
                text[w][b].n = 0;
            }
            len += (size_t)snprintf(line + len, sizeof line - len, ".");
        }
        fprintf(stderr, "%s\n", line);
    }
}

// Where the drawing thread was asleep: the function that waited and up to three that called it, the most frequent first.
void say_draw_waits(unsigned looks)
{
    static uint64_t at[GT5_NAMES_MOST];
    static char name[GT5_NAMES_MOST][64], prog[GT5_NAMES_MOST][12];
    int n = 0;
    for (int i = 0; i < s_looks; i++)
        for (int k = 1; k <= kChain; k++) {
            uint64_t& a = s_look[i].at[k];
            if (!a) break;
            if (const uintptr_t f = function_start(own_module() + (uintptr_t)a)) a = (uint64_t)(f - own_module());
            int q = 0;
            while (q < n && at[q] != a) q++;
            if (q == n && n < GT5_NAMES_MOST) at[n++] = a;
        }
    if (!n || !gt5_names(at, n, name, prog)) return;
    struct Text { char s[140]; unsigned n; };
    static Text text[160];
    int m = 0;
    for (int i = 0; i < s_looks; i++) {
        char s[140] = "";
        size_t len = 0;
        const char* last = "";
        for (int k = 1, got = 0; k <= kChain && got < 4 && s_look[i].at[k]; k++) {
            int q = 0;
            while (q < n && at[q] != s_look[i].at[k]) q++;
            if (q == n || !name[q][0] || strcmp(last, name[q]) == 0) continue;
            len += (size_t)snprintf(s + len, sizeof s - len, "%s%.32s", got++ ? " < " : "", last = name[q]);
        }
        if (!s[0]) continue;
        int q = 0;
        while (q < m && strcmp(text[q].s, s) != 0) q++;
        if (q == m) { if (m == 160) continue; memcpy(text[m].s, s, sizeof s); text[m++].n = 0; }
        text[q].n++;
    }
    static char line[2600];
    size_t len = (size_t)snprintf(line, sizeof line, "[busy] rsx walker asleep in:");
    for (int k = 0; k < 14 && len + 160 < sizeof line; k++) {
        int b = 0;
        for (int q = 1; q < m; q++) if (text[q].n > text[b].n) b = q;
        if (!m || !text[b].n || text[b].n * 100.0 / looks < 0.3) break;
        len += (size_t)snprintf(line + len, sizeof line - len, "%s %s %.1f", k ? " |" : "", text[b].s, text[b].n * 100.0 / looks);
        text[b].n = 0;
    }
    if (m) fprintf(stderr, "%s\n", line);
}

// ---- one look -------------------------------------------------------------------------------------------------------
#ifdef _WIN32
uintptr_t pc_now(HANDLE h, bool* asleep, uintptr_t* chain)
{
    if (chain) memset(chain, 0, kChain * sizeof *chain);
    *asleep = false;
    if (SuspendThread(h) == (DWORD)-1) return 0;
    CONTEXT c;
    c.ContextFlags = chain ? CONTEXT_CONTROL | CONTEXT_INTEGER : CONTEXT_CONTROL;
    const BOOL ok = GetThreadContext(h, &c);
    SIZE_T have = 0;
    MEMORY_BASIC_INFORMATION in;
    if (chain && ok && VirtualQuery((LPCVOID)c.Rsp, &in, sizeof in)) {
        const size_t rest = (size_t)in.BaseAddress + in.RegionSize - (size_t)c.Rsp;
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)c.Rsp, s_copy + (c.Rsp & 15), rest < kStack ? rest : kStack, &have)) have = 0;
    }
    ResumeThread(h);
    if (!ok) return 0;
    // Right after a system library's "syscall" instruction: asleep, or the system works for it (then the call's name says what).
    static const uintptr_t s_nt = (uintptr_t)GetModuleHandleA("ntdll.dll"), s_win = (uintptr_t)GetModuleHandleA("win32u.dll");
    const uintptr_t m = module_of((uintptr_t)c.Rip);
    const uint8_t* const p = (const uint8_t*)c.Rip;
    if (m && (m == s_nt || m == s_win) && p[-2] == 0x0F && p[-1] == 0x05) {
        const char* n = NULL;
        export_before(m, (uintptr_t)c.Rip, &n);
        *asleep = !n || strstr(n, "Wait") || strstr(n, "Delay") || strstr(n, "Yield") || strstr(n, "RemoveIoCompletion") || strstr(n, "GetMessage");
    }
    const uintptr_t pc = (uintptr_t)c.Rip;
    if (have) unwind(&c, have, chain);
    return pc;
}
double now_s()
{
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / (double)f.QuadPart;
}
void nap(int ms) { Sleep((DWORD)ms); }
#else
int s_sig;
volatile uintptr_t s_pc;
uintptr_t* volatile s_stack;
void on_look(int, siginfo_t*, void* uc)
{
    if (s_stack) {
        iovec to = {(void*)s_stack, kWords * sizeof(uintptr_t)};
        iovec from = {(void*)((ucontext_t*)uc)->uc_mcontext.gregs[REG_RSP], to.iov_len};
        const int e = errno;
        process_vm_readv(getpid(), &to, 1, &from, 1, 0);
        errno = e;
    }
    __atomic_store_n(&s_pc, (uintptr_t)((ucontext_t*)uc)->uc_mcontext.gregs[REG_RIP], __ATOMIC_RELEASE);
}
double now_s()
{
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
void nap(int ms) { usleep((useconds_t)ms * 1000 + 500); }
// A thread that sleeps is left alone: the signal would end its wait early.
uintptr_t pc_now(int tid, bool* asleep, uintptr_t* chain)
{
    static uintptr_t stack[kWords];
    if (chain) { memset(chain, 0, kChain * sizeof *chain); memset(stack, 0, sizeof stack); }
    char p[64], b[256];
    *asleep = false;
    snprintf(p, sizeof p, "/proc/self/task/%d/stat", tid);
    FILE* f = fopen(p, "r");
    if (!f) return 0;
    const size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    b[n] = 0;
    const char* z = strrchr(b, ')');
    if (!z || z[1] != ' ') return 0;
    if (z[2] != 'R') {
        *asleep = true;
        if (!chain) return 0;
        snprintf(p, sizeof p, "/proc/self/task/%d/syscall", tid);   // "<call> <its arguments> <stack> <place>"; "running" if it woke meanwhile
        if (!(f = fopen(p, "r"))) return 0;
        const size_t k = fread(b, 1, sizeof b - 1, f);
        fclose(f);
        b[k] = 0;
        char* const pc = strrchr(b, ' ');
        if (!pc) return 0;
        *pc = 0;
        const char* const sp = strrchr(b, ' ');
        const uintptr_t at = sp ? (uintptr_t)strtoull(sp + 1, NULL, 16) : 0;
        if (!at) return 0;
        iovec to = {stack, sizeof stack}, from = {(void*)at, sizeof stack};
        if (process_vm_readv(getpid(), &to, 1, &from, 1, 0) > 0) unwind(stack, chain);
        return 0;
    }
    s_stack = chain ? stack : NULL;
    __atomic_store_n(&s_pc, (uintptr_t)0, __ATOMIC_RELEASE);
    if (syscall(SYS_tgkill, (long)getpid(), (long)tid, (long)s_sig) != 0) return 0;
    for (int i = 0; i < 100; i++) {
        if (const uintptr_t pc = __atomic_load_n(&s_pc, __ATOMIC_ACQUIRE)) {
            if (chain) unwind(stack, chain);
            return pc;
        }
        usleep(50);
    }
    return 0;
}
#endif

uint64_t guest64(uint32_t a)
{
    uint64_t v;
    memcpy(&v, vm_base + a, 8);
    return __builtin_bswap64(v);
}

// The places the thread's calls return to, through the frames on the game's own stack: a frame's first word is the frame
// before it, whose third word keeps the return address. Each place counts once a look.
void add_callers(const ppu_thread_info* t)
{
    uint32_t seen[48], sp = (uint32_t)t->ctx.gpr[1];
    int n = 0;
    const uint32_t end = sp + (2u << 20);   // no frame lies further up than that
    if (end < sp) return;
    for (int d = 0; d < 48; d++) {
        if (sp < 0x10000u || (sp & 15u)) break;
        const uint64_t up = guest64(sp);
        if (up <= sp || up >= end || (up & 15u)) break;
        const uint32_t lr = (uint32_t)guest64((uint32_t)up + 16u);
        sp = (uint32_t)up;
        if (lr < 0x10000u || lr >= 0x10000000u || (lr & 3u)) continue;
        int i = 0;
        while (i < n && seen[i] != lr) i++;
        if (i < n) continue;
        seen[n++] = lr;
        s_from.add(kGame | lr);
    }
}

const ppu_thread_info* find_thread(const char* name)   // "ppu <guest name>"; the system may have cut it
{
    const char* g = name + 4;
    if (strcmp(g, "main") == 0) return &g_ppu_threads[0];
    const size_t n = strlen(g);
    for (int i = 0; i < PPU_THREAD_MAX; i++)
        if (g_ppu_threads[i].state != PPU_THREAD_STATE_FREE && n && strncmp(g_ppu_threads[i].name, g, n) == 0) return &g_ppu_threads[i];
    return NULL;
}

// programs: a second line, with the sum for each SPU program: its converted and its native functions.
void put(char* line, size_t size, const char* head, Table& t, unsigned looks, int most, double least, char* programs = NULL, size_t psize = 0)
{
    const int kNames = GT5_NAMES_MOST;
    static Count c[kNames];
    static char name[kNames][64], own[kNames][64], in[kNames][12];
    static uint64_t at[kNames];
    static int from[kNames];
    int n = 0, k = 0;
    while (n < kNames && t.take_top(&c[n])) n++;
    for (int i = 0; i < n; i++) {
        name_of(c[i].key, name[i], sizeof name[i]);
        if (c[i].key != kWait && !(c[i].key & kGame) && (c[i].key & kExe)) { at[k] = c[i].key & ~kExe; from[k++] = i; }
    }
    if (k && gt5_names(at, k, own, in))
        for (int i = 0; i < k; i++) if (own[i][0]) memcpy(name[from[i]], own[i], sizeof own[i]);
    if (programs && k) {
        static char lib[kNames][32];
        struct Sum { const char* what; unsigned n; } sum[96];
        int m = 0;
        for (int i = 0, j = 0; i < n; i++) {
            const char* what = name[i];   // "waiting", a system library (all its functions together)
            if (c[i].key != kWait && !(c[i].key & (kGame | kExe))) {
                snprintf(lib[i], sizeof lib[i], "%.*s%s", (int)strcspn(name[i], "!+"), name[i], c[i].key & kSys ? " (system)" : "");
                what = lib[i];
            }
            if (j < k && from[j] == i) { what = in[j][0] ? in[j] : own[j][0] ? "the port" : "no name"; j++; }
            else if (c[i].key & kGame) what = "game code";
            int q = 0;
            while (q < m && strcmp(sum[q].what, what) != 0) q++;
            if (q == m) { if (m == 96) continue; sum[m].what = what; sum[m++].n = 0; }
            sum[q].n += c[i].n;
        }
        size_t len = strlen(programs);
        for (int i = 0; i < 40 && len + 40 < psize; i++) {
            int b = 0;
            for (int q = 1; q < m; q++) if (sum[q].n > sum[b].n) b = q;
            const double v = 100.0 * sum[b].n / looks;
            if (v < 0.1) break;
            len += (size_t)snprintf(programs + len, psize - len, "%s %s %.1f", i ? " |" : "", sum[b].what, v);
            sum[b].n = 0;
        }
    }
    // Several places of one function are one entry.
    for (int i = 0; i < n; i++)
        for (int j = i + 1; c[i].n && j < n; j++)
            if (c[j].n && strcmp(name[i], name[j]) == 0) { c[i].n += c[j].n; c[j].n = 0; }
    size_t len = strlen(line);
    for (int i = 0; i < most && len + 80 < size; i++) {
        int b = -1;
        for (int j = 0; j < n; j++) if (c[j].n && (b < 0 || c[j].n > c[b].n)) b = j;
        if (b < 0) break;
        const double v = 100.0 * c[b].n / looks;
        if (v < least) break;
        len += (size_t)snprintf(line + len, size - len, "%s %s %.1f", i ? " |" : head, name[b], v);
        c[b].n = 0;
    }
}

// The drawing thread's busiest places, by function and distance from its start.
void put_places(char* line, size_t size, unsigned looks)
{
    const int kPlaces = 56;
    static char own[kPlaces][64];
    uint64_t at[kPlaces], start[kPlaces];
    Count c[kPlaces];
    int n = 0;
    while (n < kPlaces && s_place.take_top(&c[n]) && c[n].n > 1) { at[n] = (c[n].key << 4) + 15; n++; }
    if (!n || !gt5_names(at, n, own, NULL, start)) return;
    size_t len = strlen(line);
    for (int i = 0; i < n && len + 100 < size; i++)
        len += (size_t)snprintf(line + len, size - len, "%s %s+%llx %.1f", i ? " |" : "", own[i][0] ? own[i] : "?",
                                (unsigned long long)((at[i] - start[i]) & ~15ull), 100.0 * c[i].n / looks);
}

const int kThreads = 32;

// What the SPU threads waited for in s seconds, counted by the runtime: each sleep and wake is work for the system.
struct Waits { unsigned long long run[6], nojob; uint64_t at[SPU_WAITS_N]; };
Waits waits_now()
{
    Waits w;
    spurs_run_totals(w.run);
    w.nojob = spurs_run_nojob();
    for (int i = 0; i < SPU_WAITS_N; i++) w.at[i] = __atomic_load_n(&g_spu_waits[i], __ATOMIC_RELAXED);
    return w;
}
void say_waits(const Waits& a, double s)
{
    const Waits b = waits_now();
    auto r = [&](int i) { return (double)(b.run[i] - a.run[i]) / s; };
    auto n = [&](int i) { return (double)(b.at[i] - a.at[i]) / s; };
    fprintf(stderr, "[busy] spu jobs, a second: %.0f runs (%.0f unasked, %.0f found every job taken), workers asleep %.0f times and woken %.0f, scheduler passes %.0f (direct %.0f); polls %.0f"
                    " (yields %.0f, naps %.0f, sleeps %.0f), loops let through %.0f; a taken line lock: yields %.0f, sleeps %.0f; empty channel %.0f\n",
            r(0), r(5), (double)(b.nojob - a.nojob) / s, r(1), r(2), r(3) + r(4), r(4), n(SPU_WAITS_POLLS), n(SPU_WAITS_POLL_YIELD), n(SPU_WAITS_POLL_NAP), n(SPU_WAITS_POLL_SLEEP),
            n(SPU_WAITS_LOOPS) > n(SPU_WAITS_POLLS) ? n(SPU_WAITS_LOOPS) - n(SPU_WAITS_POLLS) : 0.0, n(SPU_WAITS_LOCK_YIELD), n(SPU_WAITS_LOCK_SLEEP), n(SPU_WAITS_CHANNEL));
}

// what: the start of the line; one thread, or several of a kind looked at in turn. game: its frames are the game's own.
void look(const char* what, const unsigned long* tid, int n, double used, const ppu_thread_info* t)
{
    unsigned long id[kThreads];
#ifdef _WIN32
    HANDLE h[kThreads];
    int m = 0;
    for (int i = 0; i < n && m < kThreads; i++)
        if ((h[m] = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, (DWORD)tid[i])) != NULL) id[m++] = tid[i];
    if (!m) return;
#else
    if (!s_sig) {
        struct sigaction a;
        memset(&a, 0, sizeof a);
        a.sa_sigaction = on_look;
        a.sa_flags = SA_SIGINFO | SA_RESTART;
        s_sig = SIGRTMIN + 9;
        if (sigaction(s_sig, &a, NULL) != 0) { s_sig = -1; return; }
        char id[72] = "";
        dl_iterate_phdr(build_id, id);
        if (id[0]) fprintf(stderr, "[busy] libc's build ID: %s\n", id);
    }
    if (s_sig < 0) return;
    int h[kThreads];
    int m = 0;
    for (int i = 0; i < n && m < kThreads; i++) { h[m] = (int)tid[i]; id[m++] = tid[i]; }
    if (!m) return;
#endif
    const bool draw = strncmp(what, "rsx walker", 10) == 0, jobs = strncmp(what, "spu jobs", 8) == 0;
    uintptr_t chain[kChain];
    s_in.clear(); s_from.clear(); s_out.clear(); s_place.clear();
    s_looks = 0;
    if (jobs) spu_wwsprof_window(1);
    const Waits w0 = waits_now();
    unsigned looks = 0;
    const uint32_t f0 = cellGcm_flip_present_count();
    const double t0 = now_s();
    double t1 = t0;
    const int each = m < 4 ? m : 4;   // threads looked at before each nap
    for (int turn = 0; t1 - t0 < (draw ? 3.0 : 1.6) && looks < 2400; turn++) {
        bool asleep;
        const uint32_t job = jobs ? spu_wwsprof_job_of(id[turn % m]) : 0;
        const uintptr_t pc = pc_now(h[turn % m], &asleep, draw || job ? chain : NULL);
        if (pc || asleep) {
            const uint64_t k = asleep ? kWait : key_of(pc);
            looks++;
            s_in.add(k);
            if (job || (draw && asleep)) add_job(draw ? 1 : job, asleep, pc, chain);
            if (t) {
                if (!(k & kGame)) s_out.add(kGame | (uint32_t)t->ctx.lr);
                add_callers(t);
            }
            if (draw) {
                const uint64_t by = chain[0] ? key_of(chain[0] - 1) : 0;
                if (asleep) s_from.add(by);
                else if (!(k & (kExe | kGame))) s_out.add(by);
                else s_place.add((pc - own_module()) >> 4);
            }
        }
        if ((turn + 1) % each == 0) nap(draw ? 1 : 3);
        t1 = now_s();
    }
    if (jobs) spu_wwsprof_window(0);
#ifdef _WIN32
    for (int i = 0; i < m; i++) CloseHandle(h[i]);
#endif
    if (looks < 50) return;
    static char line[4096];
    snprintf(line, sizeof line, "[busy] %s: %.0f %% of a core, %.0f fps; %u looks in %.1f s, in %%. In:", what, used,
             (double)(cellGcm_flip_present_count() - f0) / (t1 - t0), looks, t1 - t0);
    static char by[1600];
    snprintf(by, sizeof by, "[busy] spu jobs by program:");
    put(line, sizeof line, "", s_in, looks, t ? 32 : 60, t ? 0.7 : 0.3, jobs ? by : NULL, sizeof by);
    fprintf(stderr, "%s\n", line);
    if (jobs) { fprintf(stderr, "%s\n", by); say_jobs(looks); say_waits(w0, t1 - t0); }
    if (draw) {
        snprintf(line, sizeof line, "[busy] rsx walker, places:");
        put_places(line, 2900, looks);
        put(line, 3300, "  waits in:", s_from, looks, 6, 0.5);
        put(line, sizeof line, "  libraries called by:", s_out, looks, 14, 0.2);
        fprintf(stderr, "%s\n", line);
        say_draw_waits(looks);
    }
    if (!t) return;
    snprintf(line, sizeof line, "[busy] called from:");
    put(line, 1300, "", s_from, looks, 48, 3.0);
    put(line, sizeof line, "  outside the game's code:", s_out, looks, 10, 1.0);
    fprintf(stderr, "%s\n", line);
}

std::atomic<bool> s_at_it{false};       // one look at a time: its tables are shared

#ifdef _WIN32
// While a race loads one thread of the game does most of the work (reading, unpacking, putting the data in place) and
// nothing else is at its limit, so gt5_busy_period doesn't look. This finds that thread and does.
DWORD WINAPI load_look(LPVOID)
{
    static unsigned long long before[PPU_THREAD_MAX];
    memset(before, 0, sizeof before);
    const auto used = [](int i) {
        const DWORD tid = g_ppu_threads[i].state != PPU_THREAD_STATE_FREE ? g_ppu_threads[i].host_tid : 0;
        const HANDLE h = tid ? OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, tid) : NULL;
        FILETIME a, b, k = {}, u = {};
        if (h) { GetThreadTimes(h, &a, &b, &k, &u); CloseHandle(h); }
        return ((unsigned long long)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((unsigned long long)u.dwHighDateTime << 32 | u.dwLowDateTime);
    };
    for (int i = 0; i < PPU_THREAD_MAX; i++) before[i] = used(i);
    const double t0 = now_s();
    Sleep(300);                         // its threads are being made
    int top = -1;
    unsigned long long most = 0;
    for (int i = 0; i < PPU_THREAD_MAX; i++) { const unsigned long long n = used(i); if (n > before[i] && n - before[i] > most) { most = n - before[i]; top = i; } }
    const double share = (double)most * 1e-5 / (now_s() - t0);     // 100 ns -> % of a core
    if (top >= 0 && share >= 20.0) {
        char what[80];
        snprintf(what, sizeof what, "ppu %.63s", top ? g_ppu_threads[top].name : "main");
        const unsigned long tid = g_ppu_threads[top].host_tid;
        fprintf(stderr, "[busy] a race loads; the thread that works most:\n");
        look(what, &tid, 1, share, &g_ppu_threads[top]);
    }
    s_at_it = false;
    return 0;
}
#endif

}  // namespace

void gt5_busy_load(void)
{
#ifdef _WIN32
    static int left = -1;
    if (left < 0) { const char* e = getenv("PS3_BUSY"); left = e && *e && atoi(e) <= 0 ? 0 : 3; }
    if (!left || !vm_base || s_at_it.exchange(true)) return;
    left--;
    const HANDLE h = CreateThread(NULL, 0, load_look, NULL, 0, NULL);
    if (h) CloseHandle(h); else s_at_it = false;
#endif
}

void gt5_busy_period(const gt5_busy_thread* th, int n, double whole, unsigned long cores, double up_s)
{
    static int left = -1, row = 0, kind = 3, timelines = 4;
    static double next = 60.0, last_s = 0.0;
    static uint32_t last_flips = 0;
    if (left < 0) {
        const char* e = getenv("PS3_BUSY");
        left = e && *e ? atoi(e) : 22;
        if (left < 0) left = 0;
    }
    if (!left || !vm_base) return;
    const uint32_t flips = cellGcm_flip_present_count();
    const double fps = up_s > last_s ? (double)(flips - last_flips) / (up_s - last_s) : 0.0;
    last_flips = flips;
    last_s = up_s;
    const double all = 100.0 * (double)cores;
    int top = -1;
    for (int i = 0; i < n; i++)
        if (strncmp(th[i].name, "ppu ", 4) == 0 && (top < 0 || th[i].used > th[top].used)) top = i;
    const double used = top < 0 ? 0.0 : th[top].used;
    const bool full = used >= 85.0 || (used >= 50.0 && whole >= 0.75 * all) || (fps >= 3.0 && fps < 57.0 && whole >= 0.45 * all);
    if (!full) { row = 0; return; }
    if (++row < 2 || up_s < next || s_at_it.exchange(true)) return;
    struct Over { ~Over() { s_at_it = false; } } over;
    next = up_s + 25.0;
    left--;
    for (int tries = 0; tries < 4; tries++) {   // one kind each time; one that does little is passed over
        const int k = kind;
        kind = (kind + 1) % 4;
        if (k == 3) {
            if (!timelines || fps >= 57.5) continue;
            timelines--;
            const ppu_thread_info* const t = top < 0 ? NULL : find_thread(th[top].name);
            if (gt5_timeline(t ? (unsigned)t->ctx.thread_id : 0u, fps, stderr)) return;
            continue;
        }
        if (k == 0) {
            if (used < 30.0) continue;
            look(th[top].name, &th[top].tid, 1, used, find_thread(th[top].name));
            return;
        }
        const char* const want = k == 1 ? "spu jobs" : "rsx walker";
        unsigned long tid[kThreads];
        int m = 0;
        double sum = 0.0;
        for (int i = 0; i < n; i++)
            if (strcmp(th[i].kind, want) == 0) { sum += th[i].used; if (m < kThreads) tid[m++] = th[i].tid; }
        if (sum < 30.0) continue;
        char what[48];
        if (m > 1) snprintf(what, sizeof what, "%s (%d threads)", want, m);
        else snprintf(what, sizeof what, "%s", want);
        look(what, tid, m, sum, NULL);
        return;
    }
}

#else
#include "gt5_busy.h"
void gt5_busy_period(const gt5_busy_thread*, int, double, unsigned long, double) {}
void gt5_busy_load(void) {}
#endif
