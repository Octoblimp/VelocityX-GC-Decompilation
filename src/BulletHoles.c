/* Bullet holes: textured quads left where shots hit, faded out with age. */

#include "common.h"
#include "TimeHandler.h"
#include "gfx.h"

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

typedef struct CoronaColor {
    u8 r, g, b, a;
} CoronaColor;

#define MAX_BULLET_HOLES 512
#define BULLET_HOLE_FADE_MS 2000 /* a hole fades out over its last two seconds */

/* A bullet hole: a quad drawn with Gfx_Begin_GroupQuadFlat (its first 0x50 bytes). */
typedef struct BulletHole {
    u32 color[4];           /* 0x00 r, g, b, a */
    f32 corners[4][4];      /* 0x10 x, y, z, and the texture coordinate in the first two w */
    s32 life;               /* 0x50 ms left, 0 = free */
    u8 pad54[8];
    u16 texture;            /* 0x5C */
    u16 pad5E;
} BulletHole;               /* 0x60 */

extern BulletHole g_bulletData[MAX_BULLET_HOLES];
extern s32 g_nextBullet;   /* the slot to try next */

void *Gfx_Begin_GroupQuadFlat(s32 texture, s32 blendMode, s32 flags);
void MemCpy32(void *dst, void *src, s32 size);

/* Frees every hole. Slot 0 is never used (see BulletHole_AddSegment). */
void BulletHole_Init(void) {
    s32 i;

    for (i = 0; i < MAX_BULLET_HOLES; i++) {
        g_bulletData[i].life = 0;
    }
    g_nextBullet = 1;
}

/* Ages the holes and fades out the ones in their last two seconds. */
void BulletHole_Heartbeat(void) {
    BulletHole *hole;
    s32 i;
    u32 dt = g_iDeltaTimeMS[0];

    for (i = 0; i < MAX_BULLET_HOLES; i++) {
        hole = &g_bulletData[i];
        if (hole->life > 0) {
            hole->life -= dt;
            if (hole->life <= 0) {
                hole->life = 0;
            } else if (hole->life < BULLET_HOLE_FADE_MS) {
                u32 alpha = (hole->life << 7) / BULLET_HOLE_FADE_MS;
                if (alpha < hole->color[3]) hole->color[3] = alpha;
            }
        }
    }
}

/* Draws the holes, one quad group per run of holes with the same texture. */
void BulletHole_Render(void) {
    BulletHole *hole;
    u32 i;
    u16 texture;
    u32 numQuads;
    u8 *quads;

    numQuads = 0;
    texture = 0xFFFF;
    quads = NULL;
    for (i = 0; i < MAX_BULLET_HOLES; i++) {
        hole = &g_bulletData[i];
        if (hole->life > 0) {
            if (texture != hole->texture) {
                if (numQuads != 0) {
                    Gfx_End_GroupTri(numQuads);
                    numQuads = 0;
                }
                quads = Gfx_Begin_GroupQuadFlat(hole->texture, 7, 0);
                texture = hole->texture;
            }
            MemCpy32(quads, hole, 0x50);
            quads += 0x50;
            numQuads++;
        }
    }
    if (numQuads != 0) Gfx_End_GroupTri(numQuads);
}

/* Adds a hole: a square of half-size `size` about m[3], in the plane of the m[0] and m[1]
   axes. Takes the next free slot after g_nextBullet. */
void BulletHole_AddSegment(f32 (*m)[4], u16 texture, CoronaColor color, s32 life, f32 size)
{
    s32 slot;
    u8 *rgba = (u8 *)&color;
    BulletHole *holes;

    slot = MAX_BULLET_HOLES;
    while (slot-- > 0) {
        if ((u32)g_nextBullet == MAX_BULLET_HOLES) {
            g_nextBullet = 0;
        }
        if (*(s32 *)((u8 *)g_bulletData + g_nextBullet++ * sizeof(BulletHole) + 0x50) == 0) {
            slot = g_nextBullet - 1;
            break;
        }
    }
    /* With every slot in use the loop leaves -1, so this test lets that through and drops a
       hole that found slot 0 instead; BulletHole_Init starts the search at 1. */
    if (slot == 0) {
        return;
    }
    holes = g_bulletData;
    holes[slot].life = life;
    holes[slot].texture = texture;
    holes[slot].color[0] = rgba[0];
    holes[slot].color[1] = rgba[1];
    holes[slot].color[2] = rgba[2];
    holes[slot].color[3] = rgba[3];
    holes[slot].corners[0][3] = 0.0f;
    holes[slot].corners[1][3] = 1.0f;
    holes[slot].corners[0][0] = m[3][0] + m[0][0] * size + m[1][0] * size;
    holes[slot].corners[0][1] = m[3][1] + m[0][1] * size + m[1][1] * size;
    holes[slot].corners[0][2] = m[3][2] + m[0][2] * size + m[1][2] * size;
    holes[slot].corners[1][0] = m[3][0] - m[0][0] * size + m[1][0] * size;
    holes[slot].corners[1][1] = m[3][1] - m[0][1] * size + m[1][1] * size;
    holes[slot].corners[1][2] = m[3][2] - m[0][2] * size + m[1][2] * size;
    holes[slot].corners[3][0] = m[3][0] - m[0][0] * size - m[1][0] * size;
    holes[slot].corners[3][1] = m[3][1] - m[0][1] * size - m[1][1] * size;
    holes[slot].corners[3][2] = m[3][2] - m[0][2] * size - m[1][2] * size;
    holes[slot].corners[2][0] = m[3][0] + m[0][0] * size - m[1][0] * size;
    holes[slot].corners[2][1] = m[3][1] + m[0][1] * size - m[1][1] * size;
    holes[slot].corners[2][2] = m[3][2] + m[0][2] * size - m[1][2] * size;
}

/* .bss */
BulletHole g_bulletData[MAX_BULLET_HOLES];

/* .sbss */
s32 g_nextBullet;
