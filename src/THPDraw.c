#include "common.h"
#include <dolphin/gx.h>

volatile union { u8 u8; u16 u16; u32 u32; f32 f32; } GXWGFifo : 0xCC008000;
typedef union HWWGPipe { u8 u8; u16 u16; u32 u32; s32 s32; f32 f32; } HWWGPipe;
volatile HWWGPipe GXWGFifoA : 0xCC008000;
void GXSetAlphaUpdate(s32);
void GXSetTevColorOp(s32, s32, s32, s32, s32, s32);
void GXSetTevColorIn(s32, s32, s32, s32, s32);
void GXSetTevAlphaOp(s32, s32, s32, s32, s32, s32);
void GXSetTevAlphaIn(s32, s32, s32, s32, s32);
void GXSetTexCoordGen2(s32, s32, s32, s32, s32, s32);
void GXSetZMode(u8, s32, u8);
void GXSetBlendMode(s32, s32, s32, s32);
void GXBegin(u8, u32, u16);
void C_MTXOrtho(void *, f32, f32, f32, f32, f32, f32);
void GXSetViewport(f32, f32, f32, f32, f32, f32);
void GXSetProjection(void *, s32);
void PSMTXIdentity(void *);
void GXLoadPosMtxImm(void *, u32);
void GXSetCurrentMtx(u32);
void GXClearVtxDesc(void);
void GXSetVtxDesc(u8, u8);
void GXSetVtxAttrFmt(u8, u8, u8, u8, u8);
void GXSetDispCopyGamma();
void GXSetNumTexGens();
void GXSetTevOp();
void GXSetTevOrder();
void GXSetColorUpdate(u8);
typedef struct GXColorS10 { s16 r, g, b, a; } GXColorS10;
void GXSetTevColorS10(s32 id, GXColorS10 color);
void GXSetTevKColor(s32 id, GXColor color);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off

/* Restores default GX rendering state (Z-mode, blend mode, texgens, channels, TEV stages,
 * and TEV swap mode tables) after THP YUV video frame rendering. */
void THPGXRestore(void) {
    GXSetZMode(1, 7, 0);
    GXSetBlendMode(0, 1, 0, 0xF);
    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(0, 0, 0, 0xFF);
    GXSetTevOp(0, 3);
    GXSetTevSwapMode(0, 0, 0);
    GXSetTevSwapMode(1, 0, 0);
    GXSetTevSwapMode(2, 0, 0);
    GXSetTevSwapMode(3, 0, 0);
    GXSetTevSwapModeTable(0, 0, 1, 2, 3);
    GXSetTevSwapModeTable(1, 0, 0, 0, 3);
    GXSetTevSwapModeTable(2, 1, 1, 1, 3);
    GXSetTevSwapModeTable(3, 2, 2, 2, 3);
}

void THPGXYuv2RgbSetup(void *rmode) {
    f32 sp4C[4][4];
    f32 sp1C[3][4];
    u16 w;
    u16 h;

    w = ((GXRenderModeObj *)rmode)->fbWidth;
    h = ((GXRenderModeObj *)rmode)->efbHeight;
    GXSetPixelFmt(0, 0);
    C_MTXOrtho(sp4C, 0.0f, (f32)(s32)h, 0.0f, (f32)(s32)w, 0.0f, -1.0f);
    GXSetProjection(sp4C, 1);
    GXSetViewport(0.0f, 0.0f, (f32)(s32)w, (f32)(s32)h, 0.0f, 1.0f);
    GXSetScissor(0, 0, w, h);
    PSMTXIdentity(sp1C);
    GXLoadPosMtxImm(sp1C, 0);
    GXSetCurrentMtx(0);
    GXSetZMode(1, 7, 0);
    GXSetBlendMode(0, 1, 0, 0);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
    GXSetDispCopyGamma(0);
    GXSetNumChans(0);
    GXSetNumTexGens(2);
    GXSetTexCoordGen2(0, 1, 4, 0x3C, 0, 0x7D);
    GXSetTexCoordGen2(1, 1, 4, 0x3C, 0, 0x7D);
    GXInvalidateTexAll();
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(0xD, 1);
    GXSetVtxAttrFmt(7, 9, 1, 3, 0);
    GXSetVtxAttrFmt(7, 0xD, 1, 2, 0);
    GXSetNumTevStages(4);
    GXSetTevOrder(0, 1, 1, 0xFF);
    GXSetTevColorIn(0, 0xF, 8, 0xE, 2);
    GXSetTevColorOp(0, 0, 0, 0, 0, 0);
    GXSetTevAlphaIn(0, 7, 4, 6, 1);
    GXSetTevAlphaOp(0, 1, 0, 0, 0, 0);
    GXSetTevKColorSel(0, 0xC);
    GXSetTevKAlphaSel(0, 0x1C);
    GXSetTevSwapMode(0, 0, 0);
    GXSetTevOrder(1, 1, 2, 0xFF);
    GXSetTevColorIn(1, 0xF, 8, 0xE, 0);
    GXSetTevColorOp(1, 0, 0, 1, 0, 0);
    GXSetTevAlphaIn(1, 7, 4, 6, 0);
    GXSetTevAlphaOp(1, 1, 0, 0, 0, 0);
    GXSetTevKColorSel(1, 0xD);
    GXSetTevKAlphaSel(1, 0x1D);
    GXSetTevSwapMode(1, 0, 0);
    GXSetTevOrder(2, 0, 0, 0xFF);
    GXSetTevColorIn(2, 0xF, 8, 0xC, 0);
    GXSetTevColorOp(2, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(2, 4, 7, 7, 0);
    GXSetTevAlphaOp(2, 0, 0, 0, 1, 0);
    GXSetTevSwapMode(2, 0, 0);
    GXSetTevOrder(3, 0xFF, 0xFF, 0xFF);
    GXSetTevColorIn(3, 1, 0, 0xE, 0xF);
    GXSetTevColorOp(3, 0, 0, 0, 1, 0);
    GXSetTevAlphaIn(3, 7, 7, 7, 7);
    GXSetTevAlphaOp(3, 0, 0, 0, 1, 0);
    GXSetTevSwapMode(3, 0, 0);
    GXSetTevKColorSel(3, 0xE);
    {
        GXColorS10 c = {-90, 0, -114, 135};
        GXSetTevColorS10(1, c);
    }
    {
        GXColor c = {0, 0, 226, 88};
        GXSetTevKColor(0, c);
    }
    {
        GXColor c = {179, 0, 0, 182};
        GXSetTevKColor(1, c);
    }
    {
        GXColor c = {255, 0, 255, 128};
        GXSetTevKColor(2, c);
    }
    GXSetTevSwapModeTable(0, 0, 1, 2, 3);
}

void GXInitTexObj(void *, void *, u16, u16, u32, u32, u32, u32);
void GXInitTexObjLOD(void *, u32, u32, u32, u32, u32, f32, f32, f32);
void GXLoadTexObj(void *, u32);
#pragma use_lmw_stmw on
/* Draws a YUV420 frame as a screen-space quad: loads the Y plane and the half-size U/V planes as textures 0-2, then emits 4 vertices (s16 position + 2 s16 texcoords) at (x, y) sized width x height. */
void THPGXYuv2RgbDraw(void *y_data, void *u_data, void *v_data, s16 x, s16 y, s16 tex_w, s16 tex_h, s16 width, s16 height) {
    u8 texObjY[32];
    u8 texObjU[32];
    u8 texObjV[32];
    s32 chromaH;
    s32 chromaW;

    GXInitTexObj(texObjY, y_data, tex_w, tex_h, 1, 0, 0, 0);
    GXInitTexObjLOD(texObjY, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f);
    GXLoadTexObj(texObjY, 0);

    chromaW = tex_w >> 1;
    chromaH = tex_h >> 1;

    GXInitTexObj(texObjU, u_data, (u16)chromaW, (u16)chromaH, 1, 0, 0, 0);
    GXInitTexObjLOD(texObjU, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f);
    GXLoadTexObj(texObjU, 1);

    GXInitTexObj(texObjV, v_data, (u16)chromaW, (u16)chromaH, 1, 0, 0, 0);
    GXInitTexObjLOD(texObjV, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f);
    GXLoadTexObj(texObjV, 2);

    GXBegin(0x80, 7, 4);

    *(volatile s16 *)0xCC008000 = x;
    *(volatile s16 *)0xCC008000 = y;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile s16 *)0xCC008000 = 0;

    *(volatile s16 *)0xCC008000 = x + width;
    *(volatile s16 *)0xCC008000 = y;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile s16 *)0xCC008000 = 1;
    *(volatile s16 *)0xCC008000 = 0;

    *(volatile s16 *)0xCC008000 = x + width;
    *(volatile s16 *)0xCC008000 = y + height;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile s16 *)0xCC008000 = 1;
    *(volatile s16 *)0xCC008000 = 1;

    *(volatile s16 *)0xCC008000 = x;
    *(volatile s16 *)0xCC008000 = y + height;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile s16 *)0xCC008000 = 1;
}
