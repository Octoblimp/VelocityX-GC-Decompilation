/* Dolphin SDK GX library: transforms (projection, matrix loads, viewport, scissor, clip mode). */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

/* State block fields: the cached projection (type + six parameters) at 0x420. */

/* .sdata2 constants */
extern f32 s_floatZero;
extern f32 s_floatOne;
extern f32 s_floatHalf;
/* 342.0f and 16777215.0f: as literals their loads are scheduled earlier (register allocation differs) */
extern f32 lbl_803C88C8;
extern f32 lbl_803C88CC;

void __GXSetRange(f32 nearz, f32 fogEndZ);
void __GXSetMatrixIndex(s32 matIdxAttr);

/* Compiler settings this code was built with. */
#pragma dont_inline on
#pragma optimization_level 2

/* GXProject is built without fused multiply-adds. */
#pragma fp_contract off
void GXProject(f32 *mtx, f32 *proj, f32 *vp, f32 *sx, f32 *sy, f32 *sz, f32 x, f32 y, f32 z) {
    f32 tx, ty, tz;
    f32 a, b, c;
    f32 w;
    f32 k;

    tx = mtx[3] + ((mtx[2] * z) + ((mtx[0] * x) + (mtx[1] * y)));
    ty = mtx[7] + ((mtx[6] * z) + ((mtx[4] * x) + (mtx[5] * y)));
    tz = mtx[11] + ((mtx[10] * z) + ((mtx[8] * x) + (mtx[9] * y)));
    if (s_floatZero == proj[0]) {
        w = s_floatOne / -tz;
        a = (tx * proj[1]) + (tz * proj[2]);
        b = (ty * proj[3]) + (tz * proj[4]);
        c = proj[6] + (tz * proj[5]);
    } else {
        a = proj[2] + (tx * proj[1]);
        b = proj[4] + (ty * proj[3]);
        w = s_floatOne;
        c = proj[6] + (tz * proj[5]);
    }
    k = s_floatHalf;
    *sx = (vp[2] * k) + (vp[0] + (w * (a * vp[2] * k)));
    *sy = (vp[3] * k) + (vp[1] + (w * (-b * vp[3] * k)));
    *sz = vp[5] + (w * (c * (vp[5] - vp[4])));
}
#pragma fp_contract reset

void GXSetProjection(f32 *projectionMatrix, s32 projectionType)
{
    /* Cache and send the selected projection matrix values to GX. */
    __GXData->projType = projectionType;
    __GXData->projMtx[0] = projectionMatrix[0];
    __GXData->projMtx[2] = projectionMatrix[5];
    __GXData->projMtx[4] = projectionMatrix[10];
    __GXData->projMtx[5] = projectionMatrix[11];
    if (projectionType == 1) {
        __GXData->projMtx[1] = projectionMatrix[3];
        __GXData->projMtx[3] = projectionMatrix[7];
    } else {
        __GXData->projMtx[1] = projectionMatrix[2];
        __GXData->projMtx[3] = projectionMatrix[6];
    }
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = 0x61020;
    GXWGFifo.f32 = __GXData->projMtx[0];
    GXWGFifo.f32 = __GXData->projMtx[1];
    GXWGFifo.f32 = __GXData->projMtx[2];
    GXWGFifo.f32 = __GXData->projMtx[3];
    GXWGFifo.f32 = __GXData->projMtx[4];
    GXWGFifo.f32 = __GXData->projMtx[5];
    GXWGFifo.u32 = __GXData->projType;
    __GXData->bpSentNot = 1;
}

/* Copies the current projection (type, then the six matrix parameters) into out[7]. */
void GXGetProjectionv(f32 *out) {
    GXData *state = __GXData;
    u32 type = state->projType;
    out[0] = (f32)type;
    out[1] = __GXData->projMtx[0];
    out[2] = __GXData->projMtx[1];
    out[3] = __GXData->projMtx[2];
    out[4] = __GXData->projMtx[3];
    out[5] = __GXData->projMtx[4];
    out[6] = __GXData->projMtx[5];
}

static void WriteMTXPS4x3(const void *src, void *dst, s32 unused) {
    const double *s = (const double *)src;
    volatile double *d = (volatile double *)dst;
    d[0] = s[0];
    d[0] = s[1];
    d[0] = s[2];
    d[0] = s[3];
    d[0] = s[4];
    d[0] = s[5];
}

static void WriteMTXPS3x3from3x4(f32 *src, f32 *dst) {
    *dst = src[2];
    *dst = src[6];
    *dst = src[10];
}

static void WriteMTXPS4x2(const void *src, void *dst) {
    __builtin_paired_load(0, src, 0);
}

void GXLoadPosMtxImm(f32 *mtx, s32 id) {
    *(u8 *)0xCC008000 = 0x10;
    *(u32 *)0xCC008000 = (id * 4) | 0xB0000;
    WriteMTXPS4x3(mtx, (void *)0xCC008000, 0xCC010000);
}

void GXLoadNrmMtxImm(f32 *mtx, s32 id) {
    *(volatile u8 *)0xCC008000 = 0x10;
    *(volatile u32 *)0xCC008000 = ((id * 3) + 0x400) | 0x80000;
    WriteMTXPS3x3from3x4(mtx, (void *)0xCC008000);
}

void GXSetCurrentMtx(u32 id) {
    u32 *p = &__GXData->matIdxA;
    *p = (*p & ~0x3F) | id;
    __GXSetMatrixIndex(0);
}

#pragma peephole off
/* Loads a texture matrix (3x4 or 2x4, by `type`) into XF memory at matrix id `id`. */
void GXLoadTexMtxImm(u32 mtx, u32 id, s32 type) {
    s32 addr;
    s32 size;
    if (id >= 0x40) {
        addr = ((id - 0x40) * 4) + 0x500;
    } else {
        addr = id * 4;
    }
    if (type == 1) {
        size = 8;
    } else {
        size = 12;
    }
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = addr | ((size - 1) << 16);
    if (type == 0) {
        WriteMTXPS4x3((void *)mtx, (void *)&GXWGFifo, type);
    } else {
        WriteMTXPS4x2((void *)mtx, (void *)&GXWGFifo);
    }
}
#pragma peephole reset

void GXSetViewportJitter(f32 left, f32 top, f32 wd, f32 ht, f32 nearz, f32 farz, u32 field) {
    f32 sx, sy, sz, ox, oy, oz;
    f32 zmin;
    if (field == 0) {
        top -= s_floatHalf;
    }
    sx = wd * s_floatHalf;
    ox = left + sx;
    oy = top + ht * s_floatHalf;
    zmin = lbl_803C88CC * nearz;
    oz = lbl_803C88CC * farz;
    sy = -ht * s_floatHalf;
    ox = lbl_803C88C8 + ox;
    oy = lbl_803C88C8 + oy;
    sz = oz - zmin;
    __GXData->vpLeft = left;
    __GXData->vpTop = top;
    __GXData->vpWd = wd;
    __GXData->vpHt = ht;
    __GXData->vpNearz = nearz;
    __GXData->vpFarz = farz;
    if (__GXData->fgRange != 0) {
        __GXSetRange(nearz, __GXData->fgSideX);
    }
    *(volatile u8 *)0xCC008000 = 0x10;
    *(volatile u32 *)0xCC008000 = 0x5101A;
    *(volatile f32 *)0xCC008000 = sx;
    *(volatile f32 *)0xCC008000 = sy;
    *(volatile f32 *)0xCC008000 = sz;
    *(volatile f32 *)0xCC008000 = ox;
    *(volatile f32 *)0xCC008000 = oy;
    *(volatile f32 *)0xCC008000 = oz;
    __GXData->bpSentNot = 1;
}

#pragma scheduling off
/* Sets the GX viewport rectangle and depth range, with jitter enabled. */
void GXSetViewport(f32 left, f32 top, f32 wd, f32 ht, f32 nearz, f32 farz) {
    GXSetViewportJitter(left, top, wd, ht, nearz, farz, 1);
}
#pragma scheduling reset

/* Reads the current GX viewport (left, top, width, height, near, far) into viewport[6]. */
void GXGetViewportv(f32 *viewport) {
    viewport[0] = __GXData->vpLeft;
    viewport[1] = __GXData->vpTop;
    viewport[2] = __GXData->vpWd;
    viewport[3] = __GXData->vpHt;
    viewport[4] = __GXData->vpNearz;
    viewport[5] = __GXData->vpFarz;
}

#pragma push
#pragma peephole off
/* Sets the scissor rectangle: its corners are offset by 342 (GX's scissor origin) and written to the two BP scissor registers, which are then sent to the GX FIFO. */
void GXSetScissor(s32 left, s32 top, s32 width, s32 height)
{
  u32 x0 = ((u32) left) + 342;
  u32 y0 = ((u32) top) + 342;
  u32 bm;
  {
    u32 *p = &__GXData->suScis0;
    *p = ((*p) & 0xFFFFF800) | y0;
  }
  {
    u32 *p = &__GXData->suScis0;
    *p = ((*p) & 0xFF800FFF) | (x0 << 12);
  }
  {
    u32 *p = &__GXData->suScis1;
    u32 rt;
    *p = ((*p) & 0xFFFFF800) | ((y0 + ((u32) height)) - 1);
  }
  {
    u32 *p = &__GXData->suScis1;
    *p = ((*p) & 0xFF800FFF) | ((((x0 + ((u32) width)) - 1) << 3) << 9);
  }
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = __GXData->suScis0;
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = __GXData->suScis1;
  __GXData->bpSentNot = 0;
}
#pragma pop

void GXSetScissorBoxOffset(s32 x_off, s32 y_off) {
    u32 a = (u32)(x_off + 0x156) >> 1;
    u32 b = (u32)(y_off + 0x156) >> 1;
    u32 v = (a & 0xFFF003FF) | (b << 10);
    *(s8 *)0xCC008000 = 0x61;
    *(s32 *)0xCC008000 = (v & 0xFFFFFF) | 0x59000000;
    __GXData->bpSentNot = 0;
}

/* Writes the clip-mode value to the XF clip-disable register (0x1005) via the FIFO and marks GX state dirty. */
void GXSetClipMode(s32 mode) {
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = 0x1005;
    GXWGFifo.u32 = mode;
    __GXData->bpSentNot = 1;
}

void __GXSetMatrixIndex(s32 matIdxAttr) {
    GXData *p = __GXData;
    u32 reg;
    if (matIdxAttr < 5) {
        *(volatile u8 *) 0xCC008000 = 8;
        *(volatile u8 *) 0xCC008000 = 0x30;
        reg = p->matIdxA;
        *(volatile u32 *) 0xCC008000 = reg;
        *(volatile u8 *) 0xCC008000 = 0x10;
        *(volatile u32 *) 0xCC008000 = 0x1018;
        *(volatile u32 *) 0xCC008000 = reg;
    } else {
        *(volatile u8 *) 0xCC008000 = 8;
        *(volatile u8 *) 0xCC008000 = 0x40;
        reg = p->matIdxB;
        *(volatile u32 *) 0xCC008000 = reg;
        *(volatile u8 *) 0xCC008000 = 0x10;
        *(volatile u32 *) 0xCC008000 = 0x1019;
        *(volatile u32 *) 0xCC008000 = reg;
    }
    __GXData->bpSentNot = 1;
}
