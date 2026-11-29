/* Event sequences: things that play a scripted sequence of events (spawns, sounds,
   flashes, lights, force feedback), plus the blast action. */

#include "common.h"
#include "thing_params.h"
#include "physical_object.h"
#include "player.h"
#include "projectile.h"

typedef struct EventSeqEntry { u32 type; u32 value; u8 *data; } EventSeqEntry;
typedef struct EventSeqList { u32 count; EventSeqEntry *entries; } EventSeqList;
/* A destructible's spawn params: the PhysicalObjectParams layout (type = ThingModel, kind at 0x50). */
typedef struct EventSeqThing3 { f32 position[4], velocity[4], zero[4], rotation[4]; u8 *type; u32 owner; f32 drawDistance; u32 unk4c, kind, trackSpeed, pad58, track; } EventSeqThing3;
s32 ParticleManager_CanCreatureParticle(void *);
u32 EventSeq_InCameraRange(EventSeq *, f32);
void CreateParticle(void *, void *, void *, void *, u8 *, f32, f32);
extern s32 g_pInterfaceToEnd;
extern u8 g_thingManager[];
s32 Thing_Init();
f32 MagnitudeVector();
extern f32 RandomDirVar(f32, f32);
void XformVecOrientation(void *, void *, void *);
struct SpawnDesc;
void EventSeq_Advanced_GetOffset(struct SpawnDesc *desc, u32 unused, f32 *out);
u32 GameSettings_GetNumOfPlayers(void);
typedef struct DropShipVector { f32 x,y,z,w; } DropShipVector;
void RandomNumberGenerator_GetRandomVector(void *);
void SubMatrixToQuaternion(void *, void *);
void SetOrientation(f32 *, f32, f32, f32);
void CarA_StuntImpulse(void *, void *, void *);
void *ThingManager_DARYL_CreateSlave();
s32 RandomAdd_s32(s32, s32);
void PSVECNormalize(f32 *, f32 *);
void PSVECAdd(void *, void *, void *);
extern f32 RandomAdd(f32, f32);
f32 PSVECSquareDistance(f32 *a, f32 *b);
void MultiplyMatrix(void *, void *, void *);
extern f32 g_fDeltaTimeMS;
typedef struct Vec4Local {
    f32 x, y, z, w;
} Vec4Local;
extern u8 g_carAVTable[];
extern u8 g_zeroVector[32];
typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;
extern u8 g_interface[];
void QuaternionToSubMatrix(void *, void *);
u32 Grid_GetObjects(void *, void *, s32, void *, s32);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
void *ThingManager_DARYL_CreateThing(s32, void *);
extern u8 g_TargetArrow[];
u32 GameSettings_GetCodeVariable(s32, s32);
extern u8 g_CurrentViews;
void ThingManagerList_Append(void **, void *);
void MotionState_ReleaseSlavesByType(void *owner, u8 slaveType);
s32 SoundManager_CreateSource(s32 keyed);
void SoundSource_Play(s32 sourceIndex);
s32 SoundAudioSample_Play(s32 sample);
void SoundAudioSample_Set(void *self, s32 mode, s32 value);
s8 RayHitsTerrain(void *start, void *end, f32 *t, s32 hitInfo);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

extern f32 k_FloatZero;
/* What a blast does (Blast.def). */
typedef struct BlastDef {
    u8 flags;                   /* 0x00: BLAST_HITS_*: which grid layers it reaches */
    u8 terrainBlocks;           /* 0x01: no effect on things behind terrain */
    u8 pad02;
    u8 effect;                  /* 0x03: BLAST_EFFECT_*: status effect on cars it hits */
    u8 pad04[8];
    s32 damage;                 /* 0x0C */
    f32 force;                  /* 0x10: at the inner radius, falling off to 0 at the outer one */
    u8 pad14[4];
    u32 spawnItem;              /* 0x18: effect thing spawned at each victim, 0 = none */
} BlastDef;

/* BlastDef.flags -> Grid_GetObjects query flags */
#define BLAST_HITS_QUERY4   0x01    /* query flag 4 */
#define BLAST_HITS_QUERY1   0x02    /* query flag 1 */
#define BLAST_HITS_QUERY2   0x04    /* query flag 2; also needed to hit THING_SHAPE_RAY things */

/* BlastDef.effect: each stops one of the car's slave weapon groups */
#define BLAST_EFFECT_SLAM    2      /* group 0, and the car is pushed down */
#define BLAST_EFFECT_GROUP1  3
#define BLAST_EFFECT_GROUP2  4
#define BLAST_EFFECT_REPAIR  5      /* group 4; full health, knocked-off parts come back */
#define BLAST_EFFECT_GROUP3  6

/* Blast.team: who a blast hurts, relative to its owner's player */
#define BLAST_TEAM_OTHERS    0      /* not the owner's player */
#define BLAST_TEAM_OWN_ONLY  2      /* only the owner's player */

/* An event sequence entry that blasts (and shakes, see ForceFeedback_Play). */
typedef struct Blast {
    u8 blast;                   /* 0x00: pushes and damages things (Blast_Action) */
    u8 flash;                   /* 0x01: flashes the screens of things near it (FlashHolder_Add) */
    u8 rumble[3];               /* 0x02: force feedback, see ForceFeedback_Play */
    u8 team;                    /* 0x05: BLAST_TEAM_*: who it hurts and flashes */
    u8 pad06[0x16];
    BlastDef *def;              /* 0x1C */
    u8 pad20[0x10];
    f32 *radii;                 /* 0x30: [0] inner (full force), [1] outer */
} Blast;

#define BLAST_MAX_HITS       0x100
#define BLAST_SLAM_TIMER     9000   /* PlayerCar.slaveWeaponTimers[0] after a slam */
#define BLAST_GROUP1_TIMER   5000
#define CAR_MOTION_SLAVE_GIB 2      /* MotionState_ReleaseSlavesByType: the knocked-off parts */
#define THING_FLAG_UNBLASTABLE 0x1000002 /* THING_FLAG_NO_COLLIDE and 0x1000000 */

void CarA_SlaveWeaponStop(u8 *car, s32 n);
/* Applies an explosion at `center`: finds objects within the blast radius, filters them by team/flags,
   applies per-type status effects, then calls each victim's damage handler with distance-scaled force. */
void Blast_Action(Blast *blast, u8 *center, PhysicalObject *owner) {
    struct { u32 pad; PhysicalObject *obj; } found[BLAST_MAX_HITS];
    struct { DropShipVector pos; DropShipVector dir; PhysicalObject *obj; PhysicalObject *owner; u32 zero; u8 pad[0x24]; } hit;
    struct { Vec4Words a, b, c, z; u32 item, col; f32 scaleX, scaleY; } spawn __attribute__((aligned(16)));
    DropShipVector boundsMin __attribute__((aligned(16)));
    DropShipVector boundsMax __attribute__((aligned(16)));
    DropShipVector dir __attribute__((aligned(16)));
    f32 t;
    f32 outerRadius;
    f32 innerRadius;
    f32 falloffSpan;
    f32 innerRadiusSq;
    f32 outerRadiusSq;
    f32 force;
    f32 distSq;
    f32 falloff;
    f32 mag;
    BlastDef *def;
    s32 damage;
    u32 i;
    u32 count;
    PhysicalObject *obj;
    s32 queryFlags;
    s8 skip;
    s16 type;
    f32 *radii;

    queryFlags = 0;
    boundsMin = *(DropShipVector *)center;
    boundsMax = boundsMin;
    radii = blast->radii;
    def = blast->def;
    outerRadius = radii[1];
    innerRadius = radii[0];
    force = def->force;
    damage = def->damage;
    boundsMin.x -= outerRadius;
    boundsMin.y -= outerRadius;
    boundsMin.z -= outerRadius;
    boundsMax.x += outerRadius;
    boundsMax.y += outerRadius;
    boundsMax.z += outerRadius;
    innerRadiusSq = innerRadius * innerRadius;
    outerRadiusSq = outerRadius * outerRadius;
    if (def->flags & BLAST_HITS_QUERY4) {
        queryFlags |= 4;
    }
    if (def->flags & BLAST_HITS_QUERY1) {
        queryFlags |= 1;
    }
    if (def->flags & BLAST_HITS_QUERY2) {
        queryFlags |= 2;
    }
    count = Grid_GetObjects(&boundsMin, &boundsMax, queryFlags, found, BLAST_MAX_HITS);
    falloffSpan = outerRadius - innerRadius;
    for (i = 0; i < count; i++) {
        obj = found[i].obj;
        skip = 0;
        if (owner != NULL && owner->player != NULL && obj->player == owner->player) {
            if (blast->team == BLAST_TEAM_OTHERS) {
                skip = 1;
            }
        } else if (blast->team == BLAST_TEAM_OWN_ONLY) {
            skip = 1;
        }
        if (skip) {
            continue;
        }
        if (obj->flags & THING_FLAG_DISABLED) {
            continue;
        }
        if ((obj->flags & THING_FLAG_FROZEN) && damage == 0) {
            continue;
        }
        if (obj->flags & THING_FLAG_UNBLASTABLE) {
            continue;
        }
        type = obj->shapeType;
        if (type == THING_SHAPE_POINT) {
            continue;
        }
        if (type == THING_SHAPE_RAY && !(blast->def->flags & BLAST_HITS_QUERY2)) {
            continue;
        }
        distSq = PSVECSquareDistance((f32 *)center, obj->position);
        if (!(distSq < outerRadiusSq)) {
            continue;
        }
        t = 1.0f;
        falloff = t;
        dir.x = obj->position[0] - ((f32 *)center)[0];
        dir.y = obj->position[1] - ((f32 *)center)[1];
        dir.z = obj->position[2] - ((f32 *)center)[2];
        /* Blast blocked by terrain between center and object. */
        if (blast->def->terrainBlocks != 0) {
            if (RayHitsTerrain(center, obj->position, &t, 0)) {
                continue;
            }
        }
        if (distSq > innerRadiusSq) {
            falloff = (outerRadius - Sqrt(distSq)) / falloffSpan;
        }
        def = blast->def;
        if (def != NULL) {
            /* Per-blast-type status effect on cars. */
            switch (def->effect) {
            case BLAST_EFFECT_SLAM:
                if ((u8 *)obj->vtable == g_carAVTable) {
                    f32 impulse[4] __attribute__((aligned(16))) = {0.0f, -9.0f, 0.0f, 0.0f};
                    CarA_SlaveWeaponStop((u8 *)obj, 0);
                    ((PlayerCar *)obj)->slaveWeaponTimers[0] = BLAST_SLAM_TIMER;
                    CarA_StuntImpulse(obj, g_zeroVector, impulse);
                }
                break;
            case BLAST_EFFECT_GROUP1:
                if ((u8 *)obj->vtable == g_carAVTable) {
                    CarA_SlaveWeaponStop((u8 *)obj, 1);
                    ((PlayerCar *)obj)->slaveWeaponTimers[1] = BLAST_GROUP1_TIMER;
                }
                break;
            case BLAST_EFFECT_GROUP2:
                if ((u8 *)obj->vtable == g_carAVTable) {
                    CarA_SlaveWeaponStop((u8 *)obj, 2);
                    ((PlayerCar *)obj)->slaveWeaponTimers[2] = 0;
                }
                break;
            case BLAST_EFFECT_REPAIR:
                if ((u8 *)obj->vtable == g_carAVTable) {
                    ((PlayerCar *)obj)->health = ((PlayerCar *)obj)->config->stats->maxHealth;
                    ((PlayerCar *)obj)->gibMask = 0;
                    MotionState_ReleaseSlavesByType(((PlayerCar *)obj)->motion, CAR_MOTION_SLAVE_GIB);
                    CarA_SlaveWeaponStop((u8 *)obj, 4);
                    ((PlayerCar *)obj)->slaveWeaponTimers[4] = 0;
                }
                break;
            case BLAST_EFFECT_GROUP3:
                if ((u8 *)obj->vtable == g_carAVTable) {
                    CarA_SlaveWeaponStop((u8 *)obj, 3);
                    ((PlayerCar *)obj)->slaveWeaponTimers[3] = 0;
                }
                break;
            }
            /* Optionally spawn an effect item at the victim. */
            if (blast->def->spawnItem != 0) {
                spawn.item = blast->def->spawnItem;
                spawn.a = *(Vec4Words *)obj->position;
                spawn.c = *(Vec4Words *)obj->velocity;
                spawn.b = *(Vec4Words *)obj->quaternion;
                spawn.col = 0;
                spawn.scaleX = k_FloatZero;
                spawn.scaleY = k_FloatZero;
                spawn.z = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, &spawn);
            }
        }
        force *= falloff;
        if (((f32 (*)(PhysicalObject *))obj->vtable[THING_VT_GET_MASS])(obj) > 0.01f) {
            force = force / ((f32 (*)(PhysicalObject *))obj->vtable[THING_VT_GET_MASS])(obj);
        } else {
            force *= 2000.0f;
        }
        if (k_FloatZero == dir.x && k_FloatZero == dir.y && k_FloatZero == dir.z) {
            dir.y = 1.0f;
        } else {
            mag = PSVECSquareMag(&dir.x);
            if (mag != k_FloatZero) {
                PSVECNormalize(&dir.x, &dir.x);
            }
        }
        if (force > 6.0e2f) {
            force = 6.0e2f;
        }
        hit.dir = dir;
        hit.pos = *(DropShipVector *)center;
        if ((u8 *)obj->vtable == g_carAVTable) {
            hit.pos.x = ((f32 *)center)[0] - 4.0f * ((PlayerCar *)obj)->forward[0];
            hit.pos.y = ((f32 *)center)[1] - 4.0f * ((PlayerCar *)obj)->forward[1];
            hit.pos.z = ((f32 *)center)[2] - 4.0f * ((PlayerCar *)obj)->forward[2];
            hit.pos.x = 2.0f * ((PlayerCar *)obj)->up[0] + ((f32 *)center)[0];
            hit.pos.y = 2.0f * ((PlayerCar *)obj)->up[1] + ((f32 *)center)[1];
            hit.pos.z = 2.0f * ((PlayerCar *)obj)->up[2] + ((f32 *)center)[2];
        }
        hit.obj = obj;
        hit.owner = owner;
        hit.zero = 0;
        force *= ((f32 (*)(PhysicalObject *))obj->vtable[THING_VT_GET_MASS])(obj);
        ((void (*)(PhysicalObject *, void *, s32, f32))obj->vtable[THING_VT_DYNAMIC_COLLIDE_IMPACT])(obj, &hit, damage, force);
    }
}

/* Initializes an event sequence thing from its creation parameters. */
s32 EventSeq_Init(void *selfArg, void *srcArg) {
    EventSeq *self = selfArg;
    EventSeqParams *src = srcArg;
    Thing_Init(self);
    *(Vec4Words *)self->velocity = *(Vec4Words *)src->velocity;
    *(Vec4Words *)self->quaternion = *(Vec4Words *)src->rotation;
    self->player = (struct Player *)src->owner;
    *(Vec4Words *)self->spawnVector = *(Vec4Words *)src->zero;
    self->timeScale = src->timeScale;
    QuaternionToSubMatrix(self->quaternion, self->orientation);
    *(Vec4Words *)self->position = *(Vec4Words *)src->position;
    self->list = (struct EventSeqList *)src->type;
    self->loopCount = 0;
    self->delay = 0;
    self->index = 0;
    self->jumpState = EVENT_SEQ_NEXT;
    self->shapeType = THING_SHAPE_POINT;
    *(Vec4Words *)self->quaternion = *(Vec4Words *)src->rotation;
    self->flags |= THING_FLAG_NO_PRE_MOVE | THING_FLAG_RELEASED | THING_FLAG_NO_COLLIDE;
    return 1;
}

void Thing_Release();
/* Releases the event sequence's underlying Thing (forwards the object to Thing_Release). */
void EventSeq_Release(void *self) {
    Thing_Release(self);
}

/* Where around an event sequence a spawned thing starts (SpawnDesc.offset). */
typedef struct SpawnBox {
    f32 x[2], y[2], z[2];       /* each a RandomAdd range (base, spread) */
} SpawnBox;

/* SpawnRadial.kind */
enum SpawnRadialKind {
    SPAWN_RADIAL_ELLIPSOID = 0, /* a random direction, scaled per axis (SpawnEllipsoid) */
    SPAWN_RADIAL_HALF = 1,      /* a random direction in one half space (SpawnHalf) */
    SPAWN_RADIAL_RING = 2       /* a point on a ring around an axis (SpawnRing) */
};

typedef struct SpawnRadial {
    f32 radius[2];              /* 0x00: RandomAdd range */
    u8 pad08;
    u8 kind;                    /* 0x09: enum SpawnRadialKind */
    u8 pad0A[2];
    void *shape;                /* 0x0C */
} SpawnRadial;

typedef struct SpawnEllipsoid {
    f32 scale[3];               /* per axis */
} SpawnEllipsoid;

/* SpawnHalf.side: the half space kept (a direction outside it is flipped) */
enum SpawnHalfSide {
    SPAWN_HALF_POS_Z = 0, SPAWN_HALF_NEG_Z = 1,
    SPAWN_HALF_POS_Y = 2, SPAWN_HALF_NEG_Y = 3,
    SPAWN_HALF_POS_X = 4, SPAWN_HALF_NEG_X = 5
};

typedef struct SpawnHalf {
    f32 scale;                  /* 0x00: along the side's axis */
    u8 pad04[0xC];
    u8 side;                    /* 0x10: enum SpawnHalfSide */
} SpawnHalf;

typedef struct SpawnRing {
    f32 axisPos[2];             /* 0x00: RandomAdd range along the axis */
    f32 taper;                  /* 0x08: radius falloff along the axis (if tapered) */
    f32 turns;                  /* 0x0C: turns of the spiral over the axis range */
    u8 axis;                    /* 0x10: 0 = x, 1 = y, 2 = z */
    u8 tapered;                 /* 0x11 */
    u8 spiral;                  /* 0x12: angle from the axis position, not random */
} SpawnRing;

/* SpawnDesc.offsetKind */
#define SPAWN_OFFSET_BOX     1  /* SpawnBox */
#define SPAWN_OFFSET_RADIAL  2  /* SpawnRadial */

/* SpawnDesc.mode: the start direction (GetSpawnState / GetSpawnInitData) */
enum SpawnMode {
    SPAWN_MODE_FORWARD = 0,     /* along the emitter's z axis */
    SPAWN_MODE_RANDOM = 1,      /* a random direction */
    SPAWN_MODE_CONE = 2,        /* turned by random angles (SpawnCone) */
    SPAWN_MODE_OUTWARD = 3,     /* away from the emitter, along the offset */
    SPAWN_MODE_HALF = 4         /* a random direction in one half space (SpawnHalf) */
};

/* Random rotation ranges (SPAWN_MODE_CONE), each RandomDirVar (base, spread) in degrees. */
typedef struct SpawnCone {
    f32 pitch[2];               /* 0x00 (negated) */
    f32 yaw[2];                 /* 0x08 */
    f32 roll[2];                /* 0x10 */
} SpawnCone;

/* Spawn descriptor of an advanced event-sequence emitter (an entry's data). */
typedef struct SpawnDesc {
    s32 count[2];       /* 0x00: RandomAdd_s32 range of things spawned */
    f32 speedMin;       /* 0x08 */
    f32 speedMax;       /* 0x0C */
    f32 spinMin;        /* 0x10 */
    f32 spinMax;        /* 0x14 */
    f32 extra[2];       /* 0x18: RandomAdd range: projectiles' vertical speed, particles' extra gravity, debris lifetime */
    u8 inheritVelocity; /* 0x20 */
    u8 offsetKind;      /* 0x21: SPAWN_OFFSET_*, else no offset */
    u8 mode;            /* 0x22: enum SpawnMode */
    u8 pad_23;
    f32 inheritScale;   /* 0x24 */
    void *offset;       /* 0x28: SpawnBox or SpawnRadial */
    union {
        u8 *shape;      /* 0x2C */
        SpawnCone *cone;
        SpawnHalf *half;
    };
} SpawnDesc;

/* Where an effect entry (light, sound, blast, flash, ...) happens: at the sequence, plus a
   random offset in its axes. */
typedef struct EffectPlacement {
    u8 pad00[0x18];
    u8 initMatrix;      /* 0x18: 1 = the matrix starts as the identity (and sounds get no velocity) */
    u8 hasOffset;       /* 0x19 */
    u8 pad1A[2];
    SpawnBox *offset;   /* 0x1C */
} EffectPlacement;

/* The particle type of a particle entry (only what the sequence reads). */
typedef struct ParticleType {
    u8 advanced;        /* 0x00: 0 = GetSpawnState, else GetSpawnInitData */
    u8 pad01[0xF];
    f32 cameraRange;    /* 0x10: not spawned farther than this from every camera (0 = any) */
} ParticleType;

/* EventSound.mode */
#define EVENT_SOUND_SOURCE  0   /* a positioned sound source with its own distances */
#define EVENT_SOUND_SAMPLE  1   /* a plain sample */

/* The sound of a sound entry. */
typedef struct EventSound {
    u8 mode;            /* 0x00: EVENT_SOUND_* */
    u8 pad01[7];
    f32 volume;         /* 0x08 */
    f32 pitch[2];       /* 0x0C: RandomAdd range */
    u32 soundId;        /* 0x14 */
    f32 *distances;     /* 0x18: [0] min, [1] max (EVENT_SOUND_SOURCE) */
} EventSound;

/* A piece of a debris burst: one debris thing, flying out along its direction. */
typedef struct DebrisPiece {
    f32 direction[4];   /* 0x00: also its start offset; 0 = straight up */
    f32 size;           /* 0x10 */
    f32 spin[2];        /* 0x14: RandomAdd range, degrees */
    u32 debrisType;     /* 0x1C: 0 = none */
    u8 *emitter;        /* 0x20: emitter attached to it, NULL for none */
    u8 pad24[0xC];
} DebrisPiece;          /* 0x30 */

typedef struct DebrisBurst {
    s32 seed[2];        /* 0x00: RandomAdd_s32 range; below half of seed[0] is a small piece */
    u32 pieceCount;     /* 0x08 */
    DebrisPiece *pieces; /* 0x0C */
} DebrisBurst;

void SinCos(f32, f32 *, f32 *);
extern f32 k_FloatZero;
extern f32 k_FloatNegOne;
/* Computes a particle spawn offset vector (out[0..2]) from an advanced event
 * sequence's emitter shape: 1 = random box, 2 = random vector/scaled/ring. */
void EventSeq_Advanced_GetOffset(SpawnDesc *desc, u32 unused, f32 *out) {
    f32 *scaleTmp;
    f32 sinAngle;
    f32 cosAngle;
    f32 *params;
    f32 radius;
    f32 axisPos;
    f32 falloff;
    f32 angle;

    switch (desc->offsetKind) {
    case SPAWN_OFFSET_BOX:
        params = desc->offset;
        out[0] = RandomAdd(((SpawnBox *)params)->x[0], ((SpawnBox *)params)->x[1]);
        out[1] = RandomAdd(((SpawnBox *)params)->y[0], ((SpawnBox *)params)->y[1]);
        out[2] = RandomAdd(((SpawnBox *)params)->z[0], ((SpawnBox *)params)->z[1]);
        break;
    case SPAWN_OFFSET_RADIAL:
        params = desc->offset;
        radius = RandomAdd(((SpawnRadial *)params)->radius[0], ((SpawnRadial *)params)->radius[1]);
        switch (((SpawnRadial *)params)->kind) {
        case SPAWN_RADIAL_ELLIPSOID:
            params = ((SpawnRadial *)params)->shape;
            RandomNumberGenerator_GetRandomVector(out);
            out[0] = out[0] * (radius * ((SpawnEllipsoid *)params)->scale[0]);
            out[1] = out[1] * (radius * ((SpawnEllipsoid *)params)->scale[1]);
            out[2] = out[2] * (radius * ((SpawnEllipsoid *)params)->scale[2]);
            break;
        case SPAWN_RADIAL_HALF: {
            f32 scale[4] __attribute__((aligned(16))) = {1.0f, 1.0f, 1.0f, 0.0f};
            params = ((SpawnRadial *)params)->shape;
            scaleTmp = scale;
            RandomNumberGenerator_GetRandomVector(out);
            switch (((SpawnHalf *)params)->side) {
            case SPAWN_HALF_POS_X:
                if (out[0] < k_FloatZero) {
                    out[0] = out[0] * k_FloatNegOne;
                }
                scaleTmp[0] = params[0];
                break;
            case SPAWN_HALF_NEG_X:
                if (out[0] > k_FloatZero) {
                    out[0] = out[0] * k_FloatNegOne;
                }
                scaleTmp[0] = params[0];
                break;
            case SPAWN_HALF_POS_Y:
                if (out[1] < k_FloatZero) {
                    out[1] = out[1] * k_FloatNegOne;
                }
                scaleTmp[1] = params[0];
                break;
            case SPAWN_HALF_NEG_Y:
                if (out[1] > k_FloatZero) {
                    out[1] = out[1] * k_FloatNegOne;
                }
                scaleTmp[1] = params[0];
                break;
            case SPAWN_HALF_POS_Z:
                if (out[2] < k_FloatZero) {
                    out[2] = out[2] * k_FloatNegOne;
                }
                scaleTmp[2] = params[0];
                break;
            case SPAWN_HALF_NEG_Z:
                if (out[2] > k_FloatZero) {
                    out[2] = out[2] * k_FloatNegOne;
                }
                scaleTmp[2] = params[0];
                break;
            }
            out[0] = out[0] * (radius * scaleTmp[0]);
            out[1] = out[1] * (radius * scaleTmp[1]);
            out[2] = out[2] * (radius * scaleTmp[2]);
            break;
        }
        case SPAWN_RADIAL_RING:
            params = ((SpawnRadial *)params)->shape;
            axisPos = RandomAdd(((SpawnRing *)params)->axisPos[0], ((SpawnRing *)params)->axisPos[1]);
            falloff = 1.0f;
            if (((SpawnRing *)params)->axisPos[1] != k_FloatZero) {
                if (((SpawnRing *)params)->tapered != 0 && ((SpawnRing *)params)->taper != k_FloatZero) {
                    falloff -= (axisPos - ((SpawnRing *)params)->axisPos[0]) / (((SpawnRing *)params)->axisPos[1] * ((SpawnRing *)params)->taper);
                    radius *= falloff;
                } else {
                    falloff = 1.0f - (axisPos - ((SpawnRing *)params)->axisPos[0]) / ((SpawnRing *)params)->axisPos[1];
                }
            }
            if (((SpawnRing *)params)->spiral != 0) {
                if (((SpawnRing *)params)->tapered != 0) {
                    angle = falloff * (360.0f * ((SpawnRing *)params)->turns * ((SpawnRing *)params)->taper);
                } else {
                    angle = falloff * (360.0f * ((SpawnRing *)params)->turns);
                }
            } else {
                angle = RandomAdd(0.0f, 360.0f);
            }
            SinCos(angle, &sinAngle, &cosAngle);
            switch (((SpawnRing *)params)->axis) {
            case 0:
                out[0] = axisPos;
                out[1] = radius * cosAngle;
                out[2] = radius * sinAngle;
                break;
            case 1:
                out[0] = radius * cosAngle;
                out[1] = axisPos;
                out[2] = radius * sinAngle;
                break;
            case 2:
                out[0] = radius * cosAngle;
                out[1] = radius * sinAngle;
                out[2] = axisPos;
                break;
            }
            break;
        }
        break;
    default:
        out[3] = out[0] = out[1] = out[2] = k_FloatZero;
        break;
    }
}

extern f32 k_FloatZero, k_FloatThousandth;
void RandomNumberGenerator_GetRandomSubMatrix(void *);
/* Computes the initial state of a spawned object: position (outPos), velocity (outVel),
   optional orientation quaternion (outOrient) and spin (outSpin), from the spawn
   descriptor (desc) and the spawning object's transform (src). desc->mode selects the mode. */
void EventSeq_Advanced_GetInitData(u8 *descRaw, u8 *srcRaw, f32 *outVel, f32 *outPos, f32 *outOrient, f32 *outSpin)
{
    struct M44 { f32 m[4][4]; } __attribute__((aligned(16)));
    SpawnDesc *desc = (SpawnDesc *)descRaw;
    EventSeq *src = (EventSeq *)srcRaw;
    u8 *p;
    f32 sub2[4][4] __attribute__((aligned(16)));
    f32 mR[4][4] __attribute__((aligned(16)));
    f32 mE[4][4] __attribute__((aligned(16)));
    struct M44 mc;
    f32 sub[4][4] __attribute__((aligned(16)));
    Vec4Local v50 __attribute__((aligned(16)));
    Vec4Local v40 __attribute__((aligned(16)));
    Vec4Local v30 __attribute__((aligned(16)));
    Vec4Local off __attribute__((aligned(16)));
    Vec4Local dir __attribute__((aligned(16)));
    f32 f31;
    f32 f30;
    f32 f29;
    f32 mag;
    f32 spd;

    EventSeq_Advanced_GetOffset(desc, (u32)src->orientation, &off.x);
    switch (desc->mode) {
    case 0:
        XformVecOrientation(src->orientation, &off, &v50);
        PSVECAdd(src->position, &v50, outPos);
        v40.x = k_FloatZero;
        v40.y = k_FloatZero;
        v40.z = RandomAdd(desc->speedMin, desc->speedMax);
        v30.x = k_FloatZero;
        v30.y = k_FloatZero;
        v30.z = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        XformVecOrientation(src->orientation, &v40, outVel);
        XformVecOrientation(src->orientation, &v30, outSpin);
        if (outOrient != NULL) {
            *(Vec4Local *)outOrient = *(Vec4Local *)src->quaternion;
        }
        break;
    case 1:
        f30 = RandomAdd(desc->speedMin, desc->speedMax);
        f31 = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        RandomNumberGenerator_GetRandomSubMatrix(sub2);
        v40.x = sub2[2][0] * f30;
        v40.y = sub2[2][1] * f30;
        v40.z = sub2[2][2] * f30;
        v30.x = sub2[2][0] * f31;
        v30.y = sub2[2][1] * f31;
        v30.z = sub2[2][2] * f31;
        off.x += sub2[2][0];
        off.y += sub2[2][1];
        off.z += sub2[2][2];
        if (outOrient != NULL) SubMatrixToQuaternion(sub2, outOrient);
        XformVecOrientation(src->orientation, &v40, outVel);
        XformVecOrientation(src->orientation, &v30, outSpin);
        XformVecOrientation(src->orientation, &off, &v50);
        PSVECAdd(src->position, &v50, outPos);
        break;
    case 2:
        p = desc->shape;
        f31 = RandomDirVar(((f32 *)p)[2], ((f32 *)p)[3]);
        f29 = -RandomDirVar(((f32 *)p)[0], ((f32 *)p)[1]);
        f30 = RandomDirVar(((f32 *)p)[4], ((f32 *)p)[5]);
        XformVecOrientation(src->orientation, &off, &v50);
        PSVECAdd(src->position, &v50, outPos);
        SetOrientation(&mE[0][0], 0.017453292f * f31, 0.017453292f * f29, 0.017453292f * f30);
        mE[3][0] = mE[3][1] = mE[3][2] = k_FloatZero;
        MultiplyMatrix(mE, src->orientation, mR);
        v40.x = k_FloatZero;
        v40.y = k_FloatZero;
        v40.z = RandomAdd(desc->speedMin, desc->speedMax);
        v30.x = k_FloatZero;
        v30.y = k_FloatZero;
        v30.z = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        if (outOrient != NULL) SubMatrixToQuaternion(mR, outOrient);
        XformVecOrientation(mR, &v40, outVel);
        XformVecOrientation(mR, &v30, outSpin);
        break;
    case 3:
        mc = *(struct M44 *)src->orientation;
        f30 = RandomAdd(desc->speedMin, desc->speedMax);
        spd = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        dir = off;
        XformVecOrientation(src->orientation, &off, &v50);
        PSVECAdd(src->position, &v50, outPos);
        if (dir.x == k_FloatZero && dir.y == k_FloatZero && dir.z == k_FloatZero) {
            dir.x = k_FloatZero;
            dir.y = k_FloatZero;
            dir.z = 1.0f;
        } else {
            mag = PSVECSquareMag(&dir.x);
            if (mag != k_FloatZero) PSVECNormalize(&dir.x, &dir.x);
        }
        v40.x = dir.x * f30;
        v40.y = dir.y * f30;
        v40.z = dir.z * f30;
        v30.x = dir.x * spd;
        v30.y = dir.y * spd;
        v30.z = dir.z * spd;
        if (outOrient != NULL) SubMatrixToQuaternion(&mc, outOrient);
        XformVecOrientation(src->orientation, &v40, outVel);
        XformVecOrientation(src->orientation, &v30, outSpin);
        break;
    case 4:
        f31 = RandomAdd(desc->speedMin, desc->speedMax);
        f30 = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        p = desc->shape;
        RandomNumberGenerator_GetRandomSubMatrix(sub);
        switch (p[0x10]) {
        case 4:
            if (sub[2][0] < k_FloatZero) {
                sub[1][0] *= k_FloatNegOne; sub[1][1] *= k_FloatNegOne; sub[1][2] *= k_FloatNegOne;
                sub[2][0] *= k_FloatNegOne; sub[2][1] *= k_FloatNegOne; sub[2][2] *= k_FloatNegOne;
            }
            break;
        case 5:
            if (sub[2][0] > k_FloatZero) {
                sub[1][0] *= k_FloatNegOne; sub[1][1] *= k_FloatNegOne; sub[1][2] *= k_FloatNegOne;
                sub[2][0] *= k_FloatNegOne; sub[2][1] *= k_FloatNegOne; sub[2][2] *= k_FloatNegOne;
            }
            break;
        case 2:
            if (sub[2][1] < k_FloatZero) {
                sub[0][0] *= k_FloatNegOne; sub[0][1] *= k_FloatNegOne; sub[0][2] *= k_FloatNegOne;
                sub[2][0] *= k_FloatNegOne; sub[2][1] *= k_FloatNegOne; sub[2][2] *= k_FloatNegOne;
            }
            break;
        case 3:
            if (sub[2][1] > k_FloatZero) {
                sub[0][0] *= k_FloatNegOne; sub[0][1] *= k_FloatNegOne; sub[0][2] *= k_FloatNegOne;
                sub[2][0] *= k_FloatNegOne; sub[2][1] *= k_FloatNegOne; sub[2][2] *= k_FloatNegOne;
            }
            break;
        case 0:
            if (sub[2][2] < k_FloatZero) {
                sub[1][0] *= k_FloatNegOne; sub[1][1] *= k_FloatNegOne; sub[1][2] *= k_FloatNegOne;
                sub[2][0] *= k_FloatNegOne; sub[2][1] *= k_FloatNegOne; sub[2][2] *= k_FloatNegOne;
            }
            break;
        case 1:
            if (sub[2][2] > k_FloatZero) {
                sub[1][0] *= k_FloatNegOne; sub[1][1] *= k_FloatNegOne; sub[1][2] *= k_FloatNegOne;
                sub[2][0] *= k_FloatNegOne; sub[2][1] *= k_FloatNegOne; sub[2][2] *= k_FloatNegOne;
            }
            break;
        }
        v40.x = sub[2][0] * f31;
        v40.y = sub[2][1] * f31;
        v40.z = sub[2][2] * f31;
        v30.x = sub[2][0] * f30;
        v30.y = sub[2][1] * f30;
        v30.z = sub[2][2] * f30;
        off.x += sub[2][0];
        off.y += sub[2][1];
        off.z += sub[2][2];
        if (outOrient != NULL) SubMatrixToQuaternion(sub, outOrient);
        XformVecOrientation(src->orientation, &v40, outVel);
        XformVecOrientation(src->orientation, &v30, outSpin);
        XformVecOrientation(src->orientation, &off, &v50);
        PSVECAdd(src->position, &v50, outPos);
        break;
    }
    if (desc->inheritVelocity != 0) {
        outVel[0] += src->velocity[0] * desc->inheritScale;
        outVel[1] += src->velocity[1] * desc->inheritScale;
        outVel[2] += src->velocity[2] * desc->inheritScale;
    }
    outPos[3] = 1.0f;
}

/* Spawn description of an advanced event-sequence particle emitter. */
typedef struct EventSeqSpawnDesc {
    u8 pad0[8];
    f32 speedMin;
    f32 speedMax;
    f32 spinMin;
    f32 spinMax;
    u8 pad18[8];
    u8 addEmitterVelocity;
    u8 pad21;
    u8 mode;
    u8 pad23;
    f32 emitterVelocityScale;
    u8 pad28[4];
    struct EventSeqSpawnParams *params;
} EventSeqSpawnDesc;

/* Parameter block (cone ranges / half-space axis) pointed to by EventSeqSpawnDesc::params. */
typedef struct EventSeqSpawnParams {
    f32 yawMin;
    f32 yawMax;
    f32 pitchMin;
    f32 pitchMax;
    union {
        f32 rollMin;
        u8 axisMode; /* mode 4: 0/1 = +/-Z half-space, 2/3 = Y, 4/5 = X */
    };
    f32 rollMax;
} EventSeqSpawnParams;

/* The emitting object: velocity, 4x4 orientation, position, quaternion. */
typedef struct EventSeqEmitter {
    f32 velocity[3];
    u8 pad0C[4];
    f32 orientation[16];
    f32 position[4];
    f32 quaternion[4];
} EventSeqEmitter;

/* Computes the initial position (outPos), velocity (outVel), orientation quaternion (outQuat, optional)
 * and angular velocity (outAngVel) of a spawned event-sequence object, according to the spawn mode in desc[0x22]
 * (0 = along local Z, 1 = random direction, 2 = random rotated cone, 3 = along offset direction, 4 = random half-space). */
void EventSeq_Advanced_GetInitData_NonDirectional(SpawnDesc *desc, EventSeq *emitter, f32 *outVel, f32 *outPos, f32 *outQuat, f32 *outAngVel)
{
    typedef struct { f64 d[2]; } V16;
    typedef struct { f64 d[8]; } M64;
    f32 m1[4][4] __attribute__((aligned(16)));
    f32 m2[4][4];
    f32 rot[4][4];
    f32 m3[4][4];
    f32 m4[4][4];
    f32 v70[4];
    f32 v60[4];
    f32 v50[4];
    f32 off[4];
    f32 rv[4];
    f32 dir[4];
    f32 v10[4];
    f32 a, b, c, d;
    SpawnCone *q;

    EventSeq_Advanced_GetOffset(desc, (u32)emitter->orientation, off);
    switch (desc->mode) {
    case SPAWN_MODE_FORWARD:
        XformVecOrientation(emitter->orientation, off, v70);
        PSVECAdd(emitter->position, v70, outPos);
        v60[0] = k_FloatZero;
        v60[1] = k_FloatZero;
        v60[2] = RandomAdd(desc->speedMin, desc->speedMax);
        v50[0] = k_FloatZero;
        v50[1] = k_FloatZero;
        v50[2] = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        XformVecOrientation(emitter->orientation, v60, outVel);
        XformVecOrientation(emitter->orientation, v50, outAngVel);
        if (outQuat != NULL) {
            *(Vec4Words *)outQuat = *(Vec4Words *)emitter->quaternion;
        }
        break;
    case SPAWN_MODE_RANDOM:
        *(M64 *)m1 = *(M64 *)emitter->orientation;
        b = RandomAdd(desc->speedMin, desc->speedMax);
        a = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        RandomNumberGenerator_GetRandomVector(rv);
        XformVecOrientation(emitter->orientation, off, v70);
        PSVECAdd(emitter->position, v70, outPos);
        v60[0] = rv[0] * b;
        v60[1] = rv[1] * b;
        v60[2] = rv[2] * b;
        v50[0] = rv[0] * a;
        v50[1] = rv[1] * a;
        v50[2] = rv[2] * a;
        if (outQuat != NULL) {
            SubMatrixToQuaternion(m1, outQuat);
        }
        XformVecOrientation(emitter->orientation, v60, outVel);
        XformVecOrientation(emitter->orientation, v50, outAngVel);
        break;
    case SPAWN_MODE_CONE:
        q = desc->cone;
        a = RandomDirVar(q->yaw[0], q->yaw[1]);
        c = -RandomDirVar(q->pitch[0], q->pitch[1]);
        b = RandomDirVar(q->roll[0], q->roll[1]);
        XformVecOrientation(emitter->orientation, off, v70);
        PSVECAdd(emitter->position, v70, outPos);
        SetOrientation(&rot[0][0], 0.017453292f * a, 0.017453292f * c, 0.017453292f * b);
        rot[3][2] = k_FloatZero;
        rot[3][1] = k_FloatZero;
        rot[3][0] = k_FloatZero;
        MultiplyMatrix(rot, emitter->orientation, m2);
        v60[0] = k_FloatZero;
        v60[1] = k_FloatZero;
        v60[2] = RandomAdd(desc->speedMin, desc->speedMax);
        v50[0] = k_FloatZero;
        v50[1] = k_FloatZero;
        v50[2] = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        if (outQuat != NULL) {
            SubMatrixToQuaternion(m2, outQuat);
        }
        XformVecOrientation(m2, v60, outVel);
        XformVecOrientation(m2, v50, outAngVel);
        break;
    case SPAWN_MODE_OUTWARD:
        *(M64 *)m3 = *(M64 *)emitter->orientation;
        b = RandomAdd(desc->speedMin, desc->speedMax);
        d = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        *(V16 *)dir = *(V16 *)off;
        XformVecOrientation(emitter->orientation, off, v70);
        PSVECAdd(emitter->position, v70, outPos);
        if (dir[0] == k_FloatZero && dir[1] == k_FloatZero && dir[2] == k_FloatZero) {
            dir[0] = k_FloatZero;
            dir[1] = k_FloatZero;
            dir[2] = 1.0f;
        } else {
            c = PSVECSquareMag(dir);
            if (c != k_FloatZero) {
                PSVECNormalize(dir, dir);
            }
        }
        v60[0] = dir[0] * b;
        v60[1] = dir[1] * b;
        v60[2] = dir[2] * b;
        v50[0] = dir[0] * d;
        v50[1] = dir[1] * d;
        v50[2] = dir[2] * d;
        if (outQuat != NULL) {
            SubMatrixToQuaternion(m3, outQuat);
        }
        XformVecOrientation(emitter->orientation, v60, outVel);
        XformVecOrientation(emitter->orientation, v50, outAngVel);
        break;
    case SPAWN_MODE_HALF:
        *(M64 *)m4 = *(M64 *)emitter->orientation;
        a = RandomAdd(desc->speedMin, desc->speedMax);
        b = k_FloatThousandth * RandomAdd(desc->spinMin, desc->spinMax);
        RandomNumberGenerator_GetRandomVector(v10);
        switch (desc->half->side) {
        case SPAWN_HALF_POS_X:
            if (v10[0] < k_FloatZero) {
                v10[0] = v10[0] * k_FloatNegOne;
            }
            break;
        case SPAWN_HALF_NEG_X:
            if (v10[0] > k_FloatZero) {
                v10[0] = v10[0] * k_FloatNegOne;
            }
            break;
        case SPAWN_HALF_POS_Y:
            if (v10[1] < k_FloatZero) {
                v10[1] = v10[1] * k_FloatNegOne;
            }
            break;
        case SPAWN_HALF_NEG_Y:
            if (v10[1] > k_FloatZero) {
                v10[1] = v10[1] * k_FloatNegOne;
            }
            break;
        case SPAWN_HALF_POS_Z:
            if (v10[2] < k_FloatZero) {
                v10[2] = v10[2] * k_FloatNegOne;
            }
            break;
        case SPAWN_HALF_NEG_Z:
            if (v10[2] > k_FloatZero) {
                v10[2] = v10[2] * k_FloatNegOne;
            }
            break;
        }
        XformVecOrientation(emitter->orientation, off, v70);
        PSVECAdd(emitter->position, v70, outPos);
        v60[0] = v10[0] * a;
        v60[1] = v10[1] * a;
        v60[2] = v10[2] * a;
        v50[0] = v10[0] * b;
        v50[1] = v10[1] * b;
        v50[2] = v10[2] * b;
        if (outQuat != NULL) {
            SubMatrixToQuaternion(m4, outQuat);
        }
        XformVecOrientation(emitter->orientation, v60, outVel);
        XformVecOrientation(emitter->orientation, v50, outAngVel);
        break;
    }
    if (desc->inheritVelocity != 0) {
        outVel[0] = emitter->velocity[0] * desc->inheritScale + outVel[0];
        outVel[1] = emitter->velocity[1] * desc->inheritScale + outVel[1];
        outVel[2] = emitter->velocity[2] * desc->inheritScale + outVel[2];
    }
    outPos[3] = 1.0f;
}

static inline s32 EventSeq_ConsumeDelay(EventSeq *self, u32 *elapsed) {
    if (self->delay != 0) {
        if (*elapsed > self->delay) {
            *elapsed -= self->delay;
            self->delay = 0;
        } else {
            self->delay -= *elapsed;
            return 0;
        }
    }
    return 1;
}

s32 LightHolder_Add();
void SoundSource_Set(s32, s32, void *);
s32 FlashHolder_Add(void *, void *, s32, f32);
void ForceFeedback_Play();
s32 EventSeq_Move(EventSeq *thing)
{
  EventSeq *seq;
  u32 n;
  f32 scale;
  EventSeq *self = thing;
  u8 **pieces;
  EventSeqParams spawn;
  f32 *spawnRotation = spawn.rotation;
  ProjectileSpawnParams spawn0 __attribute__((aligned(16)));
  scale = 1.0f;
  if (k_FloatZero != self->timeScale)
  {
    scale = (self->timeScale * MagnitudeVector(self->velocity)) + 1.0f;
    n = (u32) (g_fDeltaTimeMS * scale);
  }
  else
  {
    n = (u32) g_fDeltaTimeMS;
  }
  if (self->list == 0)
  {
    return 0;
  }
  self->cameraDistanceDirty = 1;
  while (1)
  {
    EventSeqList *list;
    EventSeqEntry *entry;
    u32 index;
    if (self->delay != 0)
    {
      if (n > self->delay)
      {
        n -= self->delay;
        self->delay = 0;
      }
      else
      {
        self->delay -= n;
        return 1;
      }
    }
    list = self->list;
    index = self->index;
    if (index >= list->count)
    {
      Thing_Release(self);
      break;
    }
    entry = &list->entries[index];
    seq = self;
    switch (entry->type)
    {
      case 0:
      case 30:
        break;

      case 1:
      {
        u8 *particle = (u8 *) entry->value;
        u32 i;
        u8 *data;
        u32 count;
        if ((particle == 0) || (!ParticleManager_CanCreatureParticle(particle)))
        {
          break;
        }
        {
          f32 gravityScale;
          f32 millis;
          f32 accel[4] __attribute__((aligned(16)));
          f32 velocity[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
          f32 position[4] __attribute__((aligned(16)));
          f32 rotation[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 1.0f};
          data = seq->list->entries[seq->index].data;
          count = RandomAdd_s32(((SpawnDesc *) data)->count[0], ((SpawnDesc *) data)->count[1]);
          if ((EventSeq_InCameraRange(seq, ((ParticleType *) particle)->cameraRange) == 0) && (GameSettings_GetNumOfPlayers() != 1))
          {
            break;
          }
          QuaternionToSubMatrix(seq->quaternion, seq->orientation);
          if (count == 0)
          {
            count = 1;
          }
          millis = k_FloatThousandth;
          gravityScale = 9.6667e-7f;
          for (i = 0; i < count; ++i)
          {
            if (particle[0] == 0)
            {
              EventSeq_Advanced_GetInitData(data, (u8 *) seq, velocity, position, rotation, accel);
            }
            else
            {
              EventSeq_Advanced_GetInitData_NonDirectional((SpawnDesc *) data, seq, velocity, position, rotation, accel);
            }
            velocity[0] *= millis;
            velocity[1] *= millis;
            velocity[2] *= millis;
            accel[0] *= millis;
            accel[1] *= millis;
            accel[2] *= millis;
            accel[1] = (gravityScale * RandomAdd(((SpawnDesc *) data)->extra[0], ((SpawnDesc *) data)->extra[1])) + accel[1];
            CreateParticle(position, velocity, accel, rotation, particle, scale, k_FloatZero);
          }

        }
        break;
      }

      case 2:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        u32 i;
        u32 count;
        f32 accel[4] __attribute__((aligned(16)));
        if (type == 0)
        {
          break;
        }
        data = list->entries[index].data;
        count = RandomAdd_s32(((SpawnDesc *) data)->count[0], ((SpawnDesc *) data)->count[1]);
        spawn0.type = (ProjectileType *) type;
        spawn0.owner = seq->player;
        QuaternionToSubMatrix(seq->quaternion, seq->orientation);
        if (count == 0)
        {
          count = 1;
        }
        for (i = 0; i < count; ++i)
        {
          EventSeq_Advanced_GetInitData(data, (u8 *) seq, spawn0.velocity, spawn0.position, spawn0.quaternion, accel);
          spawn0.verticalSpeed = RandomAdd(((SpawnDesc *) data)->extra[0], ((SpawnDesc *) data)->extra[1]);
          ThingManager_DARYL_CreateThing(THING_KIND_PROJECTILE, &spawn0);
        }

        break;
      }

      case 3:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        u32 i;
        u32 count;
        f32 accel[4] __attribute__((aligned(16)));
        if (type == 0)
        {
          break;
        }
        data = list->entries[index].data;
        count = RandomAdd_s32(((SpawnDesc *) data)->count[0], ((SpawnDesc *) data)->count[1]);
        QuaternionToSubMatrix(seq->quaternion, seq->orientation);
        spawn.owner = (u32) seq->player;
        spawn.timeScale = k_FloatZero;
        spawn.unk4c = k_FloatZero;
        spawn.type = type;
        *((Vec4Words *) spawn.zero) = *((Vec4Words *) g_zeroVector);
        if (count == 0)
        {
          count = 1;
        }
        for (i = 0; i < count; ++i)
        {
          EventSeq_Advanced_GetInitData(data, (u8 *) seq, spawn.velocity, spawn.position, spawnRotation, accel);
          ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, &spawn);
        }

        break;
      }

      case 4:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        u32 i;
        u32 count;
        EmitterParams p;
        f32 accel[4] __attribute__((aligned(16)));
        if (type == 0)
        {
          break;
        }
        data = list->entries[index].data;
        count = RandomAdd_s32(((SpawnDesc *) data)->count[0], ((SpawnDesc *) data)->count[1]);
        QuaternionToSubMatrix(seq->quaternion, seq->orientation);
        if (count == 0)
        {
          count = 1;
        }
        for (i = 0; i < count; ++i)
        {
          p.type = type;
          p.range = 0.0f;
          EventSeq_Advanced_GetInitData(data, (u8 *) seq, p.velocity, p.position, p.rotation, accel);
          p.owner = (u32) seq->player;
          ThingManager_DARYL_CreateThing(THING_KIND_EMITTER, &p);
        }

        break;
      }

      case 6:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        if (type == 0)
        {
          break;
        }
        {
          f32 matrix[4][4] __attribute__((aligned(16)));
          f32 position[4] __attribute__((aligned(16)));
          f32 transformed[4] __attribute__((aligned(16)));
          f32 offset[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
          EventSeqThing3 p;
          data = list->entries[index].data;
          if (((EffectPlacement *) data)->initMatrix == 1)
          {
            *((Struct64 *) matrix) = g_identity;
            seq->quaternion[0] = 0.0f;
            seq->quaternion[1] = 0.0f;
            seq->quaternion[2] = 0.0f;
            seq->quaternion[3] = 1.0f;
          }
          else
          {
            QuaternionToSubMatrix(seq->quaternion, matrix);
          }
          *((Vec4Words *) position) = *((Vec4Words *) seq->position);
          if (((EffectPlacement *) data)->hasOffset != 0)
          {
            data = (u8 *) ((EffectPlacement *) data)->offset;
            offset[0] = RandomAdd(((SpawnBox *) data)->x[0], ((SpawnBox *) data)->x[1]);
            offset[1] = RandomAdd(((SpawnBox *) data)->y[0], ((SpawnBox *) data)->y[1]);
            offset[2] = RandomAdd(((SpawnBox *) data)->z[0], ((SpawnBox *) data)->z[1]);
          }
          XformVecOrientation(matrix, offset, transformed);
          PSVECAdd(position, transformed, position);
          p.type = type;
          p.kind = (p.unk4c = 0);
          *((Vec4Words *) p.position) = *((Vec4Words *) position);
          *((Vec4Words *) p.rotation) = *((Vec4Words *) seq->quaternion);
          *((Vec4Words *) p.zero) = *((Vec4Words *) g_zeroVector);
          *((Vec4Words *) p.velocity) = *((Vec4Words *) g_zeroVector);
          p.track = (p.pad58 = 0);
          if (type[6])
          {
            p.drawDistance = *((f32 *) (type + 8));
          }
          else
          {
            p.drawDistance = k_FloatZero;
          }
          ThingManager_DARYL_CreateThing(THING_KIND_DESTRUCTIBLE, &p);
        }
        break;
      }

      case 7:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        u32 i;
        u32 count;
        PhysicalObjectParams p;
        f32 accel[4] __attribute__((aligned(16)));
        if (type == 0)
        {
          break;
        }
        data = list->entries[index].data;
        count = RandomAdd_s32(((SpawnDesc *) data)->count[0], ((SpawnDesc *) data)->count[1]);
        QuaternionToSubMatrix(seq->quaternion, seq->orientation);
        p.unk4C = 0;
        p.kind = PLACED_KIND_PHYSICAL_OBJECT;
        *((Vec4Words *) p.angularVelocity) = *((Vec4Words *) seq->spawnVector);
        p.track = NULL;
        if (count == 0)
        {
          count = 1;
        }
        for (i = 0; i < count; ++i)
        {
          p.model = (ThingModel *) type;
          p.drawDistance = 0.0f;
          EventSeq_Advanced_GetInitData(data, (u8 *) seq, p.velocity, p.position, p.quaternion, accel);
          ThingManager_DARYL_CreateThing(THING_KIND_PHYSICAL_OBJECT, &p);
        }

        break;
      }

      case 29:
      {
        u8 *type = (u8 *) entry->value;
        u32 j;
        u32 i;
        u8 *data;
        u32 count;
        if (!type)
        {
          break;
        }
        data = list->entries[index].data;
        count = RandomAdd_s32(((SpawnDesc *) data)->count[0], ((SpawnDesc *) data)->count[1]);

        {
          f32 position[4] = {0.0f, 0.0f, 0.0f, 0.0f};
          f32 accel[4];
          f32 random[4] __attribute__((aligned(16)));
          struct EvAnon1
          {
            f32 position[4] __attribute__((aligned(16)));
            f32 rotation[4] __attribute__((aligned(16)));
            f32 random[4] __attribute__((aligned(16)));
            f32 velocity[4];
            f32 time;
            u32 type;
            s32 seed;
            f32 size;
            u32 large;
          } p;
          QuaternionToSubMatrix(seq->quaternion, seq->orientation);
          if (!count)
          {
            count = 1;
          }
          for (i = 0; i < count; ++i)
          {
            EventSeq_Advanced_GetInitData(data, (u8 *) seq, p.velocity, position, p.rotation, accel);
            for (j = 0; j < ((DebrisBurst *) type)->pieceCount; ++j)
            {
              f32 mag = PSVECSquareMag(((DebrisPiece *) (((u8 *) ((DebrisBurst *) type)->pieces) + (j * sizeof(DebrisPiece))))->direction);
              f32 speed;
              if (mag <= 0.0001f)
              {
                mag = 1.0f;
                p.velocity[0] = k_FloatZero;
                p.velocity[1] = 1.0f;
                p.velocity[2] = k_FloatZero;
              }
              else
              {
                XformVecOrientation(seq->orientation, ((u8 *) ((DebrisBurst *) type)->pieces) + (j * sizeof(DebrisPiece)), p.velocity);
              }
              speed = RandomAdd(((SpawnDesc *) data)->speedMin, ((SpawnDesc *) data)->speedMax) / mag;
              p.velocity[0] *= speed;
              p.velocity[1] *= speed;
              p.velocity[2] *= speed;
              pieces = (u8 **) (&((DebrisBurst *) type)->pieces);
              RandomNumberGenerator_GetRandomVector(random);
              p.type = ((DebrisPiece *) (((u8 *) ((DebrisBurst *) type)->pieces) + (j * sizeof(DebrisPiece))))->debrisType;
              if (p.type)
              {
                u8 *thing;
                p.time = RandomAdd(((SpawnDesc *) data)->extra[0], ((SpawnDesc *) data)->extra[1]);
                XformVecOrientation(seq->orientation, (*pieces) + (j * sizeof(DebrisPiece)), p.position);
                {
                  f32 z;
                  f32 y;
                  f32 x;
                  x = p.position[0] + position[0];
                  y = p.position[1] + position[1];
                  z = p.position[2] + position[2];
                  *((Vec4Words *) p.rotation) = *((Vec4Words *) seq->quaternion);
                  p.position[0] = x;
                  p.position[1] = y;
                  p.position[2] = z;
                }
                p.velocity[0] += random[0] * ((SpawnDesc *) data)->speedMin;
                p.velocity[1] += random[1] * ((SpawnDesc *) data)->speedMin;
                p.velocity[2] += random[2] * ((SpawnDesc *) data)->speedMin;
                if (((SpawnDesc *) data)->inheritVelocity)
                {
                  p.velocity[0] += seq->velocity[0] * ((SpawnDesc *) data)->inheritScale;
                  p.velocity[1] += seq->velocity[1] * ((SpawnDesc *) data)->inheritScale;
                  p.velocity[2] += seq->velocity[2] * ((SpawnDesc *) data)->inheritScale;
                }
                p.seed = RandomAdd_s32(((DebrisBurst *) type)->seed[0], ((DebrisBurst *) type)->seed[1]);
                p.size = ((DebrisPiece *) ((*pieces) + (j * sizeof(DebrisPiece))))->size;
                if (p.seed < ((s32) (0.5f * ((DebrisBurst *) type)->seed[0])))
                {
                  p.large = 0;
                }
                else
                {
                  p.large = 1;
                }
                RandomNumberGenerator_GetRandomVector(p.random);
                p.random[3] = 0.017453292f * RandomAdd(((DebrisPiece *) ((*pieces) + (j * sizeof(DebrisPiece))))->spin[0], ((DebrisPiece *) ((*pieces) + (j * sizeof(DebrisPiece))))->spin[1]);
                thing = (u8 *) ThingManager_DARYL_CreateThing(THING_KIND_DEBRIS, &p);
                if (thing && ((DebrisPiece *) ((*pieces) + (j * sizeof(DebrisPiece))))->emitter)
                {
                  EmitterParams slave;
                  u8 *child;
                  slave.range = k_FloatZero;
                  slave.rotation[3] = 1.0f;
                  slave.rotation[0] = k_FloatZero;
                  slave.rotation[1] = k_FloatZero;
                  slave.rotation[2] = k_FloatZero;
                  *((Vec4Words *) slave.position) = *((Vec4Words *) g_zeroVector);
                  slave.type = ((DebrisPiece *) ((*pieces) + (j * sizeof(DebrisPiece))))->emitter;
                  slave.owner = (u32) seq->player;
                  *((Vec4Words *) slave.velocity) = *((Vec4Words *) g_zeroVector);
                  child = ThingManager_DARYL_CreateSlave(THING_KIND_EMITTER, &slave, 0xff);
                  if (child)
                  {
                    ((PhysicalObject *) child)->slaveGroup = 0xff;
                    ThingManagerList_Append((void **) &((PhysicalObject *) thing)->slaves, child);
                  }
                }
              }
            }

          }

        }

        break;
      }

      case 25:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        f32 position[4] __attribute__((aligned(16)));
        struct EvAnon2
        {
          f32 rotation[4] __attribute__((aligned(16)));
          f32 position[4] __attribute__((aligned(16)));
          f32 velocity[4] __attribute__((aligned(16)));
          u8 *type;
          f32 time;
        } p __attribute__((aligned(16)));
        if (!type)
        {
          break;
        }
        data = list->entries[index].data;
        *((Vec4Words *) position) = *((Vec4Words *) seq->position);
        if (((EffectPlacement *) data)->hasOffset)
        {
          data = (u8 *) ((EffectPlacement *) data)->offset;
          position[0] += RandomAdd(((SpawnBox *) data)->x[0], ((SpawnBox *) data)->x[1]);
          position[1] += RandomAdd(((SpawnBox *) data)->y[0], ((SpawnBox *) data)->y[1]);
          position[2] += RandomAdd(((SpawnBox *) data)->z[0], ((SpawnBox *) data)->z[1]);
        }
        p.type = type;
        *((Vec4Words *) p.position) = *((Vec4Words *) position);
        p.time = k_FloatZero;
        p.rotation[3] = 1.0f;
        p.rotation[0] = k_FloatZero;
        p.rotation[1] = k_FloatZero;
        p.rotation[2] = k_FloatZero;
        p.velocity[0] = k_FloatZero;
        p.velocity[1] = k_FloatZero;
        p.velocity[2] = k_FloatZero;
        ThingManager_DARYL_CreateThing(THING_KIND_ITEM, &p);
        break;
      }

      case 8:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        if (type == 0)
        {
          break;
        }
        {
          f32 matrix[4][4] __attribute__((aligned(16)));
          f32 position[4] __attribute__((aligned(16)));
          f32 transformed[4] __attribute__((aligned(16)));
          f32 offset[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
          data = list->entries[index].data;
          if (((EffectPlacement *) data)->initMatrix == 1)
          {
            *((Struct64 *) matrix) = g_identity;
          }
          QuaternionToSubMatrix(seq->quaternion, matrix);
          *((Vec4Words *) position) = *((Vec4Words *) seq->position);
          if (((EffectPlacement *) data)->hasOffset != 0)
          {
            data = (u8 *) ((EffectPlacement *) data)->offset;
            offset[0] = RandomAdd(((SpawnBox *) data)->x[0], ((SpawnBox *) data)->x[1]);
            offset[1] = RandomAdd(((SpawnBox *) data)->y[0], ((SpawnBox *) data)->y[1]);
            offset[2] = RandomAdd(((SpawnBox *) data)->z[0], ((SpawnBox *) data)->z[1]);
          }
          XformVecOrientation(matrix, offset, transformed);
          PSVECAdd(position, transformed, position);
          LightHolder_Add(type, position, 0);
        }
        break;
      }

      case 10:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        s32 handle;
        u32 id;
        f32 pitch;
        if (type == 0)
        {
          break;
        }
        if (((EventSound *) type)->mode == EVENT_SOUND_SAMPLE)
        {
          f32 samplePitch = RandomAdd(((EventSound *) type)->pitch[0], ((EventSound *) type)->pitch[1]);
          s32 sample = SoundAudioSample_Play(((EventSound *) type)->soundId);
          f32 gain = ((EventSound *) type)->volume;
          SoundAudioSample_Set((void *) sample, 0, (s32) (32767.0f * gain));
          SoundAudioSample_Set((void *) sample, 1, (s32) (65536.0f * samplePitch));
          break;
        }
        data = list->entries[index].data;
        handle = SoundManager_CreateSource(0);
        id = ((EventSound *) type)->soundId;
        pitch = RandomAdd(((EventSound *) type)->pitch[0], ((EventSound *) type)->pitch[1]);
        {
          f32 matrix[4][4] __attribute__((aligned(16)));
          f32 transformed[4] __attribute__((aligned(16)));
          f32 position[4] __attribute__((aligned(16)));
          f32 velocity[4] __attribute__((aligned(16)));
          f32 offset[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
          *((Vec4Words *) velocity) = *((Vec4Words *) seq->velocity);
          if (((EffectPlacement *) data)->initMatrix == 1)
          {
            *((Struct64 *) matrix) = g_identity;
            velocity[0] = (velocity[1] = (velocity[2] = k_FloatZero));
          }
          QuaternionToSubMatrix(seq->quaternion, matrix);
          *((Vec4Words *) position) = *((Vec4Words *) seq->position);
          if (((EffectPlacement *) data)->hasOffset != 0)
          {
            data = (u8 *) ((EffectPlacement *) data)->offset;
            offset[0] = RandomAdd(((SpawnBox *) data)->x[0], ((SpawnBox *) data)->x[1]);
            offset[1] = RandomAdd(((SpawnBox *) data)->y[0], ((SpawnBox *) data)->y[1]);
            offset[2] = RandomAdd(((SpawnBox *) data)->z[0], ((SpawnBox *) data)->z[1]);
          }
          XformVecOrientation(matrix, offset, transformed);
          PSVECAdd(position, transformed, position);
          SoundSource_Set(handle, 8, &id);
          SoundSource_Set(handle, 5, position);
          SoundSource_Set(handle, 6, velocity);
          SoundSource_Set(handle, 0, &((EventSound *) type)->volume);
          SoundSource_Set(handle, 1, &pitch);
          if (((EventSound *) type)->mode == EVENT_SOUND_SOURCE)
          {
            SoundSource_Set(handle, 2, &((EventSound *) type)->distances[0]);
            SoundSource_Set(handle, 3, &((EventSound *) type)->distances[1]);
          }
          SoundSource_Play(handle);
        }
        break;
      }

      case 5:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        u8 *thing;
        s8 skip;
        f32 inner;
        f32 outer;
        f32 range;
        f32 innerSq;
        f32 outerSq;
        f32 amount;
        f32 dist;
        if (type == 0)
        {
          break;
        }
        data = list->entries[index].data;
        {
          f32 matrix[4][4] __attribute__((aligned(16)));
          f32 transformed[4] __attribute__((aligned(16)));
          f32 position[4] __attribute__((aligned(16)));
          f32 offset[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
          if (((EffectPlacement *) data)->initMatrix == 1)
          {
            *((Struct64 *) matrix) = g_identity;
          }
          QuaternionToSubMatrix(seq->quaternion, matrix);
          *((Vec4Words *) position) = *((Vec4Words *) seq->position);
          if (((EffectPlacement *) data)->hasOffset != 0)
          {
            data = (u8 *) ((EffectPlacement *) data)->offset;
            offset[0] = RandomAdd(((SpawnBox *) data)->x[0], ((SpawnBox *) data)->x[1]);
            offset[1] = RandomAdd(((SpawnBox *) data)->y[0], ((SpawnBox *) data)->y[1]);
            offset[2] = RandomAdd(((SpawnBox *) data)->z[0], ((SpawnBox *) data)->z[1]);
          }
          XformVecOrientation(matrix, offset, transformed);
          PSVECAdd(position, transformed, position);
          if (((Blast *) type)->blast != 0)
          {
            Blast_Action((Blast *) type, (u8 *) position, (PhysicalObject *) seq);
          }
          if ((GameSettings_GetCodeVariable(0x198, 0) == 0) && (((((Blast *) type)->rumble[0] != 0) || (((Blast *) type)->rumble[1] != 0)) || (((Blast *) type)->rumble[2] != 0)))
          {
            ForceFeedback_Play(type, position);
          }
          if (((Blast *) type)->flash == 0)
          {
            break;
          }
          data = (u8 *) ((Blast *) type)->radii;
          inner = ((f32 *) data)[0];
          outer = ((f32 *) data)[1];
          innerSq = inner * inner;
          outerSq = outer * outer;
          range = outer - inner;
          skip = 0;
          thing = *((u8 **) (((u8 *) (&g_thingManager)) + THING_MANAGER_ACTIVE_LIST));
          for (; thing != 0; thing = (u8 *) ((PhysicalObject *) thing)->listNext)
          {
            if ((u32) ((PhysicalObject *) thing)->player == (u32) seq->player)
            {
              if (((Blast *) type)->team == BLAST_TEAM_OTHERS)
              {
                skip = 1;
              }
            }
            else
              if (((Blast *) type)->team == BLAST_TEAM_OWN_ONLY)
            {
              skip = 1;
            }
            if ((skip || (((PhysicalObject *) thing)->flags & THING_FLAG_DISABLED)) || (((PhysicalObject *) thing)->shapeType == THING_SHAPE_POINT))
            {
              continue;
            }
            dist = PSVECSquareDistance(position, ((PhysicalObject *) thing)->position);
            if (dist < outerSq)
            {
              amount = 1.0f;
              if (dist > innerSq)
              {
                amount = (outer - Sqrt(dist)) / range;
              }
              FlashHolder_Add(type, position, (s32) thing, amount);
            }
          }

        }
        break;
      }

      case 26:
      {
        u8 *type = (u8 *) entry->value;
        u8 *data;
        if (type == 0)
        {
          break;
        }
        if ((seq->player && (!(seq->player->flags & 0x40))) && (!((s8 *) type)[4]))
        {
          break;
        }
        data = entry->data;
        {
          f32 matrix[4][4] __attribute__((aligned(16)));
          f32 transformed[4] __attribute__((aligned(16)));
          f32 position[4] __attribute__((aligned(16)));
          f32 offset[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
          if (((EffectPlacement *) data)->initMatrix == 1)
          {
            *((Struct64 *) matrix) = g_identity;
          }
          QuaternionToSubMatrix(seq->quaternion, matrix);
          *((Vec4Words *) position) = *((Vec4Words *) seq->position);
          if (((EffectPlacement *) data)->hasOffset != 0)
          {
            data = (u8 *) ((EffectPlacement *) data)->offset;
            offset[0] = RandomAdd(((SpawnBox *) data)->x[0], ((SpawnBox *) data)->x[1]);
            offset[1] = RandomAdd(((SpawnBox *) data)->y[0], ((SpawnBox *) data)->y[1]);
            offset[2] = RandomAdd(((SpawnBox *) data)->z[0], ((SpawnBox *) data)->z[1]);
          }
          XformVecOrientation(matrix, offset, transformed);
          PSVECAdd(position, transformed, position);
          SoundSequence_Play(type, position);
        }
        break;
      }

      case 11:
        seq->loopStart = index;
        seq->loopCount = seq->list->entries[seq->index].value;
        break;

      case 12:
        if (seq->loopCount != 0)
      {
        --seq->loopCount;
        seq->index = seq->loopStart;
      }
        break;

      case 15:
        seq->delay = entry->value;
        break;

      case 13:
      {
        u32 i = index + 1;
        seq->pickFirst = i;
        seq->pickCount = seq->list->entries[seq->index].value;
        seq->pickSpan = 0;
        while (i < seq->list->count)
        {
          if (seq->list->entries[i].type == 14)
          {
            break;
          }
          ++seq->pickSpan;
          ++i;
        }

        self->jumpState = 1;
        break;
      }

      case 14:
        if (seq->pickCount > 1)
      {
        --seq->pickCount;
        self->jumpState = 1;
      }
        break;

      default:
        return 0;

    }

    switch (seq->jumpState)
    {
      case 0:
        ++seq->index;
        break;

      case 1:
        seq->index = RandomAdd_s32(seq->pickFirst, seq->pickSpan);
        self->jumpState = 2;
        break;

      case 2:
        seq->index = seq->pickFirst + seq->pickSpan;
        self->jumpState = 0;
        break;

    }

  }

  return 1;
}
u32 EventSeq_InCameraRange(EventSeq *seq, f32 range) {
    extern u8 g_CurrentViews;
    f32 pos[5][4] __attribute__((aligned(16)));
    u32 n;
    u32 i;
    f32 d;
    if (range == 0.0f) {
        return 1;
    }
    if (seq->cameraDistanceDirty != 0) {
        n = Gfx_GetCameraPositions(pos);
        seq->minCameraDistanceSq = PSVECSquareDistance(seq->position, pos[0]);
        if (n > 1) {
            for (i = 0; i < 5; i++) {
                if (g_CurrentViews & (1 << i)) {
                    d = PSVECSquareDistance(seq->position, pos[i]);
                    if (d < seq->minCameraDistanceSq) {
                        seq->minCameraDistanceSq = d;
                    }
                }
            }
        }
        seq->cameraDistanceDirty = 0;
    }
    return range * range > seq->minCameraDistanceSq;
}

void InterfaceManager_ReleaseInterface(u32);
static inline void InterfaceManager_BackupRelease(void) {
    extern u8 g_interface[];
    extern u8 g_TargetArrow[];
    extern s32 g_pInterfaceToEnd;
    u32 i;
    for (i = 0; i < 18; ++i) {
        if (*(u32 *)(g_interface + i * 0x170)) InterfaceManager_ReleaseInterface(i);
    }
    g_pInterfaceToEnd = 0;
    *(u32 *)(g_TargetArrow + 0) = 0;
    *(u32 *)(g_TargetArrow + 4) = 0;
    *(u32 *)(g_TargetArrow + 12) = 0;
    *(s32 *)(g_TargetArrow + 16) = -1;
    *(u32 *)(g_TargetArrow + 20) = 0;
}
/* Returns 1 if the sequence's list lies in [rangeStart, rangeEnd) (memory being released). */
s32 EventSeq_Invalidate(EventSeq *obj, u32 rangeStart, u32 rangeEnd) {
    u32 target = (u32)obj->list;
    if (target >= rangeStart && target < rangeEnd) {
        return 1;
    }
    return 0;
}
