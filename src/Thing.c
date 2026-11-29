/* Things: the default behaviour every object in the world shares (collision, slaves, grid,
   item pickup), and the volume, airbox and teleporter triggers things set off. */

#include "common.h"
#include "physical_object.h"
#include "world.h"
#include "item.h"
#include "collision.h"

u32 RandomNumberGenerator_GetRandomInteger(s32, u32);
typedef struct { s32 *name; s32 id; s32 handle; } IfacePackEntry;
s32 Thing_Init();
f32 MagnitudeVector();
typedef struct { f32 x, y, z, w; } TSRVec4;
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
extern u8 g_destructibleVTable[];
extern u8 g_moverVTable[];
extern u8 g_physicalObjectVTable[];
extern u8 g_droneVTable[];
void SubMatrixToQuaternion(void *, void *);
s32 CarA_ProcessItemPickup();
s8 Player_IsHuman(void *);
typedef struct ThingParams {
    u32 pos[4];
    u32 rotation[4];
    u32 vel[4];
    u32 zero[4];
    u32 id;
    s32 flags;
    f32 extraA;
    f32 extraB;
} ThingParams;
extern u8 g_zeroVector[];
void Thing_CollideWithForceBoxes(void *);
typedef struct Vec4Copy {
    u32 a;
    u32 b;
    u32 c;
    u32 d;
} __attribute__((aligned(16))) Vec4Copy;
s32 RandomAdd_s32(s32, s32);
void PSVECNormalize(f32 *, f32 *);
void Thing_InitAllSlavesNow();
void Thing_ProcessEndEvent();
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract();
void Thing_Release();
void XformVec(void *, void *, void *);
f32 PSVECSquareDistance(f32 *a, f32 *b);
typedef struct TeleportParams {
    s32 pos[4];
    s32 quat[4];
    f32 vec40[3];
    s32 pad4C;
    s32 zero[4];
    u32 type60;
    s32 zero64;
    f32 scaleX;
    f32 scaleY;
} TeleportParams;
void CopyVector(void *, void *);
void MultiplyMatrix(void *, void *, void *);
void Thing_DrawSlaves(void *);
typedef struct Vec4Words4 {
    u32 a, b, c, d;
} Vec4Words4;
extern u8 g_carAVTable[];
s32 Thing_GetSource(void *);
extern u8 g_creatureVTable[];
s8 ThingManagerList_Get(void **listHead, void *thing);
extern u8 g_zeroVector[32];
u32 ThingManagerList_GetByType(void *, s32);
s8 Thing_HasThing(u32, s32);
void WildCardRack_Add();
void Item_Release(void *);
typedef struct Struct64 {
    f64 d[8];
} Struct64;
/* The AI_Car fields a teleport resets. */
typedef struct TeleportAIDriver {
    u8 pad00[0x4A4];
    s32 pathIndex;          /* 0x4A4: AI_PATH_NONE: look the path up again */
    u8 pad4A8[0x18C];
    s32 recoverTimer;       /* 0x634: < 0: recovery cooldown */
} TeleportAIDriver;
#define AI_PATH_NONE 0x20
#define AI_TELEPORT_RECOVER_COOLDOWN (-120)
extern Struct64 g_identity;
extern u8 g_itemVTable[72];
s32 ViewManager_GetViewFormat(void);
u32 Grid_GetObjects(void *, void *, s32, void *, s32);
s8 SegmentVsSphere(f32 *, void *, f32 *, f32);
f32 PSVECSquareMag(f32 *a);
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void *ThingManager_DARYL_CreateThing(s32, void *);
typedef struct Vec2Words {
    s32 w[2];
} Vec2Words;
extern u8 g_destructibleVTable[68];
extern void ThingManagerList_RemoveReleasedThings();
void ThingManagerList_EmancipateSlaves();
void ThingManagerList_ReleaseAll();
void Thing_MoveSlaves(void *);
void Grid_FreeObject(void *);
s32 Thing_AddToGrid(void *, void *);
s32 RayHitsTerrain_Aux3();
s32 OBoxHitsTerrain(s32 box, void *dirArg, f32 *time, s32 hitInfo);
f32 RayBoxTest(f32 *origin, f32 *dir, f32 *bounds, f32 *outHit, f32 maxT);
f32 OBoxHitsOBox(void *boxA, void *thingA, void *boxB, void *thingB, void *hitOut, f32 tMax);
s32 Creature_ProcessItemPickup(void *creature, void *item);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void Grid_MoveObject(s32 handle, f32 *boundsMin, f32 *boundsMax);
void Player_DetachThingDeath(void *playerArg);

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

typedef struct ThingInitState {
    f32 velocity[3];            /* 0x00: the PhysicalObject layout */
    u8 pad_0C[4];
    Struct64 matrix;            /* 0x10: orientation rows and position */
    f32 quaternion[3];          /* 0x50 */
    f32 quaternionW;            /* 0x5C */
    f32 separationVelocity[3];  /* 0x60 */
    u8 pad_6C[4];
    f32 radius;                 /* 0x70 */
    u32 flags;                  /* 0x74 */
    u8 pad_78[8];
    u16 shapeType;              /* 0x80 */
    u8 slaveFlag;               /* 0x82 */
    u8 slaveGroup;              /* 0x83 */
    u32 gridObject;             /* 0x84 */
    u32 slaves;                 /* 0x88 */
    u8 pad_8C[8];
    u32 player;                 /* 0x94 */
} ThingInitState;

/* Resets a thing to its default state: zeroed vectors, scale 1, identity matrix, no links. */
s32 Thing_Init(void *thingArg, s32 params) {
    ThingInitState *thing = (ThingInitState *)thingArg;

    thing->velocity[2] = 0.0f;
    thing->velocity[1] = 0.0f;
    thing->velocity[0] = 0.0f;
    thing->separationVelocity[2] = 0.0f;
    thing->separationVelocity[1] = 0.0f;
    thing->separationVelocity[0] = 0.0f;
    thing->radius = 0.0f;
    thing->quaternionW = 1.0f;
    thing->quaternion[0] = 0.0f;
    thing->quaternion[1] = 0.0f;
    thing->quaternion[2] = 0.0f;
    thing->flags = 0;
    thing->shapeType = 0;
    thing->matrix = g_identity;
    thing->player = 0;
    thing->slaveFlag = 0xFF;
    thing->slaveGroup = 0xFF;
    thing->slaves = 0;
    thing->gridObject = 0;
    return 1;
}

/* Marks a thing as released, frees its grid object, releases its slaves and detaches it from its player. */
void Thing_Release(self)
    PhysicalObject *self;
{
    Player *owner;
    self->flags |= THING_FLAG_RELEASED;
    self->flags |= 0x2;
    self->flags |= THING_FLAG_DISABLED;
    if (self->gridObject != 0) {
        Grid_FreeObject((void *)self->gridObject);
    }
    self->gridObject = 0;
    ThingManagerList_EmancipateSlaves(self->orientation, &self->slaves);
    ThingManagerList_ReleaseAll(&self->slaves);
    ThingManagerList_RemoveReleasedThings(&self->slaves);
    owner = self->player;
    if (owner != NULL && owner->car == (PlayerCar *)self) {
        Player_DetachThingDeath(owner);
    }
}

/* Returns the index of the thing's collision shape (an OBox or OConvexHull). */
s32 Thing_GetLocalCollision(PhysicalObject *thing) {
    void *vt;
    PhysicsInfo *physics;

    /* A car's physics description comes from its config, other bodies' from their model. */
    vt = thing->vtable;
    if (vt == g_carAVTable) {
        physics = (PhysicsInfo *)((PlayerCar *)thing)->config->stats;
    } else if (vt == g_destructibleVTable || vt == g_moverVTable || vt == g_physicalObjectVTable) {
        physics = thing->model->physics;
    } else if (vt == g_itemVTable) {
        physics = NULL;
    } else if (vt == g_droneVTable) {
        physics = thing->model->physics;
    } else {
        physics = NULL;
    }
    switch (physics->shape) {
    case PHYSICS_SHAPE_BOX:
        return (s32)physics->box;
    case PHYSICS_SHAPE_HULL:
        return (s32)physics->hull;
    case PHYSICS_SHAPE_SPHERES:
        return (s32)physics->box;
    default:
        return 0;
    }
}

/* Default pre-move hook: always allows the move (returns TRUE). */
s32 Thing_PreMove(void) {
    return 1;
}

/* Default move hook: does nothing and reports success (returns TRUE). */
s32 Thing_Move(void) {
    return 1;
}

/* Draws a thing; nothing is drawn in this build (no-op). */
void Thing_Draw(void) {

}

/* Thing_GetLocalCollision as a pointer: the box (min, max) or the sphere list (count, spheres). */
static inline u8 *Thing_GetLocalCollisionBox(PhysicalObject *thing) {
    void *vt;
    PhysicsInfo *physics;

    vt = thing->vtable;
    if (vt == g_carAVTable) {
        physics = (PhysicsInfo *)((PlayerCar *)thing)->config->stats;
    } else if (vt == g_destructibleVTable || vt == g_moverVTable || vt == g_physicalObjectVTable) {
        physics = thing->model->physics;
    } else if (vt == g_itemVTable) {
        physics = NULL;
    } else if (vt == g_droneVTable) {
        physics = thing->model->physics;
    } else {
        physics = NULL;
    }
    switch (physics->shape) {
    case PHYSICS_SHAPE_BOX:
        return (u8 *)physics->box;
    case PHYSICS_SHAPE_HULL:
        return (u8 *)physics->hull;
    case PHYSICS_SHAPE_SPHERES:
        return (u8 *)physics->box;
    default:
        return NULL;
    }
}

void InverseXformVec(void *, void *, void *);
/* Swept collision test between two things (sphere/box/mesh types, switched on their shapeType).
   *tMax is the current nearest hit time; on a closer hit it is lowered, the hit data is written to hitOut and 1 is returned. */
int Thing_TestThingCollision(PhysicalObject *self, PhysicalObject *other, f32 *tMax, RayHitOutput *hitOut)
{
    typedef f32 (*ThingCollideWithRayFn)(PhysicalObject *, f32 *, PhysicalObject *, RayHitOutput *, f32);
    typedef u8 *(*ThingGetOrientedCollisionFn)(PhysicalObject *);
    typedef struct { f64 d[6]; } Box48;
    typedef struct { f32 x, y, z, w; } V4;
    typedef struct { V4 pos; V4 normal; f32 unk20[12]; } HitResult;
    typedef struct { V4 pos; f32 radius; f32 pad[3]; } Sphere;
    typedef struct { u32 count; Sphere *spheres; } SphereList; /* PHYSICS_SHAPE_SPHERES data */
    f32 rayScratchSelf[20] __attribute__((aligned(16)));
    HitResult hitSelf;
    f32 rayScratchOther[20];
    HitResult hitOther;
    f32 expandedBoxSelf[12];
    f32 expandedBoxOther[12];
    f32 localDirSelf[4];
    f32 relPosSelf[4];
    f32 worldSphereSelf[4];
    f32 localSphereSelf[4];
    V4 hitPointSelf;
    V4 hitNormalSelf;
    f32 localDirOther[4];
    f32 relPosOther[4];
    f32 worldSphereOther[4];
    f32 localSphereOther[4];
    V4 hitPointOther;
    V4 hitNormalOther;
    f32 segmentEnd[4];
    f32 bestT;
    u8 *boxSelf;
    u8 *boxOther;
    u8 *otherCol;
    u8 *selfCol;
    f32 radius;

    bestT = *tMax;
    switch (self->shapeType) {
    case THING_SHAPE_RAY:
        bestT = ((ThingCollideWithRayFn)other->vtable[THING_VT_COLLIDE_WITH_RAY])(other, self->position, self, hitOut, *tMax);
        break;
    case THING_SHAPE_BOX:
        switch (other->shapeType) {
        case THING_SHAPE_RAY:
            bestT = ((ThingCollideWithRayFn)self->vtable[THING_VT_COLLIDE_WITH_RAY])(self, other->position, other, hitOut, *tMax);
            break;
        case THING_SHAPE_BOX: {
            f32 dx, dy, dz, s;
            boxSelf = ((ThingGetOrientedCollisionFn)self->vtable[THING_VT_GET_ORIENTED_COLLISION])(self);
            boxOther = ((ThingGetOrientedCollisionFn)other->vtable[THING_VT_GET_ORIENTED_COLLISION])(other);
            dx = self->velocity[0] - other->velocity[0];
            dy = self->velocity[1] - other->velocity[1];
            dz = self->velocity[2] - other->velocity[2];
            s = *tMax;
            segmentEnd[0] = s * dx + self->position[0];
            segmentEnd[1] = s * dy + self->position[1];
            segmentEnd[2] = s * dz + self->position[2];
            if (SegmentVsSphere(other->position, self->position, segmentEnd, self->radius + other->radius) == 0) {
                return 0;
            }
            bestT = OBoxHitsOBox(boxSelf, self, boxOther, other, hitOut, *tMax);
            break;
        }
        case THING_SHAPE_SPHERES: {
            u32 i;
            selfCol = Thing_GetLocalCollisionBox(self);
            otherCol = Thing_GetLocalCollisionBox(other);
            PSVECSubtract(other->velocity, self->velocity, relPosSelf);
            InverseXformVecOrientation(self->orientation, relPosSelf, localDirSelf);
            for (i = 0; i < ((SphereList *)otherCol)->count; i++) {
                f32 t;
                *(Box48 *)expandedBoxSelf = *(Box48 *)selfCol;
                radius = ((SphereList *)otherCol)->spheres[i].radius;
                expandedBoxSelf[4] += radius;
                expandedBoxSelf[5] += radius;
                expandedBoxSelf[6] += radius;
                expandedBoxSelf[0] -= radius;
                expandedBoxSelf[1] -= radius;
                expandedBoxSelf[2] -= radius;
                XformVec(other->orientation, &((SphereList *)otherCol)->spheres[i], worldSphereSelf);
                InverseXformVec(self->orientation, worldSphereSelf, localSphereSelf);
                t = RayBoxTest(localSphereSelf, localDirSelf, expandedBoxSelf, rayScratchSelf, *tMax);
                if (t < bestT && t > 0.0f) {
                    if (hitOut != NULL) {
                        f32 mag;
                        hitPointSelf.x = t * localDirSelf[0] + localSphereSelf[0];
                        hitPointSelf.y = t * localDirSelf[1] + localSphereSelf[1];
                        hitPointSelf.z = t * localDirSelf[2] + localSphereSelf[2];
                        hitSelf.pos = hitPointSelf;
                        if (hitSelf.pos.x < ((f32 *)selfCol)[0]) hitSelf.pos.x = ((f32 *)selfCol)[0];
                        if (hitSelf.pos.y < ((f32 *)selfCol)[1]) hitSelf.pos.y = ((f32 *)selfCol)[1];
                        if (hitSelf.pos.z < ((f32 *)selfCol)[2]) hitSelf.pos.z = ((f32 *)selfCol)[2];
                        if (hitSelf.pos.w < ((f32 *)selfCol)[3]) hitSelf.pos.w = ((f32 *)selfCol)[3];
                        if (hitSelf.pos.x > ((f32 *)selfCol)[4]) hitSelf.pos.x = ((f32 *)selfCol)[4];
                        if (hitSelf.pos.y > ((f32 *)selfCol)[5]) hitSelf.pos.y = ((f32 *)selfCol)[5];
                        if (hitSelf.pos.z > ((f32 *)selfCol)[6]) hitSelf.pos.z = ((f32 *)selfCol)[6];
                        if (hitSelf.pos.w > ((f32 *)selfCol)[7]) hitSelf.pos.w = ((f32 *)selfCol)[7];
                        PSVECSubtract(&hitSelf.pos, &hitPointSelf, &hitNormalSelf);
                        hitSelf.normal = hitNormalSelf;
                        mag = PSVECSquareMag(&hitSelf.normal.x);
                        if (mag) {
                            PSVECNormalize(&hitSelf.normal.x, &hitSelf.normal.x);
                        }
                        XformVec(self->orientation, &hitSelf.pos, hitOut);
                        XformVecOrientation(self->orientation, &hitSelf.normal, hitOut->normal);
                    }
                    bestT = t;
                }
            }
        }
        case THING_SHAPE_SPHERE:
            bestT = bestT;
            break;
        }
        break;
    case THING_SHAPE_SPHERES:
        switch (other->shapeType) {
        case THING_SHAPE_RAY:
            bestT = ((ThingCollideWithRayFn)other->vtable[THING_VT_COLLIDE_WITH_RAY])(self, self->position, self, hitOut, *tMax);
            break;
        case THING_SHAPE_BOX: {
            u32 i;
            otherCol = Thing_GetLocalCollisionBox(other);
            selfCol = Thing_GetLocalCollisionBox(self);
            PSVECSubtract(self->velocity, other->velocity, relPosOther);
            InverseXformVecOrientation(other->orientation, relPosOther, localDirOther);
            for (i = 0; i < ((SphereList *)selfCol)->count; i++) {
                f32 t;
                *(Box48 *)expandedBoxOther = *(Box48 *)otherCol;
                radius = ((SphereList *)selfCol)->spheres[i].radius;
                expandedBoxOther[4] += radius;
                expandedBoxOther[5] += radius;
                expandedBoxOther[6] += radius;
                expandedBoxOther[0] -= radius;
                expandedBoxOther[1] -= radius;
                expandedBoxOther[2] -= radius;
                XformVec(self->orientation, &((SphereList *)selfCol)->spheres[i], worldSphereOther);
                InverseXformVec(other->orientation, worldSphereOther, localSphereOther);
                t = RayBoxTest(localSphereOther, localDirOther, expandedBoxOther, rayScratchOther, *tMax);
                if (t < bestT) {
                    if (hitOut != NULL) {
                        f32 mag;
                        hitPointOther.x = t * localDirOther[0] + localSphereOther[0];
                        hitPointOther.y = t * localDirOther[1] + localSphereOther[1];
                        hitPointOther.z = t * localDirOther[2] + localSphereOther[2];
                        hitOther.pos = hitPointOther;
                        if (hitOther.pos.x < ((f32 *)otherCol)[0]) hitOther.pos.x = ((f32 *)otherCol)[0];
                        if (hitOther.pos.y < ((f32 *)otherCol)[1]) hitOther.pos.y = ((f32 *)otherCol)[1];
                        if (hitOther.pos.z < ((f32 *)otherCol)[2]) hitOther.pos.z = ((f32 *)otherCol)[2];
                        if (hitOther.pos.w < ((f32 *)otherCol)[3]) hitOther.pos.w = ((f32 *)otherCol)[3];
                        if (hitOther.pos.x > ((f32 *)otherCol)[4]) hitOther.pos.x = ((f32 *)otherCol)[4];
                        if (hitOther.pos.y > ((f32 *)otherCol)[5]) hitOther.pos.y = ((f32 *)otherCol)[5];
                        if (hitOther.pos.z > ((f32 *)otherCol)[6]) hitOther.pos.z = ((f32 *)otherCol)[6];
                        if (hitOther.pos.w > ((f32 *)otherCol)[7]) hitOther.pos.w = ((f32 *)otherCol)[7];
                        PSVECSubtract(&hitOther.pos, &hitPointOther, &hitNormalOther);
                        hitOther.normal = hitNormalOther;
                        mag = PSVECSquareMag(&hitOther.normal.x);
                        if (mag) {
                            PSVECNormalize(&hitOther.normal.x, &hitOther.normal.x);
                        }
                        XformVec(other->orientation, &hitOther.pos, hitOut);
                        XformVecOrientation(other->orientation, &hitOther.normal, hitOut->normal);
                    }
                    bestT = t;
                }
            }
            break;
        }
        case THING_SHAPE_POINT:
            bestT = bestT;
            break;
        case THING_SHAPE_SPHERE:
            bestT = bestT;
            break;
        case THING_SHAPE_HULL:
            bestT = bestT;
            break;
        case THING_SHAPE_5:
            bestT = bestT;
            break;
        case THING_SHAPE_SPHERES:
            bestT = bestT;
            break;
        }
        break;
    case THING_SHAPE_SPHERE:
        bestT = bestT;
        break;
    }
    if (bestT < *tMax) {
        *tMax = bestT;
        return 1;
    }
    return 0;
}
/* Returns the global default mass of a Thing. */
f32 Thing_GetMass(void) {
    return 1.0f;
}

/* Stub: the original build left this empty (does nothing). */
void Thing_DynamicCollideImpact(void) {

}

/* Intentionally empty: stub, no rotation is applied. */
void Thing_DynamicRotation(void) {
}

/* Returns the source value of the thing's player record, or 0 if it has none. */
s32 Thing_GetSource(void *thingPtr) {
    ThingPlayer *player;

    player = ((ThingWithPlayer *)thingPtr)->player;
    if (player != NULL) {
        return player->source;
    }
    return 0;
}

/* A creature's own list of attached things. */
typedef struct CreatureSlaveList {
    u8 pad_00[0xE0];
    void *slaves; /* 0xE0 */
} CreatureSlaveList;

/* Returns nonzero if `other` is in one of this thing's attached-thing lists: the car's or creature's own list (chosen by vtable) first, then the generic slave list. */
s8 Thing_HasThing(u32 thing, s32 other) {
    PhysicalObject *self = (PhysicalObject *)thing;
    s8 res;
    void *vt = self->vtable;

    if (vt == g_carAVTable) {
        res = ThingManagerList_Get((void **)((PlayerCar *)self)->slaves, (void *)other);
        if (res == 0) {
            goto rest;
        }
        return res;
    }
    if (vt == g_creatureVTable) {
        res = ThingManagerList_Get(&((CreatureSlaveList *)self)->slaves, (void *)other);
        if (res == 0) {
            goto rest;
        }
        return res;
    }
rest:
    return ThingManagerList_Get((void **)&self->slaves, (void *)other);
}

/* Fills the camera info for a thing: picks a camera point from the world's list for the current
 * view format (indexed by `index` modulo count), or, with no points, looks along the thing's orientation. */
void Thing_GetCameraOrientationInfo(PhysicalObject *thing, u32 index, CarCameraInfo *info) {
    u32 count;
    WorldInfo *world;
    CameraPointList *list;

    world = g_worldData[0]->info;
    list = &world->cameraPoints[0];
    info->numPoints = world->cameraPoints[0].count;
    switch (ViewManager_GetViewFormat()) {
    case 2:
        list = &g_worldData[0]->info->cameraPoints[1];
        break;
    default:
        break;
    }
    count = list->count;
    if (!count) {
        info->flags = 0;
        info->pointAddr = 0;
        *(Struct64 *)info->transform = *(Struct64 *)thing->orientation;
    } else {
        info->pointAddr = list->points + (index % count) * 12;
        info->weight = 1.0f;
        info->lookDir[0] = 0.0f;
        info->lookDir[1] = 1.0f;
        info->lookDir[2] = 0.0f;
    }
    info->fov = 90.0f;
    *(Vec4Words *)info->relativePos = *(Vec4Words *)thing->position;
    info->unk08 = 5.0f;
    info->unk0C = 5.0f;
    info->unk10 = 90.0f;
    *(Struct64 *)info->transform = *(Struct64 *)thing->orientation;
}

typedef struct TriggerVolume {
    u8 pad_00[4];
    u32 type; /* 0x04: 1 = airbox */
} TriggerVolume;
typedef struct TriggerThingRef {
    u8 pad_00[0x10];
    struct PhysicalObject *physicalObject; /* 0x10 */
} TriggerThingRef;
s8 IsPointWithinVolume(s32 point, u8 *volumePtr, f32 *outDistSq);
/* Returns 1 if any thing in the list stands inside one of the airbox volumes. The list is: volume count, the volume
   pointers, thing count, then the thing pointers. */
s32 TriggerAirboxEntered(u32 *list) {
    f32 pos[2];
    TriggerVolume *volume;
    u32 i;
    u32 volumeCount = list[0];
    u32 j;
    struct PhysicalObject *obj;

    for (i = 0; i < volumeCount; i++) {
        volume = (TriggerVolume *)list[i + 1];
        if (volume->type == 1) {
            for (j = 0; j < list[volumeCount + 1]; j++) {
                obj = ((ScriptThing *)list[2 + volumeCount + j])->physicalObject;
                if (obj != NULL && IsPointWithinVolume((s32)obj->position, (u8 *)volume, pos)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* Returns 1 if any creature in the trigger's thing list is inside one of the listed volumes (volume kind 1). */
s32 TriggerCreatureVolumeEntered(u32 *list) {
    f32 pos[2];
    TriggerVolume *vol;
    u32 i;
    u32 volumeCount = list[0];
    u32 j;
    PhysicalObject *obj;

    for (i = 0; i < volumeCount; i++) {
        vol = (TriggerVolume *)list[i + 1];
        if (vol->type == 1) {
            for (j = 0; j < list[volumeCount + 1]; j++) {
                obj = ((CreatureModeTarget *)list[2 + volumeCount + j])->creature;
                if (obj != NULL && IsPointWithinVolume((s32)obj->position, (u8 *)vol, pos)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* Item object: may point (0x94) at a holder whose 0x2C is the object that actually carries the position (0x40). */
typedef struct TriggerItemObject {
    u8 pad_00[0x94];
    struct TriggerItemHolder *holder; /* 0x94 */
} TriggerItemObject;
typedef struct TriggerItemHolder {
    u8 pad_00[0x2C];
    char *carrier; /* 0x2C */
} TriggerItemHolder;
typedef struct TriggerItemRef {
    u8 pad_00[0x24];
    char *object; /* 0x24 */
} TriggerItemRef;

/* Returns 1 if any item in the list stands inside one of the listed volumes (volume kind 1). The list layout is the
   same as TriggerAirboxEntered's: [volumeCount, volumes..., itemCount, items...]. */
int TriggerItemVolumeEntered(unsigned int *list)
{
    float hitPos[2];
    TriggerVolume *volume;
    unsigned int volumeIdx;
    unsigned int volumeCount = list[0];
    unsigned int itemIdx;
    TriggerItemHolder *holder;
    char *item;

    for (volumeIdx = 0; volumeIdx < volumeCount; volumeIdx++) {
        volume = (TriggerVolume *)list[volumeIdx + 1];
        for (itemIdx = 0; itemIdx < list[volumeCount + 1]; itemIdx++) {
            item = ((TriggerItemRef *)list[2 + volumeCount + itemIdx])->object;
            if (item != 0) {
                holder = ((TriggerItemObject *)item)->holder;
                if (holder != 0 && holder->carrier != 0)
                    item = holder->carrier;
                if (volume->type == 1 && IsPointWithinVolume((long)((PhysicalObject *)item)->position, (unsigned char *)volume, hitPos))
                    return 1;
            }
        }
    }
    return 0;
}

/* Returns 1 if any thing in the list stands inside one of the movable volumes. The list layout is the same as
   TriggerAirboxEntered's: volume count, the volume pointers, thing count, then the thing pointers. */
s32 TriggerMovableVolumeEntered(u32 *list) {
    f32 pos[2];
    TriggerVolume *volume;
    u32 i;
    u32 volumeCount = list[0];
    u32 j;
    struct PhysicalObject *obj;

    for (i = 0; i < volumeCount; i++) {
        volume = (TriggerVolume *)list[i + 1];
        for (j = 0; j < list[volumeCount + 1]; j++) {
            obj = ((TriggerThingRef *)list[2 + volumeCount + j])->physicalObject;
            if (obj != NULL && volume->type == 1 && IsPointWithinVolume((s32)obj->position, (u8 *)volume, pos)) {
                return 1;
            }
        }
    }
    return 0;
}

/* Returns 1 when any object in the list is within the airbox's distance limit and inside one of its volumes, else 0.
   list layout: [0] volume count, [1..n] volumes, [n+1] object count, [n+2..] script things. */
s32 TriggerAirboxStopIn(u32 *list) {
    f32 sp8;
    PhysicalObject *obj;
    u32 *vol;
    u32 i;
    u32 volumeCount;
    u32 j;
    f32 lim = 5.0e1f;

    volumeCount = list[0];
    for (i = 0; i < volumeCount; i++) {
        vol = (u32 *)list[i + 1];
        for (j = 0; j < list[volumeCount + 1]; j++) {
            obj = ((ScriptThing *)list[volumeCount + 2 + j])->physicalObject;
            if (vol[1] == 1 && PSVECSquareMag(obj->velocity) < lim && IsPointWithinVolume((s32)obj->position, (u8 *)vol, &sp8)) {
                return 1;
            }
        }
    }
    return 0;
}

/* Returns 0 if the car is still inside any active airbox volume of the trigger list, 1 once it has exited them all. */
s32 TriggerAirboxExited(u32 *airboxes) {
    f32 hitPoint;
    u32 *volume;
    u32 i;
    u32 count;
    u32 j;
    count = airboxes[0];
    for (i = 0; i < count; i++) {
        volume = (u32 *)airboxes[i + 1];
        for (j = 0; j < airboxes[count + 1]; j++) {
            PhysicalObject *o = ((ScriptThing *)airboxes[count + 2 + j])->physicalObject;
            if (volume[1] == 1 && IsPointWithinVolume((s32)o->position, (u8 *)volume, &hitPoint)) {
                return 0;
            }
        }
    }
    return 1;
}

/* Action: sets each listed airbox's enabled flag. Mode 0 = off, 1 = on, 2 = toggle. */
s32 ActionAirboxChangeMode(void *action) {
    u32 *args = action;
    s32 mode = args[0];
    u32 boxCount = args[1];
    s32 i;
    for (i = 0; i < boxCount; i++) {
        u32 *airbox = (u32 *)args[i + 2];
        switch (mode) {
        case 0:
            airbox[1] = 0;
            break;
        case 2:
            if (airbox[1] == 1) {
                airbox[1] = 0;
            } else {
                airbox[1] = 1;
            }
            break;
        case 1:
        default:
            airbox[1] = 1;
            break;
        }
    }
    return 1;
}

/* ForceBoxForce.mode: how a force box changes the velocity of a thing inside it. */
enum ForceBoxMode {
    FORCE_BOX_ALONG_VELOCITY = 0, /* push along the thing's own direction of travel */
    FORCE_BOX_ADD = 1,            /* add the box's vector */
    FORCE_BOX_ALIGNED = 2         /* add the box's vector, scaled by how well the directions line up */
};

/* The push of a force box. */
typedef struct ForceBoxForce {
    f32 vector[4];  /* 0x00 */
    s8 onEntryOnly; /* 0x10: push once when the thing enters, not every frame */
    s8 groundOnly;  /* 0x11: cars in the air are not pushed */
    u16 mode;       /* 0x12: enum ForceBoxMode */
} ForceBoxForce;

typedef struct ForceBox {
    u8 pad_00[0x2C];
    ForceBoxForce *force; /* 0x2C */
} ForceBox;

ForceBox *IsPointWithinForceBox(f32 *point);
/* Pushes a thing out of / along the force box it is inside (mode 0: along its own direction, 1: by the box's vector, 2: by the box's vector scaled by the alignment of the two directions), and updates its THING_FLAG_IN_FORCE_BOX flag. */
void Thing_CollideWithForceBoxes(void *self) {
    u32 wasInBox;
    PhysicalObject *thing = self;
    ForceBox *box;
    ForceBoxForce *force;
    Vec4Copy dirA;
    Vec4Copy dirB;
    Vec4Copy dirC;
    Vec4Copy dirD;
    Vec4Copy dirE;
    Vec4Copy dirF;
    f32 scale;
    f32 sqMag;

    wasInBox = thing->flags & THING_FLAG_IN_FORCE_BOX;
    box = IsPointWithinForceBox(thing->position);
    thing->flags &= ~THING_FLAG_IN_FORCE_BOX;
    if (box != NULL) {
        force = box->force;
        if (force->groundOnly == 0 || (void *)thing->vtable != g_carAVTable || ((PlayerCar *)thing)->airTime == 0) {
            if (force->onEntryOnly != 0) {
                if (wasInBox == 0) {
                    switch (force->mode) {
                    case FORCE_BOX_ALONG_VELOCITY:
                        ((Vec2Words *)&dirA)[0] = ((Vec2Words *)thing->velocity)[0];
                        ((Vec2Words *)&dirA)[1] = ((Vec2Words *)thing->velocity)[1];
                        scale = MagnitudeVector(force->vector);
                        sqMag = PSVECSquareMag((f32 *)&dirA);
                        if (sqMag) {
                            PSVECNormalize((f32 *)&dirA, (f32 *)&dirA);
                        }
                        thing->velocity[0] = ((f32 *)&dirA)[0] * scale + thing->velocity[0];
                        thing->velocity[1] = ((f32 *)&dirA)[1] * scale + thing->velocity[1];
                        thing->velocity[2] = ((f32 *)&dirA)[2] * scale + thing->velocity[2];
                        break;
                    case FORCE_BOX_ADD:
                        thing->velocity[0] = thing->velocity[0] + force->vector[0];
                        thing->velocity[1] = thing->velocity[1] + force->vector[1];
                        thing->velocity[2] = thing->velocity[2] + force->vector[2];
                        break;
                    case FORCE_BOX_ALIGNED:
                        ((Vec2Words *)&dirB)[0] = ((Vec2Words *)thing->velocity)[0];
                        ((Vec2Words *)&dirB)[1] = ((Vec2Words *)thing->velocity)[1];
                        ((Vec2Words *)&dirC)[0] = ((Vec2Words *)force->vector)[0];
                        ((Vec2Words *)&dirC)[1] = ((Vec2Words *)force->vector)[1];
                        sqMag = PSVECSquareMag((f32 *)&dirB);
                        if (sqMag) {
                            PSVECNormalize((f32 *)&dirB, (f32 *)&dirB);
                        }
                        sqMag = PSVECSquareMag((f32 *)&dirC);
                        if (sqMag) {
                            PSVECNormalize((f32 *)&dirC, (f32 *)&dirC);
                        }
                        scale = PSVECDotProduct((f32 *)&dirB, (f32 *)&dirC);
                        if (scale > 0.0f) {
                            thing->velocity[0] = force->vector[0] * scale + thing->velocity[0];
                            thing->velocity[1] = force->vector[1] * scale + thing->velocity[1];
                            thing->velocity[2] = force->vector[2] * scale + thing->velocity[2];
                        }
                        break;
                    }
                }
                thing->flags |= THING_FLAG_IN_FORCE_BOX;
                return;
            }
            switch (force->mode) {
            case FORCE_BOX_ALONG_VELOCITY:
                ((Vec2Words *)&dirD)[0] = ((Vec2Words *)thing->velocity)[0];
                        ((Vec2Words *)&dirD)[1] = ((Vec2Words *)thing->velocity)[1];
                thing->velocity[0] = thing->velocity[0] + ((f32 *)&dirD)[0];
                thing->velocity[1] = thing->velocity[1] + ((f32 *)&dirD)[1];
                thing->velocity[2] = thing->velocity[2] + ((f32 *)&dirD)[2];
                return;
            case FORCE_BOX_ADD:
                thing->velocity[0] = thing->velocity[0] + force->vector[0];
                thing->velocity[1] = thing->velocity[1] + force->vector[1];
                thing->velocity[2] = thing->velocity[2] + force->vector[2];
                return;
            case FORCE_BOX_ALIGNED:
                ((Vec2Words *)&dirE)[0] = ((Vec2Words *)thing->velocity)[0];
                        ((Vec2Words *)&dirE)[1] = ((Vec2Words *)thing->velocity)[1];
                ((Vec2Words *)&dirF)[0] = ((Vec2Words *)force->vector)[0];
                        ((Vec2Words *)&dirF)[1] = ((Vec2Words *)force->vector)[1];
                sqMag = PSVECSquareMag((f32 *)&dirE);
                if (sqMag) {
                    PSVECNormalize((f32 *)&dirE, (f32 *)&dirE);
                }
                sqMag = PSVECSquareMag((f32 *)&dirF);
                if (sqMag) {
                    PSVECNormalize((f32 *)&dirF, (f32 *)&dirF);
                }
                scale = PSVECDotProduct((f32 *)&dirE, (f32 *)&dirF);
                if (scale > 0.0f) {
                    thing->velocity[0] = force->vector[0] * scale + thing->velocity[0];
                    thing->velocity[1] = force->vector[1] * scale + thing->velocity[1];
                    thing->velocity[2] = force->vector[2] * scale + thing->velocity[2];
                }
                break;
            }
        }
    }
}

extern IfacePackEntry g_worldDataTest;
extern u8 *g_wdT2[];
#pragma push
/* Checks a thing against every teleporter in the world; on entry moves it to a random destination teleporter (transforming orientation, applying damage, spawning effects). Returns 1 if a teleporter was hit. */
s32 Thing_CollideWithTeleporters(PlayerCar *thing) {
    Teleporter *tp;
    Teleporter *dst;
    World **world;
    u8 hit;
    u32 wasTeleported;
    s32 off;
    u32 idx;
    TeleportParams dstFx;
    TeleportParams srcFx;
    Struct64 mat80 __attribute__((aligned(16)));
    Struct64 mat40 __attribute__((aligned(16)));
    Vec4Words vec30 __attribute__((aligned(16)));
    f32 vo[3] __attribute__((aligned(16)));
    f32 vi[3] __attribute__((aligned(16)));
    u32 flags;
    s32 dmg;
    u32 type;
    u32 dest;
    u32 r;

    flags = thing->flags;
    thing->flags = flags & ~THING_FLAG_TELEPORTED;
    wasTeleported = (flags >> 11) & 1;
    world = g_worldData;
    if (*world == NULL) {
        return 0;
    }
    idx = 0;
    off = 0;
    for (; idx < (*world)->numTeleporters; off += sizeof(Teleporter), idx++) {
        tp = (Teleporter *)((u8 *)(*world)->teleporters + off);
        if (tp->destCount != 0) {
            if (tp->flags & TELEPORTER_BELOW) {
                hit = thing->position[1] < tp->pos[1] || MagnitudeVector(thing->position) > 1.0e4f;
            } else {
                hit = tp->radius * tp->radius > PSVECSquareDistance(tp->pos, thing->position);
            }
            if (hit != 0) {
                if (wasTeleported == 0) {
                    mat80 = *(Struct64 *)tp;
                    mat40 = *(Struct64 *)thing->orientation;
                    vec30 = *(Vec4Words *)thing;
                    vi[0] = -tp->pos[0];
                    vi[1] = -tp->pos[1];
                    vi[2] = -tp->pos[2];
                    r = RandomNumberGenerator_GetRandomInteger(0, tp->destCount);
                    dest = tp->destinations[r];
                    dst = &g_worldData[0]->teleporters[dest];
                    TransposeSubMatrix(&mat80);
                    XformVecOrientation(&mat80, vi, vo);
                    ((f32 *)&mat80)[12] = vo[0];
                    ((f32 *)&mat80)[13] = vo[1];
                    ((f32 *)&mat80)[14] = vo[2];
                    MultiplyMatrix(thing->orientation, &mat80, &mat40);
                    XformVecOrientation(&mat80, thing, &vec30);
                    dmg = tp->damage;
                    if (dmg != 0) {
                        thing->health -= dmg;
                        if (thing->health < 1) {
                            thing->health = 1;
                        }
                    }
                    if (dst->flags & TELEPORTER_KEEP_ORIENTATION) {
                        MultiplyMatrix(&mat40, dst, thing->orientation);
                        SubMatrixToQuaternion(thing->orientation, thing->rotation);
                        XformVecOrientation(dst, &vec30, thing);
                        if (!(dst->flags & TELEPORTER_KEEP_OFFSET)) {
                            thing->position[0] = dst->pos[0];
                            thing->position[1] = dst->pos[1];
                            thing->position[2] = dst->pos[2];
                        }
                    } else {
                        *(Struct64 *)thing->orientation = *(Struct64 *)dst;
                        SubMatrixToQuaternion(thing->orientation, thing->rotation);
                        if (dst->flags & TELEPORTER_KEEP_OFFSET) {
                            XformVec(dst, &((f32 *)&mat40)[12], thing->position);
                        }
                    }
                    if (!(dst->flags & TELEPORTER_KEEP_VELOCITY)) {
                        thing->velocity[0] = 0.0f;
                        thing->velocity[1] = 0.0f;
                        thing->velocity[2] = 0.0f;
                    }
                    type = dst->effectType;
                    if (type != 0) {
                        dstFx.type60 = type;
                        *(Vec4Words *)dstFx.pos = *(Vec4Words *)dst->pos;
                        SubMatrixToQuaternion(dst, dstFx.quat);
                        dstFx.vec40[2] = 0.0f;
                        dstFx.vec40[1] = 0.0f;
                        dstFx.vec40[0] = 0.0f;
                        dstFx.zero64 = 0;
                        dstFx.scaleX = 0.0f;
                        dstFx.scaleY = 0.0f;
                        *(Vec4Words *)dstFx.zero = *(Vec4Words *)g_zeroVector;
                        ThingManager_DARYL_CreateThing(1, &dstFx);
                    }
                    type = tp->effectType;
                    if (type != 0) {
                        srcFx.type60 = type;
                        *(Vec4Words *)srcFx.pos = *(Vec4Words *)tp->pos;
                        SubMatrixToQuaternion(tp, srcFx.quat);
                        srcFx.vec40[2] = 0.0f;
                        srcFx.vec40[1] = 0.0f;
                        srcFx.vec40[0] = 0.0f;
                        srcFx.zero64 = 0;
                        srcFx.scaleX = 0.0f;
                        srcFx.scaleY = 0.0f;
                        *(Vec4Words *)srcFx.zero = *(Vec4Words *)g_zeroVector;
                        ThingManager_DARYL_CreateThing(1, &srcFx);
                    }
                    if (thing->vtable == (void *)g_carAVTable) {
                        thing->nearestNavPoint = -1;
                        if (!Player_IsHuman(thing->player)) {
                            ((TeleportAIDriver *)thing->player)->pathIndex = AI_PATH_NONE;
                            ((TeleportAIDriver *)thing->player)->recoverTimer = AI_TELEPORT_RECOVER_COOLDOWN;
                        }
                    }
                }
                thing->flags |= THING_FLAG_TELEPORTED;
                return 1;
            }
        }
    }
    return 0;
}
typedef struct P2PThing {
    u8 pad_00[0x74];
    u32 flags;                    /* 0x74: THING_FLAG_TELEPORTED */
} P2PThing;

/* Trigger condition. Layout of list: [volumeCount, volume*[volumeCount], thingCount, P2PThing*[thingCount]].
   Returns 1 if any of the things has the activated flag (checked once per volume). */
int TriggerP2PActivated(u32 *list)
{
    u32 volumeCount = list[0];
    u32 i;
    int j;
    int thingCountIdx = volumeCount + 1;
    for (i = 0; i < volumeCount; i++) {
        for (j = 0; j < list[thingCountIdx]; j++) {
            if (((P2PThing *)list[j + thingCountIdx + 1])->flags & THING_FLAG_TELEPORTED)
                return 1;
        }
    }
    return 0;
}

/* Script action: teleports each listed vehicle to its destination marker's transform, optionally spawning an effect thing there, and resets AI state for non-human drivers. */
s32 ActionVehicleTeleport(void *action) {
    void **vehicleSlot;
    s32 *quat;
    f32 localVec[4] __attribute__((aligned(16)));
    TeleportParams params;
    Teleporter *marker;
    u32 i;
    PlayerCar *vehicle;
    void **actionWords;
    Player *driver;
    u32 effectType;
    void **vehicleClass;

    actionWords = action;
    vehicleSlot = actionWords;
    quat = params.quat;
    marker = actionWords[1];
    for (i = 0; i < (u32)actionWords[2]; i++) {
        effectType = marker->effectType;
        vehicle = (PlayerCar *)((ScriptThing *)vehicleSlot[3])->physicalObject;
        if (effectType != 0) {
            params.type60 = effectType;
            *(Vec4Words *)params.pos = *(Vec4Words *)marker->pos;
            SubMatrixToQuaternion(marker, quat);
            params.vec40[2] = 0.0f;
            params.vec40[1] = 0.0f;
            params.vec40[0] = 0.0f;
            params.zero64 = 0;
            params.scaleX = 0.0f;
            params.scaleY = 0.0f;
            *(Vec4Words *)params.zero = *(Vec4Words *)g_zeroVector;
            ThingManager_DARYL_CreateThing(1, &params);
        }
        if (marker->flags & TELEPORTER_KEEP_VELOCITY) {
            InverseXformVecOrientation(vehicle->orientation, vehicle->velocity, localVec);
            XformVecOrientation(marker, localVec, vehicle->velocity);
        } else {
            driver = vehicle->player;
            if (driver != 0 && driver->car != NULL && driver->car == vehicle) {
                driver->combo = 5; /* CarA_ExecuteCombo command */
            }
        }
        *(Struct64 *)vehicle->orientation = *(Struct64 *)marker;
        SubMatrixToQuaternion(vehicle->orientation, vehicle->rotation);
        vehicleClass = vehicle->vtable;
        ((void (*)(void *, void *))vehicleClass[THING_VT_MOVE])(vehicle, vehicleClass);
        vehicle->flags |= THING_FLAG_TELEPORTED;
        vehicle->nearestNavPoint = -1;
        if (!Player_IsHuman(vehicle->player)) {
            ((TeleportAIDriver *)vehicle->player)->pathIndex = AI_PATH_NONE;
            ((TeleportAIDriver *)vehicle->player)->recoverTimer = AI_TELEPORT_RECOVER_COOLDOWN;
        }
        vehicleSlot++;
    }
    return 1;
}

typedef struct InterfaceInfo {
    u8 pad_00[4];
    s32 flags;
    u8 pad_08[8];
    s32 targetId;
    u32 speed;
    s32 extra;
} InterfaceInfo;

typedef struct ThingInterfaceView {
    u8 pad_00[0x78];
    s32 targetId;
} ThingInterfaceView;

/* Fills an interface info block: target id from the thing, scaled speed, cleared flags. */
void Thing_GetInterfaceInfo(u8 *self, u8 *info) {
    InterfaceInfo *out = (InterfaceInfo *)info;
    out->targetId = ((ThingInterfaceView *)self)->targetId;
    out->speed = 0.681818f * MagnitudeVector(self); /* ft/s -> mph */
    out->extra = 0;
    out->flags = 0;
}

/* Copies the owner's player index to every slave in its linked list. */
void Thing_SetSlavePlayers(SlaveListOwner *owner) {
    SlaveThing *slave;
    for (slave = owner->slaves; slave != NULL; slave = slave->next) {
        slave->playerIndex = owner->playerIndex;
    }
}

void QuaternionMult(void *, void *, void *);
/* Draws every visible slave attached to a Thing, temporarily transforming each
   slave's local rotation and position into the master's frame. */
void Thing_DrawSlaves(void *thing) {
    PhysicalObject *self = thing;
    PhysicalObject *slave;
    Vec4Words savedRot __attribute__((aligned(16)));
    Vec4Words savedPos __attribute__((aligned(16)));

    for (slave = self->slaves; slave != NULL; slave = slave->listNext) {
        if (!(slave->flags & (THING_FLAG_RELEASED | THING_FLAG_DISABLED))) {
            savedRot = *(Vec4Words *)slave->quaternion;
            savedPos = *(Vec4Words *)slave->position;
            QuaternionMult(self->quaternion, &savedRot, slave->quaternion);
            XformVec(self->orientation, &savedPos, slave->position);
            ((void (*)(PhysicalObject *))slave->vtable[4])(slave);
            *(Vec4Words *)slave->quaternion = savedRot;
            *(Vec4Words *)slave->position = savedPos;
        }
    }
}

/* Runs the move callback of every slave attached to a Thing, first transforming the slave's local
   rotation/position/velocity into the master's frame, then restoring them afterwards. */
void Thing_MoveSlaves(void *thing) {
    typedef struct { f32 v[4]; } __attribute__((aligned(16))) Vec4A;
    PhysicalObject *self = thing;
    PhysicalObject *slave;
    PhysicalObject *nextSlave;
    Vec4A savedRot;
    Vec4A savedPos;
    Vec4A savedVel;

    slave = self->slaves;
    while (slave != NULL && !(self->flags & THING_FLAG_INACTIVE_MASK)) {
        nextSlave = slave->listNext;
        if (!(slave->flags & THING_FLAG_INACTIVE_MASK)) {
            if (!(slave->flags & THING_FLAG_SLAVE_WORLD_SPACE)) {
                CopyVector(&savedRot, slave->quaternion);
                CopyVector(&savedPos, slave->position);
                CopyVector(&savedVel, slave);
                QuaternionMult(self->quaternion, &savedRot, slave->quaternion);
                XformVec(self->orientation, &savedPos, slave->position);
                *(Vec4Words *)slave = *(Vec4Words *)self;
                ((void (*)(PhysicalObject *))slave->vtable[3])(slave);
                CopyVector(slave->quaternion, &savedRot);
                CopyVector(slave->position, &savedPos);
                CopyVector(slave, &savedVel);
            } else {
                ((void (*)(PhysicalObject *))slave->vtable[3])(slave);
            }
        }
        slave = nextSlave;
    }
    ThingManagerList_RemoveReleasedThings(&self->slaves);
}

void ThingManagerList_InitAllSlavesNow(u8 **list, u32 *tbl, u32 flag);
/* Initializes all slaves in the thing's slave list. */
void Thing_InitAllSlavesNow(void *thing, u32 *table, u32 flag) {
    typedef struct {
        u8 pad0[0x88];
        u8 *slaveList;
    } ThingFields;
    ThingManagerList_InitAllSlavesNow(&((ThingFields *)thing)->slaveList, table, flag);
}

/* Applies a parent transform to the thing's orientation matrix and refreshes its quaternion. */
void Thing_SlaveTransform(void *thingArg, void *parentMatrix) {
    PhysicalObject *thing = thingArg;
    Struct64 prevOrient __attribute__((aligned(16)));
    prevOrient = *(Struct64 *)thing->orientation;
    MultiplyMatrix(&prevOrient, parentMatrix, thing->orientation);
    SubMatrixToQuaternion(thing->orientation, thing->quaternion);
}

/* Transforms a slave thing's position by the parent matrix and
   composes its orientation quaternion with the matrix's rotation. */
void Thing_SlaveTransformQuaternionOnly(void *thing, void *parentMatrix) {
    PhysicalObject *self = thing;
    Vec4Words rotation __attribute__((aligned(16)));
    Vec4Words oldQuat __attribute__((aligned(16)));
    Vec4Words oldPos __attribute__((aligned(16)));

    oldQuat = *(Vec4Words *)self->quaternion;
    oldPos = *(Vec4Words *)self->position;
    XformVec(parentMatrix, &oldPos, self->position);
    SubMatrixToQuaternion(parentMatrix, &rotation);
    QuaternionMult(&rotation, &oldQuat, self->quaternion);
}

/* The surface every Thing reports unless a subclass overrides GetSurfaceScript. */
Surface g_defaultSurfaceScript = {
    0, 0, 0,
    0.0f, 1.0f, 0.0f, 1.0f,
    1.0f,   /* grip */
    0.6f,   /* bounce */
    70.0f,  /* spinEffectRate */
    1.0f,   /* dustRate */
    1.0f, 0.0f,
};

/* Returns the default surface script. */
void *Thing_GetSurfaceScript(void) {
    return &g_defaultSurfaceScript;
}
/* Writes a zero inverse local inertia tensor (3 diagonal entries) into outTensor. */
void Thing_GetInverseLocalInertiaTensor(void *thing, f32 *outTensor) {
    f32 zero = 0.0f;

    outTensor[0] = zero;
    outTensor[1] = zero;
    outTensor[2] = zero;
}

/* Stub: navigation points are not implemented; always returns -1 (none found). */
s32 Thing_GetNearestNavPoint(void) {
    return -1;
}

void Thing_GetDynamicMinMax(void *, f32 *, f32 *, f32);
s32 Grid_AddObject(void *, void *, f32 *, f32 *);
/* Inserts a thing into the spatial grid using its current dynamic bounds and stores the returned grid handle in the thing. */
s32 Thing_AddToGrid(void *thing, void *grid) {
    f32 boundsMax[3] __attribute__((aligned(16)));
    f32 boundsMin[3] __attribute__((aligned(16)));

    Thing_GetDynamicMinMax(thing, boundsMax, boundsMin, 0.0f);
    ((PhysicalObject *)thing)->gridObject = Grid_AddObject(grid, thing, boundsMax, boundsMin);
    return ((PhysicalObject *)thing)->gridObject;
}

/* Computes the axis-aligned bounds (outMin/outMax) of a thing swept along its
 * velocity for dt. Handling depends on its shape type: point, swept point
 * (with radius), or the 8 corners of its box. */
void Thing_GetDynamicMinMax(void *thing, f32 *outMin, f32 *outMax, f32 dt) {
    PhysicalObject *self = thing;
    Vec4Words *entry;
    u32 i;
    void *vt;
    ThingBoundsData *bounds;
    Vec4Words sweptEnd3 __attribute__((aligned(16)));
    Vec4Words sweptEnd __attribute__((aligned(16)));
    Vec4Words point __attribute__((aligned(16)));
    f32 minInit;
    f32 maxInit;

    minInit = 99999.9f;
    maxInit = -99999.9f;
    outMin[0] = outMin[1] = outMin[2] = outMin[3] = minInit;
    outMax[0] = outMax[1] = outMax[2] = outMax[3] = maxInit;
    switch (self->shapeType) {
    case THING_SHAPE_POINT:
        *(Vec4Words *)outMax = *(Vec4Words *)self->position;
        *(Vec4Words *)outMin = *(Vec4Words *)outMax;
        return;
    case THING_SHAPE_RAY:
        CopyVector(&sweptEnd3, self->position);
        CopyVector(outMin, self->position);
        CopyVector(outMax, self->position);
        ((f32 *)&sweptEnd3)[0] = self->velocity[0] * dt + ((f32 *)&sweptEnd3)[0];
        ((f32 *)&sweptEnd3)[1] = self->velocity[1] * dt + ((f32 *)&sweptEnd3)[1];
        ((f32 *)&sweptEnd3)[2] = self->velocity[2] * dt + ((f32 *)&sweptEnd3)[2];
        MinMaxVec(outMin, outMax, (f32 *)&sweptEnd3);
        return;
    case THING_SHAPE_SPHERE:
    case THING_SHAPE_HULL:
    case THING_SHAPE_5:
    case THING_SHAPE_SPHERES:
        CopyVector(&sweptEnd, self->position);
        CopyVector(outMin, self->position);
        CopyVector(outMax, self->position);
        ((f32 *)&sweptEnd)[0] = self->velocity[0] * dt + ((f32 *)&sweptEnd)[0];
        ((f32 *)&sweptEnd)[1] = self->velocity[1] * dt + ((f32 *)&sweptEnd)[1];
        ((f32 *)&sweptEnd)[2] = self->velocity[2] * dt + ((f32 *)&sweptEnd)[2];
        if (((f32 *)&sweptEnd)[0] < outMin[0]) {
            outMin[0] = ((f32 *)&sweptEnd)[0];
        }
        if (((f32 *)&sweptEnd)[1] < outMin[1]) {
            outMin[1] = ((f32 *)&sweptEnd)[1];
        }
        if (((f32 *)&sweptEnd)[2] < outMin[2]) {
            outMin[2] = ((f32 *)&sweptEnd)[2];
        }
        if (((f32 *)&sweptEnd)[0] > outMax[0]) {
            outMax[0] = ((f32 *)&sweptEnd)[0];
        }
        if (((f32 *)&sweptEnd)[1] > outMax[1]) {
            outMax[1] = ((f32 *)&sweptEnd)[1];
        }
        if (((f32 *)&sweptEnd)[2] > outMax[2]) {
            outMax[2] = ((f32 *)&sweptEnd)[2];
        }
        outMin[0] = outMin[0] - self->radius;
        outMin[1] = outMin[1] - self->radius;
        outMin[2] = outMin[2] - self->radius;
        outMax[0] = outMax[0] + self->radius;
        outMax[1] = outMax[1] + self->radius;
        outMax[2] = outMax[2] + self->radius;
        return;
    case THING_SHAPE_BOX:
        if (self->flags & 8) {
            vt = self->vtable;
            bounds = ((ThingBoundsData *(*)(void *))((void **)vt)[THING_VT_GET_ORIENTED_COLLISION])(self);
            CopyVector(outMin, bounds->min);
            CopyVector(outMax, bounds->max);
            return;
        }
        vt = self->vtable;
        bounds = ((ThingBoundsData *(*)(void *))((void **)vt)[THING_VT_GET_ORIENTED_COLLISION])(self);
        entry = (Vec4Words *)bounds;
        for (i = 0; i < 8; i++) {
            point = entry[1];
            MinMaxVec(outMin, outMax, (f32 *)&point);
            ((f32 *)&point)[0] = self->velocity[0] * dt + ((f32 *)&point)[0];
            ((f32 *)&point)[1] = self->velocity[1] * dt + ((f32 *)&point)[1];
            ((f32 *)&point)[2] = self->velocity[2] * dt + ((f32 *)&point)[2];
            MinMaxVec(outMin, outMax, (f32 *)&point);
            entry++;
        }
        return;
    }
}

/* Computes an axis-aligned box (min, max) of half-extent radius around the thing's position. */
void Thing_GetStaticRotationalMinMax(void *thing, f32 *outMin, f32 *outMax) {
    PhysicalObject *self = thing;
    f32 maxX;

    *(TSRVec4 *)outMax = *(TSRVec4 *)self->position;
    *(TSRVec4 *)outMin = *(TSRVec4 *)outMax;
    outMin[0] = outMin[0] - self->radius;
    outMin[1] = outMin[1] - self->radius;
    outMin[2] = outMin[2] - self->radius;
    maxX = outMax[0];
    outMax[0] = maxX + self->radius;
    outMax[1] = outMax[1] + self->radius;
    outMax[2] = outMax[2] + self->radius;
}

/* Updates a thing's grid cell entry from its dynamic min/max bounds at time offset dt, if it has one. */
void Thing_DynamicGridMove(void *thing, f32 dt) {
    f32 boundsMax[3] __attribute__((aligned(16)));
    f32 boundsMin[3] __attribute__((aligned(16)));

    if (((PhysicalObject *)thing)->gridObject != 0) {
        Thing_GetDynamicMinMax(thing, boundsMax, boundsMin, dt);
        Grid_MoveObject(((PhysicalObject *)thing)->gridObject, boundsMax, boundsMin);
    }
}

/* Updates a thing's grid cell entry from its current min/max bounds, if it has one. */
void Thing_StaticGridMove(void *thing) {
    f32 boundsMax[3] __attribute__((aligned(16)));
    f32 boundsMin[3] __attribute__((aligned(16)));

    if (((PhysicalObject *)thing)->gridObject != 0) {
        Thing_GetDynamicMinMax(thing, boundsMax, boundsMin, 0.0f);
        Grid_MoveObject(((PhysicalObject *)thing)->gridObject, boundsMax, boundsMin);
    }
}

/* Moves the object's spatial-grid entry to its bounding box, expanded by its radius. */
void Thing_RotationalGridMove(void *selfArg) {
    struct PhysicalObject *self = (struct PhysicalObject *)selfArg;
    typedef struct { f32 x, y, z, w; } __attribute__((aligned(16))) AVec4;
    AVec4 lo;
    AVec4 hi;
    f32 radius;
    u32 gridObject = self->gridObject;
    if (gridObject != 0) {
        *(TSRVec4 *)&hi = *(TSRVec4 *)self->position;
        lo = hi;
        radius = self->radius;
        lo.x -= radius;
        lo.y -= radius;
        lo.z -= radius;
        hi.x += radius;
        hi.y += radius;
        hi.z += radius;
        Grid_MoveObject(gridObject, (f32 *)&lo, (f32 *)&hi);
    }
}

/* A plain thing collects only wild cards, into its wild card rack slave. */
static inline s32 Thing_PickupItem(PhysicalObject *self, ItemThing *item) {
    u32 rack;
    ItemPlacement *owner;

    switch (item->def->type) {
    case 0:
    case 1:
    case 2:
    case 4:
        break;
    case ITEM_TYPE_WILD_CARD:
        rack = ThingManagerList_GetByType(&self->slaves, THING_KIND_WILD_CARD_RACK);
        if (rack) {
            WildCardRack_Add(rack, item->def, item->amount);
            Item_Release(item);
            owner = item->owner;
            if (owner) {
                owner->respawnTimer = owner->linked;
            }
            return 1;
        }
        break;
    }
    return 0;
}

static inline s8 Thing_ProcessItemPickup(PhysicalObject *self, ItemThing *item) {
    s32 r = 0;

    switch (self->managerIndex) {
    case THING_KIND_CREATURE:
        r = Creature_ProcessItemPickup(self, item);
        break;
    case THING_KIND_CAR:
        r = CarA_ProcessItemPickup(self, item);
        break;
    case THING_KIND_LOOKER:
        r = Thing_PickupItem(self, item);
        break;
    }
    return r;
}

/* Finds the first item thing in range of this thing, tries to pick it up, and spawns the item's pickup effect on success. */
void Thing_CollideWithItems(PhysicalObject *self) {
    TSRVec4 lo __attribute__((aligned(16)));
    TSRVec4 hi __attribute__((aligned(16)));
    ThingParams params;
    u32 objs[0x40][2];
    s32 n;
    s32 i;
    u32 effectId;
    f32 radius;

    *(Vec4Words4 *)&hi = *(Vec4Words4 *)self->position;
    lo = hi;
    radius = self->radius;
    lo.x -= radius; lo.y -= radius; lo.z -= radius;
    hi.x += radius; hi.y += radius; hi.z += radius;
    n = Grid_GetObjects(&lo, &hi, 8, objs, 0x40);
    for (i = 0; i < n; i++) {
        u32 obj = objs[i][1];
        ItemThing *item = (ItemThing *)obj;
        if (((ItemThing *)obj)->holdTimer <= 0) {
            if (PSVECSquareDistance(self->position, ((ItemThing *)obj)->position) < item->pickupRadiusSq) {
                if (Thing_ProcessItemPickup(self, item)) {
                    effectId = item->def->pickupEffect;
                    if (effectId) {
                        params.id = effectId;
                        *(Vec4Words4 *)params.pos = *(Vec4Words4 *)self->position;
                        ((f32 *)params.vel)[0] = ((f32 *)params.vel)[1] = ((f32 *)params.vel)[2] = 0.0f;
                        *(Vec4Words4 *)params.rotation = *(Vec4Words4 *)self->quaternion;
                        params.extraB = params.extraA = 0.0f;
                        params.flags = 0;
                        *(Vec4Words4 *)params.zero = *(Vec4Words4 *)g_zeroVector;
                        ThingManager_DARYL_CreateThing(1, (void *)&params);
                    }
                }
                return;
            }
        }
    }
}
/* Thing being ended (partial). */
typedef struct EndEventThing {
    Vec4Words rowA;        /* 0x00 */
    u8 pad_10[0x30];
    Vec4Words transformB;  /* 0x40 */
    Vec4Words transformC;  /* 0x50 */
    u8 pad_60[0x34];
    u32 typeId;            /* 0x94 */
} EndEventThing;
/* Event table: a count and a list of event ids to pick from at random (partial). */
typedef struct EndEventTable {
    u8 pad_00[0x34];
    u32 count;             /* 0x34 */
    u32 *events;           /* 0x38 */
} EndEventTable;
/* Cause of the end event: up to two things involved (partial). */
typedef struct EndEventCause {
    u8 pad_00[0x20];
    EndEventThing *thingA; /* 0x20 */
    EndEventThing *thingB; /* 0x24 */
} EndEventCause;
/* Creation parameters for the spawned effect thing. */
typedef struct EndEventParams {
    Vec4Words transformB;  /* 0x00 */
    Vec4Words transformC;  /* 0x10 */
    Vec4Words rowA;        /* 0x20 */
    Vec4Words offset;      /* 0x30 */
    u32 event;             /* 0x40 */
    u32 typeId;            /* 0x44 */
    f32 zero48;            /* 0x48 */
    f32 zero4C;            /* 0x4C */
} EndEventParams;
/* Picks a random event id from the table (if any) and spawns that effect thing at
 * the ending thing's position, optionally offset by `offset`; the type id comes from
 * the cause's first/second thing when it isn't the ending thing itself. */
void Thing_ProcessEndEvent(EndEventThing *thing, EndEventTable *table, EndEventCause *cause, Vec4Words *offset) {
 EndEventParams params __attribute__((aligned(16)));
 u32 event = 0;
 u32 count;
 EndEventThing *other;
 if(table != NULL && (count=table->count) != 0) {
 event=table->events[RandomAdd_s32(0,count)];
 }
 if(event!=0) {
 params.event=event;
 params.transformB=thing->transformB;
 params.transformC=thing->transformC;
 params.rowA=thing->rowA;
 params.typeId=thing->typeId;
 params.zero48=0.0f;
 params.zero4C=0.0f;
 if(offset!=NULL) params.offset=*offset;
 else params.offset=*(Vec4Words *)g_zeroVector;
 if(cause!=NULL) {
 other=cause->thingA;
 if(other!=NULL && other!=thing) params.typeId=other->typeId;
 else {
 other=cause->thingB;
 if(other!=NULL && other!=thing) params.typeId=other->typeId;
 }
 }
 ThingManager_DARYL_CreateThing(1,&params);
 }
}

/* Ray collision hook for a Thing: unused by the base class, so empty. */
void Thing_CollideWithRay(void) {
}

typedef struct ThingTargetRef {
    u8 pad_00[0x40];
    Vec4Words targetPos;
} ThingTargetRef;

/* Copies the thing's target position (its position) into outPos. */
void Thing_GetTargetPos(void *thingArg, void *outPosArg) {
    ThingTargetRef *thing = thingArg;
    Vec4Words *outPos = outPosArg;
    *outPos = thing->targetPos;
}

/* Stub: things have no oriented collision data; always returns 0 (none). */
s32 Thing_GetOrientedCollision(void) {
    return 0;
}

/* Tests a thing against the terrain grid: a ray-shaped thing (shapeType 3) or a box-shaped one (shapeType 1, whose vtable supplies the box index). Returns 1 on a hit. */
int Thing_HitsTerrain(u8 *thing, f32 *time, void *hitInfo) {
    if (g_worldData[0] == NULL) {
        return 0;
    }
    switch (((struct PhysicalObject *)thing)->shapeType) {
    case 3:
        return RayHitsTerrain_Aux3((s32)((struct PhysicalObject *)thing)->position, (void *)thing, (s32)time, (s32)hitInfo);
    case 1: {
        void **vtable = ((struct PhysicalObject *)thing)->vtable;
        s32 box = ((s32 (*)(u8 *))vtable[0x40 / 4])(thing);
        return OBoxHitsTerrain(box, (void *)thing, time, (s32)hitInfo);
    }
    default:
        return 0;
    }
}

/* Stub: the original build left this empty (does nothing). */
void Thing_PassiveTargeting(void) {

}

/* Returns the object in the collision that is not `self` (objectA unless it is `self`, then objectB). */
u32 CollisionInfo_GetOther(void *info, u32 self) {
    u32 first;

    first = ((CollisionInfo *)info)->objectA;
    if (first == self) {
        return ((CollisionInfo *)info)->objectB;
    }
    return first;
}
