/* Dolphin SDK GX library: vertex descriptors, attribute formats and arrays. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

#define SETF(reg, size, shift, val) \
    (reg) = ((reg) & ~(((1u << (size)) - 1) << (shift))) | ((u32)(val) << (shift))

typedef struct GXVtxAttrFmtList { s32 attr; s32 cnt; s32 type; u8 frac; } GXVtxAttrFmtList;
void __GXSetVCD(void);
void __GXSetVAT(void);
void __GXCalculateVLim(void);
static void __GXXfVtxSpecs(void);
extern void GXGetVtxDesc(s32, void *);

/* Counts the enabled colour, normal and texcoord vertex attributes and writes
   them to the transform unit's vertex-spec register (XF 0x1008). */
static void __GXXfVtxSpecs(void) {
    u32 nNrm;
    u32 nCols;
    u32 nTex;
    u32 reg;
    nCols = 0;
    nCols += (((__GXData->vcdLo >> 13) & 3) ? 1 : 0);
    nCols += (((__GXData->vcdLo >> 15) & 3) ? 1 : 0);
    nNrm = __GXData->hasBiNrms ? 2 : (__GXData->hasNrms ? 1 : 0);
    nTex = 0;
    nTex += ((__GXData->vcdHi & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 2) & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 4) & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 6) & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 8) & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 10) & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 12) & 3) ? 1 : 0);
    nTex += (((__GXData->vcdHi >> 14) & 3) ? 1 : 0);
    reg = nCols | (nNrm << 2) | (nTex << 4);
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = 0x1008;
    GXWGFifo.u32 = reg;
    __GXData->bpSentNot = 1;
}

/* Sets how one vertex attribute is supplied (none/direct/index8/index16) in the
   GX vertex descriptor state (lo/hi registers) and marks it dirty. */
void GXSetVtxDesc(s32 attr, s32 type) {
    switch (attr) {
    case 0:
        SETF(__GXData->vcdLo, 1, 0, type);
        break;
    case 1:
        SETF(__GXData->vcdLo, 1, 1, type);
        break;
    case 2:
        SETF(__GXData->vcdLo, 1, 2, type);
        break;
    case 3:
        SETF(__GXData->vcdLo, 1, 3, type);
        break;
    case 4:
        SETF(__GXData->vcdLo, 1, 4, type);
        break;
    case 5:
        SETF(__GXData->vcdLo, 1, 5, type);
        break;
    case 6:
        SETF(__GXData->vcdLo, 1, 6, type);
        break;
    case 7:
        SETF(__GXData->vcdLo, 1, 7, type);
        break;
    case 8:
        SETF(__GXData->vcdLo, 1, 8, type);
        break;
    case 9:
        SETF(__GXData->vcdLo, 2, 9, type);
        break;
    case 10:
        if (type != 0) {
            __GXData->hasNrms = 1;
            __GXData->hasBiNrms = 0;
            __GXData->nrmType = type;
        } else {
            __GXData->hasNrms = 0;
        }
        break;
    case 25:
        if (type != 0) {
            __GXData->hasBiNrms = 1;
            __GXData->hasNrms = 0;
            __GXData->nrmType = type;
        } else {
            __GXData->hasBiNrms = 0;
        }
        break;
    case 11:
        SETF(__GXData->vcdLo, 2, 13, type);
        break;
    case 12:
        SETF(__GXData->vcdLo, 2, 15, type);
        break;
    case 13:
        SETF(__GXData->vcdHi, 2, 0, type);
        break;
    case 14:
        SETF(__GXData->vcdHi, 2, 2, type);
        break;
    case 15:
        SETF(__GXData->vcdHi, 2, 4, type);
        break;
    case 16:
        SETF(__GXData->vcdHi, 2, 6, type);
        break;
    case 17:
        SETF(__GXData->vcdHi, 2, 8, type);
        break;
    case 18:
        SETF(__GXData->vcdHi, 2, 10, type);
        break;
    case 19:
        SETF(__GXData->vcdHi, 2, 12, type);
        break;
    case 20:
        SETF(__GXData->vcdHi, 2, 14, type);
        break;
    }
    if (__GXData->hasNrms != 0 || __GXData->hasBiNrms != 0) {
        SETF(__GXData->vcdLo, 2, 11, __GXData->nrmType);
    } else {
        SETF(__GXData->vcdLo, 2, 11, 0);
    }
    __GXData->dirtyState |= 8;
}

/* Applies a list of (attribute, type) pairs terminated by attribute 0xFF to the
   GX vertex descriptor state (lo/hi registers), then marks the vertex descriptor dirty. */
void GXSetVtxDescv(s32 *attrList) {
    while (attrList[0] != 0xFF) {
        u32 attr = attrList[0];
        s32 type = attrList[1];
        switch (attr) {
        case 0:
            SETF(__GXData->vcdLo, 1, 0, type);
            break;
        case 1:
            SETF(__GXData->vcdLo, 1, 1, type);
            break;
        case 2:
            SETF(__GXData->vcdLo, 1, 2, type);
            break;
        case 3:
            SETF(__GXData->vcdLo, 1, 3, type);
            break;
        case 4:
            SETF(__GXData->vcdLo, 1, 4, type);
            break;
        case 5:
            SETF(__GXData->vcdLo, 1, 5, type);
            break;
        case 6:
            SETF(__GXData->vcdLo, 1, 6, type);
            break;
        case 7:
            SETF(__GXData->vcdLo, 1, 7, type);
            break;
        case 8:
            SETF(__GXData->vcdLo, 1, 8, type);
            break;
        case 9:
            SETF(__GXData->vcdLo, 2, 9, type);
            break;
        case 10:
            if (type != 0) {
                __GXData->hasNrms = 1;
                __GXData->hasBiNrms = 0;
                __GXData->nrmType = type;
            } else {
                __GXData->hasNrms = 0;
            }
            break;
        case 25:
            if (type != 0) {
                __GXData->hasBiNrms = 1;
                __GXData->hasNrms = 0;
                __GXData->nrmType = type;
            } else {
                __GXData->hasBiNrms = 0;
            }
            break;
        case 11:
            SETF(__GXData->vcdLo, 2, 13, type);
            break;
        case 12:
            SETF(__GXData->vcdLo, 2, 15, type);
            break;
        case 13:
            SETF(__GXData->vcdHi, 2, 0, type);
            break;
        case 14:
            SETF(__GXData->vcdHi, 2, 2, type);
            break;
        case 15:
            SETF(__GXData->vcdHi, 2, 4, type);
            break;
        case 16:
            SETF(__GXData->vcdHi, 2, 6, type);
            break;
        case 17:
            SETF(__GXData->vcdHi, 2, 8, type);
            break;
        case 18:
            SETF(__GXData->vcdHi, 2, 10, type);
            break;
        case 19:
            SETF(__GXData->vcdHi, 2, 12, type);
            break;
        case 20:
            SETF(__GXData->vcdHi, 2, 14, type);
            break;
        }
        attrList += 2;
    }
    if (__GXData->hasNrms != 0 || __GXData->hasBiNrms != 0) {
        SETF(__GXData->vcdLo, 2, 11, __GXData->nrmType);
    } else {
        SETF(__GXData->vcdLo, 2, 11, 0);
    }
    __GXData->dirtyState |= 8;
}

/* Writes the vertex descriptor (VCD lo/hi) from the GX state to the CP registers 0x50/0x60, then updates XF vertex specs. */
void __GXSetVCD(void) {
    GXWGFifo.u8 = 8;
    GXWGFifo.u8 = 0x50;
    GXWGFifo.u32 = __GXData->vcdLo;
    GXWGFifo.u8 = 8;
    GXWGFifo.u8 = 0x60;
    GXWGFifo.u32 = __GXData->vcdHi;
    __GXXfVtxSpecs();
}

void __GXCalculateVLim(void) {
    static u8 tbl1[] = { 0, 4, 1, 2 };
    static u8 tbl2[] = { 0, 8, 1, 2 };
    static u8 tbl3[] = { 0, 12, 1, 2 };
    u32 vLim;
    u32 vcdLo;
    u32 vcdHi;

    if (__GXData->vNum == 0)
        return;

    vcdLo = __GXData->vcdLo;
    vcdHi = __GXData->vcdHi;

    vLim = (vcdLo & 1);
    vLim += (vcdLo >> 1) & 1;
    vLim += (vcdLo >> 2) & 1;
    vLim += (vcdLo >> 3) & 1;
    vLim += (vcdLo >> 4) & 1;
    vLim += (vcdLo >> 5) & 1;
    vLim += (vcdLo >> 6) & 1;
    vLim += (vcdLo >> 7) & 1;
    vLim += (vcdLo >> 8) & 1;
    vLim += tbl3[(vcdLo >> 9) & 3];
    vLim += tbl3[(vcdLo >> 11) & 3] * ((((__GXData->vatA[0] >> 9) & 1) == 1) ? 3 : 1);
    vLim += tbl1[(vcdLo >> 13) & 3];
    vLim += tbl1[(vcdLo >> 15) & 3];
    vLim += tbl2[vcdHi & 3];
    vLim += tbl2[(vcdHi >> 2) & 3];
    vLim += tbl2[(vcdHi >> 4) & 3];
    vLim += tbl2[(vcdHi >> 6) & 3];
    vLim += tbl2[(vcdHi >> 8) & 3];
    vLim += tbl2[(vcdHi >> 10) & 3];
    vLim += tbl2[(vcdHi >> 12) & 3];
    vLim += tbl2[(vcdHi >> 14) & 3];
    __GXData->vLim = vLim;
}

/* Reads the current vertex descriptor type (none/direct/index8/index16) of attribute `attr`
 * from the cached GX state (CP VCD lo/hi registers) into *type. */
void GXGetVtxDesc(s32 attr, void *type) {
    u32 cpType;

    switch (attr) {
    case 0: cpType = __GXData->vcdLo & 1; break;
    case 1: cpType = (__GXData->vcdLo >> 1) & 1; break;
    case 2: cpType = (__GXData->vcdLo >> 2) & 1; break;
    case 3: cpType = (__GXData->vcdLo >> 3) & 1; break;
    case 4: cpType = (__GXData->vcdLo >> 4) & 1; break;
    case 5: cpType = (__GXData->vcdLo >> 5) & 1; break;
    case 6: cpType = (__GXData->vcdLo >> 6) & 1; break;
    case 7: cpType = (__GXData->vcdLo >> 7) & 1; break;
    case 8: cpType = (__GXData->vcdLo >> 8) & 1; break;
    case 9: cpType = (__GXData->vcdLo >> 9) & 3; break;
    case 10:
        if (__GXData->hasNrms != 0) {
            cpType = (__GXData->vcdLo >> 11) & 3;
        } else {
            cpType = 0;
        }
        break;
    case 25:
        if (__GXData->hasBiNrms != 0) {
            cpType = (__GXData->vcdLo >> 11) & 3;
        } else {
            cpType = 0;
        }
        break;
    case 11: cpType = (__GXData->vcdLo >> 13) & 3; break;
    case 12: cpType = (__GXData->vcdLo >> 15) & 3; break;
    case 13: cpType = __GXData->vcdHi & 3; break;
    case 14: cpType = (__GXData->vcdHi >> 2) & 3; break;
    case 15: cpType = (__GXData->vcdHi >> 4) & 3; break;
    case 16: cpType = (__GXData->vcdHi >> 6) & 3; break;
    case 17: cpType = (__GXData->vcdHi >> 8) & 3; break;
    case 18: cpType = (__GXData->vcdHi >> 10) & 3; break;
    case 19: cpType = (__GXData->vcdHi >> 12) & 3; break;
    case 20: cpType = (__GXData->vcdHi >> 14) & 3; break;
    default: cpType = 0; break;
    }
    *(u32 *)type = cpType;
}

/* Reads the current vertex descriptor for every GX attribute (0..0x19) into a list of {attr, type} pairs terminated by attr 0xFF (GX_VA_NULL). */
void GXGetVtxDescv(s32 vcd) {
    s32 byteOffset = 0;
    s32 attr = 0;
    s32 *entry;
    do {
        entry = (s32 *)(vcd + byteOffset);
        *entry = attr;
        GXGetVtxDesc(attr, entry + 1);
        attr++;
        byteOffset += 8;
    } while (attr < 0x1A);
    *(s32 *)(vcd + (attr * 8)) = 0xFF;
}

/* Clears all vertex attribute descriptors (every attr set to GX_NONE) and marks the VCD state dirty. */
void GXClearVtxDesc(void) {
    u32 vcdLo;
    __GXData->vcdLo = 0;
    vcdLo = __GXData->vcdLo;
    vcdLo = (vcdLo & ~0x600) | 0x200;
    __GXData->vcdLo = vcdLo;
    __GXData->vcdHi = 0;
    __GXData->hasNrms = 0;
    __GXData->hasBiNrms = 0;
    __GXData->dirtyState |= 8;
}

/* Sets the format (component count, type, fraction bits) of one vertex attribute
   in vertex attribute table `fmt`, and marks that table dirty. */
void GXSetVtxAttrFmt(s32 fmt, s32 attr, s32 cnt, s32 type, u8 frac) {
    u32 *vatA = &__GXData->vatA[fmt];
    u32 *vatB = &__GXData->vatB[fmt];
    u32 *vatC = &__GXData->vatC[fmt];

    switch (attr) {
    case 9:
        SETF(*vatA, 1, 0, cnt);
        SETF(*vatA, 3, 1, type);
        SETF(*vatA, 5, 4, frac);
        break;
    case 10:
    case 25:
        SETF(*vatA, 3, 10, type);
        if (cnt == 2) {
            SETF(*vatA, 1, 9, 1);
            SETF(*vatA, 1, 31, 1);
        } else {
            SETF(*vatA, 1, 9, cnt);
            SETF(*vatA, 1, 31, 0);
        }
        break;
    case 11:
        SETF(*vatA, 1, 13, cnt);
        SETF(*vatA, 3, 14, type);
        break;
    case 12:
        SETF(*vatA, 1, 17, cnt);
        SETF(*vatA, 3, 18, type);
        break;
    case 13:
        SETF(*vatA, 1, 21, cnt);
        SETF(*vatA, 3, 22, type);
        SETF(*vatA, 5, 25, frac);
        break;
    case 14:
        SETF(*vatB, 1, 0, cnt);
        SETF(*vatB, 3, 1, type);
        SETF(*vatB, 5, 4, frac);
        break;
    case 15:
        SETF(*vatB, 1, 9, cnt);
        SETF(*vatB, 3, 10, type);
        SETF(*vatB, 5, 13, frac);
        break;
    case 16:
        SETF(*vatB, 1, 18, cnt);
        SETF(*vatB, 3, 19, type);
        SETF(*vatB, 5, 22, frac);
        break;
    case 17:
        SETF(*vatB, 1, 27, cnt);
        SETF(*vatB, 3, 28, type);
        SETF(*vatC, 5, 0, frac);
        break;
    case 18:
        SETF(*vatC, 1, 5, cnt);
        SETF(*vatC, 3, 6, type);
        SETF(*vatC, 5, 9, frac);
        break;
    case 19:
        SETF(*vatC, 1, 14, cnt);
        SETF(*vatC, 3, 15, type);
        SETF(*vatC, 5, 18, frac);
        break;
    case 20:
        SETF(*vatC, 1, 23, cnt);
        SETF(*vatC, 3, 24, type);
        SETF(*vatC, 5, 27, frac);
        break;
    }
    __GXData->dirtyState |= 0x10;
    __GXData->dirtyVAT |= (u8)(1 << (u8)fmt);
}

void GXSetVtxAttrFmtv(s32 fmt, GXVtxAttrFmtList *list) {
    u32 *va = &__GXData->vatA[fmt];
    u32 *vb = &__GXData->vatB[fmt];
    u32 *vc = &__GXData->vatC[fmt];

    for (; list->attr != 0xFF; list++) {
        s32 cnt = list->cnt;
        s32 type = list->type;
        u8 frac = list->frac;
        switch (list->attr) {
        case 9:
            SETF(*va, 1, 0, cnt);
            SETF(*va, 3, 1, type);
            SETF(*va, 5, 4, frac);
            break;
        case 10:
        case 25:
            SETF(*va, 3, 10, type);
            if (cnt == 2) {
                SETF(*va, 1, 9, 1);
                SETF(*va, 1, 31, 1);
            } else {
                SETF(*va, 1, 9, cnt);
                SETF(*va, 1, 31, 0);
            }
            break;
        case 11:
            SETF(*va, 1, 13, cnt);
            SETF(*va, 3, 14, type);
            break;
        case 12:
            SETF(*va, 1, 17, cnt);
            SETF(*va, 3, 18, type);
            break;
        case 13:
            SETF(*va, 1, 21, cnt);
            SETF(*va, 3, 22, type);
            SETF(*va, 5, 25, frac);
            break;
        case 14:
            SETF(*vb, 1, 0, cnt);
            SETF(*vb, 3, 1, type);
            SETF(*vb, 5, 4, frac);
            break;
        case 15:
            SETF(*vb, 1, 9, cnt);
            SETF(*vb, 3, 10, type);
            SETF(*vb, 5, 13, frac);
            break;
        case 16:
            SETF(*vb, 1, 18, cnt);
            SETF(*vb, 3, 19, type);
            SETF(*vb, 5, 22, frac);
            break;
        case 17:
            SETF(*vb, 1, 27, cnt);
            SETF(*vb, 3, 28, type);
            SETF(*vc, 5, 0, frac);
            break;
        case 18:
            SETF(*vc, 1, 5, cnt);
            SETF(*vc, 3, 6, type);
            SETF(*vc, 5, 9, frac);
            break;
        case 19:
            SETF(*vc, 1, 14, cnt);
            SETF(*vc, 3, 15, type);
            SETF(*vc, 5, 18, frac);
            break;
        case 20:
            SETF(*vc, 1, 23, cnt);
            SETF(*vc, 3, 24, type);
            SETF(*vc, 5, 27, frac);
            break;
        }
    }
    __GXData->dirtyState |= 0x10;
    gx[0x4f2] |= (u8)(1 << (u8)fmt);
}

void __GXSetVAT(void) {
    u8 i;

    for (i = 0; i < 8; i++) {
        if (__GXData->dirtyVAT & (1 << i)) {
            GXWGFifo.u8 = 8;
            GXWGFifo.u8 = i | 0x70;
            GXWGFifo.u32 = __GXData->vatA[i];
            GXWGFifo.u8 = 8;
            GXWGFifo.u8 = i | 0x80;
            GXWGFifo.u32 = __GXData->vatB[i];
            GXWGFifo.u8 = 8;
            GXWGFifo.u8 = i | 0x90;
            GXWGFifo.u32 = __GXData->vatC[i];
        }
    }
    __GXData->dirtyVAT = 0;
}

/* Reads a vertex attribute's format (component count, component type, fraction bits)
   out of the cached VAT registers (VAT A/B/C) for vertex format `vtxFmt`. */
void GXGetVtxAttrFmt(s32 vtxFmt, s32 attr, s32 *cnt, s32 *type, u8 *frac) {
    u32 *vatA = &__GXData->vatA[vtxFmt];
    u32 *vatB = &__GXData->vatB[vtxFmt];
    u32 *vatC = &__GXData->vatC[vtxFmt];

    switch (attr) {
    case 9: /* GX_VA_POS */
        *cnt = *vatA & 1;
        *type = (*vatA >> 1) & 7;
        *frac = (*vatA >> 4) & 0x1f;
        break;
    case 10: /* GX_VA_NRM */
    case 25: /* GX_VA_NBT */
        *cnt = (*vatA >> 9) & 1;
        if (*cnt == 1 && (*vatA >> 31) != 0) {
            *cnt = 2;
        }
        *type = (*vatA >> 10) & 7;
        *frac = 0;
        break;
    case 11: /* GX_VA_CLR0 */
        *cnt = (*vatA >> 13) & 1;
        *type = (*vatA >> 14) & 7;
        *frac = 0;
        break;
    case 12: /* GX_VA_CLR1 */
        *cnt = (*vatA >> 17) & 1;
        *type = (*vatA >> 18) & 7;
        *frac = 0;
        break;
    case 13: /* GX_VA_TEX0 */
        *cnt = (*vatA >> 21) & 1;
        *type = (*vatA >> 22) & 7;
        *frac = (*vatA >> 25) & 0x1f;
        break;
    case 14: /* GX_VA_TEX1 */
        *cnt = *vatB & 1;
        *type = (*vatB >> 1) & 7;
        *frac = (*vatB >> 4) & 0x1f;
        break;
    case 15: /* GX_VA_TEX2 */
        *cnt = (*vatB >> 9) & 1;
        *type = (*vatB >> 10) & 7;
        *frac = (*vatB >> 13) & 0x1f;
        break;
    case 16: /* GX_VA_TEX3 */
        *cnt = (*vatB >> 18) & 1;
        *type = (*vatB >> 19) & 7;
        *frac = (*vatB >> 22) & 0x1f;
        break;
    case 17: /* GX_VA_TEX4 */
        *cnt = (*vatB >> 27) & 1;
        *type = (*vatB >> 28) & 7;
        *frac = *vatC & 0x1f;
        break;
    case 18: /* GX_VA_TEX5 */
        *cnt = (*vatC >> 5) & 1;
        *type = (*vatC >> 6) & 7;
        *frac = (*vatC >> 9) & 0x1f;
        break;
    case 19: /* GX_VA_TEX6 */
        *cnt = (*vatC >> 14) & 1;
        *type = (*vatC >> 15) & 7;
        *frac = (*vatC >> 18) & 0x1f;
        break;
    case 20: /* GX_VA_TEX7 */
        *cnt = (*vatC >> 23) & 1;
        *type = (*vatC >> 24) & 7;
        *frac = *vatC >> 27;
        break;
    case 21:
    case 22:
    case 23:
    case 24:
    default:
        *cnt = 1;
        *type = 0;
        *frac = 0;
        break;
    }
}

/* Fills a vertex attribute format list for every attribute (POS..TEX7) of the given format, ending with a 0xFF terminator. */
void GXGetVtxAttrFmtv(s32 fmt, GXVtxAttrFmtList *list) {
    s32 attr;
    for (attr = 9; attr < 0x1A; attr++) {
        list->attr = attr;
        GXGetVtxAttrFmt(fmt, attr, &list->cnt, &list->type, &list->frac);
        list++;
    }
    list->attr = 0xFF;
}

void GXSetArray(s32 attr, s32 base_ptr, u8 stride) {
    s32 index;
    u32 a1;
    u32 a2;
    if (attr == 0x19) {
        attr = 0xA;
    }
    index = attr - 9;
    a1 = base_ptr & 0x3FFFFFFF;
    a2 = stride;
    *(volatile u8 *)0xCC008000 = 8;
    *(volatile u8 *)0xCC008000 = index | 0xA0;
    *(volatile u32 *)0xCC008000 = a1;
    if ((index -= 12) >= 0 && index < 4) {
        __GXData->indexBase[index] = a1;
    }
    *(volatile u8 *)0xCC008000 = 8;
    *(volatile u8 *)0xCC008000 = (index + 12) | 0xB0;
    *(volatile u32 *)0xCC008000 = a2;
    if (index >= 0 && index < 4) {
        __GXData->indexStride[index] = a2;
    }
}

/* Invalidates the GPU's vertex cache by writing the GX_CMD_INVL_VC command byte to the write-gather FIFO. */
void GXInvalidateVtxCache(void) {
    GXWGFifo.u8 = 0x48;
}


/* SDK: sets the number of texture coordinate generators in the GX gen-mode register and marks it dirty. */
void GXSetNumTexGens(u8 nTexGens) {
    u32 *mode = &__GXData->genMode;
    u32 n = nTexGens;
    *mode = (*mode & 0xFFFFFFF0) | n;
    GXWGFifo.u8 = 0x10;
    GXWGFifo.u32 = 0x103F;
    GXWGFifo.u32 = n;
    __GXData->dirtyState |= 4;
}
