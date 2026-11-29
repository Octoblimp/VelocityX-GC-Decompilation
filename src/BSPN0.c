/* BSPN0: point and segment tests against a BSP node tree. */

#include "common.h"
#include "Plane.h"

#define BSP_HAS_FRONT   1   /* the front child is the next node */
#define BSP_HAS_BACK    2   /* the back child is backOffset nodes further on */

/* A 32-byte BSP node: its plane, then the child links. */
typedef struct BspNode {
    f32 plane[4];           /* 0x00 */
    u8 flags;               /* 0x10 BSP_HAS_* */
    u8 pad11;
    u16 backOffset;         /* 0x12 in nodes */
    u8 pad14[0x0C];
} BspNode;                  /* 0x20 */

typedef struct Vec4Copy { s32 w[4]; } Vec4Copy;

/* Returns 1 if the point ends up on the solid side of a leaf. */
s8 BSPN0_CollideWithVector(BspNode *node, f32 *point) {
    if (Distance_Plane(node->plane, point) > 0.0f) {
        if (node->flags & BSP_HAS_FRONT) {
            return BSPN0_CollideWithVector(node + 1, point);
        }
        return 0;
    }
    if (node->flags & BSP_HAS_BACK) {
        return BSPN0_CollideWithVector(node + node->backOffset, point);
    }
    return 1;
}

/* Clips the segment p0->p1 against the tree. Returns the node (or hit) that blocks it and
   shortens p1 to the impact point; NULL when the segment is clear. */
BspNode *BSPN0_CollideWithSegment(BspNode *node, BspNode *hit, f32 *p0, f32 *p1) {
    f32 d0;
    f32 d1;
    f32 t;
    f32 mid[4] __attribute__((aligned(16)));
    BspNode *r;

    d0 = Distance_Plane(node->plane, p0);
    d1 = Distance_Plane(node->plane, p1);
    if (d0 >= 0.0f && d1 >= 0.0f) {
        if (node->flags & BSP_HAS_FRONT) {
            return BSPN0_CollideWithSegment(node + 1, hit, p0, p1);
        }
        return NULL;
    }
    if (d0 < 0.0f && d1 < 0.0f) {
        if (node->flags & BSP_HAS_BACK) {
            return BSPN0_CollideWithSegment(node + node->backOffset, hit, p0, p1);
        }
        if (hit != NULL) {
            *(Vec4Copy *)p1 = *(Vec4Copy *)p0;
        }
        return hit;
    }
    if (d0 < 0.0f) {
        if (d1 >= 0.0f) {
            t = d0 / (d0 - d1);
            mid[0] = t * (p1[0] - p0[0]) + p0[0];
            mid[1] = t * (p1[1] - p0[1]) + p0[1];
            mid[2] = t * (p1[2] - p0[2]) + p0[2];
            if (node->flags & BSP_HAS_BACK) {
                r = BSPN0_CollideWithSegment(node + node->backOffset, hit, p0, mid);
                if (r != NULL) {
                    *(Vec4Copy *)p1 = *(Vec4Copy *)mid;
                    return r;
                }
            } else {
                if (hit != NULL) {
                    *(Vec4Copy *)p1 = *(Vec4Copy *)p0;
                }
                return hit;
            }
            if (node->flags & BSP_HAS_FRONT) {
                return BSPN0_CollideWithSegment(node + 1, hit, mid, p1);
            }
            return NULL;
        }
    }
    if (d0 >= 0.0f && d1 < 0.0f) {
        t = d0 / (d0 - d1);
        mid[0] = t * (p1[0] - p0[0]) + p0[0];
        mid[1] = t * (p1[1] - p0[1]) + p0[1];
        mid[2] = t * (p1[2] - p0[2]) + p0[2];
        if (node->flags & BSP_HAS_FRONT) {
            r = BSPN0_CollideWithSegment(node + 1, hit, p0, mid);
            if (r != NULL) {
                *(Vec4Copy *)p1 = *(Vec4Copy *)mid;
                return r;
            }
        }
        if (node->flags & BSP_HAS_BACK) {
            return BSPN0_CollideWithSegment(node + node->backOffset, node, mid, p1);
        }
        *(Vec4Copy *)p1 = *(Vec4Copy *)mid;
        return node;
    }
    return NULL;
}
