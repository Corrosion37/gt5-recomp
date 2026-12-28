// gt5_courseroom.cpp -- a track is loaded again: the new one isn't begun before the old one has left the memory (23 Dec 2026).
//
// The renderer of a race's track (GTRender::AsyncCourseRenderer) is asked once a picture. When the course isn't ready it lets its track
// go; when it is ready and there is no track, it orders one. "Ready" includes the race's mark that it is in the course, which a replay
// takes from what was recorded: at a replay's end it can be off for one picture (seen in a run: "the race in it 0"). The track that was
// let go is still there then: the pictures under way hold it (a ring of three places), and it is taken down a few pictures later. On the
// console reading the course from the disc took seconds, and by then it was. Here the new track was begun beside the old one. That goes
// wrong twice:
//   - A race's memory has one part for the track and everything around it, 40 MB with 12 cars, and a track takes nearly all of it: its
//     files, and the rest as one block of pieces (0x12000 bytes each) that its detailed models are read into while driving. The new track
//     asked for its pieces while the old one still held 31.6 MB. The game takes "the largest free stretch, less what else is needed" for
//     them, unsigned: below nothing that is nearly 4 GB, the memory's answer to that is "none" (0), and nobody looks at the answer. So it
//     wrote the list of its pieces from address 0 on through all of the memory, one word every 0x12000 bytes: programs, descriptors,
//     drawing commands. The game stopped a moment later, somewhere else each time.
//   - The loader for the tracks' textures is there once. The new track starts it, then the old one's end stops it: the new one has none.
//
// The later releases (2.01 on) ask before they order whether the old track is still in use, and leave it for that picture. The same for 1.00:
//
//   course_update  the renderer's question of each picture: no new track is begun as long as one of the three places still holds the one
//                  before. The game asks again with the next picture, nothing waits. 5 s at the most.
//
// Under it, in every release, for whatever comes another way:
//
//   course_build   the track is put together from its files, on the thread that read them: before that, as long as another track's
//                  pieces lie in the same part of the memory and there is no room for as many beside them, it waits, as it would have
//                  for the disc. 20 s at the most.
//   course_pieces  its memory for the pieces, as the game found it: when there is none, there are no pieces, and nothing is written
//
//   course_strip   a track from the Course Maker (27 Dec 2026). On a loop the game lays a path once round the road, as a strip of points:
//   course_strip1  from the start line to the end of the road's first piece (a straight or a corner), the other pieces, then from the
//   course_strip2  road's row 0 to the line. The cars on the grid stand by it. Its own tracks have the line in the first piece. With
//                  the line behind it, as on most tracks GT5 Course Maker makes, the path begins backwards and the cars stand beside
//                  the road; with more than 100 m between them the number of parts there (one for each 100 m) is below nothing, only
//                  "none" is looked at, and over four thousand million records of 56 bytes went over the heap: the game stopped. For
//                  such a track the game lays its path with the line at the first piece's end, and the port then lays it again from
//                  the road's rows, a point wherever the road has bent by 30 cm. So it does when the line is in the first piece but
//                  that one bends: the game takes it for a straight, and the first car stood beside the road, the others drove into
//                  it. course_strip1 is 1.00, course_strip2 Asia's 2.01.
//
//   GT5_COURSE_WAIT=0   neither of the first two (tests: what a track without its pieces looks like); 1: only course_build's
//
// All by the game's code (src/native/ppu_natives.txt). Log: [course] lines: each time a track is let go, and why; each wait, each lack.
#include <chrono>
#include <math.h>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>

#include "ppu_context.h"

extern "C" uint8_t* vm_base;
extern "C" uint64_t ppu_guest_call(uint32_t opd, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7);
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io);      // libs/video/cellGcmSys.c: 0 = nothing there
extern "C" int gt5_raceroom_gfx_short(void);               // gt5_raceroom.cpp: no graphics memory for a second track beside the one that is there

namespace {

struct Pieces { uint32_t mem, size; };                // one track's block, as it was handed out
std::mutex s_lock;
Pieces s_known[8];
unsigned s_next;

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, const_cast<const uint8_t*>(vm_base) + ea, 4);
    return __builtin_bswap32(v);
}
bool object(uint32_t ea) { return ea >= 0x10000u && ea < 0xD0000000u && !(ea & 3u); }
// In the game's heap, and there: the heap has 512 MB of addresses and gets its blocks of 1 MB, each shown to the graphics side, when it needs them.
bool in_heap(uint32_t ea) { return ea >= 0x60000000u && ea < 0x80000000u && !(ea & 3u) && gcm_io_offset_to_ea(ea & 0x1FFFFFFFu) == ea; }

// What a walk through the memory's blocks says about another track's pieces: still handed out, and the largest free stretch beside them.
// The memory is a chain of blocks, each with {the block before, the block behind, and two words that are -1 while it is in use} in front of
// it. Only the chain tells: when a race's memory is made anew, the words of the old blocks still lie in it. Another thread may be at work
// in there: a chain that leads nowhere is walked again, and after a few times the block's own words count, so that a wait doesn't end early.
struct Look { bool used; uint32_t free; };
Look look(const Pieces& p, uint32_t lo, uint32_t hi)
{
    for (int tries = 0; tries < 4; tries++) {
        Look l = {false, 0};
        uint32_t at = lo;
        int n = 0;
        for (; n < 200000; n++) {
            const uint32_t next = rd32(at + 4u);
            if (next <= at || next > hi || (next & 3u)) break;
            const bool used = rd32(at + 8u) == 0xFFFFFFFFu && rd32(at + 12u) == 0xFFFFFFFFu;
            if (at == p.mem - 16u) l.used = used && next >= p.mem + p.size;
            if (!used && next - at > l.free) l.free = next - at;
            if (next == hi) return l;
            at = next;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return {rd32(p.mem - 8u) == 0xFFFFFFFFu && rd32(p.mem - 4u) == 0xFFFFFFFFu, 0};
}

// The part of the memory this track is to go into: the track's object starts with pointers to what it uses, and the one to the
// memory leads to {its low end, .., the class, its low end, its high end, its first block = the low end}.
bool memory_of(uint32_t course, uint32_t* lo, uint32_t* hi)
{
    if (!in_heap(course) || !in_heap(course + 0x3Cu)) return false;
    for (uint32_t at = 0; at < 0x40u; at += 4u) {
        const uint32_t m = rd32(course + at);
        if (!in_heap(m) || !in_heap(m + 20u)) continue;       // a number that isn't an address, a NaN say, may point at nothing
        const uint32_t l = rd32(m + 12u), h = rd32(m + 16u);
        if (rd32(m) != l || rd32(m + 20u) != l || !in_heap(l) || h <= l || h - l < 0x400000u || h - l > 0x20000000u) continue;
        *lo = l;
        *hi = h;
        return true;
    }
    return false;
}

// Another track's pieces in there, and no room for as many beside them: their size, 0 = none.
uint32_t others(uint32_t lo, uint32_t hi)
{
    std::lock_guard<std::mutex> hold(s_lock);
    for (Pieces& p : s_known) {
        if (p.mem < lo || p.mem >= hi) continue;      // (an empty one too)
        const Look l = look(p, lo, hi);
        if (!l.used) p.mem = 0;
        else if (l.free < p.size + 0x100000u || gt5_raceroom_gfx_short()) return p.size;
    }
    return 0;
}

}  // namespace

// GT5_COURSE_WAIT: 2 all of it, 1 only where a track is put together, 0 nothing (tests)
static int waits()
{
    static const int how = [] { const char* const e = getenv("GT5_COURSE_WAIT"); return e && *e ? atoi(e) : 2; }();
    return how;
}

// Once a picture (1.00): r3 the renderer, r4 what the picture is drawn with, r5 the course it is to show, 0 = none. The track is in a ring of
// three places {object, who else holds it} at +0x10, with a pointer to the place in use behind them. With no course and no track the game
// does nothing.
namespace {
struct Update {
    uint32_t place;                     // the renderer's place in use, 0: it isn't such a renderer
    bool had;                           // it had its track before this picture
    uint32_t of;                        // the renderer that let its track go, and since when
    unsigned pictures, held;
    std::chrono::steady_clock::time_point since;
};
thread_local Update s_up;
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - s_up.since).count(); }
// One of the course's own answers, as the renderer has just asked for them.
unsigned asked(uint32_t course, uint32_t which)
{
    const uint32_t vt = rd32(course), opd = object(vt) ? rd32(vt + which) : 0;
    return object(opd) ? (unsigned)ppu_guest_call(opd, course, 0, 0, 0, 0, 0, 0, 0) & 0xFFu : 0u;
}
}  // namespace

extern "C" int gt5_pre_course_update(ppu_context* ctx)
{
    const uint32_t me = (uint32_t)ctx->gpr[3], ring = me + 0x10u;
    s_up.place = 0;
    if (waits() < 2 || !in_heap(me) || !in_heap(me + 0x28u)) return 0;
    const uint32_t place = rd32(ring + 0x18u), now = place - ring;
    if (now != 0u && now != 8u && now != 16u) return 0;
    s_up.place = place;
    s_up.had = rd32(place) != 0;
    if (s_up.had || !(uint32_t)ctx->gpr[5]) return 0;
    bool held = false;
    for (uint32_t k = 0; k < 24u; k += 8u) held |= k != now && (rd32(ring + k) || rd32(ring + k + 4u));
    if (!held) return 0;
    if (s_up.of != me) { s_up.of = me; s_up.pictures = s_up.held = 0; s_up.since = std::chrono::steady_clock::now(); }
    if (seconds() < 5.0) { s_up.held++; ctx->gpr[5] = 0; }
    return 0;
}
extern "C" void gt5_hook_course_update(ppu_context*, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (!s_up.place) return;
    const uint32_t me = (uint32_t)r3, course = (uint32_t)r5;
    const bool has = rd32(s_up.place) != 0;
    if (s_up.had && !has) {
        s_up.of = me; s_up.pictures = s_up.held = 0; s_up.since = std::chrono::steady_clock::now();
        if (!course) { fprintf(stderr, "[course] the renderer let its track go: no course to show\n"); return; }
        const uint32_t room = rd32((uint32_t)r4 + 8u);
        fprintf(stderr, "[course] the renderer let its track go: the course isn't ready (there %u, read %u, the race in it %u, memory %u)\n",
                asked(course, 0x08u), asked(course, 0x80u), asked(course, 0x84u), object(room) && (rd32(room) || rd32(room + 8u)) ? 1u : 0u);
    } else if (s_up.of == me && has) {
        fprintf(stderr, "[course] it has a track again %u pictures (%.2f s) later%s\n", s_up.pictures + 1u, seconds(),
                s_up.held ? "; the pictures under way still held the one before" : "");
        s_up.of = 0;
    } else if (s_up.of == me) s_up.pictures++;
}

// The track is put together: r3 its object, or a pointer to it (1.00).
extern "C" int gt5_pre_course_build(ppu_context* ctx)
{
    uint32_t lo, hi;
    const uint32_t at = (uint32_t)ctx->gpr[3];
    if (!memory_of(at, &lo, &hi) && !(object(at) && !(at & 3u) && memory_of(rd32(at), &lo, &hi))) {
        static bool said;
        if (!said) { said = true; fprintf(stderr, "[course] the memory a track goes into isn't found from its object (%08X): no waiting for the one before\n", at); }
        return 0;
    }
    const uint32_t old = others(lo, hi);
    if (!old || waits() < 1) return 0;
    const auto t0 = std::chrono::steady_clock::now();
    double s = 0;
    while (others(lo, hi) && s < 20.0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
    if (s < 20.0) std::this_thread::sleep_for(std::chrono::milliseconds(50));   // its graphics memory goes in the same breath, a moment before or after
    fprintf(stderr, "[course] a track is loaded while the one before still has %.1f MB of its %.1f: %s after %.2f s\n",
            old / 1048576.0, (hi - lo) / 1048576.0, s < 20.0 ? "gone" : "STILL there", s);
    return 0;
}
extern "C" void gt5_hook_course_build(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// Its pieces: r3 where they are kept account of, r5 the memory, r6 its size.
extern "C" int gt5_pre_course_pieces(ppu_context* ctx)
{
    const uint32_t mem = (uint32_t)ctx->gpr[5], size = (uint32_t)ctx->gpr[6];
    if (!size) return 0;
    if (!object(mem) || size > 0x20000000u || mem + size < mem) {
        fprintf(stderr, "[course] no memory for a track's detailed models (asked for %.1f MB, got %08X): it goes on without them\n",
                (int32_t)size / 1048576.0, mem);
        ctx->gpr[5] = 0;
        ctx->gpr[6] = 0;
        return 0;
    }
    std::lock_guard<std::mutex> hold(s_lock);
    s_known[s_next++ % 8u] = Pieces{mem, size};
    return 0;
}
extern "C" void gt5_hook_course_pieces(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// The path round a loop: r3 the course's part it goes to, r5 the road: {.., bit 0 of its flags: a loop; the line's place; the pointers
// to its pieces and behind them, each {how many rows, the first row, ..}; the same for its rows, 0x60 bytes each: the left edge, the
// middle and the right edge of the road at +0, +0x20 and +0x40, the distance from row 0 at +0x50}.
namespace {
struct RoadAt { uint32_t flags, line, pieces, rows, out, mesh; };     // out, mesh: from r3 to what the path was put into, mesh 0 = there
constexpr RoadAt kRoad100 = {0x08u, 0x7Cu, 0xB8u, 0xC8u, 0x08u, 0x0Cu}, kRoad201 = {0x9Cu, 0x20u, 0x118u, 0x128u, 0x08u, 0x1Cu},
                 kRoad2xx = {0x9Cu, 0x20u, 0x118u, 0x128u, 0x14u, 0u};
constexpr uint32_t kRow = 0x60u, kPoint = 0x38u;                      // a point of the path: {left, middle, how far from the line, middle, right, the same}
struct RoadWas { uint32_t line_at, line, rows, n; };
thread_local RoadWas s_road_was;
struct RoadRow { float p[9], at; };

float rdf(uint32_t ea)
{
    const uint32_t v = rd32(ea);
    float f;
    memcpy(&f, &v, 4);
    return f;
}
void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}
void wrf(uint32_t ea, float f)
{
    uint32_t v;
    memcpy(&v, &f, 4);
    wr32(ea, v);
}

// How far the road's middle goes from the straight way between two rows, seen from above.
float bend(uint32_t rows, uint32_t from, uint32_t to)
{
    const auto mid = [&](uint32_t i, uint32_t k) { return rdf(rows + i * kRow + 0x20u + k * 4u); };
    const float ax = mid(from, 0), az = mid(from, 2), vx = mid(to, 0) - ax, vz = mid(to, 2) - az, vv = vx * vx + vz * vz;
    float most = 0.0f;
    for (uint32_t i = from + 1u; i < to; i++) {
        const float wx = mid(i, 0) - ax, wz = mid(i, 2) - az, along = vv > 0.0f ? fminf(fmaxf((vx * wx + vz * wz) / vv, 0.0f), 1.0f) : 0.0f;
        most = fmaxf(most, hypotf(wx - along * vx, wz - along * vz));
    }
    return most;
}

int strip_pre(ppu_context* ctx, const RoadAt& at)
{
    s_road_was.line_at = 0;
    const uint32_t road = (uint32_t)ctx->gpr[5];
    if (!object(road) || !(rd32(road + at.flags) & 1u)) return 0;
    const uint32_t first = rd32(road + at.pieces), end = rd32(road + at.pieces + 4u), rows = rd32(road + at.rows), rows_end = rd32(road + at.rows + 4u);
    if (!object(first) || !object(rows) || end <= first || rows_end <= rows) return 0;
    const uint32_t n = (rows_end - rows) / kRow, last = rd32(first) + rd32(first + 4u) - 1u;
    if (n < 3u || n > 60000u || last >= n) return 0;
    const float line = rdf(road + at.line), ends = rdf(rows + last * kRow + 0x50u);
    if (!(line >= 0.0f) || !(line < rdf(rows + (n - 1u) * kRow + 0x50u))) return 0;
    const bool behind = line > ends;
    const float off = behind ? 0.0f : bend(rows, 0u, last);
    if (!behind && !(off > 1.0f)) return 0;                           // as on the game's own tracks: a straight with the line in it
    s_road_was = {road + at.line, rd32(road + at.line), rows, n};
    if (behind) {
        wrf(road + at.line, ends);
        fprintf(stderr, "[course] the start line (%.0f m) lies behind the road's first piece (it ends at %.0f m): the port lays the path for the grid\n", line, ends);
    } else fprintf(stderr, "[course] the road's first piece (to %.0f m, the start line at %.0f m) bends by %.1f m: the port lays the path for the grid\n", ends, line, off);
    return 0;
}

// The path once more, from the road's rows; into the game's own memory for it, which has room for a point for each row and one more.
void strip_post(uint32_t part, const RoadAt& at)
{
    const RoadWas was = s_road_was;
    if (!was.line_at) return;
    s_road_was.line_at = 0;
    wr32(was.line_at, was.line);
    const float line = rdf(was.line_at);
    uint32_t mesh = object(part) ? rd32(part + at.out) : 0u;
    if (object(mesh)) mesh = rd32(mesh);
    if (at.mesh && object(mesh)) mesh = rd32(mesh + at.mesh);
    if (!object(mesh)) return;
    const uint32_t had = rd32(mesh + 0x54u), points = rd32(mesh + 0x58u), order = rd32(mesh + 0x60u);
    if (!had || had != rd32(mesh + 0x5Cu) || had > was.n + 1u || !object(points) || !order || (order & 1u)) return;

    const auto row = [&](uint32_t i) {
        RoadRow r;
        for (uint32_t k = 0; k < 9u; k++) r.p[k] = rdf(was.rows + i * kRow + k / 3u * 0x20u + k % 3u * 4u);
        r.at = rdf(was.rows + i * kRow + 0x50u);
        return r;
    };
    uint32_t j = 0;                                                  // the line lies between the rows j and j + 1
    while (j + 2u < was.n && row(j + 1u).at <= line) j++;
    const RoadRow a = row(j), b = row(j + 1u);
    RoadRow start;
    const float f = b.at > a.at ? fminf(fmaxf((line - a.at) / (b.at - a.at), 0.0f), 1.0f) : 0.0f;
    for (int k = 0; k < 9; k++) start.p[k] = a.p[k] + (b.p[k] - a.p[k]) * f;
    start.at = line;

    std::vector<RoadRow> path{start};
    // Rows from first to last, behind the point `from`: each as far on as the road stays within 30 cm of the straight way there, 100 m at most.
    const auto lay = [&](RoadRow from, uint32_t first, uint32_t last, const RoadRow* end) {
        const auto get = [&](uint32_t i) { return i > last ? *end : row(i); };
        const uint32_t stop = end ? last + 1u : last;
        for (uint32_t i = first; i <= stop;) {
            uint32_t to = i;
            for (uint32_t t = i + 1u; t <= stop; t++) {
                const RoadRow far = get(t);
                if (far.at - from.at > 100.0f) break;
                bool near = true;
                for (uint32_t m = i; m < t && near; m++) {
                    const RoadRow r = row(m);
                    for (int e = 0; e < 9 && near; e += 3) {
                        const float vx = far.p[e] - from.p[e], vy = far.p[e + 1] - from.p[e + 1], vz = far.p[e + 2] - from.p[e + 2];
                        const float wx = r.p[e] - from.p[e], wy = r.p[e + 1] - from.p[e + 1], wz = r.p[e + 2] - from.p[e + 2];
                        const float vv = vx * vx + vy * vy + vz * vz, along = vv > 0.0f ? fminf(fmaxf((vx * wx + vy * wy + vz * wz) / vv, 0.0f), 1.0f) : 0.0f;
                        const float dx = wx - along * vx, dy = wy - along * vy, dz = wz - along * vz;
                        near = dx * dx + dy * dy + dz * dz <= 0.3f * 0.3f;
                    }
                }
                if (!near) break;
                to = t;
            }
            from = get(to);
            path.push_back(from);
            i = to + 1u;
        }
    };
    if (j + 1u < was.n) lay(start, j + 1u, was.n - 1u, nullptr);
    lay(row(0), 1u, j, &start);
    if (path.size() > was.n + 1u || path.size() > 65535u) {
        fprintf(stderr, "[course] the path for the grid has %zu points, the game's memory %u: left as the game laid it\n", path.size(), was.n + 1u);
        return;
    }
    for (uint32_t i = 0; i < (uint32_t)path.size(); i++) {
        const RoadRow& r = path[i];
        const uint32_t to = points + i * kPoint;
        for (uint32_t k = 0; k < 3u; k++) {
            wrf(to + k * 4u, r.p[k]);
            wrf(to + 0x0Cu + k * 4u, r.p[3u + k]);
            wrf(to + 0x1Cu + k * 4u, r.p[3u + k]);
            wrf(to + 0x28u + k * 4u, r.p[6u + k]);
        }
        wrf(to + 0x18u, r.at - line);
        wrf(to + 0x34u, r.at - line);
        const uint16_t v = __builtin_bswap16((uint16_t)i);
        memcpy(vm_base + order + i * 2u, &v, 2);
    }
    wr32(mesh + 0x54u, (uint32_t)path.size());
    wr32(mesh + 0x5Cu, (uint32_t)path.size());
    fprintf(stderr, "[course] the path for the grid: %zu points from %u rows (the game's had %u)\n", path.size(), was.n, had);
}
}  // namespace
extern "C" int gt5_pre_course_strip(ppu_context* ctx) { return strip_pre(ctx, kRoad2xx); }
extern "C" void gt5_hook_course_strip(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t) { strip_post((uint32_t)r3, kRoad2xx); }
extern "C" int gt5_pre_course_strip1(ppu_context* ctx) { return strip_pre(ctx, kRoad100); }
extern "C" void gt5_hook_course_strip1(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t) { strip_post((uint32_t)r3, kRoad100); }
extern "C" int gt5_pre_course_strip2(ppu_context* ctx) { return strip_pre(ctx, kRoad201); }
extern "C" void gt5_hook_course_strip2(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t) { strip_post((uint32_t)r3, kRoad201); }
