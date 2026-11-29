#include "common.h"
/* As in Render_Geometry_.c, the game display list is declared as a byte pointer here; GDL()
   gives the typed view. */
#define RENDER_GDL_BYTE_POINTER
#include "render.h"
#define GDL() ((GameDisplayList *)g_pGDL)

volatile union { u8 u8; u16 u16; u32 u32; f32 f32; } GXWGFifo : 0xCC008000;
extern s32 g_onebitflag;
extern s32 m_cullMode;
extern f32 k_zero_f32;
extern f32 k_one_f32;
extern f32 g_ViewportScale;
void Gfx_SetRenderWindow(s32);
void Gfx_SetProjectionMatrix(f32);
void GXSetViewport(f32, f32, f32, f32, f32, f32);
void GXSetScissor(u32, u32, u32, u32);
void GXSetColorUpdate(u8);
void GXInvalidateVtxCache(void);
typedef struct GXTexObj {
    u8 pad_00[0x20];
} GXTexObj;
typedef struct OSFontHeader {
    u8 pad_00[0x10];
    u16 cellWidth;
    u16 cellHeight;
    u8 pad_14[0x18 - 0x14];
    u16 sheetFormat;
    u8 pad_1A[0x1E - 0x1A];
    u16 sheetWidth;
    u16 sheetHeight;
} OSFontHeader;
extern OSFontHeader *FontData;
u8 *OSGetFontTexture(u8 *, s32 *, s32 *, s32 *, s32 *);
void GXInitTexObj(void *, s32, u16, u16, u16, u32, u32, u32);
void GXInitTexObjLOD(void *, u32, u32, u32, u32, u32, f32, f32, f32);
void GXLoadTexMtxImm(void *, u32, u32);
void GXSetTexCoordGen2(u32, u32, u32, u32, u32, u32);
extern s64 g_resetTicks;
extern s32 m_cd_drive_status;
extern s32 m_reset;
extern s32 g_StopInput;
extern u8 m_firstFrame;
extern GXRenderModeObj *rmode;
void VISetBlack(u8);
void VIFlush(void);
void VIWaitForRetrace(void);
void OSResetSystem(s32, s32, s32);
s32 OSGetResetButtonState(void);
void Dprintf(const char *, ...);
u64 OSGetTime(void);
void GXDrawDone(void);
extern s32 m_zmode;
extern s32 m_zstate;
extern s32 m_zwrite;
extern s32 m_fogMode;
void GXSetBlendMode(s32, s32, s32, s32);
void Render_StateFogEnable(s32);
extern u32 m_VtxDescFlag;
void GXBegin(u8, u32, u16);
void GXClearVtxDesc(void);
void GXSetVtxDesc(u8, u8);
void GXSetVtxAttrFmt(u8, u8, u8, u8, u8);
extern s32 m_currentView;
extern u8 *g_pGDL;
s32 Allocate();
void *memset(void *, s32, u32);
extern u8 g_CurrentViews;
void *memcpy();
void Render_FlipBuffers(void);
extern s32 __OSCurrHeap;
extern u8 g_textcolor[8];
void GXSetDispCopyGamma();
void GXSetCopyFilter(s32, s32, s32, s32);
void GXSetCopyClear(void *, s32);
extern s32 g_frameBuffer1, g_frameBuffer2, g_currentBuffer;
extern s32 g_debugTriCount;
void Render_BeginScene(void *);
extern u8 g_identity[64];
void Render_Create(void);
extern s32 m_defaultFifo, m_defaultFifoObj;
extern u8 ShadowTexture[0x20];
extern u8 pShadowImage[0x46000];
extern char str_RenderInit[];
s32 GXInit(void *, s32);
void GXSetDispCopySrc(s32, s32, s32, s32);
void GXSetDispCopyDst(s32, s32);
u32 GXSetDispCopyYScale(f32);
void GXSetPixelFmt(s32, s32);
void GXSetNumChans(s32);
void GXSetNumTexGens(s32);
void GXSetNumTevStages(s32);
void GXSetTevOrder(s32, s32, s32, s32);
void GXEnableTexOffsets(s32, s32, s32);
void GXSetPointSize(s32, s32);
void Render_EndScene(void);
extern void Render_DrawAlphaGroup(u16);
void Gfx_SortAlpha(void);
void DrawAlphaTable(void);
void DisplayList_RenderGXList(void);
extern u32 m_curTexture;
void GXSetTevOp();
void GXLoadTexObj();
void Render_SetTextureHandle(u32 texHandle);

typedef union HWWGPipe { u8 u8; u16 u16; u32 u32; s32 s32; f32 f32; } HWWGPipe;
#define HW_WGPIPE (*(volatile HWWGPipe *)0xCC008000)
static inline void HWPosition3f32(f32 x, f32 y, f32 z) { HW_WGPIPE.f32 = x; HW_WGPIPE.f32 = y; HW_WGPIPE.f32 = z; }
volatile HWWGPipe GXWGFifoA : 0xCC008000;
extern u32 g_shadowLightDir[];
extern f32 g_shadowVolumeLength;
extern u8 pShadowImage[];
extern u8 ShadowTexture[];
void Render_StateCullMode(s32);
void Render_StateBlendMode(u32 mode);
void Gfx_StateTextureBlendMode(s32 blendMode);
void Render_StateAlphaBlendEnable(s32 enable);
void Render_StateZEnable(s32 enable);
void Render_StateZWriteEnable(s32 enable);
void Render_DrawShadows(void);
typedef struct ShadowEdge {
    f32 adjacentNormal0[4];
    f32 adjacentNormal1[3];
    s32 lightFacingClass;
} ShadowEdge;
void CreateSilhouette(void *, u32, void *);
void DrawVolume(s32, void *, u32, f32, f32, f32);
void GXSetTexCopySrc(u16, u16, u16, u16);
void GXSetTexCopyDst(u16, u16, s32, s32);
void GXCopyTex(void *, s32);
void GXPixModeSync(void);
void GXSetAlphaUpdate(s32);
void GXSetTevColorOp(s32, s32, s32, s32, s32, s32);
void GXSetTevColorIn(s32, s32, s32, s32, s32);
void GXSetTevAlphaOp(s32, s32, s32, s32, s32, s32);
void GXSetTevAlphaIn(s32, s32, s32, s32, s32);
void GXSetAlphaCompare(s32, s32, s32, s32, s32);
void GXSetTevColor(s32, GXColor *);
s32 Gfx_GetWorldMatrixState(s32);
void Gfx_SetWorldMatrix(s32);
void GXSetZMode(u8, s32, u8);
void GXSetFog(u8, s32 *, f32, f32, f32, f32);
extern s32 m_fogColor;
extern u8 m_fogType;
extern f32 m_fogRange1;
extern f32 m_fogRange2;
extern f32 kFogAlphaScale;
extern s32 m_srcBlend;
enum { VTXDESC_FLAG_2D_RECT = 2 };
enum { GX_VA_POS = 9, GX_VA_CLR0 = 11, GX_VA_TEX0 = 13 };
enum { GX_DIRECT = 1 };
enum { GX_VTXFMT0 = 0 };
enum { GX_POS_XY = 0, GX_CLR_RGBA = 1, GX_TEX_ST = 1 };
enum { GX_F32 = 4, GX_RGBA8 = 5 };
void Render_ClearScreen(void);
void GXSetCullMode(s32);
extern u8 g_renderStats[256];
void Render_Destroy(void);
f32 PSVECDotProduct(void *, void *);
extern s32 m_dstBlend;
extern s32 m_blendMode;
void Gfx_SetOrthoMatrix(void);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on
#pragma push

static inline void GXPosition3s16(const s16 x, const s16 y, const s16 z) { GXWGFifo.u16 = (u16)x; GXWGFifo.u16 = (u16)y; GXWGFifo.u16 = (u16)z; }
static inline void GXTexCoord2s16(const s16 s, const s16 t) { GXWGFifo.u16 = (u16)s; GXWGFifo.u16 = (u16)t; }

/* Draws one glyph (single- or double-byte character code) as a textured quad at (x, y). Returns the glyph's advance width. */
static s32 DrawChar(s16 x, s16 y, u16 ch) {
    f32 texMtx[12];
    GXTexObj texObj;
    u8 charBytes[4];
    s32 advance, image, glyphU, glyphV, quadY1, quadX1, quadY0, quadX0, texU0, texV0, glyphW, glyphH;
    s16 texU1;
    s16 texV1;

    if (!ch) return 0;
    if (ch < 0x100) {
        charBytes[0] = (u8)ch;
        charBytes[1] = 0;
    } else {
        charBytes[0] = (u8)(ch >> 8);
        charBytes[1] = (u8)ch;
        charBytes[2] = 0;
    }
    OSGetFontTexture(charBytes, &image, &glyphU, &glyphV, &advance);
    GXInitTexObj(&texObj, image, FontData->sheetWidth, FontData->sheetHeight, FontData->sheetFormat, 0, 0, 0);
    GXInitTexObjLOD(&texObj, 1, 1, 0, 0, 0, k_zero_f32, k_zero_f32, k_zero_f32);
    GXLoadTexObj(&texObj, 0);
    PSMTXScale(texMtx, k_one_f32 / (f32)FontData->sheetWidth, k_one_f32 / (f32)FontData->sheetHeight, k_one_f32);
    GXLoadTexMtxImm(texMtx, 0x1E, 1);
    GXSetTexCoordGen2(0, 1, 4, 0x1E, 0, 0x7D);
    glyphW = FontData->cellWidth;
    glyphH = FontData->cellHeight;
    quadX1 = (s16)(x + glyphW);
    quadY1 = (s16)(y + glyphH);
    quadX0 = x;
    quadY0 = y;
    texV0 = glyphV;
    texU0 = glyphU;
    GXBegin(0x80, 0, 4);
    GXWGFifo.u16 = quadX0; GXWGFifo.u16 = quadY0; GXWGFifo.u16 = 0; GXWGFifo.u16 = texU0; GXWGFifo.u16 = texV0;
    GXWGFifo.u16 = quadX1; GXWGFifo.u16 = quadY0; GXWGFifo.u16 = 0;
    texU1 = texU0 + glyphW;
    texV1 = texV0 + glyphH;
    GXWGFifo.u16 = texU1; GXWGFifo.u16 = texV0;
    GXWGFifo.u16 = quadX1; GXWGFifo.u16 = quadY1; GXWGFifo.u16 = 0; GXWGFifo.u16 = texU1; GXWGFifo.u16 = texV1;
    GXWGFifo.u16 = quadX0; GXWGFifo.u16 = quadY1; GXWGFifo.u16 = 0; GXWGFifo.u16 = texU0; GXWGFifo.u16 = texV1;
    return advance;
}
/* Draws a NUL-terminated string at (x, y) using the OS font textures, one glyph quad at a time. Returns the total advance width in pixels. */
static s32 DrawString(s32 x, s32 y, u8 *text) {
    s16 texV1;
    s16 texU1;
    s16 quadY1;
    s16 quadX1;
    s16 quadX0;
    s32 texU0;
    s32 texV0;
    s32 glyphW;
    s32 glyphH;
    s16 quadY;
    s32 advance;
    u8 *cursor;
    f32 one;
    s32 glyphImage;
    s32 glyphU;
    s32 glyphV;
    s32 glyphAdvance;
    u8 texMtx[48];
    u8 texObj[32];

    one = k_one_f32;
    cursor = text;
    quadY = (s16)y;
    advance = 0;
    while ((s8) *cursor != 0) {
        cursor = OSGetFontTexture(cursor, &glyphImage, &glyphU, &glyphV, &glyphAdvance);
        GXInitTexObj(texObj, glyphImage, FontData->sheetWidth, FontData->sheetHeight, FontData->sheetFormat, 0, 0, 0);
        GXInitTexObjLOD(texObj, 1, 1, 0, 0, 0, k_zero_f32, k_zero_f32, k_zero_f32);
        GXLoadTexObj(texObj, 0);
        PSMTXScale(texMtx, one / (f32) FontData->sheetWidth, one / (f32) FontData->sheetHeight, one);
        GXLoadTexMtxImm(texMtx, 0x1E, 1);
        GXSetTexCoordGen2(0, 1, 4, 0x1E, 0, 0x7D);
        quadX0 = x + advance;
        texV0 = glyphV;
        texU0 = glyphU;
        glyphW = FontData->cellWidth;
        glyphH = FontData->cellHeight;
        quadX1 = quadX0 + glyphW;
        quadY1 = quadY + glyphH;
        GXBegin(0x80, 0, 4);
        *(s16 *)0xCC008000 = quadX0;
        *(s16 *)0xCC008000 = quadY;
        *(s16 *)0xCC008000 = 0;
        *(s16 *)0xCC008000 = (s16) texU0;
        *(s16 *)0xCC008000 = (s16) texV0;
        *(s16 *)0xCC008000 = quadX1;
        *(s16 *)0xCC008000 = quadY;
        *(s16 *)0xCC008000 = 0;
        texU1 = texU0 + glyphW;
        texV1 = texV0 + glyphH;
        *(s16 *)0xCC008000 = texU1;
        *(s16 *)0xCC008000 = (s16) texV0;
        *(s16 *)0xCC008000 = quadX1;
        *(s16 *)0xCC008000 = quadY1;
        *(s16 *)0xCC008000 = 0;
        *(s16 *)0xCC008000 = texU1;
        *(s16 *)0xCC008000 = texV1;
        *(s16 *)0xCC008000 = quadX0;
        *(s16 *)0xCC008000 = quadY1;
        *(s16 *)0xCC008000 = 0;
        *(s16 *)0xCC008000 = (s16) texU0;
        *(s16 *)0xCC008000 = texV1;
        advance += glyphAdvance;
    }
    return advance;
}
/* Disc drive status codes seen by PrintDVDMessage (DVD_STATE_*). */
enum {
    DVD_MSG_FATAL_ERROR = -1,
    DVD_MSG_NO_DISK = 4,
    DVD_MSG_COVER_OPEN = 5,
    DVD_MSG_WRONG_DISK = 6,
    DVD_MSG_RETRY = 11
};
/* Writes one 2D vertex (x, y, z=0) with an opaque black colour straight to the GX FIFO. */
static inline void DVDMsg_BlackVertex(const s16 x, const s16 y) {
    *(volatile s16 *)0xCC008000 = x;
    *(volatile s16 *)0xCC008000 = y;
    *(volatile s16 *)0xCC008000 = 0;
    *(volatile u8 *)0xCC008000 = 0;
    *(volatile u8 *)0xCC008000 = 0;
    *(volatile u8 *)0xCC008000 = 0;
    *(volatile u8 *)0xCC008000 = 0xFF;
}
#pragma push
#pragma readonly_strings on
/* Draws the black backdrop and the disc-error message (no disc, cover open, wrong disc, fatal error)
   for the current drive status, blocks input, and resets the console once the reset button is released. */
void PrintDVDMessage(void) {
    if (OSGetResetButtonState() != 0) {
        m_reset = 1;
    }
    switch (m_cd_drive_status) {
    case DVD_MSG_FATAL_ERROR:
    case DVD_MSG_NO_DISK:
    case DVD_MSG_COVER_OPEN:
    case DVD_MSG_WRONG_DISK:
    case DVD_MSG_RETRY:
        break;
    default:
        g_StopInput = 0;
        return;
    }
    g_StopInput = 1;
    g_resetTicks = OSGetTime();
    Gfx_SetOrthoMatrix();
    Render_StateCullMode(0);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(0xB, 1);
    GXSetVtxAttrFmt(0, 9, 1, 3, 0);
    GXSetVtxAttrFmt(0, 0xB, 1, 5, 0);
    GXSetTevOp(0, 4);
    if (m_firstFrame) {
        GXBegin(0x80, 0, 4);
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
        *(volatile s16 *)0xCC008000 = 640;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
        *(volatile s16 *)0xCC008000 = 640;
        *(volatile s16 *)0xCC008000 = 480;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile s16 *)0xCC008000 = 480;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
    } else {
        GXBegin(0x80, 0, 4);
        *(volatile s16 *)0xCC008000 = 120;
        *(volatile s16 *)0xCC008000 = 140;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
        *(volatile s16 *)0xCC008000 = 520;
        *(volatile s16 *)0xCC008000 = 140;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
        *(volatile s16 *)0xCC008000 = 520;
        *(volatile s16 *)0xCC008000 = 340;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
        *(volatile s16 *)0xCC008000 = 120;
        *(volatile s16 *)0xCC008000 = 340;
        *(volatile s16 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0;
        *(volatile u8 *)0xCC008000 = 0xFF;
    }
    GXFlush();
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(0xD, 1);
    GXSetVtxAttrFmt(0, 9, 1, 3, 0);
    GXSetVtxAttrFmt(0, 0xD, 1, 3, 0);
    Render_StateBlendMode(2);
    GXSetNumTexGens(1);
    GXSetTevOp(0, 3);
    GXSetTevOrder(0, 0, 0, 4);
    switch (m_cd_drive_status) {
    case DVD_MSG_FATAL_ERROR:
        DrawString(0x82, 0xBE, (u8 *)"  An error has occured. Turn ");
        DrawString(0x82, 0xD2, (u8 *)"  the power off and refer to ");
        DrawString(0x82, 0xE6, (u8 *)" the Nintendo GameCube    ");
        DrawString(0x82, 0xFA, (u8 *)"      Instruction Booklet");
        DrawString(0x82, 0x10E, (u8 *)"    for further instructions.");
        DrawChar(0x1BD, 0xE6, 0x99);
        break;
    case DVD_MSG_RETRY:
        DrawString(0x82, 0xBE, (u8 *)" The Game Disc could not be");
        DrawString(0x82, 0xD2, (u8 *)"    read. Please read the");
        DrawString(0x82, 0xE6, (u8 *)"   Nintendo GameCube   ");
        DrawString(0x82, 0xFA, (u8 *)"     Instruction Booklet");
        DrawString(0x82, 0x10E, (u8 *)"    for more information.");
        DrawChar(0x1A4, 0xE6, 0x99);
        break;
    case DVD_MSG_WRONG_DISK:
        DrawString(0x82, 0xB4, (u8 *)"      This is not the");
        DrawString(0x82, 0xC8, (u8 *)"  Hot Wheels    Velocity X");
        DrawString(0x82, 0xDC, (u8 *)"         Game Disc.");
        DrawString(0x82, 0xF0, (u8 *)"     Please insert the");
        DrawString(0x82, 0x104, (u8 *)"  Hot Wheels    Velocity X");
        DrawString(0x82, 0x118, (u8 *)"         Game Disc.");
        DrawChar(0x12C, 0xC8, 0x99);
        DrawChar(0x12C, 0x104, 0x99);
        break;
    case DVD_MSG_COVER_OPEN:
        DrawString(0x82, 0xC8, (u8 *)"   The Disc Cover is open.");
        DrawString(0x82, 0xDC, (u8 *)"   If you want to continue");
        DrawString(0x82, 0xF0, (u8 *)"      the game, please");
        DrawString(0x82, 0x104, (u8 *)"    close the Disc Cover.");
        break;
    case DVD_MSG_NO_DISK:
        DrawString(0x82, 0xD2, (u8 *)"      Please Insert the");
        DrawString(0x82, 0xE6, (u8 *)"  Hot Wheels    Velocity X");
        DrawString(0x82, 0xFA, (u8 *)"          Game Disc.");
        DrawChar(0x12C, 0xE6, 0x99);
        break;
    }
    GXSetNumChans(1);
    GXSetTexCoordGen2(0, 1, 0xC, 0x3C, 0, 0x7D);
    if (m_reset != 0 && OSGetResetButtonState() == 0) {
        VISetBlack(1);
        VIWaitForRetrace();
        VIWaitForRetrace();
        OSResetSystem(1, 0, 0);
    }
}
#pragma pop

/* Resets the renderer to its default state: identity matrices in the current render window,
   default colors, light and Z-buffer state, then allocates and initializes the system font. */
void Render_Create(void) {
    extern f32 kDefaultFovDegrees_f32;
    extern s32 m_fillMode;
    extern s32 m_blendMode;
    extern u8 m_clearColor[4];
    extern s32 m_curLightState;
    extern void OSInitFont();
    f32 fov = kDefaultFovDegrees_f32;
    m_fogMode = 0;
    m_fillMode = 0;
    m_currentView = 0;
    GetRenderWindow()->fov = fov;
    memset(GetRenderWindow()->screenMtx, 0, 0x40);
    g_state.worldIsIdentity = 0;
    memset(g_identity, 0, 0x40);
    ((f32 *)g_identity)[15] = k_one_f32;
    ((f32 *)g_identity)[10] = k_one_f32;
    ((f32 *)g_identity)[5] = k_one_f32;
    ((f32 *)g_identity)[0] = k_one_f32;
    memcpy(GetRenderWindow(), g_identity, 0x40);
    memcpy(GetRenderWindow()->viewMtx, g_identity, 0x40);
    memcpy(GetRenderWindow()->modelViewMtx, g_identity, 0x40);
    memcpy(GetRenderWindow()->modelScreenMtx, g_identity, 0x40);
    m_blendMode = 1;
    g_textcolor[3] = 0xFF;
    g_textcolor[2] = 0xFF;
    g_textcolor[1] = 0xFF;
    g_textcolor[0] = 0xFF;
    m_clearColor[2] = 0;
    m_clearColor[1] = 0;
    m_clearColor[0] = 0;
    m_clearColor[3] = 0;
    g_state.ambientColor.rgba.r = 0x30;
    g_state.ambientColor.rgba.g = 0x30;
    g_state.ambientColor.rgba.b = 0x30;
    g_state.ambientColor.rgba.a = 0xFF;
    g_state.dirLightColor.rgba.r = 0xC8;
    g_state.dirLightColor.rgba.g = 0xC8;
    g_state.dirLightColor.rgba.b = 0xC8;
    g_state.dirLightColor.rgba.a = 0xFF;
    g_state.dirLightDir[0] = 0.5f;
    g_state.dirLightDir[1] = 0.5f;
    g_state.dirLightDir[2] = k_zero_f32;
    m_curLightState = -1;
    m_curTexture = 0;
    m_zmode = 3;
    m_zstate = 1;
    m_zwrite = 1;
    FontData = (OSFontHeader *)OSAllocFromHeap(__OSCurrHeap, 0x20120);
    OSInitFont();
}

extern s32 m_defaultFifo, m_defaultFifoObj;
extern u8 ShadowTexture[0x20];
extern u8 pShadowImage[0x46000];
extern char str_RenderInit[];
s32 DisplayList_Create(void);
/* Initializes the GX FIFO and display copy from the video mode, then sets up
   render window 0 (size, scale, scissor, camera) and default TEV state. */
s32 Render_CreateView(s32 unused, u32 width, u32 height) {
    RenderWindow *srcWindow;
    RenderWindow *dstWindow;
    f32 value;
    m_defaultFifo = (s32)OSAllocFromHeap(__OSCurrHeap, 0x40000);
    m_defaultFifoObj = GXInit((void *)m_defaultFifo, 0x40000);
    GXSetViewport(k_zero_f32, k_zero_f32, (f32)rmode->fbWidth, (f32)rmode->xfbHeight, k_zero_f32, k_one_f32);
    GXSetScissor(0, 0, rmode->fbWidth, rmode->efbHeight);
    GXSetDispCopySrc(0, 0, rmode->fbWidth, rmode->efbHeight);
    GXSetDispCopyDst(rmode->fbWidth, rmode->xfbHeight);
    GXSetDispCopyYScale((f32)rmode->xfbHeight / (f32)rmode->efbHeight);
    GXSetCopyFilter(rmode->aa, (s32)rmode->sample_pattern, 1, (s32)rmode->vfilter);
    GXSetPixelFmt(1, 0);
    GXCopyDisp(g_currentBuffer, 1);
    GXSetDispCopyGamma(1);
    Gfx_SetRenderWindow(0);
    GetRenderWindow()->width = width;
    GetRenderWindow()->halfWidth = width >> 1;
    GetRenderWindow()->height = height;
    GetRenderWindow()->halfHeight = height >> 1;
    value = k_zero_f32;
    GetRenderWindow()->halfMarginX = value;
    value = k_zero_f32;
    GetRenderWindow()->halfMarginY = value;
    value = (f32)(width << 4) / 640.0f;
    GetRenderWindow()->scaleX = value;
    value = (f32)(height << 4) / 480.0f;
    GetRenderWindow()->scaleY = value;
    value = (f32)(((0x1000 - width) >> 1) << 4);
    GetRenderWindow()->offsetX = value;
    value = (f32)(((0x1000 - height) >> 1) << 4);
    GetRenderWindow()->offsetY = value;
    value = GetRenderWindow()->scaleX;
    GetRenderWindow()->depthScale = value;
    value = GetRenderWindow()->scaleY;
    GetRenderWindow()->depthOffset = value;
    value = GetRenderWindow()->offsetX;
    GetRenderWindow()->centerX = value;
    value = GetRenderWindow()->offsetY;
    GetRenderWindow()->centerY = value;
    GetRenderWindow()->left = 0;
    GetRenderWindow()->top = 0;
    GetRenderWindow()->right = width - 1;
    GetRenderWindow()->bottom = height - 1;
    GetRenderWindow()->overlay = 0;
    Gfx_SetCameraMatrix(0, 0, 0, 0);
    srcWindow = GetRenderWindow();
    dstWindow = GetRenderWindow();
    memcpy(dstWindow->cameraMtx, srcWindow->viewMtx, sizeof(srcWindow->viewMtx));
    DisplayList_Create();
    GXSetNumChans(1);
    GXSetNumTexGens(1);
    GXSetNumTevStages(1);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevOp(0, 0);
    GXEnableTexOffsets(0, 0, 1);
    GXSetPointSize(0xff, 5);
    GXInitTexObj(ShadowTexture, (s32)pShadowImage, 0x140, 0xe0, 1, 0, 0, 0);
    Dprintf(str_RenderInit);
    return 1;
}

extern f32 k_zero_f32;
extern f32 g_ViewportScale;


/* Sets the projection matrix, then the GX viewport and scissor from the render window's fields. */
void Render_StateSetScissor(void)
{
    u32 scissorY;
    u32 scissorW;
    u32 scissorH;
    f32 vpY;
    f32 vpW;
    f32 vpH;

    Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
    vpH = g_ViewportScale * (f32)GetRenderWindow()->height;
    vpW = (f32)GetRenderWindow()->width;
    vpY = g_ViewportScale * (f32)GetRenderWindow()->top;
    GXSetViewport((f32)GetRenderWindow()->left, vpY, vpW, vpH, k_zero_f32, k_one_f32);
    scissorH = (u32)(g_ViewportScale * (f32)GetRenderWindow()->height);
    scissorW = (u32)(f32)GetRenderWindow()->width;
    scissorY = (u32)(g_ViewportScale * (f32)GetRenderWindow()->top);
    GXSetScissor(GetRenderWindow()->left, scissorY, scissorW, scissorH);
}

/* Starts a frame: sets projection, viewport and scissor from the current render window, resets GX caches, clear color and render states. */
void Render_BeginScene(void *unused)
{
    extern u8 m_clearColor[4];
    extern void *m_vertexBuffer;
    extern void DisplayList_Init(void);
    u32 scissorTop;
    u32 scissorWidth;
    u32 scissorHeight;
    f32 vpTop;
    f32 vpWidth;
    f32 vpHeight;
    u32 clear;

    Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
    vpHeight = g_ViewportScale * (f32)GetRenderWindow()->height;
    vpWidth = (f32)GetRenderWindow()->width;
    vpTop = g_ViewportScale * (f32)GetRenderWindow()->top;
    GXSetViewport((f32)GetRenderWindow()->left, vpTop, vpWidth, vpHeight, k_zero_f32, k_one_f32);
    scissorHeight = (u32)(g_ViewportScale * (f32)GetRenderWindow()->height);
    scissorWidth = (u32)(f32)GetRenderWindow()->width;
    scissorTop = (u32)(g_ViewportScale * (f32)GetRenderWindow()->top);
    GXSetScissor(GetRenderWindow()->left, scissorTop, scissorWidth, scissorHeight);
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
    clear = *(u32 *)m_clearColor;
    GXSetCopyClear(&clear, 0xFFFFFF);
    Render_StateBlendMode(1);
    Gfx_StateTextureBlendMode(2);
    Render_StateAlphaBlendEnable(0);
    Render_StateCullMode(1);
    Render_StateZEnable(1);
    Render_StateZWriteEnable(1);
    if (g_CurrentViews != 1) {
        DisplayList_Init();
    }
    g_debugTriCount = 0;
    Render_StateFogEnable(1);
    m_vertexBuffer = 0;
    m_VtxDescFlag = 0;
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
}

#pragma push
typedef struct RenderSavedModes { u32 fog; s32 cull; s32 cull2; s32 cull3; } RenderSavedModes;
void Render_EndScene(void)
{
    u32 j;
    s32 cull;
    u32 k;
    s32 cull2;
    u16 i;
    u16 i2;
    u32 fog;

    fog = m_fogMode;
    if (g_CurrentViews != 1) {
        DisplayList_RenderGXList();
        Render_GeometryListSplitScreen();
    } else {
        Render_GeometryList();
    }
    cull = m_cullMode;
    Render_StateCullMode(0);
    g_onebitflag = k = 1;
    if (g_CurrentViews == 1) {
        for (j = 0; j < GDL()->numAlphaGroups; j++) {
            Render_DrawAlphaGroup((u16)j);
        }
    } else {
        for (; k < 5; k++) {
            if (g_CurrentViews & (1 << k)) {
                Gfx_SetRenderWindow(k);
                Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
                GXSetViewport((f32)GetRenderWindow()->left,
                              g_ViewportScale * (f32)GetRenderWindow()->top,
                              (f32)GetRenderWindow()->width,
                              g_ViewportScale * (f32)GetRenderWindow()->height,
                              k_zero_f32, k_one_f32);
                GXSetScissor(GetRenderWindow()->left,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->top),
                             (u32)(f32)GetRenderWindow()->width,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->height));
                for (j = 0; j < GDL()->numAlphaGroups; j++) {
                    Render_DrawAlphaGroup((u16)j);
                }
            }
        }
    }
    Render_StateCullMode(cull);
    g_onebitflag = 0;
    Render_StateFogEnable(0);
    if (g_CurrentViews == 1) {
        Render_DrawShadows();
    }
    Gfx_SetWorldMatrix(0);
    cull2 = m_cullMode;
    Render_StateCullMode(0);
    if (g_CurrentViews == 1) {
        Render_DrawTriGroup();
    } else {
        for (i = 1; i < 5; i++) {
            if (g_CurrentViews & (1 << i)) {
                Gfx_SetRenderWindow(i);
                Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
                GXSetViewport((f32)GetRenderWindow()->left,
                              g_ViewportScale * (f32)GetRenderWindow()->top,
                              (f32)GetRenderWindow()->width,
                              g_ViewportScale * (f32)GetRenderWindow()->height,
                              k_zero_f32, k_one_f32);
                GXSetScissor(GetRenderWindow()->left,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->top),
                             (u32)(f32)GetRenderWindow()->width,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->height));
                g_state.worldIsIdentity = 0;
                Gfx_SetWorldMatrix(0);
                Render_DrawTriGroup();
            }
        }
    }
    Render_StateCullMode(cull2);
    if (g_CurrentViews == 1) {
        Render_SetTextureHandle(0xFFFF);
        Render_StateAlphaBlendEnable(1);
        Render_StateBlendMode(6);
        Render_DrawSpheres();
        Render_DrawBoundingBoxes();
        Render_Draw3DFXLines();
        Render_StateAlphaBlendEnable(0);
        Render_Draw3DLines();
        Render_StateZWriteEnable(0);
        Render_DrawPointSprites();
        Render_StateZWriteEnable(1);
    } else {
        for (i2 = 1; i2 < 5; i2++) {
            if (g_CurrentViews & (1 << i2)) {
                Gfx_SetRenderWindow(i2);
                Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
                GXSetViewport((f32)GetRenderWindow()->left,
                              g_ViewportScale * (f32)GetRenderWindow()->top,
                              (f32)GetRenderWindow()->width,
                              g_ViewportScale * (f32)GetRenderWindow()->height,
                              k_zero_f32, k_one_f32);
                GXSetScissor(GetRenderWindow()->left,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->top),
                             (u32)(f32)GetRenderWindow()->width,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->height));
                g_state.worldIsIdentity = 0;
                Gfx_SetWorldMatrix(0);
                Render_SetTextureHandle(0xFFFF);
                Render_StateAlphaBlendEnable(1);
                Render_StateBlendMode(6);
                Render_DrawSpheres();
                Render_DrawBoundingBoxes();
                Render_Draw3DFXLines();
                Render_StateAlphaBlendEnable(0);
                Render_Draw3DLines();
                Render_StateZWriteEnable(0);
                Render_DrawPointSprites();
                Render_StateZWriteEnable(1);
            }
        }
    }
    Gfx_SetWorldMatrix(0);
    k = m_cullMode;
    Render_StateZWriteEnable(0);
    Render_StateFogEnable(fog);
    Render_StateAlphaBlendEnable(1);
    Render_StateCullMode(0);
    if (g_CurrentViews == 1) {
        Gfx_SortAlpha();
        if (GDL()->numAlphaDraws != 0) {
            DrawAlphaTable();
        }
        Render_DrawNewBBSprites();
    } else {
        for (i2 = 1; i2 < 5; i2++) {
            if (g_CurrentViews & (1 << i2)) {
                Gfx_SetRenderWindow(i2);
                Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
                GXSetViewport((f32)GetRenderWindow()->left,
                              g_ViewportScale * (f32)GetRenderWindow()->top,
                              (f32)GetRenderWindow()->width,
                              g_ViewportScale * (f32)GetRenderWindow()->height,
                              k_zero_f32, k_one_f32);
                GXSetScissor(GetRenderWindow()->left,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->top),
                             (u32)(f32)GetRenderWindow()->width,
                             (u32)(g_ViewportScale * (f32)GetRenderWindow()->height));
                g_state.worldIsIdentity = 0;
                Gfx_SetWorldMatrix(0);
                Gfx_SortAlpha();
                if (GDL()->numAlphaDraws != 0) {
                    DrawAlphaTable();
                }
                Render_DrawNewBBSprites();
            }
        }
    }
    Render_StateAlphaBlendEnable(0);
    Render_StateZWriteEnable(1);
    if (g_CurrentViews != 1) {
        Gfx_SetRenderWindow(0);
        Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
        GXSetViewport((f32)GetRenderWindow()->left,
                      g_ViewportScale * (f32)GetRenderWindow()->top,
                      (f32)GetRenderWindow()->width,
                      g_ViewportScale * (f32)GetRenderWindow()->height,
                      k_zero_f32, k_one_f32);
        GXSetScissor(GetRenderWindow()->left,
                     (u32)(g_ViewportScale * (f32)GetRenderWindow()->top),
                     (u32)(f32)GetRenderWindow()->width,
                     (u32)(g_ViewportScale * (f32)GetRenderWindow()->height));
    }
    Gfx_SetOrthoMatrix();
    Render_StateZEnable(0);
    if (g_CurrentViews == 1) {
        Render_StateAlphaBlendEnable(1);
        Render_DrawSprite();
    }
    Render_DrawRectanglesWindow();
    Render_DrawRectangles();
    Render_SetTextureHandle(0xFFFF);
    for (i = 0; (u32)i < GDL()->numLines2D; i++) {
        Render_DrawLine2D(g_pGDL + ((u16)i * sizeof(GdlLine2D)) + GDL_OFFSET(lines2D));
    }
    Render_StateZWriteEnable(1);
    GXSetBlendMode(1, 4, 5, 5);
    Render_Print();
    Render_StateAlphaBlendEnable(0);
    Render_StateCullMode(k);
    Render_StateZEnable(1);
    if (fog == 1) {
        Render_StateFogEnable(1);
    }
    Render_ScreenFlash();
}
extern u8 m_firstFrame;
void PrintDVDMessage();

#pragma push
#pragma scheduling off
/* Copies the rendered frame to the current framebuffer, shows it on the next retrace (unblanking the screen after the first frame), then swaps to the other framebuffer. */
void Render_FlipBuffers(void) {
    PrintDVDMessage();
    GXSetColorUpdate(1);
    GXCopyDisp(g_currentBuffer, 1);
    GXDrawDone();
    VISetNextFrameBuffer(g_currentBuffer);
    if (m_firstFrame != 0) {
        VISetBlack(0);
        m_firstFrame = 0;
    }
    VIFlush();
    VIWaitForRetrace();
    g_currentBuffer = ((u32)g_currentBuffer == (u32)g_frameBuffer1) ? g_frameBuffer2 : g_frameBuffer1;
}
#pragma pop
extern f32 lbl_803C8E34; /* the "" heap tag in .sdata2; as a literal the .sdata2 score drops */
void DisplayList_Init(void);
/* Allocates the global display list buffer and initialises it; returns 1 on success, 0 if allocation failed. */
s32 DisplayList_Create(void) {
    if ((g_pDL = (DisplayList *)Allocate(sizeof(DisplayList), 0, &lbl_803C8E34)) != 0) {
        DisplayList_Init();
        return 1;
    }
    return 0;
}

/* Clears the list counts at the start of the global display list. */
void DisplayList_Init(void) {
    u32 unused[2];
    memset(g_pDL, 0, DL_OFFSET(pad18));
}

/* Back to the file-start compiler settings. */
#pragma pop
#pragma pop

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma dont_inline on
#pragma pool_data off

/* Maps a render blend mode (0-10) to GX source and destination blend factors and applies them with GXSetBlendMode. Modes 0, 1 and 4, 9 and any unknown value use the plain source-over blend (ONE/ZERO); 2 is additive (ONE/ONE); 3, 8 and 10 use ZERO/INVSRCCLR; 5, 6 and 7 use SRCALPHA/INVSRCALPHA. */
void Render_StateBlendMode(u32 mode) {
    switch (mode) {
    case 0:
    case 1:
        m_srcBlend = 1;
        m_dstBlend = 0;
        break;
    case 2:
        m_srcBlend = 1;
        m_dstBlend = 1;
        break;
    case 3:
    case 8:
    case 10:
        m_srcBlend = 0;
        m_dstBlend = 3;
        break;
    case 5:
    case 6:
    case 7:
        m_srcBlend = 4;
        m_dstBlend = 5;
        break;
    case 4:
    case 9:
    default:
        m_srcBlend = 1;
        m_dstBlend = 0;
        break;
    }
    GXSetBlendMode(1, m_srcBlend, m_dstBlend, 5);
}

/* Stores the texture blend mode and sets TEV stage 0 to the matching GX op
   (1 = DECAL, 2 = MODULATE, 3 = REPLACE, 4 = BLEND). */
void Gfx_StateTextureBlendMode(s32 blendMode) {
    m_blendMode = blendMode;
    switch (blendMode) {
    case 1:
        GXSetTevOp(0, 1);
        return;
    case 2:
        GXSetTevOp(0, 0);
        return;
    case 3:
        GXSetTevOp(0, 3);
        return;
    case 4:
        GXSetTevOp(0, 2);
        return;
    }
}

/* Enables or disables alpha blending; when disabling, toggles the fog mode flag and re-applies the fog state. */
void Render_StateAlphaBlendEnable(s32 enable) {
    s32 fogColor;
    s32 prevFogMode;

    prevFogMode = m_fogMode;
    if (enable == 1) {
        GXSetBlendMode(1, m_srcBlend, m_srcBlend, 5);
        fogColor = m_fogColor;
        GXSetFog(0, &fogColor, 0.0f, 1.0f, 0.0f, 1.0f);
        return;
    }
    GXSetBlendMode(0, 4, 5, 5);
    m_fogMode = m_fogMode == 0;
    Render_StateFogEnable(prevFogMode);
}

/* Sets the GX cull mode (0 = none, 1 = front, 2 = back) and remembers it in m_cullMode. */
void Render_StateCullMode(s32 cullMode) {
    switch (cullMode) {
    case 0:
        GXSetCullMode(0);
        break;
    case 1:
        GXSetCullMode(1);
        break;
    case 2:
        GXSetCullMode(2);
        break;
    }
    m_cullMode = cullMode;
}

/* Enables or disables Z compare, keeping the cached compare function and update flag. */
void Render_StateZEnable(s32 enable) {
    GXSetZMode((u8)enable, m_zmode, (u8)m_zwrite);
    m_zstate = enable;
}

/* Enables or disables Z buffer writes, keeping the cached compare enable and function. */
void Render_StateZWriteEnable(s32 enable) {
    GXSetZMode((u8)m_zstate, m_zmode, (u8)enable);
    m_zwrite = enable;
}

/* Turns GX fog on (using the stored fog type, colour and range) or off; does nothing if the requested mode is already set. */
void Render_StateFogEnable(s32 enable) {
    s32 fogColorOn;
    s32 fogColorOff;
    if (m_fogMode != enable) {
        if (enable != 0) {
            fogColorOn = m_fogColor;
            GXSetFog(m_fogType, &fogColorOn, m_fogRange1, m_fogRange2, k_one_f32, 1.5e4f);
        } else {
            float nearZ = k_one_f32;
            float farZ = 1.0e1f;
            fogColorOff = m_fogColor;
            GXSetFog(0, &fogColorOff, 0.0f, 1.0f, 0.0f, 1.0f);
        }
        m_fogMode = enable;
    }
}

/* Updates the render stats block (word 0 = display list field 5, word 1 = debug triangle count) and copies the whole 256-byte block to dst. */
void Gfx_GetRenderStats(s32 *dst) {
    typedef struct { s32 w[64]; } RenderStats;
    ((s32 *)g_renderStats)[0] = GDL()->numAlphaTris;
    ((s32 *)g_renderStats)[1] = g_debugTriCount;
    *(RenderStats *)dst = *(RenderStats *)g_renderStats;
}

/* Stub: screen clear hook; intentionally does nothing in the release build. */
void Render_ClearScreen(void) {

}

/* Selects the 2D rect vertex layout (direct XY position, RGBA8 colour, ST texcoord), once per change. */
void Set2DRectVtxDesc(void) {
    if (m_VtxDescFlag != VTXDESC_FLAG_2D_RECT) {
        m_VtxDescFlag = VTXDESC_FLAG_2D_RECT;
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    }
}

/* Selects the flat-colour 2D rect vertex layout (direct XY position, RGBA8 colour, no texcoord), once per change. */
void Set2DRectFlatVtxDesc(void) {
    if (m_VtxDescFlag != 0x80) {
        m_VtxDescFlag = 0x80;
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    }
}

/* Selects the vertex layout for 3D rects (direct position XYZ f32, RGBA8 color, ST f32 texcoord), only if not already active. */
void Set3DRectVtxDesc(void) {
    if (m_VtxDescFlag != 0x40) {
        m_VtxDescFlag = 0x40;
        GXClearVtxDesc();
        GXSetVtxDesc(9 /* GX_VA_POS */, 1 /* GX_DIRECT */);
        GXSetVtxDesc(11 /* GX_VA_CLR0 */, 1);
        GXSetVtxDesc(13 /* GX_VA_TEX0 */, 1);
        GXSetVtxAttrFmt(0, 9, 1 /* GX_POS_XYZ */, 4 /* GX_F32 */, 0);
        GXSetVtxAttrFmt(0, 11, 1 /* GX_CLR_RGBA */, 5 /* GX_RGBA8 */, 0);
        GXSetVtxAttrFmt(0, 13, 1 /* GX_TEX_ST */, 4 /* GX_F32 */, 0);
    }
}

/* Selects the flat-colour triangle vertex layout (direct XYZ f32 position, RGBA8 colour), once per change. */
void SetTriFlatVtxDesc(void) {
    if (m_VtxDescFlag != 0x20) {
        m_VtxDescFlag = 0x20;
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, 1, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    }
}

/* Sets the fog colour, GX fog type and range. mode picks the GX fog type (0: perspective linear, 1: exp, 2: exp2); color is RGBA, and the alpha byte scales the near/far range. Alpha 0 zeroes both ranges. */
void Gfx_SetFog(u8 *color, u8 mode, f32 nearVal, f32 farVal)
{
  u8 g;
  u8 r;
  u8 b;
  u8 a;
  switch (mode)
  {
    case 0:
      m_fogType = 2;
      break;

    case 1:
      m_fogType = 4;
      break;

    case 2:
      m_fogType = 5;
      break;

  }

  a = color[3];
  b = color[2];
  g = color[1];
  /* Empty test, needed for matching: it keeps color[0] loaded after color[1..3]. */
  if (!color && !color)
  {
  }
  r = color[0];
  ((u8 *) (&m_fogColor))[1] = g;
  ((u8 *) (&m_fogColor))[0] = r;
  ((u8 *) (&m_fogColor))[2] = b;
  ((u8 *) (&m_fogColor))[3] = 0xFF;
  if (a != 0)
  {
    f32 scale = ((f32) a) / kFogAlphaScale;
    m_fogRange2 = farVal / scale;
    m_fogRange1 = nearVal / scale;
  }
  else
  {
    m_fogRange1 = k_zero_f32;
    m_fogRange2 = k_zero_f32;
  }
}

/* Render shutdown hook: nothing to release, intentionally empty. */
void Render_Destroy(void) {
}

/* Returns the fixed 640x480 viewport rectangle. */
void Gfx_GetViewport(s32 *outX, s32 *outY, s32 *outWidth, s32 *outHeight) {
    s32 x = 0;
    s32 y = 0;
    s32 width = 0x280;
    s32 height = 0x1E0;
    *outX = x;
    *outY = y;
    *outWidth = width;
    *outHeight = height;
}

void InverseXformVecOrientation();
/* A shadow-volume LOD is a GeomLOD whose groups hold edge lists instead of GX display lists;
   these views name the fields as the shadow code reads them.
   One shadow-casting mesh part: a GeomGroup (0x20 bytes). */
typedef struct ShadowPart { u8 pad_00[2]; u16 flags; u8 pad_04[0xC]; u32 vertexCount; u8 pad_14[8]; void *vertices; } ShadowPart;
/* Shadow-caster model: a GeomLOD with its part list and volume buffer. */
typedef struct ShadowModel { u8 pad_00[2]; u16 partCount; u8 pad_04[4]; ShadowPart *parts; s32 volumeBuf; } ShadowModel;
/* Renders stencil-style shadow volumes for every queued shadow caster, then composites the darkened
   shadow texture over the screen with a full-screen quad. */
#define SHADOW_MODEL(obj) ((ShadowModel *)(obj)->lods)
void Render_DrawShadows(void) {
    typedef struct { f32 x, y, z, w; } __attribute__((aligned(16))) V4A;
    typedef struct { u32 a, b, c, d; } __attribute__((aligned(16))) V4U;
    s32 off;
    u32 i;
    u32 shadowCount;
    LodGeometry *obj;
    u32 j;
    f32 s;
    s32 state;
    V4A dir;
    V4U vec;
    GXColor color;
    GXColor color2;

    shadowCount = 0;
    vec.a = ((u32 *)g_shadowLightDir)[0];
    vec.b = ((u32 *)g_shadowLightDir)[1];
    vec.c = ((u32 *)g_shadowLightDir)[2];
    vec.d = ((u32 *)g_shadowLightDir)[3];
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(0xB, 1);
    GXSetVtxAttrFmt(0, 9, 1, 4, 0);
    GXSetVtxAttrFmt(0, 0xB, 1, 5, 0);
    m_VtxDescFlag = off = 0;
    i = 0;
    while (i < GDL()->numGeoms) {
        /* off steps through geoms[] one GdlGeom at a time */
        obj = ((GameDisplayList *)(g_pGDL + off))->geoms[0].geom;
        state = Gfx_GetWorldMatrixState(((GameDisplayList *)(g_pGDL + off))->geoms[0].matrixIndex);
        if (SHADOW_MODEL(obj)->parts->flags & GEOM_GROUP_SHADOW) {
            shadowCount++;
            Gfx_SetWorldMatrix(state);
            InverseXformVecOrientation(GetRenderWindow(), &vec, &dir);
            for (j = 0; j < SHADOW_MODEL(obj)->partCount; j++) {
                ShadowPart *part = SHADOW_MODEL(obj)->parts + j;
                CreateSilhouette(part->vertices, part->vertexCount, &dir);
            }
            GXSetColorUpdate(0);
            GXSetZMode(1, 1, 0);
            GXSetAlphaUpdate(1);
            GXSetTevOp(0, 4);
            GXSetNumTexGens(0);
            GXSetTevOrder(0, 0xFF, 0xFF, 4);
            GXSetBlendMode(1, 1, 1, 5);
            s = g_shadowVolumeLength;
            for (j = 0; j < SHADOW_MODEL(obj)->partCount; j++) {
                ShadowPart *part = SHADOW_MODEL(obj)->parts + j;
                DrawVolume(SHADOW_MODEL(obj)->volumeBuf, part->vertices, part->vertexCount, s * dir.x, s * dir.y, s * dir.z);
            }
            GXSetBlendMode(1, 0, 3, 5);
            GXSetCullMode(2);
            s = g_shadowVolumeLength;
            for (j = 0; j < SHADOW_MODEL(obj)->partCount; j++) {
                ShadowPart *part = SHADOW_MODEL(obj)->parts + j;
                DrawVolume(SHADOW_MODEL(obj)->volumeBuf, part->vertices, part->vertexCount, s * dir.x, s * dir.y, s * dir.z);
            }
            GXSetCullMode(1);
        }
        off += sizeof(GdlGeom);
        i++;
    }
    if (shadowCount != 0) {
        color.b = 0;
        color.g = 0;
        color.r = 0;
        color.a = 100;
        GXSetTexCopySrc(0, 0, 0x280, 0x1C0);
        GXSetTexCopyDst(0x140, 0xE0, 0x27, 1);
        GXCopyTex(pShadowImage, 0);
        GXPixModeSync();
        GXLoadTexObj(ShadowTexture, 0);
        GXSetTevOrder(0, 0, 0, 0xFF);
        GXSetTevColorOp(0, 0, 0, 0, 1, 0);
        GXSetTevColorIn(0, 0xF, 0xF, 0xF, 2);
        GXSetTevAlphaOp(0, 0xE, 0, 0, 1, 0);
        GXSetTevAlphaIn(0, 4, 7, 1, 7);
        GXSetBlendMode(1, 4, 5, 3);
        GXSetAlphaCompare(7, 0, 1, 7, 0);
        color2 = color;
        GXSetTevColor(1, &color2);
        GXSetColorUpdate(1);
        GXSetNumTexGens(1);
        GXSetTexCoordGen2(0, 1, 0xC, 0x3C, 0, 0x7D);
        Gfx_SetOrthoMatrix();
        GXClearVtxDesc();
        GXSetVtxDesc(9, 1);
        GXSetVtxDesc(0xD, 1);
        GXSetVtxAttrFmt(0, 9, 1, 3, 0);
        GXSetVtxAttrFmt(0, 0xD, 1, 4, 0);
        GXBegin(0x80, 0, 4);
        HW_WGPIPE.u16 = 0; HW_WGPIPE.u16 = 0; HW_WGPIPE.u16 = 0;
        HW_WGPIPE.f32 = k_zero_f32; HW_WGPIPE.f32 = k_zero_f32;
        HW_WGPIPE.u16 = 0; HW_WGPIPE.u16 = 0x1E0; HW_WGPIPE.u16 = 0;
        HW_WGPIPE.f32 = k_zero_f32; HW_WGPIPE.f32 = k_one_f32;
        HW_WGPIPE.u16 = 0x280; HW_WGPIPE.u16 = 0x1E0; HW_WGPIPE.u16 = 0;
        HW_WGPIPE.f32 = k_one_f32; HW_WGPIPE.f32 = k_one_f32;
        HW_WGPIPE.u16 = 0x280; HW_WGPIPE.u16 = 0; HW_WGPIPE.u16 = 0;
        HW_WGPIPE.f32 = k_one_f32; HW_WGPIPE.f32 = k_zero_f32;
        GXSetAlphaUpdate(1);
        GXSetZMode(1, 1, 1);
        Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
    }
}
void CreateSilhouette(void *edges, u32 edgeCount, void *lightDirection) {
    /* Classifies each shadow edge by the facing signs of its two adjacent face normals. */
    u8 *edgeBytes;
    u32 i;
    f32 zero;
    f32 firstFaceDot;
    f32 secondFaceDot;
    zero = 0.0f;
    edgeBytes = edges;
    for (i = 0; i < edgeCount; i++) {
        firstFaceDot = PSVECDotProduct(edgeBytes, lightDirection);
        secondFaceDot = PSVECDotProduct(edgeBytes + 0x10, lightDirection);
        if (firstFaceDot < zero && secondFaceDot > zero) ((ShadowEdge *)edgeBytes)->lightFacingClass = 2;
        else if (firstFaceDot > 0.0f && secondFaceDot < 0.0f) ((ShadowEdge *)edgeBytes)->lightFacingClass = 1;
        else ((ShadowEdge *)edgeBytes)->lightFacingClass = 0;
        edgeBytes += 0x20;
    }
}

static inline void DrawVolume_Pos3(f32 x, f32 y, f32 z) {
    *(volatile f32 *)0xCC008000 = x;
    *(volatile f32 *)0xCC008000 = y;
    *(volatile f32 *)0xCC008000 = z;
    *(volatile u32 *)0xCC008000 = 0xFF0004;
}

#pragma push
#pragma dont_inline off
typedef struct VolumeEdge {
    char pad_00[0xC];
    u16 vertexA;
    u16 vertexB;
    char pad_10[0xC];
    u32 flags; /* bit0: edge B->A extruded, bit1: edge A->B extruded */
} VolumeEdge;
void DrawVolume(s32 vertices, void *edges, u32 edgeCount, f32 extrudeX, f32 extrudeY, f32 extrudeZ) {
    /* Draws shadow-volume quads for each flagged edge: the edge plus the same edge offset by the extrusion vector. */
    f32 *v; VolumeEdge *edge; u32 i; f32 x, y, z; f32 px, py, pz; f32 qx, qy, qz;
    for (i = 0; i < edgeCount; i++) {
        edge = (VolumeEdge *)((u8 *)edges + i * 0x20);
        if (edge->flags & 2) {
            GXBegin(0x80, 0, 4);
            v = (f32 *)((u8 *)vertices + edge->vertexA * 12);
            HWPosition3f32(v[0],v[1],v[2]); GXWGFifo.u32 = 0xFF0004;
            v = (f32 *)((u8 *)vertices + edge->vertexB * 12);
            HWPosition3f32(v[0],v[1],v[2]); GXWGFifo.u32 = 0xFF0004;
            v = (f32 *)((u8 *)vertices + edge->vertexB * 12);
            x = v[0]; y = v[1]; z = v[2];
            x = extrudeX + x; y = extrudeY + y; z = extrudeZ + z;
            GXWGFifo.f32 = x; GXWGFifo.f32 = y; GXWGFifo.f32 = z; GXWGFifo.u32 = 0xFF0004;
            v = (f32 *)((u8 *)vertices + edge->vertexA * 12);
            x = v[0]; y = v[1]; z = v[2];
            x = extrudeX + x; y = extrudeY + y; z = extrudeZ + z;
            GXWGFifo.f32 = x; GXWGFifo.f32 = y; GXWGFifo.f32 = z; GXWGFifo.u32 = 0xFF0004;
        }
        if (edge->flags & 1) {
            GXBegin(0x80, 0, 4);
            v = (f32 *)((u8 *)vertices + edge->vertexB * 12);
            HWPosition3f32(v[0],v[1],v[2]); GXWGFifo.u32 = 0xFF0004;
            v = (f32 *)((u8 *)vertices + edge->vertexA * 12);
            HWPosition3f32(v[0],v[1],v[2]); GXWGFifo.u32 = 0xFF0004;
            v = (f32 *)((u8 *)vertices + edge->vertexA * 12);
            x = v[0]; y = v[1]; z = v[2];
            x = extrudeX + x; y = extrudeY + y; z = extrudeZ + z;
            GXWGFifo.f32 = x; GXWGFifo.f32 = y; GXWGFifo.f32 = z; GXWGFifo.u32 = 0xFF0004;
            v = (f32 *)((u8 *)vertices + edge->vertexB * 12);
            x = v[0]; y = v[1]; z = v[2];
            x = extrudeX + x; y = extrudeY + y; z = extrudeZ + z;
            GXWGFifo.f32 = x; GXWGFifo.f32 = y; GXWGFifo.f32 = z; GXWGFifo.u32 = 0xFF0004;
        }
    }
}
#pragma pop
