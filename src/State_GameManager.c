#include "StateGameManager.h"
#include "GameSettings.h"
#include "ProcessManager.h"
#include "StateManager.h"
#include "StateGamePlay.h"
#include "StateMovie.h"
#include "TimeHandler.h"
#include "datapack.h"
#include "input.h"
#include "interface.h"

/* This file was built with read-only string literals. */
#pragma readonly_strings on

typedef struct CameraManager {
    u8 pad000[0x640];
    u8 unk640;
} CameraManager;

typedef struct GameManagerState {
    MCP *mcp;
    u32 entry;          /* the step of the boot sequence being played */
} GameManagerState;

void Gfx_UnLoadTexture(u16 texture);
void ShowStats_Init(void);
void ShowStats_StartFrame(void);
void ShowStats_BeginScene(void);
void ShowStats_Release(void);
void ProcessManager_Render(s32 flags);
void ShowStats_EndScene(void);
void SoundManager_Init(void);
void SoundManager_Heartbeat(void);
void ThingManager_DARYL_Init(void);
void ThingManager_DARYL_Heartbeat(void);
void ThingManager_DARYL_Render(void);
void LidHandler_Init(void);
void LidHandler_Heartbeat(void);
void CameraManager_Init(void);
CameraManager *GetCameraManager(void);
void *CameraManager_GetNewCamera(void);
void ViewManager_SetCamera(void *camera, u32 view);
void ViewManager_PrepForRender(void);
void PlayerManager_Init(void);
void Grid_Init(f32 *min, f32 *max, s32 cellsX, s32 cellsZ, f32 unused);
void StateTitleScreen_SetMenuFile(char *packName, s32 file);

extern u32 g_GameProgressionState[8];
extern u32 g_GameProgressionID;
extern s8 g_bRestartCurrentLevel;

GameManagerState g_GameManagerState = {NULL};
s32 g_interfacePackID[2] = {-1};  /* only [0] is used */
s8 g_bInterfacePlaying[8];        /* only [0] is used */

/* Reloads the textures of the MCP's data pack. */
void StateGameManager_RefreshMCPTextures(void) {
    DataPack *pack;
    u32 i;

    pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", DATAPACK_MCP, 0, 0),
                                            DATAPACK_MCP, 1);
    if (pack != NULL) {
        for (i = 0; i < pack->textureCount; i++) {
            Gfx_UnLoadTexture(pack->textureIds[i]);
        }
        DataPack_RefreshTextures(pack);
    }
}

s32 StateGameManager_Init(void) {
    void *camera;
    MCP *mcp;
    f32 gridMin[4] __attribute__((aligned(16)));
    f32 gridMax[4] __attribute__((aligned(16)));

    camera = NULL;
    ShowStats_Init();
    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", NULL, TimeHandler_Heartbeat, NULL, 0);
    ProcessManager_Add("Input", Input_Init, Input_Heartbeat, NULL, 1);
    ProcessManager_Add("SoundManager", SoundManager_Init, SoundManager_Heartbeat, NULL, 1);
    ProcessManager_Add("Interface", InterfaceManager_Init, InterfaceManager_Heartbeat, InterfaceManager_Render, 1);
    ProcessManager_Add("ThingManager", ThingManager_DARYL_Init, ThingManager_DARYL_Heartbeat,
                       ThingManager_DARYL_Render, 0);
    ProcessManager_Add("Lid Handler", LidHandler_Init, LidHandler_Heartbeat, NULL, 1);
    CameraManager_Init();
    PlayerManager_Init();

    gridMin[0] = gridMin[1] = gridMin[2] = -500.0f;
    gridMax[0] = gridMax[1] = gridMax[2] = 500.0f;
    Grid_Init(gridMin, gridMax, 16, 16, -500.0f);

    if (GetCameraManager()->unk640 == 0) {
        camera = CameraManager_GetNewCamera();
    }
    ViewManager_SetCamera(camera, 0);

    /* back from a progression: skip to the end of the boot sequence */
    if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
        GameSettings_SetCodeVariable(CODEVAR_DIFFICULTY, 0, g_gameDifficulty);
        GameSettings_SetCodeVariable(CODEVAR_PROGRESSION, 0, 0);
        g_GameManagerState.entry = g_GameManagerState.mcp->numEntries - 1;
    }

    if (g_GameManagerState.mcp == NULL) {
        GameSetting_Init();
        mcp = GameSettings_GetMCP();
        g_GameManagerState.mcp = mcp;
        if (mcp == NULL) {
            StateManager_QueueChange(STATE_PROGRESSION);
            return 1;
        }
        if (mcp->invalid) {
            StateManager_QueueChange(STATE_PROGRESSION);
            return 1;
        }
        g_GameManagerState.entry = 0;
    }
    return 1;
}

/* Plays the boot sequence one entry at a time, then moves on to the title screen. */
s32 StateGameManager_Heartbeat(void) {
    s8 loadDefaultSave = 0;
    MCP *mcp = g_GameManagerState.mcp;
    MCPEntry *entry;
    s32 script;
    DataPack *pack;

    if (mcp == NULL) {
        StateManager_GotoState(STATE_PROGRESSION);
        return 1;
    }

    if (g_GameManagerState.entry < mcp->numEntries) {
        entry = &mcp->entries[g_GameManagerState.entry];
        switch (entry->type) {
        case MCP_ENTRY_MOVIE:
            if (entry->movies != NULL) {
                StateMovie_SetMovieToPlay(entry->movies);
                StateManager_QueueChange(STATE_MOVIE);
            }
            break;
        case MCP_ENTRY_INTERFACE_LOAD:
            loadDefaultSave = 1;
            /* fall through */
        case MCP_ENTRY_INTERFACE:
            if (!g_bInterfacePlaying[0]) {
                MCPPack *packInfo = entry->pack;

                g_interfacePackID[0] =
                    FileStreaming_LoadDataPack(packInfo->name, DATAPACK_INTERFACE, packInfo->script, 0);
                pack = FileStreaming_InitializeDataPack(g_interfacePackID[0], DATAPACK_INTERFACE, 1);
                if (pack != NULL) {
                    script = DataPack_GetScript(pack, entry->pack->script);
                    InterfaceManager_Create(script, 0, StateGameManager_InterfaceHandler);
                    g_bInterfacePlaying[0] = 1;
                }
                /* start loading the menus during the last entry */
                if (g_GameManagerState.entry == g_GameManagerState.mcp->numEntries - 1) {
                    FileStreaming_LoadDataPack(g_GameManagerState.mcp->menuPackName, DATAPACK_INTERFACE,
                                               g_GameManagerState.mcp->menuFile, 0);
                }
            }
            ShowStats_StartFrame();
            ViewManager_PrepForRender();
            ProcessManager_Heartbeat(0);
            ShowStats_BeginScene();
            ProcessManager_Render(1);
            ShowStats_EndScene();
            if (!g_bInterfacePlaying[0] && (u32)InterfaceManager_GetTotalActiveInterfaces() == 0) {
                FileStreaming_ReleaseDataPack(g_interfacePackID[0], DATAPACK_INTERFACE);
                g_interfacePackID[0] = -1;
                if (loadDefaultSave) {
                    GameSettings_LoadDefaultMemoryCardData();
                }
            } else {
                g_bInterfacePlaying[0] = 1;
            }
            break;
        }

        if (!g_bInterfacePlaying[0] && GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) == 0) {
            if (loadDefaultSave) {
                GameSettings_LoadDefaultMemoryCardData();
            }
            g_GameManagerState.entry++;
        }
    } else {
        StateTitleScreen_SetMenuFile(g_GameManagerState.mcp->menuPackName, g_GameManagerState.mcp->menuFile);
        StateManager_QueueChange(STATE_TITLESCREEN);
    }
    return 1;
}

s32 StateGameManager_Shutdown(void) {
    if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
        FileStreaming_ReleaseAllDataPacks(DATAPACK_INTERFACE, 1);
    }
    FileStreaming_HeartBeat();
    ShowStats_Release();
    return 1;
}

void StateGameManager_Release(void) {
    FileStreaming_ReleaseAllDataPacks(DATAPACK_MCP, 1);
}

/* The script of progression 'index', or of the running one during a progression. */
s32 StateGameManager_GetProgScript(u32 index) {
    if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
        if (g_GameManagerState.mcp != NULL) {
            return g_GameManagerState.mcp->currentProg->script;
        }
        return 0;
    }
    if (g_GameManagerState.mcp == NULL || index >= g_GameManagerState.mcp->numProgScripts) {
        return 0;
    }
    return g_GameManagerState.mcp->progScripts[index];
}

void StateGameManager_InterfaceHandler(InterfaceMessage *msg) {
    switch (msg->type) {
    case INTERFACE_MSG_DONE:
        if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
            StateManager_QueueChange(STATE_PROGRESSION);
        }
        g_bInterfacePlaying[0] = 0;
        break;
    }
}
