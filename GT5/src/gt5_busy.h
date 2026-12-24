// gt5_busy.h -- gt5_threadstats.cpp's question to gt5_busy.cpp.
#pragma once
// Once a period: the threads that used the processor (more than about 2 % of a core), what the whole game used (100 = one
// core), the machine's processors, seconds since the start. When the processor holds the frame rate back it looks at one
// kind of thread for a second and a half and prints the [busy] lines; it returns at once otherwise.

// The other kinds are looked at in turn with it: the threads that run the SPU jobs, the one that walks the game's drawing.
struct gt5_busy_thread {
    char name[64];        // as set; "" when it has none
    const char* kind;     // as in the [threads] line
    unsigned long tid;
    double used;          // 100 = one core
};
void gt5_busy_period(const gt5_busy_thread* threads, int n, double whole, unsigned long cores, double up_s);
// A race starts to load (gt5_loadwait.cpp): the first three of a session, the game's thread that works most. Returns at once.
void gt5_busy_load(void);
