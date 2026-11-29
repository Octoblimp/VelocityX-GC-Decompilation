#ifndef COLLISION_H
#define COLLISION_H

#include "common.h"

/* Where a ray or a moving box hit something. */

/* RayHit.contact, for box tests (OBoxCollision.c) */
#define CONTACT_NONE    0
#define CONTACT_FACE_A  1    /* a corner of the other shape on a face of box A */
#define CONTACT_FACE_B  2    /* a corner of box A on a face of box B */
#define CONTACT_EDGE    3    /* edge on edge */
#define CONTACT_CORNER  0xFE /* a box corner on the terrain (Collision.c OBoxHitsBSP) */
#define CONTACT_RESTING 0xFF /* already touching at the start */

typedef struct RayHit {
    f32 point[4];       /* 0x00 */
    f32 normal[4];      /* 0x10 */
    u32 unk20[2];       /* 0x20: cleared for a terrain corner hit */
    s32 surfaceId;      /* 0x28 */
    u8 pad2C[4];
    f32 surfaceVelocity[4]; /* 0x30: velocity of the thing hit (CarA_CollideWithRay) */
    u8 contact;         /* 0x40 CONTACT_* */
    u8 pad41[0xF];
} RayHit;               /* 0x50 */

/* The sound a surface makes under rolling wheels (Surface.rollSound). */
typedef struct SurfaceSound {
    u8 pad_00[0x14];
    u32 sound;          /* 0x14 */
} SurfaceSound;

/* Surface.kind */
#define SURFACE_NO_SKIDS  1     /* leaves no skid marks */
#define SURFACE_OWN_SKIDS 2     /* has its own skid mark colour and texture */

/* Surface.decalMode */
#define SURFACE_DECAL_ROTATED 0 /* bullet holes turned to the hit normal */
#define SURFACE_DECAL_NONE_1  1 /* no bullet holes */
#define SURFACE_DECAL_NONE_2  2

/* The material of the ground a ray hit, with the effects wheels make on it. */
typedef struct Surface {
    u8 kind;            /* 0x00: SURFACE_* */
    u8 decalMode;       /* 0x01: SURFACE_DECAL_*: how bullet holes are placed */
    u16 skidLife;       /* 0x02: skid mark lifetime on this surface (x16 ms) */
    f32 unk04;
    f32 unk08;
    f32 unk0C;
    f32 unk10;
    f32 grip;           /* 0x14 */
    f32 bounce;         /* 0x18: restitution of impacts (PhysicalObject) */
    f32 spinEffectRate; /* 0x1C: ms between spin effects, times the wheel speed */
    f32 dustRate;       /* 0x20 */
    f32 unk24;
    f32 unk28;
    u32 *skidColor;     /* 0x2C */
    u32 spinEffect;     /* 0x30: effect thing spawned by a spinning wheel */
    void *dustParticle; /* 0x34: particle kicked up by a loaded, sliding wheel */
    u8 pad_38[4];
    SurfaceSound *rollSound; /* 0x3C */
    u32 slideEffect;    /* 0x40: effect thing spawned by a sliding wheel */
    u8 pad_44[0x10];
} Surface;              /* 0x54 */

/* A 16-byte aligned vector (the alignment sets where it sits on the stack). */
typedef struct Vec4A {
    f32 x, y, z, w;
} __attribute__((aligned(16))) Vec4A;

/* RayHit as the wheel code (CarA, Drone) sees it: what RayHitsTerrainAndObjects fills in. */
typedef struct SurfaceRayHit {
    Vec4A point;        /* 0x00 */
    Vec4A normal;       /* 0x10 */
    u8 pad_20[8];
    Surface *surface;   /* 0x28 */
    u8 pad_2C[4];
    f32 surfaceVelocity[4]; /* 0x30: velocity of the thing hit */
    u8 pad_40[0x10];
} SurfaceRayHit;        /* 0x50 */

#define SHAPE_BOX     0
#define SHAPE_UNKNOWN 1
#define SHAPE_SPHERES 7

typedef struct Sphere {
    f32 center[4];
    f32 radius;         /* 0x10 */
    u8 pad14[0xC];
} Sphere;               /* 0x20 */

typedef struct SphereList {
    u32 count;
    Sphere *spheres;
} SphereList;

/* The collision shape of a physical object. */
typedef struct CollisionShape {
    u8 pad00[0x10];
    u8 kind;            /* 0x10 SHAPE_* */
    u8 pad11[0x1F];
    s32 surfaceId;      /* 0x30 */
    u8 pad34[0x10];
    void *data;         /* 0x44 SHAPE_BOX: f32 bounds[8] (min, max); SHAPE_SPHERES: SphereList */
} CollisionShape;

extern const f32 kRayZero;
extern const f32 kRayOne;
extern const f32 kRayEpsilon;

f32 RayBoxTest(f32 *origin, f32 *dir, f32 *bounds, f32 *outHit, f32 maxT);
f32 RaySphereTest(f32 *origin, f32 *dir, f32 *center, RayHit *hit, f32 radius, f32 maxT);
f32 PhysicalProperties_CollideWithRay(CollisionShape *shape, f32 *xform, f32 *origin, f32 *dir,
                                      RayHit *hit, f32 maxT);

/* One axis of a swept separating-axis test: an interval moving at speed along the axis,
   against a fixed one (CollisionTriCache.c). */
typedef struct SweptAxisInfo {
    f32 speed;
    f32 movingMin;
    f32 movingMax;
    f32 fixedMin;
    f32 fixedMax;
    f32 tEnter;     /* the time span in which the shapes overlap on every axis so far */
    f32 tExit;
} SweptAxisInfo;

/* Collision_ProcessDividingAxis */
#define SWEPT_MISS       0
#define SWEPT_OVERLAP    1
#define SWEPT_FROM_ABOVE 2 /* this axis set tEnter, the moving interval coming down onto the fixed one */
#define SWEPT_FROM_BELOW 3 /* ... coming up */

s32 Collision_ProcessDividingAxis(SweptAxisInfo *info);

/* The cache of recent box-on-segment contacts (CollisionTriCache.c). */
void CollisionTriCache_Clear(void);
void CollisionTriCache_Heartbeat(void);
s32 CollisionTriCache_Get(u32 idA, u32 idB, f32 *point, f32 *normal);
void CollisionTriCache_Set(u32 idA, u32 idB, f32 *point, f32 *normal);

#endif
