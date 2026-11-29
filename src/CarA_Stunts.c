/* Drone: the drone car, followed by the suspension force code it shares with CarA. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "physical_object.h"
#include "player.h"
#include "collision.h"

#pragma use_lmw_stmw on

typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

/* A 16-byte vector copied as four words; f gives the float components. */
typedef union DroneVec4 {
    Vec4Words words;
    f32 f[4];
} DroneVec4;

extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];

void ProjectVectorToNormal(void *, void *);
s32 Thing_AddToGrid(void *, void *);
s32 RayHitsTerrain_Aux3();
s32 Thing_Init();
f32 MagnitudeVector();
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
f32 _fabs(f32);
void SubMatrixToQuaternion(void *, void *);
void PSVECNormalize(f32 *, f32 *);
void Thing_ProcessEndEvent();
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void Gfx_AnimExtractKeyFrame();
void Thing_Release();
void XformVec(void *, void *, void *);
void QuaternionToSubMatrix(void *, void *);
f32 PSVECSquareMag(f32 *a);

extern u32 g_iLastDeltaTimeMS;

void *LoadDataChunkFile(char *name);
void PhysicalObject_ProcessForce(void *self, void *pos, void *force, f32 scale);
f32 GenerateSpinAngleFromQuaternion(f32 *, f32 *, f32 *);
void TransposeSubMatrix(void *);
void MultiplySubMatrix(void *, void *, void *);
void PhysicalObject_IntegrateNonLateral(void *);
void PhysicalObject_DynamicRotation();

typedef struct CameraOrientationInfo {
    u8 pad_00[0x30];
    f32 vecX;
    f32 vecY;
    f32 vecZ;
    u8 pad_3C[0x84 - 0x3C];
    s32 orientationPtr;
    s32 valid;
    f32 weight;
} CameraOrientationInfo;

/* Fills a camera-orientation info block: points it at the drone's orientation data (drone + 0x154) and sets its vector and weight values. */
void Drone_GetCameraOrientationInfo(s32 drone, s32 unused, CameraOrientationInfo *info) {
    f32 val1;
    f32 val0;
    s32 valid = 1;
    info->valid = valid;
    val0 = 1.0f;
    info->orientationPtr = drone + 0x154;
    val1 = 0.0f;
    info->weight = val0;
    info->vecX = val1;
    info->vecY = val0;
    info->vecZ = val1;
}

typedef struct DroneBounds {
    f32 v[12];
} __attribute__((aligned(16))) DroneBounds;

/* Loaded data chunk of the drone. */
typedef struct DroneChunk {
    u8 pad00[8];
    f32 scale;
} DroneChunk;

/* Per-type drone info (kind 0 = physical body). */
typedef struct DroneInfo {
    f32 inertiaX;
    f32 inertiaY;
    f32 inertiaZ;
    u8 pad0c[4];
    u8 kind;
    u8 pad11[3];
    s32 flags;
    u8 pad18[8];
    f32 mass;
    u8 pad24[8];
    f32 angularDrag;        /* 0x2C */
    u8 pad30[0x14];
    DroneBounds *bounds;
} DroneInfo;

typedef struct DroneDef {
    u8 pad00[0x10];
    DroneInfo *info;
} DroneDef;

/* Spawn parameters passed to Drone_Init. */
typedef struct DroneParams {
    Vec4Words position;
    u8 pad10[0x20];
    Vec4Words rotation;
    DroneDef *def;
} DroneParams;

typedef struct Drone {
    f32 velocity[4];        /* 0x00 */
    union {
        u8 matrix[0x30];    /* 0x10: rotation rows */
        struct {
            f32 right[4];   /* 0x10 */
            f32 up[4];      /* 0x20 */
            f32 forward[4]; /* 0x30 */
        };
    };
    Vec4Words position;
    Vec4Words rotation;
    u8 pad60[0x10];
    f32 boundsExtent;
    u32 flags;
    s32 infoFlags;
    u8 pad7c[4];
    s16 active;
    u8 pad82[0x12];
    Player *player;         /* 0x94: its driver, NULL if none */
    u8 pad98[0x28];
    DroneDef *def;
    u8 pad_c4[0x10];
    DroneChunk *dataChunk;
    u8 pad_d8[8];
    Vec4Words dynamicRotation; /* 0xE0: quaternion it turns to in DRONE_MODE_DYNAMIC */
    DroneVec4 force;        /* 0xF0: accumulated this frame */
    DroneVec4 torque;       /* 0x100: accumulated this frame */
    DroneVec4 angularMomentum; /* 0x110 */
    f32 invInertiaX;
    f32 invInertiaY;
    f32 invInertiaZ;
    u8 pad_12c[4];
    DroneVec4 angularVelocity; /* 0x130 */
    f32 compression[4];     /* 0x140: per wheel, last frame */
    u32 wheelsOnGround;     /* 0x150 */
    u8 hasCamera;
    u8 pad_155[3];
    f32 *cameraParams;
    s32 cameraFlags;
    f32 cameraTune[5];
    u8 pad_174[8];
    s32 stateTimer;
    f32 wheelSpeed;         /* 0x180: forward speed while driving */
    s32 stateCounter;
    u8 pad_188[8];
    f32 wheelPos[4][4];     /* 0x190: wheel hubs, drone space */
    u8 pad_1d0[0xc];
    u8 mode;                /* 0x1DC: DRONE_MODE_* */
    u8 pad_1dd[7];
    f32 dataScale;
} Drone;

/* Drone.mode */
#define DRONE_MODE_FREE    0
#define DRONE_MODE_DRIVING 1     /* settled on all four wheels: the stick drives it */
#define DRONE_MODE_DYNAMIC 2

/* Initialises a drone from its spawn parameters: loads its data chunk, copies
   position/rotation, sets camera tuning, computes inverse inertia from the
   model bounds and sets the wheel attachment points. */
s32 Drone_Init(Drone *self, DroneParams *params) {
    DroneInfo *info;
    DroneBounds box;
    f32 x, z, y;
    f32 z2, y2, x2;
    f32 one;
    f32 f180;

    Thing_Init(self);
    self->dataChunk = LoadDataChunkFile("NPP.ANI");
    self->dataScale = self->dataChunk->scale;
    self->player = NULL;
    self->position = params->position;
    QuaternionToSubMatrix(&params->rotation, self->matrix);

    self->rotation = params->rotation;
    self->cameraFlags = 0;
    self->hasCamera = 0;
    self->cameraParams = self->cameraTune;
    self->cameraTune[1] = 20.0f;
    self->cameraTune[4] = 20.0f;
    self->cameraTune[0] = 75.0f;
    self->cameraTune[3] = 40.0f;
    self->cameraTune[2] = 5.0f;
    self->def = params->def;

    info = self->def->info;
    switch (info->kind) {
    case 0:
        self->boundsExtent = info->bounds->v[8];
        self->active = 1;
        break;
    case 1:
        break;
    }

    f180 = 0.0f;
    self->infoFlags = self->def->info->flags;
    self->wheelSpeed = f180;
    self->torque.words = *(Vec4Words *)g_zeroVector;
    self->force.words = self->torque.words;
    self->stateCounter = 0;
    self->stateTimer = 0;

    info = self->def->info;
    switch (info->kind) {
    case 0:
        box = *info->bounds;
        break;
    case 1:
        break;
    }

    y = box.v[5];
    z = box.v[6];
    x = box.v[4];
    y2 = y * y;
    z2 = z * z;
    x2 = x * x;
    one = 1.0f;
    self->invInertiaX = one / (info->inertiaX * info->mass * (y2 + z2));
    info = self->def->info;
    self->invInertiaY = one / (info->inertiaY * info->mass * (x2 + z2));
    info = self->def->info;
    self->invInertiaZ = one / (info->inertiaZ * info->mass * (x2 + y2));

    Thing_AddToGrid(self, 0);

    self->angularMomentum.words = *(Vec4Words *)g_zeroVector;
    self->angularVelocity.words = *(Vec4Words *)g_zeroVector;
    self->flags |= 4;
    self->flags |= 0x80;

    self->wheelPos[0][0] = -3.39446f;
    self->wheelPos[0][1] = -0.48040998f;
    self->wheelPos[0][2] = -4.5236802f;
    self->wheelPos[1][0] = 3.39446f;
    self->wheelPos[1][1] = -0.48040998f;
    self->wheelPos[1][2] = -4.5236802f;
    self->wheelPos[2][0] = -3.39446f;
    self->wheelPos[2][1] = -0.48040998f;
    self->wheelPos[2][2] = 5.6166801f;
    self->wheelPos[3][0] = 3.39446f;
    self->wheelPos[3][1] = -0.48040998f;
    self->wheelPos[3][2] = 5.6166801f;
    self->mode = DRONE_MODE_FREE;
    return 1;
}

#pragma opt_loop_invariants off
void Drone_ComputeSuspensionForces(Drone *self)
{
  f32 *last;
  Vec4A *normal;
  u8 *wheel;
  u32 i;
  Vec4Words *zero;
  SurfaceRayHit hit;
  Vec4A dn;
  Vec4A hitPt;
  Vec4A p80;
  Vec4A g70;
  Vec4A a60;
  Vec4A a50;
  Vec4A a40;
  Vec4A a30;
  Vec4A a20;
  f32 t;
  f32 mag;
  f32 rest;
  f32 rayLen;
  f32 rayOfs;
  f32 comp;
  f32 spring;
  f32 len;
  f32 fric;
  s8 *ctl;
  f32 steer;
  f32 accel;
  s8 r;
  self->wheelsOnGround = 0;
  rayOfs = 2.0f;
  wheel = (u8 *)self;
  rayLen = 5.0f;
  last = (f32 *)self;
  rest = 4.0f;
  normal = &hit.normal;
  zero = (Vec4Words *) g_zeroVector;
  /* wheel and last walk the drone in steps of one wheel, so these are wheelPos[i] and compression[i]. */
#define WHEEL_HUB ((Drone *)wheel)->wheelPos[0]
#define LAST_COMPRESSION ((Drone *)last)->compression[0]
  for (i = 0; i < 4; i++)
  {
    dn.x = -self->up[0];
    dn.y = -self->up[1];
    dn.z = -self->up[2];
    *(Vec4Words *)hit.surfaceVelocity = *zero;
    XformVec(self->right, WHEEL_HUB, &p80);
    p80.x += rayOfs * self->up[0];
    p80.y += rayOfs * self->up[1];
    p80.z += rayOfs * self->up[2];
    t = rayLen;
    r = RayHitsTerrain_Aux3((s32) (&p80), &dn, (s32) (&t), (s32) (&hit));
    comp = rest - t;
    if (r)
    {
      self->wheelsOnGround++;
      len = 1.0f + comp;
      spring = 700.0f * len;
      mag = 100.0f * ((comp - LAST_COMPRESSION) / (((f32) g_iLastDeltaTimeMS) / 1000.0f));
      hitPt.x = (dn.x * len) + p80.x;
      hitPt.y = (dn.y * len) + p80.y;
      hitPt.z = (dn.z * len) + p80.z;
      PhysicalObject_ProcessForce(self, &hitPt, self->up, (spring + mag) * PSVECDotProduct(self->up, normal));
      if (self->mode == DRONE_MODE_FREE)
      {
        PSVECSubtract((s32) (&hitPt), (s32) (&self->position), &a40);
        PSVECCrossProduct(&self->angularVelocity, &a40, &a50);
        PSVECAdd(self, &a50, &a60);
        g70.x = a60.x - (self->forward[0] * self->wheelSpeed);
        g70.y = a60.y - (self->forward[1] * self->wheelSpeed);
        g70.z = a60.z - (self->forward[2] * self->wheelSpeed);
        ProjectVectorToNormal(normal, &g70);
        mag = MagnitudeVector(&g70);
        if (mag > 0.0f)
        {
          PSVECDotProduct(self->up, normal);
          spring = 2.1f * spring;
          PSVECCrossProduct(self->forward, normal, &a20);
          if (PSVECSquareMag((f32 *) (&a20)))
          {
            PSVECNormalize((f32 *) (&a20), (f32 *) (&a20));
          }
          fric = PSVECDotProduct(&a20, self->up);
          fric = 1.1f * (1.0f - (1.8f * fric));
          if (fric < 0.1f)
          {
            fric = 0.1f;
          }
          else
            if (fric > 1.0f)
          {
            fric = 1.0f;
          }
          fric = (fric * (hit.surface->grip * spring)) / mag;
          a30.x = (-g70.x) * fric;
          a30.y = (-g70.y) * fric;
          a30.z = (-g70.z) * fric;
          PhysicalObject_ProcessForce(self, &hitPt, &a30, 1.0f);
        }
      }
    }
    LAST_COMPRESSION = comp;
    wheel += sizeof(self->wheelPos[0]);
    last++;
  }
#undef WHEEL_HUB
#undef LAST_COMPRESSION

  {
    f32 g = -self->def->info->angularDrag;
    self->torque.f[0] += g * self->angularVelocity.f[0];
    self->torque.f[1] += g * self->angularVelocity.f[1];
    self->torque.f[2] += g * self->angularVelocity.f[2];
  }
  if (self->wheelsOnGround == 4)
  {
    if (self->mode == DRONE_MODE_DRIVING)
    {
      ProjectVectorToNormal(self->right, self);
      self->wheelSpeed = PSVECDotProduct(self, self->forward);
      ctl = (s8 *)self->player;
      if (ctl != NULL)
      {
        steer = 12.1f * ((f32) ctl[1]);
        accel = 10.0f * ((f32) (-ctl[0]));
        ProjectVectorToNormal(self->up, &self->angularMomentum);
        self->angularMomentum.f[0] += accel * self->up[0];
        self->angularMomentum.f[1] += accel * self->up[1];
        self->angularMomentum.f[2] += accel * self->up[2];
        if (_fabs(self->wheelSpeed) < 100.0f)
        {
          self->force.f[0] += self->forward[0] * steer;
          self->force.f[1] += self->forward[1] * steer;
          self->force.f[2] += self->forward[2] * steer;
        }
      }
    }
    else
      if ((_fabs(PSVECDotProduct(self->right, self)) < 2.0f) && (_fabs(PSVECDotProduct(self->up, &self->angularVelocity)) < 5.0f))
    {
      self->mode = DRONE_MODE_DRIVING;
    }
  }
  else
    if (self->wheelsOnGround == 0)
  {
    self->mode = DRONE_MODE_FREE;
  }
}
/* Animation track a drone plays in mode 2. */
typedef struct DroneAnim {
    u8 pad_00[8];
    f32 startTime; /* 0x08 */
    f32 endTime;   /* 0x0C */
} DroneAnim;

/* Drone fields used by Drone_PreMove. */
typedef struct DroneMoveView {
    f32 velocity[3];        /* 0x00 */
    u8 pad_0C[4];
    u8 orientation[0x30];   /* 0x10: 3x3 rotation, rows padded to 16 bytes */
    f32 position[3];       /* 0x40 */
    u8 pad_4C[0x74 - 0x4C];
    u32 flags;              /* 0x74 */
    u8 pad_78[0xC0 - 0x78];
    ThingModel *model;      /* 0xC0 */
    u8 pad_C4[0xD4 - 0xC4];
    DroneAnim *anim;        /* 0xD4 */
    u8 pad_D8[8];
    Vec4Words keyQuat;      /* 0xE0 */
    union { Vec4Words words; f32 f[4]; } force;  /* 0xF0 */
    Vec4Words torque;       /* 0x100 */
    u8 pad_110[0x20];
    f32 angularVelocity[3]; /* 0x130 */
    u8 pad_13C[0x1DC - 0x13C];
    u8 mode;                /* 0x1DC */
    u8 pad_1DD[7];
    f32 animTime;           /* 0x1E4 */
} DroneMoveView;

/* Pre-physics step for a drone: in animation mode (2) derive velocity and spin from the next
   keyframe; otherwise apply gravity and run the suspension/integration. */
s32 Drone_PreMove(u8 *droneArg) {
    Struct64 prevOrient __attribute__((aligned(16)));
    f32 deltaMtx[4][4];
    f32 combinedMtx[4][4];
    f32 keyMtx[4][4];
    struct {
        Vec4Words quat;
        f32 pos[4];
        f32 pad[3];
    } kf;
    Vec4Words deltaQuat;
    Vec4Words keyQuat;
    Vec4Words quatCopy;
    f32 spin;
    PhysicsInfo *info;
    DroneMoveView *drone = (DroneMoveView *)droneArg;

    if (drone->mode == DRONE_MODE_DYNAMIC) {
        Gfx_AnimExtractKeyFrame(drone->anim, &kf, drone->animTime, 1);
        drone->velocity[0] = (kf.pos[0] - drone->position[0]) / g_fDeltaTimeSec;
        drone->velocity[1] = (kf.pos[1] - drone->position[1]) / g_fDeltaTimeSec;
        drone->velocity[2] = (kf.pos[2] - drone->position[2]) / g_fDeltaTimeSec;
        keyQuat = kf.quat;
        quatCopy = kf.quat;
        prevOrient = *(Struct64 *)drone->orientation;
        drone->keyQuat = quatCopy;
        QuaternionToSubMatrix(&keyQuat, keyMtx);
        TransposeSubMatrix(&prevOrient);
        MultiplySubMatrix(&prevOrient, keyMtx, deltaMtx);
        MultiplySubMatrix(drone->orientation, deltaMtx, combinedMtx);
        SubMatrixToQuaternion(deltaMtx, &deltaQuat);
        GenerateSpinAngleFromQuaternion((f32 *)&deltaQuat, drone->angularVelocity, &spin);
        spin /= g_fDeltaTimeSec;
        drone->angularVelocity[0] *= spin;
        drone->angularVelocity[1] *= spin;
        drone->angularVelocity[2] *= spin;
        drone->flags &= ~0x10;
        drone->animTime += g_fDeltaTimeSec;
        if (drone->animTime > drone->anim->endTime) {
            drone->animTime = drone->anim->startTime;
        }
    } else {
        f32 gravity;
        drone->torque = *(Vec4Words *)g_zeroVector;
        drone->force.words = drone->torque;
        info = drone->model->physics;
        gravity = info->gravityScale * info->mass;
        drone->force.f[1] += gravity;
        Drone_ComputeSuspensionForces((Drone *)droneArg);
        PhysicalObject_IntegrateNonLateral(droneArg);
    }
    return 1;
}

/* Rigid-body view of a drone used by the collision impulse code. */
typedef struct DroneBodyView {
    f32 velocity[3];          /* 0x00 */
    u8 pad_0C[0x4];
    u8 orientation[0x30];     /* 0x10 */
    f32 position[3];          /* 0x40 */
    u8 pad_4C[0x78 - 0x4C];
    s32 health;               /* 0x78 */
    u8 pad_7C[0xC0 - 0x7C];
    DroneDef *def;            /* 0xC0 */
    u8 pad_C4[0x110 - 0xC4];
    f32 angularMomentum[3];   /* 0x110 */
    u8 pad_11C[0x4];
    f32 invInertia[3];        /* 0x120 */
    u8 pad_12C[0x4];
    f32 angularVelocity[3];   /* 0x130 */
    u8 pad_13C[0x17C - 0x13C];
    s32 impactFlag;           /* 0x17C */
    f32 impactTimer;          /* 0x180 */
    u8 pad_184[0x1DC - 0x184];
    u8 mode;                  /* 0x1DC */
} DroneBodyView;

/* Applies a collision impulse to a drone at a hit point: adds linear
   velocity (force / mass), adds the resulting torque to the angular momentum,
   recomputes angular velocity through the inverse inertia, and destroys the
   drone if its health is depleted. */
void Drone_DynamicCollideImpact(u8 *self, f32 *hit, f32 force) {
    f32 dir[4];
    f32 pos[4];
    Vec4Words imp __attribute__((aligned(16)));
    Vec4Words torque __attribute__((aligned(16)));
    Vec4Words r __attribute__((aligned(16)));
    Vec4Words scaled __attribute__((aligned(16)));
    Vec4Words local __attribute__((aligned(16)));
    f32 dy, dz, s;
    DroneBodyView *body = (DroneBodyView *)self;
    *(Vec4Words *)dir = *(Vec4Words *)(hit + 4);
    *(Vec4Words *)pos = *(Vec4Words *)hit;
    if (body->mode != DRONE_MODE_DYNAMIC) {
        s = force / body->def->info->mass;
        dy = dir[1];
        dz = dir[2];
        body->velocity[0] += dir[0] * s;
        body->velocity[1] += dy * s;
        body->velocity[2] += dz * s;
        PSVECSubtract((s32)pos, (s32)body->position, &r);
        ((f32 *)&imp)[0] = force * dir[0];
        ((f32 *)&imp)[1] = force * dy;
        ((f32 *)&imp)[2] = force * dz;
        PSVECCrossProduct(&r, &imp, &torque);
        body->angularMomentum[0] += ((f32 *)&torque)[0];
        body->angularMomentum[1] += ((f32 *)&torque)[1];
        body->angularMomentum[2] += ((f32 *)&torque)[2];
        InverseXformVecOrientation(body->orientation, body->angularMomentum, &local);
        ((f32 *)&scaled)[0] = body->invInertia[0] * ((f32 *)&local)[0];
        ((f32 *)&scaled)[1] = body->invInertia[1] * ((f32 *)&local)[1];
        ((f32 *)&scaled)[2] = body->invInertia[2] * ((f32 *)&local)[2];
        XformVecOrientation(body->orientation, &scaled, body->angularVelocity);
        if (body->health <= 0) {
            Thing_ProcessEndEvent(self, body->def->info, hit, body->angularVelocity);
            Thing_Release(self);
        }
        body->impactTimer = 0.0f;
        body->impactFlag = 0;
    }
}

void Drone_DynamicRotation(Drone *self) {
    Vec4Words q __attribute__((aligned(16)));
    f32 m[4][4] __attribute__((aligned(16)));
    if (self->mode == DRONE_MODE_DYNAMIC) {
        /* Snap to the dynamic rotation once (flag 0x10 marks it done). */
        if (!(self->flags & 0x10)) {
            self->flags |= 0x10;
            q = self->dynamicRotation;
            QuaternionToSubMatrix(&q, m);
            m[3][0] = ((f32 *)&self->position)[0];
            m[3][1] = ((f32 *)&self->position)[1];
            m[3][2] = ((f32 *)&self->position)[2];
            self->rotation = q;
            *(Struct64 *)self->matrix = *(Struct64 *)m;
        }
    } else {
        PhysicalObject_DynamicRotation();
    }
}
