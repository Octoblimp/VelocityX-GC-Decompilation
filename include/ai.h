#ifndef AI_H
#define AI_H

#include "common.h"

/* An entry in the AI async event queue: AI_ProcessEvent runs one queued callback per call. */
typedef struct AIAsyncEvent {
    void *arg;                      /* 0x0 */
    void (*callback)(void *);       /* 0x4 */
    struct AIAsyncEvent *next;      /* 0x8 */
    s8 queued;                      /* 0xC */
    u8 pad_0D[3];
} AIAsyncEvent;                     /* 0x10 */

/* A node of an AI car config's state tree (0xC bytes). */
typedef struct AIStateNode {
    struct AICarTargetRule *def;    /* 0x0: the state (AI_CarA.c), NULL for a pure grouping node */
    u32 childCount;                 /* 0x4 */
    struct AIStateNode *children;   /* 0x8 */
} AIStateNode;

/* An AI player's tuning (Player.aiConfig). */
typedef struct AIConfig {
    f32 healthScale;                /* 0x00: scales its car's health */
    f32 gripScale;                  /* 0x04: scales its car's PlayerCar.unk468 */
    u8 pad_08[4];
    f32 topSpeed;                   /* 0x0C: base of AICarDriver.topSpeed (rubber-banded by AI_Car_Cheat) */
    u8 pad_10[4];
    f32 fireDelayMin;               /* 0x14: random factor on WildCardInfo.aiFireDelay */
    f32 fireDelayMax;               /* 0x18 */
    f32 damageScale;                /* 0x1C: scales the damage its car does */
    u8 pad_20[6];
    u8 favouriteClass;              /* 0x26: WildCardInfo.aiClass it prefers */
    u8 pad_27;
    AIStateNode stateTree;          /* 0x28: AI cars: root of the state tree */
} AIConfig;

/* The AI part of a player (AI_Car / AI_Creature players). */
typedef struct AIPlayer {
    u8 pad_00[0x1C];
    u8 controlFlag;                 /* 0x1C */
    u8 pad_1D[0x0F];
    void *thing;                    /* 0x2C: the vehicle it drives */
    u8 pad_30[0x0C];
    struct VehicleConfig *vehicle;  /* 0x3C: the car it drives (Player.vehicle) */
    u8 pad_40[0x68];
    struct VehiclePlacement *placement; /* 0xA8: the level placement it was spawned for */
    u8 pad_AC[0x0C];
    AIAsyncEvent heartbeatEvent;    /* 0xB8 */
    u32 heartbeatTimer;             /* 0xC8: ms until heartbeatEvent is queued */
    s8 disabled;                    /* 0xCC */
    u8 active;                      /* 0xCD */
} AIPlayer;

extern s32 g_attackDelay;           /* ms; longer from the 0x12D code variable */

void AI_Create(void);
void AI_Init(void);
u32 AI_UpdateTimer(u32 *timerMS);
f32 AI_AngleToTarget(void *owner, void *target);
s32 AI_CheckAngleInRange(f32 angle, f32 center, f32 halfRange);
s32 AI_ProcessEvent(void);
void AI_AddEvent(AIAsyncEvent *event);
void AI_Reset(void *player);
s32 AI_Heartbeat(void *player);
void AI_AsyncHeartbeat(void *player);

#endif
