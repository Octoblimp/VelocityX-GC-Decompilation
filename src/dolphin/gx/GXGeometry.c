/* Dolphin SDK GX library: geometry state (dirty-state flush, primitive begin, line/point size, cull mode). */

#include "common.h"
#include <dolphin/gx/GXPriv.h>


#pragma optimization_level 2
/* Flushes pending GX state (texture, indirect, gen mode, VCD, VAT) and clears the dirty flags. */
void __GXSetDirtyState(void) {
    u32 dirty = __GXData->dirtyState;
    if (dirty & 1) __GXSetSUTexRegs();
    if (__GXData->dirtyState & 2) __GXUpdateBPMask();
    if (__GXData->dirtyState & 4) __GXSetGenMode();
    if (__GXData->dirtyState & 8) __GXSetVCD();
    if (__GXData->dirtyState & 0x10) __GXSetVAT();
    if (__GXData->dirtyState & 0x18) __GXCalculateVLim();
    __GXData->dirtyState = 0;
}

/* Applies pending GX state and starts a primitive through the FIFO. */
void GXBegin(u32 primitiveAndVertexFormat, u32 vertexFormatHigh, u16 vertexCount) {
    /* Flushes pending GX state, then begins a primitive through the write-gather pipe. */
    u32 dirty = __GXData->dirtyState;
    if (dirty != 0) {
        if (dirty & 1) {
            __GXSetSUTexRegs();
        }
        if (__GXData->dirtyState & 2) {
            __GXUpdateBPMask();
        }
        if (__GXData->dirtyState & 4) {
            __GXSetGenMode();
        }
        if (__GXData->dirtyState & 8) {
            __GXSetVCD();
        }
        if (__GXData->dirtyState & 0x10) {
            __GXSetVAT();
        }
        if (__GXData->dirtyState & 0x18) {
            __GXCalculateVLim();
        }
        __GXData->dirtyState = 0;
    }
    if (*(u32 *)&__GXData->vNumNot == 0) { /* vNumNot and bpSentNot both clear */
        __GXSendFlushPrim();
    }
    GXWGFifo.u8 = vertexFormatHigh | primitiveAndVertexFormat;
    GXWGFifo.u16 = vertexCount;
}

void __GXSendFlushPrim(void) {
    volatile u32 *fifo = (volatile u32 *)0xCC008000;
    u16 nVerts = __GXData->vNum;
    u16 nAttrs = __GXData->vLim;
    u32 count = nVerts * nAttrs;
    u32 words;
    u32 i;
    *(volatile u8 *)fifo = 0x98;
    *(volatile u16 *)fifo = nVerts;
    words = (count + 3) >> 2;
    if (count != 0) {
        for (i = words >> 3; i != 0; i--) {
            *fifo = 0; *fifo = 0; *fifo = 0; *fifo = 0;
            *fifo = 0; *fifo = 0; *fifo = 0; *fifo = 0;
        }
        for (i = words & 7; i != 0; i--)
            *fifo = 0;
    }
    __GXData->bpSentNot = 1;
}

/* Sets the line width and texture offset in the GX line/point size BP register (0x61) and marks state dirty. */
void GXSetLineWidth(u8 width, u32 texOffsets) {
    u32 *lpSize = &__GXData->lpSize;
    *lpSize = (*lpSize & ~0xFF) | width;
    __GXData->lpSize = (__GXData->lpSize & ~0x70000) | (texOffsets << 16);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->lpSize;
    __GXData->bpSentNot = 0;
}

/* Sets the point size and texture offset bits in the GX raster register (0x61 BP command). */
void GXSetPointSize(u8 pointSize, u32 texOffsets) {
    u32 *lpSize = &__GXData->lpSize;
    *lpSize = (*lpSize & ~0xFF00) | (pointSize << 8);
    __GXData->lpSize = (__GXData->lpSize & ~0x380000) | (texOffsets << 19);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->lpSize;
    __GXData->bpSentNot = 0;
}

/* Enables or disables texture coordinate offsets for lines and points on one coord (writes the SU_TS0 BP register). */
void GXEnableTexOffsets(u32 coord, u8 line_enable, u8 point_enable) {
    u32 off = coord * 4;
    /* element 0x2E of the shifted view is suTs0[coord] (0xB8); the field form changes the code */
    u32 *suTs0 = (u32 *)(gx + off);
    u32 *suTs0Point;
    u32 *suTs0Out;
    suTs0[0x2E] = (suTs0[0x2E] & ~0x40000) | ((u32)line_enable << 18);
    suTs0Point = (u32 *)(gx + off);
    suTs0Point[0x2E] = (suTs0Point[0x2E] & ~0x80000) | ((u32)point_enable << 19);
    GXWGFifo.u8 = 0x61;
    suTs0Out = (u32 *)(gx + off);
    GXWGFifo.u32 = suTs0Out[0x2E];
    __GXData->bpSentNot = 0;
}

/* Sets the cull mode in the cached genMode register, swapping the front/back values (GX_CULL_FRONT <-> GX_CULL_BACK), and flags the state dirty. */
void GXSetCullMode(s32 mode)
{
  u8 *gxs;
  s32 hwMode;
  hwMode = mode;
  switch (hwMode)
  {
    case 1:
      if (1)
    {
      hwMode = 2;
      break;
    }

    case 2:
      hwMode = 1;
      break;

  }

  __GXData->genMode = (__GXData->genMode & 0xFFFF3FFF) | (hwMode << 0xE);
  ((GXData *)(gxs = gx))->dirtyState |= 4;
}

void GXSetCoPlanar(s32 enable) {
    GXData *p = __GXData;
    u32 *reg = &p->genMode;
    u32 v;

    v = *reg;
    *reg = (v & 0xFFF7FFFF) | ((enable << 0x13) & 0x07F80000);
    *(volatile s8 *) 0xCC008000 = 0x61;
    *(volatile u32 *) 0xCC008000 = 0xFE080000;
    *(volatile s8 *) 0xCC008000 = 0x61;
    *(volatile u32 *) 0xCC008000 = __GXData->genMode;
}

void __GXSetGenMode(void) {
    *(volatile s8 *) 0xCC008000 = 0x61;
    *(volatile u32 *) 0xCC008000 = __GXData->genMode;
    __GXData->bpSentNot = 0;
}
