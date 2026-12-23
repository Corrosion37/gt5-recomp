// gt5_trees.h - trees farther away in the mirrors and in the road's reflection (gt5_trees.cpp): its places and the sums
// about the trees' memory, for gt5_extradetail.cpp and linux/test_trees.cpp.
#pragma once
#include <stdint.h>

static const int gt5_trees_steps = 3;
// The mirrors' tree distance at each step of extra detail: twice, three and four times the track's.
static inline float gt5_trees_mirror(int step) { return step <= 0 ? 1.0f : step >= gt5_trees_steps ? 4.0f : 1.0f + (float)step; }
// The road's reflection starts at 250 m where the mirrors start at 100: half as much more.
static inline float gt5_trees_road(float mirror) { return 1.0f + (mirror - 1.0f) * 0.5f; }

struct gt5_trees_places {
    uint32_t opd;                            // the descriptor of the trees' draw call (RenderSHBoard slot 0); 0 = not found
    uint32_t draw;                           // the function that draws them
    uint32_t pass;                           // where the render context keeps which picture is being drawn
    uint32_t view, env, mirror, road;        // the four distances in the trees' object
    uint32_t memory;                         // the word with the address of the frame's work memory
    bool shares;                             // 1.00: every picture gets a share of what is left of one memory
};
gt5_trees_places gt5_trees_find(void);
extern "C" int gt5_trees_step(int step);

// 1.00 only. All trees of a frame go through one piece of memory, and a group that finds no room isn't drawn. A mirror may
// use an eighth of what is left when its turn comes. Farther trees need more, so a mirror gets what the frame's other
// pictures leave over, by what they have asked for at most in this race and a quarter on top.
struct gt5_trees_room {
    enum { kOther = 0, kMirror = 1, kRoad = 2 };
    uint32_t self = 0, half = 0;
    int frames = 0;                          // seen in this race
    int top = gt5_trees_steps + 1;           // reached the end once: the factor stays below this step for the race
    int64_t now[3] = {}, most[3] = {};       // asked for in this frame; the most in one frame

    // Before a draw: a new object is a new race, the other half of the memory a new frame. Returns true for a new race.
    bool at(uint32_t object, uint32_t which_half)
    {
        const bool fresh = object != self;
        if (fresh) { *this = gt5_trees_room(); self = object; half = which_half; }
        if (which_half != half) {
            half = which_half;
            for (int k = 0; k < 3; k++) { if (now[k] > most[k]) most[k] = now[k]; now[k] = 0; }
            if (frames < 1000000) frames++;
        }
        return fresh;
    }
    // What this picture may use of the `left` bytes, for each of its `sets` of trees; 0 = leave everything as the game
    // has it. `share`: the game gives it left / share.
    int64_t give(int who, int64_t left, int share, int sets) const
    {
        if (frames < 120 || left <= 0) return 0;
        int64_t rest = 0;
        for (int k = 0; k < 3; k++)
            if (k != who) {
                const int64_t still = most[k] + most[k] / 4 - now[k];
                if (still > 0) rest += still;
            }
        const int64_t free = (left - rest) / sets, own = left / share;
        if (who == kRoad) return free > most[who] + most[who] / 4 ? free : 0;   // its share is all there is: never less room than it needs
        return free > own ? free : 0;
    }
};
