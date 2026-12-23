/* The test of huge_code.c: 160 MB of code, one small function somewhere on each 4 KB page. All are called in a shuffled
 * order before and after the move, and each must still give its own number. Then 4,000 of them over and over, for the
 * time: about what a frame of the game touches (16 MB of code, all of it in the processor's caches). Prints both times. */
#define HUGE_CODE_TEST
#include "huge_code.c"

#define N 40000
#define HOT 4000
extern char tf[];
__asm__(".text\n.p2align 12\n.globl tf\ntf:\n.set tn, 0\n.rept 40000\n.skip ((tn * 37) % 63) * 64, 0xcc\nmovl $tn, %eax\nret\n"
        ".skip 4096 - 6 - ((tn * 37) % 63) * 64, 0xcc\n.set tn, tn + 1\n.endr\n");

static unsigned order[N];
static unsigned (*at[N])(void);

static double run(int n, int rounds, unsigned* bad)
{
    struct timespec a, b;
    double best = 1e9;
    for (int k = 0; k < 5; k++) {
        clock_gettime(CLOCK_MONOTONIC, &a);
        for (int r = 0; r < rounds; r++)
            for (int i = 0; i < n; i++) *bad += at[i]() != order[i];
        clock_gettime(CLOCK_MONOTONIC, &b);
        const double t = ((double)(b.tv_sec - a.tv_sec) * 1e9 + (double)(b.tv_nsec - a.tv_nsec)) / rounds / n;
        if (t < best) best = t;
    }
    return best;
}

int main(void)
{
    hc_range r = { 0, 0 };
    const char* why = "";
    unsigned bad = 0, x = 1;
    for (int i = 0; i < N; i++) order[i] = (unsigned)i;
    for (int i = N - 1; i > 0; i--) {
        x = x * 1103515245u + 12345u;
        int j = (int)((x >> 8) % (unsigned)(i + 1));
        unsigned t = order[i]; order[i] = order[j]; order[j] = t;
    }
    for (int i = 0; i < N; i++)
        at[i] = (unsigned (*)(void))(tf + (size_t)order[i] * 4096 + (order[i] * 37 % 63) * 64);
    run(N, 1, &bad);
    const double t0 = run(HOT, 300, &bad);
    dl_iterate_phdr(hc_own_code, &r);
    if ((uintptr_t)tf < r.lo || (uintptr_t)tf >= r.hi) { puts("huge_code: the program's code was not found"); return 1; }
    if (!hc_move(&r, &why)) { printf("left as it was (%s); %u wrong: %s\n", why, bad, bad ? "FAILED" : "ok"); return bad != 0; }
    run(N, 1, &bad);
    const double t1 = run(HOT, 300, &bad);
    printf("%zu MB moved, %zu MB on 2 MB pages; a call %.2f ns before, %.2f after; %u wrong: %s\n",
           (size_t)(r.hi - r.lo) >> 20, hc_big_bytes(r.lo, r.hi) >> 20, t0, t1, bad, bad ? "FAILED" : "ok");
    return bad != 0;
}
