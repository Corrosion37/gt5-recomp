// gt5_memwatch.h - see gt5_memwatch.cpp
#pragma once
#include <stdint.h>
typedef struct gt5_memwatch_state {
    uint64_t main_used, main_size, gfx_used, gfx_size;     // bytes, a second old at most
    unsigned failed, looked, netted, lent;                 // a scene had no room: how often; the caller looked; a piece came from the net; still lent
    unsigned damaged;                                      // scenes' heaps with a header written over
} gt5_memwatch_state;
void gt5_memwatch_numbers(gt5_memwatch_state* s);
uint32_t gt5_memwatch_largest();                           // the main heap's largest free piece, now; 0: not known
uint32_t gt5_memwatch_gfx_largest();                       // the same for graphics memory
bool gt5_memwatch_gfx_heap(uint32_t heap, uint32_t* used, uint32_t* largest);      // a scene's graphics heap, now; false: its lists were changing
void gt5_raceroom_heap(uint32_t heap);                     // gt5_raceroom.cpp: a race has made this heap for a scene of its own
void gt5_raceroom_ended(uint32_t heap);                    // a scene's heap goes
uint32_t gt5_memwatch_own(uint32_t size, uint32_t align);   // memory of the port's own at an address the game can use, for good; 0: none left
void gt5_memwatch_look();                                  // the once-a-second look, now (tests)
int gt5_memwatch_looks(uint32_t return_address);           // does the code there look whether r3 is 0? 1 yes, 0 no, 2 it returns it
