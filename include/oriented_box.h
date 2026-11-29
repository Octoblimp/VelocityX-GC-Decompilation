#ifndef ORIENTED_BOX_H
#define ORIENTED_BOX_H

#include "common.h"

/* Bounds of a model in its local space, min and max corners. */
typedef struct LocalBounds {
    f32 min[4];
    f32 max[4];
} LocalBounds;

/* Object-to-world transform: three axis rows and the translation. */
typedef struct BasisMatrix {
    f32 axis[3][4];
    f32 translation[4];
} BasisMatrix;

/* Oriented bounding box: centre, 8 corners, half extents, and the axes it was built from. */
typedef struct OrientedBox {
    f32 center[4];          /* 0x00 */
    f32 corners[8][4];      /* 0x10 */
    f32 halfExtent[3];      /* 0x90 along each axis */
    f32 pad_9C;
    f32 *axes[3];           /* 0xA0 */
    u8 padAC[4];
    f32 centerOnAxis[3];    /* 0xB0 the centre projected onto each axis */
    f32 padBC;
    f32 motionOnAxis[3];    /* 0xC0 the motion projected onto each axis */
    void *lastPoly;         /* 0xCC terrain polygon it last hit (OOBHitsPoly) */
} OrientedBox;              /* 0xD0 */

#endif
