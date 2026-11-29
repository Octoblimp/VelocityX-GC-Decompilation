/* AI_Car: the driver of computer-controlled cars: targets, nav paths, weapons
   and the state machine. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "world.h"
#include "action.h"
#include "ai.h"
#include "player.h"
#include "thing.h"
#include "item.h"
#include "thing_params.h"
#include "physical_object.h"
#include "GameSettings.h"
#include "camera.h"

#pragma use_lmw_stmw on

typedef struct { f32 x, y, z, w; } CamVec4;

extern u32 g_iDeltaTimeMS;
extern u8 g_carAVTable[];
extern u8 g_itemVTable[72];
extern u8 g_zeroVector[32];
extern s32 g_attackDelay;
extern CameraManager g_cameraManager;

void CarA_Release();
f32 MagnitudeVector();
f32 _fabs(f32);
void SubMatrixToQuaternion(void *, void *);
f32 RandomAdd(f32, f32);
void SetOrientation(f32 *, f32, f32, f32);
u32 GameSettings_GetCodeVariable();
s32 NavHolder_GetNavPoint(s32);
s8 Player_IsHuman(void *);
s32 PlayerManager_RemovePlayer(void *);
void AI_Car_Reset(void *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
f64 acos(f64);
f32 PSVECSquareDistance(f32 *a, f32 *b);
u32 ThingManagerList_GetByType(void *, s32);
void WildCardRack_Add();
void GenerateQuaternion(void *, void *, f32);
void QuaternionMult(void *, void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
void *ThingManager_DARYL_CreateThing(s32, void *);
s32 RandomAdd_s32(s32, s32);
void Trigger_PauseTACSystem(s8 paused);
s8 Trigger_IsTACSystemPaused(void);
f32 DistanceXYZ(f32 *, f32 *, f32 *);
void *memset(void *, int, unsigned long);
void *PlayerManager_NewAIPlayer(void *);
s32 GameSettings_GetDifficulty(void);
void Player_SetName(void *player, s32 index, char *name);
void Player_SetThing(void *player, void *thing);

s32 ActionVehicleChangeMode(VehicleActionArgs *args);

typedef struct AICarTargetSlot {
    u32 target;                 /* 0x00: 0 = free (the used slots come first) */
    s16 limitCounterA;
    s16 limitCounterB;
    s16 limitCounterC;
    s16 limitCounterD;
    f32 ageA;                   /* 0x0C: ms, see AI_Car_Heartbeat (dropped once both pass 30 s) */
    f32 ageB;                   /* 0x10 */
} AICarTargetSlot;
#define AI_PATH_MAX 32
#define AI_CAR_PATH 0x420   /* byte offset of AICarDriver.path */
#define AI_CAR_TARGET_SLOTS 0x4B0 /* byte offset of AICarDriver.targetSlots */

/* Per-car limits a target rule can carry (AICarTargetRule.limits): a car is
   matched against the counters of its AICarTargetSlot. */
typedef struct AICarTargetLimits {
    s32 limitA;                 /* 0x00: compared with limitCounterA */
    s32 limitB;                 /* 0x04: limitCounterB */
    s32 limitC;                 /* 0x08: limitCounterC */
    s32 limitD;                 /* 0x0C: limitCounterD */
    u8 mode;                    /* 0x10: 1 = a matching car is rejected */
    u8 matchAny;                /* 0x11: 1 = one counter over its limit matches, else all must be */
} AICarTargetLimits;

/* One state of an AI config's state tree: what kind of target it looks for and
   how long it runs. */
typedef struct AICarTargetRule {
    u8 kind;                    /* 0x00: 1 = human car, 3 = any car, 6..9/0xB/0xD = items, 0xA = nav point, 0xE = nav goal */
    u8 carFilter;               /* 0x01: 1 = check the car's own stats, 2 = never, 3 = use limits */
    u8 choice;                  /* 0x02: 0 = nearest, 1 = farthest, 2 = random, 3 = best weapon / along the path */
    u8 pad_03[2];
    u8 holdTimed;               /* 0x05: nonzero: kept only while holdTime runs (AI_Car_DetermineState counts it down); nav points stay valid once reached */
    u8 maxUses;                 /* 0x06: times the state may be entered, 0 = any */
    u8 pad_07[0xD];
    f32 minDist;                /* 0x14 */
    f32 maxDist;                /* 0x18 */
    f32 angle;                  /* 0x1C: centre of the angle window, degrees */
    f32 angleRange;             /* 0x20: half width of the window */
    f32 slowStartDist;          /* 0x24: AI_Car_DriveToTarget eases off between these distances */
    f32 slowEndDist;            /* 0x28 */
    u8 pad_2C[8];
    u32 holdTime;               /* 0x34 */
    s32 activeTimeMin;          /* 0x38: AICarTarget.activeTimer on entering */
    s32 activeTimeMax;          /* 0x3C */
    s32 thinkTimeMin;           /* 0x40: caps AICarDriver.heartbeatTimer while the state is active */
    s32 thinkTimeMax;           /* 0x44 */
    u32 restTimeMin;            /* 0x48: AICarTarget.restTimer on leaving; with one set the state */
    u32 restTimeMax;            /* 0x4C: also ends when its activeTimer runs out */
    u8 pad_50[8];
    union {
        AICarTargetLimits *limits;  /* 0x58: carFilter 3 */
        struct StatCondition *statCondition; /* 0x58: carFilter 1, see AI_Car_CheckLocalStats */
    };
    u32 spawnSeq;               /* 0x5C: event sequence (THING_KIND_EVENT_SEQ) spawned on the car on entering, 0 = none */
} AICarTargetRule;

/* A car's running copy of one state (AICarDriver.states), with the target it
   picked (AICarDriver.stateTargets/currentTarget point at these). */
typedef struct AICarTarget {
    AICarTargetRule *rule;      /* 0x00: NULL ends AICarDriver.states */
    u32 activeTimer;            /* 0x04: ms */
    u32 restTimer;              /* 0x08: ms before it may be entered again */
    u32 holdTime;               /* 0x0C: copied from the rule when picked */
    void *thing;                /* 0x10: the car, item or nav point */
    u8 usesLeft;                /* 0x14: from AICarTargetRule.maxUses */
    u8 pad_15[3];
} AICarTarget;                  /* 0x18 */

#define AI_STATE_MAX 0x20


/* Half a 16-byte vector moved as two words (copies compile to lwz/stw pairs). */
typedef struct Vec2Words {
    s32 w[2];
} Vec2Words;

typedef struct AICarDriver {
    PlayerControls controls;    /* 0x00: what it is pressing this frame (it is a Player) */
    u8 pad_020[0xC];
    struct PlayerCar *vehicle;  /* 0x2C: the car it drives */
    u8 pad_030[0xA8 - 0x30];
    VehiclePlacement *placement; /* 0xA8: the level placement it was spawned for */
    u8 pad_AC[0xC];
    AIAsyncEvent heartbeatEvent; /* 0xB8: the car is its own heartbeat context */
    u32 heartbeatTimer;         /* 0xC8: ms until the next think */
    u8 initialized;             /* 0xCC */
    u8 aiState;                 /* 0xCD: 1 = aligning to target, 2 = driving, 3 = idle */
    u8 pad_CE[2];
    AIConfig *aiConfig;         /* 0xD0 */
    AICarTarget states[AI_STATE_MAX]; /* 0xD4: from aiConfig's state tree (AI_Car_ResetState) */
    u8 *stateTargets[4];        /* 0x3D4: target picked for each state slot (0x60 bytes from here are cleared on spawn) */
    u8 *currentTarget;          /* 0x3E4: the target being attacked; +0x10 is its thing */
    u8 *chaseThing;             /* 0x3E8: destructible in the way (AI_Car_AsyncScanDestructibles), aimed at led by its velocity */
    u8 *targetThing;            /* 0x3EC: thing to drive to */
    u8 *targetPoint;            /* 0x3F0: point (or nav point, position first) to drive to */
    u8 pad_3F4[0xC];
    f32 aimPoint[4];            /* 0x400: where it is steering */
    f32 targetMaxDistSq;        /* 0x410: limits the current target was chosen with */
    f32 targetMinDistSq;        /* 0x414 */
    f32 targetAngle;            /* 0x418 */
    f32 targetAngleRange;       /* 0x41C */
    u8 *path[AI_PATH_MAX];      /* 0x420: nav points to the goal, NULL terminated */
    s32 navGoal;                /* 0x4A0 */
    u32 pathIndex;              /* 0x4A4: next path point, AI_PATH_MAX = none */
    s32 pathGoal;               /* 0x4A8: nav point the path was built for, -1 = none */
    u32 pathRefreshTimer;       /* 0x4AC: ms until the path is rebuilt (slower cars keep it longer) */
    AICarTargetSlot targetSlots[16]; /* 0x4B0: per target kind use limits (count assumed) */
    u32 stuckActive;            /* 0x5F0: cleared every heartbeat */
    u32 stuckTimer;             /* 0x5F4 */
    AIAsyncEvent scanEvent;     /* 0x5F8: AI_Car_AsyncScanDestructibles */
    u32 scanTimer;              /* 0x608: ms until the next destructible scan */
    u8 pad_60C[4];
    Vec2Words savedForward[2];  /* 0x610: car heading when stuck recovery began */
    Vec2Words lastPosition[2];  /* 0x620: car position last tick */
    u32 stillTicks;             /* 0x630: consecutive ticks barely moving, see AI_Car_CheckIfStuck */
    s32 recoverTimer;           /* 0x634: >0 recovering, <0 cooldown, 0 idle */
    u8 pad_638[4];
    f32 topSpeed;               /* 0x63C: AIConfig.topSpeed, rubber-banded by AI_Car_Cheat */
    s16 steer;                  /* 0x640: steering being built (AI_Car_DriveToTarget, stuck recovery) */
    u8 pad_642[2];
    AIAsyncEvent weaponEvent;   /* 0x644: the weapon heartbeat */
    u32 fireTimer;              /* 0x654: ms until it may fire again (counted down by AI_Car_Heartbeat) */
    u32 cardSwitchTimer;        /* 0x658: ms until it may select another wild card */
    f32 unk_65C;                /* 0x65C */
    f32 engageRadius;           /* 0x660 */
} AICarDriver;


/* AICarTargetRule.kind values the driver itself tests. */
#define AI_TARGET_NAV_POINT 0xA
#define AI_TARGET_NAV_GOAL  0xE  /* the race goal: used for rubber-banding */

/* A thing's nearest nav point, through its vtable. */
#define THING_NEAREST_NAV_POINT(t)     (((s32 (*)(void *))((void **)((Thing *)(t))->vtable)[THING_VT_GET_NEAREST_NAV_POINT])(t))
#define NAV_POINT(i) ((NavPoint *)NavHolder_GetNavPoint(i))

extern f32 g_fAngleScale;
extern f32 g_f32_90;
extern f32 g_f32_270;
extern s32 g_aiCarSpawnIndex;
extern f32 g_fZeroRange;
extern f32 kRayFullLength;
extern f32 g_f32_400;
/* .rodata image of a local vector initialiser, copied where it is used; an initialised local moves the copy (codegen differs) */
extern Vec4Words lbl_800CC3F4;
extern u8 g_aiActiveStateCount;
extern u8 g_aiStateNodeIndex;
extern u8 g_aiCarRuleIndex;

s32 strcmp();
s32 ThingManager_GetActiveCars(u32 *, s32);
s32 NavHolder_GetTotalNavPoints(void);
s32 AI_Car_PrepareNavPath(struct AICarDriver *, s32, s32);
void CarA_GetAngularVelocity(void *carArg, void *out);
void AI_Car_WeaponAsyncHeartbeat(void *);
void AI_Car_AsyncScanDestructibles(void *);
void *NavHolder_FindPath(s32, s32);
void NavHolder_FillPointerArrayPath(void *node, void **out, u32 capacity);
f32 LinearPointTest(void *, void *, void *);
s8 NavHolder_IsLinked(s32, s32);
static s8 AI_Car_DetermineTarget(AICarDriver *, u8 *, u8);
s32 ThingManager_GetActiveItems(u8 **list, s32 max);
s32 NavHolder_GetFirstWayPoint(void);
static s8 AI_Car_DetermineStateBranch(void *car, void *node, s8 skip);
void Control_ClearControl(void *);

/* Each call examines one tile car (round-robin via g_aiCarSpawnIndex): if it is
   within spawn range of a camera and has no thing yet, creates an AI player and
   vehicle thing for it, picking a texture by difficulty, and switches its mode. */
void AI_Car_AsyncProcess(void)
{
    struct {
        CamVec4 pos;
        f32 quat[4];
        Vec4Words vel;
        VehicleConfig *veh;
        u32 pad[2];
        AIPlayer *player;
    } createParams __attribute__((aligned(16)));
    f32 mtx[16] __attribute__((aligned(16)));
    u32 modeParams[3];
    AIPlayerParams playerParams;
    VehiclePlacement *car;
    u32 script;
    s32 difficulty;
    Camera *cam;
    u32 i;
    AIPlayer *player;
    f32 far;
    f32 near;
    f32 minDist;
    f32 dist;

    car = World_GetTileCar(g_aiCarSpawnIndex);
    if (car != NULL) {
        if (car->vehicle != NULL && car->car == NULL && car->slot > 4 && car->aiFlags != 0 && (u32)car->mode != 0) /* unsigned test, as compiled */ {
            far = car->aiRange2 * car->aiRange2;
            near = car->aiRange1 * car->aiRange1;
            minDist = far;
            difficulty = GameSettings_GetDifficulty();
            createParams.veh = car->vehicle;
            cam = g_cameraManager.cameras;
            script = 0;
            for (i = 0; i < g_cameraManager.numCameras; cam++, i++) {
                dist = PSVECSquareDistance(cam->pos, (f32 *)car);
                if (dist < minDist) {
                    minDist = dist;
                }
            }
            if (minDist <= near || minDist >= far) {
                g_aiCarSpawnIndex++;
                return;
            }
            if (difficulty == 0) {
                if (car->aiScripts[0]) {
                    script = car->aiScripts[0];
                } else if (createParams.veh->aiScripts[0]) {
                    script = createParams.veh->aiScripts[0];
                }
            } else if (difficulty == 1) {
                if (car->aiScripts[1]) {
                    script = car->aiScripts[1];
                } else if (createParams.veh->aiScripts[0]) {
                    script = createParams.veh->aiScripts[1];
                }
            } else if (difficulty == 2) {
                if (car->aiScripts[2]) {
                    script = car->aiScripts[2];
                } else if (createParams.veh->aiScripts[0]) {
                    script = createParams.veh->aiScripts[2];
                }
            } else if (difficulty == 3) {
                if (car->aiScripts[3]) {
                    script = car->aiScripts[3];
                } else if (createParams.veh->aiScripts[0]) {
                    script = createParams.veh->aiScripts[3];
                }
            }
            if (script == 0) {
                if (createParams.veh->aiScripts[0]) {
                    script = createParams.veh->aiScripts[0];
                } else if (createParams.veh->aiScripts[1]) {
                    script = createParams.veh->aiScripts[1];
                } else if (createParams.veh->aiScripts[2]) {
                    script = createParams.veh->aiScripts[2];
                } else {
                    script = createParams.veh->aiScripts[3];
                }
            }
            playerParams.script = script;
            playerParams.kind = AI_KIND_CAR;
            playerParams.flags = car->aiFlags;
            playerParams.range1 = car->aiRange1 * car->aiRange1;
            playerParams.range2 = car->aiRange2 * car->aiRange2;
            player = PlayerManager_NewAIPlayer(&playerParams);
            if (player == NULL) {
                g_aiCarSpawnIndex++;
                return;
            }
            player->placement = car;
            createParams.pos = *(CamVec4 *)car;
            createParams.pos.y += 10.0f;
            createParams.player = player;
            createParams.vel = *(Vec4Words *)g_zeroVector;
            SetOrientation(mtx, car->angles[1], car->angles[0], car->angles[2]);
            SubMatrixToQuaternion(mtx, createParams.quat);
            if ((car->car = ThingManager_DARYL_CreateThing(9, &createParams)) == NULL) {
                PlayerManager_RemovePlayer(player);
                g_aiCarSpawnIndex++;
                return;
            }
            car->car->placement = car;
            Player_SetName((u8 *)player, -1, "Dynamic AI");
            Player_SetThing(player, car->car);
            player->vehicle = car->vehicle;
            player->placement = car;
            if (car->wildCard != NULL) {
                void *rack = (void *)ThingManagerList_GetByType(car->car->slaves, 8);
                WildCardRack_JettisonAll(rack);
                WildCardRack_Add(rack, car->wildCard, car->wildCard->info->type);
            }
            modeParams[0] = car->mode;
            modeParams[1] = 1;
            modeParams[2] = (u32)car;
            ActionVehicleChangeMode((VehicleActionArgs *)modeParams);
        }
        g_aiCarSpawnIndex++;
    } else {
        g_aiCarSpawnIndex = 0;
    }
}




/* Detects an AI car that has barely moved for 10 ticks and starts a 120-tick
 * reverse-and-steer recovery maneuver; while recovering it drives the controls
 * and aborts early if the car is facing the wrong way. Returns 1 while the
 * AI controls are overridden, 0 otherwise. */
/* A car vector as word pairs, for the word copies below. */
#define CAR_WORDS(v) ((Vec2Words *)(v))
static s32 AI_Car_CheckIfStuck(void *aiArg) {
    AICarDriver *ai = (AICarDriver *)aiArg;
    s32 timer;
    f32 dot;
    s16 steerDir;
    PlayerCar *car;
    PlayerCar *savedCar;

    savedCar = car = ai->vehicle;
    if (car->stuckTime > 0x258) {
        ai->controls.stickX = 0x7F;
        return 1;
    }
    timer = ai->recoverTimer;
    if (timer == 0) {
        if (car->collisionFreeTime < 0x1F4 && PSVECSquareDistance((f32 *)ai->lastPosition, car->position) < 0.5f) {
            ai->stillTicks = ai->stillTicks + 1;
            if (ai->stillTicks >= 0xA) {
                ai->recoverTimer = 0x78;
                if (AI_AngleToTarget(savedCar, ai->aimPoint) < g_fZeroRange) {
                    steerDir = -0x7F;
                } else {
                    steerDir = 0x7F;
                }
                ai->steer = steerDir;
                ai->savedForward[0] = CAR_WORDS(savedCar->forward)[0];
                ai->savedForward[1] = CAR_WORDS(savedCar->forward)[1];
            }
        } else {
            ai->stillTicks = 0;
        }
        car = ai->vehicle;
        ai->lastPosition[0] = CAR_WORDS(car->position)[0];
        ai->lastPosition[1] = CAR_WORDS(car->position)[1];
        if (ai->recoverTimer == 0) {
            return 0;
        }
    } else if (timer < 0) {
        ai->recoverTimer = timer + 1;
        return 0;
    }
    ai->controls.stickX = ai->steer;
    ai->recoverTimer = ai->recoverTimer - 1;
    if (ai->recoverTimer == 0) {
        ai->recoverTimer = -0x78;
    }
    if (ai->vehicle->config->driveType == CAR_DRIVE_REAR) {
        ai->controls.brake = 0xFF;
        dot = PSVECDotProduct(savedCar->forward, (f32 *)ai->savedForward);
        if (dot > kRayFullLength) {
            dot = kRayFullLength;
        }
        if (dot < (-1.0f)) {
            dot = -1.0f;
        }
        if (30.0 <= 57.295780181884766 * acos(dot)) {
            ai->recoverTimer = -0x78;
        }
    } else if (ai->vehicle->config->driveType == CAR_DRIVE_NONE) {
        ai->controls.handbrake = 0xFF;
        dot = PSVECDotProduct(savedCar->forward, (f32 *)ai->savedForward);
        if (dot > kRayFullLength) {
            dot = kRayFullLength;
        }
        if (dot < (-1.0f)) {
            dot = -1.0f;
        }
        if (45.0 <= 57.295780181884766 * acos(dot)) {
            ai->recoverTimer = -0xB4;
        }
    }
    return 1;
}

/* AI steering/throttle controller: steers the AI car toward its waypoint,
   choosing throttle, reverse (the brake control) and boost from heading error and speed, then
   eases off near the target and above maxSpeed. Writes steer and those to the car's controls. */
static void AI_Car_DriveToTarget(void *aiCar, s32 *target, f32 maxSpeed)
{
    AICarDriver *car = (AICarDriver *)aiCar;
    f32 angv[4] __attribute__((aligned(16)));
    f32 distToTarget;
    f32 angleToTarget;
    PlayerCar *vehicle;
    AICarTargetRule *tuning;
    f32 waypointDistSq;
    f32 speedSq;
    f32 speed;
    f32 angleDeg;
    f32 angularRate;
    f32 turnFactor;
    f32 slowEnd;
    f32 slowStart;
    f32 slowMid;
    f32 band;
    f32 speedHi;
    f32 speedLo;
    f32 fullAbs;
    s32 v;
    s16 curSteer;
    s16 newSteer;
    s8 fullLock;
    u8 throttle;
    u8 boost;
    u8 reverse;

    vehicle = car->vehicle;
    throttle = 0;
    boost = 0;
    reverse = 0;
    waypointDistSq = PSVECSquareDistance(car->aimPoint, vehicle->position);
    speedSq = PSVECSquareMag(vehicle->velocity);
    speed = Sqrt(speedSq);
    angleToTarget = AI_AngleToTarget(vehicle, car->aimPoint);
    angleDeg = g_fAngleScale * angleToTarget;
    if (__fabs(angleDeg) <= 5.0 || 0.0f == speedSq) {
        throttle = 0xFF;
        car->steer = (s8)(-6.0f * angleDeg);
        car->controls.stickX = car->steer;
    } else if (speedSq < 1.6e3f && __fabs(angleDeg) >= 100.0 && __fabs(angleDeg) <= 125.0 && waypointDistSq < 9.0e2f) {
        reverse = 0xFF;
        if (car->vehicle->config->driveType == CAR_DRIVE_REAR) {
            car->recoverTimer = 0x50;
        } else {
            car->recoverTimer = 0x78;
        }
        car->steer = angleDeg < 0.0f ? -0x7F : 0x7F;
        *(Vec4Words *)car->savedForward = *(Vec4Words *)vehicle->forward;
    } else if (speedSq > 1.6e3f && __fabs(angleDeg) >= 45.0 && waypointDistSq < 5625.0f) {
        reverse = 0xFF;
        boost = 0xFF;
        car->steer = angleDeg < 0.0f ? 0x7F : -0x7F;
        car->controls.stickX = car->steer;
    } else {
        waypointDistSq = Sqrt(waypointDistSq / speedSq);
        CarA_GetAngularVelocity(vehicle, angv);
        angularRate = PSVECDotProduct(vehicle->up, angv);
        if (angularRate <= 0.01f) {
            angularRate = 0.01f;
        }
        turnFactor = angleToTarget / angularRate;
        if (turnFactor < g_fZeroRange) {
            turnFactor = -turnFactor;
            turnFactor += angularRate * (angularRate >= g_fZeroRange ? 3.0f : -3.0f);
        }
        turnFactor = turnFactor / waypointDistSq;
        curSteer = car->steer;
        if (curSteer == 0 || (((s32)curSteer << 16) ^ *(s32 *)&angleToTarget) < 0) {
            car->steer = -40.425358f * angleToTarget;
        }
        fullLock = angleToTarget > 0.0f ? -0x7F : 0x7F;
        if (turnFactor <= kRayFullLength) {
            throttle = 0xFF;
            car->steer = turnFactor * (f32)(fullLock - car->steer) + (f32)car->steer;
        } else {
            newSteer = turnFactor * (f32)car->steer;
            fullAbs = _fabs((f32)fullLock);
            if (_fabs((f32)newSteer) < fullAbs) {
                car->steer = newSteer;
                throttle = 0xFF;
            } else {
                car->steer = fullLock;
                boost = 0xFF;
                throttle = 0xFF;
            }
        }
    }
    DistanceXYZ(vehicle->position, (f32 *)target, &distToTarget);
    tuning = ((AICarTarget *)car->currentTarget)->rule;
    slowEnd = tuning->slowEndDist;
    slowStart = tuning->slowStartDist;
    turnFactor = slowEnd - slowStart;
    slowMid = turnFactor / 2.0f + slowStart;
    if (distToTarget < slowMid && reverse != 0xFF) {
        v = 0xFF - (s32)(255.0f * ((distToTarget - slowStart) / (slowMid - slowStart)));
        if (v > 0xFF) {
            v = 0xFF;
        }
        if (reverse < v) {
            reverse = v;
        }
        throttle = 0;
    } else if (distToTarget < slowEnd && throttle != 0) {
        v = 255.0f * ((distToTarget - slowMid) / (slowEnd - slowMid));
        if (throttle > v) {
            throttle = v;
        }
    }
    if (car->topSpeed != g_fZeroRange && (maxSpeed == g_fZeroRange || car->topSpeed < maxSpeed)) {
        maxSpeed = car->topSpeed;
    }
    band = 0.1f * maxSpeed;
    speedHi = maxSpeed + band;
    speedLo = maxSpeed - band;
    if (maxSpeed && speed > maxSpeed && reverse != 0xFF) {
        v = 255.0f * ((speed - maxSpeed) / (speedHi - maxSpeed));
        if (v > 0xFF) {
            v = 0xFF;
        }
        if (reverse < v) {
            reverse = v;
        }
        throttle = 0;
    } else if (maxSpeed && speed > speedLo && throttle != 0) {
        v = 0xFF - (s32)(255.0f * ((speed - speedLo) / (maxSpeed - speedLo)));
        if (throttle > v) {
            throttle = v;
        }
    }
    if (speedSq < 1.0e2f || vehicle->wheelSpin < 0.0f) {
        throttle = 0xFF;
        reverse = 0;
    }
    if (car->steer > 0x7F) {
        car->steer = 0x7F;
    } else if (car->steer < -0x7F) {
        car->steer = -0x7F;
    }
    car->controls.stickX = car->steer;
    if (throttle != 0) {
        car->controls.throttle = throttle;
    } else if (reverse != 0) {
        car->controls.brake = reverse;
    }
    if (boost != 0) {
        car->controls.boost = boost;
    }
}

static inline void AI_Car_LeadWaypointWithScratch(AICarDriver *car, f32 *tmp)
{
    f32 *myPos;
    Thing *wp;
    f32 *wpPos;
    u8 *obj;
    f32 d2;
    f32 t;

    myPos = car->vehicle->position;
    wp = (Thing *)(car->chaseThing != NULL ? car->chaseThing : car->targetThing);
    wpPos = wp->position;
    if (PSVECSquareMag(wp->velocity) < kRayFullLength) {
        *(Vec4Words *)car->aimPoint = *(Vec4Words *)wpPos;
    } else {
        obj = (u8 *)car->vehicle;
        d2 = PSVECSquareDistance(wpPos, myPos);
        t = Sqrt(d2 / PSVECSquareMag((f32 *)obj));
        PSVECScale(wp->velocity, t, tmp);
        PSVECAdd(tmp, wpPos, tmp);
        PSVECScale(wp->velocity, t * Sqrt(PSVECSquareDistance(tmp, myPos) / d2), tmp);
        PSVECAdd(tmp, wpPos, car->aimPoint);
        if (car->vehicle->config->driveType == CAR_DRIVE_REAR) {
            PSVECSubtract((s32)car->aimPoint, (s32)myPos, tmp);
            PSVECScale(wp->axes[0],
                       PSVECDotProduct(car->vehicle->orientation, tmp) >= g_fZeroRange ? -15.0f : 15.0f,
                       tmp);
            PSVECAdd(car->aimPoint, tmp, car->aimPoint);
        }
    }
    if (PSVECSquareDistance(myPos, car->aimPoint) > g_f32_400) {
        PSVECSubtract((s32)car->aimPoint, (s32)myPos, car->aimPoint);
        PSVECScale(car->aimPoint, 0.5f, car->aimPoint);
        PSVECAdd(car->aimPoint, myPos, car->aimPoint);
    }
}

static inline void AI_Car_LeadWaypoint(AICarDriver *car)
{
    f32 tmp[4] __attribute__((aligned(16)));
    AI_Car_LeadWaypointWithScratch(car, tmp);
}

void AI_Car_SeekPoint(void *carArg)
{
    f32 speed;
    AICarDriver *car = (AICarDriver *)carArg;
    u8 *p;
    u32 idx;
    f32 target[4] __attribute__((aligned(16)));

    speed = g_fZeroRange;
    if (car->chaseThing != NULL) {
        f32 waypointScratch[4] __attribute__((aligned(16)));
        AI_Car_LeadWaypointWithScratch(car, waypointScratch);
    } else if ((idx = car->pathIndex) < AI_PATH_MAX && (p = car->path[idx]) != NULL) {
        f32 v30[4] __attribute__((aligned(16)));
        f32 v20[4] __attribute__((aligned(16)));
        f32 *myPos;
        f32 m1;
        f32 m2;
        u8 *q;

        myPos = car->vehicle->position;
        if (idx + 1 >= AI_PATH_MAX || (q = car->path[idx + 1]) == NULL) {
            PSVECSubtract((s32)myPos, (s32)p, car->aimPoint);
            PSVECScale(car->aimPoint, 0.5f, car->aimPoint);
            PSVECAdd(car->aimPoint, p, car->aimPoint);
        } else {
            PSVECSubtract((s32)myPos, (s32)p, v20);
            PSVECSubtract((s32)q, (s32)p, v30);
            m2 = MagnitudeVector(v30);
            m1 = MagnitudeVector(v20);
            PSVECScale(v20, m2 / m1, v20);
            PSVECScale(v30, m1 / m2, v30);
            PSVECScale(v20, -1.0f, v20);
            PSVECAdd(v20, v30, car->aimPoint);
            PSVECScale(car->aimPoint, -(0.5f * m1 / MagnitudeVector(car->aimPoint)), car->aimPoint);
            PSVECAdd(car->aimPoint, p, car->aimPoint);
        }
        speed = ((NavPoint *)car->path[car->pathIndex])->hopDistance;
    } else if (car->targetThing != NULL) {
        AI_Car_LeadWaypoint(car);
    } else {
        car->controls.brake = 0xFF;
        if (car->vehicle->config->driveType == CAR_DRIVE_REAR) {
            car->controls.throttle = 0xFF;
        }
        car->targetPoint = NULL;
        return;
    }
    if ((p = car->targetThing) != NULL) {
        *(Vec4Words *)target = *(Vec4Words *)((Thing *)p)->position;
    } else if ((idx = car->pathIndex) < AI_PATH_MAX && (p = car->path[idx]) != NULL) {
        *(Vec4Words *)target = *(Vec4Words *)p;
    } else if ((p = car->chaseThing) != NULL) {
        *(Vec4Words *)target = *(Vec4Words *)((Thing *)p)->position;
    }
    AI_Car_DriveToTarget(carArg, (s32 *)target, speed);
}

/* AI weapon logic, run asynchronously per AI controller: picks a target car,
   chooses the best usable weapon slot for the distance/angle, and presses the
   matching fire/select buttons. */
void AI_Car_WeaponAsyncHeartbeat(void *arg)
{
    PlayerCar *cars[8];
    AICarDriver *self = arg;
    Thing *target;
    f32 ang;
    WeaponRackSlot *p;
    WeaponRack *list;
    struct WildCardInfo *def;
    s16 k;
    f32 *pos;
    s8 lowAmmo;
    s16 slot;
    unsigned long n;
    s16 pick;
    f32 dist2;
    f32 dist;
    f32 best;
    WeaponRackSlot *w;
    WildCardScript *e;
    u8 i;
    PlayerCar *car;
    WildCardScript *info;
    u8 type;
    f32 range;
    f32 maxD;
    f32 minD;
    WildCardScript *def2;

    target = NULL;
    lowAmmo = 0;
    if (self->vehicle == NULL) {
        return;
    }
    if (GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0) >= 3) {
        /* rules modes 3 and 4 (4: humans only): shoot at the nearest car */
        n = ThingManager_GetActiveCars((u32 *)cars, 8);
        best = 1.0e10f;
        for (i = 0; i < n; i++) {
            if (cars[i] != self->vehicle && !(cars[i]->flags & THING_FLAG_FREE)) {
                if (GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0) != 4 || Player_IsHuman(cars[i]->player)) {
                    dist2 = PSVECSquareDistance(self->vehicle->position, cars[i]->position);
                    if (best > dist2) {
                        best = dist2;
                        target = (Thing *)cars[i];
                    }
                }
            }
        }
    } else if (self->chaseThing != NULL) {
        target = (Thing *)self->chaseThing;
    } else if (self->targetThing != NULL) {
        if (((Thing *)self->targetThing)->vtable == g_carAVTable ||
            (((Thing *)self->targetThing)->vtable == g_itemVTable && ((ItemThing *)self->targetThing)->def->type == 2)) {
            target = (Thing *)self->targetThing;
        }
    }
    if (target != NULL && self->vehicle != NULL) {
        pos = target->position;
        slot = -1;
        pick = -1;
        dist2 = PSVECSquareDistance(self->vehicle->position, pos);
        dist = Sqrt(dist2);
        ang = g_fAngleScale * AI_AngleToTarget(self->vehicle, pos);
        if (self->vehicle->config->driveType == 1 && (u32)g_attackDelay == 0 && dist2 < g_f32_400) {
            /* close by: hop sideways into it */
            if ((s8)AI_CheckAngleInRange(ang, g_f32_90, 12.5f)) {
                self->controls.rollLeft = 0xff;
                self->controls.buttons |= CONTROL_HOP_RIGHT;
            } else if ((s8)AI_CheckAngleInRange(ang, g_f32_270, 12.5f)) {
                self->controls.rollRight = 0xff;
                self->controls.buttons |= CONTROL_HOP_LEFT;
            }
        }
        car = self->vehicle;
        if ((f32)car->health < 0.3f * ((f32)car->config->stats->maxHealth * self->aiConfig->healthScale)) {
            lowAmmo = 1;
        }
        list = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_KIND_WILD_CARD_RACK);
        for (k = 0, p = (WeaponRackSlot *)list; list != NULL && k < WEAPON_RACK_SLOTS; p++, k++) {
            w = ((WeaponRack *)p)->slots; /* p slides a slot at a time, so this is slots[k] */
            if (w == NULL) {
                continue;
            }
            info = w->weapon;
            if (info == NULL) {
                continue;
            }
            def = info->info;
            if (w->ammo < def->ammoPerStep) {
                continue;
            }
            type = info->type;
            if (type == 1) {
                if (lowAmmo) {
                    slot = k;
                    pick = -1;
                    break;
                }
                continue;
            }
            if (lowAmmo && type == 6 && dist <= def->aiMaxRange && dist >= def->aiMinRange) {
                slot = k;
                pick = k;
            }
            if (pick != -1) {
                continue;
            }
            if (slot != -1 && def->aiClass != self->aiConfig->favouriteClass &&
                list->slots[slot].weapon->info->aiClass <= def->aiClass) {
                continue;
            }
            maxD = def->aiMaxRange;
            if (maxD || def->aiMinRange) {
                if (!(dist <= maxD && dist >= def->aiMinRange)) {
                    continue;
                }
            }
            minD = def->aiMinRange;
            range = def->aiAngleRangeNear + ((def->aiAngleRangeFar - def->aiAngleRangeNear) * (dist - minD)) / (maxD - minD);
            if (def->aiAngleRangeNear || def->aiAngleRangeFar) {
                if (!(s8)AI_CheckAngleInRange(ang, def->aiAngle, range)) {
                    continue;
                }
            }
            slot = k;
            if (def->aiClass == self->aiConfig->favouriteClass) {
                pick = k;
            }
        }
        if (pick != -1) {
            slot = pick;
        }
        if (list->current == slot) {
            def2 = list->slots[slot].weapon;
            if ((u32)g_attackDelay == 0 || RandomAdd_s32(0, 0x32) == 0 || def2->type != 3 ||
                strcmp(*def2->name, "Jet Boosters") == 0) {
                self->controls.useItem = 0xff;
                self->controls.buttons |= 0x800;
            }
        } else if (slot != -1 && self->cardSwitchTimer == 0) {
            self->controls.nextCard = 0xff;
            self->controls.buttons |= CONTROL_NEXT_CARD;
            self->cardSwitchTimer = 3000;
        }
        def2 = NULL;
        if (slot != -1) {
            def2 = (WildCardScript *)list->slots[slot].weapon->info;
        } else {
            e = list->slots[list->current].weapon;
            if (e != NULL) {
                def2 = (WildCardScript *)e->info;
            }
        }
        if (def2 != NULL) {
            self->fireTimer = (f32)((struct WildCardInfo *)def2)->aiFireDelay * RandomAdd(self->aiConfig->fireDelayMin, self->aiConfig->fireDelayMax);
        }
    }
    if (self->fireTimer == 0) {
        self->fireTimer = 3.0e2f * RandomAdd(self->aiConfig->fireDelayMin, self->aiConfig->fireDelayMax);
    }
}



/* Called when an AI car passes a nav point (flag 0) or just recomputes timing (flag 1):
   advances the car along its nav path, replans the path when a target is set and
   the path is used up, and sets the refresh timer from the distance to the next hop. */
void AI_Car_ClearedNavPoint(u8 *carArg, s8 flag)
{
    AICarDriver *car = (AICarDriver *)carArg;
    NavPoint *nav;
    AICarTarget *target;
    s32 from;
    s32 to;
    f32 d;
    f32 lim;
    u32 idx;

    if (flag == 0) {
        if (*(u32 *)&car->navGoal < NavHolder_GetTotalNavPoints()) {
            NavPoint *np = NAV_POINT(car->navGoal);
            nav = (NavPoint *)car->path[car->pathIndex];
            if (nav == np) {
                if (nav->skip == 1) {
                    car->navGoal = nav->skipTo;
                } else {
                    car->navGoal = -1;
                }
            }
        }
        car->pathIndex = car->pathIndex + 1;
        if (car->currentTarget != 0 && car->pathIndex >= AI_PATH_MAX - 2) {
            PlayerCar *self = car->vehicle;
            Thing *thing;
            from = THING_NEAREST_NAV_POINT(self);
            target = (AICarTarget *)car->currentTarget;
            if (target->rule->kind == AI_TARGET_NAV_POINT || target->rule->kind == AI_TARGET_NAV_GOAL) {
                to = ((NavPoint *)target->thing)->index;
            } else {
                thing = target->thing;
                to = THING_NEAREST_NAV_POINT(thing);
            }
            AI_Car_PrepareNavPath(car, from, to);
        }
    }
    idx = car->pathIndex;
    if (idx < AI_PATH_MAX) {
        nav = (NavPoint *)car->path[idx];
        if (nav != NULL) {
            d = nav->hopDistance;
            lim = car->aiConfig->topSpeed;
            if (d < lim) {
                lim = d;
            }
            if (lim > 1.5e2f || g_fZeroRange == lim) {
                car->pathRefreshTimer = 3000;
            } else if (lim > 1.0e2f) {
                car->pathRefreshTimer = 4500;
            } else {
                car->pathRefreshTimer = 6000;
            }
        }
    }
}

void AI_Car_ClearedNavPoint(u8 *, s8);
/* Builds a route, then skips the first hops the car can already see past. */
s32 AI_Car_PrepareNavPath(AICarDriver *car, s32 startNode, s32 destinationNode) {
    s32 pathFound = 1;
    void *pathStart;
    f32 visibilityLimit;
    /* Cleared through a byte offset: as &car->path the address is kept in a
       register for the whole path walk once inlined into AI_Car_DetermineState. */
    memset((u8 *)car + AI_CAR_PATH, 0, sizeof(car->path));
    car->pathIndex = 0;
    pathStart = NavHolder_FindPath(startNode, destinationNode);
    if (pathStart != NULL) {
        NavHolder_FillPointerArrayPath(pathStart, (void **)car->path, AI_PATH_MAX);
        car->pathGoal = destinationNode;
        AI_Car_ClearedNavPoint((u8 *)car, 1);
        visibilityLimit = g_fZeroRange;
        while (car->pathIndex < AI_PATH_MAX - 1) {
            void *currentPoint = car->path[car->pathIndex];
            void *nextPoint = car->path[car->pathIndex + 1];
            if (currentPoint == NULL || nextPoint == NULL) break;
            if (LinearPointTest(car->vehicle->position, currentPoint, nextPoint) < visibilityLimit) break;
            AI_Car_ClearedNavPoint((u8 *)car, 0);
        }
    } else {
        pathFound = 0;
        car->pathGoal = -1;
    }
    return pathFound;
}

/* Rubber-banding: scales the AI car's target speed based on its distance to the
   nearest human player's car (speeds up when behind, slows down when ahead) and
   toggles the boost flag. */
void AI_Car_Cheat(AICarDriver *ai)
{
    PlayerCar *car;
    Player *leader;
    CameraManager *cameras;
    Camera *cam;
    f32 *pos;
    u32 cam_idx;
    s32 k;
    f32 nearest_dist;
    f32 boost;
    f32 dist;
    f32 base;
    WeaponRack *rack;

    car = ai->vehicle;
    boost = g_fZeroRange;
    leader = NULL;
    /* AI cars never run out of ammo: refill every wild card in the rack. */
    rack = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_KIND_WILD_CARD_RACK);
    for (k = 0; k < WEAPON_RACK_SLOTS; k++) {
        WildCardScript *card = rack->slots[k].weapon;
        if (card != NULL && card->type == ITEM_TYPE_WILD_CARD) {
            rack->slots[k].ammo = (s16)(s32)card->info->maxAmmo;
        }
    }
    cameras = &g_cameraManager;
    nearest_dist = 1.0e9f;
    pos = car->position;
    cam = cameras->cameras;
    for (cam_idx = 0; cam_idx < (u8)cameras->numCameras; cam++, cam_idx++) {
        leader = cam->player;
        if (leader != NULL && leader->car != NULL && leader->thingKind == THING_KIND_CAR) {
            dist = PSVECSquareDistance(pos, cam->pos);
            if (nearest_dist > dist) {
                nearest_dist = dist;
                leader = cam->player;
            }
        }
    }
    if (1.0e9f != nearest_dist) {
        u8 *t;
        u32 j;
        for (j = 0; j < 4; j++) {
            t = ai->stateTargets[j];
            if (t == NULL) {
                break;
            }
            t = *(u8 **)t;
            if (t == NULL) {
                break;
            }
            if (t[0] == 0xE) {
                boost = (car->routeDistance - leader->car->routeDistance) / 7.5e2f;
                break;
            }
        }
    }
    if (boost > kRayFullLength) {
        boost = kRayFullLength;
    } else if (boost < (-1.0f)) {
        boost = -1.0f;
    }
    if (boost > g_fZeroRange) {
        base = ai->aiConfig->topSpeed;
        ai->topSpeed = base * boost + base;
        car->stateFlags |= 0x1000;
        car->nitro = 10000;
        return;
    }
    if (GameSettings_GetCodeVariable(0x12D, 0) >= 3) {
        base = ai->aiConfig->topSpeed;
        ai->topSpeed = base - 0.2f * base * -boost;
    } else {
        base = ai->aiConfig->topSpeed;
        ai->topSpeed = base - 0.333f * base * -boost;
    }
    car->stateFlags &= ~0x1000;
    car->nitro = 0;
}
/* Per-frame AI update for a car: despawns it when no camera is near, re-plans its nav path when the target changes, steers toward the next point and runs the cheat check. */
void AI_Car_AsyncHeartbeat(AICarDriver *car)
{
    s8 doPath;
    s32 to;
    s32 from;
    Camera *cam;
    CameraManager *mgr;
    u32 i;
    f32 limit;
    f32 best;
    f32 angle;
    f32 d;
    u8 k;
    VehiclePlacement *placement;
    s8 paused;
    AICarTarget *obj;
    u32 idx;
    Vec4Words rot __attribute__((aligned(16)));
    Vec4Words quat __attribute__((aligned(16)));
    Vec4Words axis __attribute__((aligned(16)));

    if ((u8 *)car->vehicle != 0 && car->vehicle->vtable != g_carAVTable) {
        return;
    }
    AI_AsyncHeartbeat(car);
    if ((s8)car->initialized != 0 || (void *)car->vehicle == 0) {
        car->controls.useItem = 0xFF;
        return;
    }
    if (car->aiState != 3) {
        best = car->engageRadius;
        mgr = &g_cameraManager;
        cam = mgr->cameras;
        i = 0;
        do {
            d = PSVECSquareDistance(cam->pos, car->vehicle->position);
            if (d < best) {
                best = d;
            }
            i++;
            cam++;
        } while (i < mgr->numCameras);
        if (best >= car->engageRadius) {
            placement = car->placement;
            paused = Trigger_IsTACSystemPaused();
            Trigger_PauseTACSystem(1);
            CarA_Release((void *)car->vehicle);
            PlayerManager_RemovePlayer(car);
            if (placement->respawns != 0) {
                placement->car = NULL;
            }
            Trigger_PauseTACSystem(paused);
            return;
        }
    }
    if (car->currentTarget != NULL && car->stateTargets != NULL) {
    for (k = 0; k < 4; k++) {
        u8 *p = car->stateTargets[k];
        u32 v;
        if (p == NULL) break;
        v = RandomAdd_s32(((AICarTarget *)p)->rule->thinkTimeMin, ((AICarTarget *)p)->rule->thinkTimeMax);
        if (car->heartbeatTimer > v) {
            car->heartbeatTimer = v;
        }
    }
    {
        u8 *self = (u8 *)car->vehicle;
        doPath = 0;
        from = THING_NEAREST_NAV_POINT(self);
    }
    obj = (AICarTarget *)car->currentTarget;
    if (obj->rule->kind == AI_TARGET_NAV_POINT || obj->rule->kind == AI_TARGET_NAV_GOAL) {
        idx = car->pathIndex;
        to = ((NavPoint *)obj->thing)->index;
        if (idx >= 0x20 || car->path[idx] == NULL || car->pathRefreshTimer == 0) {
            doPath = 1;
        }
    } else {
        Thing *c = obj->thing;
        if ((c->flags & 0x1000) == 0) {
            to = THING_NEAREST_NAV_POINT(c);
            if (NavHolder_IsLinked(from, to)) {
                car->pathIndex = 0x20;
                if (*(u32 *)&car->navGoal < NavHolder_GetTotalNavPoints()) {
                    d = PSVECSquareDistance(car->vehicle->position, NAV_POINT(*(u32 *)&car->navGoal)->position);
                    if (d < NAV_POINT(*(u32 *)&car->navGoal)->radius * NAV_POINT(*(u32 *)&car->navGoal)->radius) {
                        if (NAV_POINT(*(u32 *)&car->navGoal)->skip == 1) {
                            car->navGoal = NAV_POINT(*(u32 *)&car->navGoal)->skipTo;
                        } else {
                            car->navGoal = -1;
                        }
                    }
                }
            } else {
                idx = car->pathIndex;
                if (idx >= 0x20 || car->path[idx] == NULL || car->pathRefreshTimer == 0) {
                    doPath = 1;
                } else if (((Thing *)((AICarTarget *)car->currentTarget)->thing)->vtable == g_carAVTable && to != car->pathGoal) {
                    doPath = 1;
                }
            }
        }
    }
    if (doPath) {
        void *path;
        memset(car->path, 0, 0x80);
        car->pathIndex = 0;
        path = NavHolder_FindPath(from, to);
        if (path != NULL) {
            NavHolder_FillPointerArrayPath(path, (void **)car->path, 0x20);
            car->pathGoal = to;
            AI_Car_ClearedNavPoint((u8 *)car, 1);
            limit = 0.0f;
            while (car->pathIndex < 0x1F) {
                void **pts = (void **)car->path + car->pathIndex;
                void *a = pts[0];
                void *b = pts[1];
                if (a == NULL || b == NULL) break;
                if (LinearPointTest((u8 *)car->vehicle + 0x40, a, b) < limit) break;
                AI_Car_ClearedNavPoint((u8 *)car, 0);
            }
        } else {
            car->pathGoal = -1;
        }
    }
    if (car->targetThing == NULL && car->targetPoint == NULL) {
        return;
    }
    if (car->aiState == 1) {
        PlayerCar *self = car->vehicle;
        quat = *(Vec4Words *)self->rotation;
        axis = lbl_800CC3F4;
        idx = car->pathIndex;
        if (idx < 0x20 && car->path[idx] != NULL) {
            angle = AI_AngleToTarget(self, car->path[idx]);
        } else if (car->targetThing != NULL) {
            angle = AI_AngleToTarget((void *)car->vehicle, ((Thing *)car->targetThing)->position);
        } else if (car->targetPoint != NULL) {
            angle = AI_AngleToTarget((void *)car->vehicle, car->targetPoint);
        }
        GenerateQuaternion(&axis, &rot, angle);
        QuaternionMult(&rot, &quat, car->vehicle->rotation);
        car->aiState = 2;
    }
    if (car->vehicle->config->driveType == CAR_DRIVE_REAR && GameSettings_GetCodeVariable(0x198, 0) == 0) {
        AI_Car_Cheat(car);
    }
    }
}
void AI_Car_AsyncScanDestructibles(void *carArg) {
    AICarDriver *car = (AICarDriver *)carArg;
    f32 maxDist;
    u32 pathPoint;
    u32 fallback;
    u32 target;

    /* Ray-tests from the car to its current path point (or the thing it is
       heading for) and keeps what is in the way as the thing to drive through. */
    if (car->vehicle != NULL) {
        target = 0;
        if (car->pathIndex < AI_PATH_MAX && (pathPoint = (u32)car->path[car->pathIndex], pathPoint != 0)) {
            target = pathPoint;
        } else {
            fallback = (u32)car->targetThing;
            if (fallback != 0) {
                target = (u32)((Thing *)fallback)->position;
            }
        }
        car->chaseThing = NULL;
        if (target != 0) {
            maxDist = kRayFullLength;
            /* undeclared, as in the original: a prototype moves its symbol ahead of this function's */
            car->chaseThing = (u8 *)RayHitsObjects_GetObject(car->vehicle->position, (f32 *)target, &maxDist, 1, 0);
        }
    }
    car->scanTimer = RandomAdd_s32(0x190, 0x190);
}

typedef struct StatCondition {
    u8 intMode;      /* 0 none, 1 stat < value, 2 stat > value */
    u8 floatMode;
    u8 countMode;
    u8 pad_03[3];
    u16 countValue;
    s32 intValue;
    f32 floatValue;
} StatCondition;

typedef struct StatTarget {
    u8 type;
    u8 pad_01[0x2F];
    struct { u8 pad_00[0x24]; u32 threshold; } *stats;
} StatTarget;

typedef struct StatThing {
    u8 pad_00[0xF0];
    s16 value;
    u8 pad_F2[0xA];
    StatTarget *target;
} StatThing;


/* Returns 1 if the car's local stats satisfy the condition's comparisons
   (int stat, float stat, count of qualifying things); 0 if any fails. */
static s32 AI_Car_CheckLocalStats(void *car_, void *rule_) {
    AICarDriver *car = car_;
    AICarTargetRule *rule = rule_;
    StatCondition *cond = rule->statCondition;
    u8 intMode;
    PlayerCar *carData = car->vehicle;
    s32 intStat;
    u16 matchCount;
    u32 i;
    u32 things;

    if (rule->carFilter != 1) {
        return 1;
    }

    intMode = cond->intMode;
    if (intMode != 0) {
        /* health in percent */
        intStat = (s32)((f32)carData->health / (100.0f * (f32)carData->config->stats->maxHealth));
        switch (intMode) {
        case 1:
            if (intStat >= cond->intValue) {
                return 0;
            }
            break;
        case 2:
            if (intStat <= cond->intValue) {
                return 0;
            }
            break;
        }
    }

    switch (cond->floatMode) {
    case 0:
        break;
    case 1:
        if (carData->unk468 >= cond->floatValue) {
            return 0;
        }
        break;
    case 2:
        if (carData->unk468 <= cond->floatValue) {
            return 0;
        }
        break;
    }

    if (cond->countMode != 0) {
        matchCount = 0;
        things = ThingManagerList_GetByType(carData->slaves, 8);
        for (i = 0; things != 0 && (u16)i < 0xC; i++) {
            StatThing *thing = (StatThing *)(things + ((u16)i * 0x50));
            StatTarget *target = thing->target;
            if (target != NULL && target->type == 3) {
                if ((u32)thing->value > target->stats->threshold) {
                    matchCount++;
                }
            }
        }
        switch (cond->countMode) {
        case 1:
            if (matchCount >= cond->countValue) {
                return 0;
            }
            break;
        case 2:
            if (matchCount <= cond->countValue) {
                return 0;
            }
            break;
        }
    }
    return 1;
}

/* Checks whether the target held by `targetInfo` is a valid target for the AI car
 * `car`: by target type, distance range [minDistSq, maxDistSq] (the test is
 * skipped when both are 0) and the angle window [minAngle, maxAngle]. May
 * retarget to a nav point for type 0xE. Returns 1 if valid. */
s32 AI_Car_IsTargetValid(AICarDriver *car, u8 *targetInfo, f32 maxDistSq, f32 minDistSq, f32 minAngle, f32 maxAngle)
{
    u8 *tgt;
    u8 *targetPos;
    f32 distSq;
    u8 mode;
    s16 i;
    s8 ok;
    s8 ret;
    AICarTargetLimits *cfg;
    u8 *slot;
    AICarTargetRule *obj;
    u8 *p;
    s32 NavHolder_GetTotalNavPoints(void);
#define SL (car->targetSlots)
#define TI ((AICarTarget *)targetInfo)

    obj = TI->rule;
    if (obj->kind == 6 || (u8)(obj->kind - 7) <= 2 || obj->kind == 0xB || obj->kind == 0xD) {
        tgt = TI->thing;
        if (tgt != NULL && ((ItemThing *)tgt)->vtable == (void **)g_itemVTable && !(((ItemThing *)tgt)->flags & THING_FLAG_FREE)) {
            targetPos = NULL;
            if (((ItemThing *)tgt)->def->type == 7 && ((ItemThing *)tgt)->holder != NULL && ((ItemThing *)tgt)->holder->thing != NULL) {
                if ((s8)Player_IsHuman(((ItemThing *)tgt)->holder) != 0) {
                    targetPos = (u8 *)((ItemThing *)TI->thing)->holder->thing->position;
                }
            } else {
                targetPos = (u8 *)((ItemThing *)tgt)->position;
            }
            if (targetPos != NULL) {
                distSq = PSVECSquareDistance((f32 *)targetPos, car->vehicle->position);
                if ((minDistSq != g_fZeroRange || maxDistSq != g_fZeroRange) && !(distSq <= maxDistSq && distSq >= minDistSq)) {
                    goto fail;
                }
                if ((s8)AI_CheckAngleInRange(g_fAngleScale * AI_AngleToTarget((void *)car->vehicle, targetPos), minAngle, maxAngle) != 0) {
                    return 1;
                }
            }
        }
        goto fail;
    }
    if ((u8)(obj->kind - 1) <= 1 || obj->kind == 3) {
        tgt = TI->thing;
        ret = 1;
        if (((Thing *)tgt)->flags & THING_FLAG_FREE) {
            goto invalidVehicle;
        }
        {
            ok = 1;
            if (car == NULL) {
                ok = 0;
            } else if (obj->carFilter == 2) {
                ok = 0;
            }
            if (ok == 0) {
invalidVehicle:
                return 0;
            }
        }
        if (obj->carFilter == 3) {
            cfg = obj->limits;
            mode = cfg->mode;
            ret = (mode != 1);
            /* `slot` steps one AICarTargetSlot at a time, so this reads car->targetSlots[i].target */
            slot = (u8 *)car;
            for (i = 0; i < 16 && (p = (u8 *)((AICarDriver *)slot)->targetSlots[0].target) != NULL; slot += sizeof(AICarTargetSlot), i++) {
                if (p == tgt) {
                    if (cfg->matchAny == 1) {
                        if ((cfg->limitC > 0 && SL[i].limitCounterC > cfg->limitC)
                            || (cfg->limitD > 0 && SL[i].limitCounterD > cfg->limitD)
                            || (cfg->limitA > 0 && SL[i].limitCounterA > cfg->limitA)
                            || (cfg->limitB > 0 && SL[i].limitCounterB > cfg->limitB)) {
                            ret = (mode == 1);
                        }
                    } else {
                        if ((cfg->limitC == 0 || SL[i].limitCounterC > cfg->limitC)
                            && (cfg->limitD == 0 || SL[i].limitCounterD > cfg->limitD)
                            && (cfg->limitA == 0 || SL[i].limitCounterA > cfg->limitA)
                            && (cfg->limitB == 0 || SL[i].limitCounterB > cfg->limitB)) {
                            ret = (mode == 1);
                        }
                    }
                    break;
                }
            }
        }
        if (ret != 0) {
            distSq = PSVECSquareDistance(((Thing *)tgt)->position, car->vehicle->position);
            if (!((minDistSq != g_fZeroRange || maxDistSq != g_fZeroRange) && !(distSq <= maxDistSq && distSq >= minDistSq))) {
                if ((s8)AI_CheckAngleInRange(g_fAngleScale * AI_AngleToTarget((void *)car->vehicle, ((Thing *)TI->thing)->position), minAngle, maxAngle) != 0) {
                    return 1;
                }
            }
        }
        return 0;
    }
    if (obj->kind == 0xA) {
        NavPoint *target = TI->thing;
        if (target != NULL && target->enabled != 0) {
            if (obj->holdTimed != 0 || PSVECSquareDistance(target->position, car->vehicle->position) > (target->radius * target->radius)) {
                return 1;
            }
        }
        goto fail;
    }
    if (obj->kind == 0xE && TI->thing != NULL) {
        if (*(u32 *)&car->navGoal < NavHolder_GetTotalNavPoints()) {
            *(s32 *)&TI->thing = NavHolder_GetNavPoint(*(u32 *)&car->navGoal);
            return 1;
        }
    }
fail:
    return 0;
#undef TI
}
static s32 AI_Car_CheckLocalStats(void *, void *);
static inline void AI_Car_ClearTargetSlots8(AICarTargetSlot *s) {
    s[0].target = 0;
    s[1].target = 0;
    s[2].target = 0;
    s[3].target = 0;
    s[4].target = 0;
    s[5].target = 0;
    s[6].target = 0;
    s[7].target = 0;
}
/* Picks a target for an AI car according to the target descriptor `tgt`: keeps the current
   one if still valid, otherwise gathers candidate cars/items/nav points/waypoints within the
   distance and angle limits and chooses one (nearest, farthest, random or path-based).
   Returns nonzero if a target is set. */
static s8 AI_Car_DetermineTarget(AICarDriver *car, u8 *tgt, u8 useCarLimits) {
    typedef struct { u8 *thing; f32 dist; f32 angle; u32 pad; } AITargetCand;
    u8 *cars[8];
    u8 *items[0x60];
    AITargetCand cand[0x80];
    AICarTargetRule *info;
    u8 *np;
    u8 *it;
    u8 **pp;
    u8 *path;
    u8 *cfg;
    u8 *slot;
    u8 *p;
    u8 *q;
    AITargetCand *e;
    AITargetCand *alt;
    u32 n;
    u32 idx;
    u16 k;
    u8 mode;
    u8 i;
    s8 ok;
    u8 *pos;
    f32 maxSq;
    f32 minSq;
    f32 angC;
    f32 angW;
    f32 d;
    f32 ang;
    f32 hi2, hi, lo, lo2;
    s8 found;
    u8 *thing;
    u16 count;
    AITargetCand *best;
    u32 j;
#define TI ((AICarTarget *)tgt)

    info = TI->rule;
    thing = (u8 *)car->vehicle;
    maxSq = info->maxDist * info->maxDist;
    minSq = info->minDist * info->minDist;
    angC = info->angle;
    angW = info->angleRange;
    found = 0;
    count = 0;
    best = NULL;

    if (useCarLimits) {
        if (car->targetMaxDistSq || car->targetMinDistSq) {
            if (maxSq > car->targetMaxDistSq) {
                maxSq = car->targetMaxDistSq;
            }
            if (minSq < car->targetMinDistSq) {
                minSq = car->targetMinDistSq;
            }
        }
        if (!angC && !angW) {
            angC = car->targetAngle;
            angW = car->targetAngleRange;
        } else if (car->targetAngle || car->targetAngleRange) {
            hi = angC + angW;
            lo = angC - angW;
            hi2 = car->targetAngle + car->targetAngleRange;
            lo2 = car->targetAngle - car->targetAngleRange;
            if (hi2 >= 360.0f) {
                hi2 -= 360.0f;
            }
            if (lo2 < 0.0f) {
                lo2 += 360.0f;
            }
            if (hi >= 360.0f) {
                hi -= 360.0f;
            }
            if (lo < 0.0f) {
                lo -= 360.0f;
            }
            if (hi2 < hi) {
                hi = hi2;
            }
            if (lo2 > lo) {
                lo = lo2;
            }
            if (lo > hi) {
                lo -= 360.0f;
            }
            angW = 0.5f * (hi - lo);
            angC = lo + angW;
        }
    }

    if (tgt == car->stateTargets[useCarLimits] && (s8)AI_Car_IsTargetValid(car, tgt, maxSq, minSq, angC, angW)) {
        info = TI->rule;
        if (info->holdTimed == 0 || TI->holdTime != 0) {
            if (info->kind == 0xA || info->kind == 0xE) {
                car->targetThing = NULL;
                *(u32 *)&car->targetPoint = *(u32 *)&TI->thing;
                car->targetMaxDistSq = PSVECSquareDistance(car->vehicle->position, (f32 *)car->targetPoint);
            } else {
                if ((info->kind == 6 || info->kind == 0xB) && ((ItemThing *)(p = TI->thing))->def->type == 7 &&
                    ((ItemThing *)p)->holder != NULL && ((ItemThing *)p)->holder->thing != NULL) {
                    *(u32 *)&car->targetThing = *(u32 *)&((ItemThing *)p)->holder->thing;
                } else {
                    *(u32 *)&car->targetThing = *(u32 *)&TI->thing;
                }
                car->targetPoint = NULL;
                car->targetMaxDistSq = PSVECSquareDistance(car->vehicle->position, ((Thing *)car->targetThing)->position);
            }
            car->targetMinDistSq = minSq;
            car->targetAngle = angC;
            car->targetAngleRange = angW;
            return 1;
        }
    }

    info = TI->rule;
    if (info->kind == 1 || info->kind == 3) {
        n = ThingManager_GetActiveCars((u32 *)cars, 8);
        for (i = 0; i < n; i++) {
            if (((Thing *)cars[i])->flags & THING_FLAG_FREE) {
                continue;
            }
            if (TI->rule->kind == 1 && !(s8)Player_IsHuman(((Thing *)cars[i])->player)) {
                continue;
            }
            if (cars[i] == (pos = (u8 *)car->vehicle)) {
                continue;
            }
            {
            AICarTargetRule *rules = TI->rule;
            ok = 1;
            if (car == NULL) {
                ok = 0;
            } else if (rules->carFilter == 2) {
                ok = 0;
            }
            if (ok == 0) {
                continue;
            }
            found = 1;
            if (rules->carFilter == 3) {
                s16 si;
                AICarTargetLimits *criteria;
                criteria = rules->limits;
                mode = criteria->mode;
                found = (mode != 1);
                /* `slot` steps one AICarTargetSlot at a time, so this reads car->targetSlots[si].target */
                slot = (u8 *)car;
                for (si = 0; si < 16 && (p = (u8 *)((AICarDriver *)slot)->targetSlots[0].target) != NULL; slot += sizeof(AICarTargetSlot), si++) {
                    if (p == cars[i]) {
                        if (criteria->matchAny == 1) {
                            if ((criteria->limitC > 0 && car->targetSlots[si].limitCounterC > criteria->limitC)
                                || (criteria->limitD > 0 && car->targetSlots[si].limitCounterD > criteria->limitD)
                                || (criteria->limitA > 0 && car->targetSlots[si].limitCounterA > criteria->limitA)
                                || (criteria->limitB > 0 && car->targetSlots[si].limitCounterB > criteria->limitB)) {
                                found = (mode == 1);
                            }
                        } else {
                            if ((criteria->limitC == 0 || car->targetSlots[si].limitCounterC > criteria->limitC)
                                && (criteria->limitD == 0 || car->targetSlots[si].limitCounterD > criteria->limitD)
                                && (criteria->limitA == 0 || car->targetSlots[si].limitCounterA > criteria->limitA)
                                && (criteria->limitB == 0 || car->targetSlots[si].limitCounterB > criteria->limitB)) {
                                found = (mode == 1);
                            }
                        }
                        break;
                    }
                }
            }
            }
            if (found != 1) {
                continue;
            }
            d = PSVECSquareDistance(((Thing *)cars[i])->position, ((Thing *)pos)->position);
            found = 0;
            if ((minSq || maxSq) && !(d <= maxSq && d >= minSq)) {
                continue;
            }
            ang = g_fAngleScale * AI_AngleToTarget(thing, (u8 *)((Thing *)cars[i])->position);
            if (!(s8)AI_CheckAngleInRange(ang, angC, angW)) {
                continue;
            }
            if (count >= 0x80) {
                continue;
            }
            e = &cand[count];
            e->angle = ang;
            found = 1;
            count++;
            e->dist = d;
            e->thing = cars[i];
        }
    } else if (info->kind == 2) {
    } else if ((u8)(info->kind - 6) <= 3 || info->kind == 0xB || info->kind == 0xD) {
        n = ThingManager_GetActiveItems(items, 0x60);
        for (pp = items, j = 0; j < n; pp++, j++) {
            it = *pp;
            if (((ItemThing *)it)->spawnFlag != 1) {
                continue;
            }
            mode = TI->rule->kind;
            if (!(mode == 6
                  || (mode == 7 && (((ItemThing *)it)->def->type == 1 || ((ItemThing *)it)->def->type == 6))
                  || (mode == 8 && ((ItemThing *)it)->def->type == 2)
                  || (mode == 9 && ((ItemThing *)it)->def->type == 3)
                  || (mode == 0xB && ((ItemThing *)it)->def->type == 7)
                  || (mode == 0xD && ((ItemThing *)it)->def->type == 6))) {
                continue;
            }
            pos = NULL;
            if (((ItemThing *)it)->def->type == 7 && ((ItemThing *)it)->holder != NULL && ((ItemThing *)it)->holder->thing != NULL) {
                if ((s8)Player_IsHuman(((ItemThing *)it)->holder)) {
                    pos = (u8 *)((ItemThing *)*pp)->holder->thing->position;
                }
            } else {
                pos = (u8 *)((ItemThing *)it)->position;
            }
            if (pos == NULL) {
                continue;
            }
            d = PSVECSquareDistance((f32 *)pos, car->vehicle->position);
            if ((minSq || maxSq) && !(d <= maxSq && d >= minSq)) {
                continue;
            }
            ang = g_fAngleScale * AI_AngleToTarget((u8 *)car->vehicle, pos);
            if (!(s8)AI_CheckAngleInRange(ang, angC, angW)) {
                continue;
            }
            e = &cand[count];
            count++;
            e->angle = ang;
            e->dist = d;
            e->thing = it;
        }
    } else if (info->kind == 0xA) {
        n = NavHolder_GetTotalNavPoints();
        for (j = 0; j < n; j++) {
            np = (u8 *)NavHolder_GetNavPoint(j);
            if (np == NULL || ((NavPoint *)np)->enabled == 0) {
                continue;
            }
            if (RandomAdd_s32(0, 100) >= ((NavPoint *)np)->chance) {
                continue;
            }
            d = PSVECSquareDistance((f32 *)np, car->vehicle->position);
            if ((minSq || maxSq) && !(d <= maxSq && d >= minSq)) {
                continue;
            }
            ang = g_fAngleScale * AI_AngleToTarget(thing, np);
            if (!(s8)AI_CheckAngleInRange(ang, angC, angW)) {
                continue;
            }
            if (count >= 0x80) {
                continue;
            }
            e = &cand[count];
            count++;
            e->angle = ang;
            e->dist = d;
            e->thing = np;
        }
    } else if (info->kind == 0xE) {
        idx = (*(u32 *)&car->navGoal != 0xFFFFFFFF) ? NavHolder_GetFirstWayPoint() : -1;
        while (idx != 0xFFFFFFFF) {
            np = (u8 *)NavHolder_GetNavPoint(idx);
            if (np == NULL || ((NavPoint *)np)->enabled == 0) {
                break;
            }
            d = PSVECSquareDistance((f32 *)np, car->vehicle->position);
            if (!((minSq || maxSq) && !(d <= maxSq && d >= minSq))) {
                ang = g_fAngleScale * AI_AngleToTarget(thing, np);
                if ((s8)AI_CheckAngleInRange(ang, angC, angW) && count < 0x80) {
                    e = &cand[count];
                    count++;
                    e->angle = ang;
                    e->dist = d;
                    e->thing = np;
                }
            }
            if (((NavPoint *)np)->skip != 1) {
                break;
            }
            idx = ((NavPoint *)np)->skipTo;
        }
    }

    if (count != 0) {
        best = cand;
        if (count > 1) {
            info = TI->rule;
            if (info->choice == 0) {
                if (info->kind != 0xE) {
                    for (k = 1; k < count; k++) {
                        if (cand[k].dist < best->dist) {
                            best = &cand[k];
                        }
                    }
                }
            } else if (info->choice == 1) {
                if (info->kind != 0xE) {
                    for (k = 1; k < count; k++) {
                        if (cand[k].dist > best->dist) {
                            best = &cand[k];
                        }
                    }
                } else {
                    best += count - 1;
                }
            } else if (info->choice == 2) {
                best += RandomAdd_s32(0, count - 1);
            } else if (info->choice == 3) {
                if (info->kind == 7 || info->kind == 8 || info->kind == 9) {
                    alt = NULL;
                    for (k = 1; k < count; k++) {
                        e = &cand[k];
                        p = (u8 *)((ItemThing *)e->thing)->def;
                        switch (((ItemDef *)p)->type) {
                        case 3:
                            q = (u8 *)((ItemDef *)p)->wildCard;
                            if (q == NULL) {
                                break;
                            }
                            if (alt != NULL) {
                                if (((struct WildCardInfo *)q)->aiClass == car->aiConfig->favouriteClass && e->dist < alt->dist) {
                                    alt = e;
                                }
                            } else if (((struct WildCardInfo *)q)->aiClass == car->aiConfig->favouriteClass) {
                                alt = e;
                            } else if (((struct WildCardInfo *)q)->aiClass < ((ItemThing *)best->thing)->def->wildCard->aiClass) {
                                best = e;
                            } else if (((struct WildCardInfo *)q)->aiClass == ((ItemThing *)best->thing)->def->wildCard->aiClass && e->dist < best->dist) {
                                best = e;
                            }
                            break;
                        }
                    }
                    if (alt != NULL) {
                        best = alt;
                    }
                } else if (info->kind == 0xE) {
                    path = NavHolder_FindPath(
                        THING_NEAREST_NAV_POINT(car->vehicle),
                        ((NavPoint *)cand[count - 1].thing)->index);
                    best = NULL;
                    while (path != NULL && best == NULL) {
                        for (k = 0; k < count; k++) {
                            if (path == cand[k].thing) {
                                best = &cand[k];
                                break;
                            }
                        }
                        path = (u8 *)((NavPoint *)path)->pathNext;
                    }
                } else {
                    for (k = 1; k < count; k++) {
                        if (cand[k].dist < best->dist) {
                            best = &cand[k];
                        }
                    }
                }
            }
        }
        if (best == NULL) {
            return 0;
        }
        if (TI->rule->kind == 0xA || TI->rule->kind == 0xE) {
            car->targetPoint = best->thing;
            car->targetThing = NULL;
            if (TI->rule->kind == 0xE && (u32)car->navGoal == 0xFFFFFFFE) {
                car->navGoal = ((NavPoint *)car->targetPoint)->index;
            }
        } else {
            if ((TI->rule->kind == 6 || TI->rule->kind == 0xB) && ((ItemThing *)(p = best->thing))->def->type == 7 &&
                ((ItemThing *)p)->holder != NULL && ((ItemThing *)p)->holder->thing != NULL) {
                *(u32 *)&car->targetThing = *(u32 *)&((ItemThing *)p)->holder->thing;
            } else {
                car->targetThing = best->thing;
            }
            car->targetPoint = NULL;
        }
        found = 1;
    }
    if (found) {
        car->targetMaxDistSq = best->dist;
        car->targetMinDistSq = minSq;
        car->targetAngle = angC;
        car->targetAngleRange = angW;
        TI->holdTime = TI->rule->holdTime;
        TI->thing = best->thing;
    }
    return found;
#undef TI
}
/* Tries to make an AI car enter (or keep) the behaviour state in the given slot;
   returns nonzero if the state stays active. When a state ends or is entered,
   it clears this slot and later slots and reseeds their cooldown timers. */
static s8 AI_Car_EnterState(void *car, void *state, u8 slot) {
#define DRV ((AICarDriver *)car)
    u8 i;
    struct { Vec4Words a, b, c, z; u32 type; void *owner; f32 range; } spawn __attribute__((aligned(16)));
    s8 finished = 0;
    AICarTarget *s = (AICarTarget *)state;
    void **slots = (void **)DRV->stateTargets;

    if (state == slots[slot]) {
        if (s->activeTimer != 0) {
            AI_UpdateTimer(&s->activeTimer);
        }
        if (s->activeTimer == 0 && (s->rule->restTimeMin != 0 || s->rule->restTimeMax != 0)) {
            finished = 1;
        } else if ((s8)AI_Car_CheckLocalStats(car, s->rule) == 0) {
            finished = 1;
        } else if ((s8)AI_Car_DetermineTarget(car, state, slot) == 0) {
            finished = 1;
        }
        if (finished != 0) {
            state = 0;
        }
    } else {
        if (s->rule->maxUses != 0 && s->usesLeft == 0) {
            return 0;
        }
        if (s->restTimer != 0) {
            return 0;
        }
        if ((s8)AI_Car_CheckLocalStats(car, s->rule) == 0) {
            return 0;
        }
        if ((s8)AI_Car_DetermineTarget(car, state, slot) == 0) {
            return 0;
        }
        if (s->usesLeft != 0) {
            s->usesLeft = s->usesLeft - 1;
        }
        if (s->rule->spawnSeq != 0) {
            spawn.type = s->rule->spawnSeq;
            spawn.a = *(Vec4Words *)DRV->vehicle->position;
            spawn.b = *(Vec4Words *)DRV->vehicle->rotation;
            spawn.c = *(Vec4Words *)DRV->vehicle->velocity;
            spawn.owner = car;
            spawn.range = g_fZeroRange;
            spawn.z = *(Vec4Words *)g_zeroVector;
            ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, &spawn);
        }
        s->activeTimer = RandomAdd_s32(s->rule->activeTimeMin, s->rule->activeTimeMax);
        finished = 1;
    }
    if (finished != 0) {
        /* Leaving (or entering) a state drops it and every later slot, each resting. */
        for (i = (u8)slot; i < 4; i++) {
            if (DRV->stateTargets[i] == 0) break;
            ((AICarTarget *)DRV->stateTargets[i])->restTimer = RandomAdd_s32(((AICarTarget *)DRV->stateTargets[i])->rule->restTimeMin, ((AICarTarget *)DRV->stateTargets[i])->rule->restTimeMax);
            DRV->stateTargets[i] = 0;
        }
    }
    return (s8)(state != 0);
#undef DRV
}

static s8 AI_Car_EnterState(void *, void *, u8);
#pragma push
#pragma opt_common_subs off
/* Recursively walks the AI state tree, entering states for a car and recording the
 * active ones; returns 1 if a branch was committed. */
static s8 AI_Car_DetermineStateBranch(void *car, void *node, s8 skip)
{
#define DRV ((AICarDriver *)car)
#define NODE ((AIStateNode *)node)
    u32 entered;
    u8 i;
    AICarDriver *driver = (AICarDriver *)car;

    entered = 0;
    if (NODE == &DRV->aiConfig->stateTree) {
        g_aiStateNodeIndex = 0;
        g_aiActiveStateCount = 0;
    }
    if (NODE->def != NULL) {
        if (!skip && AI_Car_EnterState(car, &DRV->states[g_aiStateNodeIndex], g_aiActiveStateCount) != 0) {
            entered = (u32)NODE->def;
            driver->stateTargets[g_aiActiveStateCount++] = (u8 *)&DRV->states[g_aiStateNodeIndex];
        }
        g_aiStateNodeIndex += 1;
    }
    skip = (!skip && (NODE->def == NULL || entered != 0)) == 0;
    for (i = 0; i < NODE->childCount; i++) {
        if (AI_Car_DetermineStateBranch(car, &NODE->children[i], skip) != 0) {
            return 1;
        }
    }
    if (skip != 0) {
        return 0;
    }
    if (entered != 0) {
        /* the deepest state entered becomes the one acted on */
        driver->currentTarget = driver->stateTargets[g_aiActiveStateCount - 1];
        driver->stateTargets[g_aiActiveStateCount] = 0;
        return 1;
    }
    return 0;
#undef DRV
#undef NODE
}
#pragma pop
/* Ticks the AI car's per-slot timers, then re-evaluates its state; when the target changes it either resets to state 1 or prepares a nav path. Returns 1 if the state branch was taken. */
static s32 AI_Car_DetermineState(u8 *car) {
#define DRV ((AICarDriver *)car)
#define SLOT (((AICarDriver *)slot)->states[0])
    u8 *slot;
    u32 i;
    u32 prevTarget;
    AICarTarget *targetObj = (AICarTarget *)DRV->currentTarget;
    if (targetObj != NULL) prevTarget = (u32)targetObj->thing;
    else prevTarget = 0;
    /* slot slides along the car one state at a time, so SLOT is states[i]
       (the indexed form allocates the loop registers the other way round) */
    for (i = 0, slot = car; i < AI_STATE_MAX; i++) {
        if (SLOT.rule == NULL) break;
        AI_UpdateTimer(&SLOT.activeTimer);
        AI_UpdateTimer(&SLOT.restTimer);
        if (SLOT.rule->holdTimed != 0) AI_UpdateTimer(&SLOT.holdTime);
        slot += 0x18;
    }
    if (AI_Car_DetermineStateBranch(car, &DRV->aiConfig->stateTree, 0) != 0) {
        if ((u32)((AICarTarget *)DRV->currentTarget)->thing != prevTarget) {
            if (DRV->targetThing != NULL) {
                /* a thing: drive straight at it */
                DRV->pathIndex = AI_PATH_MAX;
                DRV->heartbeatTimer = 1;
            } else if (DRV->targetPoint != NULL) {
                PlayerCar *self = DRV->vehicle;
                slot = (u8 *)((NavPoint *)DRV->targetPoint)->index;
                AI_Car_PrepareNavPath(DRV, THING_NEAREST_NAV_POINT(self), (s32)slot);
            }
        }
        return 1;
    }
    return 0;
#undef DRV
#undef SLOT
}

#pragma inline_max_size(600)
/* Rebuilds the car's AI state instance list from its AI state tree, depth-first:
 * one cleared instance per node that has a state, NULL-terminated at the end.
 * g_aiCarRuleIndex is the running instance count during the walk. */
static void AI_Car_ResetState(AICarDriver *car, AIStateNode *node) {
    u8 i;

    if (node == &car->aiConfig->stateTree) {
        g_aiCarRuleIndex = 0;
    }
    if (node->def != NULL) {
        car->states[g_aiCarRuleIndex].rule = node->def;
        car->states[g_aiCarRuleIndex].activeTimer = 0;
        car->states[g_aiCarRuleIndex].restTimer = 0;
        car->states[g_aiCarRuleIndex].holdTime = 0;
        car->states[g_aiCarRuleIndex].usesLeft = node->def->maxUses;
        g_aiCarRuleIndex++;
    }
    for (i = 0; i < node->childCount; i++) {
        AI_Car_ResetState(car, &node->children[i]);
    }
    if (node == &car->aiConfig->stateTree) {
        car->states[g_aiCarRuleIndex].rule = NULL;
    }
}

/* Resets a car AI: applies the personality config's scaling to the car, then clears
   targets, timers and state counters back to their initial values. */
void AI_Car_Reset(void *self) {
    AICarDriver *ai = self;
    u16 i;
    AIConfig *cfg;
    AI_Reset(self);
    cfg = ai->aiConfig;
    if (cfg != NULL) {
        PlayerCar *car;
        ai->topSpeed = cfg->topSpeed;
        car = ai->vehicle;
        if (car != NULL) {
            car->health = (s32)((f32)car->health * ai->aiConfig->healthScale);
            car = ai->vehicle;
            car->unk468 = car->unk468 * ai->aiConfig->gripScale;
        }
        AI_Car_ResetState(ai, &ai->aiConfig->stateTree);
    }
    ai->targetThing = NULL;
    ai->targetPoint = NULL;
    ai->stuckActive = 0;
    ai->stuckTimer = 0;
    ai->pathGoal = -1;
    ai->pathIndex = 0;
    ai->pathRefreshTimer = 0;
    ai->navGoal = -2;
    memset(ai->path, 0, sizeof(ai->path));
    for (i = 0; i < 0x10; i += 8) {
        /* byte-offset form: &ai->targetSlots[i] folds the offset into the stores */
        AI_Car_ClearTargetSlots8((AICarTargetSlot *)((u8 *)ai + i * 0x14 + AI_CAR_TARGET_SLOTS));
    }
    ai->scanTimer = RandomAdd_s32(0x3e8, 0x3e8);
    ai->chaseThing = NULL;
    ai->currentTarget = NULL;
    ai->stillTicks = 0;
    ai->recoverTimer = -0x78;
    ai->fireTimer = 1;
    ai->cardSwitchTimer = 0xbb8;
}

/* Initialises an AI car driver from its spawn parameters: heartbeat callbacks, start state and nav goal. */
void AI_Car_Init(AICarDriver *car, AIPlayerParams *params) {
    car->aiConfig = (AIConfig *)params->script;
    AI_Init();
    car->heartbeatEvent.arg = car;
    car->heartbeatEvent.callback = (void (*)(void *))AI_Car_AsyncHeartbeat;
    car->heartbeatEvent.queued = 0;
    car->weaponEvent.arg = car;
    car->weaponEvent.callback = (void (*)(void *))AI_Car_WeaponAsyncHeartbeat;
    car->weaponEvent.queued = 0;
    car->scanEvent.arg = car;
    car->scanEvent.callback = (void (*)(void *))AI_Car_AsyncScanDestructibles;
    car->scanEvent.queued = 0;
    if ((s8)params->flags != 0) {
        car->aiState = 1;
    } else {
        car->aiState = 3;
    }
    car->unk_65C = params->range1;
    car->engageRadius = params->range2;
    car->navGoal = -2;
    memset(car->stateTargets, 0, 0x60);
    car->initialized = 1;
}

static s32 AI_Car_DetermineState(u8 *);
static s32 AI_Car_CheckIfStuck(void *);
void AI_Car_SeekPoint(void *);
/* Per-tick AI update for a car: handles state, nav-point arrival, nav-point
   aging (drops points older than 30s), stuck check, seeking and event timers. */
void AI_Car_Heartbeat(void *carArg) {
    AICarDriver *car = carArg;
    s8 keepChecking;
    PlayerCar *vehicle;
    NavPoint *navPoint;
    PlayerCar *carVehicle;
    u16 navIdx;
    s16 shiftIdx;
    s8 settled;

    carVehicle = car->vehicle;
    if (carVehicle != NULL && carVehicle->vtable != g_carAVTable) {
        return;
    }
    Control_ClearControl((u8 *)car);
    if ((s8)AI_Heartbeat((u8 *)car) == 0) {
        return;
    }
    if ((s8)car->initialized != 0 && carVehicle != NULL) {
        AI_Car_Reset((u8 *)car);
    }
    if ((s8)car->initialized != 0 || car->aiConfig == 0) {
        return;
    }
    AI_Car_DetermineState((u8 *)car);
    if (car->currentTarget == 0 || (car->targetThing == 0 && car->targetPoint == 0)) {
        car->controls.brake = 0xFF;
        if (carVehicle->config->driveType == CAR_DRIVE_REAR) {
            car->controls.throttle = 0xFF;
        }
        return;
    }
    if (car->scanTimer != 0 && AI_UpdateTimer(&car->scanTimer) == 0) {
        AI_AddEvent(&car->scanEvent);
    }
    if (car->pathRefreshTimer != 0) {
        AI_UpdateTimer(&car->pathRefreshTimer);
    }
    /* Pop nav points the car has already reached. */
    if (car->pathIndex < AI_PATH_MAX && car->path[car->pathIndex] != NULL) {
        vehicle = car->vehicle;
        keepChecking = 1;
        while (keepChecking && car->pathIndex < AI_PATH_MAX && (navPoint = (NavPoint *)car->path[car->pathIndex]) != NULL) {
            keepChecking = 0;
            if (PSVECSquareDistance((f32 *)navPoint, vehicle->position) < navPoint->radius * navPoint->radius) {
                AI_Car_ClearedNavPoint((u8 *)car, 0);
                keepChecking = 1;
            }
        }
    }
    /* Age the target slots and remove entries older than 30 seconds. */
    for (navIdx = 0; navIdx < 16 && car->targetSlots[navIdx].target != 0; navIdx++) {
        settled = 0;
        while (!settled) {
            settled = 1;
            if (car->targetSlots[navIdx].target != 0) {
                car->targetSlots[navIdx].ageA += (f32)g_iDeltaTimeMS;
                car->targetSlots[navIdx].ageB += (f32)g_iDeltaTimeMS;
                if (car->targetSlots[navIdx].ageA > 30000.0f && car->targetSlots[navIdx].ageB > 30000.0f) {
                    for (shiftIdx = navIdx; shiftIdx < 16 && car->targetSlots[shiftIdx].target != 0; shiftIdx++) {
                        if (shiftIdx == 15) {
                            car->targetSlots[shiftIdx].target = 0;
                        } else {
                            car->targetSlots[shiftIdx] = car->targetSlots[shiftIdx + 1];
                        }
                    }
                    settled = 0;
                }
            }
        }
    }
    car->stuckActive = 0;
    car->stuckTimer = 0;
    if (car->stuckActive != 0) {
        car->stuckTimer += g_iDeltaTimeMS;
        if (car->stuckTimer > 0x4E20) {
            car->stuckTimer = 0;
            car->stuckActive = 0;
        }
    }
    if ((s8)AI_Car_CheckIfStuck(car) == 0) {
        AI_Car_SeekPoint(car);
    }
    AI_UpdateTimer(&car->cardSwitchTimer);
    if (car->fireTimer != 0 && AI_UpdateTimer(&car->fireTimer) == 0) {
        AI_AddEvent(&car->weaponEvent);
    }
}
