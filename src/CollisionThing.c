/* CollisionThing: collision between things - the oriented box / convex hull pools, ray tests
   against boxes, spheres and objects, and oriented box against oriented box. */

#include "common.h"
#include "physical_object.h"
#include "collision.h"
#include "math3d.h"
#include "thing.h"
#include "Plane.h"
#include "TimeHandler.h"
#include "oriented_box.h"

/* A three-float vector, as PSVEC uses them. */
typedef struct Vec3 {
    f32 x, y, z;
} Vec3;

void PSVECSubtract(f32 *a, f32 *b, f32 *a_b);
f32 PSVECDotProduct(f32 *a, f32 *b);
void PSVECCrossProduct(f32 *a, f32 *b, f32 *axb);
f32 PSVECSquareMag(f32 *v);
void PSVECNormalize(f32 *src, f32 *unit);
f32 PSVECSquareDistance(f32 *a, f32 *b);

/* OBoxHolder: fixed pools of oriented boxes and convex hulls handed out to physical objects. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on


#define OBOX_POOL_SIZE   0x200
#define HULL_POOL_SIZE   8

/* One oriented-box pool slot. */
typedef ThingBoundsData OBoxSlot;

static OConvexHull g_aOConvexHull[HULL_POOL_SIZE];
static OBoxSlot g_aOBox[OBOX_POOL_SIZE];

void Dprintf(void *, ...);

void OConvexHullHolder_Init(void) {
    g_aOConvexHull[7].owner = g_aOConvexHull[6].owner = g_aOConvexHull[5].owner = g_aOConvexHull[4].owner =
        g_aOConvexHull[3].owner = g_aOConvexHull[2].owner = g_aOConvexHull[1].owner = g_aOConvexHull[0].owner = 0;
}

/* Hands out the first free hull and gives it to owner; NULL when all are in use. */
void *OConvexHullHolder_Get(void *owner) {
    s32 i;
    OConvexHull *hull = g_aOConvexHull;

    for (i = 0; i < HULL_POOL_SIZE; hull++, i++) {
        if (hull->owner == NULL) {
            g_aOConvexHull[i].owner = owner;
            return &g_aOConvexHull[i];
        }
    }
    Dprintf("OUT OF CONVEX HULLS!!!!\n");
    return NULL;
}

void OConvexHullHolder_Release(OConvexHull *hull) {
    if (hull != NULL) {
        hull->owner = NULL;
    }
}

void OBoxHolder_Init(void) {
    int i;

    Dprintf("OBOXHOLDER: %x\n", g_aOBox);
    for (i = 0; i < OBOX_POOL_SIZE; i++) {
        g_aOBox[i].inUse = 0;
    }
}

/* Hands out the first unused box; NULL (with a log message) when the pool is full. */
void *OBoxHolder_Get(void) {
    s32 i;
    OBoxSlot *slot;

    for (i = 0, slot = g_aOBox; i < OBOX_POOL_SIZE; slot++, i++) {
        if (!slot->inUse) {
            g_aOBox[i].inUse = 1;
            return &g_aOBox[i];
        }
    }
    Dprintf("OUT OF OBOXES!!!!\n");
    return NULL;
}

void OBoxHolder_Release(OBoxSlot *slot) {
    if (slot != NULL) {
        slot->inUse = 0;
    }
}

/* Ray tests against boxes, spheres and the collision shapes of physical objects. */

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

/* A BSP node: a plane, and what lies on each side of it. */
typedef struct BSPNode {
    f32 normal[3];
    f32 d;              /* plane distance */
    u32 links[4];       /* 0x10 */
} BSPNode;

/* What BSPN0_CollideWithSegment reports: the plane that was hit. */
typedef struct BSPPlane {
    f32 normal[3];
    f32 d;
} BSPPlane;

/* A box as a BSP of its six faces. */
typedef struct BSPBox {
    BSPNode faces[6];   /* +x, +y, +z, -x, -y, -z */
} BSPBox;

/* Left unprototyped: RayBoxTest passes it an extra argument. */
BSPPlane *BSPN0_CollideWithSegment();

/* The unit box; the plane distances are filled in for each test. */
const BSPBox s_unitBox = {
    {
        { { 1.0f, 0.0f, 0.0f }, 0.0f, { 0x02000001, 0, 0, 0 } },
        { { 0.0f, 1.0f, 0.0f }, 0.0f, { 0x02000001, 0, 0, 0 } },
        { { 0.0f, 0.0f, 1.0f }, 0.0f, { 0x02000001, 0, 0, 0 } },
        { { -1.0f, 0.0f, 0.0f }, 0.0f, { 0x02000001, 0, 0, 0 } },
        { { 0.0f, -1.0f, 0.0f }, 0.0f, { 0x02000001, 0, 0, 0 } },
        { { 0.0f, 0.0f, -1.0f }, 0.0f, { 0, 0, 0, 0 } },
    }
};

/* Casts the ray origin + t * dir, t up to maxT, at the box bounds (min, max). Returns where it
   stops, and when it hits and outHit is given, the point hit followed by the plane. */
f32 RayBoxTest(f32 *origin, f32 *dir, f32 *bounds, f32 *outHit, f32 maxT) {
    f32 t = maxT;
    BSPBox box __attribute__((aligned(16))) = s_unitBox;
    f32 end[4];
    f32 end2[4];
    BSPPlane *plane;
    f32 dist;

    box.faces[0].d = -bounds[4];
    box.faces[1].d = -bounds[5];
    box.faces[2].d = -bounds[6];
    box.faces[3].d = bounds[0];
    box.faces[4].d = bounds[1];
    box.faces[5].d = bounds[2];
    end2[0] = end[0] = maxT * dir[0] + origin[0];
    end2[1] = end[1] = maxT * dir[1] + origin[1];
    end2[2] = end[2] = maxT * dir[2] + origin[2];
    plane = BSPN0_CollideWithSegment(&box, 0, origin, end, maxT);
    if (plane != NULL) {
        dist = Distance_Plane((f32 *)plane, origin);
        t *= dist / (dist - Distance_Plane((f32 *)plane, end2));
        if (outHit != NULL) {
            outHit[0] = dir[0] * t + origin[0];
            outHit[1] = dir[1] * t + origin[1];
            outHit[2] = dir[2] * t + origin[2];
            *(BSPPlane *)(outHit + 4) = *plane;
        }
    }
    return t;
}

/* The normal of the sphere at the point hit; the normal follows the point (RayHit). */
static inline void RaySphereTest_SetNormal(f32 *point, f32 *center) {
    f32 lenSq;

    PSVECSubtract(point, center, (point + 4));
    lenSq = PSVECSquareMag((point + 4));
    if (lenSq) {
        PSVECNormalize((point + 4), (point + 4));
    }
}

/* Casts the ray origin + t * dir, t up to maxT, at a sphere. Returns where it stops, and
   fills in hit (point and normal) when it hits and hit is given. */
f32 RaySphereTest(f32 *origin, f32 *dir, f32 *center, RayHit *hit, f32 radius, f32 maxT) {
    Vec3 endPoint __attribute__((aligned(16)));
    Vec3 seg __attribute__((aligned(16)));
    Vec3 toCenter __attribute__((aligned(16)));
    Vec3 endToCenter __attribute__((aligned(16)));
    Vec3 cross __attribute__((aligned(16)));
    Vec3 unitSeg __attribute__((aligned(16)));
    f32 *end = &endPoint.x;
    f32 radiusSq;
    f32 t;
    f32 lenSq;
    f32 distSq;
    f32 len;

    radiusSq = radius * radius;
    PSVECSubtract(center, origin, &toCenter.x);
    if (PSVECSquareMag(&toCenter.x) < radiusSq) {
        /* starts inside */
        if (hit != NULL) {
            *(Vec4 *)hit->point = *(Vec4 *)origin;
            RaySphereTest_SetNormal(hit->point, center);
        }
        return 0.0f;
    }
    end[0] = dir[0] * maxT + origin[0];
    end[1] = dir[1] * maxT + origin[1];
    end[2] = dir[2] * maxT + origin[2];
    PSVECSubtract(end, origin, &seg.x);
    if (PSVECDotProduct(&seg.x, &toCenter.x) < 0.0f) {
        return maxT; /* heading away */
    }
    PSVECSubtract(center, end, &endToCenter.x);
    if (PSVECDotProduct(&seg.x, &endToCenter.x) > 0.0f) {
        if (PSVECSquareMag(&endToCenter.x) > radiusSq) {
            return maxT; /* stops short */
        }
    }
    /* the squared distance of the centre from the line, times lenSq */
    PSVECCrossProduct(&seg.x, &toCenter.x, &cross.x);
    distSq = (cross.z * cross.z) + ((cross.x * cross.x) + (cross.y * cross.y));
    lenSq = (seg.z * seg.z) + ((seg.x * seg.x) + (seg.y * seg.y));
    if (distSq > radiusSq * lenSq) {
        return maxT; /* passes by */
    }
    if (PSVECDotProduct(&seg.x, &endToCenter.x) > 0.0f) {
        if (PSVECSquareDistance(end, center) > radiusSq) {
            return maxT;
        }
    }
    distSq = Sqrt(radiusSq - (distSq / lenSq)); /* half the chord */
    len = MagnitudeVector(&seg.x);
    lenSq = 1.0f / len;
    unitSeg.x = seg.x * lenSq;
    unitSeg.y = seg.y * lenSq;
    unitSeg.z = seg.z * lenSq;
    t = lenSq * (maxT * (PSVECDotProduct(&unitSeg.x, &toCenter.x) - distSq));
    if (len < 1e-9f) {
        return maxT;
    }
    if (hit != NULL) {
        hit->point[0] = t * dir[0] + origin[0];
        hit->point[1] = t * dir[1] + origin[1];
        hit->point[2] = t * dir[2] + origin[2];
        RaySphereTest_SetNormal(hit->point, center);
    }
    return t;
}

/* Casts the ray origin + t * dir, t up to maxT, at a physical object's collision shape, xform
   being the object's transform. Returns where it stops, and fills in hit when it hits and hit
   is given. */
f32 PhysicalProperties_CollideWithRay(CollisionShape *shape, f32 *xform, f32 *origin, f32 *dir,
                                      RayHit *hit, f32 maxT) {
    f32 t = maxT;
    BSPBox box __attribute__((aligned(16)));
    RayHit boxHit;
    RayHit unknownHit;
    f32 localDir[4];
    f32 localOrigin[4];
    f32 unknownDir[4];
    f32 unknownOrigin[4];
    f32 center[4];
    f32 end2[4];
    f32 end[4];
    f32 *bounds;
    BSPPlane *plane;
    f32 boxT;
    f32 dist;
    s32 offset;
    SphereList *list;
    u32 i;
    Sphere *sphere;

    switch (shape->kind) {
    case SHAPE_BOX:
        /* RayBoxTest, in the object's space */
        bounds = shape->data;
        InverseXformVec(xform, origin, localOrigin);
        InverseXformVecOrientation(xform, dir, localDir);
        boxT = maxT;
        box = s_unitBox;
        box.faces[0].d = -bounds[4];
        box.faces[1].d = -bounds[5];
        box.faces[2].d = -bounds[6];
        box.faces[3].d = bounds[0];
        box.faces[4].d = bounds[1];
        box.faces[5].d = bounds[2];
        end2[0] = end[0] = maxT * localDir[0] + localOrigin[0];
        end2[1] = end[1] = maxT * localDir[1] + localOrigin[1];
        end2[2] = end[2] = maxT * localDir[2] + localOrigin[2];
        plane = BSPN0_CollideWithSegment(&box, 0, localOrigin, end);
        if (plane != NULL) {
            dist = Distance_Plane((f32 *)plane, localOrigin);
            boxT *= dist / (dist - Distance_Plane((f32 *)plane, end2));
            boxHit.point[0] = localDir[0] * boxT + localOrigin[0];
            boxHit.point[1] = localDir[1] * boxT + localOrigin[1];
            boxHit.point[2] = localDir[2] * boxT + localOrigin[2];
            *(BSPPlane *)boxHit.normal = *plane;
        }
        t = boxT;
        if (hit != NULL && boxT < maxT) {
            XformVec(xform, boxHit.point, hit->point);
            XformVecOrientation(xform, boxHit.normal, hit->normal);
            hit->surfaceId = shape->surfaceId;
        }
        break;
    case SHAPE_UNKNOWN:
        /* never hits */
        InverseXformVec(xform, origin, unknownOrigin);
        InverseXformVecOrientation(xform, dir, unknownDir);
        if (hit != NULL && t < maxT) {
            XformVec(xform, unknownHit.point, hit->point);
            XformVecOrientation(xform, unknownHit.normal, hit->normal);
            hit->surfaceId = shape->surfaceId;
        }
        break;
    case SHAPE_SPHERES:
        list = shape->data;
        for (i = 0, offset = 0; i < list->count; i++) {
            sphere = (Sphere *)((u8 *)list->spheres + offset);
            XformVec(xform, sphere->center, center);
            boxT = RaySphereTest(origin, dir, center, hit, sphere->radius, t);
            if (hit != NULL && boxT < t) {
                t = boxT;
                hit->surfaceId = shape->surfaceId;
            }
            offset += sizeof(Sphere);
        }
        break;
    }
    return t;
}

/* Shared with OBoxCollision. */

/* Collision between oriented boxes, and between a box and a line segment, by separating-axis
   tests. The swept tests find when two moving shapes first touch; the zero-time ones whether
   they overlap now, and along which axis they overlap least. */

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

/* The SDK's paired-single vector functions, here on f32[4] vectors. */

u8 FloatsEqual(f32 a, f32 b, f32 epsilon);
f32 _fabs(f32 x);

s8 OBoxHitsSegmentZeroTime(OrientedBox *box, f32 seg[2][4], RayHit *hit);

#define BOX_CACHE_SIZE    4
#define BOX_CACHE_MAX_AGE 1000  /* ms unused before a slot is freed */
#define BOX_CACHE_UNUSED  99999

/* A vector copied as four words. Corners are copied as ((CachedVec *)box->corners)[i]: copying
   from box->corners[i] works out the address differently and does not match. Likewise an edge
   of a box is reached through a view of the box shifted by the axis, view->axes[0] being
   box->axes[axis], because indexing box->axes directly does not match. */
typedef struct CachedVec {
    s32 w[4];
} CachedVec;

/* The contact last found between two boxes, kept to fall back on when they are found already
   touching. A slot is in use while boxA is nonzero. */
typedef struct OBoxPair {
    CachedVec point;    /* 0x00 */
    CachedVec normal;   /* 0x10 pointing at box A */
    u32 boxA;           /* 0x20 */
    u32 boxB;           /* 0x24 */
    u32 ageMs;          /* 0x28 */
    u8 pad2C[4];
} OBoxPair;             /* 0x30 */

OBoxPair g_aCollisionPairCache[BOX_CACHE_SIZE];

/* Empties the box pair cache. */
void CollisionPairCache_Clear(void) {
    g_aCollisionPairCache[0].boxB = 0;
    g_aCollisionPairCache[0].boxA = 0;
    g_aCollisionPairCache[0].ageMs = BOX_CACHE_UNUSED;
    g_aCollisionPairCache[1].boxB = 0;
    g_aCollisionPairCache[1].boxA = 0;
    g_aCollisionPairCache[1].ageMs = BOX_CACHE_UNUSED;
    g_aCollisionPairCache[2].boxB = 0;
    g_aCollisionPairCache[2].boxA = 0;
    g_aCollisionPairCache[2].ageMs = BOX_CACHE_UNUSED;
    g_aCollisionPairCache[3].boxB = 0;
    g_aCollisionPairCache[3].boxA = 0;
    g_aCollisionPairCache[3].ageMs = BOX_CACHE_UNUSED;
}

/* Ages the slots in use by the frame time, and frees the ones that have gone unused too long. */
void CollisionPairCache_Heartbeat(void) {
    s32 i;
    u32 zero = 0;
    u32 unused = BOX_CACHE_UNUSED;
    OBoxPair *pair = g_aCollisionPairCache;
    u32 deltaMs = g_iDeltaTimeMS[0];

    for (i = 0; i < BOX_CACHE_SIZE; i++, pair++) {
        if (pair->boxA != 0) {
            pair->ageMs += deltaMs;
        }
        if (pair->ageMs > BOX_CACHE_MAX_AGE) {
            pair->boxB = zero;
            pair->boxA = zero;
            pair->ageMs = unused;
        }
    }
}

/* Stores the contact point and normal for the boxes (boxA, boxB): in the pair's own slot if it
   has one, either way round (the normal turned round to match), else in the first free slot,
   else in the slot unused the longest. */
void OBoxCache_Set(u32 boxA, u32 boxB, f32 *point, f32 *normal) {
    OBoxPair *pairs;
    OBoxPair *pair;
    u32 first;
    s32 i;
    u32 oldestAge;
    s32 slot;

    pairs = g_aCollisionPairCache;
    oldestAge = 0;
    slot = 0;
    pair = pairs;
    for (i = 0; i < BOX_CACHE_SIZE; pair++, i++) {
        first = pair->boxA;
        if (boxA == first && boxB == pair->boxB) {
            g_aCollisionPairCache[i].ageMs = 0;
            g_aCollisionPairCache[i].normal = *(CachedVec *)normal;
            g_aCollisionPairCache[i].point = *(CachedVec *)point;
            return;
        }
        if (boxB == first && boxA == pair->boxB) {
            g_aCollisionPairCache[i].ageMs = 0;
            ((f32 *)&g_aCollisionPairCache[i].normal)[0] = -normal[0];
            ((f32 *)&g_aCollisionPairCache[i].normal)[1] = -normal[1];
            ((f32 *)&g_aCollisionPairCache[i].normal)[2] = -normal[2];
            g_aCollisionPairCache[i].point = *(CachedVec *)point;
            return;
        }
    }
    for (i = 0; i < BOX_CACHE_SIZE; i++, pairs++) {
        if (pairs->boxA == 0) {
            slot = i;
            break;
        }
        if (pairs->ageMs > oldestAge) {
            oldestAge = pairs->ageMs;
            slot = i;
        }
    }
    g_aCollisionPairCache[slot].ageMs = 0;
    g_aCollisionPairCache[slot].normal = *(CachedVec *)normal;
    g_aCollisionPairCache[slot].point = *(CachedVec *)point;
    g_aCollisionPairCache[slot].boxA = boxA;
    g_aCollisionPairCache[slot].boxB = boxB;
}

/* Looks up the boxes (boxA, boxB), either way round. When found, copies out the contact point
   and normal (turned round to match), marks it as just used and returns 1; otherwise 0. */
static inline s8 OBoxCache_Get(OrientedBox *boxA, OrientedBox *boxB, RayHit *hit) {
    OrientedBox *first;
    OBoxPair *pair;
    s32 i;
    s8 found;
    OBoxPair *entry;

    pair = g_aCollisionPairCache;
    for (i = 0; i < BOX_CACHE_SIZE; pair++, i++) {
        first = (OrientedBox *)pair->boxA;
        if (boxA == first && boxB == (OrientedBox *)pair->boxB) {
            entry = &g_aCollisionPairCache[i];
            *(CachedVec *)hit->point = entry->point;
            *(CachedVec *)hit->normal = entry->normal;
            entry->ageMs = 0;
            found = 1;
            goto done;
        }
        if (boxB == first && boxA == (OrientedBox *)pair->boxB) {
            entry = &g_aCollisionPairCache[i];
            *(CachedVec *)hit->point = entry->point;
            hit->normal[0] = -((f32 *)&entry->normal)[0];
            hit->normal[1] = -((f32 *)&entry->normal)[1];
            hit->normal[2] = -((f32 *)&entry->normal)[2];
            entry->ageMs = 0;
            found = 1;
            goto done;
        }
    }
    found = 0;
done:
    return found;
}

/* Moves box A by velA * t and box B by velB * t, t from 0 up to maxT, and finds when they
   first touch: tested along A's three axes, B's three axes, and the nine crosses of the two.
   Returns that time, or maxT if they never do; when they do and hit is given, fills in where,
   the normal (pointing at A) and the kind of contact. */
f32 OBoxHitsOBox(OrientedBox *boxA, f32 *velA, OrientedBox *boxB, f32 *velB, RayHit *hit, f32 maxT) {
    f32 relVel[4] __attribute__((aligned(16)));
    f32 axis[4] __attribute__((aligned(16)));
    SweptAxisInfo sweep;
    f32 pointA[4] __attribute__((aligned(16)));
    f32 pointB[4] __attribute__((aligned(16)));
    f32 plane[4] __attribute__((aligned(16)));
    f32 pointAEnd[4] __attribute__((aligned(16)));
    f32 dir[4] __attribute__((aligned(16)));
    u8 contact, corner, contactAxis, cornerB, contactAxisB;
    s32 i;
    f32 x, center;
    f32 dist, dd, s;
    f32 *edge;

    sweep.tEnter = 0.0f;
    cornerB = 0;
    sweep.tExit = maxT;
    contactAxisB = 0;
    contact = CONTACT_NONE;
    corner = 0;
    contactAxis = 0;
    /* B's motion as seen from A */
    PSVECSubtract(velB, velA, relVel);
    MagnitudeVector(relVel);
    if (hit != NULL) {
        hit->contact = CONTACT_NONE;
    }

    /* A's axes: B's corners moving past A */
    {
        s32 i;
        s32 k;
        u8 minI, maxI;
        for (i = 0; i < 3; i++) {
            minI = 0;
            maxI = 0;
            sweep.movingMin = sweep.movingMax = PSVECDotProduct(boxA->axes[i], boxB->corners[0]);
            for (k = 1; k < 8; k++) {
                x = PSVECDotProduct(boxA->axes[i], boxB->corners[k]);
                if (x < sweep.movingMin) {
                    sweep.movingMin = x;
                    minI = k;
                } else if (x > sweep.movingMax) {
                    maxI = k;
                    sweep.movingMax = x;
                }
            }
            sweep.speed = PSVECDotProduct(boxA->axes[i], relVel);
            center = PSVECDotProduct(boxA->axes[i], boxA->center);
            sweep.fixedMax = center + boxA->halfExtent[i];
            sweep.fixedMin = center - boxA->halfExtent[i];
            switch ((u8)Collision_ProcessDividingAxis(&sweep)) {
            case SWEPT_MISS:
                return maxT;
            case SWEPT_FROM_ABOVE:
                corner = minI;
                contactAxis = (u8)i + 3;
                contact = CONTACT_FACE_A;
                break;
            case SWEPT_FROM_BELOW:
                corner = maxI;
                contactAxis = i;
                contact = CONTACT_FACE_A;
                break;
            }
        }
    }
    /* B's axes: B moving past A's corners */
    {
        s32 i;
        s32 k;
        u8 minI, maxI;
        for (i = 0; i < 3; i++) {
            minI = 0;
            maxI = 0;
            sweep.fixedMin = sweep.fixedMax = PSVECDotProduct(boxB->axes[i], boxA->corners[0]);
            for (k = 1; k < 8; k++) {
                x = PSVECDotProduct(boxB->axes[i], boxA->corners[k]);
                if (x < sweep.fixedMin) {
                    sweep.fixedMin = x;
                    minI = k;
                } else if (x > sweep.fixedMax) {
                    maxI = k;
                    sweep.fixedMax = x;
                }
            }
            sweep.speed = PSVECDotProduct(boxB->axes[i], relVel);
            center = PSVECDotProduct(boxB->axes[i], boxB->center);
            sweep.movingMax = center + boxB->halfExtent[i];
            sweep.movingMin = center - boxB->halfExtent[i];
            switch ((u8)Collision_ProcessDividingAxis(&sweep)) {
            case SWEPT_MISS:
                return maxT;
            case SWEPT_FROM_ABOVE:
                corner = maxI;
                contactAxis = (u8)i + 3;
                contact = CONTACT_FACE_B;
                break;
            case SWEPT_FROM_BELOW:
                corner = minI;
                contactAxis = i;
                contact = CONTACT_FACE_B;
                break;
            }
        }
    }
    /* the crosses of an axis of each: edge on edge */
    {
        s32 j, k;
        u8 minA, maxA, minB, maxB;
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                minA = 0;
                maxA = 0;
                minB = 0;
                maxB = 0;
                PSVECCrossProduct(boxA->axes[i], boxB->axes[j], axis);
                if (PSVECDotProduct(axis, axis) < 1e-10) {
                    continue; /* parallel */
                }
                sweep.fixedMax = sweep.fixedMin = PSVECDotProduct(boxA->corners[0], axis);
                sweep.movingMax = sweep.movingMin = PSVECDotProduct(boxB->corners[0], axis);
                for (k = 1; k < 8; k++) {
                    x = PSVECDotProduct(boxA->corners[k], axis);
                    if (x < sweep.fixedMin) {
                        sweep.fixedMin = x;
                        minA = k;
                    } else if (x > sweep.fixedMax) {
                        maxA = k;
                        sweep.fixedMax = x;
                    }
                    x = PSVECDotProduct(boxB->corners[k], axis);
                    if (x < sweep.movingMin) {
                        sweep.movingMin = x;
                        minB = k;
                    } else if (x > sweep.movingMax) {
                        maxB = k;
                        sweep.movingMax = x;
                    }
                }
                sweep.speed = PSVECDotProduct(axis, relVel);
                switch ((u8)Collision_ProcessDividingAxis(&sweep)) {
                case SWEPT_MISS:
                    return maxT;
                case SWEPT_FROM_ABOVE:
                    cornerB = minB;
                    contactAxisB = j;
                    corner = maxA;
                    contactAxis = i;
                    contact = CONTACT_EDGE;
                    break;
                case SWEPT_FROM_BELOW:
                    cornerB = maxB;
                    contactAxisB = j;
                    corner = minA;
                    contactAxis = (u8)i + 3;
                    contact = CONTACT_EDGE;
                    break;
                }
            }
        }
    }

    if (hit != NULL && sweep.tEnter < maxT) {
        hit->contact = contact;
        switch (contact) {
        case CONTACT_FACE_A:
            /* B's corner, where it will be, on A's face */
            *(CachedVec *)hit->point = ((CachedVec *)boxB->corners)[corner];
            hit->point[0] += velB[0] * sweep.tEnter;
            hit->point[1] += velB[1] * sweep.tEnter;
            hit->point[2] += velB[2] * sweep.tEnter;
            *(CachedVec *)hit->normal = *(CachedVec *)boxA->axes[contactAxis % 3];
            if (contactAxis >= 3) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            OBoxCache_Set((u32)boxA, (u32)boxB, hit->point, hit->normal);
            break;
        case CONTACT_FACE_B:
            /* A's corner, where it will be, on B's face */
            *(CachedVec *)hit->point = ((CachedVec *)boxA->corners)[corner];
            hit->point[0] += velA[0] * sweep.tEnter;
            hit->point[1] += velA[1] * sweep.tEnter;
            hit->point[2] += velA[2] * sweep.tEnter;
            *(CachedVec *)hit->normal = *(CachedVec *)boxB->axes[contactAxis % 3];
            if (contactAxis >= 3) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            OBoxCache_Set((u32)boxA, (u32)boxB, hit->point, hit->normal);
            break;
        case CONTACT_EDGE:
            /* where the two edges cross, at the time they touch */
            *(CachedVec *)pointA = ((CachedVec *)boxA->corners)[corner];
            *(CachedVec *)pointB = ((CachedVec *)boxB->corners)[cornerB];
            pointA[0] += velA[0] * sweep.tEnter;
            pointA[1] += velA[1] * sweep.tEnter;
            pointA[2] += velA[2] * sweep.tEnter;
            pointB[0] += velB[0] * sweep.tEnter;
            pointB[1] += velB[1] * sweep.tEnter;
            pointB[2] += velB[2] * sweep.tEnter;
            PSVECCrossProduct(boxB->axes[contactAxisB], boxA->axes[contactAxis % 3], hit->normal);
            dd = PSVECSquareMag(hit->normal);
            if (!FloatsEqual(dd, 1.0f, 0.001f)) {
                s = 1.0f / Sqrt(dd);
                hit->normal[0] = hit->normal[0] * s;
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            if (contactAxis >= 3) {
                contactAxis -= 3;
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            edge = boxA->axes[contactAxis];
            pointAEnd[0] = 10.0f * edge[0] + pointA[0];
            pointAEnd[1] = 10.0f * edge[1] + pointA[1];
            pointAEnd[2] = 10.0f * edge[2] + pointA[2];
            Create_Plane3(plane, boxB->axes[(contactAxisB + 1) % 3], pointB);
            dist = Distance_Plane(plane, pointA);
            dd = dist - Distance_Plane(plane, pointAEnd);
            if (_fabs(dd) > 0.0f) {
                s = dist / dd;
                hit->point[0] = s * (pointAEnd[0] - pointA[0]) + pointA[0];
                hit->point[1] = s * (pointAEnd[1] - pointA[1]) + pointA[1];
                hit->point[2] = s * (pointAEnd[2] - pointA[2]) + pointA[2];
            } else {
                *(CachedVec *)hit->point = *(CachedVec *)pointA;
            }
            OBoxCache_Set((u32)boxA, (u32)boxB, hit->point, hit->normal);
            break;
        default:
            /* touching from the start: use the last contact, or failing that push the centres
               apart */
            if (!OBoxCache_Get(boxA, boxB, hit)) {
                dir[0] = boxA->center[0] - boxB->center[0];
                dir[1] = boxA->center[1] - boxB->center[1];
                dir[2] = boxA->center[2] - boxB->center[2];
                s = PSVECSquareMag(dir);
                if (s) {
                    PSVECNormalize(dir, dir);
                }
                *(CachedVec *)hit->normal = *(CachedVec *)dir;
                hit->point[0] = 0.5f * (boxB->center[0] + boxA->center[0]);
                hit->point[1] = 0.5f * (boxB->center[1] + boxA->center[1]);
                hit->point[2] = 0.5f * (boxB->center[2] + boxA->center[2]);
                OBoxCache_Set((u32)boxA, (u32)boxB, hit->point, hit->normal);
            }
            hit->contact = CONTACT_RESTING;
            break;
        }
    }
    return sweep.tEnter;
}

/* Whether boxes A and B overlap. Returns 0 if they don't; otherwise 1, and when hit is given
   fills in the contact point and normal (pointing at A) along the axis they overlap least. */
s32 OBoxHitsOBoxZeroTime(OrientedBox *a, OrientedBox *b, RayHit *hit) {
    f32 axis[4] __attribute__((aligned(16)));
    Vec4 pointA __attribute__((aligned(16)));
    Vec4 pointB __attribute__((aligned(16)));
    f32 m[4] __attribute__((aligned(16)));
    f32 normal[4] __attribute__((aligned(16)));
    f32 plane[4] __attribute__((aligned(16)));
    f32 toA[4] __attribute__((aligned(16)));
    s8 flip;
    u8 contact, corner, axisA, cornerB, axisB;
    s32 i;
    OrientedBox *edgeB, *edgeA; /* edgeA->axes[0] is a->axes[axisA], and so on */
    f32 best, x, lo, hi, pen, maxA, minA, maxB, minB, dist, t, s, dd;

    best = -99999.9f;
    contact = CONTACT_NONE;
    corner = 0;
    flip = 0;
    cornerB = 0;
    axisA = 0;
    axisB = 0;
    /* A's axes */
    {
        s32 i;
        s32 k;
        u8 minI, maxI;
        for (i = 0; i < 3; i++) {
            minI = 0;
            maxI = 0;
            maxB = PSVECDotProduct(a->axes[i], b->corners[0]);
            minB = maxB;
            for (k = 1; k < 8; k++) {
                x = PSVECDotProduct(a->axes[i], b->corners[k]);
                if (x < minB) {
                    minB = x;
                    minI = k;
                } else if (x > maxB) {
                    maxI = k;
                    maxB = x;
                }
            }
            x = PSVECDotProduct(a->axes[i], a->center);
            lo = x - a->halfExtent[i];
            hi = a->halfExtent[i] + x;
            if (maxB < lo || hi < minB) {
                return 0;
            }
            if (minB < hi) {
                pen = minB - hi;
                if (pen > best) {
                    best = pen;
                    flip = 1;
                    corner = minI;
                    axisA = i;
                    contact = CONTACT_FACE_A;
                }
            }
            if (lo < maxB) {
                pen = lo - maxB;
                if (pen > best) {
                    best = pen;
                    flip = 0;
                    corner = maxI;
                    axisA = i;
                    contact = CONTACT_FACE_A;
                }
            }
        }
    }
    /* B's axes */
    {
        s32 i;
        s32 k;
        u8 minI, maxI;
        f32 mn, mx;
        for (i = 0; i < 3; i++) {
            minI = 0;
            maxI = 0;
            mx = PSVECDotProduct(b->axes[i], a->corners[0]);
            mn = mx;
            for (k = 1; k < 8; k++) {
                x = PSVECDotProduct(b->axes[i], a->corners[k]);
                if (x < mn) {
                    mn = x;
                    minI = k;
                } else if (x > mx) {
                    maxI = k;
                    mx = x;
                }
            }
            x = PSVECDotProduct(b->axes[i], b->center);
            hi = b->halfExtent[i] + x;
            lo = x - b->halfExtent[i];
            if (hi < mn || mx < lo) {
                return 0;
            }
            if (lo < mx) {
                pen = lo - mx;
                if (pen > best) {
                    best = pen;
                    flip = 1;
                    corner = maxI;
                    axisA = i;
                    contact = CONTACT_FACE_B;
                }
            }
            if (mn < hi) {
                pen = mn - hi;
                if (pen > best) {
                    best = pen;
                    flip = 0;
                    corner = minI;
                    axisA = i;
                    contact = CONTACT_FACE_B;
                }
            }
        }
    }
    /* the crosses of an axis of each */
    {
        s32 j, k;
        u8 minIA, maxIA, minIB, maxIB;
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                minIA = 0;
                maxIA = 0;
                minIB = 0;
                maxIB = 0;
                PSVECCrossProduct(a->axes[i], b->axes[j], axis);
                minA = PSVECDotProduct(a->corners[0], axis);
                maxA = minA;
                minB = PSVECDotProduct(b->corners[0], axis);
                maxB = minB;
                for (k = 1; k < 8; k++) {
                    x = PSVECDotProduct(a->corners[k], axis);
                    if (x < minA) {
                        minA = x;
                        minIA = k;
                    } else if (x > maxA) {
                        maxIA = k;
                        maxA = x;
                    }
                    x = PSVECDotProduct(b->corners[k], axis);
                    if (x < minB) {
                        minB = x;
                        minIB = k;
                    } else if (x > maxB) {
                        maxIB = k;
                        maxB = x;
                    }
                }
                if (maxB < minA || maxA < minB) {
                    return 0;
                }
                if (minB < maxA) {
                    pen = minB - maxA;
                    if (pen > best) {
                        best = pen;
                        corner = maxIA;
                        cornerB = minIB;
                        axisA = i;
                        axisB = j;
                        contact = CONTACT_EDGE;
                    }
                }
                if (minA < maxB) {
                    pen = minA - maxB;
                    if (pen > best) {
                        best = pen;
                        corner = minIA;
                        cornerB = maxIB;
                        axisA = i;
                        axisB = j;
                        contact = CONTACT_EDGE;
                    }
                }
            }
        }
    }

    if (hit != NULL && best < 0.0f) {
        switch (contact) {
        case CONTACT_FACE_A:
            *(CachedVec *)hit->point = ((CachedVec *)b->corners)[corner];
            *(CachedVec *)hit->normal = *(CachedVec *)a->axes[axisA];
            if (flip) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            break;
        case CONTACT_FACE_B:
            *(CachedVec *)hit->point = ((CachedVec *)a->corners)[corner];
            *(CachedVec *)hit->normal = *(CachedVec *)b->axes[axisA];
            if (flip) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            break;
        case CONTACT_EDGE:
            /* slide A's edge along itself onto the plane through B's edge */
            pointA = ((Vec4 *)a->corners)[corner];
            pointB = ((Vec4 *)b->corners)[cornerB];
            edgeB = (OrientedBox *)((f32 *)b + axisB);
            edgeA = (OrientedBox *)((f32 *)a + axisA);
            PSVECCrossProduct(edgeB->axes[0], edgeA->axes[0], normal);
            PSVECCrossProduct(edgeB->axes[0], normal, m);
            Create_Plane(plane, m, &pointB.x);
            dist = Distance_Plane(plane, &pointA.x);
            dd = PSVECDotProduct(plane, edgeA->axes[0]);
            if (dd) {
                t = -dist / dd;
            } else {
                t = 0.0f;
            }
            pointA.x += edgeA->axes[0][0] * t;
            pointA.y += edgeA->axes[0][1] * t;
            pointA.z += edgeA->axes[0][2] * t;
            *(Vec4 *)hit->point = pointA;
            *(CachedVec *)hit->normal = *(CachedVec *)normal;
            t = PSVECSquareMag(hit->normal);
            if (t) {
                PSVECNormalize(hit->normal, hit->normal);
            }
            PSVECSubtract(a->center, hit->point, toA);
            if (PSVECDotProduct(toA, hit->normal) < 0.0f) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            break;
        }
    }
    return 1;
}

/* Moves the segment seg by -motion * t (the box by motion, as seen from the segment), t from 0
   up to maxT, and finds when it first touches the box; the box's centerOnAxis and motionOnAxis
   must be filled in. Returns that time, or maxT if they never touch; when they do and hit is
   given, fills in where and the normal, and caches it. */
f32 OBoxHitsSegment(OrientedBox *box, f32 *motion, f32 seg[2][4], RayHit *hit, f32 maxT) {
    f32 segDirNeg[4];
    f32 edgeAxis[4];
    f32 edgePlane[4];
    f32 edgePlaneDir[4];
    f32 segDir[4];
    SweptAxisInfo sweep __attribute__((aligned(16)));
    f32 dotA;
    f32 dotB;
    f32 x;
    f32 t;
    f32 s;
    s32 axisIdx;
    OrientedBox *edge;
    u8 contact;
    u8 nearEnd;
    u32 j;
    u8 farEnd;
    u32 i;
    u8 maxCorner;
    u8 minCorner;
    s32 edgeCorner;
    u8 contactAxis;
    u8 contactEnd;

    sweep.tEnter = 0.0f;
    sweep.tExit = maxT;
    contact = CONTACT_NONE;
    contactAxis = 0;
    contactEnd = 99;
    /* the box's axes */
    for (axisIdx = 0; axisIdx < 3; axisIdx++) {
        dotA = PSVECDotProduct(box->axes[axisIdx], seg[0]);
        dotB = PSVECDotProduct(box->axes[axisIdx], seg[1]);
        if (dotA > dotB) {
            sweep.movingMin = dotB;
            nearEnd = 1;
            farEnd = 0;
            sweep.movingMax = dotA;
        } else {
            sweep.movingMin = dotA;
            nearEnd = 0;
            farEnd = 1;
            sweep.movingMax = dotB;
        }
        sweep.speed = box->motionOnAxis[axisIdx];
        sweep.fixedMax = box->centerOnAxis[axisIdx] + box->halfExtent[axisIdx];
        sweep.fixedMin = box->centerOnAxis[axisIdx] - box->halfExtent[axisIdx];
        switch ((u8)Collision_ProcessDividingAxis(&sweep)) {
        case SWEPT_MISS:
            return maxT;
        case SWEPT_FROM_ABOVE:
            contactEnd = nearEnd;
            contactAxis = axisIdx + 3;
            contact = CONTACT_FACE_A;
            break;
        case SWEPT_FROM_BELOW:
            contactEnd = farEnd;
            contactAxis = axisIdx;
            contact = CONTACT_FACE_A;
            break;
        }
    }
    /* the crosses of the box's axes with the segment */
    PSVECSubtract(seg[0], seg[1], segDirNeg);
    for (i = 0; i < 3; i++) {
        maxCorner = 0;
        minCorner = 0;
        PSVECCrossProduct(box->axes[i], segDirNeg, edgeAxis);
        sweep.fixedMin = sweep.fixedMax = PSVECDotProduct(edgeAxis, box->corners[0]);
        for (j = 1; j < 8; j++) {
            x = PSVECDotProduct(edgeAxis, box->corners[j]);
            if (x < sweep.fixedMin) {
                sweep.fixedMin = x;
                minCorner = j;
            } else if (x > sweep.fixedMax) {
                maxCorner = j;
                sweep.fixedMax = x;
            }
        }
        sweep.movingMin = sweep.movingMax = PSVECDotProduct(edgeAxis, seg[0]);
        sweep.speed = -PSVECDotProduct(edgeAxis, motion);
        switch ((u8)Collision_ProcessDividingAxis(&sweep)) {
        case SWEPT_MISS:
            return maxT;
        case SWEPT_FROM_ABOVE:
            contactAxis = i;
            edgeCorner = maxCorner;
            contact = CONTACT_EDGE;
            break;
        case SWEPT_FROM_BELOW:
            contactAxis = i;
            edgeCorner = minCorner;
            contact = CONTACT_EDGE;
            break;
        }
    }

    if (hit != NULL && sweep.tEnter < maxT) {
        hit->contact = contact;
        hit->surfaceId = 0;
        box->lastPoly = 0;
        switch (contact) {
        case CONTACT_FACE_A:
            /* an end of the segment on a face of the box */
            *(CachedVec *)hit->point = *(CachedVec *)seg[contactEnd];
            *(CachedVec *)hit->normal = *(CachedVec *)box->axes[contactAxis % 3];
            if (contactAxis >= 3) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] *= s;
                hit->normal[2] *= s;
            }
            CollisionTriCache_Set((u32)box, (u32)seg, hit->point, hit->normal);
            break;
        case CONTACT_EDGE:
            /* the segment on an edge of the box */
            edge = (OrientedBox *)((f32 *)box + contactAxis); /* edge->axes[0] is box->axes[contactAxis] */
            PSVECCrossProduct(edge->axes[0], motion, edgePlaneDir);
            Create_Plane(edgePlane, edgePlaneDir, box->corners[edgeCorner]);
            dotA = Distance_Plane(edgePlane, seg[0]);
            dotB = dotA - Distance_Plane(edgePlane, seg[1]);
            if (FloatsEqual(dotB, 0.0f, 1e-5f)) {
                /* the segment lies in the edge's plane */
                *(CachedVec *)hit->point = *(CachedVec *)seg[0];
                hit->normal[0] = -motion[0];
                hit->normal[1] = -motion[1];
                hit->normal[2] = -motion[2];
                t = PSVECSquareMag(hit->normal);
                if (t) {
                    PSVECNormalize(hit->normal, hit->normal);
                }
            } else {
                t = dotA / dotB;
                PSVECSubtract(seg[1], seg[0], segDir);
                hit->point[0] = segDir[0] * t + seg[0][0];
                hit->point[1] = segDir[1] * t + seg[0][1];
                hit->point[2] = segDir[2] * t + seg[0][2];
                PSVECCrossProduct(edge->axes[0], segDir, hit->normal);
                x = PSVECSquareMag(hit->normal);
                if (x) {
                    PSVECNormalize(hit->normal, hit->normal);
                }
                if (PSVECDotProduct(hit->normal, motion) > 0.0f) {
                    hit->normal[0] = hit->normal[0] * (s = -1.0f);
                    hit->normal[1] *= s;
                    hit->normal[2] *= s;
                }
            }
            CollisionTriCache_Set((u32)box, (u32)seg, hit->point, hit->normal);
            break;
        default:
            /* touching from the start */
            sweep.tEnter = 0.0f;
            hit->contact = CONTACT_RESTING;
            OBoxHitsSegmentZeroTime(box, seg, hit);
            break;
        }
    }
    return sweep.tEnter;
}

/* Whether the segment seg crosses the box. Returns 0 if not; otherwise 1, and when hit is given
   fills in the contact point and normal along the axis they overlap least. */
s8 OBoxHitsSegmentZeroTime(OrientedBox *box, f32 seg[2][4], RayHit *hit) {
    Vec4 segDirNeg __attribute__((aligned(16)));
    Vec4 axis __attribute__((aligned(16)));
    Vec4 closest __attribute__((aligned(16)));
    Vec4 edgePlaneN __attribute__((aligned(16)));
    Vec4 edgeNormal __attribute__((aligned(16)));
    Vec4 plane __attribute__((aligned(16)));
    Vec4 segDir __attribute__((aligned(16)));
    Vec4 toBox __attribute__((aligned(16)));
    OrientedBox *edge;
    s32 n;
    u8 contact, contactAxis, corner, end;
    u32 i;
    u32 j;
    u8 maxI, minI;
    f32 dotA, dotB, center, half, mn, mx, t, lo, hi, s;
    f32 best;

    best = -99999.9f;
    contact = CONTACT_NONE;
    contactAxis = 0;
    /* the box's axes */
    for (n = 0; n < 3; n++) {
        dotA = PSVECDotProduct(box->axes[n], seg[0]);
        dotB = PSVECDotProduct(box->axes[n], seg[1]);
        if (dotA > dotB) {
            mn = dotB;
            mx = dotA;
            end = 1;
        } else {
            mn = dotA;
            mx = dotB;
            end = 0;
        }
        center = PSVECDotProduct(box->axes[n], box->center);
        half = box->halfExtent[n];
        lo = center - half;
        hi = center + half;
        if (mx < lo || hi < mn) {
            return 0;
        }
        if (mn < hi) {
            t = mn - hi;
            if (t > best) {
                best = t;
                if (hit != NULL) {
                    *(CachedVec *)hit->point = *(CachedVec *)seg[end];
                    *(CachedVec *)hit->normal = *(CachedVec *)box->axes[n];
                    Reverse_Plane(hit->normal);
                }
            }
        }
        if (lo < mx) {
            t = lo - mx;
            if (t > best) {
                best = t;
                if (hit != NULL) {
                    *(CachedVec *)hit->point = *(CachedVec *)seg[end];
                    *(CachedVec *)hit->normal = *(CachedVec *)box->axes[n];
                }
            }
        }
    }
    /* the crosses of the box's axes with the segment */
    PSVECSubtract(seg[0], seg[1], &segDirNeg.x);
    for (j = 0; j < 3; j++) {
        maxI = 0;
        minI = 0;
        PSVECCrossProduct(box->axes[j], &segDirNeg.x, &axis.x);
        t = PSVECSquareMag(&axis.x);
        if (t) {
            PSVECNormalize(&axis.x, &axis.x);
        }
        mn = PSVECDotProduct(&axis.x, box->corners[0]);
        mx = mn;
        for (i = 1; i < 8; i++) {
            t = PSVECDotProduct(&axis.x, box->corners[i]);
            if (t < mx) {
                mx = t;
                minI = i;
            } else if (t > mn) {
                maxI = i;
                mn = t;
            }
        }
        center = PSVECDotProduct(&axis.x, seg[0]);
        if (center < mx || mn < center) {
            return 0;
        }
        if (center < mn) {
            t = center - mn;
            if (t > best) {
                best = t;
                corner = maxI;
                contactAxis = j;
                contact = CONTACT_EDGE;
            }
        }
        if (mx < center) {
            t = mx - center;
            if (t > best) {
                best = t;
                corner = minI;
                contactAxis = j;
                contact = CONTACT_EDGE;
            }
        }
    }
    if (hit != NULL && best < 0.0f) {
        switch (contact) {
        case CONTACT_EDGE:
            /* slide the box's edge along itself onto the plane through the segment */
            *(CachedVec *)&closest = ((CachedVec *)box->corners)[corner];
            PSVECSubtract(seg[1], seg[0], &segDir.x);
            edge = (OrientedBox *)((f32 *)box + contactAxis); /* edge->axes[0] is box->axes[contactAxis] */
            PSVECCrossProduct(&segDir.x, edge->axes[0], &edgeNormal.x);
            PSVECCrossProduct(&segDir.x, &edgeNormal.x, &edgePlaneN.x);
            Create_Plane(&plane.x, &edgePlaneN.x, seg[0]);
            t = Distance_Plane(&plane.x, &closest.x);
            t = -t / PSVECDotProduct(&plane.x, edge->axes[0]);
            closest.x += edge->axes[0][0] * t;
            closest.y += edge->axes[0][1] * t;
            closest.z += edge->axes[0][2] * t;
            *(CachedVec *)hit->point = *(CachedVec *)&closest;
            *(CachedVec *)hit->normal = *(CachedVec *)&edgeNormal;
            t = PSVECSquareMag(hit->normal);
            if (t) {
                PSVECNormalize(hit->normal, hit->normal);
            }
            PSVECSubtract(box->center, hit->point, &toBox.x);
            if (PSVECDotProduct(&toBox.x, hit->normal) < 0.0f) {
                hit->normal[0] = hit->normal[0] * (s = -1.0f);
                hit->normal[1] = hit->normal[1] * s;
                hit->normal[2] = hit->normal[2] * s;
            }
            break;
        }
    }
    return 1;
}
