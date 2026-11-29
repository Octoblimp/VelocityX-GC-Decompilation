/* Rigid-body things (PhysicalObject and the model physics data it is built from). */
typedef struct ItemThing ItemThing;
typedef struct ItemHolder ItemHolder;
typedef struct PhysicalObject PhysicalObject;
typedef struct ItemTriggerObject {
    u8 pad_00[0x24];
    ItemThing *item;
} ItemTriggerObject;
typedef struct ItemAttachment {
    u8 pad_00[0x2C];
    PhysicalObject *thing;
} ItemAttachment;

#ifndef PHYSICAL_OBJECT_H
#define PHYSICAL_OBJECT_H

#include "common.h"

/* PhysicsInfo.shape: how the collision volume of a model is described. */
enum PhysicsShape {
    PHYSICS_SHAPE_BOX = 0,  /* PhysicsInfo.box */
    PHYSICS_SHAPE_HULL = 1, /* PhysicsInfo.hull */
    PHYSICS_SHAPE_MODEL_BOX = 3, /* box taken from the model's geometry bounds, see Destructible_Init */
    PHYSICS_SHAPE_NONE = 4,
    PHYSICS_SHAPE_HULL_ALT = 6,
    PHYSICS_SHAPE_SPHERES = 7 /* the thing's local collision spheres */
};

/* PhysicalObject.shapeType: what the thing collides with other things as. */
enum ThingShape {
    THING_SHAPE_POINT = 0,   /* no extent */
    THING_SHAPE_BOX = 1,     /* oriented box from vtable GetOrientedCollision */
    THING_SHAPE_SPHERE = 2,  /* bounded by its radius */
    THING_SHAPE_RAY = 3,     /* a point swept along its velocity */
    THING_SHAPE_HULL = 4,    /* convex hull */
    THING_SHAPE_5 = 5,       /* bounded by its radius */
    THING_SHAPE_SPHERES = 6  /* its local collision spheres (PHYSICS_SHAPE_SPHERES) */
};

/* PhysicalObject.managerIndex: which ThingManager pool (and active list) a thing belongs to. */
enum ThingKind {
    THING_KIND_PROJECTILE = 0,
    THING_KIND_EVENT_SEQ = 1,
    THING_KIND_EMITTER = 2,
    THING_KIND_DESTRUCTIBLE = 3,
    THING_KIND_ITEM = 4,
    THING_KIND_ATTACH = 5,
    THING_KIND_DEBRIS = 6,
    THING_KIND_CREATURE = 7,
    THING_KIND_WILD_CARD_RACK = 8,
    THING_KIND_CAR = 9,
    THING_KIND_PHYSICAL_OBJECT = 10,
    THING_KIND_LOOKER = 11,
    THING_KIND_TRACER = 12,
    THING_KIND_POD = 13,
    THING_KIND_DRONE = 14,
    THING_KIND_MOTION = 15,
    THING_KIND_SOUND_SEQ = 16,
    THING_KIND_RADAR_BLIP = 17,
    THING_KIND_COUNT = 18
};

/* Offsets in g_thingManager of the list of active things and of the free list
   heads, one per ThingKind. */
#define THING_MANAGER_ACTIVE_LIST 0x7AB70
#define THING_MANAGER_FREE_LISTS 0x7AB74

/* Thing vtable slots (see g_physicalObjectVTable). */
enum ThingVTableSlot {
    THING_VT_INIT = 0,
    THING_VT_RELEASE = 1,
    THING_VT_PRE_MOVE = 2,
    THING_VT_MOVE = 3,
    THING_VT_DRAW = 4,
    THING_VT_GET_MASS = 5,
    THING_VT_DYNAMIC_COLLIDE_IMPACT = 6,
    THING_VT_GET_CAMERA_ORIENTATION_INFO = 7,
    THING_VT_GET_INTERFACE_INFO = 8,
    THING_VT_SLAVE_TRANSFORM = 9,
    THING_VT_GET_SURFACE_SCRIPT = 10,
    THING_VT_GET_NEAREST_NAV_POINT = 11,
    THING_VT_GET_INVERSE_LOCAL_INERTIA_TENSOR = 12,
    THING_VT_DYNAMIC_ROTATION = 13,
    THING_VT_COLLIDE_WITH_RAY = 14,
    THING_VT_GET_TARGET_POS = 15,
    THING_VT_GET_ORIENTED_COLLISION = 16
};

/* Axis-aligned bounds: for a centred box, max holds the half extents. */
typedef struct PhysicsBox {
    f32 min[4];
    f32 max[4];
    f32 extra[4];
} __attribute__((aligned(16))) PhysicsBox;

/* A face of a PhysicsHull (0x20 bytes). */
typedef struct PhysicsHullFace {
    f32 normal[4];     /* 0x00: local space */
    u8 pad_10[4];
    u32 *vertIndices;  /* 0x14: [0] is a vertex on the face */
    u8 pad_18[8];
} PhysicsHullFace;

/* Convex hull: a vertex list (x, y, z, pad) and its faces. */
typedef struct PhysicsHull {
    u8 pad_00[8];
    u32 numFaces;    /* 0x08 */
    u32 numVerts;    /* 0x0C */
    u8 pad_10[8];
    PhysicsHullFace *faces; /* 0x18 */
    f32 (*verts)[4]; /* 0x1C */
} PhysicsHull;

/* Physics description of a model. */
typedef struct PhysicsInfo {
    f32 inertiaScale[3]; /* 0x00: per-axis scale of the box inertia */
    u8 pad_0C[4];
    u8 shape;            /* 0x10: enum PhysicsShape */
    u8 hasHitPoints;     /* 0x11: impacts wear hitPoints down */
    u8 pad_12[2];
    s32 hitPoints;       /* 0x14: a destructible's starting hit points */
    s32 damageThreshold; /* 0x18: impact strength that does no damage yet */
    s32 lifetime;        /* 0x1C: ms until it breaks by itself, < 0 = never */
    f32 mass;            /* 0x20 */
    f32 gravityScale;    /* 0x24: multiplies mass for the gravity force */
    u8 pad_28[4];
    f32 torqueScale;     /* 0x2C: scales the angular drag torque */
    s32 surfaceScript;   /* 0x30: see Destructible_GetSurfaceScript */
    u8 pad_34[8];
    u32 numDebris;       /* 0x3C */
    u32 *debris;         /* 0x40: effects one of which is spawned when it breaks by itself */
    PhysicsBox *box;     /* 0x44: PHYSICS_SHAPE_BOX */
    PhysicsHull *hull;   /* 0x48: PHYSICS_SHAPE_HULL(_ALT) */
} PhysicsInfo;

/* A slave thing in a motion state's list (see MotionState_ReleaseSlavesByType). */
typedef struct SlaveThing {
    u8 pad_00[0x74];
    u32 flags;
    u8 pad_78[0xB];
    u8 slaveType;
    u8 pad_84[0x8];
    void (**vtbl)(void *);
    u8 pad_90[4];
    s32 playerIndex;
    u8 pad_98[0xC];
    struct SlaveThing *next;
    s32 slotIndex;
} SlaveThing;

/* A thing owning a slave list (head at +0x88) and a player index (+0x94). */
typedef struct SlaveListOwner {
    u8 pad_00[0x88];
    SlaveThing *slaves;
    u8 pad_8C[8];
    s32 playerIndex;
} SlaveListOwner;

/* The player-side record a thing points to (+0x94 of the thing). */
typedef struct ThingPlayer {
    u8 pad_00[0x2C];
    s32 source;           /* 0x2C */
} ThingPlayer;

/* A thing that may point at its player record. */
typedef struct ThingWithPlayer {
    u8 pad_00[0x94];
    ThingPlayer *player;  /* 0x94 */
} ThingWithPlayer;

/* The owner of a slave list: the list head sits at +0x14. */
typedef struct SlaveOwner {
    u8 pad_00[0x14];
    SlaveThing *slaves;
} SlaveOwner;

typedef struct ThingModel {
    void *geometry;       /* 0x00: the model's geometry, drawn by Destructible_Draw */
    u8 cachesMatrix;      /* 0x04: 0 = draw with Gfx_DrawGeometry_MatrixNotCached; 1 = slaves on a motion slave */
    u8 active;            /* 0x05: 0 = starts released */
    u8 hasDrawDistance;   /* 0x06 */
    u8 noThing;           /* 0x07: drawn with its quadrant (shared slaves only), no thing is spawned */
    f32 drawDistance;     /* 0x08: used when the params give none */
    u8 pad_0C[4];
    PhysicsInfo *physics; /* 0x10 */
    u8 pad_14[4];
    u8 sharedDrawList[1]; /* 0x18: DrawList of shared slaves, see Thing_DrawSharedSlaves */
} ThingModel;

typedef struct LocalCollisionShape {
    u8 pad_00[0x10];
    u8 type;
    u8 pad_11[0x33];
    s32 boxIndex;                 /* 0x44 */
    s32 hullIndex;                /* 0x48 */
} LocalCollisionShape;

typedef struct RayHitOutput {
    f32 position[4];
    f32 normal[4];
    u32 shapeId;
    u32 pad_24[3];
    f32 velocity[4]; /* 0x30: the hit object's velocity */
} RayHitOutput;

/* Animation track a moving object follows. */
typedef struct PhysicsTrack {
    u8 pad_00[0x8];
    f32 startTime; /* 0x08 */
    f32 endTime; /* 0x0C */
} PhysicsTrack;

/* One contact of a collision (see CollisionInfo_GetOther for the other thing). */
typedef struct CollisionContact {
    f32 point[4];  /* 0x00: world space */
    f32 normal[4]; /* 0x10 */
} CollisionContact;

/* A collision record between two objects. */
typedef struct CollisionInfo {
    f32 point[4];  /* 0x00 */
    f32 normal[4]; /* 0x10 */
    u32 objectA; /* 0x20 */
    u32 objectB; /* 0x24 */
    struct Surface *surface; /* 0x28: what was hit, for the static world */
} CollisionInfo;

/* Where a destructible was placed in a world quadrant (FileStreaming spawns it from here). */
typedef struct DestructiblePlacement {
    f32 position[4];              /* 0x00 */
    f32 quaternion[4];            /* 0x10 */
    u8 pad_20[4];
    ThingModel *model;            /* 0x24 */
    f32 drawDistance;             /* 0x28: used when hasDrawDistance */
    struct PhysicalObject *thing; /* 0x2C: the destructible spawned for it */
    u32 mode;                     /* 0x30: see ActionDestructibleChangeMode */
    u8 hasDrawDistance;           /* 0x34 */
    s8 resetOnLoad;               /* 0x35: a broken (mode 3) one comes back enabled when its quadrant returns */
    u8 roundStartMode;            /* 0x36: mode saved at the round start (GameRules_ResetEntity) */
    u8 pad_37[5];
    f32 radius;                   /* 0x3C: bounding radius of a model drawn without a thing */
} DestructiblePlacement;

/* Argument block of ActionDestructibleChangeMode. */
typedef struct DestructibleAction {
    s32 mode;
    u32 count;
    DestructiblePlacement *entries[1]; /* 0x8 */
} DestructibleAction;

/* An oriented box (a pool slot of OBoxHolder), as returned by a thing's
   THING_VT_GET_ORIENTED_COLLISION getter for a box shape. */
typedef struct ThingBoundsData {
    u8 pad_00[0x10];
    f32 corners[8][4]; /* 0x10: the 8 box corners */
    u8 pad_90[0xD];
    s8 inUse;          /* 0x9D: handed out by OBoxHolder_Get */
    u8 pad_9E[0x2E];
    void *lastPoly;    /* 0xCC: terrain polygon it last hit (Collision.c) */
    f32 min[4];        /* 0xD0: world-space bounds of the corners */
    f32 max[4];        /* 0xE0 */
} ThingBoundsData;     /* 0xF0 */

/* A convex hull (a pool slot of OBoxHolder) built from a model's PhysicsHull. */
#define OCONVEX_HULL_MAX_VERTS 32
#define OCONVEX_HULL_MAX_FACES 16
typedef struct OConvexHull {
    f32 verts[OCONVEX_HULL_MAX_VERTS][4]; /* 0x000: world space */
    f32 planes[OCONVEX_HULL_MAX_FACES][4]; /* 0x200: world-space face planes */
    void *owner;       /* 0x300: NULL while the slot is free; the PhysicsHull once built */
    u8 pad304[0xC0];
    u32 unk3C4;        /* 0x3C4: cleared by BuildOConvexHullOffset */
    u32 unk3C8;        /* 0x3C8: cleared by BuildOConvexHullOffset */
    u8 isAlt;          /* 0x3CC: built for PHYSICS_SHAPE_HULL_ALT */
    u8 pad3CD[3];
    f32 center[4];     /* 0x3D0: world space */
} OConvexHull;         /* 0x3E0 */

/* Actions that change a spawned creature's state. */
enum CreatureActionMode {
    CREATURE_ACTION_RELEASE = 0,
    CREATURE_ACTION_ENABLE = 1,
    CREATURE_ACTION_DIE = 3,
    CREATURE_ACTION_RELEASE_ALT = 25,
    CREATURE_ACTION_ENABLE_AND_DIE = 26
};

typedef struct CreatureActionTarget {
    u8 pad_00[8];
    struct CreatureModeTarget *object; /* 0x08 */
} CreatureActionTarget;

typedef struct CreatureModeTarget {
    u8 pad_00[0x1C];
    void *creature; /* 0x1C */
    s32 mode;       /* 0x20 */
} CreatureModeTarget;

typedef struct CreatureActionList {
    s32 mode;                    /* 0x00 */
    u32 count;                   /* 0x04 */
    CreatureActionTarget target[1]; /* 0x08 */
} CreatureActionList;

/* EventSeq.jumpState: where EventSeq_Move goes after an entry */
enum EventSeqJump {
    EVENT_SEQ_NEXT = 0,         /* the next entry */
    EVENT_SEQ_PICK = 1,         /* a random entry of the random block */
    EVENT_SEQ_LEAVE_PICK = 2    /* back to the end of the random block */
};

/* A thing that plays a scripted event sequence (THING_KIND_EVENT_SEQ, see EventSeqParams). */
typedef struct EventSeq {
    f32 velocity[4];            /* 0x00 */
    f32 orientation[12];        /* 0x10: rotation rows, from the quaternion */
    f32 position[4];            /* 0x40 */
    f32 quaternion[4];          /* 0x50 */
    u8 pad_60[0x14];
    u32 flags;                  /* 0x74: THING_FLAG_* */
    u8 pad_78[8];
    u16 shapeType;              /* 0x80: THING_SHAPE_POINT */
    u8 pad_82[0x12];
    struct Player *player;      /* 0x94: whose it is; passed on to what it spawns */
    u8 pad_98[0x28];
    f32 spawnVector[4];         /* 0x0C0: EventSeqParams.zero, passed on to emitters it spawns */
    struct EventSeqList *list;  /* 0x0D0: the sequence being played */
    u32 index;                  /* 0x0D4: current entry */
    u32 loopStart;              /* 0x0D8: entry of the last loop start */
    u32 loopCount;              /* 0x0DC: times left to go back to loopStart */
    u32 delay;                  /* 0x0E0: ms to wait before the next entry */
    u32 pickCount;              /* 0x0E4: random picks left in the random block */
    u32 pickFirst;              /* 0x0E8: first entry of the random block */
    u32 pickSpan;               /* 0x0EC: its entries (up to the block end) */
    u8 jumpState;               /* 0x0F0: enum EventSeqJump */
    s8 cameraDistanceDirty;     /* 0x0F1: minCameraDistanceSq must be recomputed */
    u8 pad_F2[2];
    f32 minCameraDistanceSq;    /* 0x0F4: to the nearest active camera */
    f32 timeScale;              /* 0x0F8: speed-up per unit of its speed, 0 = none */
} EventSeq;

typedef struct EventSeqInitData {
    f32 rotation[4]; /* 0x00 */
    f32 velocity[4]; /* 0x10 */
    f32 position[4]; /* 0x20 */
    f32 angularVelocity[4]; /* 0x30 */
    u32 owner; /* 0x40 */
    u32 lifetimeBits; /* 0x44 */
    u32 pad_48;
} EventSeqInitData;

struct PhysicalObject {
    f32 velocity[4];        /* 0x000 */
    f32 orientation[12];    /* 0x010: rotation rows, see XformVecOrientation */
    f32 position[4];        /* 0x040 */
    f32 quaternion[4];      /* 0x050 */
    f32 separationVelocity[4]; /* 0x060: push out of other things, added to velocity for the frame */
    f32 radius;             /* 0x070: bounding radius */
    u32 flags;              /* 0x074 */
    s32 hitPoints;          /* 0x078 */
    s32 impactDamage;       /* 0x07C: damage it deals to what it hits */
    s16 shapeType;          /* 0x080: see Thing_GetDynamicMinMax */
    u8 slaveFlag;           /* 0x082: set when a slave is created (ThingManager_DARYL_CreateSlave) */
    u8 slaveGroup;          /* 0x083: compared with the group being initialised */
    u32 gridObject;          /* 0x084: spatial-grid entry */
    struct PhysicalObject *slaves; /* 0x088: head of the list of attached slave things */
    void **vtable;          /* 0x08C: [1] = release */
    DestructiblePlacement *placement; /* 0x090 */
    void *player;           /* 0x094: the player driving it, if any */
    u8 pad_098[8];
    struct PhysicalObject *listPrev; /* 0x0A0: ThingManager list links */
    struct PhysicalObject *listNext; /* 0x0A4 */
    u32 managerIndex;       /* 0x0A8: enum ThingKind, the manager list it belongs to */
    u8 pad_0AC[4];
    f32 attachViewDotLimit; /* 0x0B0 */
    void *attachData;       /* 0x0B4 */
    u8 pad_0B8[4];
    f32 attachViewDot;      /* 0x0BC */
    ThingModel *model;      /* 0x0C0 */
    f32 drawDistance;       /* 0x0C4: 0 = always drawn */
    s32 lifetime;           /* 0x0C8: ms left, see PhysicsInfo.lifetime */
    void *hullHolder;       /* 0x0CC: OConvexHullHolder_Get */
    void *boxHolder;        /* 0x0D0: OBoxHolder_Get */
    PhysicsTrack *track;    /* 0x0D4 */
    f32 trackSpeed;         /* 0x0D8: movers: animation playback rate */
    f32 trackTime;          /* 0x0DC */
    f32 trackQuaternion[4]; /* 0x0E0: movers: rotation of the current key, see Mover_DynamicRotation */
    f32 force[4];           /* 0x0F0: accumulated this frame */
    f32 torque[4];          /* 0x100: accumulated this frame */
    f32 angularMomentum[4]; /* 0x110: world space */
    f32 invInertia[3];      /* 0x120: body space, per axis */
    u8 pad_12C[4];
    f32 angularVelocity[4]; /* 0x130: world space, from angularMomentum * invInertia */
    u8 pad_140[0x60];
    f32 velocityDelta[3];    /* 0x1A0: per-frame position change */
    u32 pad_1AC;
    s32 microStepDuration;   /* 0x1B0 */
    u8 pad_1B4[0xC];
    f32 motionTime;          /* 0x1C0 */
    u8 pad_1C4[0x18];
    u32 slaveMask;           /* 0x1DC */
};

/* Creation parameters of a physical object (also read by Destructible_Init). */
/* Script-facing thing wrapper used by code-variable lookups. */
typedef struct ScriptThing {
    u8 pad_00[0x28];
    PhysicalObject *physicalObject; /* 0x28 */
} ScriptThing;

/* Script values stored on a model attached to a physical object. */
typedef struct CodeVariableModel {
    u8 pad_00[0x7C];
    u32 codeValue; /* 0x7C */
    u8 pad_80[0x14];
    u16 variables[8]; /* 0x94 */
} CodeVariableModel;

typedef struct PhysicalObjectParams {
    f32 position[4];        /* 0x00 */
    f32 velocity[4];        /* 0x10 */
    f32 angularVelocity[3]; /* 0x20: initial spin, world space */
    u8 pad_2C[4];
    f32 quaternion[4];      /* 0x30 */
    ThingModel *model;      /* 0x40 */
    u8 pad_44[4];
    f32 drawDistance;       /* 0x48: 0 = the model's own */
    u32 unk4C;
    s32 kind;               /* 0x50: enum PlacedObjectKind */
    f32 trackSpeed;         /* 0x54: movers */
    u8 pad_58[4];
    PhysicsTrack *track;    /* 0x5C: movers */
} PhysicalObjectParams;

/* PhysicalObjectParams.kind: what Destructible_Init makes of it. */
enum PlacedObjectKind {
    PLACED_KIND_DESTRUCTIBLE = 0,
    PLACED_KIND_MOVER = 1,
    PLACED_KIND_PHYSICAL_OBJECT = 2,
    PLACED_KIND_DRONE = 3
};

/* Thing flags (PhysicalObject.flags). */
enum ThingFlags {
    THING_FLAG_STATIC = 0x000001,        /* placed scenery: never tested against the terrain */
    THING_FLAG_NO_COLLIDE = 0x000002,    /* skipped by thing and terrain collision (set on release) */
    THING_FLAG_DYNAMIC = 0x000004,       /* moved and collided by the sub-tick physics */
    THING_FLAG_FROZEN = 0x000008,        /* no forces or rotation; others treat it as static ground */
    THING_FLAG_ROTATION_VALID = 0x000010, /* movers: orientation matches trackQuaternion */
    THING_FLAG_STUCK = 0x000040,         /* a collision it could not get out of: it stops for the frame */
    THING_FLAG_TRANSLATED = 0x000080,    /* its position changed this sub-tick */
    THING_FLAG_MOVED = 0x000100,         /* moved this frame */
    THING_FLAG_BOX_DIRTY = 0x000180,     /* the oriented box must be rebuilt */
    THING_FLAG_RELEASED = 0x000200,
    THING_FLAG_IN_FORCE_BOX = 0x000400,  /* inside a force box last frame (Thing_CollideWithForceBoxes) */
    THING_FLAG_TELEPORTED = 0x000800,    /* went through a teleporter last frame */
    THING_FLAG_FREE = 0x001000,
    THING_FLAG_RESTING = 0x002000,       /* pushed out of the ground: it takes no share of a push */
    THING_FLAG_TRACK_PAUSED = 0x004000,  /* movers: hold the track animation */
    THING_FLAG_SUBSTEP_DONE = 0x008000,  /* already tested in this sub-tick */
    THING_FLAG_PUSHED = 0x010000,        /* pushed apart this frame: its separationVelocity is kept */
    THING_FLAG_NO_THING_COLLIDE = 0x020000, /* tested against the terrain only */
    THING_FLAG_NO_TERRAIN = 0x040000,    /* not tested against the terrain */
    THING_FLAG_NO_PRE_MOVE = 0x080000,   /* its PreMove is not called */
    THING_FLAG_CAN_SETTLE = 0x100000,    /* turns into debris once it comes to rest on static ground */
    THING_FLAG_DISABLED = 0x200000,
    THING_FLAG_SLAVE_WORLD_SPACE = 0x400000, /* a slave that moves in world space, not its master's */
    THING_FLAG_ANCHORED = 0x4000000,     /* immovable: a hit pushes only the other thing */
    THING_FLAG_IMMORTAL = 0x10000000,    /* no lifetime: it never breaks by itself */
    THING_FLAG_SLAVE = 0x20000000,       /* made by ThingManager_DARYL_CreateSlave */
    THING_FLAG_SOLID = 0x40000000,       /* collided with even though it is not dynamic */
    THING_FLAG_INACTIVE_MASK = THING_FLAG_FREE | THING_FLAG_DISABLED
};

#define THING_MANAGER_ITEMS_OFFSET 0x3D740
#define THING_MANAGER_ITEM_STRIDE 0xF0
#define THING_MANAGER_MAX_ITEMS 96
/* Car slots: 8 PhysicalObjects starting at 0x60310 in g_thingManager. */
#define THING_MANAGER_CARS_OFFSET 0x60310
#define THING_MANAGER_CAR_STRIDE 0x5A0
#define THING_MANAGER_MAX_CARS 8

#endif
