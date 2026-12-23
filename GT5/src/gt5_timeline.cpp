// gt5_timeline.cpp -- a few frames of a slow race, step by step, in the log.
//
// The game's thread waits for SPU jobs, those wait for reports of the drawing, and the drawing waits for commands that SPU
// jobs write. When no thread is busy all the time, a frame is as long as the longest way through all of them, and no count
// of who is busy shows that way. This does: 80 ms of the runtime's timeline (ps3emu/ps3_ftrace.h), written so that
// scripts/timeline_report.py can draw it again:
//
//   [tl] 80.0 ms at 41.8 fps, 2719 spans, 0 lost; times in 10 us
//   [tl] programs: a=018CAD00 b=01695680 ...  lists: A=01A13E80 ...
//   [tl] job0: aA12.34:199 bB.7:3a ...      worker 0: 120 us after the last one ended, program a of list A ran 340 us, when
//                                           0x199 jobs of the list were taken. No number before the dot: none.
//   [tl] run0: 5.60=2 ...                   the job manager's runs on that worker, with how many jobs they ran
//   [tl] chain: 3.12:02EEA7F6 ...           the sound's jobs, by their program
//   [tl] walk: 3.120p 1.4 ...               the drawing: a pass, then why it ended (p: at a jump to itself, d: at the end
//                                           of what is written, s: at a label another one has to write, o: it hadn't)
//   [tl] card: 4.250g ...                   inside such a pass: waiting for the graphics card to finish something (g), for the
//                                           thread that makes the driver's calls (r), for the screen (v), for the vertices
//                                           (q), for its time (p)
//   [tl] label: 4.50:10 ...                 waiting for that label
//   [tl] report: 12.0:1a0 ...  [tl] flip: 40.0:1 ...
//   [tl] ppu: 0.1500u00B95280 ...           the game's thread: asleep (u: in short naps, one after the other; n85: in that
//                                           system call; h12345678: in that import), and from where
//
// Costs nothing until it is asked for; then the jobs, passes and waits of that moment each take a few dozen nanoseconds more.

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#include <algorithm>
#include <stdint.h>
#include <string.h>
#include <vector>

#include "gt5_timeline.h"
#include "ps3emu/ps3_ftrace.h"

extern "C" void spu_wwsprof_window(int on);
extern "C" volatile uint64_t g_gcm_pass_since;          // cellGcmSys.c: since when the drawing thread has been in this pass
extern "C" volatile unsigned long g_gcm_drain_tid;

namespace {

struct Letters {   // a, b, ... z, a1, b1, ... (A for lists)
    char first;
    std::vector<uint32_t> v;
    void put(char* out, size_t n, uint32_t x)
    {
        size_t i = std::find(v.begin(), v.end(), x) - v.begin();
        if (i == v.size()) v.push_back(x);
        if (i < 26) snprintf(out, n, "%c", first + (char)i);
        else snprintf(out, n, "%c%u_", first + (char)(i % 26), (unsigned)(i / 26));
    }
};

struct Row {       // one row, over as many lines as it takes
    FILE* f;
    const char* name;
    char b[1500];
    size_t len = 0;
    long long at = 0;   // where the last one ended
    Row(FILE* file, const char* n) : f(file), name(n) {}
    ~Row() { end(); }
    void end()
    {
        if (len) fprintf(f, "[tl] %s:%.*s\n", name, (int)len, b);
        len = 0;
    }
    void add(const char* head, uint64_t t0, uint64_t t1, const char* tail)   // ns from the start
    {
        const long long a = (long long)(t0 + 5000) / 10000, e = (long long)(t1 + 5000) / 10000;
        if (len > sizeof b - 80) end();
        char gap[24] = "";
        if (a != at) snprintf(gap, sizeof gap, "%lld", a - at);
        len += (size_t)snprintf(b + len, sizeof b - len, " %s%s.%lld%s", head, gap, e - a, tail);
        at = e;
    }
};

}  // namespace

bool gt5_timeline(unsigned thread_id, double fps, FILE* out)
{
    spu_wwsprof_window(1);
    uint64_t pass = 0;
    const uint32_t n = ps3_ft_window(80, 4, 40000, &g_gcm_pass_since, &pass);
    spu_wwsprof_window(0);
    if (!n) return false;
    const uint64_t t0 = g_ps3_ft.start;
    std::vector<ps3_ft_rec> r;
    r.reserve(n);
    for (uint32_t i = 0; i < n; i++) {
        ps3_ft_rec x = g_ps3_ft.buf[i];
        if (!x.kind || x.t1 < t0 || x.t1 < x.t0) continue;
        x.t0 = x.t0 > t0 ? x.t0 - t0 : 0;
        x.t1 -= t0;
        r.push_back(x);
    }
    if (pass && pass < g_ps3_ft.end)                   // the pass that ran on: without it the end looks like a wait
        r.push_back(ps3_ft_rec{pass > t0 ? pass - t0 : 0, g_ps3_ft.end - t0, 3, 0, 0, PS3_FT_DRAIN});
    std::stable_sort(r.begin(), r.end(), [](const ps3_ft_rec& a, const ps3_ft_rec& b) { return a.t0 < b.t0; });
    fprintf(out, "[tl] %.1f ms at %.1f fps, %u spans, %u lost; times in 10 us, passes over the edges too\n", (double)(g_ps3_ft.end - t0) / 1e6, fps,
            (unsigned)r.size(), g_ps3_ft.dropped);
    Letters prog{'a', {}}, list{'A', {}};
    char head[40], tail[40], a[12], l[12];
    for (const auto& x : r)
        if (x.kind == PS3_FT_SPU_JOB) { prog.put(a, sizeof a, x.a); list.put(l, sizeof l, x.b); }
    char line[1500] = "";
    size_t len = 0;
    auto names = [&](const char* what, Letters& L) {
        len += (size_t)snprintf(line + len, sizeof line - len, " %s:", what);
        const std::vector<uint32_t> v = L.v;
        for (size_t i = 0; i < v.size() && len + 40 < sizeof line; i++) {
            L.put(a, sizeof a, v[i]);
            len += (size_t)snprintf(line + len, sizeof line - len, " %s=%08X", a, v[i]);
        }
    };
    names("programs", prog);
    names("lists", list);
    fprintf(out, "[tl]%s\n", line);
    for (uint32_t w = 0; w < 255; w++) {
        char jn[16], rn[16];
        snprintf(jn, sizeof jn, "job%u", w);
        snprintf(rn, sizeof rn, "run%u", w);
        Row job(out, jn), run(out, rn);
        for (const auto& x : r)
            if (x.kind == PS3_FT_SPU_JOB && (x.who & 255) == w) {
                prog.put(a, sizeof a, x.a);
                list.put(l, sizeof l, x.b);
                snprintf(head, sizeof head, "%s%s", a, l);
                snprintf(tail, sizeof tail, ":%x", x.who >> 8);
                job.add(head, x.t0, x.t1, tail);
            }
        for (const auto& x : r)
            if (x.kind == PS3_FT_SPU_RUN && x.who == w) {
                if (x.b) snprintf(tail, sizeof tail, "=%u", x.b); else tail[0] = 0;
                run.add("", x.t0, x.t1, tail);
            }
    }
    {
        Row chain(out, "chain");
        for (const auto& x : r)
            if (x.kind == PS3_FT_SPU_BUSY && x.who == 200) { snprintf(tail, sizeof tail, ":%08X", x.a); chain.add("", x.t0, x.t1, tail); }
    }
    {
        Row walk(out, "walk");
        for (const auto& x : r)
            if (x.kind == PS3_FT_DRAIN) walk.add("", x.t0, x.t1, x.a == 3 ? "o" : x.a == 2 ? "p" : x.a == 1 ? "s" : "d");
    }
    {
        Row card(out, "card");
        for (const auto& x : r)
            if (x.kind == PS3_FT_CARD && x.who == (uint32_t)g_gcm_drain_tid)
            {
                if (x.a == PS3_FT_CARD_DONE && x.b) snprintf(tail, sizeof tail, "g:%u", x.b);   // the line of the backend that waited
                else snprintf(tail, sizeof tail, "%s", x.a == PS3_FT_CARD_DONE ? "g" : x.a == PS3_FT_CARD_RECORD ? "r" : x.a == PS3_FT_CARD_SCREEN ? "v" : x.a == PS3_FT_CARD_VERTEX ? "q" : "p");
                card.add("", x.t0, x.t1, tail);
            }
    }
    {
        Row label(out, "label");
        for (const auto& x : r)
            if (x.kind == PS3_FT_SEMA || x.kind == PS3_FT_SEMA_GAVEUP) { snprintf(tail, sizeof tail, ":%x", x.a); label.add("", x.t0, x.t1, tail); }
    }
    {
        Row rep(out, "report");
        for (const auto& x : r)
            if (x.kind == PS3_FT_REPORT) { snprintf(tail, sizeof tail, ":%x", x.a); rep.add("", x.t0, x.t1, tail); }
    }
    {
        Row flip(out, "flip");
        for (const auto& x : r)
            if (x.kind == PS3_FT_FLIP_FIFO) { snprintf(tail, sizeof tail, ":%u", x.a); flip.add("", x.t0, x.t1, tail); }
    }
    if (thread_id) {
        Row ppu(out, "ppu");
        for (const auto& x : r) {
            if (x.who != thread_id) continue;
            if (x.kind == PS3_FT_USLEEP) snprintf(tail, sizeof tail, "u%08X", x.b);
            else if (x.kind == PS3_FT_SYSCALL) snprintf(tail, sizeof tail, "n%u@%08X", x.a, x.b);
            else if (x.kind == PS3_FT_HLE && x.t1 - x.t0 >= 20000) snprintf(tail, sizeof tail, "h%08X@%08X", x.a, x.b);
            else continue;
            ppu.add("", x.t0, x.t1, tail);
        }
    }
    fflush(out);
    return true;
}

#else
#include "gt5_timeline.h"
bool gt5_timeline(unsigned, double, FILE*) { return false; }
#endif
