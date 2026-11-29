/* Looker: the free-look camera thing. */

#include "common.h"

s32 Thing_Init();
void SubMatrixToQuaternion(void *, void *);
void SetOrientation(f32 *, f32, f32, f32);
void *FindHost(void *origin, void *dir);
void Thing_CollideWithItems(u8 *self);
s8 Player_IsHuman(void *);
void *ThingManager_DARYL_CreateSlave();
extern u8 g_worldData[];
extern f32 g_fDeltaTimeSec;
extern u8 g_worldData[24];
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
typedef struct LookerMat64B {
    f64 d[8];
} LookerMat64B;
void ThingManagerList_Append(void **, void *);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
typedef struct LookerPad {
    s8 lookX;
    s8 lookY;
    s8 strafeStick;
    s8 moveStick;
    char pad_04[0xC];
    u8 modifier;
    char pad_11[1];
    u8 backBtn;
    u8 leftBtn;
    u8 forwardBtn;
    u8 rightBtn;
    char pad_16[4];
    u8 fastBtn;
    char pad_1B[0x17];
    u8 action;
} LookerPad;
typedef struct LookerVTable {
    char pad_00[0x1C];
    void (*getCameraOrientationInfo)(void *self, u32 viewIndex, void *out);
} LookerVTable;
typedef struct LookerCameraInfo {
    char pad_00[0x14];
    f32 fov;                /* 0x14 */
    char pad_18[8];
    LookerMat64B transform; /* 0x20 */
    Vec4Words pos;          /* 0x60 */
    Vec4Words lookPos;      /* 0x70 */
    u32 flags;              /* 0x80 */
    u32 pointAddr;          /* 0x84 */
} LookerCameraInfo;
typedef struct Looker {
    f32 vel[3];
    char pad_0C[4];
    f32 right[3];
    char pad_1C[0x14];
    f32 forward[3];
    char pad_3C[4];
    f32 pos[3];
    char pad_4C[4];
    f32 quat[4];
    char pad_60[0x14];
    u32 flags;              /* 0x74 */
    char pad_78[8];
    s16 mode;               /* 0x80 */
    char pad_82[6];
    u8 slaves[4];           /* 0x88: ThingManagerList of its slaves */
    LookerVTable *vtable;
    char pad_90[4];
    LookerPad *pad;
    char pad_98[0x1C];
    f32 yaw;
    f32 pitch;
    struct Looker *target;
    char pad_C0[4];
    s32 targetIndex[2];     /* 0xC4 */
    f32 fov;
} Looker;
typedef struct WorldStarts {
    u8 pad_00[8];
    u32 startCount;         /* 0x08 */
    Vec4Words *starts;      /* 0x0C: first entry is the free-look start */
} WorldStarts;


/* Initialises a free-look camera: spawns its slave, snaps it to the world's first start position and resets its mode and target indices. */
s32 Looker_Init(Looker *self) {
    struct { f32 x, y, z, w; } __attribute__((aligned(16))) v;
    u8 *slave;
    WorldStarts *world;
    f32 f;

    Thing_Init((u8 *)self, 0);
    self->flags |= 2;
    f = 0.0f;
    self->yaw = f;
    self->pitch = f;
    v.x = f;
    v.y = 2.0f;
    v.z = 1.0f;
    slave = ThingManager_DARYL_CreateSlave(8, &v, 255);
    if (slave) {
        slave[0x83] = 0;
        ThingManagerList_Append((void **)self->slaves, slave);
    }
    world = *(WorldStarts **)g_worldData;
    if (world->startCount) {
        *(Vec4Words *)self->pos = *world->starts;
    }
    self->mode = 3;
    self->target = 0;
    self->fov = 60.0f;
    self->targetIndex[0] = -1;
    self->targetIndex[1] = -1;
    return 1;
}

/* Free-look camera pre-move: reads the controlling player's pad (stick look/move, buttons) into a velocity and integrates the position with collision; returns 0 if there is no human controller. */
s32 Looker_PreMove(Looker *self) {
    LookerPad *pad;
    f32 moveSpeed;
    f32 t;
    f32 step;
    f32 scaledDt;
    f32 stickAxis;
    f32 zero;
    u32 iter;
    s8 stick;
    s32 strafe;

    moveSpeed = 1.1e4f * g_fDeltaTimeSec;
    if (self->pad == NULL) {
        return 0;
    }
    if (Player_IsHuman(self->pad) == 0) {
        return 0;
    }
    pad = self->pad;
    if (pad->fastBtn != 0) {
        moveSpeed *= 0.1f;
    }
    switch (pad->action) {
    case 7:
        if (self->target != NULL) {
            self->target = NULL;
        } else {
            self->target = FindHost(self->pos, self->forward);
            if (self->target == self) {
                self->target = NULL;
            }
        }
        break;
    }
    self->pad->action = 0;
    zero = 0.0f;
    self->vel[0] = zero;
    self->vel[1] = zero;
    self->vel[2] = zero;

    strafe = self->pad->strafeStick;
    if (strafe > 0x20 || strafe < -0x20) {
        stickAxis = 1.2e2f * (f32)-strafe;
        scaledDt = stickAxis * g_fDeltaTimeSec;
        self->vel[0] += scaledDt * self->right[0];
        self->vel[1] += scaledDt * self->right[1];
        self->vel[2] += scaledDt * self->right[2];
    }
    stick = self->pad->moveStick;
    if (stick > 0x20 || stick < -0x20) {
        stickAxis = 1.2e2f * (f32)stick;
        scaledDt = stickAxis * g_fDeltaTimeSec;
        self->vel[0] += scaledDt * self->forward[0];
        self->vel[1] += scaledDt * self->forward[1];
        self->vel[2] += scaledDt * self->forward[2];
    }
    stick = self->pad->lookX;
    if (stick > 0x20 || stick < -0x20) {
        stickAxis = 0.015f * (f32)stick;
        self->yaw -= stickAxis * g_fDeltaTimeSec;
    }
    stick = self->pad->lookY;
    if (stick > 0x20 || stick < -0x20) {
        stickAxis = 0.015f * (f32)stick;
        self->pitch -= stickAxis * g_fDeltaTimeSec;
        if (self->pitch > 80.0f) {
            self->pitch = 80.0f;
        }
        if (self->pitch < -80.0f) {
            self->pitch = -80.0f;
        }
    }
    SetOrientation(self->right, self->yaw, self->pitch, 0.0f);
    SubMatrixToQuaternion(self->right, self->quat);

    pad = self->pad;
    if (pad->modifier == 0 && pad->forwardBtn != 0) {
        self->vel[0] += moveSpeed * self->forward[0];
        self->vel[1] += moveSpeed * self->forward[1];
        self->vel[2] += moveSpeed * self->forward[2];
    }
    pad = self->pad;
    if (pad->modifier == 0 && pad->backBtn != 0) {
        self->vel[0] -= moveSpeed * self->forward[0];
        self->vel[1] -= moveSpeed * self->forward[1];
        self->vel[2] -= moveSpeed * self->forward[2];
    }
    pad = self->pad;
    if (pad->modifier == 0 && pad->rightBtn != 0) {
        self->vel[0] += moveSpeed * self->right[0];
        self->vel[1] += moveSpeed * self->right[1];
        self->vel[2] += moveSpeed * self->right[2];
    }
    pad = self->pad;
    if (pad->modifier == 0 && pad->leftBtn != 0) {
        self->vel[0] -= moveSpeed * self->right[0];
        self->vel[1] -= moveSpeed * self->right[1];
        self->vel[2] -= moveSpeed * self->right[2];
    }

    t = 0.0f;
    iter = 0;
    do {
        step = g_fDeltaTimeSec - t;
        self->pos[0] += self->vel[0] * step;
        t += step;
        self->pos[1] += self->vel[1] * step;
        self->pos[2] += self->vel[2] * step;
        if (iter++ > 6) {
            t = g_fDeltaTimeSec;
        }
    } while (t < g_fDeltaTimeSec);
    Thing_CollideWithItems((u8 *)self);
    return 1;
}

/* Draws the looker object; nothing is drawn in this build (no-op). */
void Looker_Draw(void) {

}

/* Fills camera orientation info: if locked onto a target thing, syncs transform/velocity and delegates to its GetCameraOrientationInfo; otherwise fills from this looker's own transform, position, and FOV. */
void Looker_GetCameraOrientationInfo(Looker *self, u32 viewIndex, LookerCameraInfo *out) {
    Looker *target = self->target;
    if (target != NULL) {
        *(LookerMat64B *)self->right = *(LookerMat64B *)target->right;
        *(Vec4Words *)self->vel = *(Vec4Words *)self->target->vel;
        target = self->target;
        target->vtable->getCameraOrientationInfo(target, viewIndex, out);
    } else {
        out->fov = self->fov;
        out->flags = 0;
        out->pointAddr = 0;
        out->transform = *(LookerMat64B *)self->right;
        out->pos = *(Vec4Words *)self->pos;
        out->lookPos = *(Vec4Words *)self->pos;
    }
}

void Thing_Release();
void Thing_Move();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* Looker method table (Thing vtable layout). */
void *g_lookerVTable[18] = {
    Looker_Init, Thing_Release, Looker_PreMove, Thing_Move, Looker_Draw, Thing_GetMass,
    Thing_DynamicCollideImpact, Looker_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
