#include "StateGamePlay.h"
#include "GameSettings.h"
#include "ProcessManager.h"
#include "StateGameManager.h"
#include "StateManager.h"
#include "TimeHandler.h"
#include "datapack.h"
#include "input.h"
#include "interface.h"
#include "player.h"
#include "thing.h"
#include "world.h"

/* The gameplay state: sets up a level, runs it frame by frame (with the pause menu and
   the attract-mode demo), and tears it down again. Also handles interface packs started
   by triggers, and the Armageddon drop-ship selection screen. */

/* This file was built with read-only string literals and with register save/restore
   done by lmw/stmw. */
#pragma readonly_strings on
#pragma use_lmw_stmw on

#define THING_PLAYERSTART 0xB
#define THING_CAR         9
#define THING_PATH        0xA
#define THING_SPEAKER     0x10

#define CHEAT_WILDCARD    8
#define WILDCARD_SWAPPED  3    /* swapped for WILDCARD_CHEAT by CHEAT_WILDCARD */
#define WILDCARD_CHEAT    0x4D

#define RACK_WILDCARD     8    /* the car's wild card rack, among its slave things */

#define SOUND_SET_POSITION 0
#define SOUND_SET_PITCH    1
#define SOUND_SET_MIN      2
#define SOUND_SET_MAX      3
#define SOUND_SET_FOLLOW   5
#define SOUND_SET_SOUND    8

#define GAMEPLAY_CALLBACK_TITLE   1
#define GAMEPLAY_CALLBACK_RESTART 2
#define GAMEPLAY_CALLBACK_RESUME  3

/* Pause menu events. */
#define PAUSE_END_LEVEL_A 7
#define PAUSE_END_LEVEL_B 8
#define PAUSE_QUIT        9
#define PAUSE_RESTART     10
#define PAUSE_RESUME      16

#define ACTION_PAUSE  7
#define ACTION_RESUME 8

/* Drop-ship screen states, set by its handler. */
#define DROPSHIP_READY     4
#define DROPSHIP_CLOSED    12
#define DROPSHIP_SCROLLING 100
#define DROPSHIP_PULLED    101

/* Drop-ship screen events. */
#define DROPSHIP_PREV      1
#define DROPSHIP_NEXT      2
#define DROPSHIP_SELECT    5
#define DROPSHIP_HIDEWORLD 8
#define DROPSHIP_PULLEDBACK 9
#define DROPSHIP_PUSHEDIN  10

typedef struct Camera {
    Player *player;     /* 0x00 */
    u8 pad04[0x7C];
    Vec4 axes[3];       /* 0x80 */
} Camera;

/* Creation parameters of the things this file makes. */
typedef struct CarParams {
    Vec4 position;      /* 0x00 */
    Vec4 rotation;      /* 0x10 quaternion */
    Vec4 velocity;      /* 0x20 */
    VehicleConfig *vehicle; /* 0x30 */
    u32 unk34;
    u32 unk38;
    Player *player;     /* 0x3C */
} CarParams;

typedef struct PathParams {
    f32 position[4];    /* 0x00 */
    Vec4 velocity;      /* 0x10 */
    Vec4 angularVelocity; /* 0x20 */
    f32 rotation[4];    /* 0x30 quaternion */
    u32 model;          /* 0x40 */
    u32 pad44;
    f32 drawDistance;   /* 0x48: 0 = the model's own */
    u32 unk4C;
    u32 kind;           /* 0x50: PLACED_KIND_MOVER */
    f32 trackSpeed;     /* 0x54 */
    u32 pad58;
    u32 track;          /* 0x5C */
} PathParams;           /* the PhysicalObjectParams layout (THING_KIND_PHYSICAL_OBJECT) */

typedef struct SpeakerParams {
    Vec4 position;      /* 0x00 */
    u32 thing;          /* 0x10 */
    u8 unk14;
} SpeakerParams;

/* Arguments of the Action*ChangeMode actions. */
typedef struct ModeChange {
    s32 mode;
    s32 count;          /* targets that follow */
    void *target;
} ModeChange;

/* An interface pack started by ActionPlayInterfacePack. */
typedef struct InterfacePack {
    char *name;         /* 0x0 */
    u32 script;         /* 0x4 */
    u32 interface;      /* 0x8 */
} InterfacePack;

/* An action naming an interface pack: the script, then the pack name. */
typedef struct InterfacePackAction {
    u32 script;
    char name[1];
} InterfacePackAction;

void Geometry_Init(s8 clearAll);
void PlayerManager_Create(void);
void PlayerManager_Init(void);
void PlayerManager_Heartbeat(void);
void PlayerManager_Render_DEBUG(void);
void PlayerManager_Release(void);
Player *PlayerManager_NewHumanPlayer(void);
Player *PlayerManager_NewAIPlayer(AIPlayerParams *params);
s32 PlayerManager_PlayerCount(void);
s32 PlayerManager_PlayerHumanCount(void);
Player *PlayerManager_GetHumanPlayerByIndex(u8 index);
Player *PlayerManager_GetPlayerByIndex(u8 index);
void Player_SetName(Player *player, s32 number, char *name);
void Player_SetThing(Player *player, void *thing);
void Player_RefreshInterface(Player *player);
void PlayerHuman_SetControlBinding(Player *player, u8 *bindings);
void PlayerHuman_SetDefaultControls(Player *player, s32 profile);
void Gfx_SetEnviroMapMode(s32 mode);
void Gfx_StateTextureBlendMode(s32 mode);
void Gfx_SetProjectionMatrix(f32 fov);
void Gfx_SetCameraMatrix(void *a, void *b, void *c, void *d);
void Gfx_GetCameraPosition(f32 *pos);
void Gfx_ScreenOverlay(s32 *color, s32 overlay);
void Gfx_BeginScene(void);
void Gfx_EndScene(void);
void Gfx_FlipBuffers(void);
void Gfx_ClearScreen(void);
void CameraManager_Init(void);
void CameraManager_Pause(s8 pause);
void CameraManager_ReleaseAllEmitters(void);
void *CameraManager_GetNewCamera(void);
u32 CameraManager_GetActiveCameras(void);
Camera *CameraManager_GetCameraByIndex(u32 index);
Camera *CameraManager_GetCameraFromPlayer(Player *player);
void Camera_SetPlayer(void *camera, Player *player);
void ViewManager_Init(void);
void ViewManager_PrepForRender(void);
void ViewManager_SetCamera(void *camera, u32 view);
void ViewManager_EnableView(s32 view, s8 enable);
void ViewManager_SetSinglePlayer(void);
void ViewManager_SetTwoPlayerHorizontal(void);
void ViewManager_SetThreePlayer(void);
void ViewManager_SetFourPlayer(void);
void ShowStats_Init(void);
void ShowStats_StartFrame(void);
void ShowStats_BeginScene(void);
void ShowStats_Release(void);
void ProcessManager_Render(u32 all);
void ProcessManager_Release(const char *name);
void ShowStats_EndScene(void);
void ForceFeedback_Init(void);
void ForceFeedback_Heartbeat(void);
void Input_ForceFeedbackPause(u8 pause);
void ThingManager_DARYL_Init(void);
void ThingManager_DARYL_Heartbeat(void);
void ThingManager_DARYL_Render(void);
void ThingManager_DARYL_Release(void);
void *ThingManager_DARYL_CreateThing(s32 type, void *params);
void ThingManager_Invalidate(void *start, void *end);
u32 ThingManagerList_GetByType(void *list, s32 type);
void ParticleManager_Init(void);
void ParticleManager_Heartbeat(void);
void ParticleManager_Render(void);
void Trail_Init(void);
void Trail_Heartbeat(void);
void Trail_Render(void);
void LightHolder_Init(void);
void LightHolder_Heartbeat(void);
void LightHolder_Render(void);
void LightHolder_SetTexture(s32 texture);
s32 LightHolder_Add(void *light, WorldLight *tile, void *owner);
void FlashHolder_Init(void);
void FlashHolder_Heartbeat(void);
void FlashHolder_Render(void);
void CoronaHolder_Init(void);
void CoronaHolder_Heartbeat(void);
void CoronaHolder_Render(void);
void ShaderHolder_Heartbeat(void);
void LineManager_Init(void);
void LineManager_Heartbeat(void);
void LineManager_Render(void);
void SoundManager_Heartbeat(void);
void SoundManager_Pause(u8 pause);
s32 SoundManager_CreateSource(s32 keyed);
void SoundSource_Set(s32 source, s32 what, void *value);
void SoundSource_Play(s32 source);
void SongManager_StopBKSong(void);
extern void (*DestroyMusic)(void);
void LensFlare_Init(void);
void LensFlare_Render(void);
void GameRules_Init(void);
void GameRules_HeartBeat(void);
void Trigger_Heartbeat(void);
void Trigger_PauseTACSystem(s8 pause);
void Action_Heartbeat(void);
void TimerManager_Heartbeat(void);
void VertexColorSeqManager_Init(void);
void VertexColorSeqManager_Heartbeat(void);
void BulletHole_Init(void);
void BulletHole_Heartbeat(void);
void BulletHole_Render(void);
void LidHandler_Init(void);
void LidHandler_Heartbeat(void);
void VolumeManager_Initialize(void);
void LightManager_Initialize(void);
void Grid_Init(f32 *min, f32 *max, s32 cellsX, s32 cellsZ);
void Grid_Release(void);
void NavHolder_Init(u32 *nav);
void NavHolder_Release(void);
void MatrixCache_Init(void);
void MovieManager_Destroy(void);
void SetOrientation(f32 *m, f32 y, f32 x, f32 z);
void SubMatrixToQuaternion(f32 (*m)[4], Vec4 *q);
int WildCardRack_JettisonAll(void *rack);
void WildCardRack_Add(u32 rack, WildCardScript *item, s32 type);
s32 ActionVehicleChangeMode(ModeChange *args);
s32 ActionSpeakerChangeMode(ModeChange *args);
s32 ActionAirboxChangeMode(ModeChange *args);
s32 ActionNavPointChangeMode(ModeChange *args);
s32 ActionHUDChangeMode(s32 *args);
s32 ActionEndLevel(u32 *args);
void Wheel_PlayAllAirborne(void);
s8 IsLoadingThreadRunning(void);
void GSI_VehicleItemSelection(InterfaceMessage *msg);
f32 DropShip_GetLRTime(s32 id);
void DropShip_PullCameraForward(s32 id);
void DropShip_PullCameraBack(s32 id);
void DropShip_StartChildInterface(s32 id, u32 ship);
void DropShip_EndChildInterface(s32 id, u32 ship);
s8 DropShip_IsChildInterfaceReady(s32 id);
void DropShip_EndInterface(s32 id);
int sprintf(char *s, const char *fmt, ...);
int strcmp(const char *a, const char *b);

extern u32 g_pauseState;
extern u8 g_bFreezeWorld;
extern u32 g_StopInput;
extern Vec4 g_zeroVector;

s8 g_bRenderWorld = 1;
s32 g_aiNumber = 1;               /* names the AI players */
u32 g_pauseInterface = -1;
u32 g_dropShipMaxIndex = 6;
f32 g_dropShipLRTime = 7000.0f;   /* ms to scroll through every ship */
f32 g_dropShipPrevTarget = -1.0f; /* counter value a scroll left is heading for, -1: none */
f32 g_dropShipNextTarget[2] = {-1.0f}; /* only [0] is used */

f32 g_lastCamPos[4];
InterfacePack g_InterfacePackData[10];
InterfaceMessage g_CallBackData;

s32 g_targetGameState;
s8 g_bExitStateGamePlay;
InterfaceHandler g_handleInterfaceGP[2]; /* [0] gets the messages, [1] the updates */
u16 g_pausePendingAction;
u32 g_pauseActionArgs[2];
s8 g_dropShipActive;
s8 g_dropShipCameraMoving;
u16 g_dropShipPendingEvent;
s8 g_dropShipScrollingPrev;
s8 g_dropShipScrollingNext;
f32 g_LR_Counter;
f32 g_UD_Counter;
f32 g_LR_Max_Min;
f32 g_UD_Max_Min;
s32 g_LR_Direction;
s32 g_UD_Direction;
InterfaceHandler g_pCallBack;
Player *g_dropShipPlayer;
u32 g_dropShipIndex;
u32 g_NumInterfacesPlaying;
s8 g_bPauseForced;
s32 g_DemoModeNextCameraIndex;
u32 g_DemoModeSwitchVehicleTime;
u32 g_DemoModeSwitchCameraTime;
u32 g_DemoModeCurrentPlayer;
u32 g_DemoModeCounter;
s32 g_gamePlayCallback;

void ExitStateGamePlay(s32 state) {
    g_targetGameState = state;
    g_bExitStateGamePlay = 1;
}

s32 StateGamePlay_Init(void) {
    PathParams pathParams __attribute__((aligned(16)));
    CarParams carParams __attribute__((aligned(16)));
    f32 mtx[4][4] __attribute__((aligned(16)));
    SpeakerParams speakerParams __attribute__((aligned(16)));
    ModeChange vehicleMode;
    AIPlayerParams aiParams;
    ModeChange speakerMode;
    ModeChange mode;
    s32 viewForSlot[4];
    s32 demoView[4];
    Player *demoPlayers[4];
    char name[8];
    s8 humanSlotUsed[4] = {0, 0, 0, 0};
    s32 sound;

    g_gamePlayCallback = 0;
    g_DemoModeCurrentPlayer = 0;
    g_bExitStateGamePlay = 0;
    Geometry_Init(1);
    PlayerManager_Create();
    Gfx_SetEnviroMapMode(1);
    CameraManager_Init();
    ViewManager_Init();
    ShowStats_Init();
    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", NULL, TimeHandler_Heartbeat, NULL, 1);
    ProcessManager_Add("ForceFeedback", ForceFeedback_Init, ForceFeedback_Heartbeat, NULL, 1);
    ProcessManager_Add("Input", Input_Init, Input_Heartbeat, NULL, 1);
    ProcessManager_Add("Player", PlayerManager_Init, PlayerManager_Heartbeat, PlayerManager_Render_DEBUG, 0);
    ProcessManager_Add("Interface", InterfaceManager_Init, InterfaceManager_Heartbeat, InterfaceManager_Render, 1);
    ProcessManager_Add("ThingManager", ThingManager_DARYL_Init, ThingManager_DARYL_Heartbeat,
                       ThingManager_DARYL_Render, 1);
    ProcessManager_Add("World", NULL, FileStreaming_HeartBeatItems, World_Render, 0);
    ProcessManager_Add("Particle", ParticleManager_Init, ParticleManager_Heartbeat, ParticleManager_Render, 0);
    ProcessManager_Add("Trail", Trail_Init, Trail_Heartbeat, Trail_Render, 0);
    ProcessManager_Add("Light", LightHolder_Init, LightHolder_Heartbeat, LightHolder_Render, 0);
    ProcessManager_Add("Flash", FlashHolder_Init, FlashHolder_Heartbeat, FlashHolder_Render, 0);
    ProcessManager_Add("Corona", CoronaHolder_Init, CoronaHolder_Heartbeat, CoronaHolder_Render, 0);
    ProcessManager_Add("Shader", NULL, ShaderHolder_Heartbeat, NULL, 0);
    ProcessManager_Add("Line", LineManager_Init, LineManager_Heartbeat, LineManager_Render, 0);
    ProcessManager_Add("SoundManager", NULL, SoundManager_Heartbeat, NULL, 1);
    ProcessManager_Add("LensFlare", LensFlare_Init, NULL, LensFlare_Render, 0);
    ProcessManager_Add("Game Rules", GameRules_Init, GameRules_HeartBeat, NULL, 0);
    ProcessManager_Add("Triggers", NULL, Trigger_Heartbeat, NULL, 1);
    ProcessManager_Add("Actions", NULL, Action_Heartbeat, NULL, 0);
    ProcessManager_Add("Timers", NULL, TimerManager_Heartbeat, NULL, 0);
    ProcessManager_Add("VertexColorSeq", NULL, VertexColorSeqManager_Heartbeat, NULL, 0);
    ProcessManager_Add("BulletHoles", BulletHole_Init, BulletHole_Heartbeat, BulletHole_Render, 0);
    ProcessManager_Add("Timer", NULL, Timer_Heartbeat, NULL, 0);
    ProcessManager_Add("Lid Handler", LidHandler_Init, LidHandler_Heartbeat, NULL, 1);
    Gfx_StateTextureBlendMode(2);
    Gfx_SetProjectionMatrix(90.0f);
    Gfx_SetCameraMatrix(NULL, NULL, NULL, NULL);
    g_pauseState = 0;
    VertexColorSeqManager_Init();
    VolumeManager_Initialize();
    LightManager_Initialize();
    Grid_Init(g_worldData[0]->bounds->min, g_worldData[0]->bounds->max, 16, 16);
    NavHolder_Init(g_worldData[0]->nav);
    LightHolder_SetTexture((u16)g_worldData[0]->info->lightTexture);
    InterfaceManager_SetRadarBlip(g_worldData[0]->info->radarBlip);
    GameSettings_RestoreGameData();
    ThingManager_DARYL_CreateThing(THING_PLAYERSTART, NULL);

    /* the cars, human and AI */
    {
        u32 i = 0;
        VehiclePlacement *placement;

        while ((placement = World_GetTileCar(i)) != NULL) {
            if (placement->vehicle != NULL &&
                (placement->slot <= 4 || placement->aiFlags == 0 || placement->alwaysSpawn)) {
                Player *player;
                u32 wildCard;

                carParams.position = *(Vec4 *)placement->position;
                carParams.position.y += 10.0f;
                carParams.player = NULL;
                carParams.vehicle = placement->vehicle;
                carParams.velocity = g_zeroVector;
                if (placement->slot <= 4) {
                    placement->aiFlags = 0;
                }
                SetOrientation(mtx[0], placement->angles[1], placement->angles[0], placement->angles[2]);
                SubMatrixToQuaternion(mtx, &carParams.rotation);

                if (placement->slot <= 4 && GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) == 0) {
                    wildCard = GameSettings_GetCodeVariable(CODEVAR_WILDCARD, placement->slot);
                    if ((s32)(placement->slot - 1) < 4) {
                        player = PlayerManager_NewHumanPlayer();
                        if (placement->slot == 1) {
                            Player_SetName(player, 1, "Player 1");
                        } else if (placement->slot == 2) {
                            Player_SetName(player, 2, "Player 2");
                        } else if (placement->slot == 3) {
                            Player_SetName(player, 3, "Player 3");
                        } else if (placement->slot == 4) {
                            Player_SetName(player, 4, "Player 4");
                        }
                        humanSlotUsed[placement->slot - 1] = 1;
                        placement->car = ThingManager_DARYL_CreateThing(THING_CAR, &carParams);
                        Player_SetThing(player, placement->car);
                        placement->car->placement = placement;
                        player->placement = placement;
                        if (GameSettings_GetGameType() == GAMETYPE_STANDARD && wildCard == WILDCARD_SWAPPED &&
                            GameSettings_IsCheatEnabled(CHEAT_WILDCARD)) {
                            wildCard = WILDCARD_CHEAT;
                        }
                        if (wildCard != -1) {
                            WildCardScript *item = (WildCardScript *)DataPack_GetScript(
                                FileStreaming_InitializeDataPack(
                                    FileStreaming_LoadDataPack(g_worldData[0]->info->wildCardPack,
                                                               DATAPACK_WILDCARD, wildCard, 0),
                                    DATAPACK_WILDCARD, 1),
                                wildCard);
                            if (item != NULL) {
                                u32 rack = ThingManagerList_GetByType(placement->car->slaves, RACK_WILDCARD);
                                WildCardRack_JettisonAll((void *)rack);
                                WildCardRack_Add(rack, item, item->info->type);
                            }
                        }
                    }
                } else {
                    s32 difficulty = GameSettings_GetDifficulty();
                    u32 script = 0;

                    /* the placement's script for the difficulty, else the vehicle's */
                    if (difficulty == GAME_DIFFICULTY_EASY) {
                        if (placement->aiScripts[0] != 0) {
                            script = placement->aiScripts[0];
                        } else if (carParams.vehicle->aiScripts[0] != 0) {
                            script = carParams.vehicle->aiScripts[0];
                        }
                    } else if (difficulty == GAME_DIFFICULTY_MEDIUM) {
                        if (placement->aiScripts[1] != 0) {
                            script = placement->aiScripts[1];
                        } else if (carParams.vehicle->aiScripts[0] != 0) {
                            script = carParams.vehicle->aiScripts[1];
                        }
                    } else if (difficulty == GAME_DIFFICULTY_HARD) {
                        if (placement->aiScripts[2] != 0) {
                            script = placement->aiScripts[2];
                        } else if (carParams.vehicle->aiScripts[0] != 0) {
                            script = carParams.vehicle->aiScripts[2];
                        }
                    } else if (difficulty == GAME_DIFFICULTY_VERY_HARD) {
                        if (placement->aiScripts[3] != 0) {
                            script = placement->aiScripts[3];
                        } else if (carParams.vehicle->aiScripts[0] != 0) {
                            script = carParams.vehicle->aiScripts[3];
                        }
                    }
                    /* else the vehicle's first one there is */
                    if (script == 0) {
                        if (carParams.vehicle->aiScripts[0] != 0) {
                            script = carParams.vehicle->aiScripts[0];
                        } else if (carParams.vehicle->aiScripts[1] != 0) {
                            script = carParams.vehicle->aiScripts[1];
                        } else if (carParams.vehicle->aiScripts[2] != 0) {
                            script = carParams.vehicle->aiScripts[2];
                        } else {
                            script = carParams.vehicle->aiScripts[3];
                        }
                    }
                    aiParams.script = script;
                    aiParams.kind = AI_KIND_CAR;
                    aiParams.flags = placement->aiFlags;
                    aiParams.range1 = placement->aiRange1 * placement->aiRange1;
                    aiParams.range2 = placement->aiRange2 * placement->aiRange2;
                    player = PlayerManager_NewAIPlayer(&aiParams);
                    if (player == NULL) {
                        i++;
                        continue;
                    }
                    player->vehicle = carParams.vehicle;
                    sprintf(name, "AI %d", g_aiNumber++);
                    Player_SetName(player, -1, name);
                    placement->car = ThingManager_DARYL_CreateThing(THING_CAR, &carParams);
                    Player_SetThing(player, placement->car);
                    placement->car->placement = placement;
                    player->placement = placement;
                    if (placement->wildCard != NULL) {
                        u32 rack = ThingManagerList_GetByType(placement->car->slaves, RACK_WILDCARD);
                        WildCardRack_JettisonAll((void *)rack);
                        WildCardRack_Add(rack, placement->wildCard, placement->wildCard->info->type);
                    }
                }
                vehicleMode.mode = placement->mode;
                vehicleMode.count = 1;
                vehicleMode.target = placement;
                ActionVehicleChangeMode(&vehicleMode);
            }
            i++;
        }
    }

    /* the sounds */
    {
        u32 i = 0;
        WorldSpeaker *speaker;

        while ((speaker = World_GetTileSpeaker(i)) != NULL) {
            s32 source = SoundManager_CreateSource(1);

            sound = speaker->sound->sound;
            SoundSource_Set(source, SOUND_SET_SOUND, &sound);
            SoundSource_Set(source, SOUND_SET_FOLLOW, speaker);
            switch (speaker->sound->type) {
            case 0:
                SoundSource_Set(source, SOUND_SET_MIN, &speaker->sound->range[0]);
                SoundSource_Set(source, SOUND_SET_MAX, &speaker->sound->range[1]);
                SoundSource_Set(source, SOUND_SET_POSITION, &speaker->sound->volume);
                break;
            case 1:
            case 2:
            case 3:
                break;
            }
            SoundSource_Set(source, SOUND_SET_PITCH, &speaker->sound->pitch);
            SoundSource_Play(source);
            speakerMode.mode = speaker->mode;
            speakerMode.count = 1;
            speakerMode.target = speaker;
            ActionSpeakerChangeMode(&speakerMode);
            if (speaker->thing != 0) {
                speakerParams.unk14 = 0;
                speakerParams.position = *(Vec4 *)speaker->position;
                speakerParams.thing = speaker->thing;
                ThingManager_DARYL_CreateThing(THING_SPEAKER, &speakerParams);
            }
            i++;
        }
    }

    /* the lights */
    {
        u32 i = 0;
        WorldLight *light;

        while ((light = World_GetTileLight(i)) != NULL) {
            LightHolder_Add(light->light, light, NULL);
            i++;
        }
    }

    /* the paths */
    {
        u32 i = 0;
        WorldPath *path;

        while ((path = World_GetTilePath(i)) != NULL) {
            f32 f;

            if (path->enabled == 0) {
                i++;
                continue;
            }
            f = 0.0f;
            pathParams.unk4C = 0;
            pathParams.kind = 1;
            pathParams.position[0] = f;
            pathParams.position[1] = f;
            pathParams.position[2] = f;
            pathParams.model = path->model;
            if (path->hasDrawDistance) {
                f = path->drawDistance;
            }
            pathParams.drawDistance = f;
            pathParams.rotation[3] = 1.0f;
            pathParams.rotation[0] = 0.0f;
            pathParams.rotation[1] = 0.0f;
            pathParams.rotation[2] = 0.0f;
            pathParams.angularVelocity = g_zeroVector;
            pathParams.velocity = g_zeroVector;
            pathParams.track = path->track;
            pathParams.trackSpeed = path->trackSpeed;
            path->thing = ThingManager_DARYL_CreateThing(THING_PATH, &pathParams);
            i++;
            ((Thing *)path->thing)->placement = path;
        }
    }

    /* the volumes, and every other nav point */
    {
        u32 i = 0;
        WorldVolume *volume;
        NavPointList *nav;

        while ((volume = World_GetVolume(i)) != NULL) {
            mode.mode = volume->mode;
            mode.count = 1;
            mode.target = volume;
            ActionAirboxChangeMode(&mode);
            i++;
        }
        nav = World_GetNavHolder();
        for (i = 0; i < nav->count; i += 2) {
            mode.mode = nav->points[i].enabled;
            mode.count = 1;
            mode.target = &nav->points[i];
            ActionNavPointChangeMode(&mode);
        }
    }

    if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) == 0) {
        /* split the screen between the human players, in slot order */
        u8 numHumans = PlayerManager_PlayerHumanCount();
        s32 view = 1;
        u32 i;

        if (humanSlotUsed[0]) {
            viewForSlot[0] = view++;
        }
        if (humanSlotUsed[1]) {
            viewForSlot[1] = view++;
        }
        if (humanSlotUsed[2]) {
            viewForSlot[2] = view++;
        }
        if (humanSlotUsed[3]) {
            viewForSlot[3] = view;
        }
        switch (numHumans) {
        case 1:
            break;
        case 2:
            ViewManager_SetTwoPlayerHorizontal();
            break;
        case 3:
            ViewManager_SetThreePlayer();
            break;
        case 4:
            ViewManager_SetFourPlayer();
            break;
        }
        for (i = 0; i < numHumans; i++) {
            Player *player = PlayerManager_GetHumanPlayerByIndex(i);
            void *camera = CameraManager_GetNewCamera();

            player->view = viewForSlot[player->playerNumber - 1];
            Camera_SetPlayer(camera, player);
            if (player->view == 1) {
                if (numHumans > 1) {
                    ViewManager_SetCamera(camera, 1);
                    ViewManager_EnableView(1, 1);
                }
            } else if (player->view == 2) {
                ViewManager_SetCamera(camera, 2);
                ViewManager_EnableView(2, 1);
            } else if (player->view == 3) {
                ViewManager_SetCamera(camera, 3);
                ViewManager_EnableView(3, 1);
            } else if (player->view == 4) {
                ViewManager_SetCamera(camera, 4);
                ViewManager_EnableView(4, 1);
            }
        }
    } else {
        /* demo mode: show the cars placed for players */
        u32 n = 0;
        u32 i;
        MCP *mcp = GameSettings_GetMCP();
        World *world = g_worldData[0];

        for (i = 0; i < world->numPlacements; i++) {
            VehiclePlacement *placement = &world->placements[i];

            if (placement->vehicle != NULL && placement->slot <= 4 && placement->car != NULL) {
                demoView[n] = n;
                demoPlayers[n] = world->placements[i].car->player;
                n++;
            }
        }
        switch (n) {
        case 1:
            break;
        case 2:
            ViewManager_SetTwoPlayerHorizontal();
            break;
        case 3:
            ViewManager_SetThreePlayer();
            break;
        case 4:
            ViewManager_SetFourPlayer();
            break;
        }
        for (i = 0; i < n; i++) {
            Player *player = demoPlayers[i];
            void *camera = CameraManager_GetNewCamera();

            player->view = demoView[i] + 1;
            Camera_SetPlayer(camera, player);
            if (player->view == 1) {
                if (n > 1) {
                    ViewManager_SetCamera(camera, 1);
                    ViewManager_EnableView(1, 1);
                }
            } else if (player->view == 2) {
                ViewManager_SetCamera(camera, 2);
                ViewManager_EnableView(2, 1);
            } else if (player->view == 3) {
                ViewManager_SetCamera(camera, 3);
                ViewManager_EnableView(3, 1);
            } else if (player->view == 4) {
                ViewManager_SetCamera(camera, 4);
                ViewManager_EnableView(4, 1);
            }
        }
        for (i = 0; i < n; i++) {
            Player_RefreshInterface(demoPlayers[i]);
        }
        {
            u32 demoTime;

            if (mcp != NULL) {
                demoTime = mcp->currentProg->demoTime;
            } else {
                demoTime = 60;
            }
            g_DemoModeCounter = demoTime;
            g_DemoModeSwitchCameraTime = demoTime - 10000;
            g_DemoModeSwitchVehicleTime = demoTime - 8000;
        }
    }
    World_InitTeleporters();
    SetPlayerControls();
    GameSettings_RestorePlayerStats();
    return 1;
}

/* Gives each human player their saved controller layout and rumble setting. */
void SetPlayerControls(void) {
    MCP *mcp = GameSettings_GetMCP();
    u32 i;
    u8 numHumans = PlayerManager_PlayerHumanCount();

    for (i = 0; i < numHumans; i++) {
        Player *player = PlayerManager_GetHumanPlayerByIndex(i);
        u8 *settings = GameSettings_GetControllerSettings(player->playerNumber);

        if (mcp != NULL && mcp->numControlProfiles != 0) {
            if (settings[1] >= mcp->numControlProfiles) {
                settings[1] = 0;
            }
            PlayerHuman_SetControlBinding(player, (*mcp->controlProfiles[settings[1]])->bindings);
        } else {
            PlayerHuman_SetDefaultControls(player, settings[1]);
        }
        Input_SetForceFeedbackActive(player->inputPort, settings[0]);
    }
}

s32 StateGamePlay_Heartbeat(void) {
    s8 forced;
    u32 port;
    u32 key;
    s8 pause;
    s8 loading;
    s32 overlay[2];

    pause = 0;
    forced = 0;
    ShowStats_StartFrame();
    Gfx_SetCameraMatrix(g_lastCamPos, NULL, NULL, NULL);
    ProcessManager_Heartbeat(g_pauseState);
    ViewManager_PrepForRender();
    Gfx_GetCameraPosition(g_lastCamPos);

    if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) == 0) {
        u32 i;
        u8 numHumans = PlayerManager_PlayerHumanCount();
        u32 value;

        for (i = 0; i < numHumans; i++) {
            Player *player = PlayerManager_GetHumanPlayerByIndex(i);

            if (Input_KeyPress(player->inputPort, KEY_START)) {
                port = player->inputPort;
                pause = 1;
                break;
            }
        }
        if (GameSettings_GetCodeVariable(CODEVAR_FOCUS, 0) == 0) {
            port = 0;
            pause = 1;
        }
        if (g_StopInput) {
            port = 0;
            pause = 1;
        }
        value = GameSettings_GetCodeVariable(CODEVAR_PAUSE, 0);
        if (value) {
            port = value - 1;
            pause = 1;
            forced = 1;
        }
        if (pause && GameSettings_GetCodeVariable(CODEVAR_PAUSABLE, 0)) {
            if (g_pauseState == 0 && g_worldData[0]->info->pauseMenu) {
                g_pauseState = 1;
                StateGamePlay_Pause(1);
                g_bFreezeWorld = 1;
                g_bPauseForced = forced;
                g_pauseInterface = InterfaceManager_Create(g_worldData[0]->info->pauseMenu, 0, GamePlay_Interface);
                InterfaceManager_SetInput(g_pauseInterface, port);
                GameSettings_SetCodeVariable(CODEVAR_PAUSE_PORT, 0, port + 1);
            } else if (g_worldData[0]->info->pauseMenu && forced && !g_bPauseForced) {
                /* a forced pause replaces the player's pause menu */
                u32 pausePort = GameSettings_GetCodeVariable(CODEVAR_PAUSE_PORT, 0) - 1;

                g_bPauseForced = forced;
                InterfaceManager_ReleaseAllUnpausedInterfaces();
                g_pauseInterface = InterfaceManager_Create(g_worldData[0]->info->pauseMenu, 0, GamePlay_Interface);
                InterfaceManager_SetInput(g_pauseInterface, pausePort);
            }
            Wheel_PlayAllAirborne();
        } else if (!forced) {
            g_bPauseForced = 0;
        }
        if (g_pauseState != 0) {
            if (forced) {
                InterfaceManager_SetInput(g_pauseInterface, -2);
            } else {
                u32 pausePort = GameSettings_GetCodeVariable(CODEVAR_PAUSE_PORT, 0) - 1;

                InterfaceManager_SetInput(g_pauseInterface, pausePort);
            }
        }
    } else {
        /* demo mode: cycle the cars and camera views, and end on timeout or any key */
        u32 counter = g_DemoModeCounter;

        g_DemoModeCounter = counter > (u32)g_iDeltaTimeMS[0] ? counter - g_iDeltaTimeMS[0] : 0;
        if (g_DemoModeCounter < g_DemoModeSwitchVehicleTime && CameraManager_GetActiveCameras() == 1) {
            Player *player;
            Camera *camera;

            g_DemoModeSwitchVehicleTime = g_DemoModeCounter - 8000;
            if ((s32)g_DemoModeSwitchVehicleTime < 0) {
                g_DemoModeSwitchVehicleTime = 0;
            }
            g_DemoModeCurrentPlayer++;
            if (g_DemoModeCurrentPlayer >= (u8)PlayerManager_PlayerCount()) {
                g_DemoModeCurrentPlayer = 0;
            }
            player = PlayerManager_GetPlayerByIndex(g_DemoModeCurrentPlayer);
            camera = CameraManager_GetCameraByIndex(0);
            if (camera->player != NULL && camera->player->interfaceId < 0xFFFFFFFF) {
                InterfaceManager_ReleaseInterface(camera->player->interfaceId);
                camera->player->interfaceId = -1;
            }
            Camera_SetPlayer(camera, player);
        }
        if (g_DemoModeCounter < g_DemoModeSwitchCameraTime) {
            u32 i;
            u8 numPlayers;

            g_DemoModeSwitchCameraTime = g_DemoModeCounter - 10000;
            if ((s32)g_DemoModeSwitchCameraTime < 0) {
                g_DemoModeSwitchCameraTime = 0;
            }
            numPlayers = PlayerManager_PlayerCount();
            for (i = 0; i < numPlayers; i++) {
                Player *player = PlayerManager_GetPlayerByIndex(i);

                player->viewIndex = g_DemoModeNextCameraIndex++;
            }
        }
        if (!g_DemoModeCounter) {
            g_targetGameState = STATE_GAMEMANAGER;
            g_bExitStateGamePlay = 1;
        } else {
            for (key = 0; key < 20; key++) {
                if (Input_KeyPress(-1, key)) {
                    g_targetGameState = STATE_GAMEMANAGER;
                    g_bExitStateGamePlay = 1;
                }
            }
        }
    }

    ShowStats_BeginScene();
    ProcessManager_Render(g_bRenderWorld);
    if (g_pauseState != 0) {
        overlay[1] = 0;
        overlay[0] = 0;
        Gfx_ScreenOverlay(overlay, 0);
    }
    ShowStats_EndScene();
    if (g_bExitStateGamePlay && !(loading = IsLoadingThreadRunning())) {
        StateManager_QueueChange(g_targetGameState);
    }

    switch (g_gamePlayCallback) {
    case 0:
        break;
    case GAMEPLAY_CALLBACK_TITLE:
        g_targetGameState = STATE_TITLESCREEN;
        g_bExitStateGamePlay = 1;
        break;
    case GAMEPLAY_CALLBACK_RESTART:
        g_targetGameState = STATE_GAMEPLAY;
        g_bExitStateGamePlay = 1;
        break;
    case GAMEPLAY_CALLBACK_RESUME:
        g_gamePlayCallback = 0;
        g_pauseState = 0;
        StateGamePlay_Pause(0);
        if (g_pauseInterface < 0xFFFFFFFF) {
            InterfaceManager_ReleaseInterface(g_pauseInterface);
        }
        GameSettings_SetCodeVariable(CODEVAR_PAUSE_PORT, 0, 0);
        g_bFreezeWorld = 0;
        break;
    }
    return 1;
}

void StateGamePlay_Pause(s32 pause) {
    CameraManager_Pause(pause);
    pause = (u8)pause;
    SoundManager_Pause(pause);
    Input_ForceFeedbackPause(pause);
    InterfaceManager_PauseAllInterface(pause);
    g_bFreezeWorld = 1;
}

s32 StateGamePlay_Shutdown(void) {
    Trigger_PauseTACSystem(1);
    while (IsLoadingThreadRunning()) {
    }
    g_iTimeShift = 0;
    /* two blank frames */
    Gfx_BeginScene();
    Gfx_EndScene();
    Gfx_FlipBuffers();
    Gfx_BeginScene();
    Gfx_EndScene();
    Gfx_FlipBuffers();
    NavHolder_Release();
    CameraManager_ReleaseAllEmitters();
    ThingManager_DARYL_Release();
    MatrixCache_Init();
    Grid_Release();
    DestroyMusic();
    SongManager_StopBKSong();
    MovieManager_Destroy();
    ShowStats_Release();
    PlayerManager_Release();
    Trigger_PauseTACSystem(0);
    World_Unload();
    ViewManager_SetSinglePlayer();
    GameSettings_SetCodeVariable(CODEVAR_PAUSABLE, 0, 1);
    g_bFreezeWorld = 0;
    Gfx_ClearScreen();
    return 1;
}

/* The pause menu's handler. */
void GamePlay_Interface(InterfaceMessage *msg) {
    switch (msg->type) {
    case INTERFACE_MSG_START:
        GamePlay_Startup();
        if (g_handleInterfaceGP[0] != NULL) {
            g_handleInterfaceGP[0](msg);
        }
        break;
    case 1:
        if (g_handleInterfaceGP[1] != NULL) {
            g_handleInterfaceGP[1](msg);
        }
        break;
    case 2:
    default:
        if (g_handleInterfaceGP[0] != NULL) {
            g_handleInterfaceGP[0](msg);
        }
        break;
    }
}

void GamePlay_Startup(void) {
    g_handleInterfaceGP[0] = GamePlay_PauseOptions_HandleInput;
    g_handleInterfaceGP[1] = NULL;
}

/* Remembers the option picked in the pause menu, and carries it out when the menu closes. */
void GamePlay_PauseOptions_HandleInput(InterfaceMessage *msg) {
    u16 pending;

    switch (msg->type) {
    case INTERFACE_MSG_START:
        g_pausePendingAction = 0xFFFF;
        break;
    case PAUSE_END_LEVEL_A:
        g_pauseActionArgs[0] = 4;
        g_pauseActionArgs[1] = msg->event;
        msg->result = 4;
        g_pausePendingAction = PAUSE_END_LEVEL_A;
        break;
    case PAUSE_END_LEVEL_B:
        g_pauseActionArgs[0] = 5;
        g_pauseActionArgs[1] = msg->event;
        msg->result = 4;
        g_pausePendingAction = PAUSE_END_LEVEL_B;
        break;
    case PAUSE_QUIT:
        msg->result = 4;
        g_pausePendingAction = PAUSE_QUIT;
        break;
    case PAUSE_RESTART:
        msg->result = 4;
        g_pausePendingAction = PAUSE_RESTART;
        break;
    case PAUSE_RESUME:
        msg->result = 4;
        g_pausePendingAction = PAUSE_RESUME;
        break;
    case INTERFACE_MSG_DONE:
        pending = g_pausePendingAction;
        switch (pending) {
        case PAUSE_END_LEVEL_A:
        case PAUSE_END_LEVEL_B:
            ActionEndLevel(g_pauseActionArgs);
            break;
        case PAUSE_QUIT:
            g_targetGameState = STATE_TITLESCREEN;
            g_bExitStateGamePlay = 1;
            break;
        case PAUSE_RESTART:
            StateProgressionManager_RestartCurrentLevel();
            break;
        case PAUSE_RESUME:
            g_gamePlayCallback = GAMEPLAY_CALLBACK_RESUME;
            break;
        }
        break;
    }
}

/* The pause and resume actions. */
s32 ActionPauseGame(u32 *action) {
    u32 type = *action;

    if (type == ACTION_PAUSE) {
        g_pauseState = 1;
        CameraManager_Pause(1);
        SoundManager_Pause(1);
        Input_ForceFeedbackPause(1);
        InterfaceManager_PauseAllInterface(1);
        g_bFreezeWorld = 1;
    } else if (type == ACTION_RESUME) {
        Player *player;
        u8 numHumans;
        u32 i;
        MCP *mcp;
        u8 *settings;

        g_gamePlayCallback = 0;
        g_pauseState = 0;
        CameraManager_Pause(0);
        SoundManager_Pause(0);
        Input_ForceFeedbackPause(0);
        InterfaceManager_PauseAllInterface(0);
        g_bFreezeWorld = 1;
        /* the controls may have been changed in the pause menu */
        mcp = GameSettings_GetMCP();
        numHumans = PlayerManager_PlayerHumanCount();
        for (i = 0; i < numHumans; i++) {
            player = PlayerManager_GetHumanPlayerByIndex(i);
            settings = GameSettings_GetControllerSettings(player->playerNumber);
            if (mcp != NULL && mcp->numControlProfiles != 0) {
                if (settings[1] >= mcp->numControlProfiles) {
                    settings[1] = 0;
                }
                PlayerHuman_SetControlBinding(player, (*mcp->controlProfiles[settings[1]])->bindings);
            } else {
                PlayerHuman_SetDefaultControls(player, settings[1]);
            }
            Input_SetForceFeedbackActive(player->inputPort, settings[0]);
        }
    }
    return 1;
}

static inline s32 StateGamePlay_PackHasEnded(InterfacePackAction *action) {
    InterfacePack *pack = g_InterfacePackData;
    u32 script = action->script;
    u32 i = 0;

    while (i < g_NumInterfacesPlaying) {
        if (script == pack->script && strcmp(pack->name, action->name) == 0) {
            return 0;
        }
        pack++;
        i++;
    }
    return 1;
}

/* Trigger: true once the interface pack has ended. */
s32 TriggerInterfacePackEnd(InterfacePackAction *action) {
    return StateGamePlay_PackHasEnded(action);
}

s32 ActionPlayInterfacePack(InterfacePackAction *action) {
    s32 script = action->script;
    s32 ret;
    DataPack *pack;
    u32 interface;

    pack = FileStreaming_InitializeDataPack(FileStreaming_GetPackID(action->name, DATAPACK_INTERFACE, script),
                                            DATAPACK_INTERFACE, 1);
    if (pack == NULL) {
        ret = 0;
    } else if ((interface = DataPack_GetScript(pack, script)) == 0) {
        ret = 0;
    } else {
        g_InterfacePackData[g_NumInterfacesPlaying].name = action->name;
        g_InterfacePackData[g_NumInterfacesPlaying].script = script;
        interface = InterfaceManager_Create(interface, 0, InterfaceDataPackRouter);
        g_InterfacePackData[g_NumInterfacesPlaying].interface = interface;
        g_NumInterfacesPlaying++;
        ret = 1;
    }
    return ret;
}

static inline s32 StateGamePlay_EndPack(InterfacePackAction *action) {
    u32 i = 0;
    InterfacePack *pack = g_InterfacePackData;
    u32 last;

    while (i < g_NumInterfacesPlaying) {
        if (action->script == pack->script && strcmp(pack->name, action->name) == 0) {
            InterfacePack *p;

            InterfaceManager_EndInterface(g_InterfacePackData[i].interface);
            p = &g_InterfacePackData[i];
            last = g_NumInterfacesPlaying - 1;
            for (; i < last; i++) {
                p[0] = p[1];
                p++;
            }
            g_NumInterfacesPlaying--;
            return 1;
        }
        pack++;
        i++;
    }
    return 0;
}

s32 ActionEndInterfacePack(InterfacePackAction *action) {
    return StateGamePlay_EndPack(action);
}

/* Forgets an interface pack that has finished by itself. */
void InterfaceHasEnded(u32 interface) {
    InterfacePack *packs = g_InterfacePackData;
    u32 i;

    for (i = 0; i < g_NumInterfacesPlaying; i++) {
        if (interface == packs[i].interface) {
            u32 last = g_NumInterfacesPlaying - 1;

            for (; i < last; i++) {
                packs[i] = packs[i + 1];
            }
            g_NumInterfacesPlaying--;
        }
    }
}

/* The handler of interface packs: hands vehicle selection over to the game type's screen. */
void InterfaceDataPackRouter(InterfaceMessage *msg) {
    switch (msg->event) {
    case 0:
        InterfaceManager_SetCallBackRoutine(msg->id, NULL);
        break;
    case 1:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
        break;
    case 2:
        if (GameSettings_GetGameType() == GAMETYPE_STANDARD) {
            GSI_VehicleItemSelection(msg);
            InterfaceManager_SetCallBackRoutine(msg->id, GSI_VehicleItemSelection);
        } else if (GameSettings_GetGameType() == GAMETYPE_ARMAGEDDON) {
            ArmageddonDropShip(msg);
            InterfaceManager_SetCallBackRoutine(msg->id, ArmageddonDropShip);
        } else {
            InterfaceManager_SetCallBackRoutine(msg->id, NULL);
        }
        break;
    default:
        InterfaceManager_SetCallBackRoutine(msg->id, NULL);
        break;
    }
}

/* The Armageddon drop-ship screen: a carousel of the ships player 1 can start in. The
   camera pulls back before each scroll and pushes in again after it. */
void ArmageddonDropShip(InterfaceMessage *msg) {
    VehiclePlacement *placement = NULL;
    u32 offset;
    World *world = (World *)g_worldData[0]; /* the redundant cast changes register allocation */
    char *packName;
    u32 i;
    register f32 time;

    /* find player 1's placement (0x35: VehiclePlacement.slot, read by byte offset in the
       original) */
    for (i = 0, offset = 0; i < world->numPlacements; offset += sizeof(VehiclePlacement), i++) {
        if (((u8 *)world->placements)[offset + 0x35] == 1) {
            placement = &world->placements[i];
            break;
        }
    }

    if (msg->type == INTERFACE_MSG_DONE) {
        g_pauseState = 0;
        g_bRenderWorld = 1;
        CameraManager_Pause(0);
        SoundManager_Pause(0);
        Input_ForceFeedbackPause(0);
        InterfaceManager_PauseAllInterface(0);
        g_bFreezeWorld = 1;
        return;
    }
    if (msg->type == DROPSHIP_READY) {
        g_dropShipActive = 1;
        DropShip_PullCameraForward(msg->id);
        g_dropShipCameraMoving = 1;
        return;
    }
    if (msg->type == INTERFACE_MSG_START) {
        Vec4 forward __attribute__((aligned(16)));
        Vec4 up __attribute__((aligned(16)));
        Vec4 right __attribute__((aligned(16)));
        Camera *camera;
        u32 packID;
        DataPack *pack;

        packName = world->info->vehiclePack;
        g_pauseState = 1;
        g_bRenderWorld = 0;
        CameraManager_Pause(1);
        SoundManager_Pause(1);
        Input_ForceFeedbackPause(1);
        InterfaceManager_PauseAllInterface(1);
        g_bFreezeWorld = 1;
        SoundManager_Pause(0);
        InterfaceManager_PauseInterface(0, msg->id);
        InterfaceManager_SetInfoCallBackRoutine(msg->id, ArmageddonDropShipInfo);
        InterfaceInputAnimator_Initialize();
        g_dropShipPlayer = placement->car->player;
        forward.x = 0.0f;
        forward.y = 0.0f;
        forward.z = 1.0f;
        up.x = 0.0f;
        up.y = 1.0f;
        up.z = 0.0f;
        right.x = 1.0f;
        right.y = 0.0f;
        right.z = 0.0f;
        camera = CameraManager_GetCameraFromPlayer(g_dropShipPlayer);
        camera->axes[0] = forward;
        camera->axes[1] = up;
        camera->axes[2] = right;
        g_dropShipNextTarget[0] = -1.0f;
        g_dropShipPrevTarget = -1.0f;
        g_dropShipActive = 0;
        g_dropShipCameraMoving = 0;
        g_dropShipScrollingPrev = 0;
        g_dropShipScrollingNext = 0;
        g_dropShipLRTime = DropShip_GetLRTime(msg->id);
        DropShip_StartChildInterface(msg->id, -1);
        /* start on the ship chosen last time */
        g_dropShipIndex = placement->vehicleIndex;
        if (g_dropShipIndex > g_dropShipMaxIndex) {
            g_dropShipIndex = 0;
        }
        time = (f32)g_dropShipIndex / (f32)(g_dropShipMaxIndex + 1);
        time *= g_dropShipLRTime;
        InterfaceInputAnimator_Count(0, 0, time);
        InterfaceInputAnimator_SetCounter(0, time);
        /* the things of the ship the car had are no longer wanted */
        packID = FileStreaming_GetPackID(packName, DATAPACK_CAR, placement->vehicleIndex);
        if (packID != 0xFFFFFFFF) {
            pack = FileStreaming_InitializeDataPack(packID, DATAPACK_CAR, 1);
            if (pack != NULL) {
                ThingManager_Invalidate(pack->data, pack->data + pack->size);
                FileStreaming_ReleaseDataPack(packID, DATAPACK_CAR);
            }
        }
        return;
    }
    if (msg->type == DROPSHIP_CLOSED) {
        return;
    }

    switch (msg->event) {
    case DROPSHIP_HIDEWORLD:
        g_bRenderWorld = 0;
        break;
    case DROPSHIP_PULLEDBACK:
        /* carry out the event that pulled the camera back */
        g_dropShipCameraMoving = 0;
        msg->type = DROPSHIP_PULLED;
        msg->event = g_dropShipPendingEvent;
        ArmageddonDropShip(msg);
        break;
    case DROPSHIP_PUSHEDIN:
        DropShip_StartChildInterface(msg->id, g_dropShipIndex + 1);
        g_dropShipCameraMoving = 0;
        break;
    case DROPSHIP_PREV:
        time = InterfaceInputAnimator_GetLRCounter();
        if (!g_dropShipActive || g_dropShipCameraMoving || g_dropShipScrollingNext) {
            break;
        }
        g_dropShipNextTarget[0] = -1.0f;
        if (-1.0f != g_dropShipPrevTarget && time != g_dropShipPrevTarget) {
            break;
        }
        if (!DropShip_IsChildInterfaceReady(msg->id)) {
            break;
        }
        if ((s32)msg->type == DROPSHIP_SCROLLING) {
            DropShip_PullCameraForward(msg->id);
            g_dropShipCameraMoving = 1;
            g_dropShipScrollingPrev = 0;
            InterfaceInputAnimator_SetCallBack(NULL, NULL);
            break;
        }
        DropShip_EndChildInterface(msg->id, g_dropShipIndex + 1);
        if (!DropShip_IsChildInterfaceReady(msg->id)) {
            InterfaceInputAnimator_SetCallBack(ArmageddonDropShip, msg);
            break;
        }
        InterfaceInputAnimator_SetCallBack(NULL, NULL);
        if ((s32)msg->type != DROPSHIP_PULLED) {
            DropShip_PullCameraBack(msg->id);
            g_dropShipPendingEvent = DROPSHIP_PREV;
            g_dropShipCameraMoving = 1;
            break;
        }
        if (g_dropShipIndex == 0) {
            g_dropShipIndex = g_dropShipMaxIndex;
            InterfaceInputAnimator_SetCounter(0, g_dropShipLRTime);
            g_dropShipPrevTarget = (f32)g_dropShipIndex / (f32)(g_dropShipMaxIndex + 1);
        } else {
            g_dropShipIndex -= 1;
            g_dropShipPrevTarget = (f32)g_dropShipIndex / (f32)(g_dropShipMaxIndex + 1);
        }
        g_dropShipPrevTarget *= g_dropShipLRTime;
        InterfaceInputAnimator_Count(0, 1, g_dropShipPrevTarget);
        g_dropShipScrollingPrev = 1;
        msg->type = DROPSHIP_SCROLLING;
        InterfaceInputAnimator_SetCallBack(ArmageddonDropShip, msg);
        break;
    case DROPSHIP_NEXT:
        time = InterfaceInputAnimator_GetLRCounter();
        if (!g_dropShipActive || g_dropShipCameraMoving || g_dropShipScrollingPrev) {
            break;
        }
        g_dropShipPrevTarget = -1.0f;
        if (-1.0f != g_dropShipNextTarget[0] && time != g_dropShipNextTarget[0]) {
            break;
        }
        if (!DropShip_IsChildInterfaceReady(msg->id)) {
            break;
        }
        if ((s32)msg->type == DROPSHIP_SCROLLING) {
            DropShip_PullCameraForward(msg->id);
            g_dropShipCameraMoving = 1;
            g_dropShipScrollingNext = 0;
            InterfaceInputAnimator_SetCallBack(NULL, NULL);
            break;
        }
        DropShip_EndChildInterface(msg->id, g_dropShipIndex + 1);
        if (!DropShip_IsChildInterfaceReady(msg->id)) {
            InterfaceInputAnimator_SetCallBack(ArmageddonDropShip, msg);
            break;
        }
        InterfaceInputAnimator_SetCallBack(NULL, NULL);
        if ((s32)msg->type != DROPSHIP_PULLED) {
            DropShip_PullCameraBack(msg->id);
            g_dropShipPendingEvent = DROPSHIP_NEXT;
            g_dropShipCameraMoving = 1;
            break;
        }
        if (g_dropShipIndex == g_dropShipMaxIndex) {
            g_dropShipIndex = 0;
            g_dropShipNextTarget[0] = 1.0f;
        } else {
            if (g_dropShipIndex == 0) {
                InterfaceInputAnimator_SetCounter(0, 0.0f);
            }
            g_dropShipIndex++;
            g_dropShipNextTarget[0] = (f32)g_dropShipIndex / (f32)(g_dropShipMaxIndex + 1);
        }
        g_dropShipNextTarget[0] *= g_dropShipLRTime;
        InterfaceInputAnimator_Count(0, 0, g_dropShipNextTarget[0]);
        g_dropShipScrollingNext = 1;
        msg->type = DROPSHIP_SCROLLING;
        InterfaceInputAnimator_SetCallBack(ArmageddonDropShip, msg);
        break;
    case DROPSHIP_SELECT:
        packName = world->info->vehiclePack;
        if (!g_dropShipActive || g_dropShipCameraMoving) {
            break;
        }
        time = InterfaceInputAnimator_GetLRCounter();
        if (g_dropShipNextTarget[0] != -1.0f && time != g_dropShipNextTarget[0]) {
            break;
        }
        if (g_dropShipPrevTarget != -1.0f && time != g_dropShipPrevTarget) {
            break;
        }
        if (!DropShip_IsChildInterfaceReady(msg->id)) {
            break;
        }
        DropShip_EndChildInterface(msg->id, g_dropShipIndex + 1);
        if (!DropShip_IsChildInterfaceReady(msg->id)) {
            InterfaceInputAnimator_SetCallBack(ArmageddonDropShip, msg);
            break;
        }
        InterfaceInputAnimator_SetCallBack(NULL, NULL);
        if ((s32)msg->type != DROPSHIP_PULLED) {
            DropShip_PullCameraBack(msg->id);
            g_dropShipPendingEvent = DROPSHIP_SELECT;
            g_dropShipCameraMoving = 1;
            break;
        }
        InterfaceInputAnimator_Release();
        {
            /* swap the player's car for the chosen ship */
            CarParams params __attribute__((aligned(16)));
            s32 hud[3];
            DataPack *pack = FileStreaming_InitializeDataPack(
                FileStreaming_LoadDataPack(packName, DATAPACK_CAR, g_dropShipIndex, 0), DATAPACK_CAR, 1);

            params.position = *(Vec4 *)placement->position;
            params.position.y += 10.0f;
            params.player = g_dropShipPlayer;
            params.rotation.w = 1.0f;
            params.rotation.z = 0.0f;
            params.rotation.y = 0.0f;
            params.rotation.x = 0.0f;
            params.vehicle = (VehicleConfig *)DataPack_GetScript(pack, g_dropShipIndex);
            params.velocity.x = 0.0f;
            params.velocity.y = 0.0f;
            params.velocity.z = 0.0f;
            placement->car = ThingManager_DARYL_CreateThing(THING_CAR, &params);
            Player_SetThing(g_dropShipPlayer, placement->car);
            hud[0] = 1;
            hud[1] = 0;
            hud[2] = 0;
            ActionHUDChangeMode(hud);
            placement->vehicleIndex = g_dropShipIndex;
            DropShip_EndInterface(msg->id);
            ParticleManager_Init();
        }
        break;
    }
}

void ArmageddonDropShipInfo(InterfaceMessage *msg) {
    msg->lrCounter = InterfaceInputAnimator_GetLRCounter();
    msg->udCounter = InterfaceInputAnimator_GetUDCounter();
}

/* The input animator: counters that run towards a target at 1 per ms, for scrolling
   interfaces. Axis 0 is left/right, 1 up/down. */

const char s_InterfaceInput[] = "InterfaceInput";

void InterfaceInputAnimator_Initialize(void) {
    g_UD_Max_Min = g_LR_Max_Min = g_UD_Counter = g_LR_Counter = 0.0f;
    ProcessManager_Add(s_InterfaceInput, NULL, InterfaceInputAnimator_HeartBeat, NULL, 1);
}

void InterfaceInputAnimator_Release(void) {
    ProcessManager_Release(s_InterfaceInput);
}

void InterfaceInputAnimator_SetCounter(s32 axis, f32 value) {
    switch (axis) {
    case 0:
        g_LR_Counter = value;
        return;
    case 1:
        g_UD_Counter = value;
        return;
    }
}

/* Sets the target of an axis, and whether it counts up (0) or down (1) to it. */
void InterfaceInputAnimator_Count(s32 axis, s32 direction, f32 target) {
    switch (axis) {
    case 0:
        g_LR_Max_Min = target;
        g_LR_Direction = direction;
        break;
    case 1:
        g_UD_Max_Min = target;
        g_UD_Direction = direction;
        break;
    }
}

f32 InterfaceInputAnimator_GetLRCounter(void) {
    return g_LR_Counter;
}

f32 InterfaceInputAnimator_GetUDCounter(void) {
    return g_UD_Counter;
}

/* Calls handler with a copy of msg every frame, NULL: stops. */
void InterfaceInputAnimator_SetCallBack(InterfaceHandler handler, InterfaceMessage *msg) {
    g_pCallBack = handler;
    if (handler != NULL) {
        g_CallBackData = *msg;
    }
}

void InterfaceInputAnimator_HeartBeat(void) {
    f32 dt = g_fDeltaTimeMS;
    f32 v;

    if (g_LR_Direction == 0) {
        v = g_LR_Counter + dt;
        g_LR_Counter = v;
        if (v > g_LR_Max_Min) {
            g_LR_Counter = g_LR_Max_Min;
        }
    } else {
        v = g_LR_Counter - dt;
        g_LR_Counter = v;
        if (v < g_LR_Max_Min) {
            g_LR_Counter = g_LR_Max_Min;
        }
    }
    if (g_UD_Direction == 0) {
        v = g_UD_Counter + dt;
        g_UD_Counter = v;
        if (v > g_UD_Max_Min) {
            g_UD_Counter = g_UD_Max_Min;
        }
    } else {
        v = g_UD_Counter - dt;
        g_UD_Counter = v;
        if (v < g_UD_Max_Min) {
            g_UD_Counter = g_UD_Max_Min;
        }
    }
    if (g_pCallBack != NULL) {
        g_pCallBack(&g_CallBackData);
    }
}
