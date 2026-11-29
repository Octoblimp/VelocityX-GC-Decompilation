/* Projectiles (bullets, missiles): things that fly along their velocity and spawn effects. */
#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "common.h"
#include "colorkey.h"

/* ProjectileType.trailMode: how a projectile accumulates distance for its trail effect. */
enum ProjectileTrailMode {
    PROJECTILE_TRAIL_NONE = 0,
    PROJECTILE_TRAIL_TIME = 1,    /* distance grows with time */
    PROJECTILE_TRAIL_TRAVEL = 2   /* distance grows with the length actually moved */
};

/* ProjectileType.drawMode */
enum ProjectileDrawMode {
    PROJECTILE_DRAW_GEOMETRY = 0,
    PROJECTILE_DRAW_SPRITE = 1
};

/* Thing.slaveGroup of projectiles (and their hit effects) stuck to something. */
#define SLAVE_GROUP_STUCK 0xEF

/* ProjectileType.hitMode: what a projectile does when it hits something. */
enum ProjectileHitMode {
    PROJECTILE_HIT_EXPLODE = 0,           /* spawn the hit effect and a bullet hole, then die */
    PROJECTILE_HIT_BOUNCE = 1,            /* get pushed back out along the hit normal */
    PROJECTILE_HIT_NOTHING = 2,
    PROJECTILE_HIT_EXPLODE_UNGRIDDED = 3, /* as EXPLODE, but not added to the collision grid */
    PROJECTILE_HIT_BOUNCE_UNGRIDDED = 4,
    PROJECTILE_HIT_NOTHING_NO_COLLIDE = 5,
    PROJECTILE_HIT_STICK = 6              /* becomes a slave of what it hit */
};

/* ProjectileType.guidance */
enum ProjectileGuidance {
    PROJECTILE_GUIDANCE_NONE = 0,
    PROJECTILE_GUIDANCE_SMART = 1,  /* SmartProjectileA: steers toward a target */
    PROJECTILE_GUIDANCE_SMART2 = 2,
    PROJECTILE_GUIDANCE_AIM_Y = 3   /* aims once at the nearest car in front when fired */
};

/* ProjectileType.holeOrientation: how the hit effect is oriented. */
enum ProjectileHoleOrientation {
    PROJECTILE_HOLE_AS_FIRED = 0,     /* the projectile's own orientation */
    PROJECTILE_HOLE_ALONG_NORMAL = 1, /* turned to the hit normal */
    PROJECTILE_HOLE_HALF_TURNED = 2   /* turned partly toward the hit normal */
};

/* Projectile flags (Projectile.flags), on top of the generic thing flags. */
#define PROJECTILE_FLAG_REMOVE 0x40      /* hit too often; skip further collisions */
#define PROJECTILE_FLAG_TINTED 0x4000    /* draw with the colour key's colour */
#define PROJECTILE_FLAG_STUCK 0x80000    /* stuck to the static world */

/* Most collisions a projectile resolves before it gives up (PROJECTILE_FLAG_REMOVE). */
#define PROJECTILE_MAX_HITS 8

/* Settings for steering projectiles (ProjectileType.smart). */
typedef struct SmartProjectileParams {
    u8 pad_00;
    u8 seekBehind;       /* 0x01: nonzero flips the seeker's forward axis */
    u16 armDelayMs;      /* 0x02: no steering until this has run out */
    f32 maxTurnRate;     /* 0x04: cap on the turn rates */
    f32 turnAccel;       /* 0x08: turn acceleration toward a far target */
    f32 turnDecel;       /* 0x0C: turn acceleration when turning back */
    f32 closeRange;      /* 0x10: within this, steer proportionally */
    f32 closeTurnGain;   /* 0x14 */
    u8 pad_18[4];
    f32 maxTargetAngle;  /* 0x1C: half-width of the seeker cone */
    f32 minTargetRange;  /* 0x20 */
} SmartProjectileParams;

/* Shared description of a kind of projectile. */
typedef struct ProjectileType {
    u8 drawEnabled;     /* 0x00: 1 = draw it */
    u8 drawMode;        /* 0x01: 0 = 3D geometry, 1 = billboard sprite */
    u8 pad_02;
    u8 hitMode;         /* 0x03: enum ProjectileHitMode */
    u8 trailMode;       /* 0x04: enum ProjectileTrailMode */
    u8 guidance;        /* 0x05: enum ProjectileGuidance */
    u8 pad_06;
    u8 attachToCar;     /* 0x07: proximity hits spawn a slave on the car instead of a free thing */
    u8 holeOrientation; /* 0x08: enum ProjectileHoleOrientation */
    u8 pad_09[3];
    f32 *trailSpacing;  /* 0x0C: random range (base, spread) */
    void *geometry;     /* 0x10: model drawn in mode 0 */
    u32 lifetimeMs;     /* 0x14: random range (base, spread) */
    u32 lifetimeSpread; /* 0x18 */
    u32 damage;         /* 0x1C: random range (base, spread) */
    u32 damageSpread;   /* 0x20 */
    u8 pad_24[8];
    f32 mass;           /* 0x2C */
    f32 impactImpulse;  /* 0x30: impulse given to the thing that fired it */
    f32 proximityRadius; /* 0x34: nonzero = run proximity detection */
    s32 proximityIntervalMs; /* 0x38 */
    u8 pad_3C[4];
    f32 thrustSpeed;    /* 0x40: speed added along the heading each frame (0 = none) */
    f32 maxSpeed;       /* 0x44: velocity is rescaled when its magnitude exceeds this */
    u8 pad_48[4];
    f32 decalSize;      /* 0x4C: bullet hole size, random range (base, spread) */
    f32 decalSizeSpread; /* 0x50 */
    s32 decalAngle;     /* 0x54: bullet hole rotation, random range (base, spread) */
    s32 decalAngleSpread; /* 0x58 */
    u32 decal;          /* 0x5C: bullet hole texture, 0 = none */
    u8 *spriteFrame;    /* 0x60: points at the sprite frame index (mode 1) */
    u32 lensFlare;      /* 0x64 */
    void *light;        /* 0x68: light type, NULL = none */
    u8 pad_6C[4];
    u32 trailEffect;    /* 0x70: thing type spawned along the path, 0 = none */
    u32 hitEffect;      /* 0x74: thing type spawned on a hit, 0 = none */
    u32 deathEffect;    /* 0x78: thing type spawned when the lifetime runs out, 0 = none */
    u8 pad_7C[0x10];
    ScaleKeyList scaleKeys; /* 0x8C */
    ColorKeyList colorKeys; /* 0x94 */
    u8 slaves[8];       /* 0x9C: slaves made with it (Thing_InitAllSlavesNow) */
    f32 *spread;        /* 0xA4: random ranges, 3 for the aim then 3 for the spin */
    SmartProjectileParams *smart; /* 0xA8 */
    u32 *decalColor;    /* 0xAC */
} ProjectileType;

/* Spawn parameters for a projectile (ThingManager_DARYL_CreateThing). */
typedef struct ProjectileSpawnParams {
    f32 position[4];       /* 0x00 */
    f32 velocity[4];       /* 0x10 */
    f32 verticalSpeed;     /* 0x20 */
    f32 quaternion[4];     /* 0x24 */
    ProjectileType *type;  /* 0x34 */
    struct Player *owner;  /* 0x38: the player that fired it */
} ProjectileSpawnParams;

typedef struct Projectile {
    f32 velocity[4];       /* 0x00 */
    f32 orientation[2][4]; /* 0x10: matrix built from the quaternion (heading is its third row) */
    f32 heading[4];        /* 0x30: forward direction */
    f32 position[4];       /* 0x40 */
    f32 quaternion[4];     /* 0x50 */
    u8 pad_60[0x10];
    f32 radius;            /* 0x70 */
    u32 flags;             /* 0x74: THING_FLAG_* and PROJECTILE_FLAG_* */
    s32 health;            /* 0x78 */
    s32 damage;            /* 0x7C */
    s16 shapeType;         /* 0x80: enum ThingShape */
    u8 pad_82;
    u8 slaveGroup;         /* 0x83 */
    void *gridObject;      /* 0x84 */
    void *slaves;          /* 0x88 */
    void *vtable;          /* 0x8C */
    u8 pad_90[4];
    struct Player *owner;  /* 0x94: the player that fired it */
    u8 pad_98[0x18];
    f32 spinAxis[4];       /* 0xB0: axis the projectile spins about */
    ScaleKeyState scaleState; /* 0xC0: output of ExtractScaleKey */
    ColorKeyState colorState; /* 0xF0: output of ExtractColorKey */
    ProjectileType *type;  /* 0x120 */
    s32 lifetimeMs;        /* 0x124: ms left */
    f32 trailDistance;     /* 0x128: distance since the last trail effect */
    f32 trailSpacing;      /* 0x12C: distance between trail effects */
    s32 lensFlare;         /* 0x130 */
    s32 light;             /* 0x134 */
    s32 unk138;            /* 0x138: set to -1 on init */
    f32 spinRate;          /* 0x13C: spin angle per second */
    f32 keyTimeScale;      /* 0x140: scales the key time step */
    s32 proximityTimerMs;  /* 0x144: ms to the next proximity check */
    f32 verticalSpeed;     /* 0x148: added to position y per second */
    struct PhysicalObject *homingTarget; /* 0x14C: what it steers toward, NULL = none */
    f32 spinRateA;         /* 0x150: spin rate about the orientation's first axis (SmartProjectileA) */
    f32 spinRateB;         /* 0x154 */
    f32 spinRateC;         /* 0x158 */
    u16 hitCount;          /* 0x15C: collisions resolved this frame */
    s16 armTimerMs;        /* 0x15E: SmartProjectileParams.armDelayMs counting down */
    u32 collisionFlags;    /* 0x160: collision state flags */
} Projectile;

#endif
