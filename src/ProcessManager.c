/* ProcessManager: the process list (unused in this build). */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

void ProcessManager_Create(void);
void strcpy();
extern u32 g_StopInput, g_DemoModeCounter, g_DemoModeSwitchVehicleTime, g_DemoModeCurrentPlayer, g_DemoModeSwitchCameraTime;
void ProcessManager_Release(void *);
void ProcessManager_Add(void *, s32, void *, s32, s32);
void ProcessManager_Heartbeat();
void ProcessManager_Render();
s32 StateManager_CurrState(void);
s32 strcmp();
void FileStreaming_HeartBeat(void);

ProcessManager g_processManager;

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Intentionally empty: stub that creates nothing. */
void ProcessManager_Create(void) {
}

/* Resets the process manager's entry count to zero. */
void ProcessManager_Init(void) {
    g_processManager.count = 0;
}

/* Appends a process entry (name, init/heartbeat/render callbacks, flags) to the process manager and runs its init callback. */
void ProcessManager_Add(void *name, s32 init, void *heartbeat, s32 render, s32 flags) {
    ProcessManager *slot;
    s32 i = g_processManager.count;
    g_processManager.count = i + 1;
    if (name != NULL) strcpy(g_processManager.entries[i].name, name);
    else strcpy(g_processManager.entries[i].name, "...");
    if ((u32)init != 0) ((void (*)(void))init)();
    slot = (ProcessManager *)((u8 *)&g_processManager + i * sizeof(ProcessEntry));
    slot->entries[0].init = (void (*)(void))init;
    slot->entries[0].heartbeat = (void (*)(void))heartbeat;
    slot->entries[0].render = (void (*)(void))render;
    slot->entries[0].flags = flags;
    slot->entries[0].unk_10 = 0;
    slot->entries[0].unk_14 = 0;
}

/* Removes the named process from the process manager table and shifts remaining entries down. */
void ProcessManager_Release(void *name) {
    ProcessManager *pm = &g_processManager;
    u32 i;

    for (i = 0; i < g_processManager.count; pm = (ProcessManager *)((u8 *)pm + sizeof(ProcessEntry)), i++) {
        if (strcmp(name, pm->entries[0].name) == 0) {
            ProcessManager *slot = (ProcessManager *)((u8 *)&g_processManager + i * sizeof(ProcessEntry));
            for (; i < g_processManager.count - 1; i++, slot = (ProcessManager *)((u8 *)slot + sizeof(ProcessEntry))) {
                slot->entries[0] = slot->entries[1];
            }
            g_processManager.count -= 1;
            return;
        }
    }
}

/* Runs each registered process's update callback (only flagged ones when onlyFlagged is set), unless input is stopped outside the state-5 case. */
void ProcessManager_Heartbeat(u32 onlyFlagged) {
    ProcessManager *entry;
    u32 i;
    void (*callback)(void);
    if (g_StopInput == 0 || StateManager_CurrState() == 5) {
        FileStreaming_HeartBeat();
        entry = &g_processManager;
        for (i = 0; i < g_processManager.count; i++) {
            if (onlyFlagged == 0 || (entry->entries[0].flags & 1)) {
                callback = entry->entries[0].heartbeat;
                if (callback != 0) callback();
            }
            entry = (ProcessManager *)((u8 *)entry + sizeof(ProcessEntry));
        }
    }
}

/* Calls each registered process's render callback; if renderAll is 0, only those flagged active when paused. */
void ProcessManager_Render(u32 renderAll) {
    ProcessManager *slot = &g_processManager;
    u32 i;
    void (*render)(void);

    for (i = 0; i < g_processManager.count; i++) {
        render = slot->entries[0].render;
        if (render != 0 && (renderAll != 0 || (slot->entries[0].flags & 1))) {
            render();
        }
        slot = (ProcessManager *)((u8 *)slot + sizeof(ProcessEntry));
    }
}
