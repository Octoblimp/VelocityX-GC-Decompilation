/* Dolphin SDK GX library: light objects and the lighting channel colors. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

/* Compiler settings this code was built with. */
#pragma optimization_level 2

typedef struct GXLightObjView {
    char pad_00[0xC];
    u32 color;
    f32 a[3];       /* angle attenuation */
    f32 k[3];       /* distance attenuation */
    f32 lpos[3];
    f32 ldir[3];
} GXLightObjView;

/* Sets a light's distance attenuation coefficients k0, k1, k2. */
void GXInitLightAttnK(void *lightObj, f32 k0, f32 k1, f32 k2) {
    GXLightObjView *lt = (GXLightObjView *)lightObj;
    lt->k[0] = k0;
    lt->k[1] = k1;
    lt->k[2] = k2;
}

/* Sets a light's distance attenuation (k0..k2) from a reference distance and brightness.
   distFunc picks the curve: 1 = inverse, 2 = inverse square, 3 = inverse-square variant, 0 = off. */
void GXInitLightDistAttn(void* lightObj, f32 refDistance, f32 refBrightness, s32 distFunc)
{
 f32 k1, k2, k0;
 GXLightObjView *lt = (GXLightObjView *)lightObj;
 if (refDistance < 0.0f) distFunc=0;
 if (refBrightness <= 0.0f || refBrightness >= 1.0f) distFunc=0;
 switch(distFunc) {
 case 1: k0=1.0f; k1=(1.0f-refBrightness)/(refBrightness*refDistance); k2=0.0f; break;
 case 2: { f32 tmp; f32 tmp2; k0=1.0f; tmp=refBrightness*refDistance; tmp2=0.5f*(1.0f-refBrightness); k1=tmp2/tmp; k2=tmp2/(refDistance*tmp); break; }
 case 3: k0=1.0f; k1=0.0f; k2=(1.0f-refBrightness)/(refDistance*(refBrightness*refDistance)); break;
 case 0:
 default: k0=1.0f; k1=0.0f; k2=0.0f; break;
 }
 lt->k[0]=k0; lt->k[1]=k1; lt->k[2]=k2;
}

/* Sets a light object's position. */
void GXInitLightPos(void *lightObj, f32 x, f32 y, f32 z) {
    GXLightObjView *lt = (GXLightObjView *)lightObj;
    lt->lpos[0] = x;
    lt->lpos[1] = y;
    lt->lpos[2] = z;
}

/* Pack an RGBA color (4 bytes) into the light object's color word. */
void GXInitLightColor(void *lightObj, u8 *color) {
    GXLightObjView *lt = (GXLightObjView *)lightObj;
    lt->color = ((u32)color[0] << 24) | ((u32)color[1] << 16) | ((u32)color[2] << 8) | color[3];
}


/* GX SDK: loads a light object into the hardware light slot selected by the
   GX_LIGHT0..GX_LIGHT7 bit mask `lightMask` (XF light registers 0x600 + id*0x10). */
void GXLoadLightObjImm(u8 *lightObj, s32 lightMask) {
    GXLightObjView *lt_obj = (GXLightObjView *)lightObj;
    u32 id;

    switch (lightMask) {
    case 1:
        id = 0;
        break;
    case 2:
        id = 1;
        break;
    case 4:
        id = 2;
        break;
    case 8:
        id = 3;
        break;
    case 0x10:
        id = 4;
        break;
    case 0x20:
        id = 5;
        break;
    case 0x40:
        id = 6;
        break;
    case 0x80:
        id = 7;
        break;
    default:
        id = 0;
        break;
    }
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = (id * 0x10 + 0x600) | 0xF0000;
    GXWGFifo.u32 = 0;
    GXWGFifo.u32 = 0;
    GXWGFifo.u32 = 0;
    GXWGFifo.u32 = lt_obj->color;
    GXWGFifo.f32 = lt_obj->a[0];
    GXWGFifo.f32 = lt_obj->a[1];
    GXWGFifo.f32 = lt_obj->a[2];
    GXWGFifo.f32 = lt_obj->k[0];
    GXWGFifo.f32 = lt_obj->k[1];
    GXWGFifo.f32 = lt_obj->k[2];
    GXWGFifo.f32 = lt_obj->lpos[0];
    GXWGFifo.f32 = lt_obj->lpos[1];
    GXWGFifo.f32 = lt_obj->lpos[2];
    GXWGFifo.f32 = lt_obj->ldir[0];
    GXWGFifo.f32 = lt_obj->ldir[1];
    GXWGFifo.f32 = lt_obj->ldir[2];
    __GXData->bpSentNot = 1;
}

void GXSetChanAmbColor(s32 chan, u8 *color)
{
    u32 *p;
    u32 idx;
    u32 reg;

    switch (chan) {
    case 0:
        idx = 0;
        reg = ((((((color[2] << 8) & 0xFF00) | ((__GXData->ambColor[0]) & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    case 1:
        idx = 1;
        reg = ((((((color[2] << 8) & 0xFF00) | ((__GXData->ambColor[1]) & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    case 2:
        idx = 0;
        reg = (__GXData->ambColor[0] & 0xFFFFFF00) | color[3];
        break;
    case 3:
        idx = 1;
        reg = (__GXData->ambColor[1] & 0xFFFFFF00) | color[3];
        break;
    case 4:
        idx = 0;
        reg = ((((((color[2] << 8) & 0xFFFFFF00) | (color[3] & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    case 5:
        idx = 1;
        reg = ((((((color[2] << 8) & 0xFFFFFF00) | (color[3] & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    default:
        return;
    }
    *(volatile u8 *)0xCC008000 = 0x10;
    *(volatile u32 *)0xCC008000 = idx + 0x100A;
    *(volatile u32 *)0xCC008000 = reg;
    __GXData->bpSentNot = 1;
    p = (u32 *)(gx + idx * 4);
    /* p[42] = ambColor[idx]: indexing the field directly folds the offset into the index */
    p[42] = reg;
}

void GXSetChanMatColor(s32 chan, u8 *color)
{
    u32 *p;
    u32 idx;
    u32 reg;

    switch (chan) {
    case 0:
        idx = 0;
        reg = ((((((color[2] << 8) & 0xFF00) | ((__GXData->matColor[0]) & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    case 1:
        idx = 1;
        reg = ((((((color[2] << 8) & 0xFF00) | ((__GXData->matColor[1]) & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    case 2:
        idx = 0;
        reg = (__GXData->matColor[0] & 0xFFFFFF00) | color[3];
        break;
    case 3:
        idx = 1;
        reg = (__GXData->matColor[1] & 0xFFFFFF00) | color[3];
        break;
    case 4:
        idx = 0;
        reg = ((((((color[2] << 8) & 0xFFFFFF00) | (color[3] & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    case 5:
        idx = 1;
        reg = ((((((color[2] << 8) & 0xFFFFFF00) | (color[3] & 0xFF)) & 0xFFFF) | ((color[1] << 16) & 0xFFFF0000)) & 0xFFFFFF) | ((color[0] << 24) & 0xFF000000);
        break;
    default:
        return;
    }
    *(volatile u8 *)0xCC008000 = 0x10;
    *(volatile u32 *)0xCC008000 = idx + 0x100C;
    *(volatile u32 *)0xCC008000 = reg;
    __GXData->bpSentNot = 1;
    p = (u32 *)(gx + idx * 4);
    /* p[44] = matColor[idx] (see above) */
    p[44] = reg;
}

/* Sets the number of color channels in the cached genMode register, sends the BP/XF register write, and flags the state dirty. */
void GXSetNumChans(u8 nChans) {
    u32 *mode = &__GXData->genMode;
    u32 n = nChans;
    *mode = (*mode & ~0x70) | (n << 4);
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = 0x1009;
    GXWGFifo.u32 = n;
    __GXData->dirtyState |= 4;
}
