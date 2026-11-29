/* Debris: loose bits that fly off, bounce on the terrain and settle. */

#include "common.h"

typedef struct { f32 x, y, z, w; } TSRVec4;
s32 RandomAdd_s32(s32, s32);
f32 PSVECDotProduct(void *, void *);
extern f32 RandomAdd(f32, f32);
extern u32 g_iDeltaTimeMS;
extern void Debris_MacroStep(void *, f32);
extern f32 g_fDeltaTimeMS;
extern f32 g_fDeltaTimeSec;
void Gfx_DrawGeometry();
void Gfx_DrawGeometry_MatrixNotCached();
void QuaternionToSubMatrix(void *, void *);
f32 Gfx_GetMinCameraDistSquared(void *);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
f32 Sqrt();
typedef struct Vec2Words {
    s32 w[2];
} Vec2Words;
s32 RayHitsTerrain_Aux3(s32 origin, void *dir, s32 t, s32 hitInfo);
extern void Thing_Release();

s32 Thing_Init();
/* The geometry a piece is drawn with; only its bounding radius is read here. */
typedef struct DebrisModel {
    u8 pad_00[0x1C];
    f32 radius;             /* 0x1C */
} DebrisModel;

/* A debris piece (a Thing). */
typedef struct Debris {
    f32 velocity[3];        /* 0x00 */
    u8 pad_0C[4];
    u8 matrix[0x30];        /* 0x10: sub-matrix built from orientation */
    TSRVec4 pos;            /* 0x40 */
    TSRVec4 orientation;    /* 0x50: quaternion */
    u8 pad_60[0x10];
    f32 radius;             /* 0x70 */
    u32 flags;              /* 0x74: DEBRIS_FLAG_* */
    u8 pad_78[8];
    u16 state;              /* 0x80 */
    u8 pad_82[0x2E];
    f32 spinAxis[3];        /* 0xB0 */
    f32 spinSpeed;          /* 0xBC */
    DebrisModel *geometry;  /* 0xC0 */
    f32 gravity;            /* 0xC4 */
    s32 lifetimeMs;         /* 0xC8 */
    f32 mass;               /* 0xCC */
    TSRVec4 newPos;         /* 0xD0: end of the simulated step */
    f32 velPerSec[3];       /* 0xE0: newPos - pos per second of the step */
    u8 pad_EC[4];
    s32 lastStepMs;         /* 0xF0: time left in the simulated step */
} Debris;

#define DEBRIS_FLAG_AT_REST 0x1
#define DEBRIS_FLAG_NO_COLLIDE 0x2
#define DEBRIS_FLAG_CACHED_MATRIX 0x20000000

/* What Debris_Init is given; vectors are copied as two word pairs. */
typedef struct DebrisSpawn {
    Vec2Words position[2];  /* 0x00: .w is forced to 1.0f */
    Vec2Words orientation[2]; /* 0x10 */
    Vec2Words spin[2];      /* 0x20: axis and speed */
    Vec2Words velocity[2];  /* 0x30 */
    f32 gravity;            /* 0x40 */
    DebrisModel *geometry;  /* 0x44 */
    s32 lifetimeMs;         /* 0x48 */
    f32 mass;               /* 0x4C */
    u32 noCollide;          /* 0x50 */
} DebrisSpawn;

/* Copies a 16-byte vector half by half (word moves). */
#define HALVES(v) ((Vec2Words *)(v))

/* Initializes a debris thing from a spawn descriptor: copies transform, velocity,
   model and parameters, and sets state and flags. */
s32 Debris_Init(u8 *p, u8 *src) {
    Debris *debris = (Debris *)p;
    DebrisSpawn *spawn = (DebrisSpawn *)src;
    DebrisModel *model;

    Thing_Init(p, 0);
    debris->geometry = spawn->geometry;
    HALVES(debris->spinAxis)[0] = spawn->spin[0];
    HALVES(debris->spinAxis)[1] = spawn->spin[1];
    HALVES(&debris->orientation)[0] = spawn->orientation[0];
    HALVES(&debris->orientation)[1] = spawn->orientation[1];
    HALVES(debris->velocity)[0] = spawn->velocity[0];
    HALVES(debris->velocity)[1] = spawn->velocity[1];
    ((f32 *)spawn->position)[3] = 1.0f;
    HALVES(&debris->pos)[0] = spawn->position[0];
    HALVES(&debris->pos)[1] = spawn->position[1];
    debris->lifetimeMs = spawn->lifetimeMs;
    debris->lastStepMs = -1;
    HALVES(&debris->newPos)[0] = HALVES(&debris->pos)[0];
    HALVES(&debris->newPos)[1] = HALVES(&debris->pos)[1];
    debris->state = 3;
    debris->gravity = spawn->gravity;
    debris->mass = spawn->mass;
    if (spawn->noCollide == 0) {
        debris->flags |= DEBRIS_FLAG_NO_COLLIDE;
    }
    debris->flags |= 0x01000000;
    model = debris->geometry;
    if (model != NULL) {
        debris->radius = model->radius;
    }
    return 1;
}

void RandomNumberGenerator_GetRandomVector(void *);

/* Advances one physics step of a debris piece: applies gravity, bounces it off terrain
   (damping velocity, randomising spin), puts it to rest when slow, and stores the new
   position and per-second velocity.  */
void Debris_MacroStep(void *selfArg, f32 stepTime) {
    Debris *self = selfArg;
    f32 savedDt;
    f32 hit[20] __attribute__((aligned(16)));
    f32 newPos[4] __attribute__((aligned(16)));
    f32 timeFrac[4] __attribute__((aligned(16)));
    f32 dot2;
    f32 savedSpin;
    f32 vy;
    f32 vx;
    f32 vz;
    f32 vxSq;
    f32 vySq;
    f32 vzSq;
    f32 unusedA;
    f32 unusedB;
    u8 bounced;

    savedDt = g_fDeltaTimeSec;
    if (!(self->flags & DEBRIS_FLAG_AT_REST)) {
        TimeHandler_SetTimeElapsedSec_f32(stepTime);
        self->velocity[1] += self->gravity * g_fDeltaTimeSec;
        newPos[3] = 1.0f;
        if (!(self->flags & DEBRIS_FLAG_NO_COLLIDE)) {
            timeFrac[0] = g_fDeltaTimeSec;
            bounced = 0;
            if ((s8)RayHitsTerrain_Aux3((s32)&self->pos, self, (s32)&timeFrac[0], (s32)hit) != 0) {
                AccumulateVector(self->velocity, &self->pos.x, newPos, timeFrac[0] * g_fDeltaTimeSec);
                bounced = 1;
                dot2 = 2.0f * PSVECDotProduct(self->velocity, &hit[4]);
                self->velocity[0] -= dot2 * hit[4];
                self->velocity[1] -= dot2 * hit[5];
                self->velocity[2] -= dot2 * hit[6];
                self->velocity[0] *= 0.5f;
                self->velocity[1] *= 0.5f;
                self->velocity[2] *= 0.5f;
                newPos[0] += g_fDeltaTimeSec * (self->velocity[0] * (1.0f - timeFrac[0]));
                newPos[1] += g_fDeltaTimeSec * (self->velocity[1] * (1.0f - timeFrac[0]));
                newPos[2] += g_fDeltaTimeSec * (self->velocity[2] * (1.0f - timeFrac[0]));
            } else {
                newPos[0] = (self->velocity[0] * g_fDeltaTimeSec) + self->pos.x;
                newPos[1] = (self->velocity[1] * g_fDeltaTimeSec) + self->pos.y;
                newPos[2] = (self->velocity[2] * g_fDeltaTimeSec) + self->pos.z;
            }
            if (bounced != 0) {
                vx = self->velocity[0];
                vy = self->velocity[1];
                vxSq = vx * vx;
                vz = self->velocity[2];
                vySq = vy * vy;
                vzSq = vz * vz;
                if ((vzSq + (vxSq + vySq)) < 1.0f) {
                    self->spinSpeed = 0.0f;
                    self->velocity[2] = 0.0f;
                    self->velocity[1] = 0.0f;
                    self->velocity[0] = 0.0f;
                    self->flags = self->flags | DEBRIS_FLAG_AT_REST;
                } else if ((vxSq + vzSq) > 2e-05f) {
                    f32 damping = 0.8f; /* a variable, not a literal: keeps the original operand order */
                    savedSpin = self->spinSpeed;
                    self->spinSpeed = savedSpin * damping;
                    RandomNumberGenerator_GetRandomVector(self->spinAxis);
                    self->spinSpeed = savedSpin;
                } else {
                    self->spinSpeed = 0.0f;
                }
            }
            self->newPos = *(TSRVec4 *)newPos;
            self->velPerSec[0] = (1000.0f * (newPos[0] - self->pos.x)) / (f32)self->lastStepMs;
            self->velPerSec[1] = (1000.0f * (newPos[1] - self->pos.y)) / (f32)self->lastStepMs;
            self->velPerSec[2] = (1000.0f * (newPos[2] - self->pos.z)) / (f32)self->lastStepMs;
        }
        TimeHandler_SetTimeElapsedSec_f32(savedDt);
    }
}

/* Per-frame update of a debris piece: when its simulation time budget runs out
   it snaps to the target position and re-simulates a step (budget scaled by
   camera distance), then integrates position and rotation, and releases the
   piece once its lifetime expires. Returns 1 while alive, 0 when released. */
s32 Debris_Move(Debris *self) {
    f32 stepMs;
    f32 dist;
    f32 dt;
    f32 t;
    TSRVec4 result;
    TSRVec4 quat;
    s32 timer;

    if (self->lastStepMs <= 0) {
        self->pos = self->newPos;
        stepMs = 500.0f;
        dist = Sqrt(Gfx_GetMinCameraDistSquared(&self->pos));
        if (dist > 9.0e2f) {
            self->lastStepMs = RandomAdd_s32(0x1F4, 0x32);
        } else {
            stepMs = ((dist - 6.0e1f) / 8.4e2f) * stepMs + RandomAdd(0.0f, 5.0e1f);
            self->lastStepMs = (s32)stepMs;
        }
        timer = self->lastStepMs;
        if (timer < (s32)g_iDeltaTimeMS) {
            self->lastStepMs = g_iDeltaTimeMS;
            stepMs = g_fDeltaTimeMS;
        }
        Debris_MacroStep(self, 0.001f * stepMs);
    }
    timer = self->lastStepMs;
    dt = g_fDeltaTimeMS;
    if (timer < (s32)g_iDeltaTimeMS) {
        dt = (f32)timer;
    }
    dt = 0.001f * dt;
    self->pos.x += self->velPerSec[0] * dt;
    self->pos.y += self->velPerSec[1] * dt;
    self->pos.z += self->velPerSec[2] * dt;
    GenerateQuaternion(self->spinAxis, &quat, self->spinSpeed * g_fDeltaTimeSec);
    QuaternionMult(&self->orientation, &quat, &result);
    self->orientation = result;
    self->lastStepMs -= g_iDeltaTimeMS;
    timer = self->lifetimeMs;
    if (timer < 0) {
        Thing_Release(self);
        return 0;
    }
    self->lifetimeMs = timer - g_iDeltaTimeMS;
    QuaternionToSubMatrix(&self->orientation, self->matrix);
    return 1;
}

/* Draws a debris piece's geometry, using the cached-matrix path when flag 0x20000000 is set. */
void Debris_Draw(void *selfArg) {
    Debris *self = (Debris *)selfArg;
    if (self->geometry != NULL) {
        if (self->flags & DEBRIS_FLAG_CACHED_MATRIX) {
            Gfx_DrawGeometry(self->geometry, self->matrix);
        } else {
            Gfx_DrawGeometry_MatrixNotCached(self->geometry, self->matrix);
        }
    }
}

/* Returns the mass stored in the debris object. */
f32 Debris_GetMass(void *debris) {
    return ((Debris *)debris)->mass;
}

void Thing_PreMove();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* Debris method table (Thing vtable layout). */
void *g_debrisVTable[18] = {
    Debris_Init, Thing_Release, Thing_PreMove, Debris_Move, Debris_Draw, Debris_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
