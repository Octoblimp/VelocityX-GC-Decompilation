/* Destructibles: things that can be broken or knocked over, and the actions that change
   their mode. */

#include "common.h"
#include "physical_object.h"

void Mover_GetTrackPos(u8 *moverArg, f32 *outPos, f32 trackTime); /* the definition takes two parameters */
s32 Thing_Init();
f32 MagnitudeVector();
s32 Thing_GetLocalCollision(void *thing);
void *Destructible_GetOrientedCollision(void *obj);
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
extern u8 g_moverVTable[];
extern u8 g_physicalObjectVTable[];
extern u8 g_droneVTable[];
s8 Player_IsHuman(void *);
extern u8 g_zeroVector[];
void *ThingManager_DARYL_CreateSlave();
typedef struct Vec4Copy {
    u32 a;
    u32 b;
    u32 c;
    u32 d;
} __attribute__((aligned(16))) Vec4Copy;
s32 RandomAdd_s32(s32, s32);
void Thing_InitAllSlavesNow();
void Thing_ProcessEndEvent();
void Trigger_DestructibleKilled();
void ThingManagerList_ReleaseSlavesBySlaveType(void *, u8);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
extern u32 g_iDeltaTimeMS;
extern f32 g_fDeltaTimeSec;
u32 ThingManagerList_GetByType(void *, s32);
typedef struct Slot {
    u8 pad_00[0x9D];
    s8 unk9D;
    u8 pad_9E[0xF0 - 0x9E];
} Slot;
void Gfx_DrawGeometry_MatrixNotCached();
void BuildOOB(s32, void *, void *);
void BuildOConvexHullOffset(void *, s32, void *, void *);
void QuaternionToSubMatrix(void *, void *);
void Thing_DrawSharedSlaves(void *, void *);
f32 Gfx_GetMinCameraDistSquared(void *);
s32 ViewManager_GetViewFormat(void);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void *ThingManager_DARYL_CreateThing(s32, void *);
typedef struct Vec2Words {
    s32 w[2];
} Vec2Words;
s8 Trigger_IsTACSystemPaused(void);
extern void *g_destructibleVTable[];
void ThingManagerList_Append(void **, void *);
s8 Timer_Interrupt300(void);
s32 Thing_AddToGrid(void *, void *);
void *OConvexHullHolder_Get(void *owner);
void OConvexHullHolder_Release(u8 *hull);
void *OBoxHolder_Get(void);
void OBoxHolder_Release(Slot *slot);
extern void Thing_Release();

/* ActionDestructibleChangeMode modes (also stored in DestructiblePlacement.mode). */
enum DestructibleMode {
    DESTRUCTIBLE_MODE_DISABLE = 0,       /* release its slaves and hide it */
    DESTRUCTIBLE_MODE_ENABLE = 1,
    DESTRUCTIBLE_MODE_BREAK = 3,         /* fire its end event, then release it */
    DESTRUCTIBLE_MODE_REMOVE = 25,       /* release it quietly */
    DESTRUCTIBLE_MODE_DISABLE_BREAK = 26 /* disable it after firing its end event */
};

/* A model's geometry: its bounds; min[3] holds its bounding radius. */
typedef struct ModelGeometry {
    u8 pad_00[0x10];
    PhysicsBox bounds; /* 0x10 */
} ModelGeometry;

/* Thing_GetLocalCollision: a list of spheres. */
typedef struct LocalSphere {
    f32 center[4];
    f32 radius;   /* 0x10 */
    u8 pad_14[0xC];
} LocalSphere;    /* 0x20 */
typedef struct LocalCollisionData {
    u32 count;
    LocalSphere *spheres;
} LocalCollisionData;

/* Set on a destructible broken by a human player's car. */
#define DESTRUCTIBLE_FLAG_KILLED_BY_HUMAN 0x20

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

/* Computes the maximum distance from the origin to any of the 8 corners of an
 * axis-aligned bounding box (min at box[0..2], max at box[4..6]) translated by offset. */
f32 GetBoundingBoxRadius(f32 *box, f32 *offset) {
    f32 corners[8][4] __attribute__((aligned(16)));
    f32 best = -99999.9f;
    f32 mag;
    u32 i;
    corners[0][0] = box[4]; corners[0][1] = box[5]; corners[0][2] = box[6];
    corners[1][0] = box[4]; corners[1][1] = box[5]; corners[1][2] = box[2];
    corners[2][0] = box[4]; corners[2][1] = box[1]; corners[2][2] = box[6];
    corners[3][0] = box[4]; corners[3][1] = box[1]; corners[3][2] = box[2];
    corners[4][0] = box[0]; corners[4][1] = box[5]; corners[4][2] = box[6];
    corners[5][0] = box[0]; corners[5][1] = box[5]; corners[5][2] = box[2];
    corners[6][0] = box[0]; corners[6][1] = box[1]; corners[6][2] = box[6];
    corners[7][0] = box[0]; corners[7][1] = box[1]; corners[7][2] = box[2];
    for (i = 0; i < 8; i++) {
        corners[i][0] += offset[0];
        corners[i][1] += offset[1];
        corners[i][2] += offset[2];
        mag = MagnitudeVector(corners[i]);
        if (mag > best) {
            best = mag;
        }
    }
    return best;
}

s32 Destructible_Init(PhysicalObject *self, PhysicalObjectParams *params);
void Destructible_Release(PhysicalObject *self);
int Destructible_Move(PhysicalObject *self);
void Destructible_Draw(PhysicalObject *self);
f32 Destructible_GetMass(PhysicalObject *destructible);
void Destructible_DynamicCollideImpact(void *thing, void *contact, s32 strength, f32 impulse);
void Destructible_GetTargetPos(void *obj, void *outPos);
void *Destructible_GetOrientedCollision(void *obj);;
s32 Destructible_GetSurfaceScript(struct PhysicalObject *self);
void Destructible_CollideWithRay(PhysicalObject *self, void *rayStart, void *rayDir, RayHitOutput *result, f32 maxDist);
void Thing_PreMove();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
/* Destructible method table (Thing vtable layout). */
void *g_destructibleVTable[17] = {
    Destructible_Init, Destructible_Release, Thing_PreMove, Destructible_Move, Destructible_Draw,
    Destructible_GetMass, Destructible_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, Thing_SlaveTransform, Destructible_GetSurfaceScript,
    Thing_GetNearestNavPoint, Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation,
    Destructible_CollideWithRay, Destructible_GetTargetPos, Destructible_GetOrientedCollision
};

/* Initializes a destructible/mover/physical/drone thing from its placement params:
   copies transform, picks collision shape (box, hull, local data), sets flags and vtable by kind,
   creates slave things, and registers it in the grid. */
s32 Destructible_Init(PhysicalObject *self, PhysicalObjectParams *params)
{
    PhysicsInfo *physics;
    ThingBoundsData *collision;
    ThingModel *model;
    s32 i;
    u32 off;
    f32 radius;
    LocalCollisionData *localCollision;
    Vec4Words corner __attribute__((aligned(16)));
    f32 tmp[4];
    struct {
        Vec4Words a;
        Vec4Words b;
        Vec4Words c;
        u32 geom;
        void *slaves;
    } slaveParams;

    self->flags = 0;
    Thing_Init(self);
    *(Vec4Words *)self->quaternion = *(Vec4Words *)params->quaternion;
    *(Vec4Words *)self->velocity = *(Vec4Words *)params->velocity;
    QuaternionToSubMatrix(self->quaternion, self->orientation);
    *(Vec4Words *)self->position = *(Vec4Words *)params->position;
    self->model = params->model;
    self->boxHolder = 0;
    self->hullHolder = 0;
    self->track = 0;
    physics = self->model->physics;
    switch (physics->shape) {
    case PHYSICS_SHAPE_MODEL_BOX: {
        /* take the box from the geometry bounds and treat it as a plain box */
        typedef struct { f64 d[6]; } Box;
        ModelGeometry *geom = self->model->geometry;
        PhysicsBox *bbox = physics->box;
        *(Box *)bbox = *(Box *)&geom->bounds;
        bbox->extra[0] = GetBoundingBoxRadius((f32 *)bbox, (f32 *)g_zeroVector);
        self->model->physics->shape = PHYSICS_SHAPE_BOX;
    }
    }
    self->flags |= THING_FLAG_DYNAMIC;
    switch (self->model->physics->shape) {
    case PHYSICS_SHAPE_BOX: {
        PhysicsBox *bbox;
        self->shapeType = THING_SHAPE_BOX;
        self->flags |= THING_FLAG_TRANSLATED;
        self->boxHolder = OBoxHolder_Get();
        ((ThingBoundsData *)self->boxHolder)->lastPoly = 0;
        collision = Destructible_GetOrientedCollision(self);
        collision->min[0] = 99999.9f;
        collision->min[1] = 99999.9f;
        collision->min[2] = 99999.9f;
        collision->max[0] = -99999.9f;
        collision->max[1] = -99999.9f;
        collision->max[2] = -99999.9f;
        model = (ThingModel *)collision;
        /* compute min/max extents over the 8 box corners (model walks the corners) */
        for (i = 0; i < 8; i++) {
            corner = *(Vec4Words *)((ThingBoundsData *)model)->corners;
            if (*(f32 *)&corner.w[0] < collision->min[0]) collision->min[0] = *(f32 *)&corner.w[0];
            if (*(f32 *)&corner.w[1] < collision->min[1]) collision->min[1] = *(f32 *)&corner.w[1];
            if (*(f32 *)&corner.w[2] < collision->min[2]) collision->min[2] = *(f32 *)&corner.w[2];
            if (*(f32 *)&corner.w[0] > collision->max[0]) collision->max[0] = *(f32 *)&corner.w[0];
            if (*(f32 *)&corner.w[1] > collision->max[1]) collision->max[1] = *(f32 *)&corner.w[1];
            if (*(f32 *)&corner.w[2] > collision->max[2]) collision->max[2] = *(f32 *)&corner.w[2];
            model = (ThingModel *)((u8 *)model + (s32)sizeof(corner));
        }
        bbox = self->model->physics->box;
        bbox->extra[0] = GetBoundingBoxRadius((f32 *)bbox, (f32 *)g_zeroVector);
        self->radius = bbox->extra[0];
        break;
    }
    case PHYSICS_SHAPE_HULL:
        self->shapeType = THING_SHAPE_HULL;
        self->hullHolder = OConvexHullHolder_Get(self->model->physics->hull);
        ((OConvexHull *)self->hullHolder)->isAlt = 0;
        self->radius = 3.0e1f;
        break;
    case PHYSICS_SHAPE_NONE:
        self->shapeType = THING_SHAPE_POINT;
        self->flags |= THING_FLAG_NO_THING_COLLIDE | THING_FLAG_NO_COLLIDE;
        break;
    case PHYSICS_SHAPE_HULL_ALT:
        self->shapeType = THING_SHAPE_5;
        self->hullHolder = OConvexHullHolder_Get(self->model->physics->hull);
        ((OConvexHull *)self->hullHolder)->isAlt = 1;
        self->radius = 3.0e1f;
        break;
    case PHYSICS_SHAPE_SPHERES:
        self->shapeType = THING_SHAPE_SPHERES;
        localCollision = (LocalCollisionData *)Thing_GetLocalCollision(self);
        self->radius = 0.0f;
        {
            u32 k = 0;
            off = 0;
            for (; k < localCollision->count; k++) {
                radius = ((LocalSphere *)((u8 *)localCollision->spheres + off))->radius
                       + MagnitudeVector((u8 *)localCollision->spheres + off);
                if (radius > self->radius) {
                    self->radius = radius;
                }
                off += sizeof(LocalSphere);
            }
        }
        break;
    default:
        self->flags &= ~THING_FLAG_DYNAMIC;
        self->flags |= THING_FLAG_NO_THING_COLLIDE | THING_FLAG_NO_TERRAIN | THING_FLAG_NO_COLLIDE;
        self->shapeType = THING_SHAPE_POINT;
        self->radius = 0.0f;
        break;
    }
    self->flags |= THING_FLAG_NO_TERRAIN;
    switch (params->kind) {
    case PLACED_KIND_DESTRUCTIBLE:
        self->flags |= THING_FLAG_FROZEN;
        self->track = 0;
        self->vtable = (void **)g_destructibleVTable;
        self->flags |= THING_FLAG_SOLID;
        self->flags &= ~THING_FLAG_DYNAMIC;
        break;
    case PLACED_KIND_MOVER:
        self->flags &= ~THING_FLAG_FROZEN;
        self->flags |= THING_FLAG_ANCHORED;
        self->track = params->track;
        self->trackTime = 0.0f;
        self->trackSpeed = params->trackSpeed;
        self->vtable = (void **)g_moverVTable;
        break;
    case PLACED_KIND_PHYSICAL_OBJECT:
        self->flags |= THING_FLAG_NO_THING_COLLIDE;
        self->flags |= THING_FLAG_CAN_SETTLE;
        self->flags &= ~THING_FLAG_DYNAMIC;
        self->flags &= ~THING_FLAG_FROZEN;
        self->flags &= ~THING_FLAG_NO_TERRAIN;
        self->track = 0;
        self->vtable = (void **)g_physicalObjectVTable;
        break;
    case PLACED_KIND_DRONE:
        self->flags |= THING_FLAG_NO_THING_COLLIDE;
        self->flags &= ~THING_FLAG_DYNAMIC;
        self->flags &= ~THING_FLAG_FROZEN;
        self->flags &= ~THING_FLAG_NO_TERRAIN;
        self->track = 0;
        self->vtable = (void **)g_droneVTable;
        break;
    }
    physics = self->model->physics;
    if (physics->lifetime < 0) {
        self->flags |= THING_FLAG_IMMORTAL;
    } else {
        self->lifetime = physics->lifetime;
    }
    physics = self->model->physics;
    if (physics->hasHitPoints != 0) {
        self->hitPoints = physics->hitPoints;
    } else {
        self->hitPoints = 1;
    }
    self->drawDistance = params->drawDistance;
    if (0.0f == params->drawDistance) {
        model = params->model;
        if (model->hasDrawDistance != 0) {
            self->drawDistance = model->drawDistance;
        }
    }
    if (params->model->active == 0) {
        self->flags |= THING_FLAG_RELEASED;
    }
    model = self->model;
    switch (model->cachesMatrix) {
    case 0:
        Thing_InitAllSlavesNow(self, model->sharedDrawList, 0xff);
        radius = ((ModelGeometry *)self->model->geometry)->bounds.min[3];
        if (radius > self->radius) {
            self->radius = radius;
        }
        break;
    case 1:
        /* an animated model: its slaves hang off a motion slave */
        slaveParams.a = *(Vec4Words *)g_zeroVector;
        slaveParams.b = *(Vec4Words *)g_zeroVector;
        slaveParams.c = *(Vec4Words *)g_zeroVector;
        *(Vec4Words *)tmp = *(Vec4Words *)g_zeroVector;
        slaveParams.geom = *(u32 *)model;
        slaveParams.slaves = model->sharedDrawList;
        collision = ThingManager_DARYL_CreateSlave(THING_KIND_MOTION, &slaveParams, 0xff);
        if (collision != NULL) {
            ((PhysicalObject *)collision)->slaveGroup = 0;
            ThingManagerList_Append((void **)&self->slaves, collision);
        }
        break;
    }
    self->impactDamage = 0;
    if (!(self->flags & (THING_FLAG_NO_THING_COLLIDE | THING_FLAG_NO_COLLIDE))) {
        Thing_AddToGrid(self, (void *)2);
    }
    if (self->flags & THING_FLAG_NO_COLLIDE) {
        self->flags &= ~THING_FLAG_DYNAMIC;
    }
    return 1;
}

/* Releases a destructible: notifies triggers, detaches its linked object (if it carries the destructible vtable), frees its box/convex-hull holders, then releases the base thing. */
void Destructible_Release(PhysicalObject *self) {
    DestructiblePlacement *linked;
    Trigger_DestructibleKilled();
    if (self->vtable == (void **)g_destructibleVTable) {
        linked = self->placement;
        if (linked != NULL) {
            self->placement = NULL;
            linked->thing = NULL;
            if ((s8)Trigger_IsTACSystemPaused() == 0) {
                linked->mode = 0;
            }
        }
    }
    OBoxHolder_Release(self->boxHolder);
    self->boxHolder = NULL;
    OConvexHullHolder_Release(self->hullHolder);
    self->hullHolder = NULL;
    Thing_Release(self);
}

f32 GenerateSpinAngleFromQuaternion(f32 *, f32 *, f32 *);
typedef struct Vec4F64 { f64 lo, hi; } Vec4F64;
typedef struct InertiaRows { f64 d[6]; } InertiaRows;
u32 CollisionInfo_GetOther(void *info, u32 self);
/* RadarBlip.barFill (see AttachThing.c): 0..1. */
#define RADAR_BLIP_BAR_FILL(blip) (*(f32 *)((u8 *)(blip) + 0xB8))
/* An effect spawn (ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, ...)), copied in halves. */
typedef struct DebrisSpawn {
    Vec2Words position[2];   /* 0x00 */
    Vec2Words quaternion[2]; /* 0x10 */
    Vec2Words velocity[2];   /* 0x20 */
    u32 angularVelocity[4];  /* 0x30 */
    u32 id;                  /* 0x40: the effect */
    s32 owner;               /* 0x44: EventSeqParams layout */
    f32 timeScale;           /* 0x48 */
    f32 unk4C;
} DebrisSpawn;
/* Per-frame update of a destructible: spins its attached spinner, counts down its
   lifetime and, when expired, spawns debris, notifies triggers and releases it;
   also drives the damage fraction on its type-0x11 sub-object. Returns 0 if frozen. */
int Destructible_Move(PhysicalObject *self)
{
    PhysicalObject *spinner;
    void *damageObj;
    if (self->flags & THING_FLAG_DISABLED) return 0;
    if (self->player != 0) {
        spinner = (PhysicalObject *)ThingManagerList_GetByType(&self->slaves, THING_KIND_WILD_CARD_RACK);
        /* the spinner's player field points at its signed spin rate */
        if (spinner != 0 && spinner->player != 0) {
            signed char spin = (signed char)-*(signed char *)spinner->player;
            if (spin) {
                float angle;
                Vec4Copy s, q, e;
                ((f32 *)&e)[0] = 0.0f; ((f32 *)&e)[1] = 0.017453292f; ((f32 *)&e)[2] = 0.0f;
                GenerateQuaternionXYZ((f32 *)&e, (f32 *)&q);
                GenerateSpinAngleFromQuaternion((f32 *)&q, (f32 *)&e, &angle);
                GenerateQuaternion(&e, &s, (float)spin * (angle * g_fDeltaTimeSec));
                QuaternionMult(spinner->quaternion, &s, &q);
                ((Vec2Words *)spinner->quaternion)[0] = *(Vec2Words *)&q;
                ((Vec2Words *)spinner->quaternion)[1] = *(Vec2Words *)((char *)&q + 8);
                QuaternionToSubMatrix(spinner->quaternion, spinner->orientation);
            }
        }
    }
    if (!(self->flags & THING_FLAG_IMMORTAL)) {
        if (self->lifetime < 0) {
            u32 debris = 0;
            PhysicsInfo *def = self->model->physics;
            if (def != 0 && def->numDebris != 0) {
                debris = def->debris[RandomAdd_s32(0, def->numDebris)];
            }
            if (debris != 0) {
                DebrisSpawn spawn;
                spawn.id = debris;
                spawn.position[0] = ((Vec2Words *)self->position)[0];
                spawn.position[1] = ((Vec2Words *)self->position)[1];
                spawn.quaternion[0] = ((Vec2Words *)self->quaternion)[0];
                spawn.quaternion[1] = ((Vec2Words *)self->quaternion)[1];
                spawn.velocity[0] = ((Vec2Words *)self->velocity)[0];
                spawn.velocity[1] = ((Vec2Words *)self->velocity)[1];
                spawn.owner = 0;
                spawn.timeScale = 0.0f;
                spawn.unk4C = 0.0f;
                spawn.angularVelocity[0] = ((u32 *)g_zeroVector)[0];
                spawn.angularVelocity[1] = ((u32 *)g_zeroVector)[1];
                spawn.angularVelocity[2] = ((u32 *)g_zeroVector)[2];
                spawn.angularVelocity[3] = ((u32 *)g_zeroVector)[3];
                ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, &spawn);
            }
            Trigger_DestructibleKilled(self);
            if (self->vtable == (void **)g_destructibleVTable) {
                /* (the spinner local is reused for the placement) */
                spinner = (PhysicalObject *)self->placement;
                if (spinner != 0) {
                    self->placement = 0;
                    ((DestructiblePlacement *)spinner)->thing = 0;
                    if ((s8)Trigger_IsTACSystemPaused() == 0) {
                        ((DestructiblePlacement *)spinner)->mode = 0;
                    }
                }
            }
            OBoxHolder_Release(self->boxHolder);
            self->boxHolder = 0;
            OConvexHullHolder_Release(self->hullHolder);
            self->hullHolder = 0;
            Thing_Release(self);
        }
        self->lifetime -= g_iDeltaTimeMS;
    }
    Timer_Interrupt300();
    /* its radar blip shows the hit points left */
    damageObj = (void *)ThingManagerList_GetByType(&self->slaves, THING_KIND_RADAR_BLIP);
    if (damageObj != 0) {
        PhysicsInfo *def = self->model->physics;
        if (def->hitPoints != 0) {
            RADAR_BLIP_BAR_FILL(damageObj) = (float)self->hitPoints / (float)def->hitPoints;
        } else {
            RADAR_BLIP_BAR_FILL(damageObj) = 0.0f;
        }
        if (RADAR_BLIP_BAR_FILL(damageObj) > 1.0f) {
            RADAR_BLIP_BAR_FILL(damageObj) = 1.0f;
        }
    }
    return 1;
}

void Destructible_Draw(PhysicalObject *self) {
    f32 dist;
    f32 zero = 0.0f; /* a variable, not a literal: keeps the original register order */

    /* Skip objects drawn only within drawDistance of the nearest camera (0 = always drawn). */
    if (self->drawDistance != zero) {
        dist = Gfx_GetMinCameraDistSquared(self->position);
        if ((u32)ViewManager_GetViewFormat() > 1) {
            dist *= 4.0f;
        }
        if (dist > self->drawDistance * self->drawDistance) {
            return;
        }
    }
    QuaternionToSubMatrix(self->quaternion, self->orientation);
    if (!self->model->cachesMatrix) {
        Gfx_DrawGeometry_MatrixNotCached(self->model->geometry, self->orientation);
    }
    Thing_DrawSharedSlaves(self, self->model->sharedDrawList);
}

/* Returns the mass stored in the destructible's physics data (object -> body -> mass). */
f32 Destructible_GetMass(PhysicalObject *destructible) {
    return destructible->model->physics->mass;
}

/* A dynamic collision hit this destructible with `strength` and `impulse` along the contact
 * normal. Strength past the model's damage threshold wears its hit points down; once they
 * are gone it takes the impulse (linear, and angular through its inertia) and breaks:
 * its placement is told, it lets go of its collision holders and is released. */
void Destructible_DynamicCollideImpact(void *thing, void *contact, s32 strength, f32 impulse) {
    CollisionContact *hit = contact;
    PhysicalObject *self = thing;
    PhysicsInfo *physics;
    PhysicalObject *other;
    DestructiblePlacement *placement;
    s32 damage;
    f32 s, ix, iy, iz, radius, k;
    InertiaRows box __attribute__((aligned(16)));
    Vec4Words spin __attribute__((aligned(16)));
    Vec4Words torque __attribute__((aligned(16)));
    Vec4Words linear __attribute__((aligned(16)));
    Vec4Words arm __attribute__((aligned(16)));
    Vec4Words localTorque __attribute__((aligned(16)));
    Vec4Words localSpin __attribute__((aligned(16)));
    f32 *halfExtents = (f32 *)&box + 4;

    physics = self->model->physics;
    damage = strength - physics->damageThreshold;
    if (!(self->flags & THING_FLAG_DISABLED)) {
        if (physics->hasHitPoints != 0 && damage > 0) {
            self->hitPoints -= damage;
        }
        if (self->hitPoints <= 0) {
            s = impulse / self->model->physics->mass;
            self->velocity[0] += hit->normal[0] * s;
            self->velocity[1] += hit->normal[1] * s;
            self->velocity[2] += hit->normal[2] * s;
            PSVECSubtract((s32)hit->point, (s32)self->position, &arm);
            ((f32 *)&linear)[0] = impulse * hit->normal[0];
            ((f32 *)&linear)[1] = impulse * hit->normal[1];
            ((f32 *)&linear)[2] = impulse * hit->normal[2];
            PSVECCrossProduct(&arm, &linear, &torque);
            physics = self->model->physics;
            switch (physics->shape) {
            case PHYSICS_SHAPE_BOX:
                box = *(InertiaRows *)physics->box;
                ix = 1.0f / (physics->inertiaScale[0] * physics->mass * (halfExtents[1] * halfExtents[1] + halfExtents[2] * halfExtents[2]));
                iy = 1.0f / (physics->inertiaScale[1] * physics->mass * (halfExtents[0] * halfExtents[0] + halfExtents[2] * halfExtents[2]));
                iz = 1.0f / (physics->inertiaScale[2] * physics->mass * (halfExtents[0] * halfExtents[0] + halfExtents[1] * halfExtents[1]));
                break;
            case PHYSICS_SHAPE_HULL:
                break;
            case PHYSICS_SHAPE_SPHERES:
                radius = self->radius;
                k = 2.0f * physics->mass;
                s = k * radius;
                s = radius * s;
                ix = 1.0f / (physics->inertiaScale[0] * s);
                iy = 1.0f / (physics->inertiaScale[1] * s);
                iz = 1.0f / (physics->inertiaScale[2] * s);
                break;
            }
            InverseXformVecOrientation(self->orientation, &torque, &localTorque);
            ((f32 *)&localSpin)[0] = ix * ((f32 *)&localTorque)[0];
            ((f32 *)&localSpin)[1] = iy * ((f32 *)&localTorque)[1];
            ((f32 *)&localSpin)[2] = iz * ((f32 *)&localTorque)[2];
            XformVecOrientation(self->orientation, &localSpin, &spin);
            Thing_ProcessEndEvent(self, self->model->physics, hit, &spin);
            placement = self->placement;
            if (placement != NULL && placement->mode == DESTRUCTIBLE_MODE_DISABLE_BREAK) {
                self->flags |= THING_FLAG_RELEASED;
                self->flags |= THING_FLAG_NO_COLLIDE;
            } else {
                other = (PhysicalObject *)CollisionInfo_GetOther(hit, (u32)self);
                if (other != NULL && other->player != NULL && Player_IsHuman(other->player)) {
                    self->flags |= DESTRUCTIBLE_FLAG_KILLED_BY_HUMAN;
                }
                Trigger_DestructibleKilled(self);
                if (self->vtable == (void **)g_destructibleVTable) {
                    placement = self->placement;
                    if (placement != NULL) {
                        self->placement = NULL;
                        placement->thing = NULL;
                        if ((s8)Trigger_IsTACSystemPaused() == 0) {
                            placement->mode = 0;
                        }
                    }
                }
                OBoxHolder_Release(self->boxHolder);
                self->boxHolder = NULL;
                OConvexHullHolder_Release(self->hullHolder);
                self->hullHolder = NULL;
                Thing_Release(self);
                if (self->placement != NULL) {
                    self->placement->mode = DESTRUCTIBLE_MODE_BREAK;
                }
            }
        }
    }
}

/* Writes the point a destructible aims at into outPos: its box centre or hull centre when it has a collision volume, else its position. */
void Destructible_GetTargetPos(void *obj, void *outPos) {
    struct PhysicalObject *self = obj;
    PhysicsInfo *physics = self->model->physics;
    switch (physics->shape) {
    case PHYSICS_SHAPE_MODEL_BOX:
    case PHYSICS_SHAPE_BOX:
        *(Vec4Words *)outPos = *(Vec4Words *)self->boxHolder;
        return;
    case PHYSICS_SHAPE_HULL_ALT:
    case PHYSICS_SHAPE_HULL:
        *(Vec4Words *)outPos = *(Vec4Words *)((OConvexHull *)self->hullHolder)->center;
        return;
    default:
        *(Vec4Words *)outPos = *(Vec4Words *)self->position;
        return;
    }
}

/* Returns the collision volume a destructible is tested against: its oriented box or convex hull, built on first use. */
void *Destructible_GetOrientedCollision(void *obj) {
    struct PhysicalObject *self = obj;
    PhysicsInfo *physics = self->model->physics;
    u32 flags;
    switch (physics->shape) {
    case PHYSICS_SHAPE_BOX:
    case PHYSICS_SHAPE_MODEL_BOX:
        if (self->flags & THING_FLAG_BOX_DIRTY) {
            BuildOOB((s32)physics->box, self->orientation, self->boxHolder);
            flags = self->flags;
            flags &= ~THING_FLAG_BOX_DIRTY;
            self->flags = flags;
        }
        return self->boxHolder;
    case PHYSICS_SHAPE_HULL_ALT:
    case PHYSICS_SHAPE_HULL:
        BuildOConvexHullOffset(self->hullHolder, (s32)physics->hull, self->orientation, g_zeroVector);
        return self->hullHolder;
    default:
        return 0;
    }
}

/* Returns the surface script id from the destructible's model physics info. */
s32 Destructible_GetSurfaceScript(struct PhysicalObject *self) {
    return self->model->physics->surfaceScript;
}

f32 PhysicalProperties_CollideWithRay(void *, void *, void *, void *, void *, f32);
extern u8 g_zeroVector[32];
/* Tests a ray against the destructible's physical properties; if it hits closer than maxDist and a result is requested, stores the destructible's velocity vector into the result. */
void Destructible_CollideWithRay(PhysicalObject *self, void *rayStart, void *rayDir, RayHitOutput *result, f32 maxDist) {
    f32 dist;

    dist = PhysicalProperties_CollideWithRay(self->model->physics, self->orientation, rayStart, rayDir, result, maxDist);
    if ((result != NULL) && (dist < maxDist)) {
        *(Vec4Words *)result->velocity = *(Vec4Words *)self->velocity;
    }
}

/* Returns 1 if the destructible's model lies in [rangeStart, rangeEnd) (memory being unloaded), else 0. */
s32 Destructible_Invalidate(PhysicalObject *self, u32 rangeStart, u32 rangeEnd) {
    u32 value = (u32)self->model;
    if (value >= rangeStart && value < rangeEnd) {
        return 1;
    }
    return 0;
}



/* Action: puts each destructible in the action's list into a new mode (disable, enable, kill, or the variants that also fire the end event); records the mode on the entry. */
s32 ActionDestructibleChangeMode(void *actionArg)
{
    DestructibleAction *action = (DestructibleAction *)actionArg;
    s32 mode;
    u32 count;
    u32 i;
    DestructiblePlacement *link;
    DestructiblePlacement *entry;
    PhysicalObject *obj;

    mode = action->mode;
    count = action->count;
    for (i = 0; i < count; i++) {
        entry = action->entries[i];
        obj = entry->thing;
        if (obj != NULL) {
            switch (mode) {
            case DESTRUCTIBLE_MODE_BREAK:
                Thing_ProcessEndEvent(obj, obj->model->physics, 0, 0);
                Trigger_DestructibleKilled(obj);
                if (obj->vtable == (void **)g_destructibleVTable) {
                    link = obj->placement;
                    if (link != NULL) {
                        obj->placement = NULL;
                        link->thing = NULL;
                        if ((s8)Trigger_IsTACSystemPaused() == 0) {
                            link->mode = 0;
                        }
                    }
                }
                OBoxHolder_Release(obj->boxHolder);
                obj->boxHolder = NULL;
                OConvexHullHolder_Release(obj->hullHolder);
                obj->hullHolder = NULL;
                Thing_Release(obj);
                break;
            case DESTRUCTIBLE_MODE_DISABLE:
                ThingManagerList_ReleaseSlavesBySlaveType(&obj->slaves, 0xFF);
                obj->flags |= THING_FLAG_RELEASED;
                obj->flags |= THING_FLAG_NO_COLLIDE;
                break;
            case DESTRUCTIBLE_MODE_ENABLE:
                Thing_InitAllSlavesNow(obj, obj->model->sharedDrawList, 0xFF);
                obj->flags &= ~THING_FLAG_RELEASED;
                obj->flags &= ~THING_FLAG_NO_COLLIDE;
                break;
            case DESTRUCTIBLE_MODE_REMOVE:
                Trigger_DestructibleKilled(obj);
                if (obj->vtable == (void **)g_destructibleVTable) {
                    link = obj->placement;
                    if (link != NULL) {
                        obj->placement = NULL;
                        link->thing = NULL;
                        if ((s8)Trigger_IsTACSystemPaused() == 0) {
                            link->mode = 0;
                        }
                    }
                }
                OBoxHolder_Release(obj->boxHolder);
                obj->boxHolder = NULL;
                OConvexHullHolder_Release(obj->hullHolder);
                obj->hullHolder = NULL;
                Thing_Release(obj);
                break;
            case DESTRUCTIBLE_MODE_DISABLE_BREAK:
                ThingManagerList_ReleaseSlavesBySlaveType(&obj->slaves, 0xFF);
                Thing_ProcessEndEvent(obj, obj->model->physics, 0, 0);
                obj->flags |= THING_FLAG_RELEASED;
                obj->flags |= THING_FLAG_NO_COLLIDE;
                break;
            }
        }
        entry->mode = mode;
    }
    return 1;
}

/* What an ActionMoveable action targets: the mover at +0x10. */
typedef struct MoverTarget {
    char pad_00[0x10];
    PhysicalObject *mover;
} MoverTarget;

/* ActionMoveable.speedMode / trackMode */
enum MoverActionMode {
    MOVER_ACTION_RELEASE = 3,
    MOVER_ACTION_SET_SPEED = 6,
    MOVER_ACTION_RESUME = 11,  /* unpause at the given speed */
    MOVER_ACTION_PAUSE = 12,
    MOVER_ACTION_TO_START = 13,
    MOVER_ACTION_TO_END = 14
};

typedef struct ActionMoveable {
    u32 speedMode;
    u32 trackMode;
    u32 speed;
    u32 pad_0C;
    u32 targetCount;
    MoverTarget *targets[1];
} ActionMoveable;

/* Applies an action's speed/mode change to each moveable it targets. */
s32 ActionMoveableChangeMode(ActionMoveable *action) {
    u32 i;
    for (i = 0; i < action->targetCount; i++) {
        PhysicalObject *mover = action->targets[i]->mover;
        if (mover != NULL) {
            switch (action->speedMode) {
            case MOVER_ACTION_SET_SPEED:
                mover->trackSpeed = (f32)action->speed;
                break;
            case MOVER_ACTION_PAUSE:
                mover->flags |= THING_FLAG_TRACK_PAUSED;
                break;
            case MOVER_ACTION_RESUME:
                mover->flags &= ~THING_FLAG_TRACK_PAUSED;
                mover->trackSpeed = (f32)action->speed;
                break;
            case MOVER_ACTION_RELEASE:
                ((void (*)(PhysicalObject *))mover->vtable[THING_VT_RELEASE])(mover);
                break;
            }
            switch (action->trackMode) {
            case MOVER_ACTION_TO_START:
                if (mover->track != NULL) {
                    mover->trackTime = mover->track->startTime;
                }
                Mover_GetTrackPos((u8 *)mover, mover->position, mover->trackTime);
                break;
            case MOVER_ACTION_TO_END:
                if (mover->track != NULL) {
                    mover->trackTime = mover->track->endTime;
                }
                Mover_GetTrackPos((u8 *)mover, mover->position, mover->trackTime);
                break;
            }
        }
    }
    return 1;
}
