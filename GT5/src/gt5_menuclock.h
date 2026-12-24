// gt5_menuclock.h - What GT5's menus count in pictures, made to count time (gt5_menuclock.cpp): the arithmetic by itself,
// for GT5\linux\test_menuclock.cpp.
//
// The unit is the beat, one refresh of the PS3's screen (1/59.94 s): at 60 pictures a second every picture covers one.
#pragma once

#include <math.h>
#include <stdint.h>

namespace gt5mc {

// How much one picture covers.
struct Picture {
    double time = 1.0;     // beats, with their fraction above 60 pictures a second
    int beats = 1;         // whole beats, for what can only make whole steps: 0 or 1 above 60
    bool fast = false;     // one of more than 60 a second
};

// Longer than this counts as this: a load between two pictures doesn't run a film's or a list's missed time at once. (GT5
// itself holds its showroom's step to 3 beats, and asks its lists for steps of up to 4.)
const int kMostBeats = 4;

class Clock {
public:
    // At 60 pictures a second and below: `refreshes` is the game's own count at this picture's start. Always 1 at a
    // steady 60, whatever the clocks say.
    Picture slow(uint64_t refreshes)
    {
        Picture p;
        const uint64_t passed = refreshes - count_;
        if (known_ && passed <= 1u << 30) p.beats = passed < 1 ? 1 : passed > (uint64_t)kMostBeats ? kMostBeats : (int)passed;
        p.time = p.beats;
        know(refreshes);
        part_ = 0.0;
        return p;
    }
    // Above 60: the distance between this picture's start and the last one's, in beats.
    Picture fast(uint64_t refreshes, double beats)
    {
        Picture p;
        p.fast = true;
        p.time = !(beats > 0.01) ? 0.01 : beats > kMostBeats ? kMostBeats : beats;
        part_ += p.time;
        p.beats = (int)floor(part_ + 1e-6);
        part_ -= p.beats;
        know(refreshes);
        return p;
    }
    // Loads run on faster beats (gt5_loadwait.cpp): one step a picture, as the game has it.
    Picture as_it_is(uint64_t refreshes)
    {
        know(refreshes);
        part_ = 0.0;
        return Picture();
    }

private:
    void know(uint64_t refreshes) { count_ = refreshes; known_ = true; }
    uint64_t count_ = 0;
    double part_ = 0.0;    // of a beat, not yet handed out as a whole one
    bool known_ = false;
};

// The numbers in the game's code that make something count pictures.
enum Kind {
    EASE,    // the part of the way that is left, taken in every picture
    STEP,    // added in every picture
    PER,     // pictures a second
    MOVE,    // seconds a picture, for a spring (moves() of them in one picture)
    LEAST,   // the shortest step taken, in seconds
    MOST,    // the longest one
};

// A spring made for 1/60 s is stepped that often and not more coarsely: longer steps could make it swing up.
inline int moves(const Picture& p) { const int n = (int)ceil(p.time - 1e-6); return n < 1 ? 1 : n; }

// The number for this picture. At 60 a second (time 1) every one of them is the game's own; `at60` = it is that exactly.
inline double number(Kind kind, double v, const Picture& p, bool* at60 = nullptr)
{
    if (at60) *at60 = !p.fast && p.beats == 1 && kind != MOST;
    switch (kind) {
    case EASE: return 1.0 - pow(1.0 - v, p.time);
    case STEP: return v * p.time;
    case PER: return v / p.time;
    case MOVE: return v * p.time / moves(p);
    case LEAST: return p.fast ? 0.0005 : v;
    case MOST: return v > 0.05 ? v : 0.05;     // the paint room's 1/30 s: as long as the showroom's, or it is slow below 30
    }
    return v;
}
// The same for an easing whose part is a field of an object, stepped `n` times in this picture.
inline double part_of(double v, const Picture& p, int n)
{
    return v > 0.0 && v < 1.0 ? 1.0 - pow(1.0 - v, p.time / n) : v;
}

}  // namespace gt5mc
