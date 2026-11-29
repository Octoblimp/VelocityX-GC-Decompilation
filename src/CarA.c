/* CarA: the car physics thing: forces, combos, damage, collision response, HUD
   info and item pickup. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "thing_params.h"
#include "world.h"
#include "item.h"
#include "thing.h"
#include "physical_object.h"

#pragma use_lmw_stmw on

typedef struct CoronaColor { u8 r, g, b, a; } CoronaColor;
typedef struct ThingParams {
    u32 pos[4];
    u32 rot[4];     /* 0x10: quaternion */
    u32 vel[4];
    u32 zero[4];
    u32 id;         /* 0x40: the sequence */
    s32 player;     /* 0x44: player it belongs to, 0 = none */
    f32 timeScale;  /* 0x48: EventSeqParams layout */
    f32 unk4C;
} ThingParams;
typedef struct Vec4Copy {
    u32 a;
    u32 b;
    u32 c;
    u32 d;
} __attribute__((aligned(16))) Vec4Copy;
typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Struct16 {
    u32 d[4];
} Struct16;

extern void *g_pSourcePlayer;
extern u8 g_thingManager[];
extern u32 g_iDeltaTimeMS;
extern u32 g_pNoRayCollideThing;
extern u8 g_carAVTable[];
extern f32 g_fDeltaTimeSec;
extern Struct64 g_identity;
extern u8 g_itemVTable[72];
extern u8 g_zeroVector[32];
extern u8 g_destructibleVTable[];
extern f32 g_frictionTable[9][10];

void Wheel_StopCarAirborne(s32);
void ProjectVectorToNormal(void *, void *);
void Create_Plane(void *, void *, void *);
s32 Thing_AddToGrid(void *, void *);
void CarA_Release();
s32 Thing_Init();
f32 MagnitudeVector();
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
f32 _fabs(f32);
void SubMatrixToQuaternion(void *, void *);
f32 RandomAdd(f32, f32);
void Create_Plane3(void *, void *, void *);
u32 GameSettings_GetCodeVariable();
NavPoint *NavHolder_GetNavPoint(s32);
s8 Player_IsHuman(void *);
int sprintf(void *, void *, ...);
void SinCosRad(f32 *, f32 *, f32);
void PSVECNormalize(f32 *, f32 *);
void Thing_ProcessEndEvent();
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
void GetComponentOfVector(f32 *, f32 *);
f64 acos(f64);
void Gfx_AnimExtractKeyFrame();
void Thing_Release();
void XformVec(void *, void *, void *);
void Gfx_DrawAnimGeometryAux(void *, void *, u32, s32);
f32 PSVECSquareDistance(f32 *a, f32 *b);
f32 Distance_Plane(void *, void *);
void MultiplyMatrix(void *, void *, void *);
void MotionState_InitAllSlavesNow(void *, void *, s32);
void ThingManagerList_Remove(void *, void *);
u32 ThingManagerList_GetByType(void *, s32);
void WildCardRack_Add();
void Gfx_DrawGeometry();
void Gfx_DrawGeometry_MatrixNotCached();
void QuaternionToSubMatrix(void *, void *);
f32 Gfx_GetMinCameraDistSquared(void *);
s32 ViewManager_GetViewFormat(void);
void GenerateQuaternion(void *, void *, f32);
void QuaternionMult(void *, void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
void *ThingManager_DARYL_CreateThing(s32, void *);
s32 NavHolder_FindIndexOfNearestNavPoint();
s32 RandomAdd_s32(s32, s32);
void MotionState_DrawSlaves(u8 *motionState, void *parentMtx);
void MotionState_ReleaseSlavesByType(void *, u8);
void ThingManagerList_Append(void **, void *);
void ThingManagerList_RemoveReleasedThings();
s32 StateManager_CurrState(void);


void MotionState_Init(u8 *stateArg, s8 blendFromPrev, u32 *unused);
void MotionState_ExtractBlendedKeyFrame(void *motionState, s32 dst);
void MotionState_DrawSlavesAttachCoronaOnly(void *motionState, void *parentMtx);
void SoundSource_Set(s32 sourceIndex, s32 prop, void *value);
s32 SoundManager_CreateSource(s32 keyed);
void SoundSource_Play(s32 sourceIndex);
void SoundSource_Stop(s32 sourceIndex);
u32 CameraManager_GetActiveCameras(void);

typedef struct { f64 m[8]; } CollisionMatrix;
/* The HUD values a car hands its player's interface (the vtable's fill-HUD-info slot). */
typedef struct CarInterfaceInfo {
    u8 pad00[4];
    u32 hudLayout;          /* 0x04: interface to create (CarHudSetup layout) */
    u32 hudX;               /* 0x08: screen offset */
    u32 hudY;               /* 0x0C */
    u32 health;             /* 0x10: percent */
    u32 speed;              /* 0x14 */
    u32 engineSpeed;        /* 0x18 */
    u8 pad1c[4];
    f32 nitro;              /* 0x20: in 300 ms steps */
    u8 pad24[8];
    f32 heightGauge;        /* 0x2C: from the car's height */
    u8 pad30[4];
    s8 weaponActive;        /* 0x34 */
    u8 pad35[3];
    u32 ammoPercent;        /* 0x38 */
    u32 ammoStep;           /* 0x3C */
    u32 pickupMessage;      /* 0x40: one-shot messages, see PlayerCar */
    char *stuntMessage;     /* 0x44 */
    char **scoreMessage;    /* 0x48 */
    char *failMessage;      /* 0x4C */
    u8 pad50[0x18];
    u32 weaponIcon;         /* 0x68 */
    s16 weaponHudValue;     /* 0x6C */
} CarInterfaceInfo;
typedef struct GibCreateParams {
    u32 position[4];
    u32 quaternion[4];
    u32 spin[4];
    u32 velocity[4];
    f32 gravity;    /* 0x40: DebrisSpawn layout */
    u32 id;
    u32 time;
    u32 mass;       /* 0x4C */
    u32 flags;
    u32 pad54[3];
} GibCreateParams;
typedef struct GibSlaveParams {
    u32 position[4];
    f32 quaternion[4];
    u32 velocity[4];
    u32 id;
    u32 flags;
    f32 range;      /* 0x38: EmitterParams layout */
    u32 pad3C;
} GibSlaveParams;

extern u8 g_physicalObjectVTable[];
extern char stunt_msg_buffer[];
extern u8 lbl_800CC5E0[]; /* the unit's .rodata initialiser images, one symbol in symbols.txt; read by offset */
extern u8 g_stunt1localString[4];
extern f32 kFloatHalf, kFloatZero, kFloatOne;
extern char g_stuntLossString[4];

void Wheel_PlayFrontalCollisionForce(s32, s32);
void *OConvexHullHolder_Get(void *owner);
f32 PhysicalProperties_CollideWithRay(void *, void *, void *, void *, void *, f32);
s8 GameSettings_IsCheatEnabled(s32);
void RandomNumberGenerator_GetRandomVector(void *);
void Gfx_AnimTraverseHeirarchyToMatrices(void *, u32, void *);
s32 CarA_PreMove_Control_HW(u8 *);
void CarA_StuntImpulse(void *, void *, void *);
f32 RandomNumberGenerator_GetRandomFloat(f32, f32);
void *ThingManager_DARYL_CreateSlave();
void Thing_CollideWithForceBoxes(void *);
void OConvexHullHolder_Release();
s32 CarA_StuntsGetNewOrientation(void *, void *, f32);
void LightManager_LightThing(void);
void Item_Release(void *);
s32 PlayerManager_PlayerHumanCount(void);
void MotionState_Release(void *);
void CarA_ComputeSuspensionForces(void *, void *, f32, f32);
s8 Timer_Interrupt300();
void CarA_SlaveWeaponHeartbeat();
void Thing_PassiveTargeting();
void Thing_CollideWithItems(u8 *self);
s32 Thing_CollideWithTeleporters(void *thing);
void CarA_StuntFail(void *car);
void Trail_AddSegment(u32 *trailHandle, void *posArg, void *dirArg, f32 widthB, f32 widthA, u16 texture, CoronaColor colorArg, s32 life);
s8 OBoxHitsTerrainAndObjectsZeroTimeEdgesOnly(void *, void *, void *);
void BuildOOBOffset(s32, void *, void *, void *);
void *CarA_GetOrientedCollision(void *);
void Input_SetForceFeedback(s32, s32, f32, f32);
s32 RayHitsTerrain(s32, s32, s32, s32);
void Trigger_ItemDropped(u32, u32);
void BuildOConvexHullOffset(void *, s32, void *, void *);
void Thing_GetCameraOrientationInfo(u8 *, u32, u8 *);
void Trigger_ItemPickedUp(u32, u32);
void Grid_FreeObject(void *);

typedef struct { f32 x, y, z, w; } CarAQuat;
typedef struct { CarAQuat q; f32 t[3]; f32 pad; } CarAKey;

/* A part of the car model that can be knocked off (MotionDef.parts). */
#define CAR_PART_DAMAGED 1  /* the damaged look: drawn only once the part is gone */
typedef struct CarPart {
    u8 flags;               /* 0x00: CAR_PART_* */
    u8 hasOffset;           /* 0x01 */
    u8 pad_02[2];
    u16 node;               /* 0x04 */
    u8 pad_06[2];
    void *geom;             /* 0x08: also the gib it flies off as */
    f32 *offset;            /* 0x0C: from the node, if hasOffset */
    f32 *slaveOffset;       /* 0x10: may be NULL */
    u32 effect;             /* 0x14: played where it comes off, 0 = none */
    u32 slave;              /* 0x18: attached to the flying part, 0 = none */
} CarPart;                  /* 0x1C */
typedef struct CarPartList {
    u32 count;
    CarPart *parts;
} CarPartList;

/* The start of a motion (animated model) definition, see AnimHandler.c. */
typedef struct MotionGeom {
    void *geom;             /* 0x00 */
    u16 mtxIndex;           /* 0x04 */
    u8 pad_06[2];
} MotionGeom;
typedef struct MotionDef {
    u32 geomCount;          /* 0x00 */
    void **geoms;           /* 0x04: animated geometry */
    u32 geomEntryCount;     /* 0x08 */
    MotionGeom *geomEntries; /* 0x0C: static geometry */
    u8 pad_10[4];
    u32 *matrixCount;       /* 0x14 */
    u8 pad_18[0x20];
    CarPartList *parts;     /* 0x38: cars only */
} MotionDef;

/* A convex hull's vertex data (PlayerCarStats.hull). */
typedef struct CarHull {
    u8 pad_00[0xC];
    u32 numVerts;           /* 0x0C */
    u8 pad_10[0xC];
    f32 (*verts)[4];        /* 0x1C */
} CarHull;

/* Builds the car's skeleton pose into `out`: the blended motion keyframe, then
   wheel spin rotations, then layers the extra animation tracks on top
   (quaternion multiply, translation add). */
void CarA_Extract_Keyframes(PlayerCar *car, CarAKey *out) {
    u32 *boneCountPtr;
    u32 i;
    PlayerCarConfig *config;
    CarWheelDef *wheel;
    CarAKey layer[64];
    f32 c, scale, time;
    boneCountPtr = car->model->matrixCount;
    MotionState_ExtractBlendedKeyFrame(car->motion, (s32)out);
    scale = kFloatHalf;
    c = kFloatZero;
    for (i = 0; i < car->config->wheelCount; i++) {
        wheel = &car->config->wheels[i];
        SinCosRad(&out[wheel->boneIndex].q.x, &out[wheel->boneIndex].q.w, scale * car->wheels[i].angle);
        out[wheel->boneIndex].q.y = c;
        out[wheel->boneIndex].q.z = c;
    }
    config = car->config;
    if (config->steerAnim != 0) {
        CarAKey *dst, *src;
        u32 n, k;
        time = 1.0e1f * (car->steerAngle / 0.7853982f);
        Gfx_AnimExtractKeyFrame(config->steerAnim, layer, *boneCountPtr, time * config->camera->steerAnimScale);
        n = *boneCountPtr;
        c = kFloatOne;
        for (k = 0, dst = out, src = layer; k < n; k++, dst++, src++) {
            if (c != src->q.w || kFloatZero != src->q.x || kFloatZero != src->q.y || kFloatZero != src->q.z) {
                CarAQuat t;
                QuaternionMult(dst, src, &t);
                dst->q = t;
            }
            dst->t[0] += src->t[0];
            dst->t[1] += src->t[1];
            dst->t[2] += src->t[2];
        }
    }
    if (car->config->motion->tracks[0] != 0) {
        CarAKey *src, *dst;
        u32 k, n;
        Gfx_AnimExtractKeyFrame(car->config->motion->tracks[0], layer, *boneCountPtr, -car->trackTime[0]);
        n = *boneCountPtr;
        c = kFloatOne;
        for (k = 0, dst = out, src = layer; k < n; k++, dst++, src++) {
            if (c != src->q.w || kFloatZero != src->q.x || kFloatZero != src->q.y || kFloatZero != src->q.z) {
                CarAQuat t;
                QuaternionMult(dst, src, &t);
                dst->q = t;
            }
            dst->t[0] += src->t[0];
            dst->t[1] += src->t[1];
            dst->t[2] += src->t[2];
        }
    }
    if (car->config->motion->tracks[1] != 0) {
        CarAKey *src, *dst;
        u32 k, n;
        Gfx_AnimExtractKeyFrame(car->config->motion->tracks[1], layer, *boneCountPtr, -car->trackTime[1]);
        n = *boneCountPtr;
        c = kFloatOne;
        for (k = 0, dst = out, src = layer; k < n; k++, dst++, src++) {
            if (c != src->q.w || kFloatZero != src->q.x || kFloatZero != src->q.y || kFloatZero != src->q.z) {
                CarAQuat t;
                QuaternionMult(dst, src, &t);
                dst->q = t;
            }
            dst->t[0] += src->t[0];
            dst->t[1] += src->t[1];
            dst->t[2] += src->t[2];
        }
    }
    if (car->config->motion->tracks[2] != 0) {
        CarAKey *src, *dst;
        u32 k, n;
        Gfx_AnimExtractKeyFrame(car->config->motion->tracks[2], layer, *boneCountPtr, -car->trackTime[2]);
        n = *boneCountPtr;
        c = kFloatOne;
        for (k = 0, dst = out, src = layer; k < n; k++, dst++, src++) {
            if (c != src->q.w || kFloatZero != src->q.x || kFloatZero != src->q.y || kFloatZero != src->q.z) {
                CarAQuat t;
                QuaternionMult(dst, src, &t);
                dst->q = t;
            }
            dst->t[0] += src->t[0];
            dst->t[1] += src->t[1];
            dst->t[2] += src->t[2];
        }
    }
}
/* Computes the diagonal of the car's inverse body inertia tensor from the
 * collision shape's bounding box (box or hull), offset by the center-of-mass
 * offset, and stores it in the car's tensor matrix (starting from identity). */
void CarA_InitInverseBodyInertiaTensor(u8 *carPtr) {
    f32 bounds[6][4] __attribute__((aligned(16)));  /* [0]=min, [1]=max, [3]/[4]=offset min/max */
    PlayerCar *car = (PlayerCar *)carPtr;
    PlayerCarStats *shape;
    s32 byteOffset;
    CarHull *hull;
    u32 vertIndex;
    f32 (*box)[4];
    f32 coord;
    f32 one;

    *(Struct64 *)car->invInertia = g_identity;

    shape = car->config->stats;
    switch (shape->shape) {
    case 0:
        box = shape->box;
        PSVECAdd(box[1], car->centerOfMass, bounds[4]);
        PSVECAdd(box[0], car->centerOfMass, bounds[3]);
        break;
    case 1:
        hull = shape->hull;
        bounds[0][2] = bounds[0][1] = bounds[0][0] = 9999.9f;
        bounds[1][2] = bounds[1][1] = bounds[1][0] = -9999.9f;
        vertIndex = 0;
        byteOffset = 0;
        for (; vertIndex < hull->numVerts; byteOffset += 0x10, vertIndex++) {
            coord = *(f32 *)((u8 *)hull->verts + byteOffset);
            if (bounds[0][0] > coord) bounds[0][0] = coord;
            coord = *(f32 *)((u8 *)hull->verts + byteOffset + 4);
            if (bounds[0][1] > coord) bounds[0][1] = coord;
            coord = *(f32 *)((u8 *)hull->verts + byteOffset + 8);
            if (bounds[0][2] > coord) bounds[0][2] = coord;
            coord = *(f32 *)((u8 *)hull->verts + byteOffset);
            if (bounds[1][0] < coord) bounds[1][0] = coord;
            coord = *(f32 *)((u8 *)hull->verts + byteOffset + 4);
            if (bounds[1][1] < coord) bounds[1][1] = coord;
            coord = *(f32 *)((u8 *)hull->verts + byteOffset + 8);
            if (bounds[1][2] < coord) bounds[1][2] = coord;
        }
        PSVECAdd(bounds[1], car->centerOfMass, bounds[4]);
        PSVECAdd(bounds[0], car->centerOfMass, bounds[3]);
        break;
    }
    one = kFloatOne;
    shape = car->config->stats;
    car->invInertia[0] = one / (shape->inertiaScale[0] * shape->mass * (bounds[4][1] * bounds[4][1] + bounds[4][2] * bounds[4][2]));
    shape = car->config->stats;
    car->invInertia[5] = one / (shape->inertiaScale[1] * shape->mass * (bounds[4][0] * bounds[4][0] + bounds[4][2] * bounds[4][2]));
    shape = car->config->stats;
    car->invInertia[10] = one / (shape->inertiaScale[2] * shape->mass * (bounds[4][0] * bounds[4][0] + bounds[4][1] * bounds[4][1]));
}

/* Copies the car's angular velocity vector into out. */
void CarA_GetAngularVelocity(void *carArg, void *out) {
    PlayerCar *car = (PlayerCar *)carArg;
    *(Vec4Words *)out = *(Vec4Words *)car->angularVelocity;
}

/* Byte offset of PlayerCar.navRoute: the death code walks the route by byte offset. */

#define CAR_NO_SOUND 0xFFFFFFFF /* PlayerCar sound sources when not allocated */

/* SoundSource_Set properties. */
#define SOUND_PROP_VOLUME   0
#define SOUND_PROP_PITCH    1
#define SOUND_PROP_NEAR     2   /* falloff range */
#define SOUND_PROP_FAR      3
#define SOUND_PROP_POSITION 5
#define SOUND_PROP_VELOCITY 6
#define SOUND_PROP_SAMPLE   8

/* What a car thing is created from. */
typedef struct CarCreateParams {
    f32 position[4];        /* 0x00 */
    f32 rotation[4];        /* 0x10: quaternion */
    u8 pad_20[0x10];
    PlayerCarConfig *config; /* 0x30 */
    u8 pad_34[8];
    Player *player;         /* 0x3C */
} CarCreateParams;

s32 CarA_Init(void *carArg, void *paramsArg) {
    PlayerCar *car = (PlayerCar *)carArg;
    CarCreateParams *params = (CarCreateParams *)paramsArg;
    u32 *hier;
    CarSoundDef *snd;
    WeaponRack *rack;
    u32 n;
    u32 i;
    CarAKey keys[0x40] __attribute__((aligned(16)));
    struct { Vec4Words a; Vec4Words b; CarAttachmentDef *def; } sl __attribute__((aligned(16)));
    f32 vec[4] __attribute__((aligned(16)));
    u32 val;
    f32 vol;
    PlayerCarStats *col;
    f32 (*h)[4];
    CarMotionSetup *ms;
    u8 *e;
    f32 Z, dy, t, hh, a, A, B, C;

    Thing_Init(car);
    car->player = params->player;
    car->config = params->config;
    *(Vec4Words *)car->position = *(Vec4Words *)params->position;
    QuaternionToSubMatrix(params->rotation, car->orientation);
    *(Vec4Words *)car->rotation = *(Vec4Words *)params->rotation;
    car->hullOffset = 0;
    col = car->config->stats;
    switch (col->shape) {
    case 0:
        h = col->box;
        *(Vec4Words *)car->boxMin = *(Vec4Words *)h;
        car->radius = h[2][0];
        car->gridShape = 1;
        break;
    case 1: {
        u32 j;
        CarHull *ch = col->hull;
        car->boxMin[0] = 9999.9f;
        car->boxMin[1] = 9999.9f;
        car->boxMin[2] = 9999.9f;
        car->radius = 9999.9f;
        for (j = 0; j < ch->numVerts; j++) {
            if (car->boxMin[0] > ((f32 *)ch->verts)[j * 4 + 0])
                car->boxMin[0] = ((f32 *)ch->verts)[j * 4 + 0];
            if (car->boxMin[1] > ((f32 *)ch->verts)[j * 4 + 1])
                car->boxMin[1] = ((f32 *)ch->verts)[j * 4 + 1];
            if (car->boxMin[2] > ((f32 *)ch->verts)[j * 4 + 2])
                car->boxMin[2] = ((f32 *)ch->verts)[j * 4 + 2];
        }
        car->hullOffset = OConvexHullHolder_Get(car->config->stats->hull);
        car->radius = 13.0f;
        car->gridShape = 4;
        break;
    }
    }
    car->health = car->config->stats->maxHealth;
    car->unk468 = *car->config->unk7C;
    car->nitro = -1;
    car->stateFlags = 0;
    ms = car->config->motion;
    car->model = ms->model;
    car->unk354 = 0.0f;
    MotionState_Init(car->motion, 0, (u32 *)ms);
    car->comShift = CAR_COM_NONE;
    *(Vec4Words *)car->centerOfMass = *(Vec4Words *)car->config->camera->position;
    car->config->camera->position[3] = 1.0f;
    hier = car->model->matrixCount;
    CarA_Extract_Keyframes(car, keys);
    XformVec(car->orientation, car->centerOfMass, vec);
    {
        void TEST_AnimTraverseHeirarchyToMatricesWorld(void *, void *, void *, u32, f32, void *);
        TEST_AnimTraverseHeirarchyToMatricesWorld(car->rotation, vec, keys, *hier, 1.0f, car->nodeMatrices);
    }
    if (car->config->slaveGroupCount >= 1) {
        g_pSourcePlayer = car->player;
        MotionState_InitAllSlavesNow(car->motion, car->config->slaveGroups[CAR_SLAVES_SPAWN].slaves, 0);
        g_pSourcePlayer = 0;
    }
    rack = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_WEAPON_RACK);
    if (rack != NULL) {
        rack->player = car->player;
        for (i = 0; i < car->config->weaponCount; i++) {
            e = (u8 *)car->config->weapons[i];
            if (e != NULL)
                WildCardRack_Add(rack, e, ((WildCardScript *)e)->info->type);
        }
    }
    for (i = 0; i < car->config->wheelCount; i++) {
        car->wheels[i].angle = 0.0f;
        car->wheels[i].skidTrail = 0;
        car->wheels[i].dustTimer = 0;
        car->wheels[i].effectTimer = 0;
        ((u8 *)&car->wheels[i].skidColor)[3] = 0;
        car->wheels[i].compression = 0.0f;
        car->wheels[i].restCompression = 0.0f;
        *(Vec4Words *)car->wheels[i].slip = *(Vec4Words *)g_zeroVector;
    }
    /* Fit the torque curve: a cubic through the idle and redline torques with the given slopes
       (a car without drive gets a flat curve). */
    Z = kFloatZero;
    car->wheelSpin = Z;
    car->unk4E0 = Z;
    car->engineSpeed = Z;
    car->gear = 1;
    if (car->config->driveType == CAR_DRIVE_NONE) {
        t = car->config->redline;
        a = car->config->camera->torqueAtIdle;
        hh = Z - t;
        dy = a - Z;
        A = (1e-7f - 2.0f * dy / hh) / (hh * hh);
        B = (1e-7f - dy / hh) / hh - A * (Z + t);
        car->torqueCurve[0] = A;
        car->torqueCurve[1] = B;
        C = 1e-7f - Z * (3.0f * A * Z) - 2.0f * B * Z;
        car->torqueCurve[2] = C;
        car->torqueCurve[3] = a - Z * (Z * (A * Z)) - Z * (B * Z) - C * Z;
    } else {
        CarCameraSetup *k = car->config->camera;
        f32 hh2, a2;
        f32 s;
        t = car->config->redline;
        a2 = k->torqueAtIdle;
        hh2 = Z - t;
        dy = a2 - k->torqueAtRedline;
        s = k->torqueSlopeAtIdle;
        A = ((s + k->torqueSlopeAtRedline) - 2.0f * dy / hh2) / (hh2 * hh2);
        B = (s - dy / hh2) / hh2 - A * (Z + t);
        car->torqueCurve[0] = A;
        car->torqueCurve[1] = B;
        C = s - Z * (3.0f * A * Z) - 2.0f * B * Z;
        car->torqueCurve[2] = C;
        car->torqueCurve[3] = a2 - Z * (Z * (A * Z)) - Z * (B * Z) - C * Z;
    }
    val = 0;
    vol = 0.0f;
    snd = car->config->gears[1].sound;
    car->engineSound = -1;
    if (snd != NULL) {
        car->engineSound = SoundManager_CreateSource(1);
        val = snd->sample;
        SoundSource_Set(car->engineSound, SOUND_PROP_SAMPLE, &val);
        SoundSource_Set(car->engineSound, SOUND_PROP_POSITION, car->position);
        if (snd->fixedVolume == 0) {
            SoundSource_Set(car->engineSound, SOUND_PROP_NEAR, snd->range);
            SoundSource_Set(car->engineSound, SOUND_PROP_FAR, (u8 *)snd->range + 4);
        }
        SoundSource_Play(car->engineSound);
    }
    car->idleSound = -1;
    if (car->config->idleSound != NULL && (snd = car->config->idleSound->sound) != NULL) {
        car->idleSound = SoundManager_CreateSource(1);
        val = snd->sample;
        SoundSource_Set(car->idleSound, SOUND_PROP_SAMPLE, &val);
        SoundSource_Set(car->idleSound, SOUND_PROP_POSITION, car->position);
        if (snd->fixedVolume == 0) {
            SoundSource_Set(car->idleSound, SOUND_PROP_NEAR, snd->range);
            SoundSource_Set(car->idleSound, SOUND_PROP_FAR, (u8 *)snd->range + 4);
        }
        SoundSource_Play(car->idleSound);
    }
    snd = car->config->rollSound;
    car->rollSound = -1;
    if (snd != NULL) {
        car->rollSound = SoundManager_CreateSource(1);
        SoundSource_Set(car->rollSound, SOUND_PROP_POSITION, car->position);
        SoundSource_Set(car->rollSound, SOUND_PROP_VOLUME, &vol);
        if (car->config->rollSound->fixedVolume == 0) {
            SoundSource_Set(car->rollSound, SOUND_PROP_NEAR, snd->range);
            SoundSource_Set(car->rollSound, SOUND_PROP_FAR, (u8 *)snd->range + 4);
        }
        SoundSource_Play(car->rollSound);
    }
    car->boostTimer = -1;
    *(Vec4Words *)car->torque = *(Vec4Words *)g_zeroVector;
    *(Vec4Words *)car->force = *(Vec4Words *)car->torque;
    car->damage = 0;
    car->gibMask = 0;
    car->airTime = 0;
    car->tipTimer = 0;
    car->stuckTime = 0;
    car->collisionFreeTime = 0;
    *(Struct64 *)car->invInertia = g_identity;
    car->cameraWeight = 0.0f;
    car->bonusPickups = 0;
    car->stuntMessage = 0;
    car->pickupMessage = 0;
    car->scoreMessage = 0;
    car->failMessage = 0;
    car->stuntTurn[0] = 0.0f;
    car->stuntTurn[1] = 0.0f;
    car->stuntTurn[2] = 0.0f;
    car->stuntMode = CAR_STUNT_NONE;
    car->reverseHoldTime = 99999;
    car->slaveWeaponTimers[0] = 10001;
    car->slaveWeaponTimers[1] = 10001;
    car->slaveWeaponTimers[2] = 10001;
    car->slaveWeaponTimers[3] = 10001;
    car->slaveWeaponTimers[4] = 10001;
    car->slaveWeaponTimers[5] = 10001;
    car->slaveWeaponTimers[6] = 10001;
    car->slaveWeaponTimers[7] = 10001;
    car->landedTime = 0;
    car->sideHop = 0.0f;
    ((u8 *)car->box)[0x9D] = 1;
    car->stuntScore = 0.0f;
    CarA_InitInverseBodyInertiaTensor((u8 *)car);
    *(Vec4Words *)car->angularMomentum = *(Vec4Words *)g_zeroVector;
    *(Vec4Words *)car->angularVelocity = *(Vec4Words *)g_zeroVector;
    car->rollSurface = 0;
    car->navRefreshTimer = 0;
    car->nearestNavPoint = -1;
    car->flags |= 4;
    car->flags |= 0x80;
    car->navRoute[0] = 0;
    car->routeTimer = 0;
    Thing_AddToGrid(car, 0);
    for (n = 0, i = 0; n < car->config->attachmentCount; i += sizeof(CarAttachmentDef), n++) {
        sl.b = sl.a = *(Vec4Words *)g_zeroVector;
        sl.def = (CarAttachmentDef *)((u8 *)car->config->attachments + i);
        if (sl.def != NULL && sl.def->enabled != 0) {
            e = ThingManager_DARYL_CreateSlave(0xD, &sl, (u8)sl.def->node);
            ((Thing *)e)->player = car->player;
            ThingManagerList_Append((void **)car->slaves, e);
        }
    }
    car->boostLevel = 1.0f;
    return 1;
}

/* Releases a car: records its nav point info for the owner, kills its trigger, hull and sound sources, then releases its motion state and the thing itself. */
void CarA_Release(PlayerCar *car) {
    u16 i;
    if (GameSettings_GetCodeVariable(0x12d, 0) >= 3 && car->player) {
        car->player->lastNavPoint = car->nearestNavPoint;
        for (i = 0; i < 6; i++) {
            if (!car->navRoute[i] || !car->navRoute[i + 1]) break;
            {
                NavPoint *navPoint = NavHolder_GetNavPoint(car->nearestNavPoint);
                if (navPoint == car->navRoute[i]) {
                    car->player->nextNavId = car->navRoute[i + 1]->index;
                    break;
                }
            }
        }
    }
    Trigger_VehicleKilled(car);
    OConvexHullHolder_Release(car->hullOffset);
    car->hullOffset = 0;
    if ((u32)car->engineSound != CAR_NO_SOUND) SoundSource_Stop(car->engineSound);
    if ((u32)car->idleSound != CAR_NO_SOUND) SoundSource_Stop(car->idleSound);
    if ((u32)car->rollSound != CAR_NO_SOUND) SoundSource_Stop(car->rollSound);
    car->engineSound = -1;
    car->idleSound = -1;
    car->rollSound = -1;
    MotionState_Release(car->motion);
    Thing_Release(car);
}

/* Copies the diagonal of the car's inverse local inertia tensor into outDiagonal[0..2]. */
void CarA_GetInverseLocalInertiaTensor(void *car, void *outDiagonal) {
    PlayerCar *src = (PlayerCar *)car;
    f32 *dst = (f32 *)outDiagonal;
    dst[0] = src->inertiaX;
    dst[1] = src->inertiaY;
    dst[2] = src->inertiaZ;
}

/* Evaluates the engine torque curve at the current input and returns the torque delivered at the wheels for the current gear. */
f32 CarA_Transmission_GetTorqueAtWheels(void *carArg) {
    PlayerCar *car = (PlayerCar *)carArg;
    f32 f2;
    f32 x;
    f32 f4;
    f32 f5;
    f32 f6;
    f32 f7 = car->torqueCurve[0];
    f6 = car->torqueCurve[1];
    f5 = car->torqueCurve[2];
    f4 = car->torqueCurve[3];
    x = car->engineSpeed;
    f2 = kFloatOne;

    /* Half torque while the boost flames are starting up; boosting stretches the curve. */
    if (car->slaveWeaponTimers[CAR_SLAVES_BOOST] < 10000) {
        x *= (f2 = kFloatHalf);
    } else if (car->stateFlags & CAR_FLAG_BOOSTING) {
        PlayerCarConfig *trans = car->config;
        x /= trans->boostScale;
        f2 *= trans->boostTorqueScale;
    }
    if (x < kFloatZero) {
        x *= -1.0f;
    }
    return (f2 * (((f7 * x + f6) * x + f5) * x + f4)) / car->config->gears[car->gear].ratio;
}

/* Executes the pending combo/stunt command stored in the car's control block: handles car
   destruction (case 3), toggles, resets and stunt impulses, then clears the command. */
void CarA_ExecuteCombo(PlayerCar *car) {
    u32 j;
    u16 i;
    u32 offset;
    u8 *comboData = lbl_800CC5E0;
    switch (car->player->combo) {
    case 2:
        car->health = car->config->stats->maxHealth;
        car->gibMask = 0;
        break;
    case 3:
        car->player->combo = 0;
        Thing_ProcessEndEvent(car, car->config->stats, 0, car->angularVelocity);
        if (GameSettings_GetCodeVariable(0x12d, 0) >= 3 && car->player) {
            car->player->lastNavPoint = car->nearestNavPoint;
            for (i = 0; i < 6; i++) {
                j = i;
                offset = CAR_NAV_ROUTE + i * 4;
                if (!*(NavPoint **)((u8 *)car + offset) || !*(NavPoint **)((u8 *)car + CAR_NAV_ROUTE + 4 + i * 4))
                    break;
                {
                    NavPoint *nav = NavHolder_GetNavPoint(car->nearestNavPoint);
                    if (nav == *(NavPoint **)((u8 *)car + offset)) {
                        car->player->nextNavId = car->navRoute[j + 1]->index;
                        break;
                    }
                }
            }
        }
        Trigger_VehicleKilled(car);
        OConvexHullHolder_Release(car->hullOffset);
        car->hullOffset = 0;
        if ((u32)car->engineSound != CAR_NO_SOUND)
            SoundSource_Stop(car->engineSound);
        if ((u32)car->idleSound != CAR_NO_SOUND)
            SoundSource_Stop(car->idleSound);
        if ((u32)car->rollSound != CAR_NO_SOUND)
            SoundSource_Stop(car->rollSound);
        car->engineSound = -1;
        car->idleSound = -1;
        car->rollSound = -1;
        MotionState_Release(car->motion);
        Thing_Release(car);
        return;
    case 4:
        car->stateFlags = car->stateFlags ^ 1;
        break;
    case 5: {
        f32 zero = kFloatZero;
        *(Vec4Words *)car->velocity = *(Vec4Words *)g_zeroVector;
        car->wheelSpin = zero;
        car->engineSpeed = zero;
        car->gear = 1;
        break;
    }
    case 6:
        car->nitro = CAR_MAX_NITRO;
        break;
    }
    if (!car->airTime) {
        switch (car->player->combo) {
        case 9: {
            Vec4Words impulseA __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 16);
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 32);
            CarA_StuntImpulse(car, &impulseA, &impulseB);
            break;
        }
        case 10: {
            Vec4Words impulseA __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 48);
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 64);
            CarA_StuntImpulse(car, &impulseA, &impulseB);
            break;
        }
        case 11: {
            Vec4Words impulseA __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 80);
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 96);
            CarA_StuntImpulse(car, &impulseA, &impulseB);
            break;
        }
        case 12: {
            Vec4Words impulseA __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 112);
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 128);
            CarA_StuntImpulse(car, &impulseA, &impulseB);
            break;
        }
        case 13: {
            Vec4Words impulseA __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 144);
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 160);
            CarA_StuntImpulse(car, &impulseA, &impulseB);
            break;
        }
        case 14: {
            Vec4Words impulseA __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 176);
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 192);
            CarA_StuntImpulse(car, &impulseA, &impulseB);
            break;
        }
        case 15: {
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 208);
            CarA_StuntImpulse(car, g_zeroVector, &impulseB);
            car->stuntMessage = (char *)g_stunt1localString;
            break;
        }
        case 16: {
            Vec4Words impulseB __attribute__((aligned(16))) = *(Vec4Words *)(comboData + 224);
            CarA_StuntImpulse(car, g_zeroVector, &impulseB);
            car->stuntMessage = (char *)g_stunt1localString;
            break;
        }
        }
    }
    car->player->combo = 0;
}

void CarA_ProcessForce(PlayerCar *car, s32 point, f32 *forceDirection, f32 forceMagnitude) {
    f32 torqueResult[4] __attribute__((aligned(16)));
    f32 angularVelocityCrossLever[4] __attribute__((aligned(16)));
    f32 leverArm[4] __attribute__((aligned(16)));
    f32 torque[4] __attribute__((aligned(16)));
    Vec4Words velocity __attribute__((aligned(16)));
    f32 force[4] __attribute__((aligned(16)));

    /* Accumulate a force and its torque about the car's center of mass. */
    velocity = *(Vec4Words *)car->velocity;
    PSVECScale(forceDirection, forceMagnitude, force);
    PSVECSubtract((s32)point, (s32)car->position, leverArm);
    GetComponentOfVector(forceDirection, (f32 *)&velocity);
    PSVECCrossProduct(car->angularVelocity, leverArm, angularVelocityCrossLever);
    PSVECAdd(car->velocity, angularVelocityCrossLever, torqueResult);
    PSVECCrossProduct(leverArm, force, torque);
    car->force[0] = car->force[0] + force[0];
    car->force[1] = car->force[1] + force[1];
    car->force[2] = car->force[2] + force[2];
    car->torque[0] = car->torque[0] + torque[0];
    car->torque[1] = car->torque[1] + torque[1];
    car->torque[2] = car->torque[2] + torque[2];
}

/* Applies a collision impulse to a car at a contact point: updates linear velocity and angular
   momentum from the impulse along `normal`, clamps angular speed in low collision states, and
   recomputes the car's angular velocity. */
void CarA_ProcessImpulse(u8 *carPtr, f32 *normal, f32 *point, Vec4Copy *contactVel, f32 restitution) {
    typedef struct {
        f32 x, y, z, w;
    } V4;
    PlayerCar *car = (PlayerCar *)carPtr;
    f32 impulse[4] __attribute__((aligned(16)));
    f32 relPos[4] __attribute__((aligned(16)));
    Vec4Copy velCopy;
    f32 torqueAxis[4] __attribute__((aligned(16)));
    f32 worldAng[4] __attribute__((aligned(16)));
    f32 angCross[4] __attribute__((aligned(16)));
    f32 localInvAng[4] __attribute__((aligned(16)));
    f32 localScaled[4] __attribute__((aligned(16)));
    f32 torqueImpulse[4] __attribute__((aligned(16)));
    f32 localAngMom[4] __attribute__((aligned(16)));
    f32 clampedAng[4] __attribute__((aligned(16)));
    f32 localAngVel[4] __attribute__((aligned(16)));
    f32 localAngMom2[4] __attribute__((aligned(16)));
    f32 dot, numerator, impulseScale, maxAngSpeed, clampScale, bounce, invMass;
    *(V4 *)&velCopy = *(V4 *)contactVel;
    PSVECSubtract((s32)point, (s32)car->position, relPos);
    dot = PSVECDotProduct(&velCopy, normal);
    bounce = -(restitution * ((SurfaceScriptInfo *)car->config->stats->surfaceScript)->restitution + kFloatOne);
    numerator = bounce * dot;
    PSVECCrossProduct(relPos, normal, torqueAxis);
    InverseXformVecOrientation(car->orientation, torqueAxis, localInvAng);
    localScaled[0] = car->inertiaX * localInvAng[0];
    localScaled[1] = car->inertiaY * localInvAng[1];
    localScaled[2] = car->inertiaZ * localInvAng[2];
    XformVecOrientation(car->orientation, localScaled, worldAng);
    PSVECCrossProduct(worldAng, relPos, angCross);
    dot = PSVECDotProduct(angCross, normal);
    invMass = kFloatOne / car->config->stats->mass;
    impulseScale = numerator / (invMass + dot);
    impulse[0] = impulseScale * normal[0];
    impulse[1] = impulseScale * normal[1];
    impulse[2] = impulseScale * normal[2];
    car->velocity[0] += impulse[0] / car->config->stats->mass;
    car->velocity[1] += impulse[1] / car->config->stats->mass;
    car->velocity[2] += impulse[2] / car->config->stats->mass;
    PSVECCrossProduct(relPos, impulse, torqueImpulse);
    car->angularMomentum[0] += torqueImpulse[0];
    car->angularMomentum[1] += torqueImpulse[1];
    car->angularMomentum[2] += torqueImpulse[2];
    if (car->wheelsOnGround <= 1) {
        maxAngSpeed = car->config->camera->maxAngularSpeed;
        InverseXformVecOrientation(car->orientation, car->angularMomentum, localAngMom);
        clampedAng[0] = car->inertiaX * localAngMom[0];
        clampedAng[1] = car->inertiaY * localAngMom[1];
        clampedAng[2] = car->inertiaZ * localAngMom[2];
        if (PSVECSquareMag(clampedAng) > maxAngSpeed * maxAngSpeed) {
            clampScale = maxAngSpeed / Sqrt();
            clampedAng[0] *= clampScale;
            clampedAng[1] *= clampScale;
            clampedAng[2] *= clampScale;
            localAngMom[0] = clampedAng[0] / car->inertiaX;
            localAngMom[1] = clampedAng[1] / car->inertiaY;
            localAngMom[2] = clampedAng[2] / car->inertiaZ;
            XformVecOrientation(car->orientation, localAngMom, car->angularMomentum);
        }
    }
    InverseXformVecOrientation(car->orientation, car->angularMomentum, localAngMom2);
    localAngVel[0] = car->inertiaX * localAngMom2[0];
    localAngVel[1] = car->inertiaY * localAngMom2[1];
    localAngVel[2] = car->inertiaZ * localAngMom2[2];
    XformVecOrientation(car->orientation, localAngVel, car->angularVelocity);
}

/* Accumulates the car's net force and torque for the frame: drops the wheel hubs by their
 * compression, adds gravity and the suspension forces, then (moving forward) the body
 * contact point forces. */
void CarA_ComputeForces(void *carArg) {
    CarWheelDef *ent;
    PlayerCar *c;
    PlayerCarStats *a;
    f32 *q;
    s32 entOff;
    PlayerCar *p;
    u32 i;
    s32 idx;
    f32 dot;
    f32 dragScale;
    f32 k;
    f32 old;
    f32 a24;
    f32 prod;
    f32 sc;
    u8 hit[0x50] __attribute__((aligned(16)));
    f32 pointWorld[4];
    f32 negUp[4];
    f32 force[4];
    u32 axisCopy[4];
    f32 torque[4];
    f32 radius[4];
    f32 angVelCross[4];
    f32 velAtPoint[4];
    f32 rayLen;
    PlayerCar *car;
    extern void PSVECSubtract(void *, void *, void *);

    *(Vec4Words *)((PlayerCar *)carArg)->torque = *(Vec4Words *)g_zeroVector;
    *(Vec4Words *)((PlayerCar *)carArg)->force = *(Vec4Words *)((PlayerCar *)carArg)->torque;

    /* Pull each wheel's hub (and the node it hangs off) down by its compression. p walks
       the wheel states: p->wheels[0] is wheel i. */
    c = carArg;
    p = c;
    i = 0;
    entOff = 0;
    while (i < c->config->wheelCount) {
        ent = (CarWheelDef *)((u8 *)c->config->wheels + entOff);
        if (ent->nodeOffset != 0) {
            idx = ent->boneIndex - ent->nodeOffset;
            q = c->nodeMatrices[idx].up;
            k = p->wheels[0].restCompression;
            c->nodeMatrices[idx].position[0] -= k * q[0];
            k = p->wheels[0].restCompression;
            c->nodeMatrices[idx].position[1] -= k * q[1];
            k = p->wheels[0].restCompression;
            c->nodeMatrices[idx].position[2] -= k * q[2];
        } else {
            car = carArg;
            q = car->up;
        }
        k = p->wheels[0].restCompression;
        c->nodeMatrices[ent->boneIndex].position[0] -= k * q[0];
        k = p->wheels[0].restCompression;
        c->nodeMatrices[ent->boneIndex].position[1] -= k * q[1];
        k = p->wheels[0].restCompression;
        c->nodeMatrices[ent->boneIndex].position[2] -= k * q[2];
        entOff += sizeof(CarWheelDef);
        p = (PlayerCar *)((u8 *)p + sizeof(CarWheelState));
        i++;
    }
    car = carArg;
    a = c->config->stats;
    old = c->force[1];
    a24 = a->gravity;
    prod = a24 * a->mass;
    c->force[1] = old + prod;
    CarA_ComputeSuspensionForces(car, a, a24, old);

    /* Body contact points push the car up while it is upright. */
    dot = PSVECDotProduct(car->forward, car->velocity);
    c = (PlayerCar *)car->config->contacts; /* the original reuses c for the contact list */
    if (!(dot < 0.0f)) {
        i = 0;
        entOff = 0;
        negUp[0] = -car->up[0];
        negUp[1] = -car->up[1];
        negUp[2] = -car->up[2];
        dragScale = 1.0f - car->config->camera->downforce * (car->up[1] - 1.0f);
        while (i < ((CarContactList *)c)->count) {
            if ((((CarContactPoint *)((u8 *)((CarContactList *)c)->points + entOff))->alwaysOn == 0) ||
                (rayLen = 6.0f, (car->wheelsOnGround < car->config->wheelCount) == 0) || (RayHitsTerrainAndObjects(car->position, negUp, &rayLen, hit) != 0))
            {
                XformVec(car->orientation, (u8 *)((CarContactList *)c)->points + entOff, pointWorld);
                sc = dragScale * (dot * ((CarContactPoint *)((u8 *)((CarContactList *)c)->points + entOff))->strength);
                *(Vec4Words *)axisCopy = *(Vec4Words *)car->velocity;
                PSVECScale(negUp, sc, force);
                PSVECSubtract(pointWorld, car->position, radius);
                GetComponentOfVector(negUp, (f32 *)axisCopy);
                PSVECCrossProduct(car->angularVelocity, radius, angVelCross);
                PSVECAdd(car->velocity, angVelCross, velAtPoint);
                PSVECCrossProduct(radius, force, torque);
                car->force[0] = car->force[0] + force[0];
                car->force[1] = car->force[1] + force[1];
                car->force[2] = car->force[2] + force[2];
                car->torque[0] = car->torque[0] + torque[0];
                car->torque[1] = car->torque[1] + torque[1];
                car->torque[2] = car->torque[2] + torque[2];
            }
            entOff += sizeof(CarContactPoint);
            i += 1;
        }
    }
}

/* Move the centre of mass to (x, y, z) in car space, shifting the position so the body stays put. */
#define CARA_SET_CENTER_OF_MASS(c, x, y, z)                         \
    {                                                               \
        f32 com_x, com_y, com_z;                                    \
        f32 delta[4];                                               \
        f32 world[4];                                               \
        com_x = (x);                                                \
        com_z = (z);                                                \
        com_y = (y);                                                \
        delta[0] = com_x - (c)->centerOfMass[0];                    \
        delta[1] = com_y - (c)->centerOfMass[1];                    \
        delta[2] = com_z - (c)->centerOfMass[2];                    \
        XformVecOrientation((c)->orientation, delta, world);        \
        (c)->position[0] -= world[0];                               \
        (c)->position[1] -= world[1];                               \
        (c)->position[2] -= world[2];                               \
        (c)->centerOfMass[0] = com_x;                               \
        (c)->centerOfMass[1] = com_y;                               \
        (c)->centerOfMass[2] = com_z;                               \
        (c)->flags |= 0x100;                                        \
    }
/* Per-frame pre-physics update for a car: weapon firing and slave motion states, centre-of-mass
   shifts while steering, force computation, position integration, engine/skid sound, wheel spin and combos. */
s32 CarA_PreMove(void *car)
{
    PlayerCar *c = (PlayerCar *)car;
    Player *player;
    PlayerCarConfig *carDef;
    f32 *comOffset;
    u32 wheelIdx;
    s8 steer;
    f32 idleVolume;
    f32 idlePitch;
    f32 engineVolume;
    f32 enginePitch;
    f32 step;
    f32 fwdDist;
    f32 spinRot;
    struct {
        f32 pos[4];
        f32 dir[4];
        void *owner;
        s32 reserved24;
        s32 reserved28;
        s32 pad;
        Vec4Words vel;
        u8 flag;
    } shot __attribute__((aligned(16)));

    *(Vec4Words *)c->prevVelocity = *(Vec4Words *)c->velocity;
    c->boostLevel = c->boostLevel + g_fDeltaTimeSec;
    if (c->boostLevel >= 1.0f) {
        c->boostLevel = 1.0f;
    }
    c->stateFlags &= ~CAR_FLAG_STUNT_SCORED;
    if (Timer_Interrupt300()) {
        c->stateFlags &= ~CAR_FLAG_NO_AIR_FORCE;
    }
    if (c->player != NULL) {
        switch (c->config->driveType) {
        case CAR_DRIVE_FRONT:
            break;
        case CAR_DRIVE_REAR:
            CarA_PreMove_Control_HW((u8 *)c);
            break;
        }
        /* Boost: a press opens a 700 ms window; boosting in it fires a backfire shot. */
        if (c->boostTimer >= 0) {
            if (!(c->stateFlags & CAR_FLAG_BOOSTING) && (c->player->controls.buttons & CONTROL_BOOST) && c->nitro > 0) {
                c->stateFlags |= CAR_FLAG_BOOSTING;
                if (c->airTime == 0) {
                    shot.owner = c->player->car;
                    shot.reserved24 = 0;
                    shot.pos[0] = c->position[0] - 8.0f * c->forward[0] - 3.0f * c->up[0];
                    shot.pos[1] = c->position[1] - 8.0f * c->forward[1] - 3.0f * c->up[1];
                    shot.pos[2] = c->position[2] - 8.0f * c->forward[2] - 3.0f * c->up[2];
                    shot.dir[0] = c->forward[0] - 0.2f * c->up[0];
                    shot.dir[1] = c->forward[1] - 0.2f * c->up[1];
                    shot.dir[2] = c->forward[2] - 0.2f * c->up[2];
                    if (PSVECSquareMag(shot.dir)) {
                        PSVECNormalize(shot.dir, shot.dir);
                    }
                    shot.reserved28 = 0;
                    shot.vel = *(Vec4Words *)g_zeroVector;
                    shot.flag = 0;
                    {
                        PlayerCar *obj = c->player->car;
                        ((void (**)(void *, void *, s32, f32))obj->vtable)[6](obj, &shot, 0, 280.0f);
                    }
                }
                carDef = c->config;
                if (carDef->slaveGroupCount > CAR_SLAVES_BOOST) {
                    MotionState_InitAllSlavesNow(c->motion, carDef->slaveGroups[CAR_SLAVES_BOOST].slaves, CAR_SLAVES_BOOST);
                }
            }
            c->boostTimer -= g_iDeltaTimeMS;
        } else if (c->player->controls.buttons & CONTROL_BOOST) {
            c->boostTimer = 700;
        }
        if (c->stateFlags & CAR_FLAG_BOOSTING) {
            player = c->player;
            if (player->controls.throttle != 0 && player->controls.brake == 0) {
                c->nitro -= g_iDeltaTimeMS;
                if (GameSettings_IsCheatEnabled(5) && c->player != NULL && Player_IsHuman(c->player)) {
                    c->nitro = CAR_MAX_NITRO;
                }
                if (c->nitro <= 0) {
                    c->stateFlags &= ~CAR_FLAG_BOOSTING;
                    MotionState_ReleaseSlavesByType(c->motion, CAR_SLAVES_BOOST);
                }
            } else {
                c->stateFlags &= ~CAR_FLAG_BOOSTING;
                MotionState_ReleaseSlavesByType(c->motion, CAR_SLAVES_BOOST);
            }
        }
        /* A tipped car: steering shifts the centre of mass to one side to roll it back;
           back on its wheels it goes back to the configured one. */
        if (c->comShift != CAR_COM_NONE) {
            if (c->comShift != CAR_COM_FRONT) {
                steer = c->player->controls.stickX;
                if (steer < 0x40 && steer > -0x40) {
                    comOffset = c->config->camera->position;
                    CARA_SET_CENTER_OF_MASS(c, comOffset[0], comOffset[1], comOffset[2]);
                    c->comShift = CAR_COM_NONE;
                }
            }
            if (c->up[1] > 0.35f) {
                comOffset = c->config->camera->position;
                CARA_SET_CENTER_OF_MASS(c, comOffset[0], comOffset[1], comOffset[2]);
                c->comShift = CAR_COM_NONE;
                c->stuckTime = 0;
                c->tipTimer = 0;
            }
        }
        if (c->stuckTime > 600) {
            steer = c->player->controls.stickX;
            if (steer > 0x40) {
                if (c->comShift != CAR_COM_RIGHT) {
                    f32 com_x, com_y, com_z;
                    f32 delta[4];
                    f32 world[4];
                    com_y = 1.0f - c->boxMin[1];
                    com_x = c->boxMin[0] - 1.0f;
                    com_z = 0.0f;
                    delta[0] = com_x - c->centerOfMass[0];
                    delta[1] = com_y - c->centerOfMass[1];
                    delta[2] = com_z - c->centerOfMass[2];
                    XformVecOrientation(c->orientation, delta, world);
                    c->position[0] -= world[0];
                    c->position[1] -= world[1];
                    c->position[2] -= world[2];
                    c->centerOfMass[0] = com_x;
                    c->centerOfMass[1] = com_y;
                    c->centerOfMass[2] = com_z;
                    c->flags |= 0x100;
                    c->comShift = CAR_COM_RIGHT;
                }
            } else if (steer < -0x40) {
                if (c->comShift != CAR_COM_LEFT) {
                    CARA_SET_CENTER_OF_MASS(c, 1.0f - c->boxMin[0], 1.0f - c->boxMin[1], 0.0f);
                    c->comShift = CAR_COM_LEFT;
                }
            } else {
                if (c->comShift != CAR_COM_NONE) {
                    comOffset = c->config->camera->position;
                    CARA_SET_CENTER_OF_MASS(c, comOffset[0], comOffset[1], comOffset[2]);
                    c->comShift = CAR_COM_NONE;
                }
            }
        }
    } else {
        c->wheelSpin = 0.0f;
        c->engineSpeed = 0.0f;
        c->gear = 1;
    }
    if (c->boostLevel >= 1.0f) {
        if (c->stateFlags & CAR_FLAG_RECOVERING_FX) {
            MotionState_ReleaseSlavesByType(c->motion, CAR_SLAVES_RECOVERING);
            c->stateFlags &= ~CAR_FLAG_RECOVERING_FX;
        }
    } else if (!(c->stateFlags & CAR_FLAG_RECOVERING_FX)) {
        carDef = c->config;
        if (carDef->slaveGroupCount > CAR_SLAVES_RECOVERING) {
            MotionState_InitAllSlavesNow(c->motion, carDef->slaveGroups[CAR_SLAVES_RECOVERING].slaves, CAR_SLAVES_RECOVERING);
            c->stateFlags |= CAR_FLAG_RECOVERING_FX;
        }
    }
    CarA_ComputeForces(c);
    c->velocity[0] += g_fDeltaTimeSec * (c->sideHop * c->right[0]);
    c->velocity[1] += g_fDeltaTimeSec * (c->sideHop * c->right[1]);
    c->velocity[2] += g_fDeltaTimeSec * (c->sideHop * c->right[2]);
    g_pSourcePlayer = c->player;
    CarA_SlaveWeaponHeartbeat(c);
    g_pSourcePlayer = NULL;
    step = g_fDeltaTimeSec / c->config->stats->mass;
    if (c->flags & 0x10000) {
        *(Vec4Words *)c->torque = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)c->force = *(Vec4Words *)c->torque;
    } else {
        f32 local30[4];
        f32 local20[4];
        c->velocity[0] += step * c->force[0];
        c->velocity[1] += step * c->force[1];
        c->velocity[2] += step * c->force[2];
        c->angularMomentum[0] += g_fDeltaTimeSec * c->torque[0];
        c->angularMomentum[1] += g_fDeltaTimeSec * c->torque[1];
        c->angularMomentum[2] += g_fDeltaTimeSec * c->torque[2];
        InverseXformVecOrientation(c->orientation, c->angularMomentum, local20);
        local30[0] = c->inertiaX * local20[0];
        local30[1] = c->inertiaY * local20[1];
        local30[2] = c->inertiaZ * local20[2];
        XformVecOrientation(c->orientation, local30, c->angularVelocity);
        *(Vec4Words *)c->torque = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)c->force = *(Vec4Words *)c->torque;
    }
    Thing_CollideWithForceBoxes(c);
    c->navRefreshTimer -= g_iDeltaTimeMS;
    if (c->navRefreshTimer < 0) {
        c->nearestNavPoint = NavHolder_FindIndexOfNearestNavPoint(c->position, c->nearestNavPoint);
        c->navRefreshTimer = RandomAdd_s32(300, 100);
    }
    c->collisionFreeTime += g_iDeltaTimeMS;
    if (c->tipTimer > 0) {
        c->tipTimer -= g_iDeltaTimeMS;
        c->stuckTime += g_iDeltaTimeMS;
    }
    if ((u32)c->idleSound != CAR_NO_SOUND) {
        f32 lim;
        if (_fabs(c->unk4E0) < (lim = c->config->camera->idleFadeSpeed)) {
            idleVolume = (lim - _fabs(c->engineSpeed)) / lim;
            carDef = c->config;
            idlePitch = carDef->camera->idlePitch + _fabs(c->engineSpeed) / carDef->redline;
            if (idleVolume < 0.0f) idleVolume = 0.0f;
            if (idleVolume > 1.0f) idleVolume = 1.0f;
            carDef = c->config;
            if (carDef->hasIdleSound) {
                idlePitch *= carDef->idleSound->sound->pitch;
            }
            SoundSource_Set(c->idleSound, SOUND_PROP_POSITION, c->position);
            SoundSource_Set(c->idleSound, SOUND_PROP_VELOCITY, c);
            SoundSource_Set(c->idleSound, SOUND_PROP_PITCH, &idlePitch);
            SoundSource_Set(c->idleSound, SOUND_PROP_VOLUME, &idleVolume);
        }
    }
    if ((u32)c->engineSound != CAR_NO_SOUND) {
        engineVolume = 1.0f - _fabs(c->wheelSpin) / 300.0f;
        enginePitch = 3.0f * (c->engineSpeed / c->config->redline);
        if (enginePitch < 0.0f) enginePitch *= -1.0f;
        enginePitch += 0.5f;
        if (enginePitch > 5.0f) enginePitch = 5.0f;
        if (engineVolume < 0.0f) engineVolume = 0.0f;
        if (engineVolume > 1.0f) engineVolume = 1.0f;
        SoundSource_Set(c->engineSound, SOUND_PROP_VOLUME, &engineVolume);
        SoundSource_Set(c->engineSound, SOUND_PROP_POSITION, c->position);
        SoundSource_Set(c->engineSound, SOUND_PROP_VELOCITY, c);
        SoundSource_Set(c->engineSound, SOUND_PROP_PITCH, &enginePitch);
    }
    /* Spin the wheels: driven wheels by the wheel speed, free ones by the distance rolled. */
    fwdDist = g_fDeltaTimeSec * PSVECDotProduct(c, c->forward);
    spinRot = c->wheelSpin * g_fDeltaTimeSec;
    player = c->player;
    if (player != NULL && player->controls.brake == 0) {
        for (wheelIdx = 0; wheelIdx < c->config->wheelCount; wheelIdx++) {
            CarWheelDef *wheel = &c->config->wheels[wheelIdx];
            c->wheels[wheelIdx].angle += (wheel->driveShare * spinRot + (1.0f - wheel->driveShare) * fwdDist) / wheel->radius;
        }
    } else {
        for (wheelIdx = 0; wheelIdx < c->config->wheelCount; wheelIdx++) {
            CarWheelDef *wheel = &c->config->wheels[wheelIdx];
            c->wheels[wheelIdx].angle += (wheel->driveShare * spinRot + (1.0f - wheel->driveShare) * fwdDist) / wheel->radius;
        }
    }
    if (c->player != NULL) {
        CarA_ExecuteCombo(c);
    }
    Thing_PassiveTargeting(c);
    return 1;
}

void MotionState_Heartbeat(void *, void *, void *);
s32 CarA_Move(void *selfArg)
{
  s32 off;
  PlayerCar *slot;
  PlayerCar *self = (PlayerCar *) selfArg;
  u32 *anim;
  f32 len;
  f32 k;
  CarAKey kf[0x40] __attribute__((aligned(16)));
  f32 mtxv[4] __attribute__((aligned(16)));
  f32 v20[4] __attribute__((aligned(16)));
  u32 i;
  u8 *thing;
  Timer_Interrupt300();
  /* A carried thing of type 0x11 shows the car's health (scaled down for AI cars). */
  thing = (u8 *) ThingManagerList_GetByType(self->slaves, 0x11);
  if (thing != NULL)
  {
    *((f32 *) (thing + 0xB8)) = ((f32) self->health) / ((f32) self->config->stats->maxHealth);
    if ((self->player != NULL) && (Player_IsHuman(self->player) == 0))
    {
      *((f32 *) (thing + 0xB8)) = (*((f32 *) (thing + 0xB8))) / (*self->player->aiConfig);
    }
    if ((*((f32 *) (thing + 0xB8))) > 1.0f)
    {
      *((f32 *) (thing + 0xB8)) = 1.0f;
    }
  }
  /* Renormalise the rotation quaternion. */
  len = (self->rotation[3] * self->rotation[3]) + ((self->rotation[2] * self->rotation[2]) + ((self->rotation[0] * self->rotation[0]) + (self->rotation[1] * self->rotation[1])));
  k = 1.0f / Sqrt(len);
  self->rotation[0] = self->rotation[0] * k;
  self->rotation[1] = self->rotation[1] * k;
  self->rotation[2] = self->rotation[2] * k;
  self->rotation[3] = self->rotation[3] * k;
  if ((self->player != NULL) && (Player_IsHuman(self->player) != 0))
  {
    if (((s8) GameSettings_IsCheatEnabled(5)) != 0)
    {
      self->nitro = CAR_MAX_NITRO;
    }
  }
  if (((s8) Thing_CollideWithTeleporters(self)) != 0)
  {
    CarA_StuntFail(self);
  }
  Thing_CollideWithItems((u8 *) self);
  anim = self->model->matrixCount;
  CarA_Extract_Keyframes(self, kf);
  XformVec(self->orientation, self->centerOfMass, mtxv);
  {
    void TEST_AnimTraverseHeirarchyToMatricesWorld(void *, void *, void *, u32, f32, void *);
    TEST_AnimTraverseHeirarchyToMatricesWorld(self->rotation, mtxv, kf, *anim, 1.0f, self->nodeMatrices);
  }
  /* Drop each wheel hub by its compression, then lay its skid mark. slot walks the wheel
     states: slot->wheels[0] is wheel i. */
  for (i = 0, slot = self, off = 0; i < self->config->wheelCount; i++)
  {
    f32 dy;
    CarWheelDef *ent = (CarWheelDef *) ((u8 *) self->config->wheels + off);
    f32 dx;
    f32 dz;
    if (ent->nodeOffset != 0)
    {
      f32 wx;
      f32 wy;
      f32 wz;
      u32 p = ent->boneIndex - ent->nodeOffset;
      f32 w = slot->wheels[0].restCompression;
      dx = self->nodeMatrices[p].up[0];
      dy = self->nodeMatrices[p].up[1];
      dz = self->nodeMatrices[p].up[2];
      wx = w * dx;
      wy = w * dy;
      wz = w * dz;
      self->nodeMatrices[p].position[0] += wx;
      self->nodeMatrices[p].position[1] += wy;
      self->nodeMatrices[p].position[2] += wz;
      self->nodeMatrices[ent->boneIndex].position[0] += wx;
      self->nodeMatrices[ent->boneIndex].position[1] += wy;
      self->nodeMatrices[ent->boneIndex].position[2] += wz;
    }
    else
    {
      dz = self->up[2];
      dy = self->up[1];
      dx = self->up[0];
      self->nodeMatrices[ent->boneIndex].position[0] += slot->wheels[0].restCompression * dx;
      self->nodeMatrices[ent->boneIndex].position[1] += slot->wheels[0].restCompression * self->up[1];
      self->nodeMatrices[ent->boneIndex].position[2] += slot->wheels[0].restCompression * self->up[2];
    }
    if (((u8 *) &slot->wheels[0].skidColor)[3] != 0)
    {
      CarWheelDef *e2 = (CarWheelDef *) ((u8 *) self->config->wheels + off);
      f32 w = 0.1f - e2->radius;
      v20[0] = (w * dx) + self->nodeMatrices[e2->boneIndex].position[0];
      v20[1] = (w * dy) + self->nodeMatrices[e2->boneIndex].position[1];
      v20[2] = (w * dz) + self->nodeMatrices[e2->boneIndex].position[2];
      Trail_AddSegment((u32 *) &slot->wheels[0].skidTrail, v20, self->nodeMatrices[e2->boneIndex - 1].forward, e2->skidWidth, e2->skidFade, self->config->skidTexture, *((CoronaColor *) &slot->wheels[0].skidColor), slot->wheels[0].skidLife);
    }
    else
    {
      slot->wheels[0].skidTrail = -1;
    }
    off += sizeof(CarWheelDef);
    slot = (PlayerCar *) ((u8 *) slot + sizeof(CarWheelState));
  }

  g_pSourcePlayer = self->player;
  MotionState_Heartbeat((void *) self->motion, &g_identity, self);
  g_pSourcePlayer = NULL;
  return 1;
}
/* Gives every thing the car carries (its slave list) the car's player. */
void CarA_SetSlavePlayers(void *carArg) {
    PlayerCar *car = (PlayerCar *)carArg;
    Thing *slave = *(Thing **)car->slaves;
    while (slave != 0) {
        slave->player = car->player;
        slave = slave->nextSlave;
    }
}

/* Draws the car mirrored about a ground plane: renders the car's geometry and attachments once in
   world pose, then again with the car matrix flattened and offset by the reflection height. */
void CarA_DrawReflection(void *car) {
    PlayerCar *self = (PlayerCar *)car;
    u8 mats[0x1000] __attribute__((aligned(16)));
    CarAKey keys1[0x40] __attribute__((aligned(16)));
    CarAKey keys2[0x40] __attribute__((aligned(16)));
    Struct64 attachMat1 __attribute__((aligned(16)));
    Struct64 carM __attribute__((aligned(16)));
    Struct64 tmp __attribute__((aligned(16)));
    Struct64 attachMat2 __attribute__((aligned(16)));
    f32 plane[4] __attribute__((aligned(16)));
    f32 vec[4] __attribute__((aligned(16)));
    NodeMatrix *oldMatrixBuf;
    f32 height;

    height = kFloatZero;
    oldMatrixBuf = self->nodeMatrices;
    if (self->model != NULL) {
        u32 *hier;
        f32 d;
        u32 i;
        f32 *cm;
        f32 *pos;

        LightManager_LightThing();
        self->nodeMatrices = (NodeMatrix *)mats;
        hier = self->model->matrixCount;
        CarA_Extract_Keyframes(self, keys1);
        XformVec(self->orientation, self->centerOfMass, vec);
        TEST_AnimTraverseHeirarchyToMatricesWorld(self->rotation, vec, keys1, *hier, mats, kFloatOne);
        /* The reflection height: how far the first wheel's hub sits above the ground, plus its radius. */
        Create_Plane3(plane, self->up, vec);
        d = -Distance_Plane(plane, mats + (self->config->wheels[0].boneIndex << 6) + 0x30);
        height += 2.0f * d + 2.0f * self->config->wheels[0].radius;
        for (i = 0; i < self->model->geomEntryCount; i++) {
            MotionGeom *e = &self->model->geomEntries[i];
            Gfx_DrawGeometry(e->geom, mats + (e->mtxIndex << 6));
        }
        {
            u32 j;
            CarPartList *list1 = self->config->motion->model->parts;
            if (list1 != NULL) {
                for (j = 0; j < list1->count; j++) {
                    CarPart *e = &list1->parts[j];
                    void *sel = e->geom;
                    u32 bit = self->gibMask & (1 << j);
                    if ((bit == 0 || (e->flags & CAR_PART_DAMAGED)) && (bit != 0 || !(e->flags & CAR_PART_DAMAGED))) {
                        if (e->hasOffset != 0) {
                            attachMat1 = *(Struct64 *)(mats + (e->node << 6));
                            XformVec(&attachMat1, list1->parts[j].offset, &attachMat1.d[6]);
                            Gfx_DrawGeometry(sel, &attachMat1);
                        } else {
                            Gfx_DrawGeometry(sel, mats + (e->node << 6));
                        }
                    }
                }
            }
        }
        MotionState_DrawSlaves(self->motion, 0);
        /* Again, flipped about the car's up axis and lowered by twice the height. */
        {
            u32 *reflectHier;
            carM = *(Struct64 *)self->orientation;
            reflectHier = self->model->matrixCount;
            CarA_Extract_Keyframes(self, keys2);
            Gfx_AnimTraverseHeirarchyToMatrices(keys2, *reflectHier, mats);
            cm = (f32 *)&carM;
            pos = &cm[12];
            cm[4] *= -1.0f;
            cm[5] *= -1.0f;
            cm[6] *= -1.0f;
            cm[0] *= -1.0f;
            cm[1] *= -1.0f;
            cm[2] *= -1.0f;
            XformVec(self->orientation, self->centerOfMass, pos);
            pos[0] += cm[4] * height;
            pos[1] += cm[5] * height;
            pos[2] += cm[6] * height;
            for (i = 0; i < *reflectHier; i++) {
                u8 *p = mats + i * 0x40;
                tmp = *(Struct64 *)p;
                MultiplyMatrix(&tmp, &carM, p);
            }
        }
        {
            u32 k;
            for (k = 0; k < self->model->geomEntryCount; k++) {
                MotionGeom *e = &self->model->geomEntries[k];
                Gfx_DrawGeometry(e->geom, mats + (e->mtxIndex << 6));
            }
        }
        {
            u32 j;
            CarPartList *list2 = self->config->motion->model->parts;
            if (list2 != NULL) {
                for (j = 0; j < list2->count; j++) {
                    CarPart *e = &list2->parts[j];
                    void *sel = e->geom;
                    u32 bit = self->gibMask & (1 << j);
                    if ((bit == 0 || (e->flags & CAR_PART_DAMAGED)) && (bit != 0 || !(e->flags & CAR_PART_DAMAGED))) {
                        if (e->hasOffset != 0) {
                            attachMat2 = *(Struct64 *)(mats + (e->node << 6));
                            XformVec(&attachMat2, list2->parts[j].offset, &attachMat2.d[6]);
                            Gfx_DrawGeometry(sel, &attachMat2);
                        } else {
                            Gfx_DrawGeometry(sel, mats + (e->node << 6));
                        }
                    }
                }
            }
        }
        MotionState_DrawSlavesAttachCoronaOnly(self->motion, 0);
        self->nodeMatrices = oldMatrixBuf;
    }
}

/* Draws the car's scripted geometry: the base animated parts, the cached-matrix parts, and the optional per-part list, using the car's bone matrices. */
void CarA_DrawScript(u8 *self) {
    PlayerCar *car = (PlayerCar *)self;
    u32 entryOff;
    void *partOffset;
    u32 matrices;
    u32 j;
    u32 off;
    CarPartList *partList;
    u32 i;
    void *geom;
    u32 *animData;
    MotionDef *script;
    u32 partBit;
    CarPart *part;
    CarPart *part2;
    Struct64 m __attribute__((aligned(16)));

    matrices = (u32)car->nodeMatrices;
    if (matrices != 0) {
        LightManager_LightThing();
        script = car->model;
        animData = script->matrixCount;
        i = 0;
        off = 0;
        for (; i < car->model->geomCount; i++) {
            Gfx_DrawAnimGeometryAux(*(void **)((u8 *)car->model->geoms + off), (void *)matrices, *animData, 0);
            off += 4;
        }
        for (i = 0; i < car->model->geomEntryCount; i++) {
            MotionGeom *e = &car->model->geomEntries[i];
            Gfx_DrawGeometry_MatrixNotCached(e->geom, (void *)(matrices + (e->mtxIndex << 6)));
        }
        /* The breakable parts: intact ones until knocked off (gibMask), damaged ones after. */
        partList = car->config->motion->model->parts;
        if (partList != NULL) {
            partOffset = &m.d[6];
            j = 0;
            entryOff = 0;
            for (; j < partList->count; j++) {
                part = (CarPart *)((u8 *)partList->parts + entryOff);
                geom = part->geom;
                partBit = car->gibMask & (1 << j);
                if ((partBit == 0 || (part->flags & CAR_PART_DAMAGED)) && (partBit != 0 || !(part->flags & CAR_PART_DAMAGED))) {
                    if (part->hasOffset != 0) {
                        m = *(Struct64 *)(matrices + (part->node << 6));
                        part2 = (CarPart *)((u8 *)partList->parts + entryOff);
                        XformVec(&m, part2->offset, partOffset);
                        Gfx_DrawGeometry(geom, &m);
                    } else {
                        Gfx_DrawGeometry_MatrixNotCached(geom, (void *)(matrices + (part->node << 6)));
                    }
                }
                entryOff += sizeof(CarPart);
            }
        }
    }
}

/* Draws a car: skips drawing when the owning player's view hides it, otherwise
   draws its script, its optional overlay geometry and its motion-state slaves. */
void CarA_Draw(u8 *self) {
    PlayerCar *car = (PlayerCar *)self;
    Struct64 xform __attribute__((aligned(16)));
    u32 playerFlags;

    if (car->player != NULL) {
        playerFlags = car->player->flags;
        if ((playerFlags & 0x10) && !(playerFlags & 0x80) && (u32)ViewManager_GetViewFormat() <= 1) {
            CarCameraSetup *camera = car->config->camera;
            u32 idx = car->player->viewIndex;
            if (*(u8 *)(camera->lists[0].points + (idx % camera->lists[0].count) * 0xC) == 4) {
                return;
            }
        }
    }
    CarA_DrawScript(self);
    if (car->config->overlayGeometry != NULL && StateManager_CurrState() == 5) {
        xform = *(Struct64 *)car->orientation;
        XformVec(car->orientation, car->centerOfMass, &xform.d[6]);
        if (Player_IsHuman(car->player) != 0) {
            Gfx_DrawGeometry(car->config->overlayGeometry, &xform);
        }
    }
    g_pNoRayCollideThing = (u32)self;
    MotionState_DrawSlaves(car->motion, 0);
    g_pNoRayCollideThing = 0;
}

/* Returns the car's mass, read from its physics parameters. */
f32 CarA_GetMass(void *self) {
    PlayerCar *car = (PlayerCar *)self;
    PlayerCarConfig *config = car->config;
    PlayerCarStats *stats = config->stats;
    return stats->mass;
}

/* A car's oriented box (PlayerCar.box, built by BuildOOBOffset); it ends with pointers to the car's axes. */
typedef union OBBOffset {
    u32 d[60];
    struct { u8 pad00[0xA0]; f32 *forward; f32 *right; f32 *up; } axes;
} OBBOffset;
typedef struct CarPoint { f32 x, y, z, w; } CarPoint;
typedef struct CarHitObject { u8 pad00[0x18]; f32 impulseScale; } CarHitObject;
/* Rotates the car by its angular velocity over dt. Using the new orientation, each of the car's
   collision corner points is ray-tested against terrain/objects (applying impulses on a hit);
   if nothing was hit, an oriented-box test is done, and when it is clear the new orientation,
   matrix and oriented box are committed to the car. */
void CarA_DynamicRotation(PlayerCar *car, f32 dt) {
    f32 t;
    Struct16 q1;
    Struct16 q2;
    Struct16 axis;
    Vec4Copy dir;
    Vec4Copy sub;
    Vec4Copy cross;
    Struct64 m;
    Vec4Copy hit[5];
    OBBOffset obb;
    f32 norm;
    f32 zero;
    PlayerCarStats *type;
    CarPoint *src;
    CarPoint *pts;
    f32 *normal;
    u32 i;
    CarPoint *col;
    s32 obbType;
    s8 hitFlag;

    t = dt;
    axis = *(Struct16 *)car->angularVelocity;
    norm = MagnitudeVector(&axis);
    if (norm > 0.0001f) {
        ((f32 *)&axis)[0] /= norm;
        ((f32 *)&axis)[1] /= norm;
        ((f32 *)&axis)[2] /= norm;
    }
    GenerateQuaternion(&axis, &q1, norm * t);
    QuaternionMult(&q1, car->rotation, &q2);
    CarA_StuntsGetNewOrientation(car, &q2, t);
    QuaternionToSubMatrix(&q2, &m);
    *(Struct16 *)&m.d[6] = *(Struct16 *)car->position;
    type = car->config->stats;
    switch (type->shape) {
    case 0:
        obbType = type->boxIndex;
        col = (CarPoint *)CarA_GetOrientedCollision((u8 *)car);
        hitFlag = 0;
        BuildOOBOffset(obbType, &m, car->centerOfMass, &obb);
        g_pNoRayCollideThing = (u32)car;
        src = col;
        zero = kFloatZero;
        normal = (f32 *)&hit[1];
        pts = (CarPoint *)&obb;
        for (i = 0; i < 8; i++) {
            if (t > zero) {
                ((f32 *)&dir)[0] = (pts[1].x - src[1].x) / dt;
                ((f32 *)&dir)[1] = (pts[1].y - src[1].y) / dt;
                ((f32 *)&dir)[2] = (pts[1].z - src[1].z) / dt;
                if (RayHitsTerrainAndObjects(&src[1], &dir, &t, hit)) {
                    hitFlag = 1;
                    CarA_ProcessImpulse((u8 *)car, normal, (f32 *)hit, &dir, ((CarHitObject *)hit[2].c)->impulseScale);
                }
            }
            src++;
            pts++;
        }
        g_pNoRayCollideThing = 0;
        if (hitFlag) {
            break;
        }
        if (OBoxHitsTerrainAndObjectsZeroTimeEdgesOnly(&obb, car, hit)) {
            PSVECSubtract((s32)hit, (s32)car->position, &sub);
            PSVECCrossProduct(car->angularVelocity, &sub, &cross);
            CarA_ProcessImpulse((u8 *)car, normal, (f32 *)hit, &cross, kFloatHalf);
        } else {
            *(Struct16 *)car->rotation = q2;
            *(Struct64 *)car->orientation = m;
            *(OBBOffset *)car->box = obb;
            ((OBBOffset *)car->box)->axes.forward = car->forward;
            ((OBBOffset *)car->box)->axes.right = car->right;
            ((OBBOffset *)car->box)->axes.up = car->up;
            car->flags &= ~0x180;
        }
        break;
    case 1:
        break;
    }
}

/* When a hit lands near a not-yet-detached car part (and the car is damaged enough), detaches that part: spawns a flying gib with spin, an optional effect and an optional attached slave, and marks the part as gone. */
void CarA_ProcessDamageSystem(u8 *carPtr, u8 *hitPos, s32 impact, f32 impactSpeed)
{
    GibCreateParams gib __attribute__((aligned(16)));
    ThingParams effect __attribute__((aligned(16)));
    GibSlaveParams slave __attribute__((aligned(16)));
    Vec4Words position;
    Vec4Words velocity;
    Vec4Words random;
    Vec4Words quat;
    Vec4Words slv;
    PlayerCar *self = (PlayerCar *)carPtr;
    PlayerCarConfig *config;
    u32 bit;
    u32 i;
    CarPartList *table;
    u32 effectId;
    u8 *thing;
    u8 *child;
    f32 *vec;
    f32 speed;
    f32 f;

    f = _fabs(impactSpeed);
    if (hitPos == NULL) {
        return;
    }
    config = self->config;
    if (config->minDamageImpact > impact && !(f > 7.0e1f)) {
        return;
    }
    if (!(1.0e2f * (f32)self->health / (f32)config->stats->maxHealth <= (f32)config->damagePercent)) {
        return;
    }
    table = config->motion->model->parts;
    if (table == NULL) {
        return;
    }
    /* Knock off every intact part near the hit as a gib, with its effect and slave. */
    for (i = 0; i < table->count; i++) {
        if (self->gibMask & (bit = 1 << i)) continue;
        if (table->parts[i].hasOffset) XformVec(&self->nodeMatrices[table->parts[i].node], table->parts[i].offset, &position);
        else position = *(Vec4Words *)(self->nodeMatrices[table->parts[i].node].position);
        if (!(PSVECSquareDistance((f32 *)&position, (f32 *)hitPos) < 25.0f)) continue;
        if (!table->parts[i].flags) {   /* not a damaged-look part */
            speed = RandomNumberGenerator_GetRandomFloat(4.0e1f, 8.0e1f);
            RandomNumberGenerator_GetRandomVector(&random);
            velocity = *(Vec4Words *)self->velocity;
            ((f32 *)&velocity)[0] += ((f32 *)&random)[0] * speed;
            ((f32 *)&velocity)[1] += ((f32 *)&random)[1] * speed;
            ((f32 *)&velocity)[2] += ((f32 *)&random)[2] * speed;
            SubMatrixToQuaternion(&self->nodeMatrices[table->parts[i].node], &quat);
            effectId = table->parts[i].effect;
            gib.time = 3000;
            gib.gravity = -5.0e1f;
            *(Vec4Words *)gib.velocity = velocity;
            *(Vec4Words *)gib.position = position;
            gib.id = (u32)table->parts[i].geom;
            *(Vec4Words *)gib.quaternion = quat;
            gib.flags = 1;
            if (effectId) {
                effect.id = effectId;
                *(Vec4Words *)effect.pos = position;
                *(Vec4Words *)effect.rot = quat;
                *(Vec4Words *)effect.vel = velocity;
                effect.player = 0;
                effect.timeScale = kFloatZero;
                effect.unk4C = kFloatZero;
                *(Vec4Words *)effect.zero = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(1, &effect);
            }
            RandomNumberGenerator_GetRandomVector(gib.spin);
            *(f32 *)&gib.spin[3] = 0.017453292f * RandomAdd(1.0e2f, 1.26e3f);
            thing = ThingManager_DARYL_CreateThing(6, &gib);
            if (thing && table->parts[i].slave) {
                slave.range = kFloatZero;
                slave.quaternion[3] = kFloatOne;
                slave.quaternion[0] = kFloatZero;
                slave.quaternion[1] = kFloatZero;
                slave.quaternion[2] = kFloatZero;
                vec = table->parts[i].slaveOffset;
                if (vec != NULL) {
                    slv = *(Vec4Words *)vec;
                } else {
                    slv = *(Vec4Words *)g_zeroVector;
                }
                *(Vec4Words *)slave.position = slv;
                slave.id = table->parts[i].slave;
                slave.flags = 0;
                *(Vec4Words *)slave.velocity = *(Vec4Words *)g_zeroVector;
                child = ThingManager_DARYL_CreateSlave(2, &slave, 255);
                if (child) {
                    ((ItemThing *)child)->slaveFlags = 255;
                    ThingManagerList_Append((void **)(thing + 0x88), child);
                }
            }
        }
        self->gibMask |= bit;
    }
}
/* Copies the centre of the car's collision shape into out: the box offset, or the hull offset's centre. */
void CarA_GetTargetPos(void *car_, void *out) {
    PlayerCar *car = (PlayerCar *)car_;
    switch (car->config->stats->shape) {
    case 0:
        *(Vec4Words *)out = *(Vec4Words *)car->offset;
        break;
    case 1:
        *(Vec4Words *)out = *(Vec4Words *)((OConvexHull *)car->hullOffset)->center;
        break;
    }
}

/* Fills the HUD info block for a car: health %, weapon ammo, speed (debounced), nitro, screen position, and pending popup values. */
void CarA_GetInterfaceInfo(void *carArg, void *infoArg) {
    PlayerCar *car = carArg;
    CarInterfaceInfo *info = infoArg;
    WeaponRack *weapon;
    weapon = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_WEAPON_RACK);
    info->health = (u32)(100.0f * ((f32)car->health / (f32)car->config->stats->maxHealth));
    if ((f32)info->health > 100.0f)
        info->health = 100;
    if (weapon && weapon->slots[weapon->current].weapon) {
        if (GameSettings_IsCheatEnabled(0))
            weapon->slots[weapon->current].ammo = weapon->slots[weapon->current].weapon->info->maxAmmo;
        if (weapon->slots[weapon->current].weapon->info->ammoPerStep) {
            info->ammoPercent = (u32)(100.0f * ((f32)weapon->slots[weapon->current].ammo /
                                                (f32)weapon->slots[weapon->current].weapon->info->maxAmmo));
            info->ammoStep = info->ammoPercent / weapon->slots[weapon->current].weapon->info->ammoPerStep;
        } else {
            info->ammoPercent = 0;
            info->ammoStep = 0;
        }
        if (weapon->slots[weapon->current].weapon->info)
            info->weaponIcon = weapon->slots[weapon->current].weapon->info->icon;
    }
    /* The speed readout only changes direction after it has held for 6 frames. */
    info->speed = (u32)_fabs(0.681818f * car->wheelSpin);
    if (car->hudSpeedRising && info->speed < car->hudSpeed) {
        car->hudSpeedFrames++;
        if (car->hudSpeedFrames > 5) {
            car->hudSpeedRising = 0;
            car->hudSpeedFrames = 0;
            car->hudSpeed = info->speed;
        } else
            info->speed = car->hudSpeed;
    } else if (car->hudSpeedRising) {
        car->hudSpeedFrames = 0;
        car->hudSpeed = info->speed;
    }
    if (!car->hudSpeedRising && info->speed > car->hudSpeed) {
        car->hudSpeedFrames++;
        if (car->hudSpeedFrames > 5) {
            car->hudSpeedRising = 1;
            car->hudSpeedFrames = 0;
            car->hudSpeed = info->speed;
        } else
            info->speed = car->hudSpeed;
    } else if (!car->hudSpeedRising) {
        car->hudSpeedFrames = 0;
        car->hudSpeed = info->speed;
    }
    info->engineSpeed = (u32)car->engineSpeed;
    info->nitro = (f32)(car->nitro / 300);
    info->heightGauge = 0.2f * (100.0f + car->position[1]);
    if (car->player && (car->player->flags & 0x200)) {
        u32 players;
        if (GameSettings_GetCodeVariable(0x198, 0))
            players = CameraManager_GetActiveCameras();
        else
            players = PlayerManager_PlayerHumanCount();
        /* Split screen: pick the layout and this player's corner. */
        if (players > 1) {
            if (players == 2) {
                info->hudLayout = car->config->hud->layoutTwo;
                if (car->player->view == 1) {
                    info->hudX = 0;
                    info->hudY = 10;
                } else {
                    info->hudX = 0;
                    info->hudY = 230;
                }
            } else {
                info->hudLayout = car->config->hud->layoutFour;
                if (car->player->view == 1) {
                    info->hudX = 10;
                    info->hudY = 10;
                } else if (car->player->view == 2) {
                    info->hudX = 310;
                    info->hudY = 10;
                } else if (car->player->view == 3) {
                    info->hudX = 10;
                    info->hudY = 230;
                } else {
                    info->hudX = 310;
                    info->hudY = 230;
                }
            }
        } else {
            info->hudLayout = car->config->hud->layoutSingle;
            info->hudX = 0;
            info->hudY = 0;
        }
    }
    if (weapon && weapon->slots[weapon->current].active) {
        info->weaponActive = 1;
        info->weaponHudValue = weapon->slots[weapon->current].weapon->info->hudValue;
    }
    /* One-shot messages are handed over once. */
    if (car->stuntMessage) {
        info->stuntMessage = car->stuntMessage;
        car->stuntMessage = 0;
    }
    if (car->pickupMessage) {
        info->pickupMessage = car->pickupMessage;
        car->pickupMessage = 0;
    }
    if (car->scoreMessage) {
        info->scoreMessage = car->scoreMessage;
        car->scoreMessage = 0;
    }
    if (car->failMessage) {
        info->failMessage = car->failMessage;
        car->failMessage = 0;
    }
}
/* A thing's physical (surface) properties, from its vtable's slot 10. */
typedef struct CarSurface {
    u8 pad00[4];
    f32 belowMin;           /* 0x04: impulse range of the effects for a hit below the car's middle */
    f32 belowMax;           /* 0x08 */
    f32 aboveMin;           /* 0x0C: ... and above it */
    f32 aboveMax;           /* 0x10 */
    f32 friction;           /* 0x14 */
    f32 unk18;              /* 0x18: > 0 for both cars before a hit counts as frontal */
    u8 pad1C[0x28];
    u32 belowEffectCount;   /* 0x44 */
    u32 *belowEffects;      /* 0x48: effect thing ids, weakest to strongest */
    u32 aboveEffectCount;   /* 0x4C */
    u32 *aboveEffects;      /* 0x50 */
} CarSurface;

/* The collision CarA_DynamicCollideImpact is given. */
typedef struct CarCollision {
    f32 point[4];           /* 0x00: world space */
    f32 normal[4];          /* 0x10 */
    Thing *objectA;         /* 0x20 */
    Thing *objectB;         /* 0x24: NULL for the world */
    CarSurface *surface;    /* 0x28: the other side's, looked up on demand */
} CarCollision;

/* Restarts a car's damage slave effects: releases the old ones, then triggers each
   event of the group whose health threshold is above the current health ratio. */
static inline void CarA_TriggerDamageSlaves_Inline(u8 *motion, PlayerCarConfig *def, f32 ratio, u8 *data, Vec4Words *extra) {
    u32 off;
    u32 i;
    SlaveWeapon *group = def->slaveGroups;
    MotionState_ReleaseSlavesByType(motion, CAR_SLAVES_DAMAGE);
    i = 0;
    off = i;
    for (; i < group[CAR_SLAVES_DAMAGE].slaveCount; i++) {
        CarDamageSlaveDef *entry;
        *extra = *(Vec4Words *)data;
        entry = (CarDamageSlaveDef *)(group[CAR_SLAVES_DAMAGE].slaveDefs + off);
        if (entry != NULL && ratio < entry->healthPercent) {
            /* motion + 0x14 is the car's slave list */
            ThingManagerList_TriggerSlaves(motion + 0x14, entry, entry, extra, &g_zeroVector, 2);
        }
        off += sizeof(CarDamageSlaveDef);
    }
}

/* Applies a collision impulse to a car: damps velocity on hard hits, updates damage/health and force feedback,
 * adds torque and spark effects, clamps angular velocity, and handles the car's death when health runs out. */
void CarA_DynamicCollideImpact(PlayerCar *car, CarCollision *other, s32 damage, f32 farg0)
{
    u8 *data = lbl_800CC5E0;
    Vec4Words hitv __attribute__((aligned(16))) = *(Vec4Words *)other->normal;
    Vec4Words hitpos __attribute__((aligned(16))) = *(Vec4Words *)other->point;
    Vec4Words velocity __attribute__((aligned(16))) = *(Vec4Words *)car->velocity;
    f32 plane[4] __attribute__((aligned(16)));
    f32 position[4] __attribute__((aligned(16)));
    f32 delta[4] __attribute__((aligned(16)));
    Vec4Words up __attribute__((aligned(16)));
    Vec4Words axis __attribute__((aligned(16)));
    f32 force[4] __attribute__((aligned(16)));
    f32 torque[4] __attribute__((aligned(16)));
    f32 radius[4] __attribute__((aligned(16)));
    f32 cross[4] __attribute__((aligned(16)));
    Vec4Words normal __attribute__((aligned(16)));
    f32 angularLocal[4] __attribute__((aligned(16)));
    f32 angularScaled[4] __attribute__((aligned(16)));
    f32 scaled[4];
    f32 local[4];
    f32 com1_delta[4];
    f32 com1_world[4];
    f32 com2_delta[4];
    f32 com2_world[4];
    f32 dotUp;
    f32 impulse;
    f32 dot, len;
    f32 d;
    /* Tipped well over: a hit pushing it further over (while it moves up) fails the stunt and
       slows it down; side hits on a tipped car shift the centre of mass forward to roll it. */
    if (car->up[1] < 0.3f) {
        dot = PSVECDotProduct(car->up, &hitv);
        len = PSVECDotProduct(car->up, car->velocity);
        if (farg0 < 0.0f) dot *= -1.0f;
        if (dot < (-0.5f) && len > 0.0f) {
            if (other->objectB == NULL ||
                other->objectA->player != other->objectB->player) {
                CarA_StuntFail(car);
            }
            car->tipTimer = 100;
            car->angularMomentum[0] *= 0.9f;
            car->angularMomentum[1] *= 0.9f;
            car->angularMomentum[2] *= 0.9f;
            InverseXformVecOrientation(car->orientation, car->angularMomentum, local);
            scaled[0] = car->inertiaX * local[0];
            scaled[1] = car->inertiaY * local[1];
            scaled[2] = car->inertiaZ * local[2];
            XformVecOrientation(car->orientation, scaled, car->angularVelocity);
            car->velocity[0] *= 0.9f;
            car->velocity[1] *= 0.9f;
            car->velocity[2] *= 0.9f;
        }
        if (_fabs(PSVECDotProduct(car->right, &hitv)) > 0.7f)
            car->tipTimer = 100;
        if (_fabs(PSVECDotProduct(car->forward, &hitv)) > 0.7f) {
            if (car->comShift == CAR_COM_NONE) {
                f32 *com = car->config->camera->position;
                f32 com_z, com_x, com_y;
                com_x = com[0];
                com_z = com[2];
                com_y = kFloatOne - car->boxMin[1];
                com1_delta[0] = com_x - car->centerOfMass[0];
                com1_delta[1] = com_y - car->centerOfMass[1];
                com1_delta[2] = com_z - car->centerOfMass[2];
                XformVecOrientation(car->orientation, com1_delta, com1_world);
                car->position[0] -= com1_world[0];
                car->position[1] -= com1_world[1];
                car->position[2] -= com1_world[2];
                car->centerOfMass[0] = com_x;
                car->centerOfMass[1] = com_y;
                car->centerOfMass[2] = com_z;
                car->flags |= 0x100;
                car->comShift = CAR_COM_FRONT;
            }
        } else if (car->comShift == CAR_COM_FRONT) {
            f32 *com = car->config->camera->position;
            f32 com_x = com[0], com_z = com[2], com_y = com[1];
            com2_delta[0] = com_x - car->centerOfMass[0];
            com2_delta[1] = com_y - car->centerOfMass[1];
            com2_delta[2] = com_z - car->centerOfMass[2];
            XformVecOrientation(car->orientation, com2_delta, com2_world);
            car->position[0] -= com2_world[0];
            car->position[1] -= com2_world[1];
            car->position[2] -= com2_world[2];
            car->centerOfMass[0] = com_x;
            car->centerOfMass[1] = com_y;
            car->centerOfMass[2] = com_z;
            car->flags |= 0x100;
            car->comShift = CAR_COM_NONE;
        }
        if (other->normal[1] > 0.7f && car->groundNormal[1] < kFloatHalf) {
            car->groundNormal[0] = 0.0f;
            car->groundNormal[1] = 1.0f;
            car->groundNormal[2] = 0.0f;
        }
        car->stateFlags &= ~CAR_FLAG_AIRBORNE_FX;
        MotionState_ReleaseSlavesByType(car->motion, CAR_SLAVES_AIRBORNE);
    }
    /* Hitting the world from below the car's middle: slide the contact down and along the car. */
    if (other->objectB == NULL &&
        PSVECDotProduct(other->normal, car->forward) < (-0.85f)) {
        Create_Plane(plane, car->up, car->position);
        d = Distance_Plane(plane, &hitpos);
        if (d < 5.0f && d > 0.0f) {
            f32 projection = PSVECDotProduct(&hitv, car->up);
            f32 amount;
            ((f32 *)&hitv)[0] -= projection * car->up[0];
            ((f32 *)&hitv)[1] -= projection * car->up[1];
            ((f32 *)&hitv)[2] -= projection * car->up[2];
            amount = d * kFloatHalf;
            ((f32 *)&hitpos)[0] -= car->up[0] * amount;
            ((f32 *)&hitpos)[1] -= car->up[1] * amount;
            ((f32 *)&hitpos)[2] -= car->up[2] * amount;
        }
    }

    /* Damage: knock parts off, take health in steps of 30, restart the smoke and fire. */
    damage -= car->config->stats->armor;
    if (damage > 0 && car->slaveWeaponTimers[3] >= 10000) {
        CarA_ProcessDamageSystem((u8 *)car, (u8 *)other, damage, farg0);
        car->damage += damage;
        if (car->damage > 30) {
            while (car->damage > 30) {
                car->health -= 30;
                car->damage -= 30;
            }
            if (GameSettings_IsCheatEnabled(6) && car->player != NULL && Player_IsHuman(car->player)) {
                car->health = car->config->stats->maxHealth;
            }
            {
                u32 i = car->config->slaveGroupCount;
                if (i >= 2) {
                    PlayerCarConfig *def = car->config;
                    f32 ratio = 1.0e2f * (f32)car->health / (f32)def->stats->maxHealth;
                    u8 *motion = car->motion;
                    Vec4Words extra;
                    CarA_TriggerDamageSlaves_Inline(motion, def, ratio, data, &extra);
                }
            }
        }
    }

    /* A hard car-car hit knocks the held item off, unless the ground is in the way. */
    if (other->objectB != NULL &&
        other->objectA->vtable == g_carAVTable &&
        other->objectB->vtable == g_carAVTable &&
        _fabs(farg0) > car->config->camera->itemDropImpact) {
        ItemThing *item = (ItemThing *)ThingManagerList_GetByType(car->slaves, 4);
        if (item != NULL) {
            f32 rayLength = 1.0f;
            WeaponRack *rack = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_WEAPON_RACK);
            CollisionMatrix matrix;
            rack->flags &= 0xFFBFFDFF;
            XformVec(&car->nodeMatrices[item->parentNode], item->position, position);
            if (!(s8)RayHitsTerrain((s32)car->position, (s32)position, (s32)&rayLength, 0)) {
                Trigger_ItemDropped((u32)car, (u32)item);
                ThingManagerList_Remove(car->slaves, item);
                MultiplyMatrix(item->orientation, car->orientation, &matrix);
                *(CollisionMatrix *)item->orientation = matrix;
                ThingManagerList_Append((void **)(g_thingManager + THING_MANAGER_ACTIVE_LIST), item);
                item->holdTimer = 1000;
                item->flags &= 0xFFFBFFF5;
                *(Vec4Words *)item->velocity = *(Vec4Words *)car->velocity;
                item->velocity[1] += 30.0f;
                if (item->gridCell != 0 && item->vtable == (void **)g_itemVTable)
                    Thing_AddToGrid(item, (void *)3);
            }
        }
    }

    /* The impulse itself, felt through the force feedback. */
    {
        f32 magnitude;
        impulse = farg0 / car->config->stats->mass;
        magnitude = _fabs(impulse);
        car->velocity[0] += ((f32 *)&hitv)[0] * impulse;
        car->velocity[1] += ((f32 *)&hitv)[1] * impulse;
        car->velocity[2] += ((f32 *)&hitv)[2] * impulse;
        if (car->player != NULL && Player_IsHuman(car->player) && magnitude > 0.0f) {
            f32 duration;
            f32 strength = 0.06f * magnitude;
            Player *player = car->player;
            f32 remaining;
            duration = 0.3f;
            remaining = strength;
            if (strength > 1.0f) strength = 1.0f;
            if (remaining > 2.0f) {
                remaining -= 1.0f;
                Input_SetForceFeedback(player->inputPort, 0, 1.0f, 0.15f);
            }
            while (remaining > 1.0f) {
                remaining *= 0.5f;
                duration += 0.2f;
                if (duration > 0.8f) { duration = 0.8f; break; }
            }
            Input_SetForceFeedback(player->inputPort, 1, strength, duration);
        }
    }

    /* Surface friction, and the surface's spark/dust effect when the camera is near. */
    if (other->surface != NULL || other->objectB != NULL) {
        f32 friction;
        if (other->surface == NULL) {
            Thing *object = other->objectA;
            if (object == (Thing *)car) {
                object = other->objectB;
                other->surface = ((CarSurface *(*)(void *))((void **)object->vtable)[10])(object);
            } else {
                other->surface = ((CarSurface *(*)(void *))((void **)object->vtable)[10])(object);
            }
        }
        if (farg0 > 0.0f) friction = 0.02f * -other->surface->friction;
        else friction = 0.02f * other->surface->friction;
        if (farg0 != 0.0f && PSVECDotProduct(other->normal, car->up) < 0.5f) {
            f32 x = car->velocity[0] * friction;
            f32 y = car->velocity[1] * friction;
            f32 z = car->velocity[2] * friction;
            car->velocity[0] += x;
            car->velocity[1] += y;
            car->velocity[2] += z;
            ((f32 *)&hitv)[0] += 0.1f * x;
            ((f32 *)&hitv)[1] += 0.1f * y;
            ((f32 *)&hitv)[2] += 0.1f * z;
        }

        if (other->objectB == NULL && Gfx_GetMinCameraDistSquared(car->position) < 1.0e4f) {
            f32 angle;
            u32 effect = 0;
            up = *(Vec4Words *)(data + 0xF0);
            axis = *(Vec4Words *)(data + 0x100);
            dotUp = PSVECDotProduct(other->normal, &up);
            PSVECSubtract((s32)other, (s32)car->position, delta);
            /* Pick the effect by impulse from the below/above list. */
            if (PSVECDotProduct(car->up, delta) < 0.0f) {
                CarSurface *props = other->surface;
                u32 count = props->belowEffectCount;
                s32 index = (s32)((f32)count * ((impulse - props->belowMin) / (props->belowMax - props->belowMin)) - 1.0f);
                if (index >= (s32)count) index = count - 1;
                if (index >= 0 && count != 0) effect = props->belowEffects[index];
            } else {
                CarSurface *props = other->surface;
                u32 count = props->aboveEffectCount;
                s32 index = (s32)((f32)count * ((impulse - props->aboveMin) / (props->aboveMax - props->aboveMin)) - 1.0f);
                if (index >= (s32)count) index = count - 1;
                if (index >= 0 && count != 0) effect = props->aboveEffects[index];
            }
            if (effect != 0) {
                ThingParams params;
                if (dotUp < (-0.98f)) GenerateQuaternion(&axis, params.rot, 3.1415927f);
                else if (dotUp > 0.98f) {
                    f32 one = kFloatOne;
                    f32 zero = kFloatZero;
                    ((f32 *)params.rot)[0] = zero;
                    ((f32 *)params.rot)[3] = one;
                    ((f32 *)params.rot)[1] = zero;
                    ((f32 *)params.rot)[2] = zero;
                } else {
                    angle = acos(dotUp);
                    PSVECCrossProduct(&up, other->normal, &axis);
                    if (PSVECSquareMag((f32 *)&axis)) PSVECNormalize((f32 *)&axis, (f32 *)&axis);
                    GenerateQuaternion(&axis, params.rot, angle);
                }
                params.id = effect;
                *(Vec4Words *)params.pos = *(Vec4Words *)other->point;
                *(Vec4Words *)params.vel = *(Vec4Words *)car->velocity;
                params.player = (u32)car->player;
                params.timeScale = 0.0f;
                params.unk4C = 0.0f;
                *(Vec4Words *)params.zero = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(1, &params);
            }
        }
    }

    /* The torque. A front corner hit while driving forward spins the car about its up axis only
       (clamped), or flags a frontal hit. */
    {
        f32 side, forward, turn;
        PSVECSubtract((s32)&hitpos, (s32)car->position, radius);
        force[0] = farg0 * ((f32 *)&hitv)[0];
        force[1] = farg0 * ((f32 *)&hitv)[1];
        force[2] = farg0 * ((f32 *)&hitv)[2];
        PSVECCrossProduct(radius, force, torque);
        side = PSVECDotProduct(radius, car->right);
        PSVECCrossProduct(force, radius, cross);
        turn = PSVECDotProduct(cross, car->up);
        forward = PSVECDotProduct(radius, car->forward);
        if (_fabs(PSVECDotProduct(other->normal, car->up)) < 0.3f &&
            forward > 0.0f && car->wheelsOnGround != 0 && side * turn < 0.0f &&
            PSVECDotProduct(&velocity, car->forward) > _fabs(PSVECDotProduct(&velocity, car->right))) {
            f32 speed = PSVECDotProduct(car->forward, car->velocity);
            f32 vertical = PSVECDotProduct(car->up, torque);
            if (other->objectB == NULL ||
                (((CarSurface *(*)(void *))((void **)other->objectA->vtable)[10])(other->objectA)->unk18 > 0.0f &&
                 ((CarSurface *(*)(void *))((void **)other->objectB->vtable)[10])(other->objectB)->unk18 > 0.0f)) {
                Player *player = car->player;
                if (player != NULL && player->controls.throttle == 0) car->stateFlags |= CAR_FLAG_RESYNC_ENGINE;
                else car->boostLevel = 0.0f;
            }
            if (other->objectB != NULL &&
                !((other->objectA->flags & 8) && other->objectA->health != 0) &&
                !((other->objectB->flags & 8) && other->objectB->health != 0)) {
                ProjectVectorToNormal(car->up, torque);
            } else {
                f32 sign = 1.0f;
                torque[0] -= vertical * car->up[0];
                torque[1] -= vertical * car->up[1];
                torque[2] -= vertical * car->up[2];
                if (vertical < 0.0f) {
                    sign = -1.0f;
                    vertical *= sign;
                }
                if (vertical < 1.2e3f) vertical = 1.2e3f;
                if (vertical > 4.5e3f) vertical = 4.5e3f;
                vertical *= sign;
                torque[0] -= vertical * car->up[0];
                torque[1] -= vertical * car->up[1];
                torque[2] -= vertical * car->up[2];
            }
            if (other->objectA == (Thing *)car) {
                if (speed < 0.0f) ProjectVectorToNormal(car->velocity, &hitv);
            } else if (speed > 0.0f) ProjectVectorToNormal(car->velocity, &hitv);
        } else if (_fabs(farg0) > 1.0e1f && other->objectB == NULL &&
                   car->wheelsOnGround != 0 &&
                   _fabs(PSVECDotProduct(car->up, other->normal)) < 0.3f &&
                   _fabs(PSVECDotProduct(car->right, other->normal)) < 0.99f && forward > 0.0f) {
            car->stateFlags |= 0x2000;
        }
        car->angularMomentum[0] += torque[0];
        car->angularMomentum[1] += torque[1];
        car->angularMomentum[2] += torque[2];
    }

    /* A frontal force-feedback jolt, once per airborne spell. */
    if (car->player != NULL && Player_IsHuman(car->player) && !(car->stateFlags & CAR_FLAG_NO_AIR_FORCE)) {
        f32 strength;
        normal = *(Vec4Words *)other->normal;
        strength = 2.0e2f * _fabs(farg0 / 1.0e3f);
        ProjectVectorToNormal(car->right, &normal);
        strength *= MagnitudeVector(&normal);
        if (strength > 2.0e1f) {
            Player *player = car->player;
            Wheel_StopCarAirborne(player->inputPort);
            {
                s32 wheel = player->inputPort;
                Wheel_PlayFrontalCollisionForce(wheel, (s32)(strength <= 255.0f ? strength : 255.0f));
            }
            car->stateFlags |= CAR_FLAG_NO_AIR_FORCE;
        }
    }

    /* With at most one wheel down, clamp the angular speed. */
    if (car->wheelsOnGround <= 1) {
        const f32 limit = car->config->camera->maxAngularSpeed;
        f32 sq, factor;
        InverseXformVecOrientation(car->orientation, car->angularMomentum, angularLocal);
        angularScaled[0] = car->inertiaX * angularLocal[0];
        angularScaled[1] = car->inertiaY * angularLocal[1];
        angularScaled[2] = car->inertiaZ * angularLocal[2];
        sq = PSVECSquareMag(angularScaled);
        if (sq > limit * limit) {
            factor = limit / Sqrt(sq);
            angularScaled[0] *= factor;
            angularScaled[1] *= factor;
            angularScaled[2] *= factor;
            angularLocal[0] = angularScaled[0] / car->inertiaX;
            angularLocal[1] = angularScaled[1] / car->inertiaY;
            angularLocal[2] = angularScaled[2] / car->inertiaZ;
            XformVecOrientation(car->orientation, angularLocal, car->angularMomentum);
        }
    }
    {
    f32 scaled2[4], local2[4];
    InverseXformVecOrientation(car->orientation, car->angularMomentum, local2);
    scaled2[0] = car->inertiaX * local2[0];
    scaled2[1] = car->inertiaY * local2[1];
    scaled2[2] = car->inertiaZ * local2[2];
    XformVecOrientation(car->orientation, scaled2, car->angularVelocity);
    }
    /* Death: drop the placement's item, credit the killer, play the death effect, release the car. */
    if (car->health <= 0) {
        Thing *killer;
        VehiclePlacement *act = car->placement;
        ItemDef *itemData;
        if (act != NULL && (itemData = act->dropItem) != NULL) {
            ItemThingParams item;
            ItemThing *thing;
            item.pos = *(Vec4Words *)car->position;
            ((f32 *)&item.pos)[1] += itemData->spawnHeight;
            item.vel[0] = 0.0f; item.vel[1] = 0.0f; item.vel[2] = 0.0f;
            item.def = itemData;
            item.rot[3] = 1.0f;
            item.rot[0] = 0.0f; item.rot[1] = 0.0f; item.rot[2] = 0.0f;
            item.drawDistance = 0.0f; item.spawnFlag = 0;
            thing = ThingManager_DARYL_CreateThing(4, &item);
            if (thing != NULL) {
                thing->flags |= 1;
                if (itemData->spawnEffect != 0) {
                    ThingParams effect;
                    effect.id = itemData->spawnEffect;
                    *(Vec4Words *)effect.pos = *(Vec4Words *)car->position;
                    *(Vec4Words *)effect.rot = *(Vec4Words *)item.rot;
                    ((f32 *)effect.vel)[2] = 0.0f;
                    ((f32 *)effect.vel)[1] = 0.0f;
                    ((f32 *)effect.vel)[0] = 0.0f;
                    effect.player = 0; effect.timeScale = 0.0f;
                    *(Vec4Words *)effect.zero = *(Vec4Words *)g_zeroVector;
                    ThingManager_DARYL_CreateThing(1, &effect);
                }
            }
        }
        if (other->objectA == (Thing *)car) killer = other->objectB;
        else killer = other->objectA;
        if (car->player != NULL) {
            if (killer != NULL && killer->player != NULL && Player_IsHuman(killer->player))
                car->player->flags |= 0x40;
            else car->player->flags &= ~0x40;
        }
        if (!Player_IsHuman(car->player) && car->config->deathEffect != 0) {
            ThingParams effect;
            Vec4Words zero;
            const Vec4Words *origin = (const Vec4Words *)g_zeroVector;
            effect.id = car->config->deathEffect;
            *(Vec4Words *)effect.pos = *(Vec4Words *)car->position;
            *(Vec4Words *)effect.rot = *(Vec4Words *)car->rotation;
            zero = *origin;
            *(Vec4Words *)effect.vel = zero;
            effect.player = (u32)car->player;
            effect.timeScale = 0.0f;
            *(Vec4Words *)effect.zero = zero;
            ThingManager_DARYL_CreateThing(1, &effect);
        }
        Thing_ProcessEndEvent(car, car->config->stats, other, car->angularVelocity);
        if (killer != NULL && killer->player != NULL) ++killer->player->secondaryScore;
        if (GameSettings_GetCodeVariable(0x12D, 0) >= 3 && car->player) {
            u32 offset; u16 i; u32 j;
            car->player->lastNavPoint = car->nearestNavPoint;
            for (i = 0; i < 6; ++i) {
                NavPoint *nav;
                offset = CAR_NAV_ROUTE + i * 4; j = i;
                if (!*(NavPoint **)((u8 *)car + offset) || !*(NavPoint **)((u8 *)car + CAR_NAV_ROUTE + 4 + i * 4)) break;
                nav = NavHolder_GetNavPoint(car->nearestNavPoint);
                if (nav == *(NavPoint **)((u8 *)car + offset)) {
                    car->player->nextNavId = car->navRoute[j + 1]->index; break;
                }
            }
        }
        Trigger_VehicleKilled(car);
        OConvexHullHolder_Release(car->hullOffset); car->hullOffset = 0;
        if ((u32)car->engineSound != CAR_NO_SOUND) SoundSource_Stop(car->engineSound);
        if ((u32)car->idleSound != CAR_NO_SOUND) SoundSource_Stop(car->idleSound);
        if ((u32)car->rollSound != CAR_NO_SOUND) SoundSource_Stop(car->rollSound);
        car->engineSound = -1; car->idleSound = -1; car->rollSound = -1;
        MotionState_Release(car->motion); Thing_Release(car);
    }
    /* Hitting the world or a breakable ends the stunt. */
    if (other->objectB == NULL ||
        other->objectA->vtable == (void *)g_destructibleVTable ||
        other->objectA->vtable == (void *)g_physicalObjectVTable ||
        other->objectB->vtable == (void *)g_destructibleVTable ||
        other->objectB->vtable == (void *)g_physicalObjectVTable) {
        car->stateFlags &= ~CAR_FLAG_STUNTING;
        MotionState_ReleaseSlavesByType(car->motion, CAR_SLAVES_STUNT);
        ThingManagerList_RemoveReleasedThings(car->slaves);
    }
    car->collisionFreeTime = 0;
}

/* The shape a car is hit against: its box (rebuilt first when the car's flags ask for it) or its convex hull; NULL for an unknown shape. */
void *CarA_GetOrientedCollision(void *carArg) {
    PlayerCar *car = carArg;
    PlayerCarStats *stats = car->config->stats;
    u32 flags;
    switch (stats->shape) {
    case 0:
        if (car->flags & 0x180) {
            BuildOOBOffset(stats->boxIndex, car->orientation, car->centerOfMass, car->offset);
            flags = car->flags;
            flags &= ~0x180;
            car->flags = flags;
        }
        return car->offset;
    case 1:
        BuildOConvexHullOffset(car->hullOffset, stats->hullIndex, car->orientation, car->centerOfMass);
        return car->hullOffset;
    default:
        return 0;
    }
}

/* Returns the surface script of the surface the car's config stats name. */
s32 CarA_GetSurfaceScript(void *carArg) {
    PlayerCar *car = carArg;
    return car->config->stats->surfaceScript;
}

/* Fills the camera info for a car: picks the camera point list for the current view format, sets the look direction, the car-relative offset and the collision shape offset. */
void CarA_GetCameraOrientationInfo(void *carArg, u32 frame, void *infoArg) {
    CarCameraInfo *out = infoArg;
    PlayerCar *car = carArg;
    CameraPointList *list = &car->config->camera->lists[0];
    f32 zero;
    f32 mag;
    PlayerCarStats *stats;
    void *src;
    u8 vec[16] __attribute__((aligned(16)));
    if ((u32)ViewManager_GetViewFormat() > 1) {
        list = &car->config->camera->lists[1];
    }
    out->numPoints = list->count;
    if (list->count == 0) {
        Thing_GetCameraOrientationInfo((u8 *)car, frame, (u8 *)out);
    } else {
        zero = kFloatZero;
        out->pointAddr = list->points + (frame % list->count) * 0xC;
        out->weight = car->cameraWeight;
        *(Vec4Words *)out->lookDir = *(Vec4Words *)car->groundNormal;
        if (out->lookDir[0] != zero && out->lookDir[1] != zero &&
            out->lookDir[2] != zero) {
            mag = PSVECSquareMag(out->lookDir);
            if (mag != kFloatZero) {
                PSVECNormalize(out->lookDir, out->lookDir);
            }
        }
    }
    if (car->cameraDistance < 0x2710) {
        out->weight = kFloatZero;
    }
    PSVECSubtract((s32)car->centerOfMass, (s32)car->config->camera, vec);
    XformVec(car->orientation, vec, out->relativePos);
    stats = car->config->stats;
    switch (stats->shape) {
    case 1:
        break;
    case 0:
        switch (stats->shape) {
        case 0:
            if (car->flags & 0x180) {
                BuildOOBOffset(stats->boxIndex, car->orientation, car->centerOfMass, car->offset);
                car->flags &= ~0x180;
            }
            src = car->offset;
            break;
        case 1:
            BuildOConvexHullOffset(car->hullOffset, stats->hullIndex, car->orientation, car->centerOfMass);
            src = car->hullOffset;
            break;
        default:
            src = 0;
            break;
        }
        *(Vec4Words *)out->shapeOffset = *(Vec4Words *)src;
        break;
    }
}

/* Returns the car's cached nearest nav point index; if unset (-1), looks it up and picks a random 300+-100 refresh timer. */
s32 CarA_GetNearestNavPoint(PlayerCar *car) {
    s32 timer;
    if ((u32)car->nearestNavPoint == 0xFFFFFFFF) {
        car->nearestNavPoint = NavHolder_FindIndexOfNearestNavPoint(car->position, car->nearestNavPoint);
        timer = RandomAdd_s32(300, 100);
        car->navRefreshTimer = timer;
        car->navRefreshTimer = timer;
    }
    return car->nearestNavPoint;
}
/* Casts a ray against the car's collision shape. The car's matrix is copied and its
   position (obbParams transformed by the matrix) is filled in, then the physical properties
   test runs. On a hit closer than maxT, the car's velocity is written to the hit. Returns the hit distance. */
f32 CarA_CollideWithRay(PlayerCar *car, void *origin, void *dir, u8 *out, f32 maxT) {
    Struct64 tmp __attribute__((aligned(16)));
    f32 t;

    tmp = *(Struct64 *)car->orientation;
    XformVec(car->orientation, car->centerOfMass, &tmp.d[6]);
    t = PhysicalProperties_CollideWithRay(car->config->stats, &tmp, origin, dir, out, maxT);
    if (out != NULL && t < maxT) {
        *(Struct16 *)(out + 0x30) = *(Struct16 *)car->velocity; /* RayHit.surfaceVelocity (collision.h is not included here) */
    }
    return t;
}

/* Applies a picked-up item to the car (wild card, rack, stunt bonus, etc. by item type).
   Returns 1 if the item was consumed, 0 otherwise. */
s32 CarA_ProcessItemPickup(PlayerCar *car, ItemThing *item) {
    s32 ret = 0;
    Trigger_ItemPickedUp((u32)car, (u32)item);
    car->pickupMessage = item->def->pickupMessage;
    switch (item->def->type) {
    case 1:
    case 2:
    case 3:
    case 6: {
        /* A wild card: into the weapon rack. */
        u32 rack = ThingManagerList_GetByType(car->slaves, THING_WEAPON_RACK);
        if (rack != 0) {
            WildCardRack_Add(rack, item->def, item->amount);
            Item_Release(item);
            if (item->owner != NULL) {
                item->owner->respawnTimer = item->owner->linked;
            }
            ret = 1;
        }
        break;
    }
    case ITEM_TYPE_HELD: {
        /* Mount it on the weapon rack, unless the car already holds one. */
        WeaponRack *ent;
        ItemDef *q;
        PlayerCarConfig *st;
        f32 v[4] __attribute__((aligned(16)));
        if (ThingManagerList_GetByType(car->slaves, 4) != 0) {
            break;
        }
        ent = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_WEAPON_RACK);
        q = item->def;
        st = car->config;
        v[0] = ent->position[0];
        v[1] = st->camera->itemMountHeight + (ent->position[1] + q->spawnHeight);
        v[2] = ent->position[2];
        v[3] = 1.0f;
        ThingManagerList_Remove(g_thingManager + THING_MANAGER_ACTIVE_LIST, item);
        ThingManagerList_Append((void **)car->slaves, item);
        item->parentNode = ent->parentNode;
        item->slaveFlags = 0xef;
        item->quaternion[3] = 1.0f;
        item->quaternion[0] = 0.0f;
        item->quaternion[1] = 0.0f;
        item->quaternion[2] = 0.0f;
        QuaternionToSubMatrix(item->quaternion, item->orientation);
        *(Vec4Words *)item->position = *(Vec4Words *)v;
        item->position[3] = 1.0f;
        *(Vec4Words *)item->velocity = *(Vec4Words *)g_zeroVector;
        Grid_FreeObject(item->gridObject);
        item->holder = (ItemHolder *)car->player;
        item->gridObject = NULL;
        item->placement = item->owner;
        ent->flags = (ent->flags | 0x400000) | 0x200;
        item->flags |= 8;
        ret = 1;
        break;
    }
    case 8: {
        /* Starts one of the car's pick-up slave groups. */
        PlayerCarConfig *st;
        ItemDef *q;
        u16 idx;
        st = car->config;
        q = item->def;
        idx = q->value;
        if (st->pickupSlaveCount > idx) {
            MotionState_InitAllSlavesNow(car->motion, st->pickupSlaves[idx].slaves, idx & 0xff);
        }
        Item_Release(item);
        if (item->owner != NULL) {
            item->owner->respawnTimer = item->owner->linked;
        }
        ret = 1;
        break;
    }
    case 9:
        car->bonusPickups = car->bonusPickups + 1;
        Item_Release(item);
        if (item->owner != NULL) {
            item->owner->respawnTimer = item->owner->linked;
        }
        ret = 1;
        break;
    case 10:
        if (Player_IsHuman(car->player) == 0) {
            break;
        }
        Item_Release(item);
        if (item->owner != NULL) {
            item->owner->respawnTimer = item->owner->linked;
        }
        ret = 1;
        break;
    case 11: {
        /* Score points (human players): score, nitro, and a refill of every wild card. */
        WeaponRack *thing;
        ItemDef *q;
        u8 r31;
        u16 r29;
        s32 max;
        s32 i;
        if (car->player == NULL) {
            break;
        }
        if (Player_IsHuman(car->player) != 0) {
            thing = (WeaponRack *)ThingManagerList_GetByType(car->slaves, THING_WEAPON_RACK);
            q = item->def;
            r31 = thing->current;
            max = 99999;
            r29 = q->value;
            car->player->interfaceDirty = 1;
            car->player->primaryScore += r29;
            if (car->player->primaryScore > max) {
                car->player->primaryScore = max;
            }
            sprintf(stunt_msg_buffer, "Points +%d", r29);
            car->stuntMessage = (char *)&g_stuntLossString;
            car->nitro += (s32)((f32)(u32)r29 * car->config->stunts->nitroPerPoint);
            if (car->nitro > CAR_MAX_NITRO) {
                car->nitro = CAR_MAX_NITRO;
            }
            for (i = 0; i < WEAPON_RACK_SLOTS; i++) {
                WeaponRackSlot *slot = &thing->slots[i];
                if (slot->weapon != NULL) {
                    if (slot->ammo < (s16)slot->weapon->info->maxAmmo) {
                        WeaponRackSlotState *b = slot->state;
                        if (b->reloads != 0) {
                            slot->stateTime = *b->reloadTime;
                            slot->mode = 2;
                        } else {
                            slot->stateTime = b->times[1];
                        }
                        slot->refilled = 1;
                    }
                    slot->ammo += (s16)r29;
                    if (slot->ammo > (s16)slot->weapon->info->maxAmmo) {
                        slot->ammo = (s16)slot->weapon->info->maxAmmo;
                    }
                }
            }
            thing->current = r31;
            thing->slots[r31].highlight = 1.0f;
        }
        Item_Release(item);
        if (item->owner != NULL) {
            item->owner->respawnTimer = item->owner->linked;
        }
        ret = 1;
        break;
    }
    }
    return ret;
}

/* Returns 1 if the car's config lies in the address range [rangeStart, rangeEnd) (memory being freed), else 0. */
s32 CarA_Invalidate(void *car, u32 rangeStart, u32 rangeEnd) {
    u32 value = (u32)((PlayerCar *)car)->config;
    if (value >= rangeStart && value < rangeEnd) {
        return 1;
    }
    return 0;
}
