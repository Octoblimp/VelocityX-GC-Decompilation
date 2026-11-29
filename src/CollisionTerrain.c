/* Collision: rays and oriented boxes against terrain cells and BSPs, and the
   OBox / convex hull pools. */

#include "common.h"
#include "world.h"
#include "oriented_box.h"
#include "physical_object.h"
#include "collision.h"

#pragma use_lmw_stmw on

typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Struct16 {
    u32 d[4];
} Struct16;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;


typedef struct BspSegment {
    u8 pad_00[0x20];
    u32 visitStamp;         /* 0x20 */
    u32 surface;            /* 0x24: index into WorldCollisionGrid.surfaces */
    u8 pad_28[8];
} BspSegment;

typedef struct BspCell {
    u8 pad_00[0x30];
    TerrainBspNode *planeNodes; /* 0x30 */
    u8 pad_34[8];
    u32 planeCount;
    u32 segmentCount;
    u16 *segmentIndices;
} BspCell;

typedef struct WorldSegments {
    u8 pad_00[0x54];
    BspSegment *segments;
} WorldSegments;

/* What g_worldData points at: the collision grid holder and the current sweep stamp. */
typedef struct WorldRef {
    WorldSegments **world;
    u32 visitStamp;
} WorldRef;

extern u8 g_zeroVector[32];

void Create_Plane(void *, void *, void *);
s32 RayHitsTerrain_Aux3();
u8 FloatsEqual(f32, f32, f32);
void XformVecOrientation(void *, void *, void *);
f32 _fabs(f32);
void Create_Plane3(void *, void *, void *);
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
void XformVec(void *, void *, void *);
f32 Distance_Plane(void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();

#pragma dont_inline on

typedef struct Vec4Local {
    f32 x, y, z, w;
} Vec4Local;

extern f32 g_collisionZero;
extern f32 g_planeCoplanarEps;
extern f32 g_edgeParallelEps;
extern f32 kBoundsInitMin;
extern f32 kBoundsInitMax;
extern f32 g_cellBoundsEpsilon;
extern f32 g_floatOne;

void BuildOOB(s32, void *, void *);
s8 OBoxHitsCell(OrientedBox *, void *, s32, f32 *, s32);
s8 OBoxHitsCellZeroTimeEdgesOnly(OrientedBox *box, u8 *cells, u8 *other);
s32 OBoxHitsBSPZeroTimeEdgesOnly(void *box, BspCell *cell, void *hitInfo);
f32 OBoxHitsSegment(u8 *, f32 *, u8 *, u8 *, f32);
f32 OOBHitsPoly(void *box, void *poly, void *vel, void *out, f32 maxT); /* CollisionPoly.c */
u32 RayHitsBSP(u8 *, f32 *, u8 *, f32 *, f64 *);
u32 RayHitsBSP2();
s8 OBoxHitsSegmentZeroTime(void *, void *, void *);
void AccumulateVector(f32 *, f32 *, f32 *, f32);

/* Tests a ray (origin, dir, length len) against a convex polygon. Returns len if
   the ray misses the polygon, otherwise the distance along the ray to the plane. */

static inline s8 OBoxHitsCellZeroTime(OrientedBox *box, u8 *cells, u8 *arg) {
    s8 OBoxHitsPolyZeroTime(OrientedBox *, CollisionPoly *, RayHit *);
    s8 OBoxHitsBSPZeroTime(void *, void *, void *);
    s8 ret = 0;
    u32 i;
    f32 zero = 0.0f;

    box->centerOnAxis[0] = zero;
    box->centerOnAxis[1] = zero;
    box->centerOnAxis[2] = zero;
    box->motionOnAxis[0] = zero;
    box->motionOnAxis[1] = zero;
    box->motionOnAxis[2] = zero;
    if ((**(WorldCollisionGrid ***)g_worldData)->isBsp == 1) {
        ret = OBoxHitsBSPZeroTime(box, cells, arg);
    } else {
        for (i = 0; i < ((CollisionCellList *)cells)->count; i++) {
            CollisionPoly *poly = &(**(WorldCollisionGrid ***)g_worldData)->polys[((CollisionCellList *)cells)->cellIndices[i]];
            if (poly->lastCollisionFrame != ((WorldRef *)g_worldData)->visitStamp) {
                poly->lastCollisionFrame = ((WorldRef *)g_worldData)->visitStamp;
                ret = OBoxHitsPolyZeroTime(box, poly, (RayHit *)arg);
                if (ret) {
                    return 1;
                }
            }
        }
    }
    return ret;
}

/* Tests whether the segment from start to end hits terrain, by passing start and the direction vector (end - start) to the ray test. */
s32 RayHitsTerrain(s32 start, s32 end, s32 t, s32 hitInfo) {
    s32 direction[4] __attribute__((aligned(16)));

    PSVECSubtract(end, start, direction);
    return RayHitsTerrain_Aux3(start, direction, t, hitInfo);
}

static inline u8 *World_LookupCell(s32 x, s32 y, s32 z) {
    WorldCollisionGrid *grid = **(WorldCollisionGrid ***)g_worldData;
    s32 idx;
    if (x < 0 || x >= grid->cellCountX) {
        idx = -1;
    } else if (y < 0 || y >= grid->cellCountY) {
        idx = -1;
    } else if (z < 0 || z >= grid->cellCountZ) {
        idx = -1;
    } else {
        idx = z * grid->cellCountX + grid->cellCountZ * (y * grid->cellCountX) + x;
    }
    if (idx == -1) {
        return (u8 *)grid->emptyCell;
    }
    return (u8 *)grid->emptyCell + grid->cellIndex[idx] * WORLD_CELL_SIZE;
}
#pragma dont_inline off
s32 OBoxHitsTerrain(s32 box, void *dirArg, f32 *time, s32 hitInfo)
{
    struct {
        f32 mn[4];
        f32 mx[5];
    } b __attribute__((aligned(16)));
    f32 t;
    WorldCollisionGrid *grid;
    s32 nx, ny, nz;
    s32 x0, x1, y0, y1, z0, z1;
    s32 y, x, z, c;
    u32 i;
    s8 hit;
    f32 fx0, fy0, fz0;
    f32 sx, sy, sz;
    f32 spanX, spanZ, tX, tZ;
    f32 spanY;
    f32 tY;
    f32 *dir = (f32 *)dirArg;

    grid = **(WorldCollisionGrid ***)g_worldData;
    if (*(u8 **)g_worldData == NULL || grid == NULL) {
        return 0;
    }
    nx = grid->cellCountX;
    ny = grid->cellCountY;
    nz = grid->cellCountZ;
    hit = 0;
    fx0 = grid->origin[0];
    fy0 = grid->origin[1];
    fz0 = grid->origin[2];
    sx = grid->cellSize[0];
    sy = grid->cellSize[1];
    sz = grid->cellSize[2];
    b.mn[0] = 99999.0f;
    b.mn[1] = 99999.0f;
    b.mn[2] = 99999.0f;
    b.mx[0] = -99999.0f;
    b.mx[1] = -99999.0f;
    b.mx[2] = -99999.0f;
    for (i = 0; i < 8; i++) {
        MinMaxVec(b.mn, b.mx, ((OrientedBox *)box)->corners[i]);
    }
    World_NextSweep();
    t = *time;
    x0 = (s32)((b.mn[0] - fx0) / sx);
    x1 = (s32)((b.mx[0] - fx0) / sx);
    y0 = (s32)((b.mn[1] - fy0) / sy);
    y1 = (s32)((b.mx[1] - fy0) / sy);
    z0 = (s32)((b.mn[2] - fz0) / sz);
    z1 = (s32)((b.mx[2] - fz0) / sz);
    if (x1 < 0) {
        return 0;
    }
    if (x1 > (u32)grid->cellCountX) {
        x1 = (u32)grid->cellCountX - 1;
    }
    if (x0 < 0) {
        x0 = 0;
    } else if (x0 > x1) {
        x0 = x1;
    }
    if (y1 < 0) {
        return 0;
    }
    if (y1 > (u32)grid->cellCountY) {
        y1 = (u32)grid->cellCountY - 1;
    }
    if (y0 < 0) {
        y0 = 0;
    } else if (y0 > y1) {
        y0 = y1;
    }
    if (z1 < 0) {
        return 0;
    }
    if (z1 > (u32)grid->cellCountZ) {
        z1 = (u32)grid->cellCountZ - 1;
    }
    if (z0 < 0) {
        z0 = 0;
    } else if (z0 > z1) {
        z0 = z1;
    }
    for (x = x0; x <= x1; x++) {
        for (y = y0; y <= y1; y++) {
            for (z = z0; z <= z1; z++) {
                if (OBoxHitsCell((OrientedBox *)box, dirArg, (s32)World_LookupCell(x, y, z), &t, hitInfo)) {
                    hit = 1;
                }
            }
        }
    }
    if (hit) {
        *time = t;
        return 1;
    }

    tX = tY = tZ = *time;
    if (dir[0] >= 0.0f) {
        if (x1 < nx - 1 && 0.0f != dir[0]) {
            tX = (fx0 + ((x1 + 1) * sx - b.mx[0])) / dir[0];
        }
    } else if (x0 > 0) {
        tX = (fx0 + (x0 * sx - b.mn[0])) / dir[0];
    }
    if (dir[1] >= 0.0f) {
        if (y1 < ny - 1 && 0.0f != dir[1]) {
            tY = (fy0 + ((y1 + 1) * sy - b.mx[1])) / dir[1];
        }
    } else if (y0 > 0) {
        tY = (fy0 + (y0 * sy - b.mn[1])) / dir[1];
    }
    if (dir[2] >= 0.0f) {
        if (z1 < nz - 1 && 0.0f != dir[2]) {
            tZ = (fz0 + ((z1 + 1) * sz - b.mx[2])) / dir[2];
        }
    } else if (z0 > 0) {
        tZ = (fz0 + (z0 * sz - b.mn[2])) / dir[2];
    }
    spanX = (b.mx[0] - b.mn[0]) / sx;
    b.mx[1] = b.mn[1];
    spanY = b.mx[1] / sy;
    spanZ = (b.mx[2] - b.mn[2]) / sz;
    if (0.0f != dir[0]) {
        fy0 = _fabs(sx / dir[0]);
    } else {
        fy0 = *time;
    }
    if (0.0f != dir[1]) {
        fz0 = _fabs(sx / dir[1]);
    } else {
        fz0 = *time;
    }
    if (0.0f != dir[2]) {
        fx0 = _fabs(sz / dir[2]);
    } else {
        fx0 = *time;
    }

    while (tX < t || tY < t || tZ < t) {
        if (tX < tZ && tX < tY) {
            tX += fy0;
            if (dir[0] > 0.0f) {
                c = ++x1;
                x0 = (s32)((f32)x1 - spanX);
                if (x1 >= nx) {
                    tX = t;
                }
            } else {
                c = --x0;
                x1 = (s32)((f32)x0 + spanX);
                if (x0 <= 0) {
                    tX = t;
                }
            }
            if (c >= 0 && c < nx) {
                for (y = y0; y <= y1; y++) {
                    for (z = z0; z <= z1; z++) {
                        if (OBoxHitsCell((OrientedBox *)box, dirArg, (s32)World_LookupCell(c, y, z), &t, hitInfo)) {
                            hit = 1;
                        }
                    }
                }
                if (hit) {
                    *time = t;
                    return 1;
                }
            }
        } else if (tZ < tX && tZ < tY) {
            tZ += fx0;
            if (dir[2] > 0.0f) {
                c = ++z1;
                z0 = (s32)((f32)z1 - spanZ);
                if (z1 >= nz) {
                    tZ = t;
                }
            } else {
                c = --z0;
                z1 = (s32)((f32)z0 + spanZ);
                if (z0 <= 0) {
                    tZ = t;
                }
            }
            if (c >= 0 && c < nz) {
                for (x = x0; x <= x1; x++) {
                    for (y = y0; y <= y1; y++) {
                        if (OBoxHitsCell((OrientedBox *)box, dirArg, (s32)World_LookupCell(x, y, c), &t, hitInfo)) {
                            hit = 1;
                        }
                    }
                }
                if (hit) {
                    *time = t;
                    return 1;
                }
            }
        } else {
            tY += fz0;
            if (dir[1] > 0.0f) {
                c = ++y1;
                y0 = (s32)((f32)y1 - spanY);
                if (y1 >= ny) {
                    tY = t;
                }
            } else {
                c = --y0;
                y1 = (s32)((f32)y0 + spanY);
                if (y0 <= 0) {
                    tY = t;
                }
            }
            if (c >= 0 && c < ny) {
                for (x = x0; x <= x1; x++) {
                    for (z = z0; z <= z1; z++) {
                        if (OBoxHitsCell((OrientedBox *)box, dirArg, (s32)World_LookupCell(x, c, z), &t, hitInfo)) {
                            hit = 1;
                        }
                    }
                }
                if (hit) {
                    *time = t;
                    return 1;
                }
            }
        }
    }
    return 0;
}
/* Returns 1 if the oriented box (8 corners) touches terrain edges in any world
   grid cell overlapped by its bounding box, else 0. */
s32 OBoxHitsTerrainZeroTimeEdgesOnly(s32 box, s32 other, void *unused) {
    struct {
        f32 mn[4];
        f32 mx[8];
    } bbox __attribute__((aligned(16)));
    WorldCollisionGrid *grid;
    s32 x, x1, y, y0, y1, z, z0, z1;
    u32 i;
    f32 fx0, fy0, fz0, sx, sy, sz;
    f32 hi, lo;

    if (*(u8 **)g_worldData == NULL || (grid = **(WorldCollisionGrid ***)g_worldData) == NULL) {
        return 0;
    }
    fx0 = grid->origin[0];
    fy0 = grid->origin[1];
    fz0 = grid->origin[2];
    sx = grid->cellSize[0];
    sy = grid->cellSize[1];
    sz = grid->cellSize[2];
    bbox.mn[0] = lo = kBoundsInitMin;
    bbox.mn[1] = lo;
    bbox.mn[2] = lo;
    bbox.mn[3] = lo;
    bbox.mx[0] = hi = kBoundsInitMax;
    bbox.mx[1] = hi;
    bbox.mx[2] = hi;
    bbox.mx[3] = hi;
    for (i = 0; i < 8; i++) {
        MinMaxVec(bbox.mn, bbox.mx, ((OrientedBox *)box)->corners[i]);
    }
    World_NextSweep();
    x1 = (s32)((bbox.mx[0] - fx0) / sx);
    y0 = (s32)((bbox.mn[1] - fy0) / sy);
    y1 = (s32)((bbox.mx[1] - fy0) / sy);
    z0 = (s32)((bbox.mn[2] - fz0) / sz);
    z1 = (s32)((bbox.mx[2] - fz0) / sz);
    x = (s32)((bbox.mn[0] - fx0) / sx);
    for (; x <= x1; x++) {
        for (y = y0; y <= y1; y++) {
            for (z = z0; z <= z1; z++) {
                if (OBoxHitsCellZeroTimeEdgesOnly((OrientedBox *)box, World_LookupCell(x, y, z), (u8 *)other)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

s8 OBoxHitsCellZeroTimeEdgesOnly(OrientedBox *box, u8 *cells, u8 *other) {
    s8 OBoxHitsBSPZeroTimeEdgesOnly(void *, BspCell *, void *);
    s8 OBoxHitsPolyZeroTime(OrientedBox *, CollisionPoly *, RayHit *);
    s8 ret = 0;
    u32 i;
    /* Test an oriented box against its candidate terrain cells once per collision frame. */
    box->centerOnAxis[0] = 0.0f;
    box->centerOnAxis[1] = 0.0f;
    box->centerOnAxis[2] = 0.0f;
    box->motionOnAxis[0] = 0.0f;
    box->motionOnAxis[1] = 0.0f;
    box->motionOnAxis[2] = 0.0f;
    if ((**(WorldCollisionGrid ***)g_worldData)->isBsp == 1) {
        ret = OBoxHitsBSPZeroTimeEdgesOnly(box, (BspCell *)cells, other);
    } else {
        for (i = 0; i < ((CollisionCellList *)cells)->count; i++) {
            CollisionPoly *poly = &(**(WorldCollisionGrid ***)g_worldData)->polys[((CollisionCellList *)cells)->cellIndices[i]];
            if (poly->lastCollisionFrame != ((WorldRef *)g_worldData)->visitStamp) {
                poly->lastCollisionFrame = ((WorldRef *)g_worldData)->visitStamp;
                ret = OBoxHitsPolyZeroTime(box, poly, (RayHit *)other);
                if (ret) {
                    return 1;
                }
            }
        }
    }
    return ret;
}

/* Sweeps an oriented box along a motion vector against a world cell (BSP or polygon list); returns 1 and updates *time if hit. */
s8 OBoxHitsCell(OrientedBox *box, void *motion, s32 cellGroup, f32 *time, s32 hitInfo) {
    s8 OBoxHitsBSP(u8 *, f32 *, BspCell *, f32 *, RayHit *);
    s8 hit = 0;
    u32 i;
    f32 best;

    if (motion == g_zeroVector) {
        return OBoxHitsCellZeroTime(box, (u8 *)cellGroup, (u8 *)hitInfo);
    }
    box->centerOnAxis[0] = PSVECDotProduct(box->axes[0], box->center);
    box->centerOnAxis[1] = PSVECDotProduct(box->axes[1], box->center);
    box->centerOnAxis[2] = PSVECDotProduct(box->axes[2], box->center);
    box->motionOnAxis[0] = -PSVECDotProduct(box->axes[0], motion);
    box->motionOnAxis[1] = -PSVECDotProduct(box->axes[1], motion);
    box->motionOnAxis[2] = -PSVECDotProduct(box->axes[2], motion);
    if ((**(WorldCollisionGrid ***)g_worldData)->isBsp == 1) {
        hit = OBoxHitsBSP((u8 *)box, motion, (BspCell *)cellGroup, time, (RayHit *)hitInfo);
    } else {
        best = *time;
        for (i = 0; i < ((CollisionCellList *)cellGroup)->count; i++) {
            CollisionPoly *poly = &(**(WorldCollisionGrid ***)g_worldData)->polys[((CollisionCellList *)cellGroup)->cellIndices[i]];
            if (poly->lastCollisionFrame != ((WorldRef *)g_worldData)->visitStamp) {
                f32 t;
                poly->lastCollisionFrame = ((WorldRef *)g_worldData)->visitStamp;
                t = OOBHitsPoly((void *)box, (void *)poly, motion, (void *)hitInfo, best);
                if (t < best) {
                    best = t;
                    hit = 1;
                }
            }
        }
        if (hit) {
            *time = best;
        }
    }
    return hit;
}

/* Sweeps an oriented box along a ray against a BSP node: tests the node's leaf segments
 * (OBoxHitsSegment) and the box's corner rays against the tree (RayHitsBSP). On a hit, shortens
 * *tInOut to the nearest hit time and, if hitInfo is given, fills in the hit point, normal and id. */
s32 OBoxHitsBSP(u8 *box, f32 *dir, BspCell *cell, f32 *tInOut, RayHit *hitInfo)
{
    u8 *cornerIdPtr;
    u32 j;
    u32 i;
    s8 hitCorner;
    s8 hitSegment;
    u32 cornerHitId;
    u32 rayHit;
    BspSegment *segment;
    f32 segT;
    Vec4Local cornerPos __attribute__((aligned(16)));
    f64 ray[2];
    f64 hitD1;
    f64 hitD0;
    s32 cornerIds[2] = {0x02030607, 0x00010405};
    f32 t;

    t = *tInOut;
    hitCorner = 0;
    hitSegment = 0;
    if (cell->planeCount == 0 && cell->segmentCount == 0) {
        return 0;
    }
    for (i = 0; i < cell->segmentCount && t > 0.0f; i++) {
        segment = (BspSegment *)(**(WorldCollisionGrid ***)g_worldData)->segments + cell->segmentIndices[i];
        if (segment->visitStamp != ((WorldRef *)g_worldData)->visitStamp) {
            segment->visitStamp = ((WorldRef *)g_worldData)->visitStamp;
            segT = OBoxHitsSegment(box, dir, (u8 *)segment, (u8 *)hitInfo, t);
            if (segT < t) {
                t = segT;
                hitSegment = 1;
                if (hitInfo != NULL) {
                    hitInfo->surfaceId = (**(WorldCollisionGrid ***)g_worldData)->surfaces[segment->surface];
                }
            }
        }
    }
    cornerIdPtr = (u8 *)cornerIds;
    for (j = 0; j < 8 && t > 0.0f; cornerIdPtr++, j++) {
        rayHit = RayHitsBSP((u8 *)((OrientedBox *)box)->corners[*cornerIdPtr], dir, (u8 *)cell, &t, ray);
        if (rayHit != 0) {
            cornerHitId = rayHit;
            hitCorner = 1;
            hitD0 = ray[0];
            cornerPos = *(Vec4Local *)((OrientedBox *)box)->corners[*cornerIdPtr];
            hitD1 = ray[1];
        }
    }
    if (hitSegment == 0 && hitCorner == 0) {
        return 0;
    }
    if (hitInfo != NULL && hitCorner != 0) {
        hitInfo->contact = CONTACT_CORNER;
        hitInfo->surfaceId = cornerHitId;
        hitInfo->point[0] = dir[0] * t + cornerPos.x;
        hitInfo->point[1] = dir[1] * t + cornerPos.y;
        hitInfo->point[2] = dir[2] * t + cornerPos.z;
        hitInfo->unk20[0] = 0;
        hitInfo->unk20[1] = 0;
        ((u32 *)hitInfo->normal)[0] = ((u32 *)&hitD0)[0];
        ((u32 *)hitInfo->normal)[1] = ((u32 *)&hitD0)[1];
        ((u32 *)hitInfo->normal)[2] = ((u32 *)&hitD1)[0];
        ((u32 *)hitInfo->normal)[3] = ((u32 *)&hitD1)[1];
    }
    *tInOut = t;
    return 1;
}


/* Returns 1 if the oriented box touches the BSP cell: first tests the cell's segments
   (each once per visit stamp), then walks the plane tree with the box's 8 corners. */
s32 OBoxHitsBSPZeroTime(u8 *obox, BspCell *cell, void *c) {
    s32 off;
    f32 planeThreshold;
    WorldSegments **world;
    BspSegment *elem;
    u8 *corner;
    u32 nodeIdx;
    u32 i;

    if (cell->planeCount == 0 && cell->segmentCount == 0) {
        return 0;
    }
    i = 0;
    off = 0;
    while (i < cell->segmentCount) {
        world = ((WorldRef *)g_worldData)->world;
        elem = (*world)->segments + *(u16 *)((u8 *)cell->segmentIndices + off);
        if (elem->visitStamp != ((WorldRef *)g_worldData)->visitStamp) {
            elem->visitStamp = ((WorldRef *)g_worldData)->visitStamp;
            if (OBoxHitsSegmentZeroTime(obox, elem, c) != 0) {
                return 1;
            }
        }
        off += 2;
        i += 1;
    }
    for (i = 0; i < 8; i++) {
        nodeIdx = 0;
        if (cell->planeNodes != NULL)
            goto setupPoint;
        goto pointResult;
        {
        walkPoint:
            planeThreshold = 0.0f;
            for (;;) {
                if (Distance_Plane(&cell->planeNodes[nodeIdx], corner) >= planeThreshold) {
                    nodeIdx = cell->planeNodes[nodeIdx].front;
                    if (nodeIdx == TERRAIN_BSP_NO_CHILD) {
                        nodeIdx = 0;
                        break;
                    }
                } else {
                    nodeIdx = cell->planeNodes[nodeIdx].back;
                    if (nodeIdx == TERRAIN_BSP_NO_CHILD) {
                        nodeIdx = 1;
                        break;
                    }
                }
            }
        }
    pointResult:
        if ((s8)nodeIdx) {
            return 1;
        }
    }
    return 0;
setupPoint:
    corner = obox + i * 0x10 + 0x10;
    goto walkPoint;
}
s32 OBoxHitsBSPZeroTimeEdgesOnly(void *box, BspCell *cell, void *hitInfo) {
    s32 edgeIndexOffset;
    s32 candidateIndex;
    u8 *worldGrid;
    u8 *edge;

    /* Tests candidate BSP edges once per collision frame against an oriented box. */
    if (cell->planeCount == 0 && cell->segmentCount == 0) {
        return 0;
    }
    candidateIndex = 0;
    edgeIndexOffset = 0;
    while (candidateIndex < cell->segmentCount) {
        worldGrid = *(u8 **)g_worldData;
        edge = (*(WorldCollisionGrid **)worldGrid)->segments + *(u16 *)((u8 *)cell->segmentIndices + edgeIndexOffset) * 0x30;
        if (((BspSegment *)edge)->visitStamp != ((WorldRef *)g_worldData)->visitStamp) {
            ((BspSegment *)edge)->visitStamp = ((WorldRef *)g_worldData)->visitStamp;
            if (OBoxHitsSegmentZeroTime(box, edge, hitInfo) != 0) {
                return 1;
            }
        }
        edgeIndexOffset += 2;
        candidateIndex++;
    }
    return 0;
}

/* Recursively traces the segment start->end through a BSP tree. On a hit it fills outPlane (hit
 * plane), outT (fraction along the segment) and outPt (hit point), and returns the hit surface's
 * value from the world's table; returns 0 when the segment reaches empty space. */
u32 RayHitsBSP2(void *startv, void *endv, u8 *bsp, u32 nodeIdx, s32 depth, void *outPlane, f32 *outT, void *outPt) {
    f32 deltaFront[4] __attribute__((aligned(16)));
    f32 hitFront[4] __attribute__((aligned(16)));
    f32 deltaBack[4] __attribute__((aligned(16)));
    f32 hitBack[4] __attribute__((aligned(16)));
    TerrainBspNode *node;
    f32 dStart;
    f32 dEnd;
    f32 t;
    u32 result;
#define p0 ((f32 *)startv)
#define p1 ((f32 *)endv)

    node = &((BspCell *)bsp)->planeNodes[nodeIdx];
    dStart = Distance_Plane(node, p0);
    dEnd = Distance_Plane(node, p1);
    if (0.0f == dStart && 0.0f == dEnd) {
        if (node->front == TERRAIN_BSP_NO_CHILD) {
            return 0;
        }
        return RayHitsBSP2(p0, p1, bsp, node->front, depth + 1, outPlane, outT, outPt);
    }
    if (dStart > 0.0f && dEnd < 0.0f) {
        PSVECSubtract((s32)p1, (s32)p0, deltaFront);
        if (dStart != dEnd) {
            t = dStart / (dStart - dEnd);
        } else {
            t = 0.0f;
        }
        hitFront[0] = deltaFront[0] * t + p0[0];
        hitFront[1] = deltaFront[1] * t + p0[1];
        hitFront[2] = deltaFront[2] * t + p0[2];
        if (node->front != TERRAIN_BSP_NO_CHILD) {
            result = RayHitsBSP2(p0, hitFront, bsp, node->front, depth + 1, outPlane, outT, outPt);
            if (result != 0) {
                *outT *= t;
                return result;
            }
        }
        if (node->back != TERRAIN_BSP_NO_CHILD) {
            result = RayHitsBSP2(hitFront, p1, bsp, node->back, depth + 1, outPlane, outT, outPt);
            if (result != 0) {
                *outT = *outT * (g_floatOne - t) + t;
                if (t == *outT) {
                    *(Vec4Words *)outPt = *(Vec4Words *)hitFront;
                    *outT = t;
                    *(Vec4Words *)outPlane = *(Vec4Words *)node;
                    return (**(WorldCollisionGrid ***)g_worldData)->surfaces[node->surface];
                }
                return result;
            }
            return 0;
        }
        *(Vec4Words *)outPt = *(Vec4Words *)hitFront;
        *outT = t;
        *(Vec4Words *)outPlane = *(Vec4Words *)node;
        return (**(WorldCollisionGrid ***)g_worldData)->surfaces[node->surface];
    }
    if (dStart < 0.0f && dEnd > 0.0f) {
        PSVECSubtract((s32)p1, (s32)p0, deltaBack);
        if (dStart != dEnd) {
            t = dStart / (dStart - dEnd);
        } else {
            t = 0.0f;
        }
        hitBack[0] = deltaBack[0] * t + p0[0];
        hitBack[1] = deltaBack[1] * t + p0[1];
        hitBack[2] = deltaBack[2] * t + p0[2];
        if (node->back != TERRAIN_BSP_NO_CHILD) {
            result = RayHitsBSP2(p0, hitBack, bsp, node->back, depth + 1, outPlane, outT, outPt);
            if (result != 0) {
                *outT *= t;
                return result;
            }
        } else {
            *(Vec4Words *)outPt = *(Vec4Words *)hitBack;
            *outT = t;
            *(Vec4Words *)outPlane = *(Vec4Words *)node;
            return (**(WorldCollisionGrid ***)g_worldData)->surfaces[node->surface];
        }
        if (node->front != TERRAIN_BSP_NO_CHILD) {
            result = RayHitsBSP2(hitBack, p1, bsp, node->front, depth + 1, outPlane, outT, outPt);
            if (result != 0) {
                *outT = *outT * (g_floatOne - t) + t;
                if (t == *outT) {
                    *(Vec4Words *)outPt = *(Vec4Words *)hitBack;
                    *outT = t;
                    *(Vec4Words *)outPlane = *(Vec4Words *)node;
                    return (**(WorldCollisionGrid ***)g_worldData)->surfaces[node->surface];
                }
                return result;
            }
        }
        return 0;
    }
    if (dStart > 0.0f || dEnd > 0.0f) {
        if (node->front != TERRAIN_BSP_NO_CHILD) {
            return RayHitsBSP2(p0, p1, bsp, node->front, depth + 1, outPlane, outT, outPt);
        }
        return 0;
    }
    if (node->back != TERRAIN_BSP_NO_CHILD) {
        return RayHitsBSP2(p0, p1, bsp, node->back, depth + 1, outPlane, outT, outPt);
    }
    *(Vec4Words *)outPt = *(Vec4Words *)p0;
    *outT = 0.0f;
    *(Vec4Words *)outPlane = *(Vec4Words *)node;
    return (**(WorldCollisionGrid ***)g_worldData)->surfaces[node->surface];
#undef p0
#undef p1
}

/* Casts a segment from `origin` along `dir` scaled by *t against the BSP tree `box`,
 * and accepts the hit only if it lies within the cell bounds (plus epsilon).
 * On success *t is scaled by the BSP hit fraction. */
u32 RayHitsBSP(u8 *origin, f32 *dir, u8 *box, f32 *t, f64 *hitPlane)
{
    f32 segEnd[4] __attribute__((aligned(16)));
    f32 hitPos[4] __attribute__((aligned(16)));
    f32 hitT[4] __attribute__((aligned(16)));
    u32 hit;
    s32 inBounds;

    hitT[0] = 1.0f;
    segEnd[0] = dir[0] * t[0] + ((f32 *)origin)[0];
    segEnd[1] = dir[1] * t[0] + ((f32 *)origin)[1];
    segEnd[2] = dir[2] * t[0] + ((f32 *)origin)[2];
    hit = RayHitsBSP2(origin, segEnd, box, 0, 0, hitPlane, hitT, hitPos);
    if (hit != 0) {
        if (hitPos[0] < ((f32 *)box)[0] - g_cellBoundsEpsilon ||
            hitPos[0] > ((f32 *)box)[4] + g_cellBoundsEpsilon ||
            hitPos[1] < ((f32 *)box)[1] - g_cellBoundsEpsilon ||
            hitPos[1] > ((f32 *)box)[5] + g_cellBoundsEpsilon ||
            hitPos[2] < ((f32 *)box)[2] - g_cellBoundsEpsilon ||
            hitPos[2] > ((f32 *)box)[6] + g_cellBoundsEpsilon) {
            inBounds = 0;
        } else {
            inBounds = 1;
        }
        if ((s8)inBounds != 0) {
            t[0] = hitT[0] * t[0];
            return hit;
        }
        hit = 0;
    }
    return hit;
}

f32 RayHitsPoly(void *, void *, void *, f32);
typedef struct RayQuad {
    s32 v[4];
} RayQuad;
/* World cell: bounds plus BSP / polygon-index lists. */
typedef struct RayCell {
    f32 boundsMin[3];
    f32 pad_0C;
    f32 boundsMax[3];
    char pad_1C[0x14];
    u32 bspRoot;
    char pad_34[4];
    u32 *polyIndices;
    u32 polyCount;
} RayCell;
/* World polygon: plane quad, last-tested ray id, material index. */
typedef struct RayPoly {
    RayQuad plane;
    char pad_10[8];
    u32 lastRayId;
    u32 materialIndex;
} RayPoly;
/* Ray hit result. */
typedef struct RayHitInfo {
    f32 pos[3];
    char pad_0C[4];
    RayQuad plane;
    char pad_20[8];
    s32 surface;
    char pad_2C[4];
    RayQuad extra;
} RayHitInfo;
typedef struct WorldRayState {
    u8 *data;
    u32 rayId;
} WorldRayState;
s32 RayHitsCell(f32 *rayOrigin, f32 *rayDir, u8 *cellPtr, f32 *rayT, u8 *hitInfoPtr)
{
    RayQuad bspHitPlane __attribute__((aligned(16)));
    f32 bspHitPos[4];
    f32 rayEnd[4];
    f32 bspT;
    s32 result;
    u32 bspHit;
    RayPoly *poly;
    RayPoly *nearestPoly;
    u32 i;
    f32 nearestT;
    f32 polyT;
    s32 inBounds;
#define cell ((RayCell *) cellPtr)
#define hitInfo ((RayHitInfo *) hitInfoPtr)
#define world ((WorldRayState *) g_worldData)

    result = 0;
    if ((**(WorldCollisionGrid ***)g_worldData)->isBsp == 1) {
        if (cell->bspRoot != 0) {
            bspT = g_floatOne;
            rayEnd[0] = rayDir[0] * rayT[0] + rayOrigin[0];
            rayEnd[1] = rayDir[1] * rayT[0] + rayOrigin[1];
            rayEnd[2] = rayDir[2] * rayT[0] + rayOrigin[2];
            bspHit = RayHitsBSP2(rayOrigin, rayEnd, cellPtr, 0, 0, &bspHitPlane, &bspT, bspHitPos);
            if (bspHit != 0) {
                if (bspHitPos[0] < cell->boundsMin[0] - g_cellBoundsEpsilon ||
                    bspHitPos[0] > cell->boundsMax[0] + g_cellBoundsEpsilon ||
                    bspHitPos[1] < cell->boundsMin[1] - g_cellBoundsEpsilon ||
                    bspHitPos[1] > cell->boundsMax[1] + g_cellBoundsEpsilon ||
                    bspHitPos[2] < cell->boundsMin[2] - g_cellBoundsEpsilon ||
                    bspHitPos[2] > cell->boundsMax[2] + g_cellBoundsEpsilon) {
                    inBounds = 0;
                } else {
                    inBounds = 1;
                }
                if ((s8) inBounds != 0) {
                    rayT[0] = bspT * rayT[0];
                } else {
                    bspHit = 0;
                }
            }
            if (bspHit != 0) {
                if (hitInfoPtr != NULL) {
                    hitInfo->plane = bspHitPlane;
                    hitInfo->pos[0] = rayDir[0] * rayT[0] + rayOrigin[0];
                    hitInfo->pos[1] = rayDir[1] * rayT[0] + rayOrigin[1];
                    hitInfo->pos[2] = rayDir[2] * rayT[0] + rayOrigin[2];
                    hitInfo->surface = bspHit;
                    hitInfo->extra = *(RayQuad *) g_zeroVector;
                }
                result = 1;
            }
        }
    } else {
        nearestT = rayT[0];
        nearestPoly = NULL;
        i = 0;
        while (i < cell->polyCount) {
            poly = (RayPoly *) &(**(WorldCollisionGrid ***)g_worldData)->polys[cell->polyIndices[i]];
            if (poly->lastRayId != world->rayId) {
                poly->lastRayId = world->rayId;
                polyT = RayHitsPoly(rayOrigin, rayDir, poly, nearestT);
                if (polyT < nearestT) {
                    nearestT = polyT;
                    nearestPoly = poly;
                }
            }
            i++;
        }
        if (nearestT != rayT[0]) {
            rayT[0] = nearestT;
            if (hitInfoPtr != NULL) {
                hitInfo->plane = nearestPoly->plane;
                hitInfo->pos[0] = rayDir[0] * rayT[0] + rayOrigin[0];
                hitInfo->pos[1] = rayDir[1] * rayT[0] + rayOrigin[1];
                hitInfo->pos[2] = rayDir[2] * rayT[0] + rayOrigin[2];
                hitInfo->surface = (s32) (**(WorldCollisionGrid ***)g_worldData)->surfaces[nearestPoly->materialIndex];
                hitInfo->extra = *(RayQuad *) g_zeroVector;
            }
            result = 1;
        }
    }
    return result;
#undef cell
#undef hitInfo
#undef world
}

static inline u8 *World_GetCell(s32 x, s32 y, s32 z) {
    WorldCollisionGrid *grid = **(WorldCollisionGrid ***)g_worldData;
    s32 idx;
    if (x < 0 || x >= grid->cellCountX) {
        idx = -1;
    } else if (y < 0 || y >= grid->cellCountY) {
        idx = -1;
    } else if (z < 0 || z >= grid->cellCountZ) {
        idx = -1;
    } else {
        idx = z * grid->cellCountX + grid->cellCountZ * (y * grid->cellCountX) + x;
    }
    if (idx == -1) {
        return (u8 *)grid->emptyCell;
    }
    return (u8 *)grid->emptyCell + grid->cellIndex[idx] * WORLD_CELL_SIZE;
}

static inline s32 BSPHitsPoint(BspCell *bsp, f32 *p) {
    f32 t;
    u32 idx = 0;
    if (bsp->planeNodes == NULL) {
        return 0;
    }
    t = 0.0f;
    for (;;) {
        if (Distance_Plane(&bsp->planeNodes[idx], p) >= t) {
            idx = bsp->planeNodes[idx].front;
            if (idx == TERRAIN_BSP_NO_CHILD) {
                return 0;
            }
        } else {
            idx = bsp->planeNodes[idx].back;
            if (idx == TERRAIN_BSP_NO_CHILD) {
                return 1;
            }
        }
    }
}

/* Returns nonzero if the world-space point lies inside solid terrain (looks up its grid cell's BSP). */
s32 VectorHitsTerrain(f32 *point) {
    WorldCollisionGrid *grid;
    s32 cellX, cellY, cellZ;

    if (*(u8 **)g_worldData == NULL || (grid = **(WorldCollisionGrid ***)g_worldData) == NULL) {
        return 0;
    }
    cellX = (s32)((point[0] - grid->origin[0]) / grid->cellSize[0]);
    cellY = (s32)((point[1] - grid->origin[1]) / grid->cellSize[1]);
    cellZ = (s32)((point[2] - grid->origin[2]) / grid->cellSize[2]);
    return BSPHitsPoint((BspCell *)World_GetCell(cellX, cellY, cellZ), point);
}
s32 RayHitsCell(f32 *origin, f32 *dir, u8 *cell, f32 *t, u8 *out);
s32 RayHitsTerrain_Aux3(s32 origin, void *dir, s32 t, s32 hitInfo) {
    WorldCollisionGrid *grid;
    s32 nx, ny, nz;
    s32 ix, iy, iz;
    s32 c;
    f32 fx0, dtZ, fy0, dtY, dtX, fz0, sx, sy, sz, tX, tZ, tmax, tY;

    if (*(u8 **)g_worldData == NULL || **(u8 ***)g_worldData == NULL) {
        return 0;
    }
    grid = **(WorldCollisionGrid ***)g_worldData;
    nx = grid->cellCountX;
    ny = grid->cellCountY;
    nz = grid->cellCountZ;
    fx0 = grid->origin[0];
    fy0 = grid->origin[1];
    fz0 = grid->origin[2];
    sx = grid->cellSize[0];
    sy = grid->cellSize[1];
    sz = grid->cellSize[2];

    World_NextSweep();
    ix = (s32)((((f32 *)origin)[0] - fx0) / sx);
    iy = (s32)((((f32 *)origin)[1] - fy0) / sy);
    iz = (s32)((((f32 *)origin)[2] - fz0) / sz);
    tmax = *(f32 *)t;
    if ((s8)RayHitsCell((f32 *)origin, dir, World_GetCell(ix, iy, iz), (f32 *)t, (u8 *)hitInfo)) {
        return 1;
    }

    tX = tY = tZ = dtX = *(f32 *)t;
    if (((f32 *)dir)[0] >= 0.0f) {
        if (ix < nx - 1 && 0.0f != ((f32 *)dir)[0]) {
            tX = (fx0 + ((ix + 1) * sx - ((f32 *)origin)[0])) / ((f32 *)dir)[0];
        }
    } else if (ix > 0) {
        tX = (fx0 + (ix * sx - ((f32 *)origin)[0])) / ((f32 *)dir)[0];
    }
    if (((f32 *)dir)[1] >= 0.0f) {
        if (iy < ny - 1 && 0.0f != ((f32 *)dir)[1]) {
            tY = (fy0 + ((iy + 1) * sy - ((f32 *)origin)[1])) / ((f32 *)dir)[1];
        }
    } else if (iy > 0) {
        tY = (fy0 + (iy * sy - ((f32 *)origin)[1])) / ((f32 *)dir)[1];
    }
    if (((f32 *)dir)[2] >= 0.0f) {
        if (iz < nz - 1 && 0.0f != ((f32 *)dir)[2]) {
            tZ = (fz0 + ((iz + 1) * sz - ((f32 *)origin)[2])) / ((f32 *)dir)[2];
        }
    } else if (iz > 0) {
        tZ = (fz0 + (iz * sz - ((f32 *)origin)[2])) / ((f32 *)dir)[2];
    }

    if (0.0f != ((f32 *)dir)[0]) {
        dtX = _fabs(sx / ((f32 *)dir)[0]);
    }
    if (0.0f != ((f32 *)dir)[1]) {
        dtY = _fabs(sy / ((f32 *)dir)[1]);
    } else {
        dtY = *(f32 *)t;
    }
    if (0.0f != ((f32 *)dir)[2]) {
        dtZ = _fabs(sz / ((f32 *)dir)[2]);
    } else {
        dtZ = *(f32 *)t;
    }

    while (tX < tmax || tY < tmax || tZ < tmax) {
        if (tX <= tZ && tX <= tY) {
            tX += dtX;
            if (((f32 *)dir)[0] >= 0.0f) {
                c = ++ix;
                ix = (s32)(f32)ix;
                if (ix >= nx) {
                    tX = tmax;
                }
            } else {
                c = --ix;
                ix = (s32)(f32)ix;
                if (ix <= 0) {
                    tX = tmax;
                }
            }
            if (c >= 0 && c < nx) {
                if ((s8)RayHitsCell((f32 *)origin, dir, World_GetCell(c, iy, iz), (f32 *)t, (u8 *)hitInfo)) {
                    return 1;
                }
            }
        } else if (tZ <= tY && tZ <= tX) {
            tZ += dtZ;
            if (((f32 *)dir)[2] >= 0.0f) {
                c = ++iz;
                iz = (s32)(f32)iz;
                if (iz >= nz) {
                    tZ = tmax;
                }
            } else {
                c = --iz;
                iz = (s32)(f32)iz;
                if (iz <= 0) {
                    tZ = tmax;
                }
            }
            if (c >= 0 && c < nz) {
                if ((s8)RayHitsCell((f32 *)origin, dir, World_GetCell(ix, iy, c), (f32 *)t, (u8 *)hitInfo)) {
                    return 1;
                }
            }
        } else {
            tY += dtY;
            if (((f32 *)dir)[1] >= 0.0f) {
                c = ++iy;
                iy = (s32)(f32)iy;
                if (iy >= ny) {
                    tY = tmax;
                }
            } else {
                c = --iy;
                iy = (s32)(f32)iy;
                if (iy <= 0) {
                    tY = tmax;
                }
            }
            if (c >= 0 && c < ny) {
                if ((s8)RayHitsCell((f32 *)origin, dir, World_GetCell(ix, c, iz), (f32 *)t, (u8 *)hitInfo)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}
/* Builds an oriented bounding box (center, 8 corners, half extents, axis pointers)
   in `box` from a local-space min/max bounds and an orientation matrix. */
void BuildOOB(s32 bounds_, void *matrix_, void *box_) {
    void PSVECSubtract(void *, void *, void *);
    f32 yPlus[4] __attribute__((aligned(16)));
    f32 cornerPP[4] __attribute__((aligned(16)));
    f32 cornerPM[4] __attribute__((aligned(16)));
    f32 zOff[4] __attribute__((aligned(16)));
    f32 xOff[4] __attribute__((aligned(16)));
    f32 edgeB[4] __attribute__((aligned(16)));
    f32 edgeA[4] __attribute__((aligned(16)));
    f32 edgeC[4] __attribute__((aligned(16)));
    f32 edgeD[4] __attribute__((aligned(16)));
    f32 localCenter[4] __attribute__((aligned(16)));
    OrientedBox *box = (OrientedBox *)box_;
    BasisMatrix *matrix = (BasisMatrix *)matrix_;
    LocalBounds *bounds = (LocalBounds *)bounds_;
    f32 half = 0.5f;

    box->halfExtent[0] = half * (bounds->max[2] - bounds->min[2]);
    box->halfExtent[1] = half * (bounds->max[0] - bounds->min[0]);
    box->halfExtent[2] = half * (bounds->max[1] - bounds->min[1]);
    box->axes[0] = matrix->axis[2];
    box->axes[1] = matrix->axis[0];
    box->axes[2] = matrix->axis[1];
    PSVECAdd(bounds->min, bounds->max, localCenter);
    PSVECScale(localCenter, 0.5f, localCenter);
    PSVECScale(matrix->axis[2], localCenter[2], box->center);
    AccumulateVector(matrix->axis[0], box->center, box->center, localCenter[0]);
    AccumulateVector(matrix->axis[1], box->center, box->center, localCenter[1]);
    PSVECAdd(matrix->translation, box->center, box->center);
    PSVECScale(box->axes[0], box->halfExtent[0], yPlus);
    PSVECAdd(box->center, yPlus, cornerPP);
    PSVECSubtract(box->center, yPlus, cornerPM);
    PSVECScale(box->axes[2], box->halfExtent[2], zOff);
    PSVECAdd(cornerPP, zOff, edgeB);
    PSVECSubtract(cornerPP, zOff, edgeA);
    PSVECAdd(cornerPM, zOff, edgeC);
    PSVECSubtract(cornerPM, zOff, edgeD);
    PSVECScale(box->axes[1], box->halfExtent[1], xOff);
    PSVECAdd(edgeB, xOff, box->corners[0]);
    PSVECSubtract(edgeB, xOff, box->corners[1]);
    PSVECSubtract(edgeA, xOff, box->corners[2]);
    PSVECAdd(edgeA, xOff, box->corners[3]);
    PSVECAdd(edgeC, xOff, box->corners[4]);
    PSVECSubtract(edgeC, xOff, box->corners[5]);
    PSVECSubtract(edgeD, xOff, box->corners[6]);
    PSVECAdd(edgeD, xOff, box->corners[7]);
    box->lastPoly = 0;
}

/* Builds the oriented box of a car's collision shape: sized from the local bounds, centred on the transformed offset, with its axes pointing at the matrix rows. */
void BuildOOBOffset(s32 bounds_, void *matrix_, void *offset_, void *box_) {
    Struct64 xform __attribute__((aligned(16)));
    OrientedBox *box = (OrientedBox *)box_;
    BasisMatrix *matrix = (BasisMatrix *)matrix_;

    xform = *(Struct64 *)matrix_;
    XformVec(matrix_, offset_, &xform.d[6]);
    BuildOOB(bounds_, &xform, box_);
    box->axes[0] = matrix->axis[2];
    box->axes[1] = matrix->axis[0];
    box->axes[2] = matrix->axis[1];
}

/* Builds a world-space convex hull from a model's PhysicsHull: the vertices moved by the matrix
   (offset by the transformed `offset`), then one plane per face through its first vertex.
   The loops walk byte offsets: indexing def->verts / def->faces changes the codegen. */
void BuildOConvexHullOffset(OConvexHull *hull, PhysicsHull *def, void *matrix, void *offset) {
    u8 normal[16] __attribute__((aligned(16)));
    Struct64 m __attribute__((aligned(16)));
    u32 i;
    m = *(Struct64 *)matrix;
    XformVec(matrix, offset, &m.d[6]);
    for (i = 0; i < def->numVerts; i++) {
        XformVec(&m, def->verts[i], hull->verts[i]);
    }
    for (i = 0; i < def->numFaces; i++) {
        XformVecOrientation(&m, def->faces[i].normal, normal);
        Create_Plane3(hull->planes[i], normal, hull->verts[def->faces[i].vertIndices[0]]);
    }
    hull->owner = def;
    hull->unk3C8 = 0;
    hull->unk3C4 = 0;
    *(Struct16 *)hull->center = *(Struct16 *)&m.d[6];
}
