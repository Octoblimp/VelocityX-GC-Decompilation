/* Motion: skeletal motion states: key frame blending, window events, slave
   (attached) things and wildcard states. */

#include "common.h"
#include "physical_object.h"
#include "player.h"

#pragma use_lmw_stmw on


typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

extern u8 g_thingManager[];
extern u32 g_iDeltaTimeMS;
extern u8 g_attachVTable[];
extern f32 g_fDeltaTimeSec;
extern Struct64 g_identity;
extern u8 g_zeroVector[32];

/* The player whose car is being moved (set around the car code's motion updates). */
void *g_pSourcePlayer;

void SubMatrixToQuaternion(void *, void *);
void *memcpy();
void Gfx_AnimExtractKeyFrame();
void XformVec(void *, void *, void *);
void Gfx_DrawAnimGeometryAux(void *, void *, u32, s32);
void MultiplyMatrix(void *, void *, void *);
void MotionState_InitAllSlavesNow(void *, void *, s32);
void ThingManagerList_Remove(void *, void *);
f64 sin(f64);
f64 cos(f64);
void Gfx_DrawGeometry();
void Gfx_DrawGeometry_MatrixNotCached();
void QuaternionToSubMatrix(void *, void *);
void QuaternionMult(void *, void *, void *);
void MotionState_DrawSlaves(u8 *motionState, void *parentMtx);
void MotionState_ReleaseSlavesByType(void *, u8);
void ThingManagerList_Append(void **, void *);
void ThingManagerList_RemoveReleasedThings();

typedef struct AnimNodeHdr {
    u8 pad_00[0x1C];
    u8 childCount;
    u8 unk1D;
    u8 sizeIn32ByteUnits; /* node plus its subtree, in 32-byte units */
    u8 flags;             /* bits 0-1: already blown/processed */
} AnimNodeHdr;
/* A slave thing's vtable (THING_VT_*). */
typedef struct AttachObj {
    u8 pad_00[0xC];
    void (*move)(void *, void *);           /* 0x0C: THING_VT_MOVE */
    void (*draw)(void *, void *);           /* 0x10: THING_VT_DRAW */
    u8 pad_14[0x24 - 0x14];
    void (*slaveTransform)(void *, void *, void *); /* 0x24: THING_VT_SLAVE_TRANSFORM */
} AttachObj;
typedef struct AttachThing AttachThing;
typedef struct MotionGeom {
    void *geom;             /* 0x00 */
    u16 mtxIndex;           /* 0x04: matrix slot, times 0x40 into the state's mtxs */
    u8 pad_06[2];
} MotionGeom;
/* A motion (animated model) definition. */
typedef struct MotionDef {
    u32 geomCount;          /* 0x00 */
    void **geoms;           /* 0x04: animated geometry, one pointer each */
    u32 geomEntryCount;     /* 0x08 */
    MotionGeom *geomEntries; /* 0x0C: static geometry entries */
    u8 pad_10[4];
    u32 *matrixCount;       /* 0x14: bone matrix count, shared by the animated geometry */
    f32 speed;              /* 0x18: playback rate */
    u8 phaseMode[3];        /* 0x1C: per phase: 0 = absent, 1 = loops, 2 = ping-pongs */
    u8 maxLoops;            /* 0x1F: loops of phase 1 before moving on, 0 = forever */
    f32 *phaseRange[3];     /* 0x20: [start, end] time of each phase */
    u8 pad_2C[4];           /* 0x2C: window events (MotionState_BlendTriggerEvents) */
} MotionDef;
typedef MotionDef MotionModel;
typedef struct MotionState {
    MotionModel *model;     /* 0x00 */
    u8 pad_04[3];
    u8 mtxsValid;           /* 0x07: cleared when mtxs is freed */
    u8 pad_08[0x10 - 0x08];
    u8 *mtxs;               /* 0x10 */
    AttachThing *child;     /* 0x14 */
} MotionState;
typedef struct AttachThing {
    u8 pad_00[0x10];
    f32 mtx[3][4];
    u8 pad_40[0x50 - 0x40];
    f32 pos[3];
    u8 pad_5C[0x74 - 0x5C];
    u32 flags;
    u8 pad_78[0x82 - 0x78];
    u8 mtxIndex;    /* 0x82: the parent's motion matrix it rides on (PhysicalObject.slaveFlag) */
    u8 pad_83[0x8C - 0x83];
    AttachObj *obj;
    u8 pad_90[0xA4 - 0x90];
    struct AttachThing *next;
} AttachThing;
typedef struct AnimQuat { f32 x, y, z, w; } AnimQuat;

extern const f32 kMotionBlendZero;
extern f32 kMotionBlendOne;
/* zero-vector image of a local initialiser; as `pose = {0}` the copy is scheduled before the event call */
extern Vec4Words lbl_800CC458;

void CopyMatrix(void *, void *);
void CopyVector(void *, void *);
s32 MatrixCache_Get(u32, void *);
void MatrixCache_Free();
void ThingManagerList_EmancipateSlaves();
void ThingManagerList_ReleaseAll();
void Thing_MoveSlaves(void *);
void Thing_DrawSlaves(void *);



/* MotionPlayback.phase */
#define MOTION_PHASE_INTRO 0
#define MOTION_PHASE_MAIN  1
#define MOTION_PHASE_OUTRO 2

/* Where a motion is in its definition (what Motion_BlendHeartbeat_FPS advances). */
typedef struct MotionPlayback {
    struct MotionDef *def; /* 0x00 */
    u8 phase;             /* 0x04: MOTION_PHASE_* */
    u8 loops;             /* 0x05: loops of the main phase so far */
    u8 reverse;           /* 0x06: playing backwards (ping-pong) */
    u8 pad_07;
    f32 time;             /* 0x08 */
    f32 blend;            /* 0x0C: blend-in weight, 0 to 1 */
    f32 prevTime;         /* 0x10: time before this step */
    f32 rawTime;          /* 0x14 */
    s32 ended;            /* 0x18: the motion reached its end this step */
} MotionPlayback;

/* A wild card weapon's motion state (MotionState with its playback and spin). */
typedef struct WildcardState {
    MotionDef *def;         /* 0x00 */
    u8 pad_04[0xC];
    u32 matrices;           /* 0x10: cached pose matrices, 0 = none */
    u32 child;              /* 0x14: MotionState.child */
    MotionPlayback playback; /* 0x18 */
    u8 pad_34[0xC];
    s16 ammo;               /* 0x40 */
    u8 pad_42[2];
    f32 spinRate;           /* 0x44 */
    f32 spinTime;           /* 0x48 */
    WildCardScript *script; /* 0x4C */
} WildcardState;

typedef struct MotionStateData {
    MotionDef *def;       /* 0x00 */
    u8 track[3];          /* 0x04..0x06: current track indices */
    u8 matrixCount;       /* 0x07 */
    u8 pad_08[4];
    f32 value;            /* 0x0C */
    s32 matrixHandle;     /* 0x10 */
    u8 pad_14[4];
    MotionDef *prevDef;   /* 0x18 */
    u8 prevTrack[3];      /* 0x1C..0x1E */
    u8 pad_1f;
    f32 prevValue;        /* 0x20 */
    f32 blend;            /* 0x24 */
} MotionStateData;

/* (Re)initialises a motion state from its definition: picks the first existing
   track, snapshots the state as the "previous" one for blending, (re)allocates
   the matrix cache entry and releases attached slaves. */
void MotionState_Init(u8 *stateArg, s8 blendFromPrev, u32 *unused) {
    MotionStateData *state = (MotionStateData *)stateArg;
    u8 *p;
    s32 i;
    u32 *cnt;

    state->track[1] = 0;
    state->track[2] = 0;
    state->track[0] = 0;
    state->track[0] = 0;
    if (state->def != NULL) {
        if (state->def->phaseMode[0] == 0) {
            state->track[0]++;
            if (state->def->phaseMode[1] == 0) {
                state->track[0]++;
                if (state->def->phaseMode[2] != 0) {
                    state->value = *state->def->phaseRange[2];
                }
            } else {
                state->value = *state->def->phaseRange[1];
            }
        } else {
            state->value = *state->def->phaseRange[0];
        }
        for (;;) {
            switch (state->track[0]) {
            case 0:
                if (state->def->phaseMode[0] != 0) goto done;
                state->track[0] = 1;
            case 1:
                if (state->def->phaseMode[1] != 0) goto done;
                state->track[0] = 2;
            case 2:
                if (state->def->phaseMode[2] != 0) goto done;
                state->track[0] = 0;
            }
        }
done:
        if (blendFromPrev) {
            p = stateArg;
            for (i = 0; i > 0; i--) {
                memcpy(p + 0x18, stateArg + 0x18 + (i - 1) * 0x20, 0x20);
                p -= 0x20;
            }
            state->blend = kMotionBlendOne;
        } else {
            state->blend = kMotionBlendZero;
        }
        state->prevDef = state->def;
        state->prevTrack[0] = state->track[0];
        state->prevTrack[1] = state->track[1];
        state->prevTrack[2] = state->track[2];
        state->prevValue = state->value;
        cnt = state->def->matrixCount;
        if (state->matrixCount < *cnt) {
            if (state->matrixCount != 0) {
                MatrixCache_Free(state->matrixHandle);
            }
            state->matrixHandle = MatrixCache_Get(*cnt, stateArg);
            state->matrixCount = *cnt;
        }
        MotionState_ReleaseSlavesByType(stateArg, 0xFF);
    }
}

/* Releases every slave in the owner's list whose slaveType matches: runs its release vtable entry, unlinks it and parks it in the thing manager's list for its slot. */
void MotionState_ReleaseSlavesByType(void *owner, u8 slaveType) {
    SlaveOwner *state = (SlaveOwner *)owner;
    SlaveThing *slave;
    SlaveThing *next;

    for (slave = state->slaves; slave != NULL; slave = next) {
        next = slave->next;
        if (slave->slaveType == slaveType) {
            slave->vtbl[1](slave);
            ThingManagerList_Remove(&state->slaves, slave);
            slave->flags = slave->flags & ~0x00200000;
            slave->flags |= 0x1000;
            ThingManagerList_Append((void **)(g_thingManager + slave->slotIndex * 4 + THING_MANAGER_FREE_LISTS), slave);
        }
    }
}

void TEST_AnimTraverseHeirarchyToMatricesWorld();
/* Frees the motion state's matrix cache (detaching its slaves first), then releases all attached things. */
void MotionState_Release(void *self) {
    MotionState *state = (MotionState *)self;
    if (state->mtxs != 0) {
        ThingManagerList_EmancipateSlaves(state->mtxs, &state->child);
        MatrixCache_Free(state->mtxs);
        state->mtxs = 0;
        state->mtxsValid = 0;
    }
    ThingManagerList_ReleaseAll(&state->child);
    ThingManagerList_RemoveReleasedThings(&state->child);
}

#pragma dont_inline on
/* Copies the motion's base key frame into dst, resets the blend weight, then extracts the blended key frame over it. */
void MotionState_ExtractBlendedKeyFrame(void *motionState, s32 dst) {
    s32 *keyFrame = ((s32 **)((void **)motionState)[0])[5];
    MemCpy32(dst, (void *)keyFrame[4], keyFrame[0] << 5);
    ((f32 *)motionState)[9] = kMotionBlendZero;
    Gfx_AnimExtractKeyFrame(((void **)((void **)motionState)[6])[4], dst, ((f32 *)motionState)[8], keyFrame[0]);
}

/* Draws one motion state: its animated geometry, then its static geometry entries,
   then the slaves attached to it. */
void MotionState_Draw(void *self) {
    MotionState *state = (MotionState *)self;
    u32 i;
    u32 off;
    u32 *boneCount = state->model->matrixCount;

    off = 0;
    for (i = 0; i < state->model->geomCount; i++) {
        Gfx_DrawAnimGeometryAux(*(void **)((u8 *)state->model->geoms + off), state->mtxs, *boneCount, 0);
        off += 4;
    }
    i = 0;
    off = i;
    for (; i < state->model->geomEntryCount; i++) {
        MotionGeom *e = (MotionGeom *)((u8 *)state->model->geomEntries + off);
        Gfx_DrawGeometry_MatrixNotCached(e->geom, state->mtxs + (e->mtxIndex << 6));
        off += 8;
    }
    MotionState_DrawSlaves(self, 0);
}

void MotionState_Draw2(MotionState *state, void *worldMtx, void *matrices) {
    u8 sp60[0x800];
    f32 sp20[16] __attribute__((aligned(16)));
    f32 sp10[4] __attribute__((aligned(16)));
    u32 i;
    u32 *kf = state->model->matrixCount;

    if (state->mtxs == 0) {
        MotionState_ExtractBlendedKeyFrame((u8 *)state, (s32)sp60);
        SubMatrixToQuaternion(worldMtx, sp10);
        TEST_AnimTraverseHeirarchyToMatricesWorld(sp10, (u8 *)worldMtx + 0x30, sp60, *kf, matrices, kMotionBlendZero);
        for (i = 0; i < state->model->geomCount; i++) {
            Gfx_DrawAnimGeometryAux(state->model->geoms[i], matrices, *kf, 0);
        }
        for (i = 0; i < state->model->geomEntryCount; i++) {
            MotionGeom *e = &state->model->geomEntries[i];
            Gfx_DrawGeometry(e->geom, (u8 *)matrices + (e->mtxIndex << 6));
        }
        MotionState_DrawSlaves((u8 *)state, 0);
    } else {
        u8 *base = state->mtxs;
        for (i = 0; i < state->model->geomCount; i++) {
            Gfx_DrawAnimGeometryAux(state->model->geoms[i], base, *kf, (s32)worldMtx);
        }
        for (i = 0; i < state->model->geomEntryCount; i++) {
            MotionGeom *e = &state->model->geomEntries[i];
            void *obj = e->geom;
            MultiplyMatrix(base + (e->mtxIndex << 6), worldMtx, sp20);
            Gfx_DrawGeometry(obj, sp20);
        }
        MotionState_DrawSlaves((u8 *)state, worldMtx);
    }
}

/* Releases any existing slave objects in the given group from a motion state,
 * then spawns and attaches all slave objects described by slaveList for that group. */
void MotionState_InitAllSlavesNow(void *motionState, void *slaveList, s32 group) {
    struct SlaveParam { f32 x, y, z, w; };
    struct SlaveDescList {
        u32 count;
        u8 *items;
    };
    MotionState *state = (MotionState *)motionState;
    struct SlaveDescList *list = (struct SlaveDescList *)slaveList;
    PhysicalObject *next;
    PhysicalObject *thing;
    u32 off;
    u32 i;

    for (thing = (PhysicalObject *)state->child; thing != NULL; thing = next) {
        next = thing->listNext;
        if (thing->slaveGroup == (u8)group) {
            ((void (*)(void *))thing->vtable[1])(thing);
            ThingManagerList_Remove(&state->child, thing);
            thing->flags = thing->flags & ~0x00200000;
            thing->flags |= 0x1000;
            ThingManagerList_Append((void **)(g_thingManager + thing->managerIndex * 4 + THING_MANAGER_FREE_LISTS), thing);
        }
    }
    for (i = 0, off = 0; i < list->count; i++) {
        struct SlaveParam initQuat = {0.0f, 0.0f, 0.0f, 1.0f};
        u8 *item = list->items + off;
        ThingManagerList_TriggerSlaves(&state->child, item, item, &initQuat, &g_zeroVector, group);
        off += 0x20;
    }
}

/* Triggers slave effects from slaveList whose trigger time falls within
 * the current frame window [time, time + g_iDeltaTimeMS). */
void MotionState_InitSlavesTimed(MotionState *state, void *slaveList, s32 group, u32 time) {
    struct SlaveParam { f32 x, y, z, w; };
    struct SlaveDesc {
        u8 pad_00[0x14];
        f32 triggerTime;
        u8 pad_18[0x08];
    };
    struct SlaveDescList {
        u32 count;
        struct SlaveDesc *items;
    };
    struct SlaveDescList *list = (struct SlaveDescList *)slaveList;
    u32 i;

    for (i = 0; i < list->count; i++) {
        struct SlaveParam initQuat = {0.0f, 0.0f, 0.0f, 1.0f};
        struct SlaveDesc *item = &list->items[i];
        if (item->triggerTime >= (f32)time && item->triggerTime < (f32)(time + g_iDeltaTimeMS)) {
            ThingManagerList_TriggerSlaves(&state->child, item, item, &initQuat, &g_zeroVector, group);
        }
    }
}

/* Fires slave triggers for every keyframe event whose time lies inside the
 * time window [windowEnd, windowStart] of this motion state (direction depends on
 * the reverse flag). */
void MotionState_BlendTriggerEvents(void *stateArg, void *eventDataArg, void *boundsOverride) {
    struct MotionStateView {
        u8 pad0[0x14];
        u32 list;
        struct {
            u8 pad0[0x2c];
            u32 eventCount;
        } *def;
        u8 pad1c[2];
        u8 reverse;
        u8 pad1f[9];
        f32 windowStart;
        f32 windowEnd;
    } *state = stateArg;
    struct EventData {
        u8 pad0[4];
        u8 *events;
    } *eventData = eventDataArg;
    struct Event {
        u8 pad0[0x14];
        f32 time;
        u8 pad18[8];
    };
    Vec4Words bounds __attribute__((aligned(16))) = {0, 0, 0, 0};
    f32 windowStart;
    f32 windowEnd;
    u8 *entry;
    u32 off;
    u32 i;
    s8 fire;
    f32 eventTime;

    if (boundsOverride != 0) {
        bounds = *(Vec4Words *)boundsOverride;
    }
    windowStart = state->windowStart;
    windowEnd = state->windowEnd;
    for (i = 0, off = 0; i < state->def->eventCount; i++) {
        fire = 0;
        entry = eventData->events + off;
        eventTime = ((struct Event *)entry)->time;
        if (state->reverse != 0) {
            if (windowStart > eventTime && windowEnd <= eventTime) {
                fire = 1;
            }
        } else if (windowStart <= eventTime && windowEnd > eventTime) {
            fire = 1;
        }
        if (fire) {
            struct { f32 x, y, z, w; } initQuat = {0.0f, 0.0f, 0.0f, 1.0f}; /* identity */
            ThingManagerList_TriggerSlaves(&state->list, entry, entry, &initQuat, &bounds, 0xff);
        }
        off += 0x20;
    }
}

/* Advances a motion's playback time by speed * frame delta, handling forward/backward
   direction and the loop / ping-pong / one-shot end behaviour of the current phase,
   then switches phase (0 -> 1 -> 2) when allowed by phaseLimit and carries over the overshoot. */
void Motion_BlendHeartbeat_FPS(void *motionPtr, f32 speed, u8 phaseLimit) {
    MotionPlayback *motion = motionPtr;
    f32 time, prevTime, rawTime, minTime, maxTime, overshoot, dt;
    MotionDef *def;
    s8 dir;
    s8 flags;
    u8 hit;
    u8 oldPhase;
    u8 maxLoops;

    rawTime = 0.0f;
    minTime = rawTime;
    maxTime = rawTime;
    motion->ended = 0;
    flags = 0;
    flags |= 1;
    prevTime = time = motion->time;
    dir = (s8)motion->reverse;
    overshoot = -1.0f;
    hit = 0;
    switch (motion->phase) {
    case 0:
        minTime = motion->def->phaseRange[0][0];
        maxTime = motion->def->phaseRange[0][1];
        break;
    case 1:
        def = motion->def;
        minTime = def->phaseRange[1][0];
        maxTime = def->phaseRange[1][1];
        switch (def->phaseMode[MOTION_PHASE_MAIN]) {
        case 0:
            break;
        case 1:
            maxLoops = def->maxLoops;
            if (maxLoops == 0 || motion->loops < maxLoops) {
                flags |= 2;
            }
            break;
        case 2:
            flags |= 4;
            break;
        }
        break;
    case 2:
        minTime = motion->def->phaseRange[2][0];
        maxTime = motion->def->phaseRange[2][1];
        break;
    }
    dt = speed * g_fDeltaTimeSec;
    if (dir) {
        switch (flags) {
        case 0:
        case 1:
        case 2:
        case 3:
            break;
        case 4:
            time += dt;
            rawTime = time;
            if (time > maxTime) {
                overshoot = time - maxTime;
                dir = 0;
                time = maxTime;
                hit = 1;
            }
            break;
        case 5:
            time -= dt;
            rawTime = time;
            if (time < minTime) {
                overshoot = minTime - time;
                dir = 0;
                time = minTime;
                hit = 1;
            }
            break;
        case 6:
            time += dt;
            rawTime = time;
            if (time > maxTime) {
                overshoot = time - maxTime;
                dir = 0;
                hit = 1;
                time = 2.0f * maxTime - time;
            }
            break;
        case 7:
            time -= dt;
            rawTime = time;
            if (time < minTime) {
                overshoot = minTime - time;
                dir = 0;
                hit = 1;
                time = 2.0f * minTime - time;
            }
            break;
        }
    } else {
        switch (flags) {
        case 0:
            time -= dt;
            rawTime = time;
            if (time < minTime) {
                overshoot = minTime - time;
                hit = 1;
                time = minTime;
            }
            break;
        case 1:
            time += dt;
            rawTime = time;
            if (time > maxTime) {
                overshoot = time - maxTime;
                hit = 1;
                time = maxTime;
            }
            break;
        case 2:
            time -= dt;
            rawTime = time;
            if (time < minTime) {
                overshoot = minTime - time;
                hit = 1;
                time = maxTime;
            }
            break;
        case 3:
            time += dt;
            rawTime = time;
            if (time > maxTime) {
                overshoot = time - maxTime;
                hit = 1;
                time = minTime;
            }
            break;
        case 4:
            time -= dt;
            rawTime = time;
            if (time < minTime) {
                overshoot = minTime - time;
                dir = 1;
                time = 2.0f * minTime - time;
            }
            break;
        case 5:
            time += dt;
            rawTime = time;
            if (time > maxTime) {
                overshoot = time - maxTime;
                dir = 1;
                time = 2.0f * maxTime - time;
            }
            break;
        case 6:
            time -= dt;
            rawTime = time;
            if (time < minTime) {
                overshoot = minTime - time;
                dir = 1;
                time = 2.0f * minTime - time;
            }
            break;
        case 7:
            time += dt;
            rawTime = time;
            if (time > maxTime) {
                overshoot = time - maxTime;
                dir = 1;
                time = 2.0f * maxTime - time;
            }
            break;
        }
    }
    motion->prevTime = prevTime;
    motion->rawTime = rawTime;
    oldPhase = motion->phase;
    motion->time = time;
    motion->reverse = dir;
    switch (motion->phase) {
    case MOTION_PHASE_INTRO:
        if (hit) {
            def = motion->def;
            if (def->phaseMode[MOTION_PHASE_MAIN] & (0 < phaseLimit)) {
                motion->phase = 1;
            } else if (def->phaseMode[MOTION_PHASE_OUTRO] & (phaseLimit > 1)) {
                motion->phase = 2;
            }
        }
        break;
    case 1:
        motion->loops += hit;
        maxLoops = motion->def->maxLoops;
        if (maxLoops != 0 && motion->loops >= maxLoops) {
            motion->loops = maxLoops;
            def = motion->def;
            if (def->phaseMode[MOTION_PHASE_OUTRO] & (phaseLimit > 1)) {
                motion->phase = 2;
            } else {
                motion->time = def->phaseRange[1][1];
                motion->ended = 1;
            }
        }
        break;
    case 2:
        if (hit) {
            motion->ended = 1;
        }
        break;
    }
    if (motion->phase != oldPhase) {
        switch (motion->phase) {
        case 0:
            motion->time = motion->def->phaseRange[0][0] + overshoot;
            break;
        case 1:
            motion->time = motion->def->phaseRange[1][0] + overshoot;
            break;
        case 2:
            motion->time = motion->def->phaseRange[2][0] + overshoot;
            break;
        }
    }
}
/* Moves every attached child thing of a motion state: each child's matrix is concatenated with the parent's bone matrix (and optional parent transform), its move callback run, then its old position/matrix restored. Finally removes released children. */
void MotionState_MoveSlaves(MotionState *state, void *parentMtx, void *originVec) {
    s32 flags;
    f32 savedMtx[4][4] __attribute__((aligned(16)));
    f32 worldMtx[4][4] __attribute__((aligned(16)));
    Vec4Words savedRot;
    Vec4Words savedPos;
    Vec4Words origin = {0, 0, 0, 0};
    f32 dummy[4] __attribute__((aligned(16)));
    void *parent;
    AttachThing *child;
    u8 *mtxBase;
    AttachThing *nextChild;

    parent = NULL;
    mtxBase = state->mtxs;
    if (originVec != NULL) {
        origin = *(Vec4Words *)originVec;
    }
    if (parentMtx != &g_identity) {
        parent = parentMtx;
    }
    for (child = state->child; child != NULL; child = nextChild) {
        flags = child->flags;
        nextChild = child->next;
        if (!(flags & 0x201000)) {
            if (!(flags & 0x400000)) {
                CopyVector(&savedPos, child->pos);
                CopyMatrix(savedMtx, child->mtx);
                if (parent != NULL) {
                    MultiplyMatrix(mtxBase + (child->mtxIndex << 6), parent, worldMtx);
                    child->obj->slaveTransform(child, worldMtx, child->obj);
                } else {
                    ((void (*)(void *, void *))child->obj->slaveTransform)(child, mtxBase + (child->mtxIndex << 6));
                }
                savedRot = *(Vec4Words *)child;
                *(Vec4Words *)child = origin;
                child->obj->move(child, child->obj);
                Thing_MoveSlaves(child);
                CopyVector(child->pos, &savedPos);
                CopyMatrix(child->mtx, savedMtx);
                CopyVector(child, &savedRot);
            } else {
                child->obj->move(child, child->obj);
            }
        }
    }
    ThingManagerList_RemoveReleasedThings(&state->child);
}

/* Draws every attached child of a motion state, temporarily posing each by its bone matrix (optionally concatenated with parentMtx), then restoring its position and matrix. */
void MotionState_DrawSlaves(u8 *motionState, void *parentMtx) {
    f32 savedPos[4] __attribute__((aligned(16)));
    f32 savedMtx[4][4];
    f32 worldMtx[4][4];
    MotionState *self;
    AttachThing *child;

    self = (MotionState *)motionState;
    child = self->child;
    if (parentMtx != NULL && parentMtx != (void *)&g_identity) {
        while (child != NULL) {
            if (!(child->flags & 0x200200)) {
                CopyVector(savedPos, child->pos);
                CopyMatrix(savedMtx, child->mtx);
                MultiplyMatrix(self->mtxs + (child->mtxIndex << 6), parentMtx, worldMtx);
                child->obj->slaveTransform(child, worldMtx, child->obj);
                child->obj->draw(child, child->obj);
                Thing_DrawSlaves(child);
                CopyVector(child->pos, savedPos);
                CopyMatrix(child->mtx, savedMtx);
            }
            child = child->next;
        }
    } else {
        while (child != NULL) {
            if (!(child->flags & 0x200200)) {
                CopyVector(savedPos, child->pos);
                CopyMatrix(savedMtx, child->mtx);
                ((void (*)(void *, void *))child->obj->slaveTransform)(child, self->mtxs + (child->mtxIndex << 6));
                child->obj->draw(child, child->obj);
                Thing_DrawSlaves(child);
                CopyVector(child->pos, savedPos);
                CopyMatrix(child->mtx, savedMtx);
            }
            child = child->next;
        }
    }
}

/* Draws the attached child things whose object matches the attach vtable (corona only),
   composing each child's matrix with parentMtx when one is given. Child pos/mtx are restored after. */
void MotionState_DrawSlavesAttachCoronaOnly(void *motionState, void *parentMtx) {
    f32 savedPos[4] __attribute__((aligned(16)));
    f32 savedMtx[4][4];
    f32 worldMtx[4][4];
    MotionState *self;
    AttachThing *child;

    self = motionState;
    child = self->child;
    if (parentMtx != NULL && parentMtx != (void *)&g_identity) {
        while (child != NULL) {
            if (!(child->flags & 0x200200) && child->obj == (void *)g_attachVTable) {
                CopyVector(savedPos, child->pos);
                CopyMatrix(savedMtx, child->mtx);
                MultiplyMatrix(self->mtxs + (child->mtxIndex << 6), parentMtx, worldMtx);
                child->obj->slaveTransform(child, worldMtx, child->obj);
                child->obj->draw(child, child->obj);
                Thing_DrawSlaves(child);
                CopyVector(child->pos, savedPos);
                CopyMatrix(child->mtx, savedMtx);
            }
            child = child->next;
        }
    } else {
        while (child != NULL) {
            if (!(child->flags & 0x200200) && child->obj == (void *)g_attachVTable) {
                CopyVector(savedPos, child->pos);
                CopyMatrix(savedMtx, child->mtx);
                ((void (*)(void *, void *))child->obj->slaveTransform)(child, self->mtxs + (child->mtxIndex << 6));
                child->obj->draw(child, child->obj);
                Thing_DrawSlaves(child);
                CopyVector(child->pos, savedPos);
                CopyMatrix(child->mtx, savedMtx);
            }
            child = child->next;
        }
    }
}

/* Extracts the motion state's blended key frame and, if it has a key-frame count, builds the world-space matrices for the hierarchy from it. */
void MotionState_BuildMatricesWorld(void *outMatrices, void *parentMatrix, void *motionState, f32 blend) {
    u8 keyFrame[0x800];
    s32 *hierarchy;
    void *animData;
    if (((u32 *)motionState)[4] != 0) {
        animData = ((void **)motionState)[0];
        hierarchy = ((s32 **)animData)[5];
        MotionState_ExtractBlendedKeyFrame(motionState, (s32)keyFrame);
        TEST_AnimTraverseHeirarchyToMatricesWorld(outMatrices, parentMatrix, keyFrame, hierarchy[0], ((u32 *)motionState)[4], blend);
    }
}

/* Updates each attached thing in the motion state's child list: runs its update with a temporary pose, then restores its position/matrix, and finally drops released things. */
void Motion_HeartbeatB2(MotionState *state, void *overridePose) {
    u8 *mtxBase;
    AttachThing *thing;
    f32 savedMtx[4][4] __attribute__((aligned(16)));
    Vec4Words pose;
    Vec4Words savedPos;
    Vec4Words savedHead;

    MotionState_BlendTriggerEvents(state, *(u8 **)state + 0x2C, overridePose);
    mtxBase = state->mtxs;
    pose = lbl_800CC458;
    if (overridePose != NULL) {
        pose = *(Vec4Words *)overridePose;
    }
    for (thing = state->child; thing != NULL; thing = thing->next) {
        if (!(thing->flags & 0x201000)) {
            if (!(thing->flags & 0x400000)) {
                CopyVector(&savedPos, thing->pos);
                CopyMatrix(savedMtx, thing->mtx);
                ((void (*)(void *, void *))thing->obj->slaveTransform)(thing, mtxBase + (thing->mtxIndex << 6));
                savedHead = *(Vec4Words *)thing;
                *(Vec4Words *)thing = pose;
                thing->obj->move(thing, thing->obj);
                Thing_MoveSlaves(thing);
                CopyVector(thing->pos, &savedPos);
                CopyMatrix(thing->mtx, savedMtx);
                CopyVector(thing, &savedHead);
            } else {
                thing->obj->move(thing, thing->obj);
            }
        }
    }
    ThingManagerList_RemoveReleasedThings(&state->child);
}

// Advances the heartbeat animation and dispatches window events before moving slaves.
void MotionState_Heartbeat(WildcardState *state, void *slaveData, void *boundsOverride) {
    u32 i;
    f32 *element;
    f32 weight;

    weight = 0.0f;
    state->playback.blend = state->playback.blend + g_fDeltaTimeSec;
    if (state->playback.blend > 1.0f) {
        state->playback.blend = 1.0f;
    }
    Motion_BlendHeartbeat_FPS(&state->playback, state->playback.def->speed, 2);
    element = &state->playback.time;
    for (i = 1; i < 1; i++) {
        weight -= 1.0f;
        element[9] = weight * g_fDeltaTimeSec + element[9];
        if (element[9] <= 0.0f) {
            element[9] = 0.0f;
        } else {
            Motion_BlendHeartbeat_FPS(&element[6], *(f32 *)(*(u8 **)&element[6] + 0x18), 2);
        }
        element += 8;
    }
    if (slaveData != NULL) {
        MotionState_BlendTriggerEvents(state, (u8 *)state->def + 0x2C, boundsOverride);
        MotionState_MoveSlaves((MotionState *)state, slaveData, boundsOverride);
    }
}

/* Advances a motion state's heartbeat blend, rebuilds the pose with the heartbeat rotation applied, then fires window events and moves slaves. */
void WildcardState_Heartbeat(WildcardState *state, void *worldMtx, s32 boundsOverride) {
    u8 pose[0x800];
    f32 skelQuat[4];
    f32 heartbeatQuat[4];
    f32 combinedQuat[4];
    f32 limit, zero, one, step, angle;
    u32 i;
    u8 *slot;
    struct WildCardInfo *info;
    u32 *animDef;

    limit = 1.0f;
    step = 0.0f;
    state->playback.blend = state->playback.blend + g_fDeltaTimeSec;
    if (state->playback.blend > limit) {
        state->playback.blend = limit;
    }
    Motion_BlendHeartbeat_FPS(&state->playback, state->playback.def->speed, 2);
    one = 1.0f;
    slot = (u8 *)&state->playback.time;
    zero = 0.0f;
    /* a loop over further blend layers that never runs (i < 1); its layout is unknown, so it stays by offset */
    for (i = 1; i < 1; i++) {
        step -= one;
        *(f32 *)(slot + 0x24) = step * g_fDeltaTimeSec + *(f32 *)(slot + 0x24);
        if (*(f32 *)(slot + 0x24) <= zero) {
            *(f32 *)(slot + 0x24) = zero;
        } else {
            Motion_BlendHeartbeat_FPS(slot + 0x18, *(f32 *)(*(u8 **)(slot + 0x18) + 0x18), 2);
        }
        slot += 0x20;
    }
    if (state->playback.phase == MOTION_PHASE_OUTRO && (u32)state->ammo < state->script->info->ammoPerStep) {
        /* Too little ammo for another shot: hold the end of the outro. */
        state->playback.time = state->playback.def->phaseRange[2][1];
    }
    if (state->matrices != 0) {
        animDef = state->playback.def->matrixCount;
        MotionState_ExtractBlendedKeyFrame(state, (s32)pose);
        info = state->script->info;
        if (info->spinType == 1 || info->spinType == 2) {
            f32 sn;
            angle = 0.5f * state->spinTime * state->spinRate;
            heartbeatQuat[3] = (f32)cos(angle);
            sn = (f32)sin(angle);
            heartbeatQuat[1] = 0.0f;
            heartbeatQuat[0] = sn;
            heartbeatQuat[2] = 0.0f;
            info = state->script->info;
            QuaternionMult(heartbeatQuat, pose + (info->spinNode << 5), combinedQuat);
            info = state->script->info;
            *(Vec4Words *)(pose + (info->spinNode << 5)) = *(Vec4Words *)combinedQuat;
        }
        {
        void TEST_AnimTraverseHeirarchyToMatricesWorld(void *, void *, void *, u32, f32, u32);
        SubMatrixToQuaternion(worldMtx, skelQuat);
        TEST_AnimTraverseHeirarchyToMatricesWorld(skelQuat, (u8 *)worldMtx + 0x30, pose, animDef[0], 1.0f, state->matrices);
        }
    }
    MotionState_BlendTriggerEvents(state, (u8 *)state->def + 0x2C, (void *)boundsOverride);
    MotionState_MoveSlaves((MotionState *)state, NULL, (void *)boundsOverride);
}
#pragma dont_inline off
static inline void TEST_AnimTransformSiblings(u8 *out, AnimQuat **vspRef, u32 m, u8 *child, AnimQuat **qspRef, AnimQuat *q) {
    AnimQuat *p;
    u32 k;
    child += child[0x1e] << 5;
    *vspRef += m;
    p = *vspRef;
    **qspRef = *q;
    ++*qspRef;
    for (k = 0; k < m; ++k) {
        --p;
        XformVec(out, child + 0x10, p);
        child += child[0x1e] << 5;
    }
}
/* 4x4 bone matrix: rotation in the upper 3x4 block, translation in the last row. */
typedef struct AnimMatrix {
    char rotation[0x30];
    AnimQuat translation;
} AnimMatrix;
/* Walks an animation bone hierarchy, accumulating each bone's rotation (quaternion)
   and position into world-space 4x4 matrices written consecutively to out_mtx. */
void TEST_AnimTraverseHeirarchyToMatricesWorld(rootRot, rootPos, bones, boneCount, out_mtx)
AnimQuat *rootRot; AnimQuat *rootPos; u8 *bones; u32 boneCount; AnimMatrix *out_mtx;
{
    AnimQuat stackB[64] __attribute__((aligned(16)));
    AnimQuat stackA[64];
    AnimMatrix rootMtx;
    AnimQuat parentRot;
    AnimQuat worldRot;
    AnimQuat worldPos;
    AnimMatrix *mtx;
    u32 i;
    AnimQuat *posStack = stackB;
    AnimQuat *rotStack = stackA;
    u8 *bone;
    u8 *firstChild;
    u32 k;
    u32 childCount;
    f32 zero;

    bone = bones;
    mtx = out_mtx;
    worldPos.w = kMotionBlendZero;
    parentRot = *rootRot;
    QuaternionToSubMatrix(rootRot, &rootMtx);
    rootMtx.translation = *rootPos;
    XformVec(&rootMtx, bones + 0x10, &worldPos);
    zero = kMotionBlendZero;
    for (i = 0; i < boneCount; i++) {
        QuaternionMult(&parentRot, bone, &worldRot);
        parentRot = worldRot;
        QuaternionToSubMatrix(&worldRot, mtx);
        mtx->translation = worldPos;
        mtx->translation.w = zero;
        childCount = bone[0x1C];
        if (childCount != 0) {
            firstChild = bone + 0x20;
            k = childCount - 1;
            XformVec(mtx, firstChild + 0x10, &worldPos);
            if (k != 0) {
                TEST_AnimTransformSiblings((u8 *)mtx, &posStack, k, firstChild, &rotStack, &worldRot);
            }
        } else {
            worldPos = *--posStack;
            rotStack -= bone[0x1D] + 1;
            parentRot = *rotStack++;
        }
        bone += 0x20;
        mtx++;
    }
}
/* Recursively marks an anim node and its children as blown; returns the number of nodes newly marked (0 if already marked). */
s32 AnimNodes_BlowBranch(AnimNodeHdr *node) {
    s32 total = 1;
    u32 i;
    AnimNodeHdr *child = (AnimNodeHdr *)((u8 *)node + 0x20);
    if (node->flags & 3) {
        return 0;
    }
    node->flags |= 2;
    for (i = 0; i < node->childCount; i++) {
        total += AnimNodes_BlowBranch(child);
        child = (AnimNodeHdr *)((u8 *)child + (child->sizeIn32ByteUnits << 5));
    }
    return total;
}
