/* Action: the queue of delayed script actions, and the Action* handlers that
   triggers and scripts call. */

/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "thing_params.h"
#include "item.h"
#include "physical_object.h"
#include "world.h"
#include "action.h"

typedef struct ThingParams {
    u32 pos[4];
    u32 rot[4];     /* 0x10: quaternion */
    u32 vel[4];
    u32 zero[4];
    u32 id;         /* 0x40: the sequence */
    s32 player;     /* 0x44: player it belongs to, 0 = none */
    f32 timeScale;  /* 0x48: see EventSeq.timeScale */
    f32 unk4C;
} ThingParams;

extern u8 g_thingManager[];
extern u32 g_iDeltaTimeMS;
extern u8 g_carAVTable[];
extern u8 g_zeroVector[32];

void CarA_Release();
void SubMatrixToQuaternion(void *, void *);
void SetOrientation(f32 *, f32, f32, f32);
s32 PlayerManager_RemovePlayer(void *);
void AI_Car_Reset(void *);
void Thing_ProcessEndEvent();
void ThingManagerList_Remove(void *, void *);
u32 ThingManagerList_GetByType(void *, s32);
void WildCardRack_Add();
void *ThingManager_DARYL_CreateThing(s32, void *);
void Dprintf(void *, ...);
void Trigger_PauseTACSystem(s8 paused);
s8 Trigger_IsTACSystemPaused(void);
void *memset(void *, int, unsigned long);
void *PlayerManager_NewAIPlayer(void *);
s32 GameSettings_GetDifficulty(void);
void Player_SetName(void *player, s32 index, char *name);
void Player_SetThing(void *player, void *thing);


/* Every handler gets its action's parameter block and returns nonzero when it is done.
   The ones in pActionFuncArray are indexed by ActionEntry.type. */

#define ACTION_QUEUE_SIZE       80
#define ACTION_PRINT_DEBUG      20      /* ActionPrintDebugString */
#define ACTION_WAIT_FRAMES      60      /* ActionPrintDebugString mode 0 */

/* ActionPrintDebugString's parameters. Mode 0 holds the action in the queue for
   ACTION_WAIT_FRAMES frames; the others show `text` on player 1's car or HUD. */
typedef struct DebugStringAction {
    u32 mode;               /* 0x00: DEBUG_STRING_* */
    u32 waitFrames;         /* 0x04: frames left to wait; Action_Heartbeat keeps the action queued while nonzero */
    u32 text;               /* 0x08 */
} DebugStringAction;

#define DEBUG_STRING_WAIT       0
#define DEBUG_STRING_PICKUP     1       /* PlayerCar.pickupMessage */
#define DEBUG_STRING_STUNT      2       /* PlayerCar.stuntMessage */
#define DEBUG_STRING_STUNT_2    3       /* the same */
#define DEBUG_STRING_LINE_0     4       /* InterfaceManager_SetPlayerMessage line 0 */
#define DEBUG_STRING_SCORE      5       /* PlayerCar.scoreMessage */
#define DEBUG_STRING_FAIL       6       /* PlayerCar.failMessage */
#define DEBUG_STRING_LINE_1     7
#define DEBUG_STRING_LINE_2     8

/* A data pack named by an interface action (FileStreaming pack type 1). */
typedef struct InterfacePackAction {
    s32 index;              /* 0x00 */
    char name[1];           /* 0x04 */
} InterfacePackAction;

#define PACK_TYPE_INTERFACE     1

/* ActionCodeVariableModifyValue: args[0] is the operation. */
#define CODE_OP_ADD             15
#define CODE_OP_SUB             16
#define CODE_OP_SET             17
#define CODE_OP_MUL             45
#define CODE_OP_DIV             46

/* Where its operand comes from. */
#define OPERAND_CONSTANT        0       /* the float itself */
#define OPERAND_INDIRECT        1       /* the second float of the object it points at */
#define OPERAND_VARIABLE        2       /* a code variable: owner, index */

/* Below this, ActionCodeVariableModifyValue's args[1] is a variable bank with a list of
   variables after it, not the object owning a single variable. */
#define CODE_VAR_BANK_LIMIT     100

typedef struct MissionObjState {
    u8 pad_00[1];
    u8 mode;                /* 0x01 */
} MissionObjState;

typedef struct MissionObj {
    s32 pad_00;
    MissionObjState *state; /* 0x04 */
} MissionObj;

typedef struct MissionObjChangeModeAction {
    s32 mode;               /* 0x00 */
    u32 objCount;           /* 0x04 */
    MissionObj *objs[1];    /* 0x08, objCount entries */
} MissionObjChangeModeAction;

/* What ThingManager_DARYL_CreateThing(THING_CAR, ...) builds a car from. */
typedef struct CarCreateParams {
    Vec4Words position;     /* 0x00 */
    Vec4Words rotation;     /* 0x10: quaternion */
    Vec4Words velocity;     /* 0x20 */
    VehicleConfig *vehicle; /* 0x30 */
    s32 unk34;              /* 0x34: not set here */
    s32 unk38;              /* 0x38 */
    Player *player;         /* 0x3C */
} CarCreateParams;

#define THING_EFFECT            1
#define THING_ITEM              4
#define THING_CAR               9

/* ThingManagerList_GetByType types of the things a car carries. */
#define SLAVE_ITEM              4
#define SLAVE_WILDCARD_RACK     8

/* Modes of ActionVehicleChangeMode (also kept in VehiclePlacement.mode). */
#define VEHICLE_ACTION_REMOVE   0       /* take the car out, remembering where it was */
#define VEHICLE_ACTION_SPAWN    1
#define VEHICLE_ACTION_RELEASE  3       /* end its event and release it in place */
#define VEHICLE_ACTION_HOLD     9       /* set PLAYER_FLAG_HELD on its player */
#define VEHICLE_ACTION_SPAWN_2  10

#define PLAYER_FLAG_HELD        0x1     /* cleared again when the car is (re)spawned */

/* ActionSwapAIScript's parameters. */
typedef struct SwapAIScriptArgs {
    u32 scripts[4];         /* 0x00: AI script per difficulty */
    u32 count;              /* 0x10 */
    VehiclePlacement *vehicles[1]; /* 0x14 */
} SwapAIScriptArgs;

/* The driver of an AI car, as far as a script swap goes. */
typedef struct AICarScript {
    u8 pad_00[0xD0];
    u32 script;             /* 0xD0 */
} AICarScript;

/* ActionVehicleRemoveItem: args->mode */
#define REMOVE_ITEM_WILDCARDS   0       /* empty the wild card rack */
#define REMOVE_ITEM_HELD        1       /* release the held item */

/* The car's wild card rack (a slave thing), as far as removing items goes. */
typedef struct WildCardRackThing {
    u8 pad_00[0x74];
    u32 flags;              /* 0x74 */
} WildCardRackThing;

#define RACK_FLAGS_CLEARED      0x00400200      /* cleared when its items are removed */

/* VehicleGiveItemArgs.source */
enum GiveItemSource {
    GIVE_ITEM_PLACED = 0,   /* item: an ItemPlacement */
    GIVE_ITEM_SCRIPT = 1    /* item: an item script id (< 1000), or the ItemDef itself */
};

typedef struct VehicleGiveItemArgs {
    s32 source;             /* enum GiveItemSource */
    void *item;
    u32 numVehicles;
    VehiclePlacement *vehicles[1]; /* 0x0C */
} VehicleGiveItemArgs;

#define ITEM_SCRIPT_ID_LIMIT    1000    /* below this an item is a script id, else the ItemDef */
#define PACK_TYPE_ITEM          2

/* ActionPlaySoundSequence's parameters. */
typedef struct SoundSequenceAction {
    u32 play;               /* 0x00: nonzero plays, zero stops */
    u32 queued;             /* 0x04: play queued / when stopping, clear all queues instead */
    u32 sequence;           /* 0x08 */
} SoundSequenceAction;

/* A sound sequence thing on the active thing list. */
typedef struct SoundSequenceThing {
    u8 pad_00[0x8C];
    void **vtable;          /* 0x8C: g_soundSeqVTable; [1] stops it */
    u8 pad_90[0x14];
    struct SoundSequenceThing *next; /* 0xA4 */
    u8 pad_A8[8];
    u32 sequence;           /* 0xB0 */
} SoundSequenceThing;

#define THING_MANAGER_ACTIVE_LIST 0x7AB70   /* g_thingManager: head of the active thing list */

extern u8 g_soundSeqVTable[];

/* Action handlers, indexed by ActionEntry.type. */
s32 ActionAirboxChangeMode();
s32 ActionCameraSetTargets(s32 mode);
s32 ActionDestructibleChangeMode();
s32 ActionFXPointChangeMode();
s32 ActionInterfacePlay();
s32 ActionItemChangeMode();
s32 ActionEndLevel();
s32 ActionTimerChangeValue();
s32 ActionTimerChangeMode();
s32 ActionMoveableChangeMode();
s32 ActionMusicChange();
s32 ActionMusicSetSong();
s32 ActionNavPointChangeMode(s32 *params);
s32 ActionPauseGame();
s32 ActionSpeakerChangeMode(void);
s32 ActionTargetArrowSetTarget();
s32 ActionVariableChangeValue();
s32 ActionVehicleChangeMode(VehicleActionArgs *args);
s32 ActionVehicleAISetNamedPath(void);
s32 ActionVertexColorSeqChangeMode();
s32 ActionPrintDebugString(DebugStringAction *action);
s32 ActionVehicleTeleport();
s32 ActionVehicleChangeControl();
s32 ActionSetPlayerVehicle(void);
s32 ActionVehicleRemoveItem(VehicleActionArgs *args);
s32 ActionVehicleRemoveCreature(void);
s32 ActionVariableChangeMode();
s8 ActionLoadInterfacePack(InterfacePackAction *action);
s32 ActionPlayInterfacePack();
void ActionUnloadInterfacePack(InterfacePackAction *action);
s32 ActionEndInterfacePack();
s32 ActionEndInterface();
s32 ActionHUDChangeMode();
s32 ActionScriptLightChangeMode(void);
s32 ActionCodeVariableModifyValue(void *args);
s32 ActionMissionObjChangeMode(MissionObjChangeModeAction *action);
s32 ActionPauseTACSystem(s32 *msg);
s32 ActionSwapAIScript(SwapAIScriptArgs *args);
s32 ActionResetGameRound(s32 *args);
s32 ActionRoundComplete(s32 *args);
void * ActionVehicleGiveItem(VehicleGiveItemArgs *args);
s32 ActionSetPlayerOrder(s32 order);
s32 ActionPlaySoundSequence(SoundSequenceAction *action);
s32 ActionCreatureChangeMode(CreatureActionList *args);

static void (*pActionFuncArray[44])(void *) = {
    (void (*)(void *))ActionAirboxChangeMode,
    (void (*)(void *))ActionCameraSetTargets,
    (void (*)(void *))ActionDestructibleChangeMode,
    (void (*)(void *))ActionFXPointChangeMode,
    (void (*)(void *))ActionInterfacePlay,
    (void (*)(void *))ActionItemChangeMode,
    (void (*)(void *))ActionEndLevel,
    (void (*)(void *))ActionTimerChangeValue,
    (void (*)(void *))ActionTimerChangeMode,
    (void (*)(void *))ActionMoveableChangeMode,
    (void (*)(void *))ActionMusicChange,
    (void (*)(void *))ActionMusicSetSong,
    (void (*)(void *))ActionNavPointChangeMode,
    (void (*)(void *))ActionPauseGame,
    (void (*)(void *))ActionSpeakerChangeMode,
    (void (*)(void *))ActionTargetArrowSetTarget,
    (void (*)(void *))ActionVariableChangeValue,
    (void (*)(void *))ActionVehicleChangeMode,
    (void (*)(void *))ActionVehicleAISetNamedPath,
    (void (*)(void *))ActionVertexColorSeqChangeMode,
    (void (*)(void *))ActionPrintDebugString,
    (void (*)(void *))ActionVehicleTeleport,
    (void (*)(void *))ActionVehicleChangeControl,
    (void (*)(void *))ActionSetPlayerVehicle,
    (void (*)(void *))ActionVehicleRemoveItem,
    (void (*)(void *))ActionVehicleRemoveCreature,
    (void (*)(void *))ActionVariableChangeMode,
    (void (*)(void *))ActionLoadInterfacePack,
    (void (*)(void *))ActionPlayInterfacePack,
    (void (*)(void *))ActionUnloadInterfacePack,
    (void (*)(void *))ActionEndInterfacePack,
    (void (*)(void *))ActionEndInterface,
    (void (*)(void *))ActionHUDChangeMode,
    (void (*)(void *))ActionScriptLightChangeMode,
    (void (*)(void *))ActionCodeVariableModifyValue,
    (void (*)(void *))ActionMissionObjChangeMode,
    (void (*)(void *))ActionPauseTACSystem,
    (void (*)(void *))ActionSwapAIScript,
    (void (*)(void *))ActionResetGameRound,
    (void (*)(void *))ActionRoundComplete,
    (void (*)(void *))ActionVehicleGiveItem,
    (void (*)(void *))ActionSetPlayerOrder,
    (void (*)(void *))ActionPlaySoundSequence,
    (void (*)(void *))ActionCreatureChangeMode,
};

static ActionEntry *m_Actions[ACTION_QUEUE_SIZE];

s32 CarA_ProcessItemPickup();
void Creature_MotionStateInitDeath(void *creature);
void Creature_Release(void *creature);
void InterfaceManager_SetPlayerMessage(s32 text, u32 line);
s32 PlayerManager_PlayerCount(void);
void *PlayerManager_GetPlayerByIndex(u8 index);
u32 FileStreaming_InitializeDataPack(u32, s32, s8);
s32 DataPack_GetScript();
void Action_Init(void);
void GameRules_SetPlayerOrder(s32, s32);
void GameRules_ResetRound(s8, s8, s8);
s32 GameRules_ForceRoundEnd(s32);
void CameraManager_SetCameraGlobalMode();
s32 FileStreaming_LoadDataPack(void *name, s32 type, s32 index, s32);
s32 FileStreaming_GetPackID(void *name, s32 type, s32 index);
void FileStreaming_ReleaseDataPack(s32 id, s32 type);
f32 GetCodeVariable(void **owner, u32 index);
void SetCodeVariable(void **owner, u32 index, f32 value);
void *SoundSequence_PlayQueued(void *sequence, Vec4Words *position);

/* The unused locals in the first few handlers keep their original stack frames. */

s32 ActionCameraSetTargets(s32 mode) {
    u32 pad[4];
    CameraManager_SetCameraGlobalMode(mode);
    return 1;
}

/* Ends the round for the player (or team) given. */
s32 ActionRoundComplete(s32 *args) {
    u32 pad[4];
    GameRules_ForceRoundEnd(args[0]);
    return 1;
}

s32 ActionResetGameRound(s32 *args) {
    u32 pad[2];
    GameRules_ResetRound((s8)(u8)args[0], (s8)(u8)args[1], (s8)(u8)args[2]);
    return 1;
}

s32 ActionSetPlayerOrder(s32 order) {
    u32 pad[4];
    GameRules_SetPlayerOrder(order, 4);
    return 1;
}

/* Actions this game does not implement. */

s32 ActionSpeakerChangeMode(void) {
    return 1;
}

s32 ActionVehicleAISetNamedPath(void) {
    return 1;
}

s32 ActionSetPlayerVehicle(void) {
    return 1;
}

s32 ActionVehicleRemoveCreature(void) {
    return 1;
}

s32 ActionScriptLightChangeMode(void) {
    return 1;
}

/* The action queue. */

void Action_Create(void) {
    Action_Init();
}

void Action_Destroy(void) {
}

void Action_Init(void) {
    u32 i;
    for (i = 0; i < ACTION_QUEUE_SIZE; i++) {
        m_Actions[i] = 0;
    }
}

/* Once a frame: runs every action whose timer has run out and takes it off the queue
   (a waiting debug-string action stays on until its wait is over), and counts the
   others' timers down. */
void Action_Heartbeat(void) {
    ActionEntry **slot;
    ActionEntry *entry;
    u32 i;
    for (i = 0; i < ACTION_QUEUE_SIZE; i++) {
        slot = &m_Actions[i];
        entry = *slot;
        if (entry != NULL && entry->timer <= 0) {
            pActionFuncArray[entry->type](entry->param);
            entry = *slot;
            if (entry->type != ACTION_PRINT_DEBUG || ((DebugStringAction *)entry->param)->waitFrames == 0) *slot = NULL;
        } else if (entry != NULL) entry->timer -= g_iDeltaTimeMS;
    }
}

void Action_ReleaseAllActions(void) {
    memset(m_Actions, 0, sizeof(m_Actions));
}

/* Puts an action in the first free slot, using up one of its repeats (0xFFFFFFFF
   repeats forever) and arming its timer. Returns 0 once it has no repeats left. */
s32 Action_AddAction(ActionEntry *action) {
    u32 slot;
    u32 repeats;
    for (slot = 0; slot < ACTION_QUEUE_SIZE; slot++) {
        if (m_Actions[slot] == 0) {
            break;
        }
    }
    if (slot >= ACTION_QUEUE_SIZE) {
        Dprintf("The max number of actions has been exceeded for this point in the game.  There can only be %d simaltaneous actions\n", ACTION_QUEUE_SIZE);
        return 1;
    }
    repeats = action->repeatCount;
    if (repeats != 0xFFFFFFFF) {
        action->repeatCount = repeats - 1;
    }
    m_Actions[slot] = action;
    m_Actions[slot]->timer = m_Actions[slot]->delay;
    if (action->repeatCount != 0) {
        return 1;
    }
    return 0;
}

/* Despite the name, shows text on player 1's car or HUD (see DebugStringAction). */
s32 ActionPrintDebugString(DebugStringAction *action) {
    s32 ofs;
    u32 i;
    if (action->mode == DEBUG_STRING_WAIT) {
        if (action->waitFrames == 0) {
            action->waitFrames = ACTION_WAIT_FRAMES;
        }
        action->waitFrames = action->waitFrames - 1;
    } else {
        action->waitFrames = ofs = 0;
        for (i = 0; i < g_worldData[0]->numPlacements; i++) {
            VehiclePlacement *placement = (VehiclePlacement *)((u8 *)g_worldData[0]->placements + ofs);
            if (placement->slot == 1) {
                switch (action->mode) {
                case DEBUG_STRING_PICKUP:
                    placement->car->pickupMessage = action->text;
                    break;
                case DEBUG_STRING_STUNT:
                    placement->car->stuntMessage = (char *)action->text;
                    break;
                case DEBUG_STRING_STUNT_2:
                    placement->car->stuntMessage = (char *)action->text;
                    break;
                case DEBUG_STRING_LINE_0:
                    InterfaceManager_SetPlayerMessage(action->text, 0);
                    break;
                case DEBUG_STRING_SCORE:
                    placement->car->scoreMessage = (char **)action->text;
                    break;
                case DEBUG_STRING_FAIL:
                    placement->car->failMessage = (char *)action->text;
                    break;
                case DEBUG_STRING_LINE_1:
                    InterfaceManager_SetPlayerMessage(action->text, 1);
                    break;
                case DEBUG_STRING_LINE_2:
                    InterfaceManager_SetPlayerMessage(action->text, 2);
                    break;
                }
            }
            ofs += sizeof(VehiclePlacement);
        }
    }
    return 1;
}

/* Returns whether the pack loaded (the loader returns -1 on failure). */
s8 ActionLoadInterfacePack(InterfacePackAction *action) {
    s32 result;

    result = FileStreaming_LoadDataPack(action->name, PACK_TYPE_INTERFACE, action->index, 1);
    return (s8)((u32)((-1 - result) | (result + 1)) >> 31);
}

void ActionUnloadInterfacePack(InterfacePackAction *action) {
    s32 packId;

    packId = FileStreaming_GetPackID(action->name, PACK_TYPE_INTERFACE, action->index);
    FileStreaming_ReleaseDataPack(packId, PACK_TYPE_INTERFACE);
}

/* Does arithmetic on code variables. The arguments are words:
     [0] the operation (CODE_OP_*)
   then either a variable bank (below CODE_VAR_BANK_LIMIT) and a list of its variables:
     [1] bank, [2] count, [3 .. 3+count-1] variables, [3+count] operand source, [4+count ..] operand
   or the object owning one variable:
     [1] owner, [2] variable, [3] operand source, [4 ..] operand. */
s32 ActionCodeVariableModifyValue(void *args)
{
    u32 *ptr;
    u32 i;
    u32 *w = args;

    if (w[1] < CODE_VAR_BANK_LIMIT) {
        f32 operand;
        s32 count;

        count = w[2];
        switch ((s32)w[3 + count]) {
        case OPERAND_CONSTANT:
            i = count + 4;
            operand = ((f32 *)w)[i];
            break;
        case OPERAND_INDIRECT:
            operand = ((f32 *)(*(void **)w[count + 4]))[1];
            break;
        case OPERAND_VARIABLE:
            operand = GetCodeVariable((void **)w[count + 4], w[count + 5]);
            break;
        }
        for (ptr = w, i = 0; i < w[2]; i++) {
            f32 result = GetCodeVariable((void **)w[1], ptr[3]);
            switch ((s32)w[0]) {
            case CODE_OP_ADD:
                result += operand;
                break;
            case CODE_OP_SUB:
                result -= operand;
                break;
            case CODE_OP_MUL:
                result *= operand;
                break;
            case CODE_OP_DIV:
                if (operand) {
                    result /= operand;
                }
                break;
            case CODE_OP_SET:
                result = operand;
                break;
            }
            SetCodeVariable((void **)w[1], ptr[3], result);
            ptr++;
        }
    } else {
        f32 result;
        f32 operand;

        result = GetCodeVariable((void **)w[1], w[2]);
        switch ((s32)w[3]) {
        case OPERAND_CONSTANT:
            operand = ((f32 *)w)[4];
            break;
        case OPERAND_INDIRECT:
            operand = ((f32 *)(*(void **)w[4]))[1];
            break;
        case OPERAND_VARIABLE:
            operand = GetCodeVariable((void **)w[4], w[5]);
            break;
        }
        switch ((s32)w[0]) {
        case CODE_OP_ADD:
            result += operand;
            break;
        case CODE_OP_SUB:
            result -= operand;
            break;
        case CODE_OP_MUL:
            result *= operand;
            break;
        case CODE_OP_DIV:
            if (operand) {
                result /= operand;
            }
            break;
        case CODE_OP_SET:
            result = operand;
            break;
        }
        SetCodeVariable((void **)w[1], w[2], result);
    }
    return 1;
}

s32 ActionMissionObjChangeMode(MissionObjChangeModeAction *action) {
    MissionObj **cur = (MissionObj **)action;
    u32 i = 0;
    while (i < action->objCount) {
        MissionObj *obj = cur[2];
        ++cur;
        ++i;
        obj->state->mode = (u8)action->mode;
    }
    return 1;
}

#pragma use_lmw_stmw on
/* Removes, spawns, releases or holds each listed vehicle. Spawning makes an AI player
   with the placement's script for the current difficulty (else the vehicle's own) and
   drops a new car for it at the placement. */
s32 ActionVehicleChangeMode(VehicleActionArgs *args) {
    CarCreateParams params;
    AIPlayerParams ai;
    f32 mtx[16] __attribute__((aligned(16)));
    Player *driver;
    u32 *p;
    Vec4Words *rotation;
    u32 mode;
    u32 count;
    u32 i;
    VehiclePlacement *placement;
    PlayerCar *car;
    s8 tacPaused;
    s32 difficulty;
    Player *player;
    u32 script;

    rotation = &params.rotation;
    mode = args->mode;
    count = args->count;
    p = (u32 *)args;
    for (i = 0; i < count; i++) {
        placement = (VehiclePlacement *)p[2];
        car = placement->car;
        if (car != NULL) {
            driver = car->player;
        } else {
            driver = NULL;
        }
        switch (mode) {
        case VEHICLE_ACTION_REMOVE:
            if (car != NULL) {
                tacPaused = Trigger_IsTACSystemPaused();
                Trigger_PauseTACSystem(1);
                *(Vec4Words *)placement->position = *(Vec4Words *)car->position;
                CarA_Release(car);
                PlayerManager_RemovePlayer(driver);
                placement->car = NULL;
                Trigger_PauseTACSystem(tacPaused);
            }
            break;
        case VEHICLE_ACTION_HOLD:
            driver->flags |= PLAYER_FLAG_HELD;
            break;
        case VEHICLE_ACTION_RELEASE:
            if (car != NULL) {
                Thing_ProcessEndEvent(car, car->config->stats, 0, 0);
                CarA_Release(car);
            }
            break;
        case VEHICLE_ACTION_SPAWN:
        case VEHICLE_ACTION_SPAWN_2:
            if (car == NULL && placement->aiFlags == 0) {
                difficulty = GameSettings_GetDifficulty();
                params.position = *(Vec4Words *)placement->position;
                *(f32 *)&params.position.w[1] += 10.0f; /* a spawned car is dropped from this high */
                params.vehicle = placement->vehicle;
                params.velocity = *(Vec4Words *)g_zeroVector;
                script = 0;
                SetOrientation(mtx, placement->angles[1], placement->angles[0], placement->angles[2]);
                SubMatrixToQuaternion(mtx, rotation);
                /* The vehicle's own script is only used when its first one is set,
                   whatever the difficulty. */
                if (difficulty == 0) {
                    if (placement->aiScripts[0] != 0) {
                        script = placement->aiScripts[0];
                    } else if (params.vehicle->aiScripts[0] != 0) {
                        script = params.vehicle->aiScripts[0];
                    }
                } else if (difficulty == 1) {
                    if (placement->aiScripts[1] != 0) {
                        script = placement->aiScripts[1];
                    } else if (params.vehicle->aiScripts[0] != 0) {
                        script = params.vehicle->aiScripts[1];
                    }
                } else if (difficulty == 2) {
                    if (placement->aiScripts[2] != 0) {
                        script = placement->aiScripts[2];
                    } else if (params.vehicle->aiScripts[0] != 0) {
                        script = params.vehicle->aiScripts[2];
                    }
                } else if (difficulty == 3) {
                    if (placement->aiScripts[3] != 0) {
                        script = placement->aiScripts[3];
                    } else if (params.vehicle->aiScripts[0] != 0) {
                        script = params.vehicle->aiScripts[3];
                    }
                } else {
                    if (params.vehicle->aiScripts[0] != 0) {
                        script = params.vehicle->aiScripts[0];
                    } else if (params.vehicle->aiScripts[1] != 0) {
                        script = params.vehicle->aiScripts[1];
                    } else {
                        script = params.vehicle->aiScripts[2];
                    }
                }
                ai.script = script;
                ai.kind = AI_KIND_CAR;
                ai.flags = placement->aiFlags;
                ai.range1 = placement->aiRange1 * placement->aiRange1;
                ai.range2 = placement->aiRange2 * placement->aiRange2;
                player = PlayerManager_NewAIPlayer(&ai);
                if (player != NULL) {
                    params.player = player;
                    placement->car = ThingManager_DARYL_CreateThing(THING_CAR, &params);
                    if (placement->car != NULL) {
                        placement->car->placement = placement;
                        Player_SetThing(player, placement->car);
                        Player_SetName(player, -1, "AI");
                        player->placement = placement;
                        player->vehicle = params.vehicle;
                        if (placement->wildCard != NULL) {
                            /* The rack is kept in the same variable as the player. */
                            player = (Player *)ThingManagerList_GetByType(placement->car->slaves, SLAVE_WILDCARD_RACK);
                            WildCardRack_JettisonAll(player);
                            WildCardRack_Add(player, placement->wildCard, placement->wildCard->info->type);
                        }
                    } else {
                        PlayerManager_RemovePlayer(player);
                    }
                }
            }
            if (driver != NULL) {
                driver->flags &= ~PLAYER_FLAG_HELD;
            }
            break;
        default:
            break;
        }
        placement->mode = mode;
        p++;
    }
    return 1;
}
s32 ActionNavPointChangeMode(s32 *params) {
    s32 *navPoint;
    s32 *entry = params;
    u32 i = 0;
    while (i < (u32)params[1]) {
        navPoint = (s32 *)entry[2];
        i += 1;
        entry += 1;
        ((NavPoint *)navPoint)->enabled = (u8)params[0];
    }
    return 1;
}

/* Trigger messages that pause (7), unpause (8) or toggle (2) the trigger system. */
s32 ActionPauseTACSystem(s32 *msg) {
    switch (*msg) {
    case 7:
        Trigger_PauseTACSystem(1);
        break;
    case 8:
        Trigger_PauseTACSystem(0);
        break;
    case 2:
        Trigger_PauseTACSystem(!(s8)Trigger_IsTACSystemPaused());
        break;
    }
    return 1;
}

/* Gives each listed vehicle new AI scripts, and restarts the AI of its car if it has one. */
s32 ActionSwapAIScript(SwapAIScriptArgs *args) {
    u32 *p = (u32 *)args;
    PlayerCar *car;
    u32 i;
    for (i = 0; i < args->count; p++, i++) {
        VehiclePlacement *placement = (VehiclePlacement *)p[5];
        placement->aiScripts[0] = args->scripts[0];
        placement->aiScripts[1] = args->scripts[1];
        placement->aiScripts[2] = args->scripts[2];
        placement->aiScripts[3] = args->scripts[3];
        car = placement->car;
        if (car != NULL) {
            switch (GameSettings_GetDifficulty()) {
            case 0:
                ((AICarScript *)car->player)->script = args->scripts[0];
                break;
            case 1:
                ((AICarScript *)car->player)->script = args->scripts[1];
                break;
            case 2:
                ((AICarScript *)car->player)->script = args->scripts[2];
                break;
            case 3:
                ((AICarScript *)car->player)->script = args->scripts[3];
                break;
            }
            /* The address of the player field, not the player. */
            AI_Car_Reset(&car->player);
        }
    }
    return 1;
}

/* Takes items off each listed vehicle's car: empties its wild card rack, or releases
   the item it holds. */
s32 ActionVehicleRemoveItem(VehicleActionArgs *args) {
    ItemThing *item;
    void **vtable;
    s32 *entries;
    WildCardRackThing *rack;
    VehiclePlacement *placement;
    void *slaves;
    u32 i;

    i = 0;
    entries = (s32 *)args;
    while (i < args->count) {
        placement = (VehiclePlacement *)entries[2];
        if ((u32)placement->car != 0) {
            slaves = placement->car->slaves;
            rack = (WildCardRackThing *)ThingManagerList_GetByType(slaves, SLAVE_WILDCARD_RACK);
            switch ((s32)args->mode) {
            case REMOVE_ITEM_WILDCARDS:
                /* The rack is still in r3 from the lookup. */
                WildCardRack_JettisonAll();
                break;
            case REMOVE_ITEM_HELD:
                item = (ItemThing *)ThingManagerList_GetByType(slaves, SLAVE_ITEM);
                if (item != NULL) {
                    vtable = item->vtable;
                    ((void (*)(ItemThing *))vtable[1])(item);
                }
                break;
            }
            rack->flags &= ~RACK_FLAGS_CLEARED;
        }
        entries++;
        i++;
    }
    return 1;
}
/* Gives an item to vehicles. A placed item is spawned at its placement if it isn't
   there (with its spawn effect); a held-type one is first taken off any car that
   carries it. A scripted item is spawned at the origin. Every listed vehicle's car then
   picks it up. Returns 1, or NULL when there is no item to give (a missing placement
   returns without a value, as the original does). */
void *ActionVehicleGiveItem(VehicleGiveItemArgs *args) {
    ThingParams effect __attribute__((aligned(16)));
    ItemThingParams spawn __attribute__((aligned(16)));
    ItemThingParams scriptSpawn __attribute__((aligned(16)));
    ItemPlacement *placement;
    ItemThing *item;
    PlayerCar *car;
    s32 i;
    ItemThing *thing;
    ItemDef *script;
    u32 pack;

    item = NULL;
    switch (args->source) {
    case GIVE_ITEM_PLACED:
        placement = args->item;
        if (placement == NULL) {
            return;
        }
        if (placement->def->type == ITEM_TYPE_HELD) {
            u8 numPlayers = PlayerManager_PlayerCount();
            for (i = 0; (u32)i < numPlayers; i++) {
                car = ((Player *)PlayerManager_GetPlayerByIndex((u8)i))->car;
                if (car != NULL && car->vtable == (void *)g_carAVTable) {
                    thing = (ItemThing *)ThingManagerList_GetByType(car->slaves, SLAVE_ITEM);
                    if (thing != NULL && thing->placement == placement) {
                        ThingManagerList_Remove(car->slaves, thing);
                    }
                }
            }
        }
        if (placement->thing == NULL) {
            placement->respawnTimer = 0;
            spawn.pos = *(Vec4Words *)placement->position;
            ((f32 *)&spawn.pos)[1] += placement->def->spawnHeight;
            spawn.vel[0] = 0.0f;
            spawn.vel[1] = 0.0f;
            spawn.vel[2] = 0.0f;
            spawn.def = placement->def;
            spawn.rot[3] = 1.0f;
            spawn.rot[0] = 0.0f;
            spawn.rot[1] = 0.0f;
            spawn.rot[2] = 0.0f;
            spawn.drawDistance = placement->hasDrawDistance ? placement->drawDistance : 0.0f;
            spawn.spawnFlag = placement->spawnFlag;
            thing = (ItemThing *)ThingManager_DARYL_CreateThing(THING_ITEM, &spawn);
            if (thing != NULL) {
                placement->spawned = 1;
                placement->thing = thing;
                placement->thing->placement = placement;
                thing->flags |= 1;
                if (placement->linked != 0) {
                    thing->owner = placement;
                }
                if (placement->def->spawnEffect != 0) {
                    effect.id = placement->def->spawnEffect;
                    *(Vec4Words *)effect.pos = *(Vec4Words *)placement->position;
                    effect.rot[0] = ((u32 *)spawn.rot)[0];
                    effect.rot[1] = ((u32 *)spawn.rot)[1];
                    effect.rot[2] = ((u32 *)spawn.rot)[2];
                    effect.rot[3] = ((u32 *)spawn.rot)[3];
                    ((f32 *)effect.vel)[2] = 0.0f;
                    ((f32 *)effect.vel)[1] = 0.0f;
                    ((f32 *)effect.vel)[0] = 0.0f;
                    effect.player = 0;
                    effect.timeScale = 0.0f;
                    effect.unk4C = 0.0f;
                    *(Vec4Words *)effect.zero = *(Vec4Words *)g_zeroVector;
                    ThingManager_DARYL_CreateThing(THING_EFFECT, &effect);
                }
            }
        }
        item = placement->thing;
        break;
    case GIVE_ITEM_SCRIPT:
        script = NULL;
        if ((u32)args->item < ITEM_SCRIPT_ID_LIMIT) {
            pack = FileStreaming_GetPackID(g_worldData[0]->info->wildCardPack, PACK_TYPE_ITEM, (u32)args->item);
            if (pack < 0xFFFFFFFF) {
                pack = FileStreaming_InitializeDataPack(pack, PACK_TYPE_ITEM, 1);
                if (pack != 0) {
                    script = (ItemDef *)DataPack_GetScript(pack, (u32)args->item);
                }
            }
        } else {
            script = args->item;
        }
        if (script != NULL) {
            scriptSpawn.pos = *(Vec4Words *)g_zeroVector;
            ((f32 *)&scriptSpawn.pos)[1] += script->spawnHeight;
            scriptSpawn.vel[0] = 0.0f;
            scriptSpawn.vel[1] = 0.0f;
            scriptSpawn.vel[2] = 0.0f;
            scriptSpawn.def = script;
            scriptSpawn.rot[3] = 1.0f;
            scriptSpawn.rot[0] = 0.0f;
            scriptSpawn.rot[1] = 0.0f;
            scriptSpawn.rot[2] = 0.0f;
            scriptSpawn.drawDistance = 0.0f;
            item = (ItemThing *)ThingManager_DARYL_CreateThing(THING_ITEM, &scriptSpawn);
            if (item != NULL) {
                item->flags |= 1;
            }
        }
        break;
    }
    if (item == NULL) {
        return NULL;
    }
    for (i = 0; (u32)i < args->numVehicles; i++) {
        if (args->vehicles[i]->car != NULL) {
            CarA_ProcessItemPickup(args->vehicles[i]->car, item);
        }
    }
    return (void *)1;
}

/* Plays a sound sequence (queued or at once), or stops every playing instance of one,
   or clears all the queues. Falls off the end without a value when stopping. */
s32 ActionPlaySoundSequence(SoundSequenceAction *action) {
    u32 sequenceId = action->sequence;
    SoundSequenceThing *sequence;
    u8 *vtable;

    if (action->play != 0) {
        if (sequenceId != 0) {
            if (action->queued != 0) return (s32)SoundSequence_PlayQueued((void *)sequenceId, 0);
            else return SoundSequence_Play(sequenceId, 0);
        }
    } else if (action->queued != 0) {
        return SoundSequence_ClearQueue();
    } else {
        sequence = *(SoundSequenceThing **)(g_thingManager + THING_MANAGER_ACTIVE_LIST);
        vtable = g_soundSeqVTable;
        while (sequence != NULL) {
            if ((u8 *)sequence->vtable == vtable && sequence->sequence == sequenceId) {
                ((void (*)(SoundSequenceThing *))sequence->vtable[1])(sequence);
            }
            sequence = sequence->next;
        }
    }
}

s32 ActionCreatureChangeMode(CreatureActionList *args) {
    CreatureActionTarget *target;
    u32 i;
    CreatureModeTarget *object;
    u8 *creature;

    target = (CreatureActionTarget *)args;
    for (i = 0; i < args->count; target = (CreatureActionTarget *)((u8 *)target + 4), i++) {
        object = target->object;
        creature = object->creature;
        switch (args->mode) {
        case CREATURE_ACTION_RELEASE:
            object->mode = 0;
            if (creature != NULL) {
                object->creature = NULL;
                Creature_Release(creature);
            }
            break;
        case CREATURE_ACTION_ENABLE:
            object->mode = 1;
            break;
        case CREATURE_ACTION_DIE:
            object->mode = 0;
            if (creature != NULL) {
                object->creature = NULL;
                Creature_MotionStateInitDeath(creature);
            }
            break;
        case CREATURE_ACTION_RELEASE_ALT:
            object->mode = 0;
            if (creature != NULL) {
                object->creature = NULL;
                Creature_Release(creature);
            }
            break;
        case CREATURE_ACTION_ENABLE_AND_DIE:
            object->mode = 1;
            if (creature != NULL) {
                object->creature = NULL;
                Creature_MotionStateInitDeath(creature);
            }
            break;
        }
    }
    return 1;
}
