// gt5_hardmode.h - the numbers of Hard mode, apart from the game so that a test can run them (wip_v0102/deck1221/career/test_hardmode.cpp).
#pragma once

#include <cstdint>

namespace gt5hard {

struct Level { int power, weight, rough; };          // permille of the car's own power, percent of its weight, 0..10
constexpr Level kLevel[3] = {{1000, 100, 0}, {1060, 96, 3}, {1120, 92, 6}};
constexpr int kSoftest = 9;                          // Racing Soft
constexpr int kDriest = 10;                          // the grades above are for rain, dirt and snow

inline int get16(const unsigned char* p) { return p[0] << 8 | p[1]; }
inline void put16(unsigned char* p, int v) { p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; }

inline bool computer(const unsigned char* driver) { return driver[8] >> 4 == 1; }

// The grade of tyre to put on instead of this one.
inline int tyre(int grade, int step)
{
    if (grade < 0 || grade >= kSoftest) return grade;
    return grade + step > kSoftest ? kSoftest : grade + step;
}

// Power and weight. false: this car has them already.
inline bool car(unsigned char* data, int level)
{
    unsigned char* power = data + 0x80 + 0x11E; unsigned char* weight = data + 0x80 + 0x120;
    const int p = get16(power) ? get16(power) : 1000, w = get16(weight) ? get16(weight) : 100;
    if (w == kLevel[1].weight || w == kLevel[2].weight) return false;
    put16(power, p * kLevel[level].power / 1000);
    put16(weight, w * kLevel[level].weight / 100);
    return true;
}

inline void driver(unsigned char* data, int level, bool has_rough)
{
    if (data[0x66] > 100) return;                    // full skill: done before, or as good as they get
    for (int at : {0x5F, 0x60, 0x62})                // braking, corners, accelerating: 0 = 100 already; a sixth of what is missing stays, so
        if (data[at] && data[at] < 100) data[at] = (unsigned char)(100 - (100 - data[at]) / 6);   // that a rival still brakes better than it corners
    if (data[0x66]) data[0x66] = 101;
    if (!has_rough) return;
    const int now = (data[0x65] >> 1 & 15) - 1;      // bits 17..20 of the word at +0x64: the number + 1
    if (now < kLevel[level].rough) data[0x65] = (unsigned char)((data[0x65] & ~0x1E) | (kLevel[level].rough + 1) << 1);
}

}  // namespace gt5hard
