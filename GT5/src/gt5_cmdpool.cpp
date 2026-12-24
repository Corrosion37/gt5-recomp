// gt5_cmdpool.cpp - room for the drawing commands of a picture (23 Dec 2026).
//
// The game keeps two pools of 9,088 KB, one a picture in turn. The SPU jobs that prepare the models take their memory for
// drawing commands from it: at least 16 KB each, a car close to the camera some 220 KB. That was enough for what the
// PlayStation could draw. With a larger detail distance the port draws more and finer cars, and a full field on the
// screen needs more. A job that got no memory ran into its emergency stop: the program ended on the console, and here
// its lane, the picture and the game stood still for good (KDBNR78, v1.0.2: 46 cars a picture, detail distance x 1.6).
//
// The size stands once in the executable's data ({.., 1, 0x008E0000}); the constructor of the class with the pools copies
// it, and everything else uses the copy. So it is changed there, before the game's code runs. The game's heap has 256 MB of
// addresses in the port, more than the console had memory, and gets its 1 MB blocks when it needs them.
//
//   GT5_CMD_POOL_MB=N   10..48 a pool; not set: 24; 0: the game's own
//
// Also here: how much a picture used at most ([cmd-pool] in the log, and gt5_extradetail.cpp draws no farther when the
// pool fills up), and what is left to do for a model job that was given up anyway (runtime spu_channels.c,
// spu_job_give_up): the last thing a job does is to write a jump to its commands into its place in the picture's. A job
// that was given up didn't, so the place gets a "nothing to do" instead: that object is missing in that picture.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "gt5_cmdpool.h"
#include "gt5_find.h"
#include "spu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io);      // libs/video/cellGcmSys.c: 0 = nothing mapped there

namespace {

constexpr uint32_t kOwn = 0x008E0000u;

uint32_t s_size;                  // 0: not found in this executable
uint32_t s_pool[2];               // the pools' first lines {low end, high end, the pool, its offset, size}
int s_pools;
float s_share = -1.0f;            // of the pool, the most of the last second
uint32_t s_second_most, s_most, s_said;

uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
uint32_t rd32(uint32_t ea) { return be(vm_base + ea); }
void wr32(uint32_t ea, uint32_t v)
{
    unsigned char* p = vm_base + ea;
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}

// The pool at ea: its first line says so itself.
bool is_pool(uint32_t ea)
{
    return s_size && !(ea & 0xFFFu) && gcm_io_offset_to_ea(ea & 0x1FFFFFFFu) == ea && rd32(ea + 8) == ea && rd32(ea + 16) == s_size;
}

// A little of the game's heap at every beat, until both pools are known.
void search()
{
    static uint32_t io;
    for (int i = 0; i < 1024; i++, io = (io + 0x2000u) & 0x1FFFFFFFu) {
        const uint32_t ea = gcm_io_offset_to_ea(io);
        if (!ea || !is_pool(ea)) continue;
        if (s_pools && s_pool[0] == ea) continue;
        s_pool[s_pools++] = ea;
        if (s_pools == 2) return;
    }
}

// The job's place in the commands: among its parameters {the pool, x, y, z, the place, ..}, in every version. Only the
// jobs that use the pool have an emergency stop (1). A job given up for another reason may be another one, with these
// parameters left over in its lane, or have filled its place already: then only a place that still waits is released.
void give_up(spu_context* ctx, uint32_t)
{
    const unsigned char* const ls = ctx->ls;
    static int said;
    for (uint32_t a = 0x38000; a < 0x3A000 - 16; a += 4) {
        const uint32_t pool = be(ls + a), place = be(ls + a + 16);
        if (pool < 0x10000u || !is_pool(pool) || (place & 3u) || place < pool + 0x80 || place >= rd32(pool)) continue;
        const uint32_t word = rd32(place), io = place - pool + (rd32(pool + 12) & 0x1FFFFFFCu);
        const bool waits = (word & 0x1FFFFFFCu) == io && ((word & 0xE0000003u) == 0x20000000u || (word & 3u) == 1u);
        if (ctx->stop_code != 1u && !waits) {
            if (said++ < 24) fprintf(stderr, "[job-stop] no emergency stop: the place %08X of the lane's last model stays (%08X)\n", place, word);
            return;
        }
        wr32(place, 0);                     // goes on behind it
        if (said++ < 24)
            fprintf(stderr, "[job-stop] its place in the drawing commands, %08X, released (was %08X); pool %08X: %.1f of %.1f MB used\n",
                    place, word, pool, (rd32(pool) - pool + (pool + s_size - rd32(pool + 4))) / 1048576.0, s_size / 1048576.0);
        return;
    }
    if (said++ < 24) fprintf(stderr, "[job-stop] no place in the drawing commands found among its parameters\n");
}

void find_all()
{
    g_spu_job_give_up_hook = give_up;
    const gt5_find_segs* const seg = gt5_find_segments();
    uint32_t at = 0;
    int n = 0;
    for (uint32_t a = seg->data_lo; (a = gt5_find_word(kOwn, a, seg->data_hi)) != 0; a += 4) { at = a; n++; }
    uint32_t refs[8];
    if (n != 1 || rd32(at - 4) != 1 || gt5_find_refs(at, refs, 8) < 2) {
        fprintf(stderr, "[cmd-pool] the size isn't as expected in this executable (%d): the game's own\n", n);
        return;
    }
    const char* const e = getenv("GT5_CMD_POOL_MB");
    int mb = e && *e ? atoi(e) : 24;
    s_size = kOwn;
    if (mb > 0) {
        mb = mb < 10 ? 10 : mb > 48 ? 48 : mb;
        s_size = (uint32_t)mb << 20;
        wr32(at, s_size);
    }
    fprintf(stderr, "[cmd-pool] drawing commands: %.1f MB for a picture (the game's own: %.1f)\n", s_size / 1048576.0, kOwn / 1048576.0);
}

const int s_registered = (ps3_on_loaded(find_all), 0);

}  // namespace

float gt5_cmdpool_share() { return s_share; }

void gt5_cmdpool_beat()
{
    if (!s_size) return;
    if (s_pools < 2) search();
    for (int i = 0; i < s_pools; i++) {
        const uint32_t p = s_pool[i], lo = rd32(p), hi = rd32(p + 4);
        if (lo < p || hi < lo || hi > p + s_size) continue;       // being set up
        const uint32_t used = lo - p + (p + s_size - hi);
        if (used > s_second_most) s_second_most = used;
    }
    static int beats;
    if (++beats < 60) return;
    beats = 0;
    s_share = s_pools ? (float)s_second_most / (float)s_size : -1.0f;
    if (s_second_most > s_most) s_most = s_second_most;
    s_second_most = 0;
    if (s_most > 0x200000u && s_most > s_said + s_said / 8) {     // a new most, by an eighth or more: a dozen lines at the very most
        s_said = s_most;
        fprintf(stderr, "[cmd-pool] most used by a picture so far: %.1f of %.1f MB%s\n", s_most / 1048576.0, s_size / 1048576.0,
                s_most > kOwn ? " (more than the game's own pool has)" : "");
    }
}
