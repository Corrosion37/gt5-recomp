/* Linux only: the program's own code on 2 MB pages.
 *
 * The converted game is about 200 MB of machine code, and a frame runs through parts of it all over. On the usual
 * 4 KB pages the processor keeps looking up where a page is (its list for code holds 512 to 2048 pages, 2 to 8 MB).
 * On 2 MB pages the same list covers all of it. Linux doesn't use them for a program's file by itself, so at start,
 * before any other thread runs, the code is copied into memory that asks for 2 MB pages, and that memory is put in
 * the code's place in one step (mremap): the same bytes at the same addresses.
 *
 * GT5_HUGE_CODE=0 leaves everything as it is. So does any step that fails before the last one. It costs as much
 * memory as the code is big. One log line says what it did. A profiler (perf) can't name the functions any more. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#define HC_BIG ((uintptr_t)2 << 20)
#ifndef MADV_HUGEPAGE
#define MADV_HUGEPAGE 14
#endif

typedef struct { uintptr_t lo, hi; } hc_range;

/* the program itself is the first one named; its largest part that can be run and not written */
static int hc_own_code(struct dl_phdr_info* i, size_t size, void* out)
{
    hc_range* r = (hc_range*)out;
    (void)size;
    for (int k = 0; k < i->dlpi_phnum; k++) {
        const ElfW(Phdr)* p = &i->dlpi_phdr[k];
        if (p->p_type != PT_LOAD || !(p->p_flags & PF_X) || (p->p_flags & PF_W)) continue;
        if (p->p_filesz <= r->hi - r->lo) continue;
        r->lo = (uintptr_t)i->dlpi_addr + p->p_vaddr;
        r->hi = r->lo + p->p_filesz;
    }
    return 1;
}

/* how much of [lo, hi) is on 2 MB pages now, in bytes */
static size_t hc_big_bytes(uintptr_t lo, uintptr_t hi)
{
    FILE* f = fopen("/proc/self/smaps", "r");
    char l[512];
    size_t sum = 0, kb;
    unsigned long a, b;
    int in = 0;
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "%lx-%lx ", &a, &b) == 2) in = a >= lo && b <= hi;
        else if (in && sscanf(l, "AnonHugePages: %zu kB", &kb) == 1) sum += kb << 10;
    }
    fclose(f);
    return sum;
}

static int hc_never(void)
{
    char s[128] = "";
    FILE* f = fopen("/sys/kernel/mm/transparent_hugepage/enabled", "r");
    if (!f) return 1;
    if (!fgets(s, sizeof s, f)) s[0] = 0;
    fclose(f);
    return strstr(s, "[never]") != NULL;
}

/* 2 GB have to stay free besides the copy (kB; 0: not known) */
static int hc_short_of_memory(size_t n)
{
    FILE* f = fopen("/proc/meminfo", "r");
    char l[128];
    size_t kb = 0;
    if (!f) return 0;
    while (fgets(l, sizeof l, f))
        if (sscanf(l, "MemAvailable: %zu kB", &kb) == 1) break;
    fclose(f);
    return kb && (kb >> 10) < (n >> 20) + 2048;
}

/* 1: the code is on the new pages; 0: left as it was, *why says why */
static int hc_move(hc_range* r, const char** why)
{
    const uintptr_t lo = (r->lo + HC_BIG - 1) & ~(HC_BIG - 1), hi = r->hi & ~(HC_BIG - 1);
    if (r->hi <= r->lo || hi <= lo || hi - lo < 4 * HC_BIG) { *why = "the program is small"; return 0; }
    if (hc_never()) { *why = "this system has 2 MB pages switched off"; return 0; }
    const size_t n = hi - lo;
    if (hc_short_of_memory(n)) { *why = "little memory is free"; return 0; }
    char* all = (char*)mmap(NULL, n + HC_BIG, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (all == MAP_FAILED) { *why = "no memory"; return 0; }
    char* at = (char*)(((uintptr_t)all + HC_BIG - 1) & ~(HC_BIG - 1));
    if (madvise(at, n, MADV_HUGEPAGE)) { munmap(all, n + HC_BIG); *why = "no 2 MB pages here"; return 0; }
    memcpy(at, (const void*)lo, n);
    if (mprotect(at, n, PROT_READ | PROT_EXEC) ||
        mremap(at, n, n, MREMAP_MAYMOVE | MREMAP_FIXED, (void*)lo) == MAP_FAILED) {
        *why = strerror(errno);
        munmap(all, n + HC_BIG);
        return 0;
    }
    /* what was left around the aligned part */
    if (at > all) munmap(all, (size_t)(at - all));
    if (all + n + HC_BIG > at + n) munmap(at + n, (size_t)(all + n + HC_BIG - (at + n)));
    r->lo = lo;
    r->hi = hi;
    return 1;
}

#ifndef HUGE_CODE_TEST
__attribute__((constructor(101))) static void hc_start(void)
{
    const char* e = getenv("GT5_HUGE_CODE");
    const char* why = "";
    hc_range r = { 0, 0 };
    struct timespec a, b;
    if (e && e[0] == '0') { fprintf(stderr, "[huge-code] off (GT5_HUGE_CODE=0)\n"); return; }
    clock_gettime(CLOCK_MONOTONIC, &a);
    dl_iterate_phdr(hc_own_code, &r);
    if (!hc_move(&r, &why)) { fprintf(stderr, "[huge-code] left as it was: %s\n", why); return; }
    clock_gettime(CLOCK_MONOTONIC, &b);
    fprintf(stderr, "[huge-code] %zu MB of the game's code moved, %zu MB of it on 2 MB pages, %.0f ms (GT5_HUGE_CODE=0: off)\n",
            (size_t)(r.hi - r.lo) >> 20, hc_big_bytes(r.lo, r.hi) >> 20,
            (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6);
}
#endif
