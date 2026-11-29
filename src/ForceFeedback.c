/* ForceFeedback: rumble effects emitted by objects in the world. */

#include "common.h"

void ExtractF32Key(u8 *, u8 *, f32);
extern u32 g_iDeltaTimeMS;
extern f32 g_fDeltaTimeMS;
u8 g_forcefeedback[2304];              /* 24 ForceFeedbackEmitter slots of 0x60 bytes */
typedef struct ForceFeedbackVec4 {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} ForceFeedbackVec4;
extern f32 DistanceXYZ(f32 *, f32 *, f32 *);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void ForceFeedback_Play();
void ExtractPointKey(void *keyListArg, void *stateArg, f32 dt);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on


/* Clears the effect id of all 24 rumble emitter slots, freeing them. */
void ForceFeedback_Init(void) {
    s32 slot;

    for (slot = 0; slot < 24; slot++) {
        *(s32 *)(g_forcefeedback + slot * 0x60) = 0;
    }
}

/* Effect definition referenced by a ForceFeedbackEmitter slot. */
typedef struct ForceFeedbackEffect {
    char pad_00[0x10];
    s32 scaleDuration;     /* 0x10 */
    s32 activeDuration;    /* 0x14 */
    s32 forceDuration;     /* 0x18 */
    char pad_1C[0x08];
    u8 *scaleKeys;         /* 0x24: keyframe track for scale intensity */
    u8 *forceKeys;         /* 0x28: keyframe track for force intensity */
    u8 radiusKeys[1];      /* 0x2C: point-key track for inner/outer radius */
} ForceFeedbackEffect;

/* One active rumble emitter slot (0x60 bytes) in g_forcefeedback. */
typedef struct ForceFeedbackEmitter {
    ForceFeedbackEffect *effect; /* 0x00: effect definition, NULL when slot is free */
    f32 innerRadius;       /* 0x04 */
    f32 outerRadius;       /* 0x08 */
    char pad_0C[0x10];
    u8 scaleActive;        /* 0x1C */
    char pad_1D[3];
    f32 intensity;         /* 0x20 */
    char pad_24[0x0C];
    u8 forceActive;        /* 0x30 */
    char pad_31[0x0F];
    f32 position[4];       /* 0x40 */
    s32 scaleTimeLeft;     /* 0x50: remaining ms of the scale effect */
    s32 activeTimeLeft;    /* 0x54: remaining ms of the "active" flag */
    s32 forceTimeLeft;     /* 0x58: remaining ms of the force effect */
    char pad_5C[4];
} ForceFeedbackEmitter;

/* Starts a rumble effect in the first free emitter slot, placed at `position`; does nothing if all 24 slots are busy. */
void ForceFeedback_Play(void *effect, void *position) {
    s32 i;
    ForceFeedbackEmitter *e;
    ForceFeedbackEffect *def = (ForceFeedbackEffect *)effect;

    for (i = 0; i < 24; i++) {
        if (*(u32 *)(g_forcefeedback + i * 0x60) == 0) {
            ((s32 *)g_forcefeedback)[i * 24] = (s32)effect;
            e = (ForceFeedbackEmitter *)(g_forcefeedback + i * 0x60);
            e->scaleActive = 1;
            e->forceActive = 1;
            *(ForceFeedbackVec4 *)e->position = *(ForceFeedbackVec4 *)position;
            e->activeTimeLeft = def->activeDuration;
            e->forceTimeLeft = def->forceDuration;
            e->scaleTimeLeft = def->scaleDuration;
            return;
        }
    }
}

/* Advances all 24 force-feedback emitter slots by the frame delta time,
   updating their radius and intensity keyframes and freeing expired slots. */
void ForceFeedback_Heartbeat(void) {
    s32 i;
    ForceFeedbackEmitter *emitter;

    for (i = 0; i < 24; i++) {
        emitter = &((ForceFeedbackEmitter *)g_forcefeedback)[i];
        if (emitter->effect != NULL) {
            ExtractPointKey(emitter->effect->radiusKeys, &emitter->innerRadius, g_fDeltaTimeMS);
            if (emitter->activeTimeLeft > 0) {
                emitter->activeTimeLeft -= g_iDeltaTimeMS;
            }
            if (emitter->forceTimeLeft > 0) {
                emitter->forceTimeLeft -= g_iDeltaTimeMS;
                if (emitter->forceTimeLeft >= 0) {
                    ExtractF32Key(emitter->effect->forceKeys, (u8 *)&emitter->intensity, g_fDeltaTimeMS);
                }
            }
            if (emitter->scaleTimeLeft > 0) {
                emitter->scaleTimeLeft -= g_iDeltaTimeMS;
                if (emitter->scaleTimeLeft >= 0) {
                    ExtractF32Key(emitter->effect->scaleKeys, (u8 *)&emitter->intensity, g_fDeltaTimeMS);
                }
            }
        }
        if (emitter->activeTimeLeft <= 0 && emitter->forceTimeLeft <= 0 && emitter->scaleTimeLeft <= 0) {
            emitter->effect = NULL;
        }
    }
}

/* Scans the 24 force-feedback emitters and reports, for the position in `pos`,
   whether a rumble zone is active, the strongest rumble force, and the
   strongest distance falloff scale. */
void ForceFeedback_GetForce(f32 *pos, u8 *outActive, s8 *outForce, f32 *outScale) {
    s32 i;
    s32 active;
    s32 force;
    f32 dist;
    f32 bestScale = 0.0f;

    force = 0;
    active = 0;
    if (pos != NULL) {
        for (i = 0; i < 24; i++) {
            ForceFeedbackEmitter *e = (ForceFeedbackEmitter *)(g_forcefeedback + i * 0x60);
            if (e->effect != NULL) {
                f32 scale;
                DistanceXYZ(pos, e->position, &dist);
                if (e->activeTimeLeft > 0 && dist < e->outerRadius) {
                    active = 1;
                }
                if (e->forceTimeLeft > 0 && dist < e->outerRadius) {
                    f32 v = (e->outerRadius - dist) / (e->outerRadius - e->innerRadius);
                    v = v * e->intensity;
                    v *= 255.0f;   /* rumble force is 0..255 */
                    if (v > (f32)force) {
                        force = (s32)v;
                    }
                }
                if (e->scaleTimeLeft > 0 && dist < e->outerRadius) {
                    scale = (e->outerRadius - dist) / (e->outerRadius - e->innerRadius);
                    if (scale > bestScale) {
                        bestScale = scale;
                    }
                }
            }
        }
    }
    *outActive = active;
    *outForce = force;
    *outScale = bestScale;
}
