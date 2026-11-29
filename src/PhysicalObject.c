/* PhysicalObject: rigid-body motion, forces and collision response for physical objects and movers. */

#include "common.h"
#include "physical_object.h"
#include "collision.h"
#include "oriented_box.h"

f32 MagnitudeVector();
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
f32 _fabs(f32);
void SubMatrixToQuaternion(void *, void *);
typedef struct PhysHitInfo {
    f32 point[4];
    f32 normal[4];
    PhysicalObject *thing; /* 0x20 */
    s32 unk4;
    Surface *surface;      /* 0x28: what was hit */
    s32 unkC;
    u8 unk30[0x20];
} PhysHitInfo;
extern u8 g_zeroVector[];
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
void GetComponentOfVector(f32 *, f32 *);
void Gfx_AnimExtractKeyFrame();
f32 Distance_Plane(void *, void *);
extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];
typedef struct Struct64 {
    f64 d[8];
} Struct64;
void BuildOOB(s32, void *, void *);
void QuaternionToSubMatrix(void *, void *);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void *ThingManager_DARYL_CreateThing(s32, void *);
s8 Timer_Interrupt300();
void PhysicalObject_DynamicRotation(PhysicalObject *self, f32 dt);
s32 RayHitsTerrain_Aux3(s32, void *, s32, s32);
s32 Destructible_Init(void *self, void *params);
void Destructible_Release(void *self);
f32 GenerateSpinAngleFromQuaternion(f32 *, f32 *, f32 *);
int Destructible_Move(void *self);
void *Destructible_GetOrientedCollision(void *obj);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Writes the current animation keyframe position (x, y, z) of a mover into outPos. */
void Mover_GetTrackPos(u8 *moverArg, f32 *outPos) {
    struct {
        Vec4Words quat;
        f32 pos[4];
    } kf;
    PhysicalObject *mover = (PhysicalObject *)moverArg;
    Gfx_AnimExtractKeyFrame(mover->track, &kf, 1);
    outPos[0] = kf.pos[0];
    outPos[1] = kf.pos[1];
    outPos[2] = kf.pos[2];
}

/* Applies a force vector scaled by `scale` at world-space point `pos` to a physical
   object, accumulating both the linear force and the resulting torque about its centre. */
void PhysicalObject_ProcessForce(PhysicalObject *self, f32 *pos, f32 *force, f32 scale) {
    f32 pointVelocity[4] __attribute__((aligned(16)));
    f32 rotVelocity[4] __attribute__((aligned(16)));
    f32 leverArm[4] __attribute__((aligned(16)));
    f32 torque[4] __attribute__((aligned(16)));
    f32 velCopy[4] __attribute__((aligned(16)));
    f32 scaledForce[4] __attribute__((aligned(16)));

    *(Vec4Words *)velCopy = *(Vec4Words *)self->velocity;
    PSVECScale(force, scale, scaledForce);
    PSVECSubtract((s32)pos, (s32)self->position, leverArm);
    GetComponentOfVector(force, velCopy);
    PSVECCrossProduct(self->angularVelocity, leverArm, rotVelocity);
    PSVECAdd(self->velocity, rotVelocity, pointVelocity);
    PSVECCrossProduct(leverArm, scaledForce, torque);
    self->force[0] = self->force[0] + scaledForce[0];
    self->force[1] = self->force[1] + scaledForce[1];
    self->force[2] = self->force[2] + scaledForce[2];
    self->torque[0] = self->torque[0] + torque[0];
    self->torque[1] = self->torque[1] + torque[1];
    self->torque[2] = self->torque[2] + torque[2];
}

/* Sets up a rigid body: lifts it slightly off its spawn point, inits the destructible part,
   derives the body-space inverse inertia from the model's box or hull and its mass, converts
   the initial spin into angular momentum, and releases the object at once if it spawned
   inside the terrain. */
s32 PhysicalObject_Init(self, params)
PhysicalObject *self;
PhysicalObjectParams *params;
{
    f32 hitInfo[20] __attribute__((aligned(16)));
    PhysicsBox bounds;
    f32 localMomentum[4] __attribute__((aligned(16)));
    f32 localSpin[4] __attribute__((aligned(16)));
    f32 hitTime[4] __attribute__((aligned(16)));
    PhysicsHull *hull;
    PhysicsInfo *info;
    u32 i;
    u32 numVerts;
    f32 zero;
    params->position[1] += 0.2f;
    Destructible_Init(self, params);
    self->flags &= ~THING_FLAG_FROZEN;
    self->flags &= ~THING_FLAG_RELEASED;
    if (params->track != 0) self->trackTime = 1.0f + params->track->endTime;
    info = self->model->physics;
    switch (info->shape) {
    case PHYSICS_SHAPE_BOX:
        bounds = *info->box;
        self->invInertia[0] = 1.0f / (info->inertiaScale[0] * info->mass * (bounds.max[1] * bounds.max[1] + bounds.max[2] * bounds.max[2]));
        info = self->model->physics;
        self->invInertia[1] = 1.0f / (info->inertiaScale[1] * info->mass * (bounds.max[0] * bounds.max[0] + bounds.max[2] * bounds.max[2]));
        info = self->model->physics;
        self->invInertia[2] = 1.0f / (info->inertiaScale[2] * info->mass * (bounds.max[0] * bounds.max[0] + bounds.max[1] * bounds.max[1]));
        break;
    case PHYSICS_SHAPE_HULL: case PHYSICS_SHAPE_HULL_ALT:
        hull = info->hull;
        bounds.min[2] = bounds.min[1] = bounds.min[0] = 9999.9f;
        bounds.max[2] = bounds.max[1] = bounds.max[0] = -9999.9f;
        numVerts = hull->numVerts;
        for (i = 0; i < numVerts; i++) {
            if (bounds.min[0] > hull->verts[i][0]) bounds.min[0] = hull->verts[i][0];
            if (bounds.min[1] > hull->verts[i][1]) bounds.min[1] = hull->verts[i][1];
            if (bounds.min[2] > hull->verts[i][2]) bounds.min[2] = hull->verts[i][2];
            if (bounds.max[0] < hull->verts[i][0]) bounds.max[0] = hull->verts[i][0];
            if (bounds.max[1] < hull->verts[i][1]) bounds.max[1] = hull->verts[i][1];
            if (bounds.max[2] < hull->verts[i][2]) bounds.max[2] = hull->verts[i][2];
        }
        info = self->model->physics;
        self->invInertia[0] = 1.0f / (info->inertiaScale[0] * info->mass * (bounds.max[1] * bounds.max[1] + bounds.max[2] * bounds.max[2]));
        info = self->model->physics;
        self->invInertia[1] = 1.0f / (info->inertiaScale[1] * info->mass * (bounds.max[0] * bounds.max[0] + bounds.max[2] * bounds.max[2]));
        info = self->model->physics;
        self->invInertia[2] = 1.0f / (info->inertiaScale[2] * info->mass * (bounds.max[0] * bounds.max[0] + bounds.max[1] * bounds.max[1]));
        break;
    }
    zero = 0.0f; /* a variable, not a literal: keeps the original register order */
    if (params->angularVelocity[0] != zero || params->angularVelocity[1] != zero || params->angularVelocity[2] != zero) {
        InverseXformVecOrientation(self->orientation, params->angularVelocity, localSpin);
        localMomentum[0] = localSpin[0] / self->invInertia[0];
        localMomentum[1] = localSpin[1] / self->invInertia[1];
        localMomentum[2] = localSpin[2] / self->invInertia[2];
        XformVecOrientation(self->orientation, localMomentum, self->angularMomentum);
    }
    if (!(self->flags & (THING_FLAG_NO_TERRAIN | THING_FLAG_NO_COLLIDE))) {
        hitTime[0] = 1.0f;
        if ((s8)Thing_HitsTerrain(self, hitTime, hitInfo) != 0 && zero == hitTime[0]) {
            void **vtable = self->vtable;
            ((void (*)(PhysicalObject *, void **))vtable[THING_VT_RELEASE])(self, vtable);
        }
    }
    return 1;
}

/* Initializes a Mover by running the base PhysicalObject initializer. */
void Mover_Init(void) {
    PhysicalObject_Init();
}

/* Integrates one frame of force and torque: updates velocity and angular momentum, clears the accumulators and recomputes the world-space angular velocity. */
void PhysicalObject_IntegrateNonLateral(PhysicalObject *self) {
    f32 angVelBody[3];
    f32 momentumBody[4];
    f32 dtOverMass = g_fDeltaTimeSec / self->model->physics->mass;
    self->velocity[0] = dtOverMass * self->force[0] + self->velocity[0];
    self->velocity[1] = dtOverMass * self->force[1] + self->velocity[1];
    self->velocity[2] = dtOverMass * self->force[2] + self->velocity[2];
    self->angularMomentum[0] = g_fDeltaTimeSec * self->torque[0] + self->angularMomentum[0];
    self->angularMomentum[1] = g_fDeltaTimeSec * self->torque[1] + self->angularMomentum[1];
    self->angularMomentum[2] = g_fDeltaTimeSec * self->torque[2] + self->angularMomentum[2];
    *(Vec4Words *)self->torque = *(Vec4Words *)g_zeroVector;
    *(Vec4Words *)self->force = *(Vec4Words *)self->torque;
    InverseXformVecOrientation(self->orientation, self->angularMomentum, momentumBody);
    angVelBody[0] = self->invInertia[0] * momentumBody[0];
    angVelBody[1] = self->invInertia[1] * momentumBody[1];
    angVelBody[2] = self->invInertia[2] * momentumBody[2];
    XformVecOrientation(self->orientation, angVelBody, self->angularVelocity);
}

s32 PhysicalObject_PreMove(PhysicalObject *self) {
    f32 v48[4];
    f32 v38[4];
    f32 v28[4];
    f32 v18[4];
    f32 v8[4];
    f32 m;
    if (!(self->flags & THING_FLAG_FROZEN)) {
        *(Vec4Words *)self->torque = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)self->force = *(Vec4Words *)self->torque;
        self->force[1] = self->force[1] + self->model->physics->gravityScale * self->model->physics->mass;
        m = self->model->physics->torqueScale;
        InverseXformVecOrientation(self->orientation, self->angularMomentum, v28);
        v38[0] = self->invInertia[0] * v28[0];
        v38[1] = self->invInertia[1] * v28[1];
        v38[2] = self->invInertia[2] * v28[2];
        XformVecOrientation(self->orientation, v38, v48);
        self->torque[0] = -m * v48[0] + self->torque[0];
        self->torque[1] = -m * v48[1] + self->torque[1];
        self->torque[2] = -m * v48[2] + self->torque[2];
        {
            f32 inv = g_fDeltaTimeSec / self->model->physics->mass;
            self->velocity[0] = inv * self->force[0] + self->velocity[0];
            self->velocity[1] = inv * self->force[1] + self->velocity[1];
            self->velocity[2] = inv * self->force[2] + self->velocity[2];
        }
        self->angularMomentum[0] = g_fDeltaTimeSec * self->torque[0] + self->angularMomentum[0];
        self->angularMomentum[1] = g_fDeltaTimeSec * self->torque[1] + self->angularMomentum[1];
        self->angularMomentum[2] = g_fDeltaTimeSec * self->torque[2] + self->angularMomentum[2];
        *(Vec4Words *)self->torque = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)self->force = *(Vec4Words *)self->torque;
        InverseXformVecOrientation(self->orientation, self->angularMomentum, v8);
        v18[0] = self->invInertia[0] * v8[0];
        v18[1] = self->invInertia[1] * v8[1];
        v18[2] = self->invInertia[2] * v8[2];
        XformVecOrientation(self->orientation, v18, self->angularVelocity);
    }
    return 1;
}

/* Integrates a physical object's motion over the frame in sub-steps: moves it, resolves
   terrain collisions with an impulse response, and falls through to Destructible_Move. */
u8 PhysicalObject_Move(PhysicalObject *self) {
    f32 stepDt;
    f32 torqueArm[4] __attribute__((aligned(16)));
    f32 negVel[4] __attribute__((aligned(16)));
    f32 contactOffset[4] __attribute__((aligned(16)));
    f32 contactTorque[4] __attribute__((aligned(16)));
    f32 worldInvInertiaTorque[4] __attribute__((aligned(16)));
    f32 invInertia[4] __attribute__((aligned(16)));
    f32 localTorque[4] __attribute__((aligned(16)));
    f32 scaledTorque[4] __attribute__((aligned(16)));
    PhysHitInfo hi __attribute__((aligned(16)));
    f32 approachSpeed, f30, elapsed, invMass, restitutionA, restitutionB, friction;
    f32 *normal;
    void **vtbl;
    u32 iter;
    s32 hit;
    f32 x, y, z, w, scale, len;

    if (!(self->flags & (THING_FLAG_FROZEN | 0x4 | 0x1))) {
        elapsed = 0.0f;
        iter = 0;
        if (Timer_Interrupt300()) {
            x = self->quaternion[0] * self->quaternion[0];
            y = self->quaternion[1] * self->quaternion[1];
            z = self->quaternion[2] * self->quaternion[2];
            w = self->quaternion[3] * self->quaternion[3];
            len = Sqrt(w + (z + (x + y)));
            scale = 1.0f / len;
            self->quaternion[0] = self->quaternion[0] * scale;
            self->quaternion[1] = self->quaternion[1] * scale;
            self->quaternion[2] = self->quaternion[2] * scale;
            self->quaternion[3] = self->quaternion[3] * scale;
        }
        normal = hi.normal;
        f30 = 0.0f;
        for (;;) {
            stepDt = g_fDeltaTimeSec - elapsed;
            hit = Thing_HitsTerrain(self, &stepDt, &hi);
            self->position[0] = self->velocity[0] * stepDt + self->position[0];
            self->position[1] = self->velocity[1] * stepDt + self->position[1];
            self->position[2] = self->velocity[2] * stepDt + self->position[2];
            self->flags |= THING_FLAG_MOVED;
            vtbl = self->vtable;
            ((void (*)(PhysicalObject *, void **, f32))vtbl[THING_VT_DYNAMIC_ROTATION])(self, vtbl, stepDt);
            hi.thing = self;
            hi.unk4 = 0;
            if (f30 == stepDt) {
                vtbl = self->vtable;
                ((void (*)(PhysicalObject *, void **))vtbl[THING_VT_RELEASE])(self, vtbl);
                return 0;
            }
            if ((s8)hit) {
                vtbl = self->vtable;
                invMass = 1.0f / ((f32 (*)(PhysicalObject *, void **))vtbl[THING_VT_GET_MASS])(self, vtbl);
                approachSpeed = PSVECDotProduct(normal, hi.thing->velocity);
                vtbl = hi.thing->vtable;
                restitutionA = ((Surface *(*)(PhysicalObject *, void **))vtbl[THING_VT_GET_SURFACE_SCRIPT])(hi.thing, vtbl)->bounce;
                restitutionB = hi.surface->bounce;
                vtbl = hi.thing->vtable;
                friction = 0.3f * hi.surface->grip * ((Surface *(*)(PhysicalObject *, void **))vtbl[THING_VT_GET_SURFACE_SCRIPT])(hi.thing, vtbl)->grip;
                negVel[0] = -self->velocity[0];
                negVel[1] = -self->velocity[1];
                negVel[2] = -self->velocity[2];
                if (PSVECSquareMag(negVel) > 0.0f) {
                    if (friction > 1.0f) {
                        friction = 1.0f;
                    }
                    if (PSVECSquareMag(negVel)) {
                        PSVECNormalize(negVel, negVel);
                    }
                    normal[0] = (1.0f - friction) * normal[0] + friction * negVel[0];
                    normal[1] = (1.0f - friction) * normal[1] + friction * negVel[1];
                    normal[2] = (1.0f - friction) * normal[2] + friction * negVel[2];
                    if (PSVECSquareMag(normal)) {
                        PSVECNormalize(normal, normal);
                    }
                }
                ((void (*)(f32 *, f32 *, f32 *))PSVECSubtract)(hi.point, hi.thing->position, contactOffset);
                PSVECCrossProduct(contactOffset, normal, contactTorque);
                vtbl = hi.thing->vtable;
                ((void (*)(PhysicalObject *, f32 *))vtbl[THING_VT_GET_INVERSE_LOCAL_INERTIA_TENSOR])(hi.thing, invInertia);
                InverseXformVecOrientation(hi.thing->orientation, contactTorque, localTorque);
                scaledTorque[0] = invInertia[0] * localTorque[0];
                scaledTorque[1] = invInertia[1] * localTorque[1];
                scaledTorque[2] = invInertia[2] * localTorque[2];
                XformVecOrientation(hi.thing->orientation, scaledTorque, worldInvInertiaTorque);
                PSVECCrossProduct(worldInvInertiaTorque, contactOffset, torqueArm);
                friction = PSVECDotProduct(torqueArm, normal);
                friction = invMass * PSVECDotProduct(normal, normal) + friction;
                self->position[0] = 0.03f * normal[0] + self->position[0];
                self->position[1] = 0.03f * normal[1] + self->position[1];
                self->position[2] = 0.03f * normal[2] + self->position[2];
                vtbl = self->vtable;
                ((void (*)(PhysicalObject *, f32 *, s32, f32))vtbl[THING_VT_DYNAMIC_COLLIDE_IMPACT])(self, hi.point, 0, (approachSpeed * -(restitutionA * restitutionB + 1.0f)) / friction);
            }
            if (self->flags & THING_FLAG_DISABLED) {
                elapsed = g_fDeltaTimeSec;
            }
            if (iter++ > 6) {
                elapsed = g_fDeltaTimeSec;
            }
            elapsed += stepDt;
            if (!(elapsed < g_fDeltaTimeSec)) {
                break;
            }
        }
    }
    return Destructible_Move(self);
}


/* Mover flag: follow the track by velocity (so it pushes things) instead of snapping to it. */
#define MOVER_FLAG_VELOCITY_DRIVEN 0x4

/* Advances a mover's keyframe animation by the frame time, looping it, and derives
   linear and angular velocity from the change in pose (or snaps the pose when the
   mover isn't velocity-driven). Returns 1. */
s32 Mover_PreMove(PhysicalObject *mover) {
    Struct64 prevRot __attribute__((aligned(16)));
    f32 deltaRot[4][4];
    f32 newRot[4][4];
    struct {
        Vec4Words quat;
        f32 pos[4];
    } loopKey;
    struct {
        Vec4Words quat;
        f32 pos[4];
    } curKey;
    struct { f32 x, y, z, w; } newPos __attribute__((aligned(16)));
    Vec4Words newQuat;
    Vec4Words deltaQuat;
    f32 spin;
    PhysicsTrack *anim;

    if ((mover->flags & THING_FLAG_TRACK_PAUSED) == 0) {
        mover->trackTime += mover->trackSpeed * g_fDeltaTimeSec;
        anim = mover->track;
        if (mover->trackTime > anim->endTime) {
            mover->trackTime -= anim->endTime - anim->startTime;
            Gfx_AnimExtractKeyFrame(mover->track, &loopKey, mover->track->startTime, 1);
            mover->position[0] = loopKey.pos[0];
            mover->position[1] = loopKey.pos[1];
            mover->position[2] = loopKey.pos[2];
        }
        Gfx_AnimExtractKeyFrame(mover->track, &curKey, mover->trackTime, 1);
        newQuat = curKey.quat;
        newPos.x = curKey.pos[0];
        newPos.y = curKey.pos[1];
        newPos.z = curKey.pos[2];
        if (mover->flags & MOVER_FLAG_VELOCITY_DRIVEN) {
            mover->velocity[0] = (newPos.x - mover->position[0]) / g_fDeltaTimeSec;
            mover->velocity[1] = (newPos.y - mover->position[1]) / g_fDeltaTimeSec;
            mover->velocity[2] = (newPos.z - mover->position[2]) / g_fDeltaTimeSec;
            prevRot = *(Struct64 *)mover->orientation;
            *(Vec4Words *)mover->trackQuaternion = newQuat;
            QuaternionToSubMatrix(&newQuat, newRot);
            TransposeSubMatrix(&prevRot);
            MultiplySubMatrix(&prevRot, newRot, deltaRot);
            SubMatrixToQuaternion(deltaRot, &deltaQuat);
            GenerateSpinAngleFromQuaternion((f32 *)&deltaQuat, mover->angularVelocity, &spin);
            spin /= g_fDeltaTimeSec;
            mover->angularVelocity[0] *= spin;
            mover->angularVelocity[1] *= spin;
            mover->angularVelocity[2] *= spin;
        } else {
            QuaternionToSubMatrix(&newQuat, mover->orientation);
            *(Vec4Words *)mover->position = *(Vec4Words *)&newPos;
            *(Vec4Words *)mover->quaternion = newQuat;
            *(Vec4Words *)mover->trackQuaternion = newQuat;
        }
        mover->flags &= ~THING_FLAG_ROTATION_VALID;
    } else {
        *(Vec4Words *)mover->velocity = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)mover->trackQuaternion = *(Vec4Words *)mover->quaternion;
        *(Vec4Words *)mover->angularVelocity = *(Vec4Words *)g_zeroVector;
    }
    return 1;
}

s8 OBoxHitsTerrainAndObjectsZeroTime(void *, void *, s32);
/* Applies a physical object's angular velocity for dt: builds the rotated
 * orientation, and (for box-shaped collision) sweeps each OBB corner against
 * the terrain, applying a collision impulse on a hit, then commits the new
 * orientation if the rotated box is free of collisions. */
void PhysicalObject_DynamicRotation(PhysicalObject *self, f32 dt) {
    typedef struct { f32 v[4]; } __attribute__((aligned(16))) V4A;
    typedef struct { f32 m[4][4]; } __attribute__((aligned(16))) M44A;
    typedef struct { s32 w[4]; } Q4;
    typedef struct { f32 pt[4]; f32 n[4]; u8 pad[8]; u8 *mat; u8 pad2[0x24]; } HitInfo;
    f32 timeLeft;
    V4A worldAngVel;
    V4A deltaQuat;
    Q4 newQuat;
    V4A axis;
    V4A cornerVel;
    f32 scaledLocalOmega[4];
    f32 localOmega[4];
    f32 torqueImpulse[4];
    f32 rxnLocal[4];
    f32 invInertiaRxn[4];
    f32 invInertiaWorld[4];
    f32 invInertiaLocal[4];
    f32 rxn[4];
    Vec4Words velCopy;
    f32 r[4];
    f32 impulse[4];
    f32 scaledLocalOmega2[4];
    f32 localOmega2[4];
    HitInfo hit;
    M44A newMatrix;
    ThingBoundsData obb;
    f32 angSpeed;
    f32 eps;
    f32 j;
    f32 k;
    f32 mass;
    f32 dot;
    f32 friction;
    s8 hitFound;
    s32 geom;
    u8 *col;
    u8 *cp;
    u8 *pts;
    f32 *normal;
    u32 i;

    timeLeft = dt;
    if (self->flags & THING_FLAG_FROZEN) {
        return;
    }
    if (self->flags & THING_FLAG_DISABLED) {
        return;
    }
    InverseXformVecOrientation(self->orientation, self->angularMomentum, localOmega);
    scaledLocalOmega[0] = self->invInertia[0] * localOmega[0];
    scaledLocalOmega[1] = self->invInertia[1] * localOmega[1];
    scaledLocalOmega[2] = self->invInertia[2] * localOmega[2];
    XformVecOrientation(self->orientation, scaledLocalOmega, &worldAngVel);
    axis = worldAngVel;
    angSpeed = MagnitudeVector(&axis);
    if (angSpeed > 0.0001f) {
        axis.v[0] /= angSpeed;
        axis.v[1] /= angSpeed;
        axis.v[2] /= angSpeed;
    }
    GenerateQuaternion(&axis, &deltaQuat, angSpeed * timeLeft);
    QuaternionMult(&deltaQuat, self->quaternion, &newQuat);
    QuaternionToSubMatrix(&newQuat, &newMatrix);
    newMatrix.m[3][0] = self->position[0];
    newMatrix.m[3][1] = self->position[1];
    newMatrix.m[3][2] = self->position[2];
    if (self->flags & THING_FLAG_NO_COLLIDE) {
        *(Q4 *)self->quaternion = newQuat;
        *(M44A *)self->orientation = newMatrix;
        return;
    }
    switch (self->model->physics->shape) {
    case PHYSICS_SHAPE_BOX:
        geom = (s32)self->model->physics->box;
        col = Destructible_GetOrientedCollision(self);
        obb.inUse = 1;
        BuildOOB(geom, &newMatrix, &obb);
        eps = 5.0e-5f;
        /* byte cursors over the old and new boxes; +0x10 is the current corner (typed corner cursors change the code) */
        cp = col;
        pts = (u8 *)&obb;
        normal = hit.n;
        for (i = 0; i < 8; i++) {
            if (timeLeft > eps) {
                hitFound = 0;
                cornerVel.v[0] = (*(f32 *)(pts + 0x10) - *(f32 *)(cp + 0x10)) / dt;
                cornerVel.v[1] = (*(f32 *)(pts + 0x14) - *(f32 *)(cp + 0x14)) / dt;
                cornerVel.v[2] = (*(f32 *)(pts + 0x18) - *(f32 *)(cp + 0x18)) / dt;
                self->flags |= THING_FLAG_NO_COLLIDE; /* don't hit itself */
                if (!(self->flags & THING_FLAG_NO_TERRAIN)) {
                    hitFound = ((s8 (*)(void *, void *, void *, void *))RayHitsTerrain_Aux3)(cp + 0x10, &cornerVel, &timeLeft, &hit);
                }
                self->flags &= ~THING_FLAG_NO_COLLIDE;
                if (hitFound) {
                    friction = ((Surface *)hit.mat)->bounce;
                    velCopy = *(Vec4Words *)&cornerVel;
                    ((void (*)(void *, void *, void *))PSVECSubtract)(hit.pt, self->position, r);
                    j = -(friction * ((Surface *)self->model->physics->surfaceScript)->bounce + 1.0f) * PSVECDotProduct(&velCopy, normal);
                    PSVECCrossProduct(r, normal, rxn);
                    InverseXformVecOrientation(self->orientation, rxn, invInertiaRxn);
                    rxnLocal[0] = self->invInertia[0] * invInertiaRxn[0];
                    rxnLocal[1] = self->invInertia[1] * invInertiaRxn[1];
                    rxnLocal[2] = self->invInertia[2] * invInertiaRxn[2];
                    XformVecOrientation(self->orientation, rxnLocal, invInertiaLocal);
                    PSVECCrossProduct(invInertiaLocal, r, invInertiaWorld);
                    dot = PSVECDotProduct(invInertiaWorld, normal);
                    mass = self->model->physics->mass;
                    k = j / (1.0f / mass + dot);
                    impulse[0] = k * normal[0];
                    impulse[1] = k * normal[1];
                    impulse[2] = k * normal[2];
                    self->velocity[0] += impulse[0] / mass;
                    self->velocity[1] += impulse[1] / self->model->physics->mass;
                    self->velocity[2] += impulse[2] / self->model->physics->mass;
                    self->position[0] += 0.03f * normal[0];
                    self->position[1] += 0.03f * normal[1];
                    self->position[2] += 0.03f * normal[2];
                    PSVECCrossProduct(r, impulse, torqueImpulse);
                    self->angularMomentum[0] += torqueImpulse[0];
                    self->angularMomentum[1] += torqueImpulse[1];
                    self->angularMomentum[2] += torqueImpulse[2];
                    InverseXformVecOrientation(self->orientation, self->angularMomentum, localOmega2);
                    scaledLocalOmega2[0] = self->invInertia[0] * localOmega2[0];
                    scaledLocalOmega2[1] = self->invInertia[1] * localOmega2[1];
                    scaledLocalOmega2[2] = self->invInertia[2] * localOmega2[2];
                    XformVecOrientation(self->orientation, scaledLocalOmega2, self->angularVelocity);
                }
            }
            cp += 0x10;
            pts += 0x10;
        }
        if (!OBoxHitsTerrainAndObjectsZeroTime(&obb, self, 0)) {
            *(Q4 *)self->quaternion = newQuat;
            *(M44A *)self->orientation = newMatrix;
            *(ThingBoundsData *)self->boxHolder = obb;
            ((OrientedBox *)self->boxHolder)->axes[0] = &self->orientation[8];
            ((OrientedBox *)self->boxHolder)->axes[1] = self->orientation;
            ((OrientedBox *)self->boxHolder)->axes[2] = &self->orientation[4];
            self->flags &= ~THING_FLAG_BOX_DIRTY;
        }
        break;
    case PHYSICS_SHAPE_HULL:
    case PHYSICS_SHAPE_HULL_ALT:
        break;
    }
}

/* Rebuilds the object's orientation matrix from its quaternion when it is dirty. */
void Mover_DynamicRotation(PhysicalObject *object) {
    Vec4Words quaternion __attribute__((aligned(16)));
    f32 matrix[4][4] __attribute__((aligned(16)));
    if (!(object->flags & THING_FLAG_ROTATION_VALID)) {
        object->flags |= THING_FLAG_ROTATION_VALID;
        quaternion = *(Vec4Words *)object->trackQuaternion;
        QuaternionToSubMatrix(&quaternion, matrix);
        matrix[3][0] = object->position[0];
        matrix[3][1] = object->position[1];
        matrix[3][2] = object->position[2];
        *(Vec4Words *)(object->quaternion) = quaternion;
        *(Struct64 *)object->orientation = *(Struct64 *)matrix;
    }
}

static const Vec4Words s_zeroVec = {0, 0, 0, 0};
/* Applies a collision impulse (magnitude impulseMag along the hit normal) to a
 * physical object: changes its linear velocity and angular momentum, clamps
 * the spin, and when the object lands nearly at rest on a static surface,
 * spawns a debris thing and releases the destructible. */
void PhysicalObject_DynamicCollideImpact(PhysicalObject *self, CollisionInfo *hit, f32 impulseMag, f32 unused) {
    struct { Vec4Words a, z, c, b; u32 parent, u124, u128, u12c, u130; } spawn __attribute__((aligned(16)));
    Vec4Words normal;
    Vec4Words pos;
    Vec4Words accum;
    Vec4Words plane;
    f32 scaledNormal[4];
    f32 torque[4];
    f32 r[4];
    f32 localOmega[4];
    f32 scaledLocal[4];
    f32 scaledLocal2[4];
    f32 localOmega2[4];
    f32 scaledLocal3[4];
    f32 localOmega3[4];
    f32 scale;
    f32 total;
    f32 radius;
    f32 d;
    f32 w;
    f32 k;
    u32 flags;
    PhysicalObject *other;
    u32 i;
    PhysicsHull *data;

    normal = *(Vec4Words *)hit->normal;
    pos = *(Vec4Words *)hit->point;
    flags = self->flags;
    scale = impulseMag / self->model->physics->mass;
    if (flags & THING_FLAG_DISABLED) {
        return;
    }
    if ((flags & THING_FLAG_CAN_SETTLE) && ((f32 *)&normal)[1] > 0.9f && _fabs(scale) < 2.0f) {
        other = (PhysicalObject *)hit->objectB;
        if (other == NULL || (other->flags & THING_FLAG_FROZEN)) {
            total = 0.0f;
            accum = s_zeroVec;
            Create_Plane(&plane, &normal, hit->point);
            switch (self->model->physics->shape) {
            case PHYSICS_SHAPE_BOX:
                radius = 0.15f;
                for (i = 0; i < 8; i++) {
                    d = Distance_Plane(&plane, ((OrientedBox *)self->boxHolder)->corners[i]);
                    if (d < radius) {
                        w = (radius - d) / radius;
                        ((f32 *)&accum)[0] += ((OrientedBox *)self->boxHolder)->corners[i][0] * w;
                        ((f32 *)&accum)[1] += ((OrientedBox *)self->boxHolder)->corners[i][1] * w;
                        ((f32 *)&accum)[2] += ((OrientedBox *)self->boxHolder)->corners[i][2] * w;
                        total += w;
                    }
                }
                break;
            case PHYSICS_SHAPE_HULL:
            case PHYSICS_SHAPE_HULL_ALT:
                data = self->model->physics->hull;
                radius = 0.15f;
                for (i = 0; i < data->numVerts; i++) {
                    d = Distance_Plane(&plane, ((f32 (*)[4])self->hullHolder)[i]);
                    if (d < radius) {
                        w = (radius - d) / radius;
                        ((f32 *)&accum)[0] += w * ((f32 (*)[4])self->hullHolder)[i][0];
                        ((f32 *)&accum)[1] += w * ((f32 (*)[4])self->hullHolder)[i][1];
                        ((f32 *)&accum)[2] += w * ((f32 (*)[4])self->hullHolder)[i][2];
                        total += w;
                    }
                }
                break;
            }
            if (total >= 3.0f) {
                ProjectVectorToNormal(hit->normal, self->angularMomentum);
                InverseXformVecOrientation(self->orientation, self->angularMomentum, localOmega2);
                scaledLocal2[0] = self->invInertia[0] * localOmega2[0];
                scaledLocal2[1] = self->invInertia[1] * localOmega2[1];
                scaledLocal2[2] = self->invInertia[2] * localOmega2[2];
                XformVecOrientation(self->orientation, scaledLocal2, self->angularVelocity);
                if (PSVECSquareMag((f32 *)self->angularVelocity) < 1.0f && PSVECSquareMag((f32 *)self) < 25.0f) {
                    spawn.a = *(Vec4Words *)self->position;
                    spawn.u130 = 0;
                    spawn.u12c = 0;
                    spawn.z = *(Vec4Words *)g_zeroVector;
                    spawn.parent = (u32)self->model;
                    spawn.b = *(Vec4Words *)self->quaternion;
                    spawn.c = *(Vec4Words *)self->angularVelocity;
                    ThingManager_DARYL_CreateThing(3, &spawn);
                    Destructible_Release(self);
                }
            }
        }
    }
    self->velocity[0] += ((f32 *)&normal)[0] * scale;
    self->velocity[1] += ((f32 *)&normal)[1] * scale;
    self->velocity[2] += ((f32 *)&normal)[2] * scale;
    PSVECSubtract((s32)&pos, (s32)self->position, r);
    PSVECScale((f32 *)&normal, impulseMag, scaledNormal);
    PSVECCrossProduct(r, scaledNormal, torque);
    self->angularMomentum[0] += torque[0];
    self->angularMomentum[1] += torque[1];
    self->angularMomentum[2] += torque[2];
    InverseXformVecOrientation(self->orientation, self->angularMomentum, localOmega);
    scaledLocal[0] = self->invInertia[0] * localOmega[0];
    scaledLocal[1] = self->invInertia[1] * localOmega[1];
    scaledLocal[2] = self->invInertia[2] * localOmega[2];
    if (PSVECSquareMag(scaledLocal) > 1.0e4f) {
        k = 1.0e2f / Sqrt();
        scaledLocal[0] *= k;
        scaledLocal[1] *= k;
        scaledLocal[2] *= k;
        localOmega[0] = scaledLocal[0] / self->invInertia[0];
        localOmega[1] = scaledLocal[1] / self->invInertia[1];
        localOmega[2] = scaledLocal[2] / self->invInertia[2];
        XformVecOrientation(self->orientation, localOmega, self->angularMomentum);
    }
    InverseXformVecOrientation(self->orientation, self->angularMomentum, localOmega3);
    scaledLocal3[0] = self->invInertia[0] * localOmega3[0];
    scaledLocal3[1] = self->invInertia[1] * localOmega3[1];
    scaledLocal3[2] = self->invInertia[2] * localOmega3[2];
    XformVecOrientation(self->orientation, scaledLocal3, self->angularVelocity);
}

/* Copies the object's inverse local inertia tensor (its diagonal) into out. */
void PhysicalObject_GetInverseLocalInertiaTensor(void *obj, void *out) {
    *(Vec4Words *)out = *(Vec4Words *)((PhysicalObject *)obj)->invInertia;
}

f32 PhysicalObject_CollideWithRay(PhysicalObject *self, void *rayOrigin, void *rayDirection, RayHitOutput *ray, f32 maxT) {
    f32 t;
    Vec4Words c __attribute__((aligned(16)));
    Vec4Words b __attribute__((aligned(16)));
    Vec4Words a __attribute__((aligned(16)));
    /* Test the physical object's collision model and calculate the hit point's velocity. */
    t = PhysicalProperties_CollideWithRay((void *)self->model->physics, self->orientation, rayOrigin, rayDirection, (void *)ray, maxT);
    if (ray != NULL && t < maxT) {
        a = *(Vec4Words *)self->angularVelocity;
        PSVECSubtract((s32)ray->position, (s32)self->position, &b);
        PSVECCrossProduct(&a, &b, &c);
        PSVECAdd(self->velocity, &c, ray->velocity);
    }
    return t;
}

void Destructible_Draw();
void Destructible_GetMass();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Destructible_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetTargetPos();
/* PhysicalObject method table (Thing vtable layout). */
void *g_physicalObjectVTable[17] = {
    PhysicalObject_Init, Destructible_Release, PhysicalObject_PreMove, PhysicalObject_Move,
    Destructible_Draw, Destructible_GetMass, PhysicalObject_DynamicCollideImpact,
    Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo, Thing_SlaveTransform,
    Destructible_GetSurfaceScript, Thing_GetNearestNavPoint,
    PhysicalObject_GetInverseLocalInertiaTensor, PhysicalObject_DynamicRotation,
    PhysicalObject_CollideWithRay, Thing_GetTargetPos, Destructible_GetOrientedCollision
};

void Destructible_DynamicCollideImpact();
void Thing_GetInverseLocalInertiaTensor();
/* Mover method table: PhysicalObject with a scripted track. */
void *g_moverVTable[17] = {
    Mover_Init, Destructible_Release, Mover_PreMove, Destructible_Move, Destructible_Draw,
    Destructible_GetMass, Destructible_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, Thing_SlaveTransform, Destructible_GetSurfaceScript,
    Thing_GetNearestNavPoint, Thing_GetInverseLocalInertiaTensor, Mover_DynamicRotation,
    PhysicalObject_CollideWithRay, Thing_GetTargetPos, Destructible_GetOrientedCollision
};
