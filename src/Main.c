/* Main: game start-up, the main loop and shutdown. */

/* String literals are read-only (.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

s32 StateManager_GotoState();
void MatrixCache_Create(void);
void ParticleManager_Init(void);
void ProcessManager_Create(void);
void ShaderHolder_Create(void);
void ShowStats_Create(void);
void Input_Init(void);
void StateManager_Create(void);
void ThingManager_DARYL_Create(void);
void Trail_Create(void);
void Trigger_Create(void);
void VertexColorSeqManager_Create(void);
void VolumeManager_Create(void);
s32 World_Create(void);
void GSI_Init(void);
void PlayerManager_Destroy(void);
void ThingManager_DARYL_Destroy(void);
void Input_Destroy(void);
void ShaderHolder_Destroy(void);
void VertexColorSeqManager_Destroy(void);
void MatrixCache_Destroy(void);
void World_Destroy(void);
void Geometry_Destroy(void);
void StateManager_Destroy(void);
void CameraManager_Destroy(void);
void Trigger_Destroy(void);
void Action_Destroy(void);
void LogHandler_Destroy(void);
void FileManager_Destroy(void);
void Gfx_Destroy(void);
void StateGameManager_Release(void);
void FileStreaming_Destroy(void);
void SoundManager_Destroy(void);
void HeapDump(void);
void Action_Create(void);
void SoundManager_Create(void);
s32 CameraManager_Create(void);
void DataPack_Initialize(void);
void FileStreaming_Initialize(void);
void GameSettings_GetGameInfo(s32 *out_info);
s32 Geometry_Create(void);
void InterfaceManager_Init(void);
s32 LogHandler_Create();


u32 Main_Init(void) {
    s32 gameInfo[8];
    s32 stateResult;
    extern void TimeHandler_Init();
    extern void Init_Math3D();
    extern void Gfx_Create();
    extern s8 Init_Display();
    extern void Gfx_Destroy();
    extern void Input_Create();
    extern void Input_Init();
    extern void SoundManager_Create();
    extern void FileManager_Create();
    extern void DataPack_Initialize();
    extern void StateManager_Create();
    extern void CameraManager_Create();
    extern void ThingManager_DARYL_Create();
    extern s8 Geometry_Create();
    extern void RandomNumberGenerator_Init();
    extern void ParticleManager_Init();
    extern void Trail_Create();
    extern void World_Create();
    extern void ShaderHolder_Create();
    extern void MatrixCache_Create();
    extern void ProcessManager_Create();
    extern void ShowStats_Create();
    extern void Trigger_Create();
    extern void Action_Create();
    extern void VertexColorSeqManager_Create();
    extern void FileStreaming_Initialize();
    extern void VolumeManager_Create();
    extern void GSI_Init();
    extern void Gfx_TextureManager_Init();
    extern void InterfaceManager_Init();
    extern void FileManager_SetAppInfo(s32, s32, s32, s32, s32);

    // Initializes the game systems and enters the initial game state.
    TimeHandler_Init();
    Init_Math3D();
    Gfx_Create();
    if (Init_Display() == 0) {
        Gfx_Destroy();
        return 0;
    }
    Input_Create();
    Input_Init();
    SoundManager_Create();
    FileManager_Create();
    LogHandler_Create("MM_Log.txt", 1);
    DataPack_Initialize();
    StateManager_Create();
    CameraManager_Create();
    ThingManager_DARYL_Create();
    if (Geometry_Create() == 0) {
        return 0;
    }
    RandomNumberGenerator_Init();
    ParticleManager_Init();
    Trail_Create();
    World_Create();
    ShaderHolder_Create();
    MatrixCache_Create();
    ProcessManager_Create();
    ShowStats_Create();
    Trigger_Create();
    Action_Create();
    VertexColorSeqManager_Create();
    FileStreaming_Initialize();
    VolumeManager_Create();
    GSI_Init();
    Gfx_TextureManager_Init();
    InterfaceManager_Init();
    GameSettings_GetGameInfo(gameInfo);
    FileManager_SetAppInfo(gameInfo[0], gameInfo[1], gameInfo[2], gameInfo[3], gameInfo[4]);
    stateResult = StateManager_GotoState(0xC);
    return (u32)((-1 - stateResult) | (stateResult + 1)) >> 31;
}

s32 StateManager_QueuedState(void);
/* The current state's per-frame and interrupt handlers, installed by StateManager_GotoState. */
s32 (*Heartbeat_Process)(void);
s32 (*Interrupt_Process)(void);

/* One iteration of the main loop: applies a queued state change if there is one (returning 0 if the switch fails), otherwise runs the heartbeat process. */
s32 Main_Loop(void) {
    s32 queuedState;
    if ((queuedState = StateManager_QueuedState()) != -1 && StateManager_GotoState() != queuedState) {
        return 0;
    }
    return (*Heartbeat_Process)();
}

/* Shuts down the game: destroys every subsystem manager in order, then dumps the heap. */
s32 Main_Shutdown(void) {
    PlayerManager_Destroy();
    ThingManager_DARYL_Destroy();
    Input_Destroy();
    ShaderHolder_Destroy();
    VertexColorSeqManager_Destroy();
    MatrixCache_Destroy();
    World_Destroy();
    Geometry_Destroy();
    StateManager_Destroy();
    CameraManager_Destroy();
    Trigger_Destroy();
    Action_Destroy();
    LogHandler_Destroy();
    FileManager_Destroy();
    Gfx_Destroy();
    StateGameManager_Release();
    FileStreaming_Destroy();
    SoundManager_Destroy();
    HeapDump();
    return 1;
}
