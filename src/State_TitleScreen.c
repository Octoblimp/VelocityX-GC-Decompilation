#include "common.h"
#include "GameSettings.h"
#include "ProcessManager.h"
#include "RandomNumberGenerator.h"
#include "StateGameManager.h"
#include "StateManager.h"
#include "TimeHandler.h"
#include "datapack.h"
#include "input.h"
#include "interface.h"

/* The title screen state: the front-end menus, and the attract-mode demo loop. */

typedef struct CameraManager {
    u8 pad000[0x640];
    u8 unk640;
} CameraManager;

/* The MCP's demo list, as the demo loop reads it. */
typedef struct DemoInfo {
    u8 random;          /* 0x0: pick the demos at random instead of in turn */
    u8 pad1[7];
    u32 *count;         /* 0x8 */
} DemoInfo;

typedef struct DemoMcp {
    u8 pad00[0x24];
    DemoInfo *info;     /* 0x24 */
} DemoMcp;

/* .sbss is laid out in reverse definition order (function statics count where their function is). */
u8 g_clearTextureCache;
s32 g_mainMenuFileID;
s32 g_gameDifficulty;   /* the difficulty to restore after a demo */
/* Defined at the end of the file, after TitleScreen_RunDemoLoop and its static. */
extern DataPack *g_pTitleDataPack;
extern u8 g_bPlayingFMV;
extern s32 g_pInterfaceScript;
extern char *g_mainMenuFile;

void Gfx_SetProjectionMatrix(f32 fov);
void Gfx_StateTextureBlendMode(s32 mode);
void Gfx_BeginScene(void);
void Gfx_EndScene(void);
void Gfx_FlipBuffers(void);
void Gfx_TextureManager_Init(void);
void GameSettings_ResetGame(void);
void GameSettings_ResetPlayerVehicleItem(void);
void ShowStats_Init(void);
void ShowStats_Release(void);
void ShowStats_StartFrame(void);
void ShowStats_BeginScene(void);
void SoundManager_Init(void);
void SoundManager_Heartbeat(void);
void ParticleManager_Init(void);
void ParticleManager_Heartbeat(void);
void ParticleManager_Render(void);
void ShaderHolder_Heartbeat(void);
void ThingManager_DARYL_Init(void);
void ThingManager_DARYL_Heartbeat(void);
void ThingManager_DARYL_Render(void);
void LidHandler_Init(void);
void LidHandler_Heartbeat(void);
void CameraManager_Init(void);
void CameraManager_Pause(s32 pause);
CameraManager *GetCameraManager(void);
void *CameraManager_GetNewCamera(void);
void ViewManager_SetCamera(void *camera, u32 view);
void ViewManager_PrepForRender(void);
void PlayerManager_Init(void);
void *PlayerManager_NewHumanPlayer(void);
void Grid_Init(f32 *min, f32 *max, s32 cellsX, s32 cellsZ, f32 unused);
void ProcessManager_Render(u32 all);
void InterfaceManager_ReleaseAllInterfaces(void);
void TextureManager_ReleaseCache(void);
void ShowStats_EndScene(void);
u8 IsLoadingThreadRunning(void);
void TitleScreen_Interface(InterfaceMessage *msg);

/* Sets up the title screen: clears the screen, starts the processes it needs, brings up the
   front-end interface (back where it was when returning from a movie) and a camera. Returns 0
   if the menu could not be loaded. */
/* Records which menu file (and its ID) the main menu should load. */
void StateTitleScreen_SetMenuFile(char *menuFile, s32 menuFileID) {
    g_mainMenuFile = menuFile;
    g_mainMenuFileID = menuFileID;
}

#pragma push
#pragma readonly_strings on

s32 StateTitleScreen_Init(s32 prevState) {
    void *camera;
    DataPack *dataPack;
    f32 gridMin[4] __attribute__((aligned(16)));
    f32 gridMax[4] __attribute__((aligned(16)));

    Gfx_SetProjectionMatrix(90.0f);
    Gfx_StateTextureBlendMode(2);
    /* clear both buffers */
    Gfx_BeginScene();
    Gfx_EndScene();
    Gfx_FlipBuffers();
    Gfx_BeginScene();
    Gfx_EndScene();
    Gfx_FlipBuffers();
    GameSettings_ResetGame();
    ShowStats_Init();
    Gfx_TextureManager_Init();
    StateGameManager_RefreshMCPTextures();

    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", NULL, TimeHandler_Heartbeat, NULL, 0);
    ProcessManager_Add("Input", Input_Init, Input_Heartbeat, NULL, 1);
    if (prevState != STATE_GAMEMANAGER && prevState != STATE_MOVIE) {
        ProcessManager_Add("SoundManager", SoundManager_Init, SoundManager_Heartbeat, NULL, 1);
    } else {
        /* sound is already running */
        ProcessManager_Add("SoundManager", NULL, SoundManager_Heartbeat, NULL, 1);
    }
    ProcessManager_Add("Interface", InterfaceManager_Init, InterfaceManager_Heartbeat,
                       InterfaceManager_Render, 1);
    ProcessManager_Add("Particle", ParticleManager_Init, ParticleManager_Heartbeat,
                       ParticleManager_Render, 0);
    ProcessManager_Add("Shader", NULL, ShaderHolder_Heartbeat, NULL, 0);
    ProcessManager_Add("ThingManager", ThingManager_DARYL_Init, ThingManager_DARYL_Heartbeat,
                       ThingManager_DARYL_Render, 0);
    ProcessManager_Add("Lid Handler", LidHandler_Init, LidHandler_Heartbeat, NULL, 1);

    switch (prevState) {
    case STATE_MOVIE:
        /* back from a movie: the menu is still loaded */
        DataPack_RefreshTextures(g_pTitleDataPack);
        InterfaceManager_Create(g_pInterfaceScript, 0, TitleScreen_Interface);
        g_bPlayingFMV = 0;
        g_pInterfaceScript = 0;
        break;
    default: {
        u32 script;
        if ((u32)g_mainMenuFile == 0) {
            return 0;
        }
        dataPack = FileStreaming_InitializeDataPack(
            FileStreaming_LoadDataPack(g_mainMenuFile, DATAPACK_INTERFACE, g_mainMenuFileID, 0),
            DATAPACK_INTERFACE, 1);
        g_pTitleDataPack = dataPack;
        if (dataPack == NULL) {
            return 0;
        }
        script = DataPack_GetScript(dataPack, g_mainMenuFileID);
        if (script == 0) {
            return 0;
        }
        InterfaceManager_Create(script, 0, TitleScreen_Interface);
        g_clearTextureCache = 0;
        if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
            /* back from a progression: keep the difficulty it was played at */
            GameSettings_SetCodeVariable(CODEVAR_DIFFICULTY, 0, g_gameDifficulty);
            GameSettings_SetCodeVariable(CODEVAR_PROGRESSION, 0, 0);
        }
    }
    }

    CameraManager_Init();
    CameraManager_Pause(1);
    PlayerManager_Init();
    PlayerManager_NewHumanPlayer();
    gridMin[2] = -500.0f;
    gridMin[1] = -500.0f;
    gridMin[0] = -500.0f;
    gridMax[2] = 500.0f;
    gridMax[1] = 500.0f;
    gridMax[0] = 500.0f;
    Grid_Init(gridMin, gridMax, 16, 16, -500.0f);
    if (GetCameraManager()->unk640 == 0) {
        camera = CameraManager_GetNewCamera();
    }
    ViewManager_SetCamera(camera, 0); /* camera is left unset if unk640 is set */
    GameSettings_ResetPlayerVehicleItem();
    return 1;
}
#pragma pop

/* Clears both frame buffers, then (unless a movie is about to play) releases the title
   screen's interfaces and data packs. */
s32 StateTitleScreen_Shutdown(void) {
    Gfx_BeginScene();
    Gfx_EndScene();
    Gfx_FlipBuffers();
    Gfx_BeginScene();
    Gfx_EndScene();
    Gfx_FlipBuffers();
    ShowStats_Release();
    if ((s8)g_bPlayingFMV == 0) {
        InterfaceManager_ReleaseAllInterfaces();
        FileStreaming_ReleaseAllDataPacks(1, 1);
        g_pTitleDataPack = NULL;
    }
    return 1;
}

/* Per-frame update and render of the title screen; drops the texture cache on the first
   frame. */
s32 StateTitleScreen_Heartbeat(void) {
    ShowStats_StartFrame();
    ViewManager_PrepForRender();
    ProcessManager_Heartbeat(0);
    ShowStats_BeginScene();
    ProcessManager_Render(1);
    Wheel_PlayAllAirborne();
    ShowStats_EndScene();
    if ((s8)g_clearTextureCache == 0) {
        TextureManager_ReleaseCache();
        g_clearTextureCache = 1;
    }
    return 1;
}

/* The title interface's handler: queues the state changes its screens ask for. */
void TitleScreen_Interface(InterfaceMessage *msg) {
    switch (msg->type) {
    case 0:
        break;
    case 6:
        msg->result = 4;
        break;
    case INTERFACE_MSG_DONE:
        if (GameSettings_GetCodeVariable(0x198, 0) != 0) {
            StateManager_QueueChange(STATE_PROGRESSION);
        }
        break;
    case 15:
        if ((s8)IsLoadingThreadRunning() != 0) {
            msg->result = 0xB;
        }
        break;
    case 9:
        StateManager_QueueChange(STATE_TITLESCREEN);
        break;
    case 17:
        /* play a movie: this word holds the interface script to come back to */
        g_pInterfaceScript = *(s32 *)&msg->lrCounter;
        g_bPlayingFMV = 1;
        msg->result = 4;
        break;
    default:
        break;
    }
}

/* Picks the next attract-mode demo (at random or in turn) and sets the game up to play it. */
void TitleScreen_RunDemoLoop(void) {
    static u32 progressionIndex;   /* the next demo when they are played in turn */
    DemoMcp *mcp;
    u32 demo;

    mcp = (DemoMcp *)GameSettings_GetMCP();
    if (mcp == NULL || mcp->info->count == NULL) {
        return;
    }
    if (mcp->info->random != 0) {
        demo = RandomNumberGenerator_GetRandomInteger(0, *mcp->info->count);
    } else {
        demo = progressionIndex++;
    }
    if (demo >= *mcp->info->count) {
        demo = 0;
        progressionIndex = 1;
    }
    if (demo < 6) {
        GameSettings_SetCodeVariable(0x12D, 0, 3);
    } else {
        GameSettings_SetCodeVariable(0x12D, 0, 2);
    }
    g_gameDifficulty = GameSettings_GetDifficulty();
    GameSettings_SetCodeVariable(0x198, 0, 1);
    GameSettings_SetCodeVariable(0x133, 0, 3);
    GameSettings_SetCodeVariable(0x131, 0, 1);
    GameSettings_SetCodeVariable(0xC8, 0, 3);
    StateProgressionManager_SetProgressionID(0, demo);
}

DataPack *g_pTitleDataPack;
u8 g_bPlayingFMV;
s32 g_pInterfaceScript;  /* the title interface to return to after a movie */
char *g_mainMenuFile;
