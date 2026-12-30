// gt5_chat.h - [chat] GT5_CHAT=1: the chat of the player's stream votes on what happens to them in a race. See gt5_chat.cpp.
#pragma once

#include <stdint.h>

#include "gt5_telemetry.h"

typedef struct Gt5ChatShow {
    int32_t phase;                 // 1 voting, 2 a thing is running
    int32_t choice[3], votes[3];   // voting: what can be voted for (chat::Effect, -1 = none) and the votes so far
    int32_t effect;                // 2: which (chat::Effect)
    float left;                    // seconds of it
} Gt5ChatShow;

typedef struct Gt5ChatRace {       // the race the player drives in (gt5_telemetry.cpp)
    uint32_t phys;                 // the player's car: its physics state in the game's memory
    int32_t type;                  // 0 a race, 1 a time trial, 2 a drift trial, 3 and up others; -1 not known
    int32_t online;                // other people drive too, or it isn't known
    int32_t alone;                 // nobody else on the track, or only ghosts
} Gt5ChatRace;

#ifdef __cplusplus
extern "C" {
#endif
void gt5_chat_start(void);                                         // once, when the game is loaded (gt5_telemetry.cpp)
int gt5_chat_wanted(void);                                         // the race's data is wanted
void gt5_chat_update(const Gt5CarState* st, const Gt5ChatRace* r); // at every update of the player's car
void gt5_chat_frame(void);                                         // once a picture, driving or not (gt5_telemetry_frame)
int gt5_chat_read(Gt5ChatShow* out);                               // 1: there is something to show over the race (any thread)
int gt5_chat_car_changed(uint32_t ms);                             // 1: the car had more or less power or weight in the last ms
float gt5_chat_view_turn(void);                                    // gt5_cockpit.cpp: radians the view is turned by, 0 = as it is
#ifdef __cplusplus
}
#endif
