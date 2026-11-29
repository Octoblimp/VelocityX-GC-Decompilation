/* Dolphin SDK GX library: TEV (texture environment) stage setup. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>



/* Compiler settings this code was built with. */
#pragma optimization_level 2

/* Sets the four color inputs (a, b, c, d) of a TEV stage and writes the register to the GX FIFO. */
void GXSetTevColorIn(s32 stage, s32 a, s32 b, s32 c, s32 d) {
    u32 *tevColorReg = &__GXData->tevc[stage];
    *tevColorReg = (*tevColorReg & 0xFFFF0FFF) | (a << 12);
    *tevColorReg = (*tevColorReg & 0xFFFFF0FF) | (b << 8);
    *tevColorReg = (*tevColorReg & 0xFFFFFF0F) | (c << 4);
    *tevColorReg = (*tevColorReg & 0xFFFFFFF0) | d;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *tevColorReg;
    __GXData->bpSentNot = 0;
}

/* Sets the four alpha inputs (a, b, c, d) of a TEV stage and writes the register to the GX FIFO. */
void GXSetTevAlphaIn(s32 stage, s32 a, s32 b, s32 c, s32 d) {
    u32 *reg = &__GXData->teva[stage];
    *reg = (*reg & 0xFFFF1FFF) | (a << 13);
    *reg = (*reg & 0xFFFFE3FF) | (b << 10);
    *reg = (*reg & 0xFFFFFC7F) | (c << 7);
    *reg = (*reg & 0xFFFFFF8F) | (d << 4);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *reg;
    __GXData->bpSentNot = 0;
}

/* Sets the color combiner of TEV stage `stage` in the cached BP register at gx and sends it to the GX FIFO. */
void GXSetTevColorOp(s32 stage, s32 op, s32 bias, s32 scale, s32 clamp, s32 out_reg) {
    u32 *reg = &__GXData->tevc[stage];
    *reg = (*reg & 0xFFFBFFFF) | ((op << 0x12) & 0x40000);
    if (op <= 1) {
        *reg = (*reg & 0xFFCFFFFF) | (scale << 0x14);
        *reg = (*reg & 0xFFFCFFFF) | (bias << 0x10);
    } else {
        *reg = (*reg & 0xFFCFFFFF) | ((op << 0x13) & 0x300000);
        *reg = (*reg & 0xFFFCFFFF) | 0x30000;
    }
    *reg = (*reg & 0xFFF7FFFF) | ((clamp << 0x13) & 0x07F80000);
    *reg = (*reg & 0xFF3FFFFF) | (out_reg << 0x16);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *reg;
    __GXData->bpSentNot = 0;
}

/* Sets the alpha combiner of TEV stage `stage` in the cached BP register at gx and sends it to the GX FIFO. */
void GXSetTevAlphaOp(s32 stage, s32 op, s32 bias, s32 scale, s32 clamp, s32 out_reg) {
    u32 *reg = &__GXData->teva[stage];
    *reg = (*reg & 0xFFFBFFFF) | ((op << 0x12) & 0x40000);
    if (op <= 1) {
        *reg = (*reg & 0xFFCFFFFF) | (scale << 0x14);
        *reg = (*reg & 0xFFFCFFFF) | (bias << 0x10);
    } else {
        *reg = (*reg & 0xFFCFFFFF) | ((op << 0x13) & 0x300000);
        *reg = (*reg & 0xFFFCFFFF) | 0x30000;
    }
    *reg = (*reg & 0xFFF7FFFF) | ((clamp << 0x13) & 0x07F80000);
    *reg = (*reg & 0xFF3FFFFF) | (out_reg << 0x16);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *reg;
    __GXData->bpSentNot = 0;
}

void GXSetTevColor(s32 id, u8 *color) {
    u32 w1 = ((u32)color[3] << 12) | color[0];
    u32 w2 = ((u32)color[1] << 12) | color[2];
    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = ((0xE0 + id * 2) << 24) | (w1 & 0xFFFFF);
    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = ((0xE1 + id * 2) << 24) | (w2 & 0xFFFFF);
    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = ((0xE1 + id * 2) << 24) | (w2 & 0xFFFFF);
    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = ((0xE1 + id * 2) << 24) | (w2 & 0xFFFFF);
    __GXData->bpSentNot = 0;
}

void GXSetTevColorS10(s32 id, s16 *color) {
    u32 w1;
    u32 w2;

    w1 = (color[3] & 0x7FF) << 12;
    w1 = (w1 & ~0x7FF) | (color[0] & 0x7FF);
    w2 = (color[1] & 0x7FF) << 12;
    w2 = (w2 & ~0x7FF) | (color[2] & 0x7FF);

    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = ((0xE0 + id * 2) << 24) | (w1 & 0x7FFFFF);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = ((0xE1 + id * 2) << 24) | (w2 & 0x7FFFFF);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = ((0xE1 + id * 2) << 24) | (w2 & 0x7FFFFF);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = ((0xE1 + id * 2) << 24) | (w2 & 0x7FFFFF);
    __GXData->bpSentNot = 0;
}

void GXSetTevKColor(s32 id, u8 *color) {
    u32 ra = (u32)color[3] << 12;
    u32 bg = (u32)color[1] << 12;
    u32 reg1, reg2;

    ra |= color[0];
    bg |= color[2];

    reg1 = ((0xE0 + id * 2) << 24) | 0x800000 | (ra & 0xFFFFF);
    reg2 = ((0xE1 + id * 2) << 24) | 0x800000 | (bg & 0xFFFFF);

    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = reg1;
    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = reg2;
    __GXData->bpSentNot = 0;
}

/* Selects the constant color for TEV stage `stage` (two stages per register: odd stages use the high field) and writes the BP register. */
void GXSetTevKColorSel(s32 stage, s32 sel)
{
    u32 *reg = &__GXData->tevKsel[stage >> 1];
    if (stage & 1) {
        *reg = (*reg & 0xFFF83FFF) | (sel << 14);
    } else {
        *reg = (*reg & 0xFFFFFE0F) | (sel << 4);
    }
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *reg;
    __GXData->bpSentNot = 0;
}

/* Selects the constant alpha (KASEL) for a TEV stage: two stages share each BP register
   (even stage in bits 9-13, odd in bits 19-23), which is updated and written to the FIFO. */
void GXSetTevKAlphaSel(s32 stage, s32 sel)
{
    u32 *reg = &__GXData->tevKsel[stage >> 1];
    if (stage & 1) {
        *reg = (*reg & 0xFF07FFFF) | (sel << 19);
    } else {
        *reg = (*reg & 0xFFFFC1FF) | (sel << 9);
    }
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *reg;
    __GXData->bpSentNot = 0;
}

/* Selects the texture/raster swap table for a TEV stage by writing the swap fields of its BP ksel register. */
void GXSetTevSwapMode(s32 stage, s32 rasSwap, s32 texSwap)
{
    u32 *reg = &__GXData->teva[stage];
    u32 v;
    *reg = (*reg & ~3) | rasSwap;
    v = texSwap << 2;
    *reg = (*reg & ~0xC) | v;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *reg;
    __GXData->bpSentNot = 0;
}

/* Sets swap table `table`: which colour channel (0-3 = R,G,B,A) each output channel takes.
   Writes the red/green pair and the blue/alpha pair to their TEV_KSEL BP registers. */
void GXSetTevSwapModeTable(s32 table, s32 red, s32 green, s32 blue, s32 alpha) {
    s32 i = table * 2;
    u32 *kselBA;
    u32 *kselRG = &__GXData->tevKsel[i];

    *kselRG = (*kselRG & 0xFFFFFFFC) | red;
    *kselRG = (*kselRG & 0xFFFFFFF3) | (green << 2);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *kselRG;
    kselBA = &__GXData->tevKsel[i + 1];

    *kselBA = (*kselBA & 0xFFFFFFFC) | blue;
    *kselBA = (*kselBA & 0xFFFFFFF3) | (alpha << 2);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *kselBA;
    __GXData->bpSentNot = 0;
}

/* Sets the alpha-test comparison (TEV alpha compare BP register 0xF3) and marks the GX state dirty. */
void GXSetAlphaCompare(s32 comp0, s32 ref0, s32 op, s32 comp1, s32 ref1) {
    u32 refs;
    u32 reg;
    u32 bpWord;
    GXData *gxs;
    refs = (u8)ref1 << 8;
    gxs = __GXData;
    refs = (refs & ~0xFF) | (ref0 & 0xFF);
    reg = comp0 << 16;
    reg = (reg & ~0xFFFF) | (refs & 0xFFFF);
    reg = (reg & ~0x00380000) | (comp1 << 19);
    reg = (reg & ~0x00C00000) | (op << 22);
    bpWord = (reg & 0xFFFFFF) | 0xF3000000;
    *(volatile s8 *)0xCC008000 = 0x61;
    *(volatile u32 *)0xCC008000 = bpWord;
    gxs->bpSentNot = 0;
}

/* Configures Z-texturing: texture op, Z format (GX_TF_Z8/Z16/Z24X8 = 0x11/0x13/0x16) and bias. */
void GXSetZTexture(s32 op, s32 format, s32 bias)
{
  unsigned long zFmtBits;
  u32 zFmt;
  u32 biasReg;
  u32 opReg;
  biasReg = (bias & 0xFFFFFF) | 0xF4000000;
  switch (format)
  {
    case 0x11:
      zFmt = 0;
      break;

    case 0x13:
      zFmt = 1;
      break;

    case 0x16:
      zFmt = 2;
      break;

    default:
      zFmt = 2;
      break;

  }

  zFmtBits = zFmt & 0xFFFFFFF3;
  opReg = zFmtBits;
  opReg |= op << 2;
  opReg &= 0xFFFFFF;
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = biasReg;
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = opReg | 0xF5000000;
  __GXData->bpSentNot = 0;
}

/* Sets the texcoord, texture map and colour channel for a TEV stage (GXSetTevOrder). */
void GXSetTevOrder(s32 stage, s32 coord, s32 map, s32 color) {
    extern s32 gx_tev_color_chan_to_ras[];
    u32 *ptref; u32 tmap; u32 tcoord; s32 rasc; u32 *texCoordEnable; s32 pairIdx;
    pairIdx = stage / 2;
    ptref = &__GXData->tref[pairIdx];   /* TREF register shared by two stages */
    /* byte-offset form kept: the GXData field form folds the field offset into the index and changes the code */
    ((u32 *)(gx + 0x49C))[stage] = map;                /* per-stage texmap */
    tmap = map & ~0x100;
    tcoord = (tmap >= 8) ? 0 : tmap;
    if (coord >= 8) {
        texCoordEnable = &__GXData->tevTcEnab;
        *texCoordEnable &= ~(1 << stage);
        coord = 0;
    } else {
        texCoordEnable = &__GXData->tevTcEnab;
        *texCoordEnable |= (1 << stage);
    }
    if (stage & 1) {
        *ptref = (*ptref & 0xFFFF8FFF) | (tcoord << 12);
        *ptref = (*ptref & 0xFFFC7FFF) | (coord << 15);
        rasc = (color == 0xFF) ? 7 : gx_tev_color_chan_to_ras[color];
        *ptref = (*ptref & 0xFFC7FFFF) | (rasc << 19);
        *ptref = (*ptref & 0xFFFBFFFF) | (((map != 0xFF) && !(map & 0x100)) << 18);
    } else {
        *ptref = (*ptref & 0xFFFFFFF8) | tcoord;
        *ptref = (*ptref & 0xFFFFFFC7) | (coord << 3);
        rasc = (color == 0xFF) ? 7 : gx_tev_color_chan_to_ras[color];
        *ptref = (*ptref & 0xFFFFFC7F) | (rasc << 7);
        *ptref = (*ptref & 0xFFFFFFBF) | (((map != 0xFF) && !(map & 0x100)) << 6);
    }
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *ptref;
    __GXData->bpSentNot = 0;
    __GXData->dirtyState |= 1;
}

/* Sets the number of active TEV stages (bits 10-13 of the genMode register) and flags GX state dirty. */
void GXSetNumTevStages(u8 nStages) {
    u32 *genMode = &__GXData->genMode;
    u32 n = nStages - 1;
    *genMode = (*genMode & ~0x3C00) | (n << 10);
    __GXData->dirtyState |= 4;
}
