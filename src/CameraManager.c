/* Camera / CameraManager: the camera pool and the player-following cameras. */

#include "common.h"
#include "world.h"
#include "player.h"
#include "camera.h"
#include "physical_object.h"

#pragma use_lmw_stmw on

typedef struct { f32 x, y, z, w; } CamVec4;
typedef struct SoundListenerData {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
} SoundListenerData;
typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Struct16 {
    u32 d[4];
} Struct16;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

extern u8 g_thingManager[];
extern u32 g_iDeltaTimeMS;
extern u32 g_pNoRayCollideThing;
extern u8 g_carAVTable[];
extern f32 g_fDeltaTimeSec;
extern Struct64 g_identity;
extern u8 g_zeroVector[32];
extern u8 g_cameraManager[1616];
extern u8 g_destructibleVTable[];

s32 RayHitsTerrain_Aux3();
f32 MagnitudeVector();
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
void XformVecOrientation(void *, void *, void *);
s32 NavHolder_GetNavPoint(s32);
void SinCosRad(f32 *, f32 *, f32);
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void XformVec(void *, void *, void *);
f32 PSVECSquareDistance(f32 *a, f32 *b);
f64 sin(f64);
f64 cos(f64);
void QuaternionToSubMatrix(void *, void *);
void GenerateQuaternion(void *, void *, f32);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
void *ThingManager_DARYL_CreateThing(s32, void *);
s32 NavHolder_FindIndexOfNearestNavPoint();
void *memset(void *, int, unsigned long);
void ThingManagerList_RemoveReleasedThings();

typedef enum SoundListenerComponent {
    SOUND_LISTENER_POSITION = 5,
    SOUND_LISTENER_SECONDARY_POSITION = 6,
    SOUND_LISTENER_ORIENTATION = 7
} SoundListenerComponent;

void SoundListener_Set(s32 listenerIndex, SoundListenerComponent component, SoundListenerData *data);

#pragma dont_inline on

typedef struct { f32 x, y, z, w; } TSRVec4;
typedef struct { f32 pos[4]; f32 normal[4]; u8 pad[0x30]; } CameraRayHit;

extern u8 g_triggerAction_params_default[8];
extern f32 g_float_zero;
extern f32 g_float_one;
/* .rodata image of a local vector initialiser, copied where it is used; an initialised local moves the copy (codegen differs) */
extern Vec4Words lbl_800CC570;
u8 g_cameraManagerPause;
extern u8 g_springProxy[464];
/* 5.0f: a literal here is added constant-first (fadds operands swap) */
extern f32 lbl_803C7BB8;
/* lbl_800CC520/530: zero-vector images, same (tested as locals); lbl_800CC4F0: the .rodata block read by offset */
extern Vec4Words lbl_800CC520;
extern Vec4Words lbl_800CC530;
extern u8 lbl_800CC4F0[];
extern u8 g_lookerVTable[];

s32 RayHitsObjects_CameraSpecial();
void Player_RefreshInterface();
u32 Grid_GetObjects(void *, void *, s32, void *, s32);
s8 SegmentVsSphere(f32 *, void *, f32 *, f32);
f64 atan2(f64, f64);
void CameraManager_Init(void);
s32 Gfx_GetRenderWindowIndex(void);
void Camera_UpdatePosition();
void Gfx_SetCameraMatrix(void *, void *, void *, void *);
void Gfx_SetProjectionMatrix(f32);
s32 VolumeManager_GetVolumeCellIndex(f32 *pos);
s32 VolumeManager_GetNumVolumesOfTypeByCell(s32 type, s32 cell);
void *VolumeManager_GetVolumeTypeByIndexByCell(s32 type, s32 idx, s32 cell);
s8 IsPointWithinVolume(s32 point, u8 *volumePtr, f32 *outDistSq);

/* Returns the global camera manager instance. */
void *GetCameraManager(void) {
    return g_cameraManager;
}

/* Stub creator for the camera manager; does no setup and always reports success (1). */
s32 CameraManager_Create(void) {
    return 1;
}

/* Tears down the camera manager by re-running its init routine, which resets its state. */
void CameraManager_Destroy(void) {
    CameraManager_Init();
}

/* Returns the number of active cameras (one per viewport/player). */
u32 CameraManager_GetActiveCameras(void) {
    return g_cameraManager[0x640];
}

/* Returns the camera at index (each is 0x190 bytes), or NULL if the index is past the active count or the 4-camera maximum. */
void *CameraManager_GetCameraByIndex(u32 index) {
    if ((index >= g_cameraManager[0x640]) || (index >= 4)) {
        return NULL;
    }
    return g_cameraManager + index * 0x190;
}

void SoundListener_SetTotalListeners(s32, void *);
/* Resets the camera manager state and clears the spring proxy's per-camera tables. */
void CameraManager_Init(void) {
    u8 *cameraManager = g_cameraManager;
    u8 *proxy;
    g_cameraManagerPause = 0;
    cameraManager[0x640] = 0;
    SoundListener_SetTotalListeners(0, cameraManager);
    /* g_springProxy's layout is unknown: only these byte offsets are ever touched */
    memset(g_springProxy + 0x60, 0, 0x20);
    memset(g_springProxy + 0x40, 0, 0x20);
    proxy = g_springProxy;
    *(u32 *)(proxy + 0x1C0) = 0;
    memset(proxy + 0x140, 0, 0x20);
    memset(g_springProxy + 0xC0, 0, 0x20);
    *(u32 *)(g_springProxy + 0x1C4) = 0;
}
/* Allocates the next free camera slot (max 4) from the camera manager,
   resets it to default orientation and creates its associated thing. */
void *CameraManager_GetNewCamera(void) {
    u8 *manager = g_cameraManager;
    Camera *camera;
    u8 *worldObj;
    struct {
        Vec4Words x;
        Vec4Words a;
        Vec4Words b;
        Vec4Words c;
        void *info;
        s32 n;
        f32 f;
    } __attribute__((aligned(16))) thingParams;

    if (manager[0x640] < 4) {
        camera = (Camera *)(manager + manager[0x640]++ * sizeof(Camera));
        SoundListener_SetTotalListeners(manager[0x640], manager);
        camera->pos[0] = g_float_zero;
        camera->pos[1] = g_float_zero;
        camera->pos[2] = g_float_zero;
        camera->fwd[0] = g_float_zero;
        camera->fwd[1] = g_float_zero;
        camera->fwd[2] = g_float_one;
        camera->up[0] = g_float_zero;
        camera->up[1] = g_float_one;
        camera->up[2] = g_float_zero;
        camera->right[0] = g_float_one;
        camera->right[1] = g_float_zero;
        camera->right[2] = g_float_zero;
        camera->params = (u32 *)g_triggerAction_params_default;
        camera->angle = g_float_zero;
        camera->trim = g_float_zero;
        camera->lookDir[0] = g_float_zero;
        camera->lookDir[1] = g_float_zero;
        camera->lookDir[2] = 1.0e1f;
        camera->look[0] = g_float_zero;
        camera->look[1] = g_float_zero;
        camera->look[2] = g_float_one;
        *(Vec4Words *)camera->lookVel = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)camera->unkC0 = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)camera->unkD0 = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)camera->springUpSpin = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)camera->springRollSpin = *(Vec4Words *)g_zeroVector;
        camera->springUp[0] = g_float_zero;
        camera->springUp[1] = g_float_one;
        camera->springUp[2] = g_float_zero;
        *(Vec4Words *)camera->springRoll = *(Vec4Words *)camera->springUp;
        if (g_worldData[0] != NULL) {
            worldObj = g_worldData[0]->info->cameraThing;
            if (worldObj != NULL) {
                thingParams.info = worldObj;
                thingParams.f = g_float_zero;
                thingParams.b = *(Vec4Words *)g_zeroVector;
                thingParams.x = *(Vec4Words *)g_zeroVector;
                thingParams.a = *(Vec4Words *)g_zeroVector;
                thingParams.n = 0;
                thingParams.c = *(Vec4Words *)g_zeroVector;
                camera->obj = ThingManager_DARYL_CreateThing(2, &thingParams.a);
            }
        }
        camera->unk100 = -1;
        camera->noLeadTimer = -1;
        return camera;
    }
    return 0;
}

void CameraManager_ResetAllCameras(void) {
    Camera *camera = (Camera *)g_cameraManager;
    /* Resets the position and basis vectors for all four camera slots. */
    camera->pos[0] = g_float_zero;
    camera->pos[1] = g_float_zero;
    camera->pos[2] = g_float_zero;
    camera->fwd[0] = g_float_zero;
    camera->fwd[1] = g_float_zero;
    camera->fwd[2] = g_float_one;
    camera->up[0] = g_float_zero;
    camera->up[1] = g_float_one;
    camera->up[2] = g_float_zero;
    camera->right[0] = g_float_one;
    camera->right[1] = g_float_zero;
    camera->right[2] = g_float_zero;
    camera++;
    camera->pos[0] = g_float_zero;
    camera->pos[1] = g_float_zero;
    camera->pos[2] = g_float_zero;
    camera->fwd[0] = g_float_zero;
    camera->fwd[1] = g_float_zero;
    camera->fwd[2] = g_float_one;
    camera->up[0] = g_float_zero;
    camera->up[1] = g_float_one;
    camera->up[2] = g_float_zero;
    camera->right[0] = g_float_one;
    camera->right[1] = g_float_zero;
    camera->right[2] = g_float_zero;
    camera++;
    camera->pos[0] = g_float_zero;
    camera->pos[1] = g_float_zero;
    camera->pos[2] = g_float_zero;
    camera->fwd[0] = g_float_zero;
    camera->fwd[1] = g_float_zero;
    camera->fwd[2] = g_float_one;
    camera->up[0] = g_float_zero;
    camera->up[1] = g_float_one;
    camera->up[2] = g_float_zero;
    camera->right[0] = g_float_one;
    camera->right[1] = g_float_zero;
    camera->right[2] = g_float_zero;
    camera++;
    camera->pos[0] = g_float_zero;
    camera->pos[1] = g_float_zero;
    camera->pos[2] = g_float_zero;
    camera->fwd[0] = g_float_zero;
    camera->fwd[1] = g_float_zero;
    camera->fwd[2] = g_float_one;
    camera->up[0] = g_float_zero;
    camera->up[1] = g_float_one;
    camera->up[2] = g_float_zero;
    camera->right[0] = g_float_one;
    camera->right[1] = g_float_zero;
    camera->right[2] = g_float_zero;
}

/* Sets whether the camera manager is paused. */
void CameraManager_Pause(u8 paused) {
    g_cameraManagerPause = paused;
}

/* Updates the camera (unless paused), uploads its view matrix to the renderer
   and sets the sound listener position/velocity/orientation from it. */
void Camera_PrepareForRender(void *camera)
{
    f32 *cam = camera;
    f32 orient[4][4] __attribute__((aligned(16)));
    s32 listenerIdx;

    listenerIdx = Gfx_GetRenderWindowIndex();
    if (listenerIdx != 0) {
        listenerIdx -= 1;
    }
    if ((s8) g_cameraManagerPause == 0) {
        Camera_UpdatePosition(camera);
    }
    Gfx_SetCameraMatrix(cam + 24, cam + 32, cam + 36, cam + 40);
    orient[0][0] = cam[40];
    orient[1][0] = cam[41];
    orient[2][0] = cam[42];
    orient[0][1] = cam[36];
    orient[1][1] = cam[37];
    orient[2][1] = cam[38];
    orient[0][2] = cam[32];
    orient[1][2] = cam[33];
    orient[2][2] = cam[34];
    orient[3][0] = -((cam[42] * cam[26]) + ((cam[40] * cam[24]) + (cam[41] * cam[25])));
    orient[3][1] = -((cam[38] * cam[26]) + ((cam[36] * cam[24]) + (cam[37] * cam[25])));
    orient[3][2] = -((cam[34] * cam[26]) + ((cam[32] * cam[24]) + (cam[33] * cam[25])));
    orient[2][3] = 0.0f;
    orient[1][3] = 0.0f;
    orient[0][3] = 0.0f;
    orient[3][3] = 1.0f;
    SoundListener_Set(listenerIdx, 5, (SoundListenerData *)(cam + 24));
    SoundListener_Set(listenerIdx, 6, (SoundListenerData *)(cam + 28));
    SoundListener_Set(listenerIdx, 7, (SoundListenerData *)orient);
}

/* Collision shape data of a destructible; shapeBounds points at float bounds (x0,?,z0,?,x1,?,z1). */
typedef struct DestructibleShape {
    char pad_00[0x10];
    u8 isSolid;
    char pad_11[0x33];
    f32 *shapeBounds;
} DestructibleShape;
typedef struct DestructibleBody {
    char pad_00[0x10];
    DestructibleShape *shape;
} DestructibleBody;
/* A world object as returned by the collision grid. */
typedef struct GridObject {
    char pad_00[0x40];
    f32 position[4];
    char pad_50[0x20];
    f32 radius;
    u32 flags;
    char pad_78[0x14];
    u8 *vtable;
    char pad_90[0x30];
    DestructibleBody *body;
} GridObject;
#pragma optimization_level 3
/* Casts a ray (origin + dir * *maxDist) against nearby grid objects for the camera.
 * Skips non-solid objects and tiny destructibles, tests the segment against each
 * object's bounding sphere, then asks the object's vtable for the exact hit distance.
 * Writes the nearest hit distance to *maxDist and returns 1 if something closer was hit. */
s32 RayHitsObjects_CameraSpecial(f32 *origin, f32 *dir, f32 *maxDist, void *queryFlags) {
    struct {
        u32 unk0;
        GridObject *obj;
    } hits[256];
    f32 boundsMin[4] __attribute__((aligned(16)));
    f32 boundsMax[4] __attribute__((aligned(16)));
    f32 end[4] __attribute__((aligned(16)));
    f32 nearest;
    u32 count;
    s32 i;
    GridObject *obj;

    nearest = *maxDist;
    *(Vec4Words *)boundsMax = *(Vec4Words *)origin;
    end[0] = dir[0] * nearest + origin[0];
    end[1] = dir[1] * nearest + origin[1];
    end[2] = dir[2] * nearest + origin[2];
    *(Vec4Words *)boundsMin = *(Vec4Words *)end;
    if (origin[0] < boundsMin[0]) boundsMin[0] = origin[0];
    if (origin[1] < boundsMin[1]) boundsMin[1] = origin[1];
    if (origin[2] < boundsMin[2]) boundsMin[2] = origin[2];
    if (end[0] > boundsMax[0]) boundsMax[0] = end[0];
    if (end[1] > boundsMax[1]) boundsMax[1] = end[1];
    if (end[2] > boundsMax[2]) boundsMax[2] = end[2];

    count = Grid_GetObjects(boundsMin, boundsMax, 4, hits, 0x100);
    for (i = 0; i < count; i++) {
        obj = hits[i].obj;
        if (!(obj->flags & 2) &&
            !(obj->vtable == g_destructibleVTable &&
              obj->body->shape->isSolid == 0 &&
              (obj->body->shape->shapeBounds[4] - obj->body->shape->shapeBounds[0]) *
              (obj->body->shape->shapeBounds[6] - obj->body->shape->shapeBounds[2]) < 1.0e2f) &&
            SegmentVsSphere(obj->position, origin, end, obj->radius) != 0) {
            f32 hitDist = ((f32 (**)(void *, f32 *, f32 *, void *, f32))obj->vtable)[THING_VT_COLLIDE_WITH_RAY](obj, origin, dir, queryFlags, nearest);
            if (hitDist < *maxDist) {
                nearest = hitDist;
            }
        }
    }
    if (nearest < *maxDist) {
        *maxDist = nearest;
        return 1;
    }
    return 0;
}
static inline s32 RayHitsTerrainAndObjects_Camera(void *const pos, void *const dir, f32 *const step, void *const hit) {
    s32 r = RayHitsTerrain_Aux3(pos, dir, step, hit);
    if ((s8)RayHitsObjects_CameraSpecial((f32 *)pos, (f32 *)dir, step, hit)) {
        return 1;
    }
    return r;
}
#pragma push
#pragma dont_inline off
/* Sweeps the camera backwards along -viewDir for `distance`, sliding along any terrain/object
   surface it hits; stores the resulting camera position in the camera object at +0x60. */
void GetTrimmedCameraPos(Camera *camera, CamVec4 *origin, CamVec4 *viewDir, f32 *pushOut, f32 distance) {
    struct {
        f32 pt[4];
        f32 n[4];
        f32 rest[12];
    } hit __attribute__((aligned(16)));
    CamVec4 pos __attribute__((aligned(16)));
    CamVec4 dir __attribute__((aligned(16)));
    f32 step __attribute__((aligned(16)));
    f32 *n;
    s8 moved = 0;
    f32 maxStep = *pushOut;
    f32 t = g_float_zero;
    f32 mag;
    s32 any;
    f32 sq;
    pos = *origin;
    mag = MagnitudeVector(viewDir, distance);
    n = hit.n;
    dir.x = -viewDir->x;
    dir.y = -viewDir->y;
    dir.z = -viewDir->z;
    do {
        step = distance - t;
        any = RayHitsTerrainAndObjects_Camera(&pos, &dir, &step, &hit);
        pos.x += dir.x * step;
        pos.y += dir.y * step;
        pos.z += dir.z * step;
        if ((s8)any) {
            f32 d = -PSVECDotProduct(n, (f32 *)&dir);
            dir.x += d * n[0];
            dir.y += d * n[1];
            dir.z += d * n[2];
            if (d < g_float_zero) {
                pos.x = -(viewDir->x * distance - origin->x);
                pos.y = -(viewDir->y * distance - origin->y);
                pos.z = -(viewDir->z * distance - origin->z);
                break;
            }
            if (PSVECSquareMag((f32 *)&dir) < 0.1f)
                dir.y += g_float_one;
            sq = PSVECSquareMag((f32 *)&dir);
            if (sq != g_float_zero)
                PSVECNormalize((f32 *)&dir, (f32 *)&dir);
            moved = 1;
            dir.x *= mag;
            dir.y *= mag;
            dir.z *= mag;
            pos.x += n[0] * maxStep;
            pos.y += n[1] * maxStep;
            pos.z += n[2] * maxStep;
        }
        t += step;
        if (step < 1e-7f)
            break;
    } while (t < distance);
    if (moved) {
        *pushOut += 3.0f * g_fDeltaTimeSec;
        if (*pushOut > 1.8f)
            *pushOut = 1.8f;
    } else {
        *pushOut = g_float_zero;
    }
    *(CamVec4 *)camera->pos = pos;
}
/*
 * Casts a camera ray from origin toward targetPos, sliding along any hit
 * terrain/object surface normals and offsetting away from walls by *pushOutDist.
 * Writes the trimmed position back to *targetPos and ramps *pushOutDist up to
 * 1.8f when colliding or back down to 0.0f when clear.
 */
void GetTrimmedCameraPos2(TSRVec4 *origin, TSRVec4 *targetPos, f32 *pushOutDist) {
    CameraRayHit hitInfo __attribute__((aligned(16)));
    TSRVec4 pos __attribute__((aligned(16)));
    TSRVec4 target __attribute__((aligned(16)));
    f32 dir[4] __attribute__((aligned(16)));
    f32 frac __attribute__((aligned(16)));
    f32 pushOut = *pushOutDist;
    f32 totalFrac = 0.0f;
    f32 rayLen;
    s8 hitAny;
    s32 didHit;

    pos = *origin;
    target = *targetPos;
    rayLen = Sqrt(PSVECSquareDistance((f32 *)origin, (f32 *)targetPos));
    hitAny = 0;
    PSVECSubtract((s32)&target, (s32)&pos, dir);
    do {
        frac = 1.0f - totalFrac;
        didHit = RayHitsTerrainAndObjects_Camera(&pos, dir, &frac, &hitInfo);
        if (0.0f == frac && hitAny == 0) {
            didHit = 0;
            frac += 0.2f;
        }
        pos.x += dir[0] * frac;
        pos.y += dir[1] * frac;
        pos.z += dir[2] * frac;
        if ((s8)didHit != 0) {
            f32 proj = -PSVECDotProduct(hitInfo.normal, dir);
            f32 dirLen;
            if (proj < 0.0f) {
                return;
            }
            dir[0] += proj * hitInfo.normal[0];
            dir[1] += proj * hitInfo.normal[1];
            dir[2] += proj * hitInfo.normal[2];
            dirLen = MagnitudeVector(dir);
            if (dirLen < 0.01f) {
                hitAny = 1;
                break;
            }
            dirLen = rayLen / dirLen;
            hitAny = 1;
            dir[0] *= dirLen;
            dir[1] *= dirLen;
            dir[2] *= dirLen;
            pos.x += hitInfo.normal[0] * pushOut;
            pos.y += hitInfo.normal[1] * pushOut;
            pos.z += hitInfo.normal[2] * pushOut;
        }
        totalFrac += frac;
        if (frac < 1e-6f) {
            break;
        }
    } while (totalFrac < 1.0f);

    *targetPos = pos;
    if (hitAny != 0) {
        *pushOutDist += g_fDeltaTimeSec;
        if (*pushOutDist > 1.8f) {
            *pushOutDist = 1.8f;
        }
    } else {
        *pushOutDist -= g_fDeltaTimeSec;
        if (*pushOutDist <= 0.0f) {
            *pushOutDist = 0.0f;
        }
    }
}
#pragma pop
void GetTrimmedCameraPos2();
void Camera_UpdatePosition_Default(void *camArg, void *prmArg)
{
    CarCameraInfo info;
    f32 mtx1[4][4] __attribute__((aligned(16)));
    f32 mtx2[4][4] __attribute__((aligned(16)));
    f32 carMtx[4][4] __attribute__((aligned(16)));
    f32 look[4] __attribute__((aligned(16)));
    f32 target[4] __attribute__((aligned(16)));
    f32 fwd[4] __attribute__((aligned(16)));
    f32 up[4] __attribute__((aligned(16)));
    f32 v[4] __attribute__((aligned(16)));
    f32 axis1[4] __attribute__((aligned(16)));
    f32 q1[4] __attribute__((aligned(16)));
    f32 acc1[4] __attribute__((aligned(16)));
    f32 dir1[4] __attribute__((aligned(16)));
    f32 out1[4] __attribute__((aligned(16)));
    f32 axis2[4] __attribute__((aligned(16)));
    f32 q2[4] __attribute__((aligned(16)));
    f32 acc2[4] __attribute__((aligned(16)));
    f32 dir2[4] __attribute__((aligned(16)));
    f32 out2[4] __attribute__((aligned(16)));
    f32 d[4] __attribute__((aligned(16)));
    f32 tmp4[4] __attribute__((aligned(16)));
    f32 tmpf;
    Camera *cam = (Camera *)camArg;
    f32 *prm = (f32 *)prmArg;
    PlayerCar *car;
    s32 i;
    register s32 cell;
    unsigned long n;
    s8 inside;
    register long lim;
    void *vol;
    f32 scale;
    f32 t;
    f32 mag;
    f32 inv;
    f32 ang;
    f32 damp, k1, k2, rem, step;
    f32 ax, ay, az, fx, fy, fz, dx, dy, dz;

    scale = g_float_one;
    car = cam->player->car;
    ((void (**)(void *, u8, void *))car->vtable)[THING_VT_GET_CAMERA_ORIENTATION_INFO](car, cam->player->viewIndex, &info);
    *(Vec4Words *)target = *(Vec4Words *)info.relativePos;
    if (g_float_zero != info.weight) {
        car = cam->player->car;
        if (car->forward[1] < (-0.4f) && car->up[1] < 0.6f) {
            cam->noLeadTimer = 700;
        }
        *(Vec4Words *)up = *(Vec4Words *)info.lookDir;
    } else {
        up[0] = g_float_zero;
        up[1] = g_float_one;
        up[2] = g_float_zero;
    }
    if (cam->noLeadTimer > 0) {
        scale = g_float_zero;
        cam->noLeadTimer -= g_iDeltaTimeMS;
    }
    t = 3.5e2f * scale;
    t = t * info.weight + 0.1f;
    car = cam->player->car;
    look[0] = car->forward[0] * t + car->velocity[0];
    look[1] = car->forward[1] * t + car->velocity[1];
    look[2] = car->forward[2] * t + car->velocity[2];
    Gfx_SetProjectionMatrix(prm[0]);
    mag = PSVECSquareMag(look);
    if (mag > 8.0e1f) {
        inv = g_float_one / Sqrt(mag);
        *(Struct16 *)v = *(Struct16 *)look;
        v[0] *= inv;
        v[1] *= inv;
        v[2] *= inv;
        *(Vec4Words *)cam->lookDir = *(Vec4Words *)v;
    }

    inside = 0;
    cell = VolumeManager_GetVolumeCellIndex(cam->player->car->position);
    n = VolumeManager_GetNumVolumesOfTypeByCell(3, cell);
    car = cam->player->car;
    if (car->vtable != (void *)g_carAVTable || car->airTime == 0) {
        ang = g_float_zero;
        for (i = 0; i < n; i++) {
            tmpf = ang;
            vol = VolumeManager_GetVolumeTypeByIndexByCell(3, i, cell);
            if (IsPointWithinVolume((s32)cam->player->car->position, vol, &tmpf)) {
                inside = 1;
            }
        }
    }
    if (inside) {
        if (g_float_zero != info.weight) {
            *(Vec4Words *)fwd = *(Vec4Words *)info.lookDir;
        }
    } else {
        fwd[0] = g_float_zero;
        fwd[1] = g_float_one;
        fwd[2] = g_float_zero;
    }

    PSVECCrossProduct(cam->springUp, fwd, axis1);
    ang = MagnitudeVector(axis1);
    if (ang > 1.0e-7f) {
        inv = g_float_one / ang;
        *(Vec4Words *)acc1 = lbl_800CC520;
        axis1[0] *= inv;
        axis1[1] *= inv;
        axis1[2] *= inv;
        if (PSVECDotProduct(cam->springUp, info.lookDir) < g_float_zero ||
            PSVECDotProduct(cam->springUp, fwd) < g_float_zero || ang > 0.31415927f) {
            f32 k = 13.978342f;
            acc1[0] = axis1[0] * k;
            acc1[1] = axis1[1] * k;
            acc1[2] = axis1[2] * k;
        } else {
            f32 k = 13.978342f;
            acc1[0] = 0.01f * (axis1[0] * k);
            acc1[1] = 0.01f * (axis1[1] * k);
            acc1[2] = 0.01f * (axis1[2] * k);
        }
        acc1[0] -= 5.5f * cam->springUpSpin[0];
        acc1[1] -= 5.5f * cam->springUpSpin[1];
        acc1[2] -= 5.5f * *(f32 *)((s32)cam + (unsigned short)0x148);
        cam->springUpSpin[0] += acc1[0] * g_fDeltaTimeSec;
        cam->springUpSpin[1] += acc1[1] * g_fDeltaTimeSec;
        cam->springUpSpin[2] += acc1[2] * g_fDeltaTimeSec;
        mag = MagnitudeVector(cam->springUpSpin);
        inv = g_float_one / mag;
        if (mag > 1.0e-6f) {
            if (mag > 3.0f) {
                f32 s = 3.0f * inv;
                cam->springUpSpin[0] *= s;
                cam->springUpSpin[1] *= s;
                cam->springUpSpin[2] *= s;
            }
            *(Vec4Words *)dir1 = *(Vec4Words *)cam->springUpSpin;
            dir1[0] = cam->springUpSpin[0] * inv;
            dir1[1] = cam->springUpSpin[1] * inv;
            dir1[2] = cam->springUpSpin[2] * inv;
            if (ang < 0.2f) {
                mag *= ang / 0.2f;
            }
            GenerateQuaternion(dir1, q1, mag * g_fDeltaTimeSec);
            QuaternionToSubMatrix(q1, mtx1);
            XformVecOrientation(mtx1, cam->springUp, out1);
            *(Vec4Words *)cam->springUp = *(Vec4Words *)out1;
        }
    }

    PSVECCrossProduct(cam->springRoll, up, axis2);
    ang = MagnitudeVector(axis2);
    if (ang > 1.0e-7f) {
        inv = g_float_one / ang;
        *(Vec4Words *)acc2 = lbl_800CC530;
        axis2[0] *= inv;
        axis2[1] *= inv;
        axis2[2] *= inv;
        if (PSVECDotProduct(cam->springRoll, up) < g_float_zero || ang > 0.31415927f) {
            f32 k = 13.978342f;
            acc2[0] = axis2[0] * k;
            acc2[1] = axis2[1] * k;
            acc2[2] = axis2[2] * k;
        } else {
            f32 k = 13.978342f;
            acc2[0] = 0.01f * (axis2[0] * k);
            acc2[1] = 0.01f * (axis2[1] * k);
            acc2[2] = 0.01f * (axis2[2] * k);
        }
        acc2[0] -= 4.5f * cam->springRollSpin[0];
        acc2[1] -= 4.5f * cam->springRollSpin[1];
        acc2[2] -= 4.5f * cam->springRollSpin[2];
        cam->springRollSpin[0] += acc2[0] * g_fDeltaTimeSec;
        cam->springRollSpin[1] += acc2[1] * g_fDeltaTimeSec;
        cam->springRollSpin[2] += acc2[2] * g_fDeltaTimeSec;
        mag = MagnitudeVector(cam->springRollSpin);
        inv = g_float_one / mag;
        if (mag > 1.0e-6f) {
            if (mag > 5.0f) {
                f32 s = 5.0f * inv;
                cam->springRollSpin[0] *= s;
                cam->springRollSpin[1] *= s;
                cam->springRollSpin[2] *= s;
            }
            *(Vec4Words *)dir2 = *(Vec4Words *)cam->springRollSpin;
            dir2[0] = cam->springRollSpin[0] * inv;
            dir2[1] = cam->springRollSpin[1] * inv;
            dir2[2] = cam->springRollSpin[2] * inv;
            if (ang < 0.2f) {
                mag *= ang / 0.2f;
            }
            GenerateQuaternion(dir2, q2, mag * g_fDeltaTimeSec);
            QuaternionToSubMatrix(q2, mtx2);
            XformVecOrientation(mtx2, cam->springRoll, out2);
            *(Vec4Words *)cam->springRoll = *(Vec4Words *)out2;
        }
    }

    k1 = 2.0f * prm[3];
    damp = -prm[4];
    rem = g_fDeltaTimeSec;
    step = 0.017f;
    k2 = k1 * prm[6];
    while (rem > step) {
        fx = k1 * (cam->lookDir[0] - cam->look[0]);
        dx = damp * cam->lookVel[0];
        ay = cam->lookDir[1];
        rem -= step;
        fy = k2 * (ay - cam->look[1]);
        dy = damp * cam->lookVel[1];
        fz = k1 * (cam->lookDir[2] - cam->look[2]);
        dz = damp * cam->lookVel[2];
        ax = fx + dx;
        cam->look[0] += cam->lookVel[0] * step;
        ay = fy + dy;
        az = fz + dz;
        cam->look[1] += cam->lookVel[1] * step;
        cam->look[2] += cam->lookVel[2] * step;
        cam->lookVel[0] += step * ax;
        cam->lookVel[1] += step * ay;
        cam->lookVel[2] += step * az;
    }
    fx = k1 * (cam->lookDir[0] - cam->look[0]);
    dx = damp * cam->lookVel[0];
    k2 *=  (cam->lookDir[1] - cam->look[1]);
    dy = damp * cam->lookVel[1];
    fz = k1 * (cam->lookDir[2] - cam->look[2]);
    dz = damp * cam->lookVel[2];
    ax = fx + dx;
    cam->look[0] += cam->lookVel[0] * rem;
    ay = k2 + dy;
    az = fz + dz;
    cam->look[1] += cam->lookVel[1] * rem;
    cam->look[2] += cam->lookVel[2] * rem;
    cam->lookVel[0] += rem * ax;
    cam->lookVel[1] += rem * ay;
    cam->lookVel[2] += rem * az;

    *(Vec4Words *)cam->fwd = *(Vec4Words *)cam->look;
    cam->fwd[0] -= cam->springRoll[0] * prm[5];
    cam->fwd[1] -= cam->springRoll[1] * prm[5];
    cam->fwd[2] -= cam->springRoll[2] * prm[5];
    if (PSVECSquareMag((f32 *)cam->fwd)) {
        PSVECNormalize((f32 *)cam->fwd, (f32 *)cam->fwd);
    }
    cam->pos[0] = target[0] - prm[1] * cam->fwd[0] + cam->springRoll[0] * prm[2];
    cam->pos[1] = target[1] - prm[1] * cam->fwd[1] + cam->springRoll[1] * prm[2];
    cam->pos[2] = target[2] - prm[1] * cam->fwd[2] + cam->springRoll[2] * prm[2];

    car = cam->player->car;
    if (car->vtable == (void *)g_carAVTable) {
        f32 w;
        f32 om;
        *(Struct64 *)carMtx = *(Struct64 *)car->orientation;
        lim = car->config->stats->boxIndex;
        XformVec(car->orientation, car->centerOfMass, carMtx[3]);
        GetTrimmedCameraPos2(info.shapeOffset, cam->pos, &cam->trim, lim, carMtx);
        PSVECSubtract((s32)target, (s32)cam->pos, d);
        if (PSVECSquareMag(d)) {
            PSVECNormalize(d, d);
        }
        w = cam->trim;
        om = g_float_one - w;
        tmp4[0] = d[0] * w + cam->fwd[0] * om;
        tmp4[1] = d[1] * w + cam->fwd[1] * om;
        tmp4[2] = d[2] * w + cam->fwd[2] * om;
        *(Vec4Words *)cam->fwd = *(Vec4Words *)tmp4;
        if (PSVECSquareMag((f32 *)cam->fwd)) {
            PSVECNormalize((f32 *)cam->fwd, (f32 *)cam->fwd);
        }
    }
    PSVECCrossProduct(cam->springUp, cam->fwd, cam->right);
    PSVECCrossProduct(cam->fwd, cam->right, cam->up);
    if (PSVECSquareMag((f32 *)cam->right)) {
        PSVECNormalize((f32 *)cam->right, (f32 *)cam->right);
    }
    if (PSVECSquareMag((f32 *)cam->up)) {
        PSVECNormalize((f32 *)cam->up, (f32 *)cam->up);
    }
}


typedef struct CameraZoomParam {
    u8 pad0[0x10];
    f32 zoom;            /* 0x10 */
} CameraZoomParam;

/* Positions the camera near a target with a sinusoidal wobble along its right axis, rebuilds its orientation basis looking at the focus point, and sets a distance-scaled field of view (clamped 6..150). */
void Camera_UpdatePosition_Zoom_Generic(Camera *cam, CameraZoomParam *zoomParam, f32 *basePos, void *focus, f32 zoomScale, f32 wobbleAmp) {
    Vec4Words pos __attribute__((aligned(16)));
    Vec4Words up __attribute__((aligned(16)));
    f32 dir[3];
    f32 invLen;
    f32 fov;
    f32 dist;

    pos = *(Vec4Words *)basePos;
    cam->angle = 0.2f * g_fDeltaTimeSec + cam->angle;
    ((f32 *)&pos)[0] = wobbleAmp * (cam->right[0] * (f32)sin(cam->angle)) + basePos[0];
    ((f32 *)&pos)[1] = wobbleAmp * (cam->right[1] * (f32)sin(cam->angle)) + basePos[1];
    ((f32 *)&pos)[2] = wobbleAmp * (cam->right[2] * (f32)sin(cam->angle)) + basePos[2];
    up = lbl_800CC570;
    PSVECSubtract((s32)focus, (s32)&pos, dir);
    dist = MagnitudeVector(dir);
    invLen = g_float_one / dist;
    fov = zoomParam->zoom * (zoomScale * (zoomScale * (f32)atan2(40.0, dist)));
    cam->fwd[0] = dir[0] * invLen;
    cam->fwd[1] = dir[1] * invLen;
    cam->fwd[2] = dir[2] * invLen;
    PSVECCrossProduct(&up, cam->fwd, cam->right);
    PSVECCrossProduct(cam->fwd, cam->right, cam->up);
    invLen = g_float_one / MagnitudeVector(cam->right);
    cam->right[0] *= invLen;
    cam->right[1] *= invLen;
    cam->right[2] *= invLen;
    invLen = g_float_one / MagnitudeVector(cam->up);
    cam->up[0] *= invLen;
    cam->up[1] *= invLen;
    cam->up[2] *= invLen;
    if (fov > 150.0f) {
        fov = 150.0f;
    }
    if (fov < 6.0f) {
        fov = 6.0f;
    }
    Gfx_SetProjectionMatrix(fov);
    *(Vec4Words *)cam->pos = pos;
    PSVECSubtract((s32)cam->pos, (s32)(&((f32 *)&pos)[0]), cam->vel);
}

/* Camera_LookAt and Camera_Orbit are unused here, but Camera_Orbit's up vector is still
   emitted into .rodata (the original has it), so they stay. */
/* Points the camera at `at` from its current position, building the basis with `up`. */
static inline void Camera_LookAt(Camera *cam, f32 *at, f32 *up)
{
    PSVECSubtract((s32)at, (s32)cam->pos, cam->fwd);
    if (PSVECSquareMag(cam->fwd)) {
        PSVECNormalize(cam->fwd, cam->fwd);
    }
    PSVECCrossProduct(up, cam->fwd, cam->right);
    PSVECCrossProduct(cam->fwd, cam->right, cam->up);
    if (PSVECSquareMag(cam->right)) {
        PSVECNormalize(cam->right, cam->right);
    }
    if (PSVECSquareMag(cam->up)) {
        PSVECNormalize(cam->up, cam->up);
    }
}

/* Circles the camera around `center` at `radius`, `height` above it, turning at `speed`. */
static inline void Camera_Orbit(Camera *cam, f32 *target, f32 *center, f32 fov, f32 radius, f32 height, f32 speed)
{
    f32 up[4] = {0.0f, 1.0f, 0.0f, 0.0f};
    f32 dir[4];
    f32 pos[4];
    f32 s, c;

    cam->angle = speed * g_fDeltaTimeSec + cam->angle;
    s = sin(cam->angle);
    c = cos(cam->angle);
    pos[0] = radius * s + center[0];
    pos[1] = center[1] + height;
    pos[2] = radius * c + center[2];
    PSVECSubtract((s32)target, (s32)pos, dir);
    GetTrimmedCameraPos(cam, (CamVec4 *)target, (CamVec4 *)dir, &cam->trim, g_float_one);
    Camera_LookAt(cam, target, up);
    Gfx_SetProjectionMatrix(fov);
}

/* Camera fields used when resolving a trigger action's location. */
typedef struct TriggerCamera {
    u8 pad_00[0x60];
    Vec4Words position;     /* 0x60 */
    u8 pad_70[0x44];
    void *triggerParams;    /* 0xB4 */
} TriggerCamera;
/* Collision body of a thing; flags at 0x6C. */
typedef struct ThingBody {
    u8 pad_00[0x6C];
    u32 flags;              /* 0x6C: 0x80 = ignore rays */
} ThingBody;
/* Thing fields used when resolving a trigger action's location. */
typedef struct LocationThing {
    u8 pad_00[0x40];
    Vec4Words position;     /* 0x40 */
    u8 pad_50[0x24];
    u32 flags;              /* 0x74 */
    u8 pad_78[0x1C];
    ThingBody *body;        /* 0x94 */
} LocationThing;

static inline u32 *Camera_GetTriggerParams(Camera *cam)
{
    return cam->params;
}

/* Reads a location descriptor from a trigger action's word stream (kind, then its operands) and writes
   the resulting world position into `outPos`. Returns the number of stream words consumed. */
s32 Camera_TriggerActionGetLocation(u8 *self, u32 *stream, f32 *outPos)
{
    LocationThing *thing;
    LocationThing *src;
    s32 i;
    f32 localOffsetA[4] __attribute__((aligned(16)));
    f32 localOffsetB[4] __attribute__((aligned(16)));

    i = 0;
    switch (stream[i++]) {
    case 5:
        *(Vec4Words *)outPos = ((TriggerCamera *)self)->position;
        break;
    case 6:
        *(Vec4Words *)outPos = *(Vec4Words *)stream[i++];
        outPos[0] += *(f32 *)&stream[i++];
        outPos[1] += *(f32 *)&stream[i++];
        outPos[2] += *(f32 *)&stream[i++];
        break;
    case 4:
        /* record kind 4 (not identified) keeps its thing at 0x10 */
        src = *(LocationThing **)(stream[i++] + 0x10);
        localOffsetA[0] = *(f32 *)&stream[i++];
        localOffsetA[1] = *(f32 *)&stream[i++];
        localOffsetA[2] = *(f32 *)&stream[i++];
        XformVec((u8 *)src + 0x10, localOffsetA, outPos);
        break;
    case 3:
        outPos[0] = ((f32 *)stream[i])[0];
        outPos[1] = ((f32 *)stream[i])[1];
        outPos[2] = ((f32 *)stream[i])[2];
        i++;
        outPos[0] += *(f32 *)&stream[i++];
        outPos[1] += *(f32 *)&stream[i++];
        outPos[2] += *(f32 *)&stream[i++];
        break;
    case 2:
        src = (LocationThing *)((DestructiblePlacement *)stream[i++])->thing;
        if (src == 0) {
            *(Vec4Words *)outPos = *(Vec4Words *)stream[i - 1];
        } else {
            *(Vec4Words *)outPos = src->position;
        }
        outPos[0] += *(f32 *)&stream[i++];
        outPos[1] += *(f32 *)&stream[i++];
        outPos[2] += *(f32 *)&stream[i++];
        break;
    case 1:
        thing = (LocationThing *)((VehiclePlacement *)stream[i++])->car;
        localOffsetB[0] = *(f32 *)&stream[i++];
        localOffsetB[1] = *(f32 *)&stream[i++];
        localOffsetB[2] = *(f32 *)&stream[i++];
        g_pNoRayCollideThing = (u32)thing;
        if (thing->body != 0) {
            thing->body->flags |= 0x80;
        }
        if (thing->flags & 0x201000) {
            ((TriggerCamera *)self)->triggerParams = g_triggerAction_params_default;
        }
        if (thing != 0) {
            XformVec((u8 *)thing + 0x10, localOffsetB, outPos);
        }
        break;
    }
    return i;
}

/* Mode 4 parameters: the camera sits on a node of the car's model. */
typedef struct CameraNodeParam {
    f32 offset[4];          /* 0x00 in the node's frame */
    u8 pad10[4];
    u16 node;               /* 0x14 */
} CameraNodeParam;

void Camera_UpdatePosition(Camera *cam)
{
  struct ZoomParam
  {
    u8 pad0[0x10];
    f32 zoom;
  };
  CarCameraInfo info __attribute__((aligned(16)));
  struct ZoomParam zp __attribute__((aligned(16)));
  Vec4Words oldPos __attribute__((aligned(16)));
  f32 a27[4] __attribute__((aligned(16)));
  f32 b27[4] __attribute__((aligned(16)));
  f32 a29[4] __attribute__((aligned(16)));
  f32 b29[4] __attribute__((aligned(16)));
  f32 a28[4] __attribute__((aligned(16)));
  f32 b28[4] __attribute__((aligned(16)));
  f32 up30[4];
  f32 dir30[4];
  f32 pos30[4];
  f32 vac[4];
  f32 v9c[4];
  f32 v8c[4];
  f32 up27[4];
  f32 up28[4];
  f32 dir28[4];
  f32 pos28[4];
  f32 up3[4];
  f32 dir3[4];
  f32 pos3[4];
  f32 s;
  f32 c;
  f32 fov28;
  f32 radius;
  f32 height;
  f32 speed;
  f32 fov;
  f32 dist;
  f32 cs;
  f32 sn;
  Vec4Words *rodata = (Vec4Words *)lbl_800CC4F0;
  CameraPoint *point;
  u8 *zoomParam;
  u8 *center;
  CameraNodeParam *keyParam;
  s32 i;
  u8 *np;
  f32 scale;
  oldPos = *((Vec4Words *) cam->pos);
  info.pointAddr = 0;
  info.fov = 6.0e1f;
  *((Struct64 *) info.transform) = g_identity;
  if (cam->player != 0)
  {
    cam->player->flags &= ~0x80;
  }
  {
  u32 *params = Camera_GetTriggerParams(cam);
  switch (params[0])
  {
    case 30:
      if (*(u8 **) cam != 0)
    {
      if (((u8 *)cam->player->car) != 0)
      {
        g_pNoRayCollideThing = (u32) ((u8 *)cam->player->car);
        if (!(cam->player->car->flags & 0x201000))
        {
          ((void (**)(void *, u8, void *))cam->player->car->vtable)[THING_VT_GET_CAMERA_ORIENTATION_INFO](cam->player->car, cam->player->viewIndex, &info);
          if (cam->player->viewIndex > info.numPoints)
          {
            cam->player->viewIndex -= (u8) info.numPoints;
          }
          *((Struct64 *) cam->mtx) = *((Struct64 *) cam->player->car->orientation);
        }
        else
        {
          *((Struct64 *) info.transform) = *((Struct64 *) cam->mtx);
        }
      }
      else
      {
        *((Vec4Words *) up30) = rodata[6];
        *((f32 *) &cam->angle) = (0.3f * g_fDeltaTimeSec) + cam->angle;
        s = sin(cam->angle);
        c = cos(cam->angle);
        pos30[0] = (15.0f * s) + cam->lookAt[0];
        pos30[1] = cam->lookAt[1] + lbl_803C7BB8;
        pos30[2] = (15.0f * c) + cam->lookAt[2];
        PSVECSubtract((s32) cam->lookAt, (s32) pos30, dir30);
        GetTrimmedCameraPos(cam, (CamVec4 *) cam->lookAt, (CamVec4 *) dir30, (f32 *) &cam->trim, g_float_one);
        PSVECSubtract((s32) &((f32 *) cam)[0x10], (s32) cam->pos, cam->fwd);
        if (PSVECSquareMag((f32 *) cam->fwd))
        {
          PSVECNormalize((f32 *) cam->fwd, (f32 *) cam->fwd);
        }
        PSVECCrossProduct(up30, cam->fwd, cam->right);
        PSVECCrossProduct(cam->fwd, cam->right, cam->up);
        if (PSVECSquareMag((f32 *) cam->right))
        {
          PSVECNormalize((f32 *) cam->right, (f32 *) cam->right);
        }
        if (PSVECSquareMag((f32 *) cam->up))
        {
          PSVECNormalize((f32 *) cam->up, (f32 *) cam->up);
        }
        Gfx_SetProjectionMatrix(6.0e1f);
        return;
      }
    }
      point = (CameraPoint *)info.pointAddr;
      if (point == 0)
    {
      g_pNoRayCollideThing = 0;
      *((Vec4Words *) cam->right) = *((Vec4Words *) &info.transform[0]);
      *((Vec4Words *) cam->up) = *((Vec4Words *) &info.transform[4]);
      *((Vec4Words *) cam->fwd) = *((Vec4Words *) &info.transform[8]);
      *((Vec4Words *) cam->pos) = *((Vec4Words *) &info.transform[12]);
      Gfx_SetProjectionMatrix(info.fov);
      if (((cam->obj != 0) && (cam->player != 0)) && (((u8 *)cam->player->car) != 0))
      {
        scale = g_worldData[0]->info->cameraLead;
        cam->obj->position[0] = (cam->player->car->velocity[0] * scale) + cam->pos[0];
        cam->obj->position[1] = (cam->player->car->velocity[1] * scale) + cam->pos[1];
        cam->obj->position[2] = (cam->player->car->velocity[2] * scale) + cam->pos[2];
      }
      return;
    }
      switch (point->mode)
    {
      case 0:
        Camera_UpdatePosition_Default(cam, point->params);
        *((Vec4Words *) cam->vel) = *((Vec4Words *) ((u8 *)cam->player->car));
        break;

      case 2:
        zoomParam = point->params;
        ((void (**)(void *, void *))cam->player->car->vtable)[THING_VT_GET_TARGET_POS](cam->player->car, v9c);
        PSVECSubtract((s32) v9c, (s32) cam->pos, vac);
        dist = g_float_one;
        if (RayHitsTerrainAndObjects(cam->pos, vac, &dist, 0))
      {
        np = (u8 *) NavHolder_GetNavPoint(NavHolder_FindIndexOfNearestNavPoint(v9c, -1));
        if (np != 0)
        {
          *((Vec4Words *) cam->pos) = *((Vec4Words *) np);
        }
      }
        Camera_UpdatePosition_Zoom_Generic(cam, (CameraZoomParam *)zoomParam, (f32 *)cam->pos, v9c, cam->player->car->radius, g_float_zero);
        PSVECSubtract((s32) &((f32 *) cam)[0x18], (s32) (&oldPos), cam->vel);
        break;

      case 3:
      {
        f32 *orbitParam;
        orbitParam = point->params;
        *((f32 *) &cam->angle) = (orbitParam[7] * g_fDeltaTimeSec) + cam->angle;
        SinCosRad(&sn, &cs, *((f32 *) &cam->angle));
        if (((u8 *)cam->player->car) != 0)
      {
        ((void (**)(void *, void *))cam->player->car->vtable)[THING_VT_GET_TARGET_POS](cam->player->car, v8c);
        center = (u8 *) v8c;
      }
      else
      {
        center = (u8 *)cam->lookAt;
      }
        *((Vec4Words *) up3) = rodata[6];
        *((f32 *) &cam->angle) = (orbitParam[7] * g_fDeltaTimeSec) + cam->angle;
        s = sin(cam->angle);
        c = cos(cam->angle);
        pos3[0] = (orbitParam[5] * s) + ((f32 *) center)[0];
        pos3[1] = ((f32 *) center)[1] + orbitParam[6];
        pos3[2] = (orbitParam[5] * c) + ((f32 *) center)[2];
        PSVECSubtract((s32) center, (s32) pos3, dir3);
        GetTrimmedCameraPos(cam, (CamVec4 *) center, (CamVec4 *) dir3, (f32 *) &cam->trim, g_float_one);
        PSVECSubtract((s32) center, (s32) cam->pos, cam->fwd);
        if (PSVECSquareMag((f32 *) cam->fwd))
      {
        PSVECNormalize((f32 *) cam->fwd, (f32 *) cam->fwd);
      }
        PSVECCrossProduct(up3, cam->fwd, cam->right);
        PSVECCrossProduct(cam->fwd, cam->right, cam->up);
        if (PSVECSquareMag((f32 *) cam->right))
      {
        PSVECNormalize((f32 *) cam->right, (f32 *) cam->right);
      }
        if (PSVECSquareMag((f32 *) cam->up))
      {
        PSVECNormalize((f32 *) cam->up, (f32 *) cam->up);
      }
        Gfx_SetProjectionMatrix(orbitParam[4]);
        *((Vec4Words *) cam->vel) = *((Vec4Words *) g_zeroVector);
        break;
      }

      case 4:
        keyParam = point->params;
        if (((u8 *)cam->player->car->vtable) == g_carAVTable)
      {
        PlayerCar *thing = cam->player->car;
        *((Vec4Words *) cam->right) = *(Vec4Words *) thing->nodeMatrices[keyParam->node].right;
        *((Vec4Words *) cam->up) = *(Vec4Words *) thing->nodeMatrices[keyParam->node].up;
        *((Vec4Words *) cam->fwd) = *(Vec4Words *) thing->nodeMatrices[keyParam->node].forward;
        *((Vec4Words *) cam->pos) = *(Vec4Words *) thing->nodeMatrices[keyParam->node].position;
        XformVec(&thing->nodeMatrices[keyParam->node], keyParam, cam->pos);
      }
      else
        if (((u8 *)cam->player->car->vtable) == g_lookerVTable)
      {
        /* a free-look Looker (Looker.c): Looker.target at 0xBC is the car it watches */
        PlayerCar *looker = *((PlayerCar **) (((u8 *)cam->player->car) + 0xBC));
        if (looker->nodeMatrices != 0)
        {
          *((Vec4Words *) cam->right) = *(Vec4Words *) looker->nodeMatrices[keyParam->node].right;
          *((Vec4Words *) cam->up) = *(Vec4Words *) looker->nodeMatrices[keyParam->node].up;
          *((Vec4Words *) cam->fwd) = *(Vec4Words *) looker->nodeMatrices[keyParam->node].forward;
          *((Vec4Words *) cam->pos) = *(Vec4Words *) looker->nodeMatrices[keyParam->node].position;
          XformVec(&looker->nodeMatrices[keyParam->node], keyParam, cam->pos);
        }
      }
        Gfx_SetProjectionMatrix(6.0e1f);
        *((Vec4Words *) cam->vel) = *((Vec4Words *) ((u8 *)cam->player->car));
        break;

    }

      break;

    case 27:
      *((Vec4Words *) a27) = rodata[9];
      *((Vec4Words *) b27) = rodata[10];
      i = 1;
      fov = *((f32 *) (&params[i++]));
      i += Camera_TriggerActionGetLocation((u8 *)cam, &params[i], b27);
      Camera_TriggerActionGetLocation((u8 *)cam, &params[i], a27);
      *((Vec4Words *) up27) = rodata[5];
      *((Vec4Words *) cam->pos) = *((Vec4Words *) b27);
      PSVECSubtract((s32) a27, (s32) cam->pos, cam->fwd);
      if (PSVECSquareMag((f32 *) cam->fwd))
    {
      PSVECNormalize((f32 *) cam->fwd, (f32 *) cam->fwd);
    }
      PSVECCrossProduct(up27, cam->fwd, cam->right);
      PSVECCrossProduct(cam->fwd, cam->right, cam->up);
      if (PSVECSquareMag((f32 *) cam->right))
    {
      PSVECNormalize((f32 *) cam->right, (f32 *) cam->right);
    }
      if (PSVECSquareMag((f32 *) cam->up))
    {
      PSVECNormalize((f32 *) cam->up, (f32 *) cam->up);
    }
      Gfx_SetProjectionMatrix(fov);
      break;

    case 29:
      *((Vec4Words *) a29) = rodata[11];
      *((Vec4Words *) b29) = rodata[12];
      zp.zoom = 0.014f;
      i = 1;
      i += Camera_TriggerActionGetLocation((u8 *)cam, &params[i], b29);
      Camera_TriggerActionGetLocation((u8 *)cam, &params[i], a29);
      Camera_UpdatePosition_Zoom_Generic(cam, (CameraZoomParam *)&zp, (f32 *)b29, a29, 1.0e1f, g_float_zero);
      break;

    case 28:
      *((Vec4Words *) a28) = rodata[13];
      *((Vec4Words *) b28) = rodata[14];
      i = 1;
      fov28 = *((f32 *) (&params[i++]));
      radius = *((f32 *) (&params[i++]));
      height = *((f32 *) (&params[i++]));
      speed = *((f32 *) (&params[i++]));
      i += Camera_TriggerActionGetLocation((u8 *)cam, &params[i], b28);
      Camera_TriggerActionGetLocation((u8 *)cam, &params[i], a28);
      *((Vec4Words *) up28) = rodata[6];
      *((f32 *) &cam->angle) = (speed * g_fDeltaTimeSec) + cam->angle;
      s = sin(cam->angle);
      c = cos(cam->angle);
      pos28[0] = (radius * s) + b28[0];
      pos28[1] = b28[1] + height;
      pos28[2] = (radius * c) + b28[2];
      PSVECSubtract((s32) a28, (s32) pos28, dir28);
      GetTrimmedCameraPos(cam, (CamVec4 *) a28, (CamVec4 *) dir28, (f32 *) &cam->trim, g_float_one);
      PSVECSubtract((s32) &((f32 *) a28)[0], (s32) cam->pos, cam->fwd);
      if (PSVECSquareMag((f32 *) cam->fwd))
    {
      PSVECNormalize((f32 *) cam->fwd, (f32 *) cam->fwd);
    }
      PSVECCrossProduct(up28, cam->fwd, cam->right);
      PSVECCrossProduct(cam->fwd, cam->right, cam->up);
      if (PSVECSquareMag((f32 *) cam->right))
    {
      PSVECNormalize((f32 *) cam->right, (f32 *) cam->right);
    }
      if (PSVECSquareMag((f32 *) cam->up))
    {
      PSVECNormalize((f32 *) cam->up, (f32 *) cam->up);
    }
      Gfx_SetProjectionMatrix(fov28);
      if ((((u8 *)cam->player->car) != 0) && (((u8 *)cam->player->car->vtable) == g_carAVTable))
      {
        if (((cam->player->car->stuckTime > 0) || (cam->player->car->airTime <= 0)) && (cam->player->car->up[1] < 0.5f))
        {
          *((void **) &cam->params) = g_triggerAction_params_default;
        }
      }
      break;

  }

  }
  g_pNoRayCollideThing = 0;
  if (((cam->obj != 0) && (cam->player != 0)) && (((u8 *)cam->player->car) != 0))
  {
    scale = g_worldData[0]->info->cameraLead;
    cam->obj->position[0] = (cam->player->car->velocity[0] * scale) + cam->pos[0];
    cam->obj->position[1] = (cam->player->car->velocity[1] * scale) + cam->pos[1];
    cam->obj->position[2] = (cam->player->car->velocity[2] * scale) + cam->pos[2];
  }
}

typedef struct CameraTargetObj { u8 pad_00[0x6C]; u32 camFlags; } CameraTargetObj;

/* Sets the camera's target player, then flags every camera-manager entry's object (bit 0x10) and refreshes the player's interface. */
void Camera_SetPlayer(s32 *camera, s32 player) {
    u8 *manager;
    u32 i;
    u8 *entry;
    *camera = player;
    PlayerManager_ClearAllCameraFlags_PRIVATE();
    manager = g_cameraManager;
    i = 0;
    entry = manager;
    while (i < manager[0x640]) {
        CameraTargetObj *obj = *(CameraTargetObj **)entry;
        if (obj != NULL) {
            obj->camFlags |= 0x10;
        }
        entry += 0x190;
        i++;
    }
    Player_RefreshInterface(player);
}

/* Camera slot (0x190 bytes) fields touched when the global camera mode is set */
typedef struct CameraModeSlot {
    u8 pad00[0xB4];
    void *globalMode;       /* 0xB4: current mode entry */
    f32 modeTime;           /* 0xB8: reset to 0 on mode change */
    u8 padBC[0x190 - 0xBC];
} CameraModeSlot;
/* Points every active camera slot's mode back at the default (player) parameters. */
void CameraManager_ReturnAllToPlayer(void) {
    CameraModeSlot *camera;
    u32 i;
    i = 0;
    camera = (CameraModeSlot *)g_cameraManager;
    for (; i < g_cameraManager[0x640]; camera++, i++) {
        camera->globalMode = g_triggerAction_params_default;
    }
}

/* Sets the global camera mode: a single camera (mode 1-4) or every active camera otherwise. */
void CameraManager_SetCameraGlobalMode(u32 *mode) {
    CameraModeSlot *cam;
    u32 i;
    if (*mode >= 1 && *mode <= 4) {
        ((CameraModeSlot *)g_cameraManager)[*mode - 1].globalMode = (u8 *)mode + 4;
        ((CameraModeSlot *)g_cameraManager)[*mode - 1].modeTime = g_float_zero;
        return;
    }
    cam = (CameraModeSlot *)g_cameraManager;
    for (i = 0; i < g_cameraManager[0x640]; i++, cam++) {
        cam->globalMode = mode + ((u32)__cntlzw(*mode) >> 5);
        cam->modeTime = g_float_zero;
    }
}

typedef struct CameraEntry {
  u32 player;
  u8 pad_04[0x18C];
} CameraEntry;

/* Returns the camera entry owned by the given player, or NULL if none. */
void *CameraManager_GetCameraFromPlayer(u32 player)
{
  u32 i = 0;
  u32 count = g_cameraManager[0x640];
  for (; i < count; i++)
  {
    CameraEntry *cam = (CameraEntry *)(g_cameraManager + i * 0x190);
    if (cam->player == player)
    {
      return g_cameraManager + i * 0x190;
    }
  }
  return NULL;
}

typedef struct EmitterVtable {
    char pad_00[4];
    void (*release)(void *self);
} EmitterVtable;

typedef struct CameraEmitter {
    char pad_00[0x8C];
    EmitterVtable *vtable;
} CameraEmitter;

typedef struct CameraSlot {
    char pad_000[0x180];
    CameraEmitter *emitter;
    char pad_184[0xC];
} CameraSlot; /* size 0x190 */

typedef struct CameraManagerData {
    CameraSlot slots[4];
    u8 numCameras;
} CameraManagerData;

/* Releases every camera's emitter object (via its vtable) and clears the slot, then purges released things from the thing list. */
void CameraManager_ReleaseAllEmitters(void) {
    extern u8 g_thingManager[];
    CameraManagerData *manager = (CameraManagerData *)g_cameraManager;
    CameraSlot *slot = manager->slots;
    u32 i = 0;
    void *nullEmitter = 0;

    for (; i < manager->numCameras; slot++, i++) {
        CameraEmitter *emitter = slot->emitter;
        if (emitter != 0) {
            void (*release)(void *) = emitter->vtable->release;
            release(emitter);
            slot->emitter = nullEmitter;
        }
    }
    ThingManagerList_RemoveReleasedThings(g_thingManager + THING_MANAGER_ACTIVE_LIST);
}
