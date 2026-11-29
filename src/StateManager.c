/* The state manager: the table of top-level game states and the switches between them. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

s32 StateManager_GotoState();
void StateManager_Create(void);
typedef struct StateTableEntry { u32 flags; void *heartbeat; void *init; void *shutdown; } StateTableEntry;
s32 StateManager_QueueChange(s32);
void StateManager_Destroy(void);
extern u32 Allocate(s32, s32, void *);
u8 *g_pStateManager;
u32 FileManager_GetDeviceStatus();
void Deallocate(void *);
s32 StateManager_CurrState(void);
s32 StateManager_QueuedState(void);
extern s32 (*Heartbeat_Process)(void);
extern s32 (*Interrupt_Process)(void);
void State_GetGameStateStr(s32, void *);
typedef struct StateEntry {
    s32 (*interrupt)(void);
    s32 (*heartbeat)(void);
    s8 (*enter)(s32);
    s8 (*leave)(s32);
} StateEntry;
typedef struct StateMgr {
    StateEntry states[13];
    s32 cur;
    s32 queued;     /* 0xD4: state requested for the next change, -1 if none */
} StateMgr;

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

s32 StateMovie_Heartbeat(void);
s32 StateMovie_Init(s32);
s32 StateMovie_Shutdown(void);
s32 StateGamePlay_Heartbeat(void);
s32 StateGamePlay_Init(void);
s32 StateGamePlay_Shutdown(void);
s32 StateRenderTest_Heartbeat(void);
s32 StateRenderTest_Init(void);
s32 StateRenderTest_Shutdown(void);
s32 StateShutdown_Heartbeat(void);
s32 StateShutdown_Init(void);
s32 StateShutdown_Shutdown(void);
s32 StateTitleScreen_Heartbeat(void);
s32 StateTitleScreen_Init(void);
s32 StateTitleScreen_Shutdown(void);
s32 StateProgressionManager_Heartbeat(void);
s32 StateProgressionManager_Init(s32);
s32 StateProgressionManager_Shutdown(void);
s32 StateGameManager_Heartbeat(void);
s32 StateGameManager_Init(void);
s32 StateGameManager_Shutdown(void);
/* Allocates the state manager and fills its state table: each 16-byte entry holds
   {flags, heartbeat, init, shutdown}; the trailing two words are -1 (no current/pending state). */
void StateManager_Create(void) {
    s32 i;

    g_pStateManager = (u8 *)Allocate(0xD8, 0, "");
    for (i = 0; i < 0xD; i++) {
        ((u32 *)g_pStateManager)[i * 4] = 0;
        ((u32 *)g_pStateManager)[i * 4 + 1] = 0;
        ((u32 *)g_pStateManager)[i * 4 + 2] = 0;
        ((u32 *)g_pStateManager)[i * 4 + 3] = 0;
    }
    ((StateTableEntry *)g_pStateManager)[3].flags = 0;
    ((StateTableEntry *)g_pStateManager)[3].heartbeat = StateMovie_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[3].init = StateMovie_Init;
    ((StateTableEntry *)g_pStateManager)[3].shutdown = StateMovie_Shutdown;
    ((StateTableEntry *)g_pStateManager)[5].flags = 0;
    ((StateTableEntry *)g_pStateManager)[5].heartbeat = StateGamePlay_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[5].init = StateGamePlay_Init;
    ((StateTableEntry *)g_pStateManager)[5].shutdown = StateGamePlay_Shutdown;
    ((StateTableEntry *)g_pStateManager)[6].flags = 0;
    ((StateTableEntry *)g_pStateManager)[6].heartbeat = StateRenderTest_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[6].init = StateRenderTest_Init;
    ((StateTableEntry *)g_pStateManager)[6].shutdown = StateRenderTest_Shutdown;
    ((StateTableEntry *)g_pStateManager)[8].flags = 0;
    ((StateTableEntry *)g_pStateManager)[8].heartbeat = StateShutdown_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[8].init = StateShutdown_Init;
    ((StateTableEntry *)g_pStateManager)[8].shutdown = StateShutdown_Shutdown;
    ((StateTableEntry *)g_pStateManager)[2].flags = 0;
    ((StateTableEntry *)g_pStateManager)[2].heartbeat = StateTitleScreen_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[2].init = StateTitleScreen_Init;
    ((StateTableEntry *)g_pStateManager)[2].shutdown = StateTitleScreen_Shutdown;
    ((StateTableEntry *)g_pStateManager)[11].flags = 0;
    ((StateTableEntry *)g_pStateManager)[11].heartbeat = StateProgressionManager_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[11].init = StateProgressionManager_Init;
    ((StateTableEntry *)g_pStateManager)[11].shutdown = StateProgressionManager_Shutdown;
    ((StateTableEntry *)g_pStateManager)[12].flags = 0;
    ((StateTableEntry *)g_pStateManager)[12].heartbeat = StateGameManager_Heartbeat;
    ((StateTableEntry *)g_pStateManager)[12].init = StateGameManager_Init;
    ((StateTableEntry *)g_pStateManager)[12].shutdown = StateGameManager_Shutdown;
    ((StateTableEntry *)g_pStateManager)[13].flags = -1;
    ((StateTableEntry *)g_pStateManager)[13].heartbeat = (void *)-1;
}

/* Frees the global state manager, if one exists. */
void StateManager_Destroy(void) {
    if (g_pStateManager != 0) {
        Deallocate(g_pStateManager);
        g_pStateManager = 0;
    }
}

s32 StateManager_GotoState(s32 requestedState) {
    u8 currentStateName[0x40];
    u8 requestedStateName[0x40];
    s32 currentState;
    s8 (*transitionCallback)(s32);
    StateMgr *stateManager;

    // Run the current state's leave callback and the requested state's enter callback before switching.
    if (requestedState >= 0xD || requestedState < 0) {
        return ((StateMgr *)g_pStateManager)->cur;
    }
    State_GetGameStateStr(((StateMgr *)g_pStateManager)->cur, currentStateName);
    State_GetGameStateStr(requestedState, requestedStateName);
    stateManager = (StateMgr *)g_pStateManager;
    currentState = stateManager->cur;
    if (currentState != -1) {
        transitionCallback = stateManager->states[currentState].leave;
        if (transitionCallback != 0 && transitionCallback(requestedState) != 1) {
            return ((StateMgr *)g_pStateManager)->cur;
        }
    }
    stateManager = (StateMgr *)g_pStateManager;
    transitionCallback = stateManager->states[requestedState].enter;
    if (transitionCallback != 0 && transitionCallback(stateManager->cur) != 1) {
        return ((StateMgr *)g_pStateManager)->cur;
    }
    stateManager = (StateMgr *)g_pStateManager;
    Interrupt_Process = stateManager->states[requestedState].interrupt != 0 ? stateManager->states[requestedState].interrupt : 0;
    Heartbeat_Process = stateManager->states[requestedState].heartbeat;
    stateManager->cur = requestedState;
    return ((StateMgr *)g_pStateManager)->cur;
}

/* Returns the index of the game state the state manager is currently in. */
s32 StateManager_CurrState(void) {
    return ((StateMgr *)g_pStateManager)->cur;
}

/* Returns the pending queued state and resets the queue to -1 (none). */
s32 StateManager_QueuedState(void) {
    StateMgr *mgr = (StateMgr *)g_pStateManager;
    s32 queued = mgr->queued;
    mgr->queued = -1;
    return queued;
}

/* Queues a state change if none is pending (state 8, shutdown, always; others only once the memory card device is ready). Returns the queued state. */
s32 StateManager_QueueChange(s32 newState) {
    StateMgr *mgr = (StateMgr *)g_pStateManager;
    if (mgr->queued == -1) {
        if (newState == 8 || FileManager_GetDeviceStatus(0) == 1) {
            ((StateMgr *)g_pStateManager)->queued = newState;
        }
    }
    return ((StateMgr *)g_pStateManager)->queued;
}

void strcpy(void *, void *);
/* Writes the name of game state `state` into `buf`; unknown states give "STATE_NONE". */
void State_GetGameStateStr(s32 state, void *buf) {
    switch (state) {
    case 0:
        strcpy(buf, "STATE_NONE");
        break;
    case 4:
        strcpy(buf, "STATE_START_MENU");
        break;
    case 5:
        strcpy(buf, "STATE_GAME_PLAY");
        break;
    case 8:
        strcpy(buf, "STATE_SHUTDOWN");
        break;
    case 11:
        strcpy(buf, "STATE_PROGRESSION_MANAGER");
        break;
    case 12:
        strcpy(buf, "STATE_GAME_MANAGER");
        break;
    case -1:
    default:
        strcpy(buf, "STATE_NONE");
        break;
    }
}
