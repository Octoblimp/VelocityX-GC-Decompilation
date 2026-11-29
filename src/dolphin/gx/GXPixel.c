/* Dolphin SDK GX library: pixel engine state (fog, blending, z/alpha/color update, pixel format, field mode). */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

extern u32 p2f[]; /* GXSetPixelFmt: pixel format -> PE format table */



/* Compiler settings this code was built with: copy propagation is off for the whole file. */
#pragma optimization_level 2
#pragma opt_propagation off

void GXSetFog(s32 type, u8 *color, f32 startz, f32 endz, f32 nearz, f32 farz) {
    f32 A, B, C;
    f32 a, c;
    s32 B_expn;
    u32 b_s, b_m;
    u32 fog0, fog3;
    u32 abits, cbits;

    if (farz == nearz || endz == startz) {
        A = 0.0f;
        B = 0.5f;
        C = 0.0f;
    } else {
        A = (farz * nearz) / ((farz - nearz) * (endz - startz));
        B = farz / (farz - nearz);
        C = startz / (endz - startz);
    }
    B_expn = 0;
    while (B > 1.0) {
        B *= 0.5f;
        B_expn++;
    }
    while (B > 0.0f && B < 0.5) {
        B *= 2.0f;
        B_expn--;
    }
    c = C;
    a = A / (f32)(1 << (B_expn + 1));
    b_s = B_expn + 1;
    b_m = (u32)(8388638.0f * B);

    abits = *(u32 *)&a;
    cbits = *(u32 *)&c;
    fog0 = ((abits >> 12) & 0x7FF) | ((abits >> 12) & 0x7F800);
    fog0 = (((abits >> 31) << 19) | fog0) & 0xFFFFFF;
    fog3 = ((cbits >> 12) & 0x7FF) | ((cbits >> 12) & 0x7F800);
    fog3 = (type << 21) | (((cbits >> 31) << 19) | fog3);

    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = fog0 | 0xEE000000;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = (b_m & 0xFFFFFF) | 0xEF000000;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = (b_s & 0xFFFFFF) | 0xF0000000;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = (fog3 & 0xFFFFFF) | 0xF1000000;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = (((color[0] << 16) | ((color[1] << 8) | color[2])) & 0xFFFFFF) | 0xF2000000;
    __GXData->bpSentNot = 0;
}
void GXSetFogRangeAdj(u8 enable, u16 center, u16 *table) {
    u32 i;
    u32 range;
    u32 reg;

    if (enable != 0) {
        for (i = 0; i < 10; i += 2) {
            range = (table[i] & 0xFFF) | (table[i + 1] << 12);
            range = (range & ~0xFF000000) | ((0xE9 + (i >> 1)) << 24);
            *(volatile u8 *)0xCC008000 = 0x61;
            *(volatile u32 *)0xCC008000 = range;
        }
    }
    reg = ((center + 0x156) & ~0x400) | (enable << 10);
    reg = (reg & 0xFFFFFF) | 0xE8000000;
    *(volatile u8 *)0xCC008000 = 0x61;
    *(volatile u32 *)0xCC008000 = reg;
    ((u16 *)gx)[1] = 0;
}

/* Configures the PE blend mode (CMODE0, BP reg 0x41) and writes it to the GX FIFO. */
void GXSetBlendMode(s32 type, s32 src_factor, s32 dst_factor, s32 op) {
    u32 blend_en = (type == 1 || type == 3);
    __GXData->cmode0 = (__GXData->cmode0 & ~1) | blend_en;
    __GXData->cmode0 = (__GXData->cmode0 & ~0x800) | (((u32)__cntlzw(3 - type) >> 5) << 11);
    __GXData->cmode0 = (__GXData->cmode0 & ~2) | (((u32)__cntlzw(2 - type) >> 5) << 1);
    __GXData->cmode0 = (__GXData->cmode0 & ~0xF000) | (op << 12);
    __GXData->cmode0 = (__GXData->cmode0 & ~0x700) | (src_factor << 8);
    __GXData->cmode0 = (__GXData->cmode0 & ~0xE0) | (dst_factor << 5);
    __GXData->cmode0 = (__GXData->cmode0 & 0xFFFFFF) | 0x41000000;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->cmode0;
    __GXData->bpSentNot = 0;
}

/* Enables or disables color buffer writes (CMODE0 bit 3) and sends the register to the GX FIFO. */
void GXSetColorUpdate(u8 update) {
    u32 *reg = &__GXData->cmode0;
    *reg = (*reg & ~8) | (update << 3);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->cmode0;
    __GXData->bpSentNot = 0;
}

/* Enables or disables alpha buffer writes (CMODE0 bit 4) and sends the register to the GX FIFO. */
void GXSetAlphaUpdate(u8 update) {
    u32 *reg = &__GXData->cmode0;
    *reg = (*reg & ~0x10) | (update << 4);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->cmode0;
    __GXData->bpSentNot = 0;
}

/* Sets the depth test: enable bit, compare function and update-enable bit in the cached zmode BP register, then writes it to the FIFO. */
void GXSetZMode(u8 compareEnable, s32 compareFunc, u8 updateEnable) {
    __GXData->zmode = (__GXData->zmode & 0xFFFFFFFE) | compareEnable;
    __GXData->zmode = (__GXData->zmode & 0xFFFFFFF1) | (compareFunc * 2);
    __GXData->zmode = (__GXData->zmode & 0xFFFFFFEF) | (updateEnable << 4);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->zmode;
    __GXData->bpSentNot = 0;
}

/* Sets whether Z compare happens before or after texturing (PE control bit 6) and sends the register to the GX FIFO. */
void GXSetZCompLoc(u8 loc) {
    u32 *reg = &__GXData->peCtrl;
    *reg = (*reg & ~0x40) | (loc << 6);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->peCtrl;
    __GXData->bpSentNot = 0;
}

void GXSetPixelFmt(s32 pix_fmt, s32 z_fmt) {
    u32 old = __GXData->peCtrl;
    u32 *p = &p2f[pix_fmt];
    u32 reg;
    u32 v;
    __GXData->peCtrl = (__GXData->peCtrl & ~7) | *p;
    __GXData->peCtrl = (__GXData->peCtrl & 0xFFFFFFC7) | (z_fmt << 3);
    reg = __GXData->peCtrl;
    if (old != reg) {
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = reg;
        v = (pix_fmt == 2) ? 1 : 0;
        __GXData->genMode = (__GXData->genMode & 0xFFFFFDFF) | ((v << 9) & 0x1FE00);
        __GXData->dirtyState |= 4;
    }
    if (*p == 4) {
        u32 *r1d4 = &__GXData->cmode1;
        *r1d4 = (*r1d4 & ~0x600) | (((pix_fmt - 4) << 9) & 0x600);
        __GXData->cmode1 = (__GXData->cmode1 & 0xFFFFFF) | 0x42000000;
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = __GXData->cmode1;
    }
    __GXData->bpSentNot = 0;
}

/* Enables or disables dithering (CMODE0 bit 2) and sends the register to the GX FIFO. */
void GXSetDither(u8 dither) {
    u32 *reg = &__GXData->cmode0;
    *reg = (*reg & ~4) | (dither << 2);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->cmode0;
    __GXData->bpSentNot = 0;
}

/* Sets the destination alpha constant and its enable bit in the GX blend register (BP 0x61), then flushes it to the FIFO. */
void GXSetDstAlpha(u8 enable, u8 alpha) {
    u32 *reg = &__GXData->cmode1;
    *reg = (*reg & ~0xFF) | alpha;
    __GXData->cmode1 = (__GXData->cmode1 & ~0x100) | (enable << 8);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->cmode1;
    __GXData->bpSentNot = 0;
}

volatile unsigned char GXSetFieldMask(s32 odd_mask, s32 even_mask)
{
  u32 v;
  u32 w;
  GXData *g;
  v = (u8) even_mask;
  g = __GXData;
  v = (v & (~2)) | ((odd_mask << 1) & 0x1FE);
  w = (v & 0xFFFFFF) | 0x44000000;
  *((volatile s8 *) 0xCC008000) = 0x61;
  *((volatile u32 *) 0xCC008000) = w;
  g->bpSentNot = 0;
}

/* Sets the GX field mode: updates the field-mode bit in the cached BP register and writes it, then the field mask register (0x68). */
void GXSetFieldMode(u8 fieldMask, u8 fieldMode) {
    u32 *bpFieldReg = &__GXData->lpSize;
    *bpFieldReg = (*bpFieldReg & 0xFFBFFFFF) | (fieldMode << 0x16);
    *(volatile s8 *)0xCC008000 = 0x61;
    *(volatile u32 *)0xCC008000 = __GXData->lpSize;
    __GXFlushTextureState();
    *(volatile s8 *)0xCC008000 = 0x61;
    *(volatile u32 *)0xCC008000 = fieldMask | 0x68000000;
    __GXFlushTextureState();
}
