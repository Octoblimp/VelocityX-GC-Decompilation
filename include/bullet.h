#ifndef BULLET_H
#define BULLET_H

#include "common.h"

/* One bullet hole decal, 0x60 bytes. The first 0x50 bytes are the quad's vertex
   data, copied straight into the GX group when the hole is drawn. */
typedef struct BulletHole {
    u32 color[4];    /* 0x00 RGBA, one byte each */
    f32 v0[4];       /* 0x10 */
    f32 v1[4];       /* 0x20 */
    f32 v2[4];       /* 0x30 */
    f32 v3[4];       /* 0x40 */
    s32 state;       /* 0x50 0 = slot free */
    u8 pad_54[0x8];
    u16 kind;        /* 0x5C texture id */
    u8 pad_5E[0x2];
} BulletHole;

#endif
#ifndef BULLET_H
#define BULLET_H

#include "common.h"

/* One bullet hole decal, 0x60 bytes. The first 0x50 bytes are the quad's vertex
   data, copied straight into the GX group when the hole is drawn. */
typedef struct BulletHole {
    u32 color[4];    /* 0x00 RGBA, one byte each */
    f32 v0[4];       /* 0x10 */
    f32 v1[4];       /* 0x20 */
    f32 v2[4];       /* 0x30 */
    f32 v3[4];       /* 0x40 */
    s32 state;       /* 0x50 0 = slot free */
    u8 pad_54[0x8];
    u16 kind;        /* 0x5C texture id */
    u8 pad_5E[0x2];
} BulletHole;

#endif
#ifndef BULLET_H
#define BULLET_H

#include "common.h"

/* One bullet hole decal, 0x60 bytes. The first 0x50 bytes are the quad's vertex
   data, copied straight into the GX group when the hole is drawn. */
typedef struct BulletHole {
    u32 color[4];    /* 0x00 RGBA, one byte each */
    f32 v0[4];       /* 0x10 */
    f32 v1[4];       /* 0x20 */
    f32 v2[4];       /* 0x30 */
    f32 v3[4];       /* 0x40 */
    s32 state;       /* 0x50 0 = slot free */
    u8 pad_54[0x8];
    u16 kind;        /* 0x5C texture id */
    u8 pad_5E[0x2];
} BulletHole;

#endif
#ifndef BULLET_H
#define BULLET_H

#include "common.h"

/* One bullet hole decal, 0x60 bytes. The first 0x50 bytes are the quad's vertex
   data, copied straight into the GX group when the hole is drawn. */
typedef struct BulletHole {
    u32 color[4];    /* 0x00 RGBA, one byte each */
    f32 v0[4];       /* 0x10 */
    f32 v1[4];       /* 0x20 */
    f32 v2[4];       /* 0x30 */
    f32 v3[4];       /* 0x40 */
    s32 state;       /* 0x50 0 = slot free */
    u8 pad_54[0x8];
    u16 kind;        /* 0x5C texture id */
    u8 pad_5E[0x2];
} BulletHole;

#endif
