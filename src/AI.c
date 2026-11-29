/* AI: the async event queue and heartbeat shared by every AI player, plus angle helpers. */

#include "common.h"
#include "ai.h"
#include "GameSettings.h"
#include "TimeHandler.h"

#define AI_MIN_FRAMES_BETWEEN_EVENTS 5
#define AI_HEARTBEAT_INTERVAL_MS     500

typedef struct AIStats {
    u8 pad_00[0x1C];
    u32 unk1C;              /* 0x1C */
    u8 pad_20[0x70 - 0x20];
} AIStats;

/* What AI_AngleToTarget reads from its owner. */
typedef struct AIFrame {
    u8 pad_00[0x20];
    f32 up[4];              /* 0x20: plane through the owner, normal up */
    f32 forward[4];         /* 0x30 */
    f32 position[4];        /* 0x40 */
} AIFrame;

extern s32 g_volumeTotal;

static void AI_AsyncProcess(void);
/* PlayerManager queues this event to run AI_AsyncProcess. */
AIAsyncEvent g_AI_AsyncProcess = { NULL, (void (*)(void *))AI_AsyncProcess, NULL, 0 };
AIStats g_AI_Stats;
/* .sbss comes out in reverse definition order. */
static AIAsyncEvent *gs_pAsyncEventHead;
static AIAsyncEvent *gs_pAsyncEventTail;
s16 g_AI_FramesSinceAsyncEventProcessed;

void Player_Init();
s32 Player_AIControlReader(s8 *ctl);
void AI_Car_AsyncProcess(void);
void AI_Creature_AsyncProcess(void);
void ProjectVectorTangential(f32 *v, f32 *normal, f32 *out);
f32 Distance_Plane(void *plane, void *point);
void PSVECSubtract(void *a, void *b, f32 *out);
void PSVECNormalize(f32 *src, f32 *dst);
f32 PSVECSquareMag(f32 *v);
f32 PSVECDotProduct(void *a, void *b);
void PSVECCrossProduct(void *a, void *b, f32 *out);
f64 acos(f64);

void AI_Create(void) {
    g_volumeTotal = -1;
    gs_pAsyncEventHead = NULL;
    gs_pAsyncEventTail = NULL;
    if (GameSettings_GetCodeVariable(0x12D, 0) >= 3) {
        g_attackDelay = 8000;
    }
}

void AI_Reset(void *playerArg) {
    AIPlayer *player = playerArg;
    player->heartbeatTimer = 1;
    player->disabled = 0;
}

void AI_Init(void) {
    Player_Init();
}

static void AI_AsyncProcess(void) {
    AI_Car_AsyncProcess();
    AI_Creature_AsyncProcess();
}

/* Counts a millisecond timer down by the frame time, stopping at 0. */
u32 AI_UpdateTimer(u32 *timerMS) {
    if (*timerMS > g_iDeltaTimeMS[0]) {
        *timerMS -= g_iDeltaTimeMS[0];
    } else {
        *timerMS = 0;
    }
    return *timerMS;
}

/* Signed angle, in radians, from the owner's forward to the target, around its up vector. */
f32 AI_AngleToTarget(void *owner, void *target) {
    AIFrame *self = owner;
    f32 toTarget[4] __attribute__((aligned(16)));
    f32 axis[4] __attribute__((aligned(16)));
    f32 angle;
    f32 dot;
    f32 lenSq;

    PSVECSubtract(target, self->position, toTarget);
    ProjectVectorTangential(toTarget, self->up, toTarget);
    lenSq = PSVECSquareMag(toTarget);
    if (lenSq) {
        PSVECNormalize(toTarget, toTarget);
    }
    dot = PSVECDotProduct(self->forward, toTarget);
    if (dot > 1.0f) {
        dot = 1.0f;
    } else if (dot < -1.0f) {
        dot = -1.0f;
    }
    angle = acos(dot);
    PSVECCrossProduct(self->forward, toTarget, axis);
    if (Distance_Plane(self->up, axis) < 0.0f) {
        angle = -angle;
    }
    return angle;
}

/* 1 if angle (degrees) is within halfRange of center; a zero center and range, or a
   half range of 180, accepts every angle. */
s32 AI_CheckAngleInRange(f32 angle, f32 center, f32 halfRange) {
    s32 inRange = 0;
    if (center == 0.0f && halfRange == 0.0f) {
        return 1;
    }
    if (halfRange == 180.0f) {
        return 1;
    }
    if (center > 180.0f) {
        center -= 360.0f;
    }
    angle -= center;
    if (angle > 180.0f) {
        angle -= 360.0f;
    } else if (angle < -180.0f) {
        angle += 360.0f;
    }
    if (angle <= halfRange && angle >= -halfRange) {
        inRange = 1;
    }
    return inRange;
}

/* Runs the event at the head of the queue. Throttled to one event every few frames
   while g_AI_Stats.unk1C is high. Returns 1 if an event was run. */
s32 AI_ProcessEvent(void) {
    AIAsyncEvent *event;

    if (g_AI_FramesSinceAsyncEventProcessed <= AI_MIN_FRAMES_BETWEEN_EVENTS && g_AI_Stats.unk1C >= 250) return 0;
    event = gs_pAsyncEventHead;
    g_AI_FramesSinceAsyncEventProcessed = 0;
    if (event != NULL) {
        gs_pAsyncEventHead = event->next;
        if (gs_pAsyncEventHead == NULL) gs_pAsyncEventTail = NULL;
        event->queued = 0;
        if (event->arg != NULL) event->callback(event->arg);
        else event->callback(event->arg);
        return 1;
    }
    return 0;
}

/* Queues an event at the tail unless it is already queued. */
void AI_AddEvent(AIAsyncEvent *event) {
    if (event->queued == 0) {
        event->next = NULL;
        if (gs_pAsyncEventTail != NULL) {
            gs_pAsyncEventTail->next = event;
        } else {
            gs_pAsyncEventHead = event;
        }
        gs_pAsyncEventTail = event;
        event->queued = 1;
    }
}

/* Per-frame AI player update: reads the AI controls, disables the AI once its vehicle is
   gone, and queues its heartbeat event when the heartbeat timer runs out. */
s32 AI_Heartbeat(void *playerArg) {
    AIPlayer *player = playerArg;
    if ((s8)Player_AIControlReader((s8 *)player) == 0) {
        return 0;
    }
    player->controlFlag = 0;
    if (player->active != 0 && player->thing == NULL) {
        player->disabled = 1;
    }
    if (player->heartbeatTimer != 0) {
        if (player->heartbeatTimer > g_iDeltaTimeMS[0]) {
            player->heartbeatTimer = player->heartbeatTimer - g_iDeltaTimeMS[0];
        } else {
            player->heartbeatTimer = 0;
        }
        /* AI_AddEvent, inline */
        if (player->heartbeatTimer == 0 && player->heartbeatEvent.queued == 0) {
            player->heartbeatEvent.next = NULL;
            if (gs_pAsyncEventTail != NULL) {
                gs_pAsyncEventTail->next = &player->heartbeatEvent;
            } else {
                gs_pAsyncEventHead = &player->heartbeatEvent;
            }
            gs_pAsyncEventTail = &player->heartbeatEvent;
            player->heartbeatEvent.queued = 1;
        }
    }
    if (player->disabled != 0 || player->active == 0) {
        return 1;
    }
    return 1;
}

void AI_AsyncHeartbeat(void *playerArg) {
    AIPlayer *player = playerArg;
    player->heartbeatTimer = AI_HEARTBEAT_INTERVAL_MS;
}
