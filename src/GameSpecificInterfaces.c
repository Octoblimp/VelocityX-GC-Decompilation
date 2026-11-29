/* The garage: the vehicle and wild card selection screen. */

#include "common.h"
#include "world.h"
#include "GameSettings.h"
#include "interface.h"
#include "datapack.h"

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

/* A word-wise copy of a 4-float vector (moved with lwz/stw, not lfs/stfs). */
typedef struct Vec4Words {
    u32 x, y, z, w;
} Vec4Words;
#define VEC4_WORDS(v) (*(Vec4Words *)(v))

/* ThingManager_DARYL_CreateThing / ThingManagerList_GetByType kinds */
#define THING_CAR           9
#define THING_WILDCARD_RACK 8

/* What ThingManager_DARYL_CreateThing(THING_CAR, ...) makes a car from. */
typedef struct CarSpawnParams {
    f32 position[4];        /* 0x00 */
    f32 rotation[4];        /* 0x10 quaternion */
    f32 velocity[4];        /* 0x20 */
    void *vehicle;          /* 0x30 the car's script */
    s32 unk34[2];
    Player *player;         /* 0x3C the player driving it */
} CarSpawnParams;

extern u8 g_zeroVector[];
Player *PlayerManager_GetHumanPlayerByIndex(u8 index);
void PlayerManager_Init(void);
void Player_SetThing(Player *player, PlayerCar *car);
void CarA_Release(PlayerCar *car);
s8 IsLoadingThreadRunning(void);
void DataPack_EnableLoadingSounds(s8 enable);
void InterfaceManager_LinkThingToObject(s32 id, u32 object, PlayerCar *car);
void *ThingManager_DARYL_CreateThing(s32 kind, void *params);
void *ThingManagerList_GetByType(void *list, s32 kind);
int WildCardRack_JettisonAll(void *rack);
void WildCardRack_Add(void *rack, void *script, s32 type);
void Control_ClearControl(Player *player);
void Input_Init(void);
void Input_SetForceFeedbackActive(s32 port, u8 active);
void ParticleManager_Init(void);
void CameraManager_ResetAllCameras(void);
void CameraManager_Pause(u8 pause);
void Gfx_SetCameraMatrix(void *, void *, void *, void *);
void Gfx_SetProjectionMatrix(f32 fov);
void Gfx_SetEnvmap(u16 texture1, u16 texture2, f32, f32, s32);
void Gfx_SetEnviroMapMode(s32 mode);
void *memset(void *dst, int value, unsigned long size);

/* Data pack type of the garage's own packs. */
#define DATAPACK_GARAGE 8

/* GSI_VehicleItemSelection message types, besides INTERFACE_MSG_START and INTERFACE_MSG_DONE */
#define GSI_MSG_EVENT        0
#define GSI_MSG_STOP_DRIVE   12  /* the cars stop driving around the turntable */
#define GSI_MSG_CAR_CHANGED  13  /* the highlighted car changed (and every frame after) */
#define GSI_MSG_ITEM_CHANGED 14  /* the highlighted wild card changed */
#define GSI_MSG_READY_CHECK  15  /* the interface asks whether it may leave */

/* INTERFACE_MSG_START events */
#define GSI_START_NEW    2  /* a new garage */
#define GSI_START_RETURN 3  /* coming back to the garage, its cars still loaded */
/* GSI_MSG_EVENT events */
#define GSI_EVENT_DRIVE 100 /* the cars start driving */

#define GSI_RESULT_NOT_READY 0xBu /* InterfaceMessage.result: the interface may not leave yet */
#define GSI_NO_OBJECT 0xFF
#define GSI_SHOWCASE_CAR_HEALTH 10000
#define GSI_SHOWCASE_ITEM_AMMO  10000

/* One garage (one per interface; four at most). */
typedef struct GarageSlot {
    u32 interfaceId;        /* 0x00 -1: free */
    u32 car;                /* 0x04 car script loaded, -1 none */
    u32 item;               /* 0x08 wild card script loaded, -1 none */
    u32 carPack;            /* 0x0C data pack holding it, -1 none */
    u32 itemPack;           /* 0x10 */
    u32 selection;          /* 0x14 highlighted car list entry, -1 none */
    s8 isNew;               /* 0x18 started with GSI_START_NEW */
    u8 pad19[3];
    Player *players[2];     /* 0x1C */
    PlayerCar *cars[2];     /* 0x24 the cars on show, NULL none */
    u32 objectIds[2];       /* 0x2C the interface objects they are shown in */
    s8 driving;             /* 0x34 the cars drive around (GSI_EVENT_DRIVE) */
    u8 pad35[3];
} GarageSlot;               /* 0x38 */

/* What an interface's info callback fills in. */
/* A wild card's script, as the garage sees it. */
typedef struct ItemScript {
    u8 pad00[0x30];
    struct { u8 pad00[0x20]; s32 type; } *info; /* 0x30 */
} ItemScript;

/* A car's script, as the garage sees it. */
typedef struct CarWheel {
    u8 pad00[0xC];
    f32 grip;               /* 0x0C */
    u8 pad10[0x40];
} CarWheel;                 /* 0x50 */

typedef struct CarScript {
    u8 pad00[0xD0];
    u32 numWheels;          /* 0xD0 */
    CarWheel *wheels;       /* 0xD4 */
} CarScript;

/* The wild card rack a car carries. */
typedef struct WildCardRack {
    u8 pad00[0xF0];
    struct { u16 ammo; u8 pad[0x4E]; } items[1]; /* 0xF0 0x50 bytes each */
} WildCardRack;
#define RACK_CURRENT(rack) (((u8 *)(rack))[0x470])

extern GarageSlot g_vehicleInterfaceData[4];

void GSI_VehicleItemInit(void);

void GSI_Init(void) {
    GSI_VehicleItemInit();
}

/* Frees the four garages, then starts the player manager. */
void GSI_VehicleItemInit(void) {
    u32 slot;

    for (slot = 0; slot < 4; slot++) {
        memset(&g_vehicleInterfaceData[slot], 0, sizeof(GarageSlot));
        g_vehicleInterfaceData[slot].interfaceId = -1;
        g_vehicleInterfaceData[slot].carPack = -1;
        g_vehicleInterfaceData[slot].car = -1;
        g_vehicleInterfaceData[slot].item = -1;
        g_vehicleInterfaceData[slot].selection = -1;
        memset(g_vehicleInterfaceData[slot].objectIds, GSI_NO_OBJECT, sizeof(g_vehicleInterfaceData[slot].objectIds));
    }
    PlayerManager_Init();
}

/* Info callback of the garage interfaces: the paint colours of the garage's first car. */
void GSI_VehicleSelectionInfo(InterfaceInfo *info) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (info->id == g_vehicleInterfaceData[i].interfaceId && g_vehicleInterfaceData[i].cars[0] != NULL) {
            GarageSlot *slot = g_vehicleInterfaceData;
            PlayerCarConfig *config;
            slot += i;
            config = slot->cars[0]->config;
            info->color[0] = config->hud->color[0];
            info->color[1] = config->hud->color[1];
            info->color[2] = config->hud->color[2];
            info->color[3] = config->hud->color[3];
            return;
        }
    }
}

/* Handler of the garage interfaces: claims a garage when one starts (hiding the world and
   setting up the camera), loads and shows the highlighted car and wild card, lets the cars
   drive, holds the interface back while a car is still loading, and cleans up when it is done. */
void GSI_VehicleItemSelection(InterfaceMessage *msg)
{
    static WorldBounds *s_pColGrid[2];
    static s8 bReleaseThings = 1;
    static s8 bReleaseAllPacks = 1;
    static u32 lockedID = -1;
#define STOPPING_CAR ((PlayerCar *)msg)
    PlayerCar *car;
    MCP *mcp;
    GarageSlot *slot;
    void *script;           /* a car or wild card script; twice, a car's wild card rack */
    WildCardRack *rack;
    u32 n;
    u32 j;
    u32 i;
    u32 pack;               /* a data pack; in INTERFACE_MSG_START a garage index, an interface id */
    u32 item;
    s8 ready;
    f32 zero;
    CarSpawnParams spawn __attribute__((aligned(16)));
    u32 type;

    slot = NULL;
    type = msg->type;
    if (type != INTERFACE_MSG_START) {
        for (i = 0; i <= 3; i++) {
            if (msg->id == g_vehicleInterfaceData[i].interfaceId) {
                slot = &g_vehicleInterfaceData[i];
            }
        }
        if (slot == NULL && msg->event != GSI_START_NEW) return;
        if (slot == NULL) return;
    }
    switch (type) {
    case INTERFACE_MSG_START:
        mcp = GameSettings_GetMCP();
        if (msg->event == GSI_START_NEW) {
            for (i = 1; i <= 4; i++) {
                GameSettings_SetCodeVariable(CODEVAR_GARAGE_CAR, i, -1);
            }
            for (pack = 0; pack < 4; pack++) {
                if (g_vehicleInterfaceData[pack].interfaceId == -1) {
                    slot = &g_vehicleInterfaceData[pack];
                    Input_Init();
                    for (i = 0; i < 2; i++) {
                        slot->players[i] = PlayerManager_GetHumanPlayerByIndex(0);
                    }
                    slot->interfaceId = msg->id;
                    break;
                }
            }
            bReleaseAllPacks = 1;
            if (slot == NULL) {
                if (msg->event != GSI_START_NEW) return;
                return;
            }
            slot->isNew = 1;
            if (mcp != NULL) {
                if (mcp->garagePackName != NULL) FileStreaming_LoadDataPack(mcp->garagePackName, DATAPACK_GARAGE, 1, 0);
                if (mcp->carPackName != NULL) FileStreaming_LoadDataPack(mcp->carPackName, DATAPACK_GARAGE, 2, 0);
            }
            lockedID = -1;
        } else if (msg->event == GSI_START_RETURN) {
            slot = g_vehicleInterfaceData;
            pack = slot->interfaceId;
            if (pack != -1 && slot[1].interfaceId == -1) {
                slot->interfaceId = msg->id;
            } else if (pack == -1 && g_vehicleInterfaceData[1].interfaceId != -1) {
                slot = &g_vehicleInterfaceData[1];
                slot->interfaceId = msg->id;
            } else {
                return;
            }
            slot->isNew = 0;
            for (i = 0; i < 2; i++) {
                if (slot->objectIds[i] != GSI_NO_OBJECT && slot->cars[i] != NULL) {
                    InterfaceManager_LinkThingToObject(msg->id, slot->objectIds[i], slot->cars[i]);
                }
            }
            bReleaseAllPacks = 1;
            bReleaseThings = 1;
            if (mcp != NULL && mcp->wildCardPackName != NULL) FileStreaming_LoadDataPack(mcp->wildCardPackName, DATAPACK_GARAGE, 3, 0);
            lockedID = -1;
        } else {
            return;
        }
        Input_SetForceFeedbackActive(0, *GameSettings_GetControllerSettings(1));
        /* Hide the world (a world without bounds is not drawn) while the garage is up. */
        if (g_worldData[0] != NULL) {
            s_pColGrid[0] = g_worldData[0]->bounds;
            g_worldData[0]->bounds = NULL;
        } else {
            s_pColGrid[0] = NULL;
        }
        Gfx_SetCameraMatrix(NULL, NULL, NULL, NULL);
        Gfx_SetProjectionMatrix(90.0f);
        CameraManager_ResetAllCameras();
        CameraManager_Pause(1);
        if (mcp != NULL) {
            Gfx_SetEnvmap(mcp->garageEnvMap[0], mcp->garageEnvMap[1], 100.0f, 100.0f, 1);
            Gfx_SetEnviroMapMode(1);
        }
        InterfaceManager_SetInfoCallBackRoutine(msg->id, (InterfaceHandler)GSI_VehicleSelectionInfo);
        break;
    case INTERFACE_MSG_DONE:
        if (!bReleaseThings) break;
        if (bReleaseAllPacks) {
            for (i = 0; i < 2; i++) {
                car = slot->cars[i];
                if (car != NULL) {
                    WildCardRack_JettisonAll(ThingManagerList_GetByType(car->slaves, THING_WILDCARD_RACK));
                    CarA_Release(slot->cars[i]);
                }
            }
            memset(slot, 0, sizeof(GarageSlot));
            memset(slot->objectIds, GSI_NO_OBJECT, sizeof(slot->objectIds));
        } else {
            for (i = 0; i < 2; i++) {
                car = slot->cars[i];
                if (car != NULL) {
                    WildCardRack_JettisonAll(ThingManagerList_GetByType(car->slaves, THING_WILDCARD_RACK));
                    CarA_Release(slot->cars[i]);
                    slot->cars[i] = NULL;
                }
            }
        }
        CameraManager_Pause(0);
        slot->interfaceId = -1;
        slot->selection = -1;
        slot->item = -1;
        ParticleManager_Init();
        if (bReleaseAllPacks) {
            slot->carPack = -1;
            slot->car = -1;
            FileStreaming_ReleaseAllDataPacks(DATAPACK_CAR, 0);
            FileStreaming_ReleaseAllDataPacks(DATAPACK_WILDCARD, 0);
            FileStreaming_ReleaseAllDataPacks(DATAPACK_GARAGE, 0);
        }
        if (g_worldData[0] != NULL) {
            g_worldData[0]->bounds = s_pColGrid[0];
        }
        break;
    case GSI_MSG_EVENT:
        switch (msg->event) {
        case GSI_EVENT_DRIVE:
            /* The cars on show fire their wild card for ever and can't be hurt. */
            for (i = 0; i < 2 && lockedID == -1; i++) {
                car = slot->cars[i];
                if (car != NULL) {
                    script = ThingManagerList_GetByType(car->slaves, THING_WILDCARD_RACK);
                    if (script != NULL) {
                        ((WildCardRack *)script)->items[RACK_CURRENT(script)].ammo = GSI_SHOWCASE_ITEM_AMMO;
                        slot->cars[i]->health = GSI_SHOWCASE_CAR_HEALTH;
                        slot->cars[i]->player->controls.useItem = 0xFF;
                    }
                }
            }
            slot->driving = 1;
            break;
        }
        break;
    case GSI_MSG_STOP_DRIVE:
        /* The car is held in msg here (msg is not needed any more): the code was written so. */
        for (i = 0; i < 2; i++) {
            msg = (InterfaceMessage *)slot->cars[i];
            if (msg != NULL) {
                if (!slot->driving) Control_ClearControl(STOPPING_CAR->player);
                STOPPING_CAR->airTime = 0;
                STOPPING_CAR->wheelSpin = 10.0f;
                slot->cars[i]->velocity[0] = 0.0f;
                slot->cars[i]->velocity[1] = 0.0f;
                slot->cars[i]->velocity[2] = 0.0f;
                VEC4_WORDS(STOPPING_CAR->force) = VEC4_WORDS(g_zeroVector);
                VEC4_WORDS(STOPPING_CAR->angularMomentum) = VEC4_WORDS(g_zeroVector);
                VEC4_WORDS(STOPPING_CAR->angularVelocity) = VEC4_WORDS(g_zeroVector);
            }
        }
        slot->driving = 0;
        break;
    case GSI_MSG_CAR_CHANGED:
        item = msg->listItems[msg->selection];
        if (IsLoadingThreadRunning()) break;
        slot->selection = msg->selection;
        if (item != slot->car || (slot->cars[0] == NULL && lockedID == -1)) {
            /* A different car: drop the one on show, then (once nothing else is loading)
               release its pack and start loading the new one. */
            for (i = 0; i < 2; i++) {
                car = slot->cars[i];
                if (car != NULL) {
                    script = ThingManagerList_GetByType(car->slaves, THING_WILDCARD_RACK);
                    if (script != NULL) WildCardRack_JettisonAll(script);
                    CarA_Release(slot->cars[i]);
                    slot->cars[i] = NULL;
                    if (msg->objectIds[i] != GSI_NO_OBJECT) {
                        InterfaceManager_LinkThingToObject(msg->id, msg->objectIds[i], NULL);
                    }
                }
            }
            if (IsLoadingThreadRunning()) break;
            if (lockedID != -1 && lockedID != slot->interfaceId) break;
            lockedID = slot->interfaceId;
            ParticleManager_Init();
            if (slot->carPack != -1 && item != slot->car) {
                FileStreaming_ReleaseDataPack(slot->carPack, DATAPACK_CAR);
                slot->carPack = -1;
                break;
            }
            mcp = GameSettings_GetMCP();
            if (mcp == NULL) break;
            if (item == slot->car) break;
            FileStreaming_InitializeDataPack(FileStreaming_GetPackID(mcp->carPackName, DATAPACK_GARAGE, 2), DATAPACK_GARAGE, 1);
            DataPack_EnableLoadingSounds(0);
            slot->carPack = FileStreaming_LoadDataPack(mcp->carPackName, DATAPACK_CAR, item, 1);
            if (slot->carPack != -1) {
                slot->car = item;
            }
            break;
        }
        /* The car's pack is loading or loaded: once it is in, spawn the car on the turntable. */
        if (IsLoadingThreadRunning() || (lockedID != -1 && lockedID != slot->interfaceId)) {
            if (!IsLoadingThreadRunning()) lockedID = -1;
            break;
        }
        for (n = 0; n < 1; n++) {
            if (msg->objectIds[n] == GSI_NO_OBJECT) break;
            if (slot->cars[n] == NULL) {
                pack = (u32)FileStreaming_InitializeDataPack(slot->carPack, DATAPACK_CAR, 1);
                if (pack == 0) {
                    lockedID = -1;
                    break;
                }
                DataPack_EnableLoadingSounds(1);
                script = (void *)DataPack_GetScript((DataPack *)pack, slot->car);
                if (script == NULL) break;
                zero = 0.0f;
                spawn.position[0] = zero;
                spawn.position[1] = -7.0f;
                spawn.position[2] = 30.0f;
                spawn.player = slot->players[n];
                spawn.rotation[0] = zero;
                spawn.rotation[1] = zero;
                spawn.rotation[2] = zero;
                spawn.rotation[3] = 1.0f;
                spawn.vehicle = script;
                spawn.velocity[0] = zero;
                spawn.velocity[1] = zero;
                spawn.velocity[2] = zero;
                for (j = 0; j < ((CarScript *)script)->numWheels; j++) {
                    ((CarScript *)script)->wheels[j].grip = 0.3f;
                }
                slot->cars[n] = ThingManager_DARYL_CreateThing(THING_CAR, &spawn);
                slot->cars[n]->placement = NULL;
                slot->objectIds[n] = msg->objectIds[n];
                Player_SetThing(slot->players[n], slot->cars[n]);
                slot->players[n]->placement = NULL;
                slot->cars[n]->flags |= 0x60200;
                if (n == 1) {
                    slot->cars[n]->flags |= 2;
                }
            } else {
                InterfaceManager_LinkThingToObject(msg->id, msg->objectIds[n], slot->cars[n]);
                lockedID = -1;
            }
        }
        break;
    case GSI_MSG_ITEM_CHANGED:
        item = msg->listItems[msg->selection];
        if (IsLoadingThreadRunning()) break;
        /* Cheat 8 swaps the standard game's wild card 3 for 0x4D. */
        if (GameSettings_GetGameType() == GAMETYPE_STANDARD && item == 3 && GameSettings_IsCheatEnabled(8)) {
            item = 0x4D;
        }
        if (item != slot->item) {
            if (lockedID != -1 && lockedID != slot->interfaceId) break;
            lockedID = slot->interfaceId;
            mcp = GameSettings_GetMCP();
            if (mcp != NULL) {
                slot->itemPack = FileStreaming_LoadDataPack(mcp->wildCardPackName, DATAPACK_WILDCARD, item, 0);
                if (slot->itemPack != -1) {
                    slot->item = item;
                }
            }
            Control_ClearControl(slot->cars[0]->player);
            slot->driving = 0;
        }
        if (lockedID != -1 && lockedID == slot->interfaceId) {
            /* Give the car on show the new wild card. */
            lockedID = -1;
            pack = (u32)FileStreaming_InitializeDataPack(slot->itemPack, DATAPACK_WILDCARD, 1);
            if (pack == 0) break;
            script = (void *)DataPack_GetScript((DataPack *)pack, slot->item);
            if (script == NULL) break;
            if (slot->cars[0] == NULL) break;
            rack = ThingManagerList_GetByType(slot->cars[0]->slaves, THING_WILDCARD_RACK);
            if (rack == NULL) break;
            WildCardRack_JettisonAll(rack);
            WildCardRack_Add(rack, script, ((ItemScript *)script)->info->type);
        }
        break;
    case GSI_MSG_READY_CHECK:
        ready = 0;
        for (n = 0; n < 2 && !ready; n++) {
            if (slot->cars[n] != NULL || slot->car == -1) {
                ready = 1;
            }
        }
        if (!ready || IsLoadingThreadRunning() ||
            (slot->selection != -1 && slot->car != msg->listItems[slot->selection] && slot->isNew)) {
            msg->result = GSI_RESULT_NOT_READY;
        }
        /* Leaving for the game (3) or event 8: keep the cars and packs loaded. */
        if ((msg->nextEvent == 3 || msg->nextEvent == 8) && msg->result != GSI_RESULT_NOT_READY) {
            bReleaseAllPacks = 0;
        }
        if (msg->nextEvent == 3 && msg->result != GSI_RESULT_NOT_READY) {
            bReleaseThings = 0;
        }
        ParticleManager_Init();
        break;
    default:
        break;
    }
}

/* .bss */
GarageSlot g_vehicleInterfaceData[4];

/* .sdata */

/* .sbss */
