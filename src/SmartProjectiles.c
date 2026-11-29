/* SmartProjectile: homing projectiles that pick and track a target. */

#include "common.h"
#include "projectile.h"
#include "physical_object.h"

f32 MagnitudeVector();
f32 _fabs(f32);
s32 ThingManager_GetActiveCars(u32 *, s32);
extern u8 g_zeroVector[];
f64 atan2(f64, f64);
void *ThingManager_DARYL_CreateSlave();
void Thing_CollideWithForceBoxes(void *);
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
f64 acos(f64);
extern u32 g_iDeltaTimeMS;
f32 PSVECSquareDistance(f32 *a, f32 *b);
s32 Thing_GetSource(void *);
extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];
void QuaternionToSubMatrix(void *, void *);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void ThingManagerList_Append(void **, void *);
void RayHitsTerrain(s32 start, s32 end, s32 t, s32 hitInfo);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void SmartProjectileA_AquireTarget();
void InverseXformVec(void *, void *, void *);
void Projectile_Release(void *projArg);
void Projectile_MoveBase(Projectile *self);
u8 FloatsEqual(f32, f32, f32);
void Projectile_DynamicCollideImpact(void *selfArg, void *hitArg, s32 damage, f32 force);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

int GetAllTargets(u8 **out);
/* Picks the target inside the projectile's seeker cone (closest to its forward axis, outside min range, with clear line of sight) and stores it in the projectile, or NULL. */
void SmartProjectileA_AquireTarget(Projectile *self) {
    f32 hitPoint __attribute__((aligned(16)));
    f32 localPos[3] __attribute__((aligned(16)));
    PhysicalObject *targets[32];
    void *source;
    PhysicalObject **target;
    u32 count;
    u32 i;
    u32 bestIndex;
    f32 *targetCenter;
    f32 minRange;
    f32 angle;
    f32 distSq;
    f32 bestAngle;
    f32 zero;

    count = GetAllTargets((u8 **)targets);
    source = (void *)Thing_GetSource(self);
    bestAngle = 1.8e2f;
    zero = 1.0f;
    bestIndex = count;
    for (i = 0, target = targets; i < count; target++, i++) {
        distSq = PSVECSquareDistance(self->position, (*target)->position);
        targetCenter = ((f32 *(*)(PhysicalObject *))((void **)(*target)->vtable)[THING_VT_GET_ORIENTED_COLLISION])(*target);
        hitPoint = zero;
        if ((void *)*target != self && (void *)*target != source) {
            minRange = self->type->smart->minTargetRange;
            if (!(distSq < minRange * minRange) && !((s8 (*)(void *, void *, void *, s32))RayHitsTerrain)(self->position, targetCenter, &hitPoint, 0)) {
                /* in range and in sight */
                InverseXformVec(self->orientation, targetCenter, localPos);
                if (self->type->smart->seekBehind != 0) {
                    localPos[2] *= -1.0f;
                }
                distSq = localPos[2];
                if (!(distSq < 1.0f)) {
                    angle = atan2(Sqrt(localPos[0] * localPos[0] + localPos[1] * localPos[1]), distSq);
                    if (!(angle > 0.5f * (0.017453292f * self->type->smart->maxTargetAngle)) && angle < bestAngle) {
                        bestAngle = angle;
                        bestIndex = i;
                    }
                }
            }
        }
    }
    if (bestIndex < count) {
        self->homingTarget = targets[bestIndex];
    } else {
        self->homingTarget = NULL;
    }
}

s32 SmartProjectileA_PreMove(u8 *selfArg, f32 unused) {
    typedef struct { f32 v[4]; } __attribute__((aligned(16))) V4A;
    struct { V4A pos; Vec4Words quat, vel, offset; u32 type; struct Player *owner; f32 f0, f1; } p __attribute__((aligned(16)));
    struct { f32 point[4]; f32 normal[4]; Projectile *self; PhysicalObject *target; u32 surface; u8 pad[0x24]; } hit __attribute__((aligned(16)));
    PhysicalObject *cars[16];
    f32 v70[4];
    f32 v60[4];
    Vec4Words v50;
    Vec4Words v40;
    f32 v30[4];
    V4A v20;
    V4A v10;
    f32 speed;
    f32 ang;
    f32 k;
    f32 newSpeed;
    f32 dist;
    f32 t;
    f32 accel;
    f32 decel;
    f32 maxTurn;
    f32 zero;
    Projectile *self = (Projectile *)selfArg;
    SmartProjectileParams *params;
    PhysicalObject *slave;
    u32 n;
    u32 i;
    s8 found;

    speed = MagnitudeVector(self->velocity);
    PSVECCrossProduct(self->velocity, self->heading, v70);
    if (!FloatsEqual(MagnitudeVector(v70), 0.0f, 0.05f)) {
        k = 1.0f / speed;
        v30[0] = self->velocity[0] * k;
        v30[1] = self->velocity[1] * k;
        v30[2] = self->velocity[2] * k;
        ang = PSVECDotProduct(v30, self->heading);
        if (_fabs(ang) < 0.99f) {
            ang = acos(ang);
            PSVECCrossProduct(self->heading, v30, v60);
            GenerateQuaternion(v60, &v50, ang);
            QuaternionMult(&v50, self->quaternion, &v40);
            *(Vec4Words *)self->quaternion = v40;
            QuaternionToSubMatrix(self->quaternion, self->orientation);
        }
    }
    newSpeed = self->type->thrustSpeed * g_fDeltaTimeSec + speed;
    if (newSpeed > self->type->maxSpeed) {
        newSpeed = self->type->maxSpeed;
    }
    /* no steering until armed */
    self->armTimerMs -= (u16)g_iDeltaTimeMS;
    if (self->armTimerMs > 0) {
        self->armTimerMs = -1;
        return 0;
    }
    if (self->homingTarget != NULL) {
        params = self->type->smart;
        accel = params->turnAccel;
        decel = params->turnDecel;
        maxTurn = params->maxTurnRate;
        dist = Sqrt(PSVECSquareDistance(self->position, self->homingTarget->position));
        if (newSpeed) {
            t = dist / newSpeed;
        } else {
            t = 0.0f;
        }
        ((void (*)(PhysicalObject *, void *))((void **)self->homingTarget->vtable)[THING_VT_GET_TARGET_POS])(self->homingTarget, &v10);
        /* lead the target by the (damped, capped) flight time */
        if (t > 2.0f) {
            t = 0.3f * (t - 2.0f) + 2.0f;
        }
        if (t > 0.2f) {
            t = 0.2f;
        }
        v10.v[0] += self->homingTarget->velocity[0] * t;
        v10.v[1] += self->homingTarget->velocity[1] * t;
        v10.v[2] += self->homingTarget->velocity[2] * t;
        InverseXformVec(self->orientation, &v10, &v20);
        if (v20.v[2] < (zero = 0.0f)) {
            n = ThingManager_GetActiveCars((u32 *)cars, 0x10);
            found = 0;
            for (i = 0; i < n; i++) {
                if (cars[i] == self->homingTarget) {
                    found = 1;
                    break;
                }
            }
            if (found && dist < self->type->proximityRadius) {
                if (self->type->hitEffect != 0) {
                    p.type = self->type->hitEffect;
                    p.quat = *(Vec4Words *)self->quaternion;
                    p.owner = self->owner;
                    p.f0 = 0.0f;
                    p.f1 = 0.0f;
                    p.offset = *(Vec4Words *)g_zeroVector;
                    InverseXformVec(self->homingTarget->orientation, self->position, &p.pos);
                    slave = ThingManager_DARYL_CreateSlave(1, &p, 0xFF);
                    if (slave != NULL) {
                        slave->slaveGroup = 0;
                        ThingManagerList_Append((void **)&self->homingTarget->slaves, slave);
                    }
                }
                hit.self = self;
                hit.target = self->homingTarget;
                hit.surface = 0;
                *(Vec4Words *)hit.point = *(Vec4Words *)self->position;
                PSVECSubtract((s32)self->position, (s32)hit.target->position, hit.normal);
                ang = PSVECSquareMag(hit.normal);
                if (ang) {
                    PSVECNormalize(hit.normal, hit.normal);
                }
                ((void (*)(PhysicalObject *, void *, f32, u32))((void **)self->homingTarget->vtable)[THING_VT_DYNAMIC_COLLIDE_IMPACT])(self->homingTarget, &hit, 0.0f, self->type->damage);
                Projectile_Release(self);
                self->flags |= THING_FLAG_NO_COLLIDE;
            } else {
                self->homingTarget = NULL;
            }
        } else {
            if (dist > self->type->smart->closeRange) {
                /* far: accelerate the turn toward it */
                self->spinRateC = 0.8f;
                v20.v[0] /= v20.v[2];
                v20.v[1] /= v20.v[2];
                if (self->spinRateA * v20.v[0] < zero) {
                    self->spinRateA += g_fDeltaTimeSec * (decel * v20.v[0]);
                } else {
                    self->spinRateA += g_fDeltaTimeSec * (accel * v20.v[0]);
                }
                if (self->spinRateB * v20.v[1] > 0.0f) {
                    self->spinRateB += g_fDeltaTimeSec * (-decel * v20.v[1]);
                } else {
                    self->spinRateB += g_fDeltaTimeSec * (-accel * v20.v[1]);
                }
            } else if (v20.v[2] > zero) {
                f32 inv = 1.0f / v20.v[2];
                f32 turn = self->type->smart->closeTurnGain;
                /* close: turn in proportion to the offset */
                self->spinRateA = inv * (g_fDeltaTimeSec * (turn * v20.v[0]));
                self->spinRateB = inv * (g_fDeltaTimeSec * (-turn * v20.v[1]));
                self->spinRateC = zero;
            }
            if (self->spinRateA > maxTurn) {
                self->spinRateA = maxTurn;
            }
            if (self->spinRateA < -maxTurn) {
                self->spinRateA = -maxTurn;
            }
            if (self->spinRateB > maxTurn) {
                self->spinRateB = maxTurn;
            }
            if (self->spinRateB < -maxTurn) {
                self->spinRateB = -maxTurn;
            }
        }
    } else {
        self->spinRateA = self->spinRateB = self->spinRateC = 0.0f;
    }
    self->velocity[0] = self->heading[0] * newSpeed;
    self->velocity[1] = self->heading[1] * newSpeed;
    self->velocity[2] = self->heading[2] * newSpeed;
    return 1;
}
s32 SmartProjectileA_Move(void *self) {
    f32 quaternionB[4];
    f32 quaternionC[4];
    f32 quaternionA[4];
    f32 intermediateA[4];
    f32 intermediateB[4];
    Projectile *projectile = self;

    /* Apply three spin rotations to the projectile's orientation, then collide it. */
    Projectile_MoveBase(projectile);
    GenerateQuaternion(projectile->orientation[1], quaternionA, projectile->spinRateA * g_fDeltaTimeSec);
    GenerateQuaternion(projectile->orientation, quaternionB, projectile->spinRateB * g_fDeltaTimeSec);
    GenerateQuaternion(projectile->heading, quaternionC, projectile->spinRateC * g_fDeltaTimeSec);
    QuaternionMult(projectile->quaternion, quaternionA, intermediateA);
    QuaternionMult(quaternionB, intermediateA, intermediateB);
    QuaternionMult(quaternionC, intermediateB, projectile->quaternion);
    QuaternionToSubMatrix(projectile->quaternion, projectile->orientation);
    projectile->flags |= 0x80;             /* with the next: THING_FLAG_BOX_DIRTY */
    projectile->flags |= THING_FLAG_MOVED;
    Thing_CollideWithForceBoxes(projectile);
    return 1;
}
/* On collision, a homing projectile steers its heading toward the surface's
   direction (rotating its orientation quaternion) instead of bouncing, unless
   it has hit too many times (then it is flagged for removal). */
void SmartProjectileA_DynamicCollideImpact(Projectile *self, CollisionInfo *other, s32 collisionType, f32 speed) {
    f32 headingDot;
    f32 angle;
    Vec4Words deltaRot __attribute__((aligned(16)));
    Vec4Words newOrientation __attribute__((aligned(16)));
    Vec4Words axis __attribute__((aligned(16)));

    self->hitCount++;
    if (self->hitCount > PROJECTILE_MAX_HITS) {
        self->flags |= PROJECTILE_FLAG_REMOVE;
        return;
    }
    if (other != NULL && self->homingTarget != NULL &&
        (other->objectA == 0 || other->objectB == 0)) {
        headingDot = PSVECDotProduct((void *)other->normal, (void *)self->heading);
        if (headingDot > (-0.5f)) {
            speed = MagnitudeVector(self->velocity);
            angle = acos(headingDot);
            PSVECCrossProduct((void *)self->heading, (void *)other->normal, &axis);
            GenerateQuaternion(&axis, &deltaRot, angle - 1.5707964f);
            QuaternionMult(&deltaRot, (void *)self->quaternion, &newOrientation);
            *(Vec4Words *)self->quaternion = newOrientation;
            QuaternionToSubMatrix((void *)self->quaternion, (void *)self->orientation);
            self->velocity[0] = speed * self->heading[0];
            self->velocity[1] = speed * self->heading[1];
            self->velocity[2] = speed * self->heading[2];
            return;
        }
    }
    Projectile_DynamicCollideImpact(self, other, collisionType, speed);
}

typedef struct SeqPair8 { s32 a, b; } SeqPair8;
typedef struct SoundSeqDef {
    u32 baseDelay;
    u8 pad_04;
    u8 maxInstances;
    u16 randomRange;
} SoundSeqDef;
typedef struct SoundSeqParams {
    SeqPair8 pairA;
    SeqPair8 pairB;
    SoundSeqDef *def;
    s8 flag;
} SoundSeqParams;
typedef struct SoundSeqThing {
    u8 pad_00[0x10]; /* 0x10..0x50: 64-byte identity transform (overlaps pairA/pairB, overwritten below) */
    u8 pad_10[0x40 - 0x10];
    SeqPair8 pairA;
    SeqPair8 pairB;
    u8 pad_50[0x74 - 0x50];
    u32 flags;
    u8 pad_78[0xB0 - 0x78];
    SoundSeqDef *def;
    u8 pad_B4[0xC0 - 0xB4];
    u8 active;
    u8 pad_C1[3];
    s32 delay;
    struct SoundSeqThing *nextSeq; /* next sequence in the queue */
    f32 delayScale;
    s32 handles[4];
} SoundSeqThing;

void Projectile_Init();
void Projectile_Draw();
void Projectile_GetMass();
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
/* The homing projectile's class table: Projectile's with its own PreMove/Move/DynamicCollideImpact. */
void *g_smartProjectileAVTable[18] = {
    Projectile_Init, Projectile_Release, SmartProjectileA_PreMove, SmartProjectileA_Move,
    Projectile_Draw, Projectile_GetMass, SmartProjectileA_DynamicCollideImpact,
    Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo, Thing_SlaveTransform,
    Thing_GetSurfaceScript, Thing_GetNearestNavPoint, Thing_GetInverseLocalInertiaTensor,
    Thing_DynamicRotation, Thing_CollideWithRay, Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
