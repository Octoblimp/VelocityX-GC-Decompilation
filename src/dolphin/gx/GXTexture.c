/* Dolphin SDK GX library: texture objects, TMEM cache/TLUT regions and the texture setup registers. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

/* BP register ids per texture map, and the GX->hardware filter mode table (.sdata). */
extern u8 GXTexMode0Ids[8];
extern u8 GXTexMode1Ids[8];
extern u8 GXTexImage0Ids[8];
extern u8 GXTexImage1Ids[8];
extern u8 GXTexImage2Ids[8];
extern u8 GXTexImage3Ids[8];
extern u8 GXTexTlutIds[8];
extern u8 GX2HWFiltConv[8];

/* GXTexObj as stored by GXInitTexObj (0x20 bytes). */
typedef struct GXTexObjX { u32 mode0; u32 mode1; u32 image0; u32 image3; u32 userData; u32 fmt; u32 tlutName; u16 loadCnt; u8 loadFmt; u8 flags; } GXTexObjX;

void *memset(void *, int, u32);

/* Compiler settings this code was built with. */
#pragma optimization_level 2

void __GetImageTileCount(s32 format, u16 width, u16 height, s32 *tilesX, s32 *tilesY, s32 *pad)
{
    s32 shiftY, shiftX;
    s32 isRGBA;
    s32 one = 1;
    switch(format) {
    case 0: case 8: case 14: case 24: case 38: case 56: shiftX=3; shiftY=3; break;
    case 1: case 2: case 9: case 17: case 34: case 44: shiftX=3; shiftY=2; break;
    case 3: case 4: case 5: case 6: case 12: case 13: case 16: case 20: case 21: case 25: case 27: case 33: case 39: case 41: case 48: case 49: case 50: case 51: case 52: case 53: case 57: case 58: case 59: case 60: shiftX=2; shiftY=2; break;
    default: shiftX=0; shiftY=0; break;
    }
    if (!width) width=1;
    if (!height) height=1;
    *tilesX=(width+((one<<shiftX)-1))>>shiftX;
    *tilesY=(height+((one<<shiftY)-1))>>shiftY;
    isRGBA = 0;
    if (format==6 || format==22) isRGBA = 1;
    *pad = isRGBA ? 2 : 1;
}

/* Dolphin SDK GX: initializes a texture object (wrap modes, filter/LOD setup,
 * size, format, image address and the cache-load format/tile count). */
void GXInitTexObj(u32 *obj, u32 image_ptr, u16 width, u16 height, u32 format, s32 wrap_s, s32 wrap_t, u8 mipmap) {
    GXTexObjX *t = (GXTexObjX *)obj;
    u32 padding[2];
    u32 lg2;
    u16 shift_s, shift_t;
    memset(t, 0, 0x20);
    t->mode0 = (t->mode0 & ~3) | wrap_s;
    t->mode0 = (t->mode0 & ~0xC) | (wrap_t << 2);
    t->mode0 = (t->mode0 & ~0x10) | 0x10;
    if (mipmap) {
        t->flags |= 1;
        if (format - 8 <= 2) {
            t->mode0 = (t->mode0 & ~0xE0) | 0xA0;
        } else {
            t->mode0 = (t->mode0 & ~0xE0) | 0xC0;
        }
        if (width > height) {
            lg2 = 31 - __cntlzw(width);
        } else {
            lg2 = 31 - __cntlzw(height);
        }
        t->mode1 = (t->mode1 & ~0xFF00) | ((u8)(16.0f * (f32)lg2) << 8);
    } else {
        t->mode0 = (t->mode0 & ~0xE0) | 0x80;
    }
    t->fmt = format;
    t->image0 = (t->image0 & ~0x3FF) | (width - 1);
    t->image0 = (t->image0 & ~0xFFC00) | ((height - 1) << 10);
    t->image0 = (t->image0 & ~0xF00000) | ((format & 0xF) << 20);
    t->image3 = (t->image3 & ~0x1FFFFF) | ((image_ptr & 0x3FFFFFFF) >> 5);
    switch (format & 0xF) {
    case 0:
    case 8:
        t->loadFmt = 1; shift_s = 3; shift_t = 3;
        break;
    case 1:
    case 2:
    case 9:
        t->loadFmt = 2; shift_s = 3; shift_t = 2;
        break;
    case 3:
    case 4:
    case 5:
    case 10:
        t->loadFmt = 2; shift_s = 2; shift_t = 2;
        break;
    case 6:
        t->loadFmt = 3; shift_s = 2; shift_t = 2;
        break;
    case 14:
        t->loadFmt = 0; shift_s = 3; shift_t = 3;
        break;
    default:
        t->loadFmt = 2; shift_s = 2; shift_t = 2;
        break;
    }
    t->loadCnt = ((((width + (1 << shift_s) - 1) >> shift_s) * ((height + (1 << shift_t) - 1) >> shift_t))) & 0x7FFF;
    t->flags |= 2;
}

/* SDK: sets the filtering, LOD range/bias, edge LOD and anisotropy fields of a
   GXTexObj (word 0 = sampler mode bits, word 1 = min/max LOD in 1/16 units). */
void GXInitTexObjLOD(u32 *obj, s32 min_filt, s32 mag_filt, f32 min_lod, f32 max_lod, f32 lod_bias, u8 bias_clamp, u8 do_edge_lod, s32 max_aniso) {
    u32 reg;
    u8 lmin;

    if (lod_bias < -4.0f) {
        lod_bias = -4.0f;
    } else if (lod_bias >= 4.0f) {
        lod_bias = 3.99f;
    }
    obj[0] = (obj[0] & 0xFFFE01FF) | ((u8)(32.0f * lod_bias) << 9);
    obj[0] = (obj[0] & ~0x10) | ((mag_filt == 1 ? 1 : 0) << 4);
    obj[0] = (obj[0] & ~0xE0) | (GX2HWFiltConv[min_filt] << 5);
    obj[0] = (obj[0] & ~0x100) | ((do_edge_lod ? 0 : 1) << 8);
    obj[0] = (obj[0] & ~0x20000);
    obj[0] = (obj[0] & ~0x40000);
    obj[0] = (obj[0] & ~0x180000) | (max_aniso << 19);
    obj[0] = (obj[0] & ~0x200000) | (bias_clamp << 21);

    if (min_lod < 0.0f) {
        min_lod = 0.0f;
    } else if (min_lod > 10.0f) {
        min_lod = 10.0f;
    }
    lmin = (u8)(16.0f * min_lod);
    if (max_lod < 0.0f) {
        max_lod = 0.0f;
    } else if (max_lod > 10.0f) {
        max_lod = 10.0f;
    }
    obj[1] = (obj[1] & ~0xFF) | lmin;
    obj[1] = (obj[1] & ~0xFF00) | ((u8)(16.0f * max_lod) << 8);
}

/* Returns the texture's image address (image3 field << 5, masked to 26 bits). */
s32 GXGetTexObjData(void *texObj) {
    return (((GXTexObjX *)texObj)->image3 << 5) & 0x03FFFFE0;
}

/* Returns the texture format stored in a GXTexObj. */
s32 GXGetTexObjFmt(void *texObj) {
    return ((GXTexObjX *)texObj)->fmt;
}

/* GX SDK: loads a texture object plus its preloaded region (texObj, region) into hardware texture slot `id`, also loading its TLUT if it is not color-indexed-free. */
void GXLoadTexObjPreLoaded(u32 *texObj, u32 *region, s32 id) {
    u32 *tlutObj;
    u8 *gxState;
    u32 value;
    s32 byteOff;
    texObj[0] = (texObj[0] & 0x00FFFFFF) | (GXTexMode0Ids[id] << 24);
    texObj[1] = (texObj[1] & 0x00FFFFFF) | (GXTexMode1Ids[id] << 24);
    texObj[2] = (texObj[2] & 0x00FFFFFF) | (GXTexImage0Ids[id] << 24);
    region[0] = (region[0] & 0x00FFFFFF) | (GXTexImage1Ids[id] << 24);
    region[1] = (region[1] & 0x00FFFFFF) | (GXTexImage2Ids[id] << 24);
    texObj[3] = (texObj[3] & 0x00FFFFFF) | (GXTexImage3Ids[id] << 24);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = texObj[0];
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = texObj[1];
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = texObj[2];
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = region[0];
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = region[1];
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = texObj[3];
    if (!(((u8 *)texObj)[0x1F] & 2)) {
        tlutObj = ((u32 *(*)(u32))__GXData->tlutRegionCallback)(texObj[6]);
        tlutObj[1] = (tlutObj[1] & 0x00FFFFFF) | (GXTexTlutIds[id] << 24);
        GXWGFifo.u8 = 0x61;
        GXWGFifo.u32 = tlutObj[1];
    }
    byteOff = id * 4;
    gxState = gx + byteOff;
    value = texObj[2];
    *(u32 *)(gxState + 0x45C) = value;
    gxState = gx + byteOff;
    value = texObj[0];
    *(u32 *)(gxState + 0x47C) = value;
    __GXData->dirtyState |= 1;
    __GXData->bpSentNot = 0;
}

/* Loads a texture object: fetches the region callback from the GX state, then loads with the region it returns. */
void GXLoadTexObj(void *texObj, s32 mapId) {
    void *(*regionCallback)(void) = (void *(*)(void))__GXData->texRegionCallback;
    void *region = regionCallback();
    GXLoadTexObjPreLoaded(texObj, region, mapId);
}

// Initializes the even and odd TMEM cache regions for a texture.
void GXInitTexCacheRegion(u32 *region, u8 is_32b_mipmap, u32 tmem_even, s32 size_even, u32 tmem_odd, s32 size_odd) {
    u32 widthExp2;

    switch (size_even) {
    case 0: widthExp2 = 3; break;
    case 1: widthExp2 = 4; break;
    case 2: widthExp2 = 5; break;
    }
    region[0] = 0;
    region[0] = (region[0] & 0xFFFF8000) | (tmem_even >> 5);
    region[0] = (region[0] & 0xFFFC7FFF) | (widthExp2 << 15);
    region[0] = (region[0] & 0xFFE3FFFF) | (widthExp2 << 18);
    region[0] = region[0] & 0xFFDFFFFF;
    switch (size_odd) {
    case 0: widthExp2 = 3; break;
    case 1: widthExp2 = 4; break;
    case 2: widthExp2 = 5; break;
    case 3: widthExp2 = 0; break;
    }
    region[1] = 0;
    region[1] = (region[1] & 0xFFFF8000) | (tmem_odd >> 5);
    region[1] = (region[1] & 0xFFFC7FFF) | (widthExp2 << 15);
    region[1] = (region[1] & 0xFFE3FFFF) | (widthExp2 << 18);
    ((u8 *)region)[12] = is_32b_mipmap;
    ((u8 *)region)[13] = 1;
}

/* Packs a TLUT region word: TMEM address, size and the 0x65 BP register id. */
void GXInitTlutRegion(u32 *region, u32 tmemAddr, u32 size) {
    *region = 0;
    *region = (*region & ~0x3FF) | ((tmemAddr - 0x80000) >> 9);
    *region = (*region & ~0x1FFC00) | (size << 10);
    *region = (*region & 0xFFFFFF) | 0x65000000;
}

/* Invalidates the whole texture cache by writing the two TX invalidate BP registers (0x66) to the GX FIFO. */
void GXInvalidateTexAll(void) {
    __GXFlushTextureState();
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = 0x66001000;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = 0x66001100;
    __GXFlushTextureState();
}

/* Installs a new texture-region callback in the GX state and returns the previous one. */
s32 GXSetTexRegionCallback(s32 callback) {
    s32 *slot = (s32 *)&__GXData->texRegionCallback;
    s32 prev = *slot;
    *slot = callback;
    return prev;
}

/* Installs a new TLUT-region callback in the GX state and returns the previous one. */
s32 GXSetTlutRegionCallback(s32 callback) {
    s32 *callbackSlot = (s32 *)&__GXData->tlutRegionCallback;
    s32 previous = *callbackSlot;
    *callbackSlot = callback;
    return previous;
}

static void __SetSURegs(s32 tmap, s32 tcoord) {
    u32 v;
    s32 off1 = tcoord * 4;
    s32 off0 = tmap * 4;
    u32 s, t;
    /* byte-offset form kept: the GXData field form folds the field offset into the index and changes the code */
    u8 *g0 = gx + off0;
    u8 *g1 = gx + off1;

    v = *(u32 *)(g0 + 0x45C);
    *(u32 *)(g1 + 0xB8) = (*(u32 *)(g1 + 0xB8) & 0xFFFF0000) | (v & 0x3FF);
    g1 = gx + off1;
    *(u32 *)(g1 + 0xD8) = (*(u32 *)(g1 + 0xD8) & 0xFFFF0000) | ((v >> 10) & 0x3FF);

    g0 = gx + off0;
    v = *(u32 *)(g0 + 0x47C);
    g1 = gx + off1;
    s = 1 - ((v >> 2) & 3);
    t = 1 - (v & 3);
    *(u32 *)(g1 + 0xB8) = (*(u32 *)(g1 + 0xB8) & ~0x10000) | (((u32)__cntlzw(t) << 11) & 0x00FF0000);
    g1 = gx + off1;
    *(u32 *)(g1 + 0xD8) = (*(u32 *)(g1 + 0xD8) & ~0x10000) | (((u32)__cntlzw(s) << 11) & 0x00FF0000);

    g1 = gx + off1;
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *(u32 *)(g1 + 0xB8);
    GXWGFifo.u8 = 0x61;
    GXWGFifo.u32 = *(u32 *)(g1 + 0xD8);
    __GXData->bpSentNot = 0;
}

/* Programs the GX scaled-texture (SU) registers for every active texgen and TEV stage whose texture map isn't excluded by the used-map mask. */
void __GXSetSUTexRegs(void) {
    u32 pad[2];
    u32 reg;
    u32 i, nStages, tcoord, tmap, nTexGens, j;
    if (__GXData->tcsManEnab != 0xFF) {
        reg = __GXData->genMode;
        nStages = ((reg >> 10) & 0xF) + 1;
        nTexGens = (reg >> 16) & 7;
        for (i = 0; i < nTexGens; i++) {
            switch (i) {
            case 0:
                reg = __GXData->iref;
                tcoord = reg & 7;
                tmap = (reg >> 3) & 7;
                break;
            case 1:
                reg = __GXData->iref;
                tcoord = (reg >> 6) & 7;
                tmap = (reg >> 9) & 7;
                break;
            case 2:
                reg = __GXData->iref;
                tcoord = (reg >> 12) & 7;
                tmap = (reg >> 15) & 7;
                break;
            case 3:
                reg = __GXData->iref;
                tcoord = (reg >> 18) & 7;
                tmap = (reg >> 21) & 7;
                break;
            }
            if (!(__GXData->tcsManEnab & (1 << tmap))) {
                __SetSURegs(tcoord, tmap);
            }
        }
        for (j = i = 0; i < nStages; j += 4, i++) {
            u32 *p = &__GXData->tref[i >> 1];
            /* byte-offset form kept: the GXData field form folds the field offset into the index and changes the code */
            tcoord = *(u32 *)(gx + 0x49C + j) & 0xFFFFFEFF;
            if (i & 1) {
                tmap = (*p >> 15) & 7;
            } else {
                tmap = (*p >> 3) & 7;
            }
            if (tcoord != 0xFF && !(__GXData->tcsManEnab & (1 << tmap)) && (__GXData->tevTcEnab & (1 << i))) {
                __SetSURegs(tcoord, tmap);
            }
        }
    }
}

/* Programs the GX texture-memory (TMEM) layout through BP register writes (0x61 command):
   mode 1 uses 2 KB-spaced regions per texture slot, mode 0 (default) uses 1 KB-spaced regions. */
void __GXSetTmemConfig(s32 mode) {
    switch (mode) {
    case 1:
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8c0d8000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x900dc000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8d0d8800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x910dc800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8e0d9000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x920dd000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8f0d9800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x930dd800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xac0da000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb00de000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xad0da800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb10de800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xae0db000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb20df000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xaf0db800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb30df800;
        break;
    case 0:
    default:
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8c0d8000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x900dc000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8d0d8400;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x910dc400;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8e0d8800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x920dc800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x8f0d8c00;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0x930dcc00;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xac0d9000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb00dd000;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xad0d9400;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb10dd400;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xae0d9800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb20dd800;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xaf0d9c00;
        GXWGFifo.u8 = 0x61; GXWGFifo.u32 = 0xb30ddc00;
        break;
    }
}
