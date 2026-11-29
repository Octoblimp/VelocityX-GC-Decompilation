/* Emitters: spawn points that create things (items, effects) at intervals while the
   camera is in range. */

#include "common.h"
#include "physical_object.h"
#include "quadpack.h"

typedef struct EmV4 {
    u32 w[4];
} EmV4;
s32 Thing_Init();
f32 MagnitudeVector();
s32 RandomAdd_s32(s32, s32);
f32 PSVECSquareDistance(f32 *a, f32 *b);
extern f32 g_fDeltaTimeMS;
extern u8 g_zeroVector[32];
void QuaternionToSubMatrix(void *, void *);
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void *ThingManager_DARYL_CreateThing(s32, void *);
extern void *g_emitterVTable[];
extern u8 g_CurrentViews;
extern void Thing_Release();

/* Static description of an emitter: what it spawns and how often. */
typedef struct EmitterType {
    u8 hasRangeDefault; /* nonzero: rangeDefault is valid */
    u8 selectMode;      /* 1 = random item, 2 = cycle through items */
    u8 hasRepeats;      /* nonzero: repeats is valid */
    u8 pad_03;
    s32 repeats;
    s32 intervalMin;
    s32 intervalMax;
    f32 rangeDefault;
    f32 speedScale;
    u32 itemCount;
    u32 *items;
    u32 spawnEvent;
} EmitterType;

/* Spawn parameters passed to Emitter_Init. */
typedef struct EmitterSpawn {
    EmV4 pos;
    EmV4 dir;
    u8 pad_20[0x10];
    EmitterType *type;
    u32 color;
    f32 range;
} EmitterSpawn;

typedef struct Emitter {
    Vec4Words velocity;
    f32 matrix[3][4];         /* 0x10: rotation rows, from the orientation quaternion */
    Vec4Words position;
    Vec4Words orientation;
    u8 pad_60[0x14];
    u32 flags;
    u8 pad_78[8];
    u16 state;
    u8 pad_82[0x12];
    u32 color;
    u8 pad_98[0x18];
    EmitterType *type;
    u32 item;
    u8 pad_B8[4];
    u32 timer;
    u32 itemIndex;
    s32 repeatsLeft;
    f32 range;
    f32 minCameraDistSq;
} Emitter;

/* Initialises an emitter from its spawn params: position/orientation, type,
   range and repeat count, optional spawn event; then sets its flags. */
s32 Emitter_Init(void *selfArg, void *spawnArg) {
    Emitter *self = selfArg;
    EmitterSpawn *spawn = spawnArg;
    EmitterType *type;
    f32 range;
    f32 one;
    u32 spawnEvent;
    struct {
        EmV4 pos;
        u32 event;
        u8 flag;
    } createInfo __attribute__((aligned(16)));

    Thing_Init(self);
    self->flags = 0;
    one = 1.0f;
    self->state = 0;
    *(EmV4 *)&self->orientation = spawn->dir;
    *(EmV4 *)&self->position = spawn->pos;
    *(f32 *)&self->position.w[3] = one;
    QuaternionToSubMatrix(&self->orientation, self->matrix);
    self->type = spawn->type;
    range = 0.0f;
    self->timer = 0;
    self->color = spawn->color;
    self->range = spawn->range;
    if (range == self->range) {
        type = spawn->type;
        if (type->hasRangeDefault != 0) {
            range = type->rangeDefault;
        }
        self->range = range;
    }
    type = self->type;
    if (type->hasRepeats != 0) {
        self->repeatsLeft = type->repeats;
    } else {
        self->repeatsLeft = 0;
    }
    type = self->type;
    if (type->selectMode == 0) {
        self->itemIndex = RandomAdd_s32(0, type->itemCount);
    }
    spawnEvent = self->type->spawnEvent;
    if (spawnEvent != 0) {
        createInfo.flag = 0;
        createInfo.pos = *(EmV4 *)&self->position;
        createInfo.event = spawnEvent;
        ThingManager_DARYL_CreateThing(0x10, &createInfo);
    }
    self->flags |= 0x80000 | 0x202;
    return 1;
}
s32 Emitter_InCameraRange(u8 *self, f32 range);
/* Per-frame update of a particle/thing emitter: scales elapsed time by the
 * emitter's speed, then spawns items each time its countdown timer expires
 * (picking randomly or cyclically from its item table), releasing itself
 * once its repeat count runs out. */
s32 Emitter_Move(void *selfArg) {
    Emitter *self = selfArg;
    u32 dt;
    EmitterType *type;
    struct { Vec4Words a, b, c, z; u32 item, col; f32 speed, scale; } p __attribute__((aligned(16)));
    if (self->flags & 0x2000000) return 1;
    self->flags |= 0x10;
    if (self->type->speedScale > 0.0f) {
        dt = g_fDeltaTimeMS * (self->type->speedScale * MagnitudeVector(self) + 1.0f);
        if (dt > 1000) dt = 1000;
    } else {
        dt = g_fDeltaTimeMS;
    }
    if (self->type->itemCount != 0) {
        for (;;) {
            if (self->timer != 0) {
                if (dt > self->timer) {
                    dt -= self->timer;
                } else {
                    self->timer -= dt;
                    return 1;
                }
            }
            type = self->type;
            self->timer = RandomAdd_s32(type->intervalMin, type->intervalMax);
            type = self->type;
            if (type->itemCount != 0) {
                if (type->selectMode == 1) {
                    self->itemIndex = RandomAdd_s32(0, type->itemCount);
                } else if (type->selectMode == 2) {
                    self->itemIndex += 1;
                    if (self->itemIndex >= self->type->itemCount) {
                        self->itemIndex = 0;
                    }
                }
                self->item = self->type->items[self->itemIndex];
            }
            if (self->item != 0 && (u32)Emitter_InCameraRange((u8 *)self, self->range) != 0) {
                p.item = self->item;
                    p.a = self->position;
    p.b = self->orientation;
    p.c = self->velocity;
                p.col = self->color;
                p.speed = self->type->speedScale;
                p.scale = 0.0f;
                p.z = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(1, &p);
            }
            if (self->repeatsLeft > 0) {
                if (self->repeatsLeft == 1) {
                    Thing_Release(self);
                    break;
                }
                self->repeatsLeft -= 1;
            }
        }
    }
    return 1;
}

typedef struct EmitterChild {
    u8 pad_00[0x30];
    u32 owner; /* 0x30: cleared when the parent emitter lets go */
} EmitterChild;

typedef struct EmitterRelease {
    u8 pad_00[0x8C];
    u8 *vtable;          /* 0x8C */
    EmitterChild *child; /* 0x90 */
} EmitterRelease;

/* Releases an emitter: if it still holds a child of the standard emitter type, detaches it, then frees the thing. */
void Emitter_Release(void *emitterArg) {
    EmitterRelease *emitter = (EmitterRelease *)emitterArg;
    void *dummy[3];
    dummy[0] = emitterArg;
    dummy[1] = emitter;
    dummy[2] = g_emitterVTable;
    if (emitter->vtable == dummy[2]) {
        EmitterChild *child = emitter->child;
        if (child != NULL) {
            emitter->child = NULL;
            child->owner = 0;
        }
    }
    Thing_Release(dummy[0]);
}

u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
/* Returns nonzero if the emitter is within `range` of any active camera (always true when `range` is 0); refreshes the cached squared distance when dirty flag 0x10 is set. */
s32 Emitter_InCameraRange(u8 *self, f32 range) {
    Emitter *emitter = (Emitter *)self;
    f32 cameraPositions[5][4] __attribute__((aligned(16)));
    u32 numCameras;
    u32 i;
    f32 distSq;

    if (0.0f == range) {
        return 1;
    }
    if (emitter->flags & 0x10) {
        numCameras = Gfx_GetCameraPositions(cameraPositions);
        emitter->minCameraDistSq = PSVECSquareDistance((f32 *)&emitter->position, cameraPositions[0]);
        if (numCameras > 1) {
            for (i = 0; i < 5; i++) {
                if (g_CurrentViews & (1 << i)) {
                    distSq = PSVECSquareDistance((f32 *)&emitter->position, cameraPositions[i]);
                    if (distSq < emitter->minCameraDistSq) {
                        emitter->minCameraDistSq = distSq;
                    }
                }
            }
        }
        emitter->flags &= ~0x10;
    }
    return range * range > emitter->minCameraDistSq;
}


#define FX_POINT_FLAG_02000000 0x02000000 /* in the emitter thing's flags */

/* Sets, clears or toggles the flag on every FX point's object, and stores the mode on each point.
 * mode: 0 = set flag, 1 = clear flag, 2 = toggle flag. */
s32 ActionFXPointChangeMode(s32 *argsArg) {
    FXPointAction *args = (FXPointAction *)argsArg;
    u32 flags;
    s32 mode;
    FXPointPlacement *point;
    PhysicalObject *obj;
    u32 count = args->count;
    u32 i = 0;
    mode = args->mode;
    for (; i < count; i++) {
        point = args->points[i];
        obj = point->thing;
        switch (mode) {
        case 0:
            if (obj) obj->flags |= FX_POINT_FLAG_02000000;
            break;
        case 1:
            if (obj) obj->flags &= ~FX_POINT_FLAG_02000000;
            break;
        case 2:
            flags = obj->flags;
            if (flags & FX_POINT_FLAG_02000000) {
                if (obj) obj->flags = flags & ~FX_POINT_FLAG_02000000;
            } else if (obj) obj->flags = flags | FX_POINT_FLAG_02000000;
            break;
        }
        point->mode = mode;
    }
    return 1;
}

/* Returns 1 if the emitter's value at offset 0xB0 lies in [rangeStart, rangeEnd), else 0. */
s32 Emitter_Invalidate(u32 *self, u32 rangeStart, u32 rangeEnd) {
    u32 value = self[0xB0 / 4];
    if (value >= rangeStart && value < rangeEnd) {
        return 1;
    }
    return 0;
}

void Thing_PreMove();
void Thing_Draw();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransformQuaternionOnly();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* Emitter method table (Thing vtable layout). */
void *g_emitterVTable[18] = {
    Emitter_Init, Emitter_Release, Thing_PreMove, Emitter_Move, Thing_Draw, Thing_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransformQuaternionOnly, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
