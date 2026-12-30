// gt5_highlights.h - [highlights] GT5_HIGHLIGHTS=1: after a race its best moments are there as short videos
// (screenshots\clips, five at most). See gt5_highlights.cpp. Windows only, as the video recorder is.
#pragma once

#include "gt5_telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif
void gt5_highlights_start(void);                 // once, when the game is loaded (gt5_telemetry.cpp)
int gt5_highlights_wanted(void);                 // the race's data is wanted
// gt5_telemetry.cpp, at every update of the player's car in a race against others: the race order (order[0] = the leader's entry)
// and each entry's distance in metres (< 0 not known). course: the track's number, 0 not known.
void gt5_highlights_update(const Gt5CarState* st, const int* order, int n, const float* away_m, unsigned course);

// The renderer's side (menu/gt5_rec_key.h), on the thread that takes the recorder's pictures.
int gt5_highlights_ring(void);                   // 1: a race is on, its last seconds should be kept
int gt5_highlights_ring_start(void);             // 1: they are, from now on
void gt5_highlights_flush(void);                 // the recording ends now: what is being put together ends with it
void gt5_highlights_shutdown(void);              // after gt5rec::shutdown(): the last clips are finished (a few seconds at most)
#ifdef __cplusplus
}
#endif
