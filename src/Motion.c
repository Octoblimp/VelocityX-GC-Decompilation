/* Motion: a thing that just plays a motion (an animation with its slave effects). */

#include "common.h"
#include "math3d.h"

/* A word-wise copy of a 4-float vector (moved with lwz/stw, not lfs/stfs). */
typedef struct Vec4Words {
    u32 x, y, z, w;
} Vec4Words;
#define VEC4_WORDS(v) (*(Vec4Words *)(v))

extern u8 g_aMatStack[];

/* The motion state a thing plays its animation and slave effects with. */
typedef struct MotionState {
    u32 id;                 /* 0x00 the motion */
    u8 pad04[0xC];
    u32 model;              /* 0x10 nonzero: drawn without the matrix stack */
    u8 pad14[0x10];
    f32 time;               /* 0x24 */
} MotionState;

typedef struct Motion {
    f32 velocity[4];        /* 0x00 */
    f32 matrix[12];         /* 0x10 */
    f32 position[4];        /* 0x40 */
    f32 rotation[4];        /* 0x50 quaternion */
    u8 pad60[0x50];
    MotionState state;      /* 0xB0 */
} Motion;

/* What a Motion is created from. */
typedef struct MotionParams {
    u8 pad00[0x10];
    Vec4Words position;     /* 0x10 */
    Vec4Words rotation;     /* 0x20 */
    u32 id;                 /* 0x30 */
    void *slaves;           /* 0x34 slave effects, NULL none */
} MotionParams;

s32 Thing_Init();
void Thing_Release();
s32 Thing_PreMove(void);
f32 Thing_GetMass(void);
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo(u8 *thing, u32 index, u8 *info);
void Thing_GetInterfaceInfo(u8 *thing, u8 *info);
void Thing_SlaveTransform(void *thing, void *parentMatrix);
void *Thing_GetSurfaceScript(void);
s32 Thing_GetNearestNavPoint(void);
void Thing_GetInverseLocalInertiaTensor(void *thing, f32 *out);
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos(void *thing, void *out);
s32 Thing_GetOrientedCollision(void);
void MotionState_Init();
void MotionState_Release(MotionState *state);
void MotionState_BuildMatricesWorld(void *rotation, void *position, MotionState *state, f32 scale);
void MotionState_InitAllSlavesNow(MotionState *state, void *slaves, s32 type);
void MotionState_Heartbeat(MotionState *state, void *matrix, void *thing);
void MotionState_Draw(MotionState *state);
void MotionState_Draw2(MotionState *state, void *matrix, void *matStack);

s32 Motion_Init(Motion *motion, MotionParams *params) {
    MotionState *state = &motion->state;

    Thing_Init(motion);
    VEC4_WORDS(motion->position) = params->position;
    VEC4_WORDS(motion->rotation) = params->rotation;
    QuaternionToSubMatrix(motion->rotation, motion->matrix);
    state->id = params->id;
    state->time = 0.0f;
    MotionState_Init(state, 0);
    MotionState_BuildMatricesWorld(motion->rotation, motion->position, state, 1.0f);
    if (params->slaves != NULL) {
        MotionState_InitAllSlavesNow(state, params->slaves, 0xFF);
    }
    return 1;
}

void Motion_Release(Motion *motion) {
    MotionState_Release(&motion->state);
    Thing_Release(motion);
}

int Motion_Move(Motion *motion) {
    MotionState_BuildMatricesWorld(motion->rotation, motion->position, &motion->state, 1.0f);
    MotionState_Heartbeat(&motion->state, motion->matrix, motion);
    return 1;
}

void Motion_Draw(Motion *motion) {
    if (motion->state.model) {
        MotionState_Draw(&motion->state);
        return;
    }
    MotionState_Draw2(&motion->state, motion->matrix, g_aMatStack);
}

/* Returns 1 if the motion's id is in [first, end): its data is being unloaded. */
s32 Motion_Invalidate(Motion *motion, u32 first, u32 end) {
    u32 id = motion->state.id;
    if (id >= first && id < end) {
        return 1;
    }
    return 0;
}

/* .bss */
u8 g_aMatStack[4112];

/* .data */
void *g_motionVTable[18] = {
    Motion_Init, Motion_Release, Thing_PreMove, Motion_Move, Motion_Draw, Thing_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
