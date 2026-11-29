/* Player: players, human input and control readers. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "player.h"
#include "physical_object.h"
#include "nav.h"
#include "action.h"
#include "target_arrow.h"

/* Only used by PlayerManager. */
s32 g_aiHoldIndex;

void Player_RefreshInterface();
void Player_Init();
s32 ThingManager_GetActiveCars(u32 *, s32);
void SubMatrixToQuaternion(void *, void *);
void SetOrientation(f32 *, f32, f32, f32);
void *World_GetTileCar(u32);
extern s8 g_bWaitingForRoundReset;
extern s32 g_playbackStatus;
typedef struct PlayerControl {
    s8 stickX;
    s8 stickY;
    u8 btnA;
    u8 btnB;
    u8 pad_04[8];
    u32 bits;
    u8 pad_10[1];
    u8 flagA;
    u8 flagB;
    u8 flagC;
    u8 pad_14[8];
    u8 btnC;
    u8 pad_1D[0x2C - 0x1D];
    void *obj;
    u8 pad_30[0x6C - 0x30];
    u32 ctrlFlags;
    u8 pad_70[0xB8 - 0x70];
    u8 keyMap[14];
    u8 mode;
    u8 mode2;
    s32 device;
    u32 count;
    u8 pad_D0[4];
    u32 list[16];
} PlayerControl;
s8 Player_IsHuman(void *);
void *memcpy();
s32 PlayerManager_RemovePlayer(void *);
void strcpy();
int sprintf(void *, void *, ...);
void TimeHandler_SetSlowMotion(void);
void CameraManager_ReturnAllToPlayer(void);
typedef struct PlayerHumanState {
    u8 pad_00[0x32];
    u8 cheatAction;
    u8 pad_33[0x6C - 0x33];
    u32 flags;
    u8 pad_70[0xCC - 0x70];
    u32 buttonCount;
    u8 pad_D0[0xD8 - 0xD0];
    u32 buttonHistory[12];
} PlayerHumanState;
void PlayerHuman_Init(u8 *p);
void PlayerHuman_Heartbeat(u8 *p);
void Player_Heartbeat(void *);
s32 Player_NULL(void);
s32 RandomAdd_s32(s32, s32);
void PSVECNormalize(f32 *, f32 *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
extern u32 g_iDeltaTimeMS;
f32 PSVECSquareDistance(f32 *a, f32 *b);
extern u8 g_keyBinding[144];
extern u8 g_carAVTable[];
s32 Player_DefaultControlReader(u8 *);
u32 ThingManagerList_GetByType(void *, s32);
void WildCardRack_Add(void *, s16);
typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
extern u8 g_bFreezeWorld;
void *ThingManager_DARYL_CreateThing(s32, void *);
void Dprintf(void *, ...);
u32 GameSettings_GetCodeVariable(s32, s32);
extern f32 DistanceXYZ(f32 *, f32 *, f32 *);
s32 Player_AIControlReader(s8 *ctl);
f32 LinearPointTest(void *, void *, void *);
void *memset(void *, int, u32);
s8 Timer_Interrupt300(void);
void CarA_SetSlavePlayers(void *carArg);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void *GameSettings_GetControllerSettings(s32 playerNum);
void InterfaceManager_ReleaseInterface(u32);
void InterfaceManager_SetOffset(s32 index, f32 offsetX, f32 offsetY);
s8 Input_GetAnalog(s32,s16 *,s16 *,s16 *,s16 *);
s8 Input_KeyPress(s32,u8);
u32 InterfaceManager_Create(s32, s32, s32);
typedef struct PlayerInterfaceOwner {
    u8 pad_00[0x68];
    u32 interfaceId;
} PlayerInterfaceOwner;
s32 InterfaceManager_GetTargetArrowNearestNavPoint(void);
s32 NavHolder_GetTotalNavPoints(void);
void NavHolder_FillPointerArrayPath(void *node, void **out, u32 capacity);
void NavHolder_UseMainRouteOnly(void);
void *NavHolder_FindPath(s32 startIdx, s32 endIdx);
s32 NavHolder_GetNavPoint(s32 index);
s32 NavHolder_GetFirstWayPoint(void);
s8 OBoxHitsTerrainAndObjectsZeroTime(void *, void *, s32);
s32 Playback_GetElement(void);
void Playback_PutElement(s32 element);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Returns 1 if the player exists and uses the default (human) control reader, else 0. */
s8 Player_IsHuman(void *playerPtr) {
    Player *player = (Player *)playerPtr;
    s32 result = 0;
    if (player != NULL && player->controlReader == (void *)Player_DefaultControlReader) {
        result = 1;
    }
    return result;
}

void PlayerHuman_SetDefaultControls(void *playerArg, s32 scheme);
/* Initializes a human player: base player init, port 0, default controls, cleared flags, and the control-state pointer. */
void PlayerHuman_Init(u8 *p) {
    Player *player = (Player *)p;
    Player_Init(p, 0);
    player->inputPort = 0;
    PlayerHuman_SetDefaultControls(p, 0);
    player->flags = 0;
    player->controlState = p + 0x118;
}

extern void Control_ClearControl();
/* Fields of a player slot touched by Player_Init (the Player layout, player.h). */
typedef struct PlayerSlot {
    char pad_00[0x31];
    char viewIndex;         /* 0x31 */
    char pad_32[2];
    int deadTime;           /* 0x34 */
    char pad_38[4];
    int vehicle;            /* 0x3C */
    char name;              /* 0x40: first character */
    char pad_41[0x27];
    int interfaceId;        /* 0x68 */
    int flags;              /* 0x6C */
    char pad_70;            /* 0x70..0xa7 is cleared on init */
    char interfaceDirty;    /* 0x71 */
    char pad_72[0x22];
    short creatureCounts[8]; /* 0x94, all reset to 30 */
    char pad_a4[8];
    short lastNavPoint;     /* 0xAC */
    short nextNavId;        /* 0xAE */
} PlayerSlot;
/* Resets a player slot to its defaults: clears control state and the 0x70..0xa7 block, sets the counters to 30 and the last two ids to -1. */
void Player_Init(char *p) {
    PlayerSlot *player = (PlayerSlot *)p;
    Control_ClearControl();
    player->name = 0;
    player->viewIndex = 0;
    player->vehicle = 0;
    player->interfaceId = -1;
    player->flags = 0;
    memset(&player->pad_70, 0, 0x38);
    player->interfaceDirty = 1;
    player->deadTime = 0;
    player->creatureCounts[0] = 30;
    player->creatureCounts[1] = 30;
    player->creatureCounts[2] = 30;
    player->creatureCounts[3] = 30;
    player->creatureCounts[4] = 30;
    player->creatureCounts[5] = 30;
    player->creatureCounts[6] = 30;
    player->creatureCounts[7] = 30;
    player->creatureCounts[7] = 0;
    player->flags = 0;
    player->lastNavPoint = -1;
    player->nextNavId = -1;
}
s32 Input_GetPlayerDevice(s32);
/* Sets a player's display name and slot number; for human-controlled players (default control reader) also looks up the input device for that slot. */
void Player_SetName(Player *player, s32 slot, char *name) {
    s32 isHuman;
    strcpy(player->name, name);
    player->playerNumber = slot;
    isHuman = 0;
    if (player != NULL && player->controlReader == (void *)Player_DefaultControlReader) {
        isHuman = 1;
    }
    if (isHuman != 0) {
        player->inputPort = Input_GetPlayerDevice(player->playerNumber);
    }
}

/* Recreates the player's HUD interface from the car's current interface info, when the player has
   the 0x10 flag set and a car. The car fills in the info: the interface type (0 = none) and the
   screen offset. */
void Player_RefreshInterface(void *playerArg) {
    Player *player = playerArg;
    PlayerInterfaceInfo info;
    void InterfaceManager_ReleaseInterface(u32);
    u32 InterfaceManager_Create(s32, s32, s32);
    void InterfaceManager_SetOffset(s32, f32, f32);

    if (player->car != NULL && (player->flags & 0x10)) {
        PlayerCar *car;
        void *vtab;
        void (*fn)(void *, void *);
        memset(&info, 0, 0xD0);
        player->flags |= 0x200;
        car = player->car;
        vtab = car->vtable;
        fn = *(void (**)(void *, void *))((u8 *)vtab + 0x20);
        fn(car, &info);
        if (player->interfaceId < 0xFFFFFFFF) {
            InterfaceManager_ReleaseInterface(player->interfaceId);
            player->interfaceId = -1;
        }
        if (info.interfaceType != 0) {
            player->interfaceId = InterfaceManager_Create(info.interfaceType, (s32)player, 0);
            InterfaceManager_SetOffset(player->interfaceId, (f32)info.offsetX, (f32)info.offsetY);
            player->interfaceDirty = 1;
        }
        player->flags &= ~0x200;
    }
}

/* Releases the player's interface unless it holds the invalid id (-1). */
void Player_ReleaseInterface(PlayerInterfaceOwner *player) {
    u32 interfaceId = player->interfaceId;

    if (interfaceId + 0x10000 != 0xFFFF) {
        InterfaceManager_ReleaseInterface(interfaceId);
    }
}

/* A player's car or creature, as Player_SetThing sees it. */
typedef struct PlayerThing {
    u8 pad_00[0x8C];
    void *vtable;           /* 0x8C: g_carAVTable or g_creatureVTable */
    u8 pad_90[4];
    void *player;           /* 0x94: the player controlling it */
    u8 pad_98[0x10];
    s32 startData;          /* 0xA8: start data copied into the player */
    u8 pad_AC[0xC];
    s32 creatureConfig;     /* 0xB8 */
    u8 pad_BC[0x300];
    s32 carConfig;          /* 0x3BC */
} PlayerThing;

typedef struct PlayerSetThingTarget {
    u8 pad_00[0x2C];
    PlayerThing *thing;     /* 0x2C */
    u8 pad_30[8];
    s32 startData;          /* 0x38 */
    s32 config;             /* 0x3C */
} PlayerSetThingTarget;

/* Attaches a thing (car or creature) to a player: links the thing back to the player,
   copies the thing's start data and config into the player, and resets AI cars. */
void Player_SetThing(void *playerArg, void *thingArg) {
    extern u8 g_carAVTable[];
    extern u8 g_creatureVTable[];
    void CarA_SetSlavePlayers(void *);
    void AI_Car_Reset(void *);
    void Thing_SetSlavePlayers(u8 *);
    PlayerSetThingTarget *player = playerArg;
    PlayerThing *thing = thingArg;

    player->thing = thing;
    if (thing != NULL) {
        player->thing->player = player;
        player->startData = thing->startData;
        if (thing->vtable == (void *)g_carAVTable) {
            player->config = thing->carConfig;
            CarA_SetSlavePlayers(thing);
            if (!Player_IsHuman(player)) {
                AI_Car_Reset(player);
            }
        } else if (thing->vtable == (void *)g_creatureVTable) {
            player->config = thing->creatureConfig;
        }
        Thing_SetSlavePlayers((u8 *)thing);
        Player_RefreshInterface(player);
    }
}

typedef struct PlayerInput {
    char pad_00[0x20];
    s8 (*poll)(struct PlayerInput *); /* 0x20, input poll callback */
} PlayerInput;

/* Calls the input's poll callback; returns 1 if it reported activity, else 0. */
s32 Player_InputHeartbeat(void *inputArg) {
    PlayerInput *input = (PlayerInput *)inputArg;
    s8 (*poll)(PlayerInput *) = input->poll;
    return poll(input) != 0;
}

/* Object attached to a player; its vtable's slot 8 fills an interface info record. */
typedef struct AttachedObj {
    u8 pad_00[0x8C];
    u32 *vtable;
} AttachedObj;

typedef struct PlayerState {
    u8 pad_00[0x2C];
    AttachedObj *attached;     /* 0x2C */
    u8 pendingStatus;          /* 0x30 */
    u8 pad_31[0x40];
    u8 countDirty;             /* 0x71 */
    u8 pad_72[0xA];
    s32 count;                 /* 0x7C */
} PlayerState;

typedef struct InterfaceInfo {
    u8 pad_00[0x74];
    char text[0xC];            /* 0x74 */
    u8 status;                 /* 0x80 */
} InterfaceInfo;

/* Fills the interface info record for a player: the status comes from the attached object's
   vtable hook, or from the pending flag at +0x30. When countDirty is set, writes the count into
   the info's text buffer. */
void Player_GetInterfaceInfo(PlayerState *player, InterfaceInfo *info) {
    extern char sInterfaceCountFmt[4];
    if (player->attached != NULL) {
        u32 *vt;
        info->status = 0;
        vt = player->attached->vtable;
        ((void (*)(void *, void *))vt[8])(player->attached, info);
    } else {
        info->status = 2;
        if (player->pendingStatus != 0) {
            info->status = 1;
            player->pendingStatus = 0;
        }
    }
    if (player->countDirty != 0) {
        sprintf(info->text, sInterfaceCountFmt, player->count);
        player->countDirty = 0;
    }
}

/* Detaches the player's linked thing on death: clears the link, sets the detached flag and resets the thing's field 0x94. */
void Player_DetachThingDeath(void *playerArg)
{
    Player *player;
    PlayerCar *car;
    car = ((Player *)playerArg)->car;
    (player = (Player *)playerArg)->car = NULL;
    player->carLost = 1;
    if (car != NULL) {
        car->player = NULL;
    }
}

/* Per-frame update for a human player: feeds the car's force-feedback state to the input
   device (unless the car is flagged as disabled), then runs the base player heartbeat. */
void PlayerHuman_Heartbeat(u8 *p) {
    Player *player = (Player *)p;
    PlayerCar *car;
    u8 strengthLow;
    u8 strengthHigh;
    s32 unused;
    car = player->car;
    if (car != NULL && !(car->flags & 2)) {
        ForceFeedback_GetForce((u8 *)car->position, &strengthLow, &strengthHigh, &unused);
        Input_SetAlternativeForceFeedback(player->inputPort, strengthLow, strengthHigh);
    }
    Player_Heartbeat(p);
}

extern u8 g_creatureVTable[];
s32 World_GetTotalTiles_Car(void);
int WildCardRack_JettisonAll(void *rack);
void AI_Car_Reset(void *);
void Thing_SetSlavePlayers(u8 *owner);
/* Vtable call on a player's car or creature. */
#define THING_VCALL(t, slot, type) (*(type *)((u8 *)(t)->vtable + (slot) * 4))
typedef s32 (*NavPointFn)(void *);
typedef void *(*CollisionFn)(void *);
typedef void (*InterfaceInfoFn)(void *, void *);

/* Points the target arrow at the next route point when it changed. */
#define TARGET_ARROW_SET_OVERRIDE(pos) \
    if (TARGET_ARROW->overridePos != (pos)) { \
        TARGET_ARROW->prevPos = TARGET_ARROW->overridePos; \
        TARGET_ARROW->overrideTime = 0; \
        TARGET_ARROW->overridePos = (pos); \
    }

#define CODE_VAR_RESPAWN_MODE 0x12D /* >= 3: at the last nav point, 2: farthest start from the other cars */
#define ROUTE_SEARCH_INTERVAL 900  /* ms, plus up to ROUTE_SEARCH_JITTER */
#define ROUTE_SEARCH_JITTER   100
#define ROUTE_ARROW_LOOKAHEAD 6    /* route segments the arrow may skip ahead */
#define RESPAWN_HEIGHT        10.0f
#define RESPAWN_NUDGE         10.0f

/* Per-frame player update: the view-change button, the car's route to the target arrow (the
   arrow follows the route for humans), and respawning a new car once the old one has been gone
   PLAYER_RESPAWN_DELAY ms and the player presses fire. */
#pragma dont_inline on
void Player_Heartbeat(void *playerArg)
{
    struct {
        Vec4Words pos;
        f32 quat[4];
        s32 pad[4];
        VehicleConfig *vehicle;
        f32 b;
        s32 c;
        void *player;
    } params;
    f32 mtx[4][4] __attribute__((aligned(16)));
    u32 cars[8];
    f32 dist;
    f32 *carPos;
    f32 *pos;
    u8 *pp;
    NavPoint *a;
    s32 i;
    NavPoint *b;
    VehiclePlacement *placement;
    PlayerCar *newCar;
    PlayerCar *car;
    Player *p;
    s32 is_human;
    f32 k;
    f32 total;

    p = (Player *)playerArg;
    car = p->car;
    if (p->controls.buttons & CONTROL_CHANGE_VIEW) {
        p->viewIndex++;
    }
    if (p->car == NULL) {
        p->deadTime += g_iDeltaTimeMS;
    } else if (p->thingKind == THING_KIND_CAR && TARGET_ARROW->targetPos != NULL) {
        car->routeTimer -= g_iDeltaTimeMS;
        if (car->routeTimer <= 0 && (u32)NavHolder_GetTotalNavPoints() != 0) {
            s32 targetNav = InterfaceManager_GetTargetArrowNearestNavPoint();
            s32 carNav = THING_VCALL(car, THING_VT_GET_NEAREST_NAV_POINT, NavPointFn)(car);
            if (targetNav != -1 && carNav != -1) {
                NavPoint *path;
                NavHolder_UseMainRouteOnly();
                path = NavHolder_FindPath(carNav, targetNav);
                NavHolder_FillPointerArrayPath(path, (void **)car->navRoute, 7);
                if (path != NULL) {
                    car->routeLength = path->cost;
                }
            }
            car->routeTimer = RandomAdd_s32(ROUTE_SEARCH_INTERVAL, ROUTE_SEARCH_JITTER);
        }
        /* drop the route segments the car is already past */
        total = car->routeLength;
        carPos = car->position;
        k = 0.0f;
        pp = (u8 *)car;
        for (i = 0; i < 6; i++, pp += 4) {
            /* per-pass copy of carPos (the first pass always runs, so pos is set after the loop);
               the copy reproduces the original register allocation */
            pos = carPos;
            a = *(NavPoint **)(pp + CAR_NAV_ROUTE);
            b = *(NavPoint **)(pp + CAR_NAV_ROUTE + 4);
            if (a == NULL || b == NULL) {
                break;
            }
            if (LinearPointTest(pos, a, b) < k) {
                break;
            }
            total -= Sqrt(PSVECSquareDistance((f32 *)a, (f32 *)b));
        }
        if (a != NULL && b != NULL) {
            DistanceXYZ(pos, (f32 *)a, &dist);
            car->routeDistance = dist + total;
            is_human = 0;
            if (p != NULL && p->controlReader == (void *)Player_DefaultControlReader) {
                is_human = 1;
            }
            if (is_human) {
                k = 3.0e2f;
                for (; i < ROUTE_ARROW_LOOKAHEAD && dist < k; i++) {
                    a = car->navRoute[i];
                    b = car->navRoute[i + 1];
                    if (a == NULL || b == NULL) {
                        TARGET_ARROW_SET_OVERRIDE(NULL)
                        break;
                    }
                    dist += Sqrt(PSVECSquareDistance((f32 *)a, (f32 *)b));
                }
                TARGET_ARROW_SET_OVERRIDE(b)
            }
        } else {
            DistanceXYZ(car->position, TARGET_ARROW->targetPos, &car->routeDistance);
            is_human = 0;
            if (p != NULL && p->controlReader == (void *)Player_DefaultControlReader) {
                is_human = 1;
            }
            if (is_human) {
                TARGET_ARROW_SET_OVERRIDE(NULL)
            }
        }
    } else if (GameSettings_GetCodeVariable(CODE_VAR_RESPAWN_MODE, 0) >= 3) {
        /* no target: keep a route to the first way point (past the skipped ones) */
        car->routeTimer -= g_iDeltaTimeMS;
        if (car->routeTimer <= 0 && (u32)NavHolder_GetTotalNavPoints() != 0) {
            s32 targetNav;
            s32 carNav = THING_VCALL(car, THING_VT_GET_NEAREST_NAV_POINT, NavPointFn)(car);
            targetNav = NavHolder_GetFirstWayPoint();
            while (((NavPoint *)NavHolder_GetNavPoint(targetNav))->skip == 1) {
                targetNav = ((NavPoint *)NavHolder_GetNavPoint(targetNav))->skipTo;
            }
            if (targetNav != -1 && carNav != -1) {
                NavPoint *path;
                NavHolder_UseMainRouteOnly();
                path = NavHolder_FindPath(carNav, targetNav);
                NavHolder_FillPointerArrayPath(path, (void **)car->navRoute, 7);
                if (path != NULL) {
                    car->routeLength = path->cost;
                }
            }
            car->routeTimer = RandomAdd_s32(ROUTE_SEARCH_INTERVAL, ROUTE_SEARCH_JITTER);
        }
    }

    if (p->car == NULL && p->deadTime > PLAYER_RESPAWN_DELAY && !(p->flags & PLAYER_FLAG_NO_CONTROL) &&
        !g_bWaitingForRoundReset && p->controls.useItem != 0 && p->vehicle != NULL && p->thingKind == THING_KIND_CAR) {
        placement = p->placement;
        if (placement != NULL && placement->respawns == 0) {
            PlayerManager_RemovePlayer(p);
            return;
        }
        if (placement == NULL) {
            return;
        }
        params.player = p;
        params.vehicle = placement->vehicle;
        params.b = 0.0f;
        if (GameSettings_GetCodeVariable(CODE_VAR_RESPAWN_MODE, 0) >= 3 && p->lastNavPoint != -1) {
            /* at the nav point where the car died, facing the next one; nudged around until it fits */
            u8 tries = 0;
            params.pos = *(Vec4Words *)NavHolder_GetNavPoint(p->lastNavPoint);
            memcpy(mtx, &g_identity, 0x40);
            if (p->nextNavId != -1) {
                PSVECSubtract(NavHolder_GetNavPoint(p->nextNavId), NavHolder_GetNavPoint(p->lastNavPoint), mtx[2]);
                if (PSVECSquareMag(mtx[2])) {
                    PSVECNormalize(mtx[2], mtx[2]);
                }
                mtx[1][0] = 0.0f;
                mtx[1][1] = 1.0f;
                mtx[1][2] = 0.0f;
                mtx[1][3] = 0.0f;
                PSVECCrossProduct(mtx[1], mtx[2], mtx[0]);
                PSVECCrossProduct(mtx[2], mtx[0], mtx[1]);
                if (PSVECSquareMag(mtx[0])) {
                    PSVECNormalize(mtx[0], mtx[0]);
                }
                if (PSVECSquareMag(mtx[1])) {
                    PSVECNormalize(mtx[1], mtx[1]);
                }
            }
            p->nextNavId = -1;
            p->lastNavPoint = -1;
            ((f32 *)&params.pos)[1] += RESPAWN_HEIGHT;
            SubMatrixToQuaternion(mtx, params.quat);
            newCar = ThingManager_DARYL_CreateThing(THING_KIND_CAR, &params);
            do {
                *(Vec4Words *)newCar->position = params.pos;
                newCar->flags |= THING_FLAG_TRANSLATED;
                if (OBoxHitsTerrainAndObjectsZeroTime(THING_VCALL(newCar, THING_VT_GET_ORIENTED_COLLISION, CollisionFn)(newCar), newCar, 0)) {
                    switch (tries++) {
                    case 0:
                        ((f32 *)&params.pos)[2] -= RESPAWN_NUDGE;
                        break;
                    case 1:
                        ((f32 *)&params.pos)[0] += RESPAWN_NUDGE;
                        break;
                    case 2:
                        ((f32 *)&params.pos)[2] += RESPAWN_NUDGE;
                        break;
                    case 3:
                        ((f32 *)&params.pos)[2] += RESPAWN_NUDGE;
                        break;
                    case 4:
                        ((f32 *)&params.pos)[0] -= RESPAWN_NUDGE;
                        break;
                    case 5:
                        ((f32 *)&params.pos)[0] -= RESPAWN_NUDGE;
                        break;
                    case 6:
                        ((f32 *)&params.pos)[2] -= RESPAWN_NUDGE;
                        break;
                    case 7:
                        ((f32 *)&params.pos)[2] -= RESPAWN_NUDGE;
                        break;
                    default:
                        tries = 0;
                        ((f32 *)&params.pos)[0] += RESPAWN_NUDGE;
                        ((f32 *)&params.pos)[2] += RESPAWN_NUDGE;
                        *(Vec4Words *)newCar->position = params.pos;
                        newCar->flags |= THING_FLAG_TRANSLATED;
                        break;
                    }
                } else {
                    tries = 0;
                }
            } while (tries != 0);
        } else if (GameSettings_GetCodeVariable(CODE_VAR_RESPAWN_MODE, 0) == 2) {
            /* at the start point farthest from every active car */
            VehiclePlacement *tile;
            VehiclePlacement *best = NULL;
            u32 n;
            u8 t;
            u8 c;
            f32 minDist;
            f32 bestDist;
            n = ThingManager_GetActiveCars(cars, 8);
            bestDist = 0.0f;
            for (t = 0; t < (u32)World_GetTotalTiles_Car(); t++) {
                tile = World_GetTileCar(t);
                if ((u32)tile->mode == 1) {
                    minDist = 1.0e10f;
                    for (c = 0; c < n; c++) {
                        f32 d = PSVECSquareDistance(((PlayerCar *)cars[c])->position, tile->position);
                        if (minDist > d) {
                            minDist = d;
                        }
                    }
                    if (bestDist < minDist) {
                        bestDist = minDist;
                        best = tile;
                    }
                }
            }
            params.pos = *(Vec4Words *)best->position;
            ((f32 *)&params.pos)[1] += RESPAWN_HEIGHT;
            SetOrientation(mtx[0], best->angles[1], best->angles[0], best->angles[2]);
            SubMatrixToQuaternion(mtx, params.quat);
            newCar = ThingManager_DARYL_CreateThing(THING_KIND_CAR, &params);
        } else {
            /* at its own start point */
            params.pos = *(Vec4Words *)placement->position;
            ((f32 *)&params.pos)[1] += RESPAWN_HEIGHT;
            SetOrientation(mtx[0], placement->angles[1], placement->angles[0], placement->angles[2]);
            SubMatrixToQuaternion(mtx, params.quat);
            newCar = ThingManager_DARYL_CreateThing(THING_KIND_CAR, &params);
        }
        p->deadTime = 0;
        placement->car = newCar;
        p->car = newCar;
        if (newCar != NULL) {
            /* Player_SetThing, inlined */
            p->car->player = p;
            p->thingKind = newCar->kind;
            if (newCar->vtable == (void *)g_carAVTable) {
                p->vehicle = (VehicleConfig *)newCar->config;
                CarA_SetSlavePlayers(newCar);
                is_human = 0;
                if (p != NULL && p->controlReader == (void *)Player_DefaultControlReader) {
                    is_human = 1;
                }
                if (!is_human) {
                    AI_Car_Reset(p);
                }
            } else if (newCar->vtable == (void *)g_creatureVTable) {
                p->vehicle = (VehicleConfig *)((PlayerThing *)newCar)->creatureConfig;
            }
            Thing_SetSlavePlayers((u8 *)newCar);
            if (p->car != NULL && (p->flags & PLAYER_FLAG_HAS_INTERFACE)) {
                /* Player_RefreshInterface, inlined */
                PlayerInterfaceInfo info;
                PlayerCar *t;
                memset(&info, 0, 0xD0);
                p->flags |= PLAYER_FLAG_REFRESHING;
                t = p->car;
                THING_VCALL(t, THING_VT_GET_INTERFACE_INFO, InterfaceInfoFn)(t, &info);
                if (p->interfaceId < 0xFFFFFFFF) {
                    InterfaceManager_ReleaseInterface(p->interfaceId);
                    p->interfaceId = -1;
                }
                if (info.interfaceType != 0) {
                    p->interfaceId = InterfaceManager_Create(info.interfaceType, (s32)p, 0);
                    InterfaceManager_SetOffset(p->interfaceId, (f32)info.offsetX, (f32)info.offsetY);
                    p->interfaceDirty = 1;
                }
                p->flags &= ~PLAYER_FLAG_REFRESHING;
            }
        }
        newCar->placement = placement;
        /* restock the wild card the placement starts with */
        if (p->placement->wildCard != NULL) {
            u32 rack = ThingManagerList_GetByType(p->placement->car->slaves, THING_KIND_WILD_CARD_RACK);
            WildCardScript *card;
            WildCardRack_JettisonAll((void *)rack);
            card = p->placement->wildCard;
            ((void (*)(void *, void *, s32))WildCardRack_Add)((void *)rack, card, card->info->type);
        }
    }
}
/* Resets the player's control map (16 bytes at 0xB8) and fills it from the
   default key binding table row for the given control scheme: 14 button
   mappings plus two extra settings stored at 0xC6/0xC7. */
void PlayerHuman_SetDefaultControls(void *playerArg, s32 scheme) {
    Player *player = playerArg;
    s32 row;
    u16 i;
    memset(player->keyMap, 0, 0x10);
    for (i = 0; i < 14; i++) player->keyMap[i] = 0xFF;
    row = scheme + 1;

    for (i = 0; i < 14; i++) player->keyMap[g_keyBinding[i + 2]] = (g_keyBinding + row * 16)[i + 2];
    player->stickMode = (g_keyBinding + row * 16)[0];
    player->cStickMode = (g_keyBinding + row * 16)[1];
}

extern u8 g_keyBinding[144];
/* Builds the player's button->action map (at +0xB8) from a binding record:
   bytes 2..15 of the record give the value stored at the slot named by the
   default table; bytes 0 and 1 are copied to +0xC6/+0xC7. */
void PlayerHuman_SetControlBinding(Player *player, u8 *binding)
{
    u16 i;

    memset(player->keyMap, 0, 0x10);
    for (i = 0; i < 14; i++) player->keyMap[i] = 0xFF;
    for (i = 0; i < 14; i++) player->keyMap[g_keyBinding[i + 2]] = binding[i + 2];
    player->stickMode = binding[0];
    player->cStickMode = binding[1];
}

/* Empty player callback; does nothing and returns 0. */
s32 Player_NULL(void) {
    return 0;
}

/* Matches the player's recent button-press history against cheat combos: a 13-press code unlocks cheat mode (flag 0x20); once unlocked, 4/6-press codes trigger cheat actions (slow motion, camera reset, world freeze toggle, cheatAction ids). */
void PlayerHuman_EvaluateCombo(PlayerHumanState *player) {
    u32 count;

    if (!(player->flags & 0x20)) {
        if (player->buttonCount == 0xD && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x800) && (player->buttonHistory[2] & 0x800) && (player->buttonHistory[3] & 4) && (player->buttonHistory[4] & 4) && (player->buttonHistory[5] & 8) && (player->buttonHistory[6] & 8) && (player->buttonHistory[7] & 0x20) && (player->buttonHistory[8] & 0x20) && (player->buttonHistory[9] & 0x800) && (player->buttonHistory[10] & 0x800) && (player->buttonHistory[11] & 0x800)) {
            player->flags |= 0x20;
        }
        return;
    }

    count = player->buttonCount;
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 4) && (player->buttonHistory[2] & 4)) return;
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 4) && (player->buttonHistory[2] & 8)) {
        player->cheatAction = 7;
        return;
    }
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 4) && (player->buttonHistory[2] & 0x10)) return;
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x800) && (player->buttonHistory[2] & 0x10)) {
        player->cheatAction = 3;
        return;
    }
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x800) && (player->buttonHistory[2] & 0x20)) {
        TimeHandler_SetSlowMotion();
        return;
    }
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x10) && (player->buttonHistory[2] & 0x10)) return;
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x10) && (player->buttonHistory[2] & 0x20)) {
        CameraManager_ReturnAllToPlayer();
        return;
    }
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 8) && (player->buttonHistory[2] & 8)) return;
    if (count == 6 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x800) && (player->buttonHistory[2] & 0x800) && (player->buttonHistory[3] & 0x20) && (player->buttonHistory[4] & 0x20)) return;
    if (count == 4 && (player->buttonHistory[0] & 0x800) && (player->buttonHistory[1] & 0x20) && (player->buttonHistory[2] & 0x20)) {
        *(s8 *)&g_bFreezeWorld = (s8) g_bFreezeWorld == 0;
        return;
    }
    if (count == 4 && (player->buttonHistory[0] & 4) && (player->buttonHistory[1] & 8) && (player->buttonHistory[2] & 8)) {
        player->cheatAction = 8;
    }
}

/* Default per-frame input reader for a player: clears the control state, then fills it
   from a replay (playback), a scripted stop, or live keys/analog sticks (recording if active). */
s32 Player_DefaultControlReader(u8 *selfArg)
{
    PlayerControl *self = (PlayerControl *)selfArg;
    s16 ax, bx, ay, by;
    u8 *key;
    u32 i;
    u32 e;

    Control_ClearControl(self);
    if (self->ctrlFlags & 1) {
        self->flagC = 0xff;
        self->flagB = 0xff;
        /* upside down: steer hard left */
        if (self->obj != 0 && ((PlayerCar *)self->obj)->up[1] < 0.0f) {
            self->stickX = -0x80;
        }
        return 1;
    }
    if ((u32)g_playbackStatus == 2) {
        e = Playback_GetElement();
        self->stickX = e;
        self->btnA = (u16)(e >> 16);
        e = Playback_GetElement();
        self->stickY = e;
        self->btnB = (u16)(e >> 16);
    } else {
    Control_ClearControl(self);
    for (i = 0; i < 14; i++) {
        u32 dst = i + 0x10;
        key = (u8 *)(i + 0xb8);
        selfArg[dst] = Input_KeyDown(self->device, selfArg[(u32)key]);
        if (Input_KeyPress(self->device, key[(u32)selfArg]) != 0) {
            self->bits |= 1 << i;
        }
    }
    if (self->flagA != 0) {
        if (self->bits != 0) {
            self->list[self->count++] = self->bits;
            if (self->count >= 0x10) {
                self->count = 0;
            }
            PlayerHuman_EvaluateCombo((void *)selfArg);
        }
    } else {
        self->count = 0;
    }
    if (!(s8)Wheel_IsConnected(self->device) && self->flagB != 0) {
        self->flagB = 0xff;
    }
    if ((s8)Input_GetAnalog(self->device, &ax, &ay, &bx, &by) != 0) {
        switch (self->mode) {
        case 1:
            self->stickX = ax;
            self->stickY = ay;
            break;
        case 2:
            self->stickX = ax;
            self->stickY = ay;
            if (self->stickY > 0) {
                self->flagB = (self->stickY & 0x7F) << 1;
            } else {
                self->flagC = (~self->stickY & 0x7F) << 1;
            }
            break;
        case 3:
            self->stickX = ax;
            self->stickY = ay;
            if (self->stickY > 0) {
                self->flagB = (self->stickY & 0x7F) << 1;
            } else {
                self->flagC = (~self->stickY & 0x7F) << 1;
            }
            break;
        case 4:
            self->stickX = ax;
            self->stickY = ay;
            if (self->stickY < 0) {
                self->flagC = (~self->stickY & 0x7F) << 1;
            }
            break;
        case 5:
            if (Timer_Interrupt300() && ay > 0) {
                self->btnC = 0xff;
            }
            break;
        case 6:
            if (Timer_Interrupt300() && ax > 0) {
                self->flagA = 0xff;
            }
            break;
        case 0:
            break;
        default:
            Dprintf("%d\n", self->mode);
            break;
        }
        switch (self->mode2) {
        case 1:
            self->stickX = bx;
            break;
        case 2:
            self->stickY = by;
            if (self->stickY >= 0) {
                if (self->flagB == 0) {
                    self->flagB = (self->stickY & 0x7F) << 1;
                }
            } else if (self->flagC == 0) {
                self->flagC = (~self->stickY & 0x7F) << 1;
            }
            break;
        case 3:
            self->stickX = bx;
            self->stickY = by;
            if (self->stickY > 0) {
                if (self->flagB == 0) {
                    self->flagB = (self->stickY & 0x7F) << 1;
                }
            } else if (self->flagC == 0) {
                self->flagC = (~self->stickY & 0x7F) << 1;
            }
            break;
        case 4:
            self->stickX = bx;
            if (by < 0 && self->flagC == 0) {
                self->flagC = (~by & 0x7F) << 1;
            }
            break;
        case 5:
            if (Timer_Interrupt300() && (by > 0x28 || by < -0x28 || bx > 0x28 || bx < -0x28)) {
                self->btnC = 0xff;
                self->bits |= 0x1000;
            }
            break;
        case 6:
            if (Timer_Interrupt300() && (by > 0x28 || by < -0x28 || bx > 0x28 || bx < -0x28)) {
                self->flagA = 0xff;
                self->bits |= 2;
            }
            break;
        case 0:
            break;
        }
    }
    if (Input_KeyDown(self->device, self->keyMap[6]) & 0xFF) {
        self->stickY = 0x7F;
    }
    if (Input_KeyDown(self->device, self->keyMap[7]) & 0xFF) {
        self->stickY = -0x7F;
    }
    if (Input_KeyDown(self->device, self->keyMap[9]) & 0xFF) {
        self->stickX = -0x7F;
    }
    if (Input_KeyDown(self->device, self->keyMap[8]) & 0xFF) {
        self->stickX = 0x7F;
    }
    if ((u32)g_playbackStatus == 1) {
        Playback_PutElement((u16)(s8)self->stickX + ((s8)self->btnA << 16));
        Playback_PutElement((u16)(s8)self->stickY + ((s8)self->btnB << 16));
    }
    }
    return 1;
}

/* AI control reader: while playback is recording, copies the player's two control words into the playback stream; while playing back, fills them from it. Returns 0 when the reader is disabled (flag bit 0 at +0x6c). */
s32 Player_AIControlReader(s8 *ctl) {
    s32 e;
    if (((Player *)ctl)->flags & PLAYER_FLAG_NO_CONTROL) {
        return 0;
    }
    if ((u32)g_playbackStatus == 2) {
        e = Playback_GetElement();
        ((u8 *)ctl)[0] = e;
        ((u8 *)ctl)[2] = (s8)(e & 0xFFFF0000) >> 16;
        e = Playback_GetElement();
        ((u8 *)ctl)[1] = e;
        ((u8 *)ctl)[3] = (s8)(e & 0xFFFF0000) >> 16;
    } else if ((u32)g_playbackStatus == 1) {
        Playback_PutElement(ctl[0] + (ctl[2] << 16));
        Playback_PutElement(ctl[1] + (ctl[3] << 16));
    }
    return 1;
}

#define VEHICLE_CONTROL_LIST 0xC /* offset of VehicleControlArgs.vehicles */
/* Takes control of the listed vehicles away from their players (VEHICLE_CONTROL_DISABLE, also
   silencing a human's force feedback) or gives it back. */
s32 ActionVehicleChangeControl(VehicleControlArgs *args) {
    u32 i;
    for (i = 0; (u8)i < args->count; i++) {
        /* byte-offset indexing: reuses the (u8)i of the loop test */
        PlayerCar *vehicle = (*(VehiclePlacement **)((u8 *)args + VEHICLE_CONTROL_LIST + ((u8)i << 2)))->car;
        if (vehicle != NULL) {
            Player *player = vehicle->player;
            if (player != NULL) {
                if (args->control == VEHICLE_CONTROL_DISABLE) {
                    int usesDefaultControls = 0;
                    if (player != NULL && player->controlReader == Player_DefaultControlReader) {
                        usesDefaultControls = 1;
                    }
                    if (usesDefaultControls) {
                        Input_SetForceFeedbackActive(player->inputPort, 0);
                    }
                    player->flags |= PLAYER_FLAG_NO_CONTROL;
                } else {
                    int usesDefaultControls = 0;
                    if (player != NULL && player->controlReader == Player_DefaultControlReader) {
                        usesDefaultControls = 1;
                    }
                    if (usesDefaultControls) {
                        void *controllerSettings = GameSettings_GetControllerSettings(player->playerNumber);
                        Input_SetForceFeedbackActive(player->inputPort, *(u8 *)controllerSettings);
                    }
                    player->flags &= ~PLAYER_FLAG_NO_CONTROL;
                }
            }
        }
    }
    return 1;
}
