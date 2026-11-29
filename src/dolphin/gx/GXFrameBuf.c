/* Dolphin SDK GX library: frame buffer setup (render mode overscan, EFB display/texture copies, copy filter). */

#include "common.h"
#include <dolphin/gx.h>
#include <dolphin/gx/GXPriv.h>



void __GetImageTileCount(s32 format, u16 width, u16 height, s32 *tilesX, s32 *tilesY, s32 *pad);

/* Compiler settings this code was built with. */
#pragma optimization_level 2

#define VI_XFBMODE_SF 0
#define VI_PROGRESSIVE 2

/* Adjusts a GXRenderModeObj for TV overscan by inset margins (hor, ver),
 * shrinking the framebuffer/VI dimensions and shifting the VI origin inward. */
void GXAdjustForOverscan(GXRenderModeObj *rmin, GXRenderModeObj *rmout, u16 hor, u16 ver) {
    u32 hor2 = (u16)(hor << 1);
    u32 ver2 = (u16)(ver << 1);
    u32 verf;

    if (rmin != rmout) {
        *rmout = *rmin;
    }
    rmout->fbWidth = rmin->fbWidth - hor2;
    verf = (ver2 * rmin->efbHeight) / rmin->xfbHeight;
    rmout->efbHeight = rmin->efbHeight - verf;
    /* The mode fields are compared as signed values. */
    if ((s32)rmin->xFBmode == VI_XFBMODE_SF && (s32)(rmin->viTVmode & VI_PROGRESSIVE) != VI_PROGRESSIVE) {
        rmout->xfbHeight = rmin->xfbHeight - ver;
    } else {
        rmout->xfbHeight = rmin->xfbHeight - ver2;
    }
    rmout->viWidth = rmin->viWidth - hor2;
    rmout->viHeight = rmin->viHeight - ver2;
    rmout->viXOrigin = rmin->viXOrigin + hor;
    rmout->viYOrigin = rmin->viYOrigin + ver;
}

/* Sets the EFB copy source rectangle (left, top) and size (width, height) through the
 * BP copy-source and copy-size registers. */
void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height) {
    __GXData->cpDispSrc = 0;
    __GXData->cpDispSrc = (__GXData->cpDispSrc & 0xFFFFFC00) | left;
    __GXData->cpDispSrc = (__GXData->cpDispSrc & 0xFFF003FF) | ((top << 0xA) & 0x03FFFC00);
    __GXData->cpDispSrc = (__GXData->cpDispSrc & 0xFFFFFF) | 0x49000000;
    __GXData->cpDispSize = 0;
    __GXData->cpDispSize = (__GXData->cpDispSize & 0xFFFFFC00) | (width - 1);
    __GXData->cpDispSize = (__GXData->cpDispSize & 0xFFF003FF) | ((height - 1) << 0xA);
    __GXData->cpDispSize = (__GXData->cpDispSize & 0xFFFFFF) | 0x4A000000;
}

/* Sets the texture copy source rectangle (left, top, width, height). The values go into the
 * shadow BP registers 0x49 (source origin) and 0x4A (size - 1), which are sent to the hardware. */
void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height) {
 __GXData->cpTexSrc=0;
 {u32 *p=&__GXData->cpTexSrc; *p=(*p&0xfffffc00)|left;}
 {u32 *p=&__GXData->cpTexSrc; *p=(*p&0xfff003ff)|((top<<10)&0x03fffc00);}
 {u32 *p=&__GXData->cpTexSrc; *p=(*p&0xffffff)|0x49000000;}
 __GXData->cpTexSize=0;
 {u32 *p=&__GXData->cpTexSize; *p=(*p&0xfffffc00)|(width-1);}
 {u32 *p=&__GXData->cpTexSize; *p=(*p&0xfff003ff)|((height-1)<<10);}
 {u32 *p=&__GXData->cpTexSize; *p=(*p&0xffffff)|0x4a000000;}
}

/* Sets the EFB copy destination stride (in 32-byte units) in the cached BP register 0x4D at gx+0x1E8. */
void GXSetDispCopyDst(s32 width) {
    u32 *copyDstReg;
    s32 strideBytes;
    __GXData->cpDispStride = 0;
    strideBytes = (u16)(width << 1);
    copyDstReg = &__GXData->cpDispStride;
    *copyDstReg = (*copyDstReg & 0xFFFFFC00) | (strideBytes >> 5);
    __GXData->cpDispStride = (__GXData->cpDispStride & 0xFFFFFF) | 0x4D000000;
}

void GXSetTexCopyDst(u16 wd, u16 ht, s32 fmt, u8 mipmap) {
    u32 rowTiles;
    u32 colTiles;
    u32 cmpTiles;
    u32 peTexFmt;

    __GXData->cpTexZ = 0;
    peTexFmt = fmt & 0xF;
    if (fmt == 0x13) {
        peTexFmt = 0xB;
    }
    switch (fmt) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 0x26:
        __GXData->cpTex = (__GXData->cpTex & ~0x18000) | ((u32)3 << 15);
        break;
    default:
        __GXData->cpTex = (__GXData->cpTex & ~0x18000) | ((u32)2 << 15);
        break;
    }
    __GXData->cpTexZ = (u32)0x10 == (u32)(fmt & 0x10);
    __GXData->cpTex = (__GXData->cpTex & ~0x8) | (peTexFmt & 0x8);
    peTexFmt = peTexFmt & 7;
    __GetImageTileCount(fmt, wd, ht, (s32 *)&rowTiles, (s32 *)&colTiles, (s32 *)&cmpTiles);
    __GXData->cpTexStride = 0;
    __GXData->cpTexStride = (__GXData->cpTexStride & ~0x3FF) | ((u32)(rowTiles * cmpTiles) << 0);
    __GXData->cpTexStride = (__GXData->cpTexStride & ~0xFF000000) | ((u32)0x4D << 24);
    __GXData->cpTex = (__GXData->cpTex & ~0x200) | ((u32)mipmap << 9);
    __GXData->cpTex = (__GXData->cpTex & ~0x70) | ((u32)peTexFmt << 4);
}

/* Sets the field mode (progressive/interlaced copy) bits 12-13 of the cached display-copy BP register; clears them in the texture-copy register. */
void GXSetDispCopyFrame2Field(s32 mode) {
    __GXData->cpDisp = (s32) ((__GXData->cpDisp & 0xFFFFCFFF) | (mode << 0xC));
    __GXData->cpTex = (s32) (__GXData->cpTex & 0xFFFFCFFF);
}

void GXSetCopyClamp(s32 clamp) {
    u8 clmpT = ((clamp & 1) == 1);
    u8 clmpB = ((clamp & 2) == 2) << 1;
    u32 *p;

    p = &__GXData->cpDisp;
    *p = (__GXData->cpDisp & ~1) | clmpT;
    p = &__GXData->cpDisp;
    *p = (__GXData->cpDisp & ~2) | clmpB;
    p = &__GXData->cpTex;
    *p = (*p & ~1) | clmpT;
    p = &__GXData->cpTex;
    *p = (*p & ~2) | clmpB;
}

static inline u32 __GXGetNumXfbLines(u32 efbHt, u32 iScale) {
    u32 count;
    u32 realHt;
    u32 iScaleD;

    count = (efbHt - 1) * 0x100;
    realHt = count / iScale + 1;
    iScaleD = iScale;
    if (iScaleD > 0x80 && iScaleD < 0x100) {
        while (iScaleD % 2 == 0) {
            iScaleD /= 2;
        }
        if (efbHt % iScaleD == 0) {
            realHt++;
        }
    }
    if (realHt > 0x400) {
        realHt = 0x400;
    }
    return realHt;
}

/* Built at level 4 with inlining on, so __GXGetNumXfbLines is inlined. */
#pragma push
#pragma optimization_level 4
/* Sets the vertical scale of the EFB copy to the XFB (yScale = EFB height / XFB height, 256.0f = 1:1),
 * writes the BP scale register and returns the number of XFB lines the copy will produce. */
u32 GXSetDispCopyYScale(f32 yScale) {
    u8 enable;
    u32 iScale;
    u32 efbHt;
    u32 *p;

    iScale = (u32)(256.0f / yScale) & 0x1FF;
    enable = (iScale != 0x100);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = iScale | 0x4E000000;
    __GXData->bpSentNot = 0;
    p = &__GXData->cpDisp;
    *p = (*p & 0xFFFFFBFF) | ((u32)enable << 0xA);
    efbHt = ((__GXData->cpDispSize >> 10) & 0x3FF) + 1;
    return __GXGetNumXfbLines(efbHt, iScale);
}
#pragma pop

void GXSetCopyClear(u8 *clear_clr, u32 clear_z) {
    u32 reg;

    reg = clear_clr[3] << 8;
    reg = __rlwimi(reg, clear_clr[0], 0, 24, 31);
    reg &= 0xFFFFFF;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = reg | 0x4F000000;

    reg = clear_clr[1] << 8;
    reg = __rlwimi(reg, clear_clr[2], 0, 24, 31);
    reg &= 0xFFFFFF;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = reg | 0x50000000;

    clear_z &= 0xFFFFFF;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = clear_z | 0x51000000;

    __GXData->bpSentNot = 0;
}

void GXSetCopyFilter(u8 aa, u8 *p, u8 vf, u8 *f)
{
  u32 regs[4];
  u32 e;
  u32 g;
  if (aa)
  {
    regs[0] = 0;
    regs[0] = (regs[0] & 0x0) | (p[0] << 0);
    regs[0] = (regs[0] & 0xf) | (p[1] << 4);
    regs[0] = (regs[0] & 0xff) | (p[2] << 8);
    regs[0] = (regs[0] & 0xfff) | (p[3] << 12);
    regs[0] = (regs[0] & 0xffff) | (p[4] << 16);
    regs[0] = (regs[0] & 0xfffff) | (p[5] << 20);
    regs[0] = (regs[0] & 0xffffff) | 0x1000000;
    regs[1] = 0;
    regs[1] = (regs[1] & 0x0) | (p[6] << 0);
    regs[1] = (regs[1] & 0xf) | (p[7] << 4);
    regs[1] = (regs[1] & 0xff) | (p[8] << 8);
    regs[1] = (regs[1] & 0xfff) | (p[9] << 12);
    regs[1] = (regs[1] & 0xffff) | (p[10] << 16);
    regs[1] = (regs[1] & 0xfffff) | (p[11] << 20);
    regs[1] = (regs[1] & 0xffffff) | 0x2000000;
    regs[2] = 0;
    regs[2] = (regs[2] & 0x0) | (p[12] << 0);
    regs[2] = (regs[2] & 0xf) | (p[13] << 4);
    regs[2] = (regs[2] & 0xff) | (p[14] << 8);
    if (!g)
    {
    }
    regs[2] = (regs[2] & 0xfff) | (p[15] << 12);
    regs[2] = (regs[2] & 0xffff) | (p[16] << 16);
    regs[2] = (regs[2] & 0xfffff) | (p[17] << 20);
    regs[2] = (regs[2] & 0xffffff) | 0x3000000;
    regs[3] = 0;
    regs[3] = (regs[3] & 0x0) | (p[18] << 0);
    regs[3] = (regs[3] & 0xf) | (p[19] << 4);
    regs[3] = (regs[3] & 0xff) | (p[20] << 8);
    regs[3] = (regs[3] & 0xfff) | (p[21] << 12);
    regs[3] = (regs[3] & 0xffff) | (p[22] << 16);
    regs[3] = (regs[3] & 0xfffff) | (p[23] << 20);
    regs[3] = (regs[3] & 0xffffff) | 0x4000000;
  }
  else
  {
    regs[0] = 0x1666666;
    regs[1] = 0x2666666;
    regs[2] = 0x3666666;
    regs[3] = 0x4666666;
  }
  *((volatile u8 *) 0xCC008000) = 0x61;
  *((volatile u32 *) 0xCC008000) = regs[0];
  *((volatile u8 *) 0xCC008000) = 0x61;
  *((volatile u32 *) 0xCC008000) = regs[1];
  *((volatile u8 *) 0xCC008000) = 0x61;
  *((volatile u32 *) 0xCC008000) = regs[2];
  *((volatile u8 *) 0xCC008000) = 0x61;
  *((volatile u32 *) 0xCC008000) = regs[3];
  if (vf)
  {
    e = 0x53000000;
    e = (e & (~0x3f)) | f[0];
    e = (e & (~0xfc0)) | (f[1] << 6);
    e = (e & (~0x3f000)) | (f[2] << 12);
    e = (e & (~0xfc0000)) | (f[3] << 18);
    g = 0x54000000;
    g = (g & (~0x3f)) | f[4];
    g = (g & (~0xfc0)) | (f[5] << 6);
    g = (g & (~0x3f000)) | (f[6] << 12);
  }
  else
  {
    e = 0x53595000;
    g = 0x54000015;
  }
  {
    GXData *data = __GXData;
    *((volatile u8 *) 0xCC008000) = 0x61;
    *((volatile u32 *) 0xCC008000) = e;
    *((volatile u8 *) 0xCC008000) = 0x61;
    *((volatile u32 *) 0xCC008000) = g;
    data->bpSentNot = 0;
  }
}
/* Sets the gamma bits (7-8) of the display-copy control word in the GX state. */
void GXSetDispCopyGamma(s32 gamma) {
    __GXData->cpDisp = (__GXData->cpDisp & 0xFFFFFE7F) | (gamma << 7);
}

void GXCopyDisp(void *dest, u8 clear)
{
  u32 reg;
  u8 changePeCtrl;
  GXData *g;
  if (clear)
  {
    reg = __GXData->zmode;
    reg = (reg & (~1)) | 1;
    reg = (reg & (~0xE)) | 0xE;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = reg;
    reg = __GXData->cmode0;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = reg & (~3);
  }
  changePeCtrl = 0;
  if (clear || (((__GXData->peCtrl) & 7) == 3))
  {
    reg = __GXData->peCtrl;
    if (((reg >> 6) & 1) == 1)
    {
      changePeCtrl = 1;
      GXWGFifo.u8 = 0x61;
      GXWGFifo.u32 = reg & (~0x40);
    }
  }
  GXWGFifo.u8 = 0x61;
  g = __GXData;
  GXWGFifo.u32 = g->cpDispSrc;
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = g->cpDispSize;
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = g->cpDispStride;
  GXWGFifo.u8 = 0x61;
  GXWGFifo.u32 = ((((u32) dest) >> 5) & 0xFFFFFF) | 0x4B000000;
  g->cpDisp = ((g->cpDisp) & (~0x800)) | (((u32) clear) << 11);
  __GXData->cpDisp = ((__GXData->cpDisp) & (~0x4000)) | 0x4000;
  __GXData->cpDisp = ((__GXData->cpDisp) & 0xFFFFFF) | 0x52000000;
  GXWGFifo.u8 = 0x61;
  g = __GXData;
  GXWGFifo.u32 = g->cpDisp;
  if (clear)
  {
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = g->zmode;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = g->cmode0;
  }
  if (changePeCtrl)
  {
    ;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = __GXData->peCtrl;
  }
  __GXData->bpSentNot = 0;
}

/* Copies the embedded framebuffer to main memory at `dest`, optionally clearing it. */
void GXCopyTex(void *dest, u8 clear) {
    u32 reg; u32 peCtrl; u32 addr; u8 changePeCtrl;
    if (clear) {
        reg=__GXData->zmode; reg=(reg&~1)|1; reg=(reg&~0xE)|0xE;
        GXWGFifo.u8=0x61; GXWGFifo.u32=reg;
        reg=__GXData->cmode0; GXWGFifo.u8=0x61; GXWGFifo.u32=reg&~3;
    }
    changePeCtrl=0; peCtrl=__GXData->peCtrl;
    if (__GXData->cpTexZ!=0 && (peCtrl&7)!=3) { peCtrl=(peCtrl&~7)|3; changePeCtrl=1; }
    if (clear || (peCtrl&7)==3) if (((peCtrl>>6)&1)==1) { changePeCtrl=1; peCtrl&=~0x40; }
    if(changePeCtrl) { GXWGFifo.u8=0x61; GXWGFifo.u32=peCtrl; }
    GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->cpTexSrc;
    GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->cpTexSize;
    GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->cpTexStride;
    addr=(((u32)dest>>5)&0xFFFFFF)|0x4B000000;
    GXWGFifo.u8=0x61; GXWGFifo.u32=addr;
    __GXData->cpTex=(__GXData->cpTex&~0x800)|((u32)clear<<11);
    __GXData->cpTex=(__GXData->cpTex&~0x4000);
    __GXData->cpTex=(__GXData->cpTex&0xFFFFFF)|0x52000000;
    GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->cpTex;
    if(clear) { GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->zmode; GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->cmode0; }
    if(changePeCtrl) { GXWGFifo.u8=0x61; GXWGFifo.u32=__GXData->peCtrl; }
    __GXData->bpSentNot=0;
}

/* Resets the GX bounding box registers to their cleared values (BP regs 0x55 and 0x56) and clears the dirty flags in GX state. */
void GXClearBoundingBox(void) {
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = 0x550003FF;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = 0x560003FF;
    __GXData->bpSentNot = 0;
}
