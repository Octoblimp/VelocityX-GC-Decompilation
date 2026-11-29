#ifndef STATEMANAGER_H
#define STATEMANAGER_H

#include "common.h"

/* The game's top-level states. */
enum {
    STATE_TITLESCREEN = 2,
    STATE_MOVIE = 3,
    STATE_GAMEPLAY = 5,
    STATE_RENDERTEST = 6,
    STATE_SHUTDOWN = 8,
    STATE_PROGRESSION = 11,
    STATE_GAMEMANAGER = 12
};

s32 StateManager_QueueChange(s32 state);
s32 StateManager_GotoState(s32 state);

#endif
