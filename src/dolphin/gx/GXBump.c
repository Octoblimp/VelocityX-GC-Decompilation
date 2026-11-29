/* Dolphin SDK GX library: indirect texturing (TEV indirect stages and the indirect texture scale/order). */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

/* Compiler settings this code was built with. */
#pragma optimization_level 2

void GXSetTevIndirect(s32 tev_stage, s32 ind_stage, s32 format, s32 bias_sel, s32 matrix_sel, s32 wrap_s, s32 wrap_t, s32 add_prev, u8 utc_lod, s32 alpha_sel) {
    u32 v;
    u32 w;
    GXData *g = __GXData;

    v = ind_stage & 0xFFFFFFF3;
    v |= format * 4;
    v &= 0xFFFFFF8F;
    v |= bias_sel * 0x10;
    v &= 0xFFFFFE7F;
    v |= alpha_sel << 7;
    v &= 0xFFFFE1FF;
    v |= matrix_sel << 9;
    v &= 0xFFFF1FFF;
    v |= wrap_s << 0xD;
    v &= 0xFFF8FFFF;
    v |= wrap_t << 0x10;
    v &= 0xFFF7FFFF;
    v |= utc_lod << 0x13;
    v &= 0xFFEFFFFF;
    v |= (add_prev << 0x14) & 0x0FF00000;
    *(u8 *)0xCC008000 = 0x61;
    *(u32 *)0xCC008000 = ((tev_stage + 0x10) << 0x18) | (v & 0xFFFFFF);
    g->bpSentNot = 0;
}

/* Sets the S/T coordinate scale (shift amount) of an indirect texture stage
   and writes the BP register that holds it (two stages per register). */
void GXSetIndTexCoordScale(s32 indStage, u32 scaleS, u32 scaleT) {
    u32 *reg;
    switch (indStage) {
    case 0:
        reg = &__GXData->IndTexScale0; *reg = (__GXData->IndTexScale0 & ~0xF) | scaleS;
        reg = &__GXData->IndTexScale0; *reg = (__GXData->IndTexScale0 & ~0xF0) | (scaleT << 4);
        reg = &__GXData->IndTexScale0; *reg = (__GXData->IndTexScale0 & 0xFFFFFF) | 0x25000000;
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = __GXData->IndTexScale0;
        break;
    case 1:
        reg = &__GXData->IndTexScale0; *reg = (__GXData->IndTexScale0 & ~0xF00) | (scaleS << 8);
        reg = &__GXData->IndTexScale0; *reg = (__GXData->IndTexScale0 & ~0xF000) | (scaleT << 12);
        reg = &__GXData->IndTexScale0; *reg = (__GXData->IndTexScale0 & 0xFFFFFF) | 0x25000000;
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = __GXData->IndTexScale0;
        break;
    case 2:
        reg = &__GXData->IndTexScale1; *reg = (__GXData->IndTexScale1 & ~0xF) | scaleS;
        reg = &__GXData->IndTexScale1; *reg = (__GXData->IndTexScale1 & ~0xF0) | (scaleT << 4);
        reg = &__GXData->IndTexScale1; *reg = (__GXData->IndTexScale1 & 0xFFFFFF) | 0x26000000;
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = __GXData->IndTexScale1;
        break;
    case 3:
        reg = &__GXData->IndTexScale1; *reg = (__GXData->IndTexScale1 & ~0xF00) | (scaleS << 8);
        reg = &__GXData->IndTexScale1; *reg = (__GXData->IndTexScale1 & ~0xF000) | (scaleT << 12);
        reg = &__GXData->IndTexScale1; *reg = (__GXData->IndTexScale1 & 0xFFFFFF) | 0x26000000;
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = __GXData->IndTexScale1;
        break;
    }
    __GXData->bpSentNot = 0;
}

/* Sets the number of indirect texture stages in the GX state and marks indirect state dirty. */
void GXSetNumIndStages(u8 nIndStages)
{
  u32 *genMode = &__GXData->genMode;
  *genMode = *genMode;
  *genMode = ((*genMode) & 0xFFF8FFFF) | (nIndStages << 16);
  __GXData->dirtyState |= 6;
}

/* GX: makes TEV stage `tev_stage` use direct (non-indirect) texture coordinates. */
void GXSetTevDirect(s32 tev_stage) {
    GXSetTevIndirect(tev_stage, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

#pragma optimization_level 4
void __GXUpdateBPMask(void) {
    u32 numIndStages, stage, texCoord, indTexMask;
    /* Rebuilds the indirect texture stage mask and sends it when it changes. */
    indTexMask = 0;
    numIndStages = (__GXData->genMode >> 16) & 7;
    for (stage = 0; stage < numIndStages; stage++) {
        switch (stage) {
        case 0:
            texCoord = __GXData->iref & 7;
            break;
        case 1:
            texCoord = (__GXData->iref >> 6) & 7;
            break;
        case 2:
            texCoord = (__GXData->iref >> 12) & 7;
            break;
        case 3:
            texCoord = (__GXData->iref >> 18) & 7;
            break;
        }
        indTexMask |= 1 << texCoord;
    }
    if ((__GXData->bpMask & 255) != indTexMask) {
        __GXData->bpMask = (__GXData->bpMask & 0xFFFFFF00) | indTexMask;
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = __GXData->bpMask;
        __GXData->bpSentNot = 0;
    }
}
/* Flushes the cached texture-state BP register (0x61 command) to the GX FIFO and clears the "BP not sent" flag. */
void __GXFlushTextureState(void)
{
  GXWGFifo.u8 = 0x61;
  if (1)
  {
    GXWGFifo.u32 = __GXData->bpMask;
    __GXData->bpSentNot = 0;
  }
}
