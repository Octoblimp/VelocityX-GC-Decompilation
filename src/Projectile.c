/* Projectile: projectile things. */

#include "common.h"
#include "projectile.h"
#include "physical_object.h"
#include "player.h"
#include "collision.h"
#include "gfx.h"

extern u8 g_thingManager[];
s32 Thing_Init();
f32 MagnitudeVector();
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
s32 ThingManager_GetActiveCars(u32 *, s32);
void SubMatrixToQuaternion(void *, void *);
f32 RandomAdd(f32, f32);
typedef struct ThingParams {
    u32 pos[4];
    u32 quat[4];
    u32 vel[4];
    u32 offset[4];
    u32 type;
    struct Player *owner;
    f32 timeScale;  /* 0x48: EventSeqParams layout (kind 1) */
    f32 unk4C;
} ThingParams;
extern u8 g_zeroVector[];
f32 ArcTan(f32, f32);
void *ThingManager_DARYL_CreateSlave();
void Thing_CollideWithForceBoxes(void *);
s32 RandomAdd_s32(s32, s32);
void PSVECNormalize(f32 *, f32 *);
void Thing_InitAllSlavesNow();
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
f64 acos(f64);
extern void *g_projectileVTable[];
extern u32 g_iDeltaTimeMS;
void Thing_Release();
f32 PSVECSquareDistance(f32 *a, f32 *b);
void MultiplyMatrix(void *, void *, void *);
extern f32 g_fDeltaTimeMS;
void ThingManagerList_Remove(void *, void *);
s32 Thing_GetSource(void *);
extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];
/* A light's definition (LightHolder.c). */
typedef struct LightType {
    s32 flags;
    s32 lifeMin;
    s32 lifeRange;
    s32 radiusKeyCount;
} LightType;
typedef struct SoundListenerPair {
    s32 a;
    s32 b;
} SoundListenerPair;
typedef struct Struct64 {
    f64 d[8];
} Struct64;
void Gfx_DrawGeometry();
void QuaternionToSubMatrix(void *, void *);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
void Projectile_ProximityDetection(void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void *ThingManager_DARYL_CreateThing(s32, void *);
void *memset(void *, int, unsigned long);
u32 LensFlare_Add(u32 id, s32 owner, void *pos);
void ThingManagerList_Append(void **, void *);
void ExtractScaleKey(u8 *, u8 *, f32);
void Grid_FreeObject(void *);
s32 Thing_AddToGrid(void *, void *);
void GenerateQuaternionXYZ(f32 *, f32 *);
f32 GenerateSpinAngleFromQuaternion(f32 *, f32 *, f32 *);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void LensFlare_Delete(s32 flareIndex);
s32 LightHolder_Add(LightType *lightType, Vec4Words *position, void *owner);
void LightHolder_Delete(s32 lightIndex);
extern f32 RandomDirVar(f32, f32);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

extern void *g_smartProjectileAVTable[];
void SmartProjectileA_AquireTarget();
void InverseXformVec(void *, void *, void *);
void Projectile_YAim(Projectile *self, void *target);
#pragma push
#pragma inline_depth(1)
/* Homes an AIM_Y projectile on the nearest car (other than itself or its shooter) in a 10 degree
 * cone ahead. A plain static function that the compiler auto-inlines into Projectile_Init: it is
 * compiled first, so its constants head the literal pool, and the linker strips the unused copy. */
static void Projectile_FindAimTarget(Projectile *self) {
    PhysicalObject *cars[32];
    f32 local[4];
    f32 z, best, d;
    PhysicalObject **car;
    u32 n, i, bestI;
    void *src;

    n = ThingManager_GetActiveCars((u32 *)cars, 32);
    best = 99999.9f;
    bestI = n;
    src = (void *)Thing_GetSource(self);
    for (i = 0, car = cars; i < n; car++, i++) {
        d = PSVECSquareDistance(self->position, (*car)->position);
        if ((void *)*car != self && (void *)*car != src && !(d < 8.0e1f)) {
            InverseXformVec(self->orientation, (*car)->position, local);
            z = local[2];
            if (!(z < 1.0f)) {
                if (!(ArcTan(Sqrt(local[0] * local[0] + local[1] * local[1]), z) > 0.17453292f) && d < best) {
                    best = d;
                    bestI = i;
                }
            }
        }
    }
    if (bestI < n) {
        self->homingTarget = cars[bestI];
    } else {
        self->homingTarget = NULL;
    }
}
/* Initializes a newly spawned projectile (self) from its spawn parameters: picks lifetime,
 * orientation, spin, colour/scale keys, lens flare and light, gives the car that fired it
 * its recoil, and acquires a target for homing projectile types. Always returns 1. */
s32 Projectile_Init(Projectile *self, ProjectileSpawnParams *params) {
    typedef struct { u8 r, g, b, a; } Col;
    struct {
        Vec4Words point;
        Vec4Words normal;
        PhysicalObject *object;
        u32 other;
        u32 surface;
        u32 pad[9];
    } recoil;
    f32 euler[4];
    f32 q[4];
    Vec4Words spunQuat;
    f32 angularPart[4];
    f32 lever[4];
    f32 torqueDir[4];
    f32 worldAngular[4];
    f32 invInertia[4];
    f32 localTorque[4];
    f32 localAngular[4];
    f32 effectiveDir[4];
    f32 targetPos[4] __attribute__((aligned(16)));
    Col color;
    PhysicalObject *shooter = NULL;
    ProjectileType *type;
    u32 *intSpacing;
    f32 d, invMassShooter, invMassSelf, dot, zero;
    Vec4Words *dir;

    Thing_Init(self, 0);
    if (params->owner != NULL) {
        shooter = (PhysicalObject *)params->owner->car;
    }
    self->damage = RandomAdd_s32(params->type->damage, params->type->damageSpread);
    self->type = params->type;
    self->lifetimeMs = RandomAdd_s32(self->type->lifetimeMs, self->type->lifetimeSpread);
    self->keyTimeScale = 1.0f;
    type = self->type;
    if (type->lifetimeMs != 0 && type->lifetimeSpread != 0) {
        /* play the keys over the actual lifetime */
        self->keyTimeScale = 1.0f / ((f32)self->lifetimeMs / (f32)type->lifetimeMs);
    }
    self->lensFlare = LensFlare_Add(self->type->lensFlare, (s32)self, 0);
    *(Vec4Words *)self->position = *(Vec4Words *)params->position;
    *(Vec4Words *)self->quaternion = *(Vec4Words *)params->quaternion;
    *(Vec4Words *)self->velocity = *(Vec4Words *)params->velocity;
    self->verticalSpeed = params->verticalSpeed;
    self->owner = params->owner;
    if (self->type->spread != NULL) {
        euler[0] = 0.017453292f * RandomDirVar(self->type->spread[0], self->type->spread[1]);
        euler[1] = 0.017453292f * RandomDirVar(self->type->spread[2], self->type->spread[3]);
        euler[2] = 0.017453292f * RandomDirVar(self->type->spread[4], self->type->spread[5]);
        GenerateQuaternionXYZ(euler, q);
        QuaternionMult(q, self->quaternion, &spunQuat);
        *(Vec4Words *)self->quaternion = spunQuat;
        euler[0] = 0.017453292f * RandomAdd(self->type->spread[6], self->type->spread[7]);
        euler[1] = 0.017453292f * RandomAdd(self->type->spread[8], self->type->spread[9]);
        euler[2] = 0.017453292f * RandomAdd(self->type->spread[10], self->type->spread[11]);
        GenerateQuaternionXYZ(euler, q);
        GenerateSpinAngleFromQuaternion(q, self->spinAxis, &self->spinRate);
        self->spinRate *= 10.0f;
    } else {
        self->spinRate = 0.0f;
    }
    self->proximityTimerMs = 0;
    self->scaleState.reset = 1;
    self->colorState.reset = 1;
    ExtractColorKey(&self->type->colorKeys, &self->colorState, 0.0f);
    ExtractScaleKey((u8 *)&self->type->scaleKeys, (u8 *)&self->scaleState, 0.0f);
    self->flags |= PROJECTILE_FLAG_TINTED;
    type = self->type;
    if (type->colorKeys.count == 0) {
        self->flags &= ~PROJECTILE_FLAG_TINTED;
    } else if (type->colorKeys.count == 1) {
        color = *(Col *)type->colorKeys.keys->color;
        if (color.r == 0xFF && color.b == 0xFF && color.g == 0xFF) {
            /* a single white key: no tint */
            self->flags &= ~PROJECTILE_FLAG_TINTED;
        }
    }
    type = self->type;
    if (type->trailMode == PROJECTILE_TRAIL_TIME) {
        intSpacing = (u32 *)type->trailSpacing;
        self->trailSpacing = RandomAdd((f32)intSpacing[0], (f32)intSpacing[1]);
    } else if (type->trailMode == PROJECTILE_TRAIL_TRAVEL) {
        self->trailSpacing = RandomAdd(type->trailSpacing[0], type->trailSpacing[1]);
    }
    self->trailDistance = 0.0f;
    QuaternionToSubMatrix(self->quaternion, self->orientation);
    self->shapeType = THING_SHAPE_RAY;
    self->light = -1;
    if (self->type->light != NULL) {
        self->light = LightHolder_Add(self->type->light, (void *)self->position, self);
    }
    switch (self->type->hitMode) {
    case PROJECTILE_HIT_NOTHING_NO_COLLIDE:
        self->flags |= THING_FLAG_NO_COLLIDE;
    case PROJECTILE_HIT_EXPLODE_UNGRIDDED:
        self->flags |= 0x20000;
    case PROJECTILE_HIT_BOUNCE_UNGRIDDED:
        self->flags |= 0x4;
        break;
    case PROJECTILE_HIT_EXPLODE:
    case PROJECTILE_HIT_BOUNCE:
    case PROJECTILE_HIT_STICK:
        self->flags &= ~THING_FLAG_NO_COLLIDE;
        self->flags |= 0x4;
        Thing_AddToGrid(self, (void *)1);
        break;
    }
    zero = 0.0f;
    self->spinRateA = zero;
    self->spinRateB = zero;
    self->spinRateC = zero;
    self->homingTarget = NULL;
    self->vtable = g_projectileVTable;
    if (shooter != NULL && self->type->impactImpulse != zero) {
        /* recoil: an impulse against the heading at the muzzle, as for a collision */
        dot = PSVECDotProduct(self->heading, self->velocity);
        invMassShooter = 1.0f / ((f32 (*)(PhysicalObject *))((void **)shooter->vtable)[THING_VT_GET_MASS])(shooter);
        invMassSelf = 1.0f / ((f32 (*)(Projectile *))((void **)self->vtable)[THING_VT_GET_MASS])(self);
        dir = &recoil.normal;
        *dir = *(Vec4Words *)self->heading;
        recoil.point = *(Vec4Words *)self->position;
        recoil.surface = 0;
        recoil.object = shooter;
        recoil.other = 0;
        PSVECSubtract((s32)&recoil.point, (s32)shooter->position, lever);
        PSVECCrossProduct(lever, dir, torqueDir);
        ((void (*)(PhysicalObject *, f32 *))((void **)shooter->vtable)[THING_VT_GET_INVERSE_LOCAL_INERTIA_TENSOR])(shooter, invInertia);
        InverseXformVecOrientation(shooter->orientation, torqueDir, localTorque);
        localAngular[0] = invInertia[0] * localTorque[0];
        localAngular[1] = invInertia[1] * localTorque[1];
        localAngular[2] = invInertia[2] * localTorque[2];
        XformVecOrientation(shooter->orientation, localAngular, worldAngular);
        PSVECCrossProduct(worldAngular, lever, angularPart);
        dot *= 1.0f + ((Surface *(*)(PhysicalObject *))((void **)shooter->vtable)[THING_VT_GET_SURFACE_SCRIPT])(shooter)->bounce;
        PSVECAdd(angularPart, self->heading, effectiveDir);
        d = invMassShooter + invMassSelf + PSVECDotProduct(effectiveDir, self->heading);
        ((void (*)(PhysicalObject *, void *, f32, s32))((void **)shooter->vtable)[THING_VT_DYNAMIC_COLLIDE_IMPACT])(
            shooter, &recoil, -((self->type->impactImpulse * dot) / d), 0);
        if (shooter->player != NULL) {
            ((Player *)shooter->player)->damageDealt += self->damage;
        }
    }
    self->vtable = g_projectileVTable;
    switch (self->type->guidance) {
    case PROJECTILE_GUIDANCE_SMART:
    case PROJECTILE_GUIDANCE_SMART2:
        self->armTimerMs = self->type->smart->armDelayMs;
        self->vtable = g_smartProjectileAVTable;
        SmartProjectileA_AquireTarget(self);
        break;
    case PROJECTILE_GUIDANCE_AIM_Y:
        /* aim at the nearest car in a cone ahead, other than its own */
        Projectile_FindAimTarget(self);
        if (self->homingTarget != NULL) {
            ((void (*)(PhysicalObject *, f32 *))((void **)self->homingTarget->vtable)[THING_VT_GET_TARGET_POS])(self->homingTarget, targetPos);
            ((void (*)(Projectile *, f32 *, f32, f32))Projectile_YAim)(self, targetPos, 10.0f, 0.34906584f);
        }
        break;
    }
    self->unk138 = -1;
    Thing_InitAllSlavesNow(self, self->type->slaves, 0xFF);
    return 1;
}
#pragma pop
/* Releases a projectile: removes its lens flare and light, releases the underlying thing and resets its vtable. */
void Projectile_Release(void *projArg) {
    Projectile *proj = projArg;
    LensFlare_Delete(proj->lensFlare);
    Thing_Release(projArg);
    LightHolder_Delete(proj->light);
    proj->vtable = g_projectileVTable;
}

/* Per-frame projectile update: handles expiry (spawning the impact thing and releasing resources),
   spawns trail things along the travelled path, and advances the colour/scale keyframes. */
void Projectile_MoveBase(Projectile *self) {
    f32 dt = g_fDeltaTimeSec;
    ProjectileType *def;
    u8 mode;
    struct { Vec4Words pos, dir, velocity, offset; u32 type; struct Player *owner; f32 extraA, extraB; } impact __attribute__((aligned(16)));
    struct { Vec4Words pos, dir, velocity, offset; u32 type; struct Player *owner; f32 extraA, extraB; } trail __attribute__((aligned(16)));
    Vec4Words trailPos;
    f32 step[4];
    f32 moved[4];
    self->hitCount = 0;
    if (self->lifetimeMs < 0) {
        def = self->type;
        if (def->deathEffect != 0) {
            impact.type = def->deathEffect;
            impact.pos = *(Vec4Words *)self->position;
            impact.dir = *(Vec4Words *)self->quaternion;
            impact.velocity = *(Vec4Words *)self;
            impact.owner = self->owner;
            impact.extraA = 0.0f; impact.extraB = 0.0f;
            impact.offset = *(Vec4Words *)g_zeroVector;
            ThingManager_DARYL_CreateThing(1, &impact);
        }
        LensFlare_Delete(self->lensFlare);
        Thing_Release(self);
        LightHolder_Delete(self->light);
        self->vtable = g_projectileVTable;
    }
    self->lifetimeMs -= g_iDeltaTimeMS;
    mode = self->type->trailMode;
    if (mode != PROJECTILE_TRAIL_NONE) {
        if (mode == PROJECTILE_TRAIL_TIME) {
            self->trailDistance = 1000.0f * dt + self->trailDistance;
        } else if (mode == PROJECTILE_TRAIL_TRAVEL) {
            PSVECScale(self->velocity, dt, moved);
            self->trailDistance += MagnitudeVector(moved);
        }
        if (self->trailDistance >= 0.0f) {
            trailPos = *(Vec4Words *)self->position;
            PSVECScale(self->velocity, -self->trailSpacing, step);
            if (self->trailSpacing) {
                while (self->trailDistance > self->trailSpacing) {
                    def = self->type;
                    if (def->trailEffect != 0) {
                        trail.type = def->trailEffect;
                        trail.pos = trailPos;
                        trail.dir = *(Vec4Words *)self->quaternion;
                        trail.velocity = *(Vec4Words *)self;
                        trail.owner = self->owner;
                        trail.extraA = 0.0f; trail.extraB = 0.0f;
                        trail.offset = *(Vec4Words *)g_zeroVector;
                        ThingManager_DARYL_CreateThing(1, &trail);
                    }
                    self->trailDistance = self->trailDistance - self->trailSpacing;
                    PSVECAdd((f32 *)&trailPos, step, (f32 *)&trailPos);
                }
            }
        }
    }
    ExtractColorKey(&self->type->colorKeys, &self->colorState, g_fDeltaTimeMS * self->keyTimeScale);
    ExtractScaleKey((u8 *)&self->type->scaleKeys, (u8 *)&self->scaleState, g_fDeltaTimeMS * self->keyTimeScale);
}

#pragma push
#pragma opt_loop_invariants off
/* Periodically checks whether any active car (other than the projectile's source) is
   within proximity radius; on a hit it spawns the proximity thing (as a slave on the car
   or a free thing), zeroes the velocity and releases the projectile's resources. */
void Projectile_ProximityDetection(void *self) {
    void InverseXformVec(void *, void *, void *);
    f32 radius;
    u32 count;
    u32 i;
    u8 *src;
    ProjectileType *def;
    u32 thingType;
    u8 *slave;
    PhysicalObject *cars[16];
    struct { Vec4Words pos, dir, velocity, offset; u32 type; struct Player *owner; f32 extraA, extraB; } p __attribute__((aligned(16)));
    radius = ((Projectile *)self)->type->proximityRadius;
    src = (u8 *)Thing_GetSource(self);
    ((Projectile *)self)->proximityTimerMs -= g_iDeltaTimeMS;
    if (((Projectile *)self)->proximityTimerMs < 0) {
        count = ThingManager_GetActiveCars((void *)cars, 0x10);
        for (i = 0; i < count; i++) {
            if ((u8 *)cars[i] == src) continue;
            if (PSVECSquareDistance(((Projectile *)self)->position, cars[i]->position) < (radius + cars[i]->radius) * (radius + cars[i]->radius)) {
                Projectile *me = self;
                def = me->type; thingType = def->hitEffect;
                if (thingType != 0) {
                    p.extraA = 0.0f; p.extraB = 0.0f; p.owner = me->owner; p.type = thingType; p.offset = *(Vec4Words *)g_zeroVector;
                    if (def->attachToCar != 0) {
                        p.dir = *(Vec4Words *)me->quaternion; ((f32 *)&p.velocity)[0] = 0.0f; ((f32 *)&p.velocity)[1] = 0.0f; ((f32 *)&p.velocity)[2] = 0.0f;
                        InverseXformVec(cars[i]->orientation, me->position, &p.pos);
                        slave = (u8 *)ThingManager_DARYL_CreateSlave(1, &p, 0xff);
                        if (slave != NULL) { ((PhysicalObject *)slave)->slaveGroup = 0; ThingManagerList_Append((void **)&cars[i]->slaves, (void *)slave); }
                    } else {
                        p.velocity = *(Vec4Words *)me; p.pos = *(Vec4Words *)me->position;
                        ((f32 *)&p.dir)[3] = 1.0f; ((f32 *)&p.dir)[0] = 0.0f; ((f32 *)&p.dir)[1] = 0.0f; ((f32 *)&p.dir)[2] = 0.0f;
                        ThingManager_DARYL_CreateThing(1, &p);
                    }
                }
                me->velocity[2] = me->velocity[1] = me->velocity[0] = 0.0f;
                LensFlare_Delete(me->lensFlare); Thing_Release(me); LightHolder_Delete(me->light);
                me->vtable = g_projectileVTable; me->flags |= THING_FLAG_NO_COLLIDE;
                return;
            }
        }
        ((Projectile *)self)->proximityTimerMs += ((Projectile *)self)->type->proximityIntervalMs;
    }
}
#pragma pop
/* Per-frame pre-move step: spins the projectile, applies vertical drift and
   thrust along its heading, clamps its speed and runs proximity detection. */
s32 Projectile_PreMove(void *projArg) {
    Vec4Words spinQuat;
    Vec4Words newQuat;
    f32 thrust;
    Projectile *proj = projArg;

    GenerateQuaternion(proj->spinAxis, &spinQuat, proj->spinRate * g_fDeltaTimeSec);
    QuaternionMult(proj->quaternion, &spinQuat, &newQuat);
    *(SoundListenerPair *)&proj->quaternion[0] = *(SoundListenerPair *)&newQuat.w[0];
    *(SoundListenerPair *)&proj->quaternion[2] = *(SoundListenerPair *)&newQuat.w[2];
    proj->velocity[1] += proj->verticalSpeed * g_fDeltaTimeSec;
    thrust = proj->type->thrustSpeed;
    if (thrust) {
        thrust = thrust * g_fDeltaTimeSec;
        proj->velocity[0] += proj->heading[0] * thrust;
        proj->velocity[1] += proj->heading[1] * thrust;
        proj->velocity[2] += proj->heading[2] * thrust;
    }
    if (PSVECSquareMag(projArg) > (proj->type->maxSpeed * proj->type->maxSpeed)) {
        f32 inv = 1.0f / Sqrt();
        proj->velocity[0] *= inv;
        proj->velocity[1] *= inv;
        proj->velocity[2] *= inv;
    }
    if (proj->type->proximityRadius) {
        Projectile_ProximityDetection(projArg);
    }
    return 1;
}

/* Per-frame update of a projectile: expires it (spawning its death effect),
 * advances the trail distance and spawns trail effects, then updates its
 * color/scale keys and force-box collisions. Returns 1. */
s32 Projectile_Move(Projectile *self) {
    f32 dt = g_fDeltaTimeSec;
    ProjectileType *type;
    u8 mode;
    struct { Vec4Words pos, quat, vel, zero; u32 type; struct Player *owner; f32 delay, spread; } deathSpawn __attribute__((aligned(16)));
    struct { Vec4Words pos, quat, vel, zero; u32 type; struct Player *owner; f32 delay, spread; } trailSpawn __attribute__((aligned(16)));
    Vec4Words trailPos;
    f32 trailStep[4];
    f32 moved[4];
    self->hitCount = 0;
    if (self->lifetimeMs < 0) {
        type = self->type;
        if (type->deathEffect != 0) {
            deathSpawn.type = type->deathEffect;
            deathSpawn.pos = *(Vec4Words *)self->position;
            deathSpawn.quat = *(Vec4Words *)self->quaternion;
            deathSpawn.vel = *(Vec4Words *)self->velocity;
            deathSpawn.owner = self->owner;
            deathSpawn.delay = 0.0f; deathSpawn.spread = 0.0f;
            deathSpawn.zero = *(Vec4Words *)g_zeroVector;
            ThingManager_DARYL_CreateThing(1, &deathSpawn);
        }
        LensFlare_Delete(self->lensFlare);
        Thing_Release(self);
        LightHolder_Delete(self->light);
        self->vtable = g_projectileVTable;
    }
    self->lifetimeMs -= g_iDeltaTimeMS;
    mode = self->type->trailMode;
    if (mode != PROJECTILE_TRAIL_NONE) {
        if (mode == PROJECTILE_TRAIL_TIME) {
            self->trailDistance = 1000.0f * dt + self->trailDistance;
        } else if (mode == PROJECTILE_TRAIL_TRAVEL) {
            PSVECScale(self->velocity, dt, moved);
            self->trailDistance += MagnitudeVector(moved);
        }
        if (self->trailDistance >= 0.0f) {
            trailPos = *(Vec4Words *)self->position;
            PSVECScale(self->velocity, -self->trailSpacing, trailStep);
            if (self->trailSpacing) {
                while (self->trailDistance > self->trailSpacing) {
                    type = self->type;
                    if (type->trailEffect != 0) {
                        trailSpawn.type = type->trailEffect;
                        trailSpawn.pos = trailPos;
                        trailSpawn.quat = *(Vec4Words *)self->quaternion;
                        trailSpawn.vel = *(Vec4Words *)self->velocity;
                        trailSpawn.owner = self->owner;
                        trailSpawn.delay = 0.0f; trailSpawn.spread = 0.0f;
                        trailSpawn.zero = *(Vec4Words *)g_zeroVector;
                        ThingManager_DARYL_CreateThing(1, &trailSpawn);
                    }
                    self->trailDistance = self->trailDistance - self->trailSpacing;
                    PSVECAdd((f32 *)&trailPos, trailStep, (f32 *)&trailPos);
                }
            }
        }
    }
    ExtractColorKey(&self->type->colorKeys, &self->colorState, g_fDeltaTimeMS * self->keyTimeScale);
    ExtractScaleKey((u8 *)&self->type->scaleKeys, (u8 *)&self->scaleState, g_fDeltaTimeMS * self->keyTimeScale);
    Thing_CollideWithForceBoxes(self);
    return 1;
}

/* Draws a projectile: builds its scaled orientation matrix, then renders either its 3D geometry or a billboard sprite. */
/* Gfx_EnableState: tint the geometry with the base colour. */
#define GFX_STATE_BASE_COLOR 0x10

void Projectile_Draw(Projectile *self) {
    typedef struct { f32 m[4][4]; } __attribute__((aligned(16))) Mtx44A;
    void *memset(void *, int, unsigned long);
    void Gfx_SetBaseColor(void *);
    void Gfx_EnableState(s32);
    void Gfx_DisableState(s32);
    BillboardSprite *Gfx_AddBillBoardSprite(s32);
    s32 color;
    Mtx44A worldMtx;
    Mtx44A scaleMtx;
    BillboardSprite *sprite;

    if (self->type->drawEnabled == 1) {
        QuaternionToSubMatrix(self->quaternion, self->orientation);
        memset(&scaleMtx, 0, 0x40);
        scaleMtx.m[0][0] = self->scaleState.scale[0];
        scaleMtx.m[1][1] = self->scaleState.scale[1];
        scaleMtx.m[2][2] = self->scaleState.scale[2];
        scaleMtx.m[3][3] = 1.0f;
        MultiplyMatrix(&scaleMtx, self->orientation, &worldMtx);
        switch (self->type->drawMode) {
        case PROJECTILE_DRAW_GEOMETRY:
            if (self->flags & PROJECTILE_FLAG_TINTED) {
                color = *(s32 *)self->colorState.color;
                Gfx_SetBaseColor(&color);
                Gfx_EnableState(GFX_STATE_BASE_COLOR);
            }
            Gfx_DrawGeometry(self->type->geometry, &worldMtx);
            if (self->flags & PROJECTILE_FLAG_TINTED) {
                Gfx_DisableState(GFX_STATE_BASE_COLOR);
            }
            break;
        case PROJECTILE_DRAW_SPRITE:
            sprite = Gfx_AddBillBoardSprite(0);
            sprite->blendMode = *self->type->spriteFrame;
            sprite->rgba = *(s32 *)self->colorState.color;
            sprite->size = self->scaleState.scale[0];
            sprite->pos[0] = self->position[0];
            sprite->pos[1] = self->position[1];
            sprite->pos[2] = self->position[2];
            sprite->rotation = 360.0f;
            break;
        }
    }
}

void BulletHole_AddSegment(float (*m)[4], u16 texture, u8 *col, int life, float s);
u8 FloatsEqual(f32, f32, f32);
static inline void ThingParams_InitMotion(ThingParams *p, Projectile *src) {
    Vec4Words zero;
    *(Vec4Words *)p->vel = *(Vec4Words *)g_zeroVector;
    zero = *(Vec4Words *)p->vel;
    p->owner = src->owner;
    p->timeScale = 0.0f;
    p->unk4C = 0.0f;
    *(Vec4Words *)p->offset = zero;
}
/* Turns a projectile about its x axis so it points at target (in height only),
   keeping its speed. */
void Projectile_YAim(Projectile *projectile, void *target) {
    Vec4Words local __attribute__((aligned(16)));
    f32 axis[4] __attribute__((aligned(16))) = {1.0f, 0.0f, 0.0f, 0.0f};
    Vec4Words rot __attribute__((aligned(16)));
    Vec4Words result __attribute__((aligned(16)));
    f32 angle;
    f32 speed;

    InverseXformVec(projectile->orientation, target, &local);
    angle = ArcTan(((f32 *)&local)[1], ((f32 *)&local)[2]);
    if (FloatsEqual(angle, 0.0f, 0.2617994f)) {
        speed = MagnitudeVector(projectile->velocity);
        GenerateQuaternion(axis, &rot, -angle);
        QuaternionMult(projectile->quaternion, &rot, &result);
        *(Vec4Words *)projectile->quaternion = result;
        QuaternionToSubMatrix(projectile->quaternion, projectile->orientation);
        projectile->velocity[0] = projectile->heading[0] * speed;
        projectile->velocity[1] = projectile->heading[1] * speed;
        projectile->velocity[2] = projectile->heading[2] * speed;
    }
}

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
void Projectile_DynamicCollideImpact(void *selfArg, void *hitArg, s32 damage, f32 force);
f32 Projectile_GetMass(void *projectile);

/* The plain projectile's class table (THING_VT_* slots). SmartProjectiles.c has the homing one. */
void *g_projectileVTable[17] = {
    Projectile_Init, Projectile_Release, Projectile_PreMove, Projectile_Move, Projectile_Draw,
    Projectile_GetMass, Projectile_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision
};

/* Resolves a projectile's collision with a surface or moving object: sticks to the other
 * object, detonates (spawning a hole slave/thing and a bullet hole decal), or bounces back
 * along the hit normal, depending on the projectile's behaviour type. */
void Projectile_DynamicCollisionCorrection(Projectile *self, CollisionInfo *hit)
{
    ThingParams holeParams __attribute__((aligned(16)));
    Struct64 selfMtx __attribute__((aligned(16)));
    Struct64 otherMtx __attribute__((aligned(16)));
    f32 decalMtx[4][4] __attribute__((aligned(16)));
    Vec4Words normal __attribute__((aligned(16)));
    Vec4Words rotQuat __attribute__((aligned(16)));
    Vec4Words axis __attribute__((aligned(16)));
    u32 color;
    PhysicalObject *other;
    u32 holeId;
    PhysicalObject *slave;
    f32 dot;
    f32 angle;
    f32 size;
    f32 pushDist;
    f32 sqMag;

    Thing_GetSource(self);
    if (self->flags & PROJECTILE_FLAG_REMOVE) {
        return;
    }
    if (self->flags & THING_FLAG_DISABLED) {
        return;
    }
    if (hit == NULL) {
        return;
    }
    self->hitCount = self->hitCount + 1;
    if (self->hitCount > PROJECTILE_MAX_HITS) {
        self->flags |= PROJECTILE_FLAG_REMOVE;
        return;
    }
    /* the normal pointing away from what it hit */
    if ((void *)hit->objectA == self) {
        other = (PhysicalObject *)hit->objectB;
        normal = *(Vec4Words *)hit->normal;
    } else {
        other = (PhysicalObject *)hit->objectB;
        ((f32 *)&normal)[0] = -hit->normal[0];
        ((f32 *)&normal)[1] = -hit->normal[1];
        ((f32 *)&normal)[2] = -hit->normal[2];
    }
    switch (self->type->hitMode) {
    case PROJECTILE_HIT_STICK:
        if (other != NULL) {
            /* become a slave of other, keeping the pose relative to it */
            selfMtx = *(Struct64 *)self->orientation;
            otherMtx = *(Struct64 *)other->orientation;
            TransposeSubMatrix(&otherMtx);
            MultiplySubMatrix(&otherMtx, &selfMtx, self->orientation);
            SubMatrixToQuaternion(self->orientation, self->quaternion);
            InverseXformVec(other->orientation, (u8 *)&selfMtx + 0x30 /* the old position row */, self->position);
            if (self->gridObject != NULL) {
                Grid_FreeObject(self->gridObject);
            }
            self->gridObject = NULL;
            self->slaveGroup = SLAVE_GROUP_STUCK;
            ThingManagerList_Remove(g_thingManager + THING_MANAGER_ACTIVE_LIST, self);
            ThingManagerList_Append((void **)&other->slaves, self);
            *(Vec4Words *)self->velocity = *(Vec4Words *)g_zeroVector;
        } else {
            self->flags |= PROJECTILE_FLAG_STUCK;
            *(Vec4Words *)self->velocity = *(Vec4Words *)g_zeroVector;
        }
        break;
    case PROJECTILE_HIT_EXPLODE:
    case PROJECTILE_HIT_EXPLODE_UNGRIDDED:
        holeId = self->type->hitEffect;
        if (holeId != 0) {
            dot = PSVECDotProduct(&normal, self->heading);
            switch (self->type->holeOrientation) {
            case 0:
                *(Vec4Words *)holeParams.quat = *(Vec4Words *)self->quaternion;
                break;
            case PROJECTILE_HOLE_ALONG_NORMAL:
                if (dot < (-0.97f)) {
                    f32 axis1[4] __attribute__((aligned(16))) = {0.0f, 1.0f, 0.0f, 0.0f};
                    GenerateQuaternion(axis1, &rotQuat, 3.1415927f);
                    QuaternionMult(&rotQuat, self->quaternion, holeParams.quat);
                } else {
                    angle = acos(dot);
                    PSVECCrossProduct(self->heading, &normal, &axis);
                    if (dot > 0.99f) {
                        axis = *(Vec4Words *)self->orientation;
                    } else {
                        sqMag = PSVECSquareMag((f32 *)&axis);
                        if (sqMag) {
                            PSVECNormalize((f32 *)&axis, (f32 *)&axis);
                        }
                    }
                    GenerateQuaternion(&axis, &rotQuat, angle);
                    QuaternionMult(&rotQuat, self->quaternion, holeParams.quat);
                }
                break;
            case PROJECTILE_HOLE_HALF_TURNED:
                if (dot < (-0.97f)) {
                    f32 axis2[4] __attribute__((aligned(16))) = {0.0f, 1.0f, 0.0f, 0.0f};
                    GenerateQuaternion(axis2, &rotQuat, 3.1415927f);
                    QuaternionMult(&rotQuat, self->quaternion, holeParams.quat);
                } else {
                    if (dot > 0.97f) {
                        angle = -1.5707964f;
                    } else {
                        angle = (f32)acos(dot) - 1.5707964f;
                    }
                    PSVECCrossProduct(self->heading, &normal, &axis);
                    if (dot > 0.99f) {
                        axis = *(Vec4Words *)self->orientation;
                    } else {
                        sqMag = PSVECSquareMag((f32 *)&axis);
                        if (sqMag) {
                            PSVECNormalize((f32 *)&axis, (f32 *)&axis);
                        }
                    }
                    GenerateQuaternion(&axis, &rotQuat, 2.0f * angle);
                    QuaternionMult(&rotQuat, self->quaternion, holeParams.quat);
                }
                break;
            }
            holeParams.type = holeId;
            ThingParams_InitMotion(&holeParams, self);
            if (other != NULL) {
                InverseXformVec(other->orientation, self->position, holeParams.pos);
                slave = ThingManager_DARYL_CreateSlave(1, &holeParams, 0xFF);
                if (slave != NULL) {
                    slave->slaveGroup = SLAVE_GROUP_STUCK;
                    ThingManagerList_Append((void **)&other->slaves, slave);
                }
            } else {
                *(Vec4Words *)holeParams.pos = *(Vec4Words *)self->position;
                ((f32 *)holeParams.pos)[0] = 0.5f * ((f32 *)&normal)[0] + ((f32 *)holeParams.pos)[0];
                ((f32 *)holeParams.pos)[1] = 0.5f * ((f32 *)&normal)[1] + ((f32 *)holeParams.pos)[1];
                ((f32 *)holeParams.pos)[2] = 0.5f * ((f32 *)&normal)[2] + ((f32 *)holeParams.pos)[2];
                ThingManager_DARYL_CreateThing(1, &holeParams);
            }
        }
        self->velocity[2] = self->velocity[1] = self->velocity[0] = 0.0f;
        /* a bullet hole where it hit the static world */
        if ((void *)hit->objectB == NULL && hit->surface != NULL &&
            self->type->decal != 0) {
            switch (hit->surface->decalMode) {
            case SURFACE_DECAL_ROTATED: {
                Vec4Words decalQuat __attribute__((aligned(16)));
                Vec4Words decalRot __attribute__((aligned(16)));
                Vec4Words decalAxis __attribute__((aligned(16)));
                dot = PSVECDotProduct(&normal, self->heading);
                if (dot < (-0.985f)) {
                    f32 axis3[4] __attribute__((aligned(16))) = {0.0f, 1.0f, 0.0f, 0.0f};
                    GenerateQuaternion(axis3, &decalRot, 3.1415927f);
                    QuaternionMult(&decalRot, self->quaternion, &decalQuat);
                } else {
                    angle = acos(dot);
                    PSVECCrossProduct(self->heading, &normal, &decalAxis);
                    if (dot > 0.99f) {
                        decalAxis = *(Vec4Words *)self->orientation;
                    } else {
                        sqMag = PSVECSquareMag((f32 *)&decalAxis);
                        if (sqMag) {
                            PSVECNormalize((f32 *)&decalAxis, (f32 *)&decalAxis);
                        }
                    }
                    GenerateQuaternion(&decalAxis, &decalRot, angle);
                    QuaternionMult(&decalRot, self->quaternion, &decalQuat);
                }
                QuaternionToSubMatrix(&decalQuat, decalMtx);
                decalMtx[3][0] = 0.5f * hit->normal[0] + hit->point[0];
                decalMtx[3][1] = 0.5f * hit->normal[1] + hit->point[1];
                decalMtx[3][2] = 0.5f * hit->normal[2] + hit->point[2];
                size = RandomAdd(self->type->decalSize, self->type->decalSizeSpread);
                angle = (f32)RandomAdd_s32(self->type->decalAngle, self->type->decalAngleSpread);
                color = *self->type->decalColor;
                BulletHole_AddSegment(decalMtx, self->type->decal, (u8 *)&color, (u32)angle, size);
                break;
            }
            case SURFACE_DECAL_NONE_1:
            case SURFACE_DECAL_NONE_2:
                break;
            }
        }
        LensFlare_Delete(self->lensFlare);
        Thing_Release(self);
        LightHolder_Delete(self->light);
        self->vtable = g_projectileVTable;
        self->flags |= THING_FLAG_NO_COLLIDE;
        break;
    case PROJECTILE_HIT_BOUNCE:
    case PROJECTILE_HIT_BOUNCE_UNGRIDDED:
        pushDist = 0.02f;
        self->position[0] = pushDist * ((f32 *)&normal)[0] + self->position[0];
        self->position[1] = pushDist * ((f32 *)&normal)[1] + self->position[1];
        self->position[2] = pushDist * ((f32 *)&normal)[2] + self->position[2];
        break;
    case PROJECTILE_HIT_NOTHING:
    case PROJECTILE_HIT_NOTHING_NO_COLLIDE:
        break;
    }
}
/* Applies a collision impact to a projectile: subtracts damage from its health and, if a contact normal is given, pushes its velocity along it (scaled by force / mass) and runs the collision correction. */
void Projectile_DynamicCollideImpact(void *selfArg, void *hitArg, s32 damage, f32 force) {
    Projectile *self = selfArg;
    CollisionInfo *hit = hitArg;
    f32 scale;
    self->health -= damage;
    if (hit != NULL) {
        scale = force / self->type->mass;
        self->velocity[0] = hit->normal[0] * scale + self->velocity[0];
        self->velocity[1] = hit->normal[1] * scale + self->velocity[1];
        self->velocity[2] = hit->normal[2] * scale + self->velocity[2];
        Projectile_DynamicCollisionCorrection(selfArg, hitArg);
    }
}

/* Returns the mass of the projectile's type. */
f32 Projectile_GetMass(void *projectile) {
    return ((Projectile *)projectile)->type->mass;
}

/* Returns 1 if the projectile's type lies in the address range [rangeStart, rangeEnd) (data being unloaded), else 0. */
s32 Projectile_Invalidate(void *projectile, u32 rangeStart, u32 rangeEnd) {
    u32 val = (u32)((Projectile *)projectile)->type;
    if (val >= rangeStart && val < rangeEnd) {
        return 1;
    }
    return 0;
}
