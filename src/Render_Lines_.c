/* 3D geometry drawing: the display-list passes, LOD selection, alpha groups, lights and debug shapes. */
#include "common.h"
/* This unit declares the game display list as a byte pointer: declared as GameDisplayList *,
   Render_DrawAlphaGroup and Render_Draw3DLines allocate registers differently. GDL() gives
   the typed view. */
#define RENDER_GDL_BYTE_POINTER
#include "render.h"
extern u8 *g_pGDL;
#define GDL() ((GameDisplayList *)g_pGDL)

volatile union { u8 u8; u16 u16; u32 u32; f32 f32; } GXWGFifo : 0xCC008000;
typedef union HWWGPipe { u8 u8; u16 u16; u32 u32; s32 s32; f32 f32; } HWWGPipe;
volatile HWWGPipe GXWGFifoA : 0xCC008000;
static inline u16 Render_TextureFormat(u8 *base, u32 index) { base += index << 6; return ((Texture *)base)->format; }
void Gfx_SetWorldMatrix(s32);
extern u32 m_VtxDescFlag;
enum { GX_VA_POS = 9, GX_VA_CLR0 = 11, GX_VA_TEX0 = 13 };
enum { GX_DIRECT = 1 };
enum { GX_VTXFMT0 = 0 };
enum { GX_POS_XY = 0, GX_CLR_RGBA = 1, GX_TEX_ST = 1 };
enum { GX_F32 = 4, GX_RGBA8 = 5 };
void GXBegin(u8, u32, u16);
static void Set2DLineVtxDesc(void);
void GXClearVtxDesc(void);
void GXSetVtxDesc(u8, u8);
void GXSetVtxAttrFmt(u8, u8, u8, u8, u8);
void Render_SetTextureHandle(u16);
void Render_StateBlendMode(u32 mode);
void Render_StateAlphaBlendEnable(s32 enable);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off

#pragma use_lmw_stmw on

static void Set3DLineVtxDesc(void);
/* Draws every 3D line segment in the GDL: each entry holds two endpoints with a colour, written as raw GX vertices. */
#define WIRE(p) ((const GdlWireLine *)((p) + (GDL_OFFSET(wireLines) - 0xA0000)))
void Render_Draw3DLines(void)
{
    u8 *line[2];
    u32 i;
    Gfx_SetWorldMatrix(0);
    Render_SetTextureHandle(0xFFFF);
    Render_StateAlphaBlendEnable(0);
    Set3DLineVtxDesc();
    GXBegin(0xA8, 0, GDL()->numWireLines * 2);
    line[1] = g_pGDL;
    i = 0;
    line[0] = line[1];
    while (i < ((GameDisplayList *)line[1])->numWireLines)
    {
        const u8 *p;
        f32 x0;
        f32 y0;
        f32 z0;
        u8 r0;
        u8 g0;
        u8 b1;
        u8 b0;
        f32 x1;
        f32 y1;
        f32 z1;
        u8 r1;
        u8 g1;
        /* line[0] steps 0x30 bytes per line; it is addressed from + 0xA0000, as the original
           code does, and WIRE() gives the line at that point. */
        p = line[0];
        p = p + 0xA0000;
        line[0] += 0x30;
        i++;
        z0 = WIRE(p)->a.f[2];
        y0 = WIRE(p)->a.f[1];
        x0 = WIRE(p)->a.f[0];
        *((volatile f32 *) 0xCC008000) = x0;
        *((volatile f32 *) 0xCC008000) = y0;
        *((volatile f32 *) 0xCC008000) = z0;
        b0 = WIRE(p)->color.b;
        g0 = WIRE(p)->color.g;
        *((volatile u8 *) 0xCC008000) = (r0 = WIRE(p)->color.r);
        *((volatile u8 *) 0xCC008000) = g0;
        *((volatile u8 *) 0xCC008000) = b0;
        z1 = WIRE(p)->b.f[2];
        y1 = WIRE(p)->b.f[1];
        x1 = WIRE(p)->b.f[0];
        *((volatile f32 *) 0xCC008000) = x1;
        *((volatile f32 *) 0xCC008000) = y1;
        *((volatile f32 *) 0xCC008000) = z1;
        b1 = WIRE(p)->color.b;
        g1 = WIRE(p)->color.g;
        r1 = WIRE(p)->color.r;
        *((volatile u8 *) 0xCC008000) = r1;
        *((volatile u8 *) 0xCC008000) = g1;
        *((volatile u8 *) 0xCC008000) = b1;
    }

}
#ifndef GX_LINES
#define GX_LINES 0xA8
#endif

/* Draw all queued 3D FX line segments from the global display list via GX. */
void Render_Draw3DFXLines(void)
{
    u32 offset;
    u32 i;
    Gfx_SetWorldMatrix(0);
    Render_SetTextureHandle(0xFFFF);
    Set3DLineVtxDesc();
    Render_StateBlendMode(GDL()->fxLines3D[0].blendMode);
    i = 0;
    offset = 0;
    for (; i < GDL()->numFXLines3D; i++) {
        const GameDisplayList *entry; /* slides by one line per iteration */
        f32 x0;
        f32 y0;
        f32 z0;
        u8 r0;
        u8 g0;
        u8 b1;
        u8 b0;
        f32 x1;
        f32 y1;
        f32 z1;
        u8 r1;
        u8 g1;
        GXBegin(0xA8, 0, 2);
        entry = (const GameDisplayList *)(g_pGDL + offset);
        offset += sizeof(GdlFXLine);
        z0 = entry->fxLines3D[0].v0.f[2];
        y0 = entry->fxLines3D[0].v0.f[1];
        x0 = entry->fxLines3D[0].v0.f[0];
        GXWGFifo.f32 = x0;
        GXWGFifo.f32 = y0;
        GXWGFifo.f32 = z0;
        b0 = entry->fxLines3D[0].c0.b;
        g0 = entry->fxLines3D[0].c0.g;
        r0 = entry->fxLines3D[0].c0.r;
        GXWGFifo.u8 = r0;
        GXWGFifo.u8 = g0;
        GXWGFifo.u8 = b0;
        z1 = entry->fxLines3D[0].v1.f[2];
        y1 = entry->fxLines3D[0].v1.f[1];
        x1 = entry->fxLines3D[0].v1.f[0];
        GXWGFifo.f32 = x1;
        GXWGFifo.f32 = y1;
        GXWGFifo.f32 = z1;
        b1 = entry->fxLines3D[0].c1.b;
        g1 = entry->fxLines3D[0].c1.g;
        r1 = entry->fxLines3D[0].c1.r;
        GXWGFifo.u8 = r1;
        GXWGFifo.u8 = g1;
        GXWGFifo.u8 = b1;
    }
}

/* The Dolphin SDK's GX vertex inlines (g_gxState/GXVert.h): their parameters are const, which decides CodeWarrior's
   registers for the FIFO writes (HWPosition2f32/HWClr3u8 above, the same but for const, leave r3/r5 swapped). */
static inline void GXPosition2f32(const f32 x, const f32 y) {
    GXWGFifo.f32 = (f32)x;
    GXWGFifo.f32 = (f32)y;
}
static inline void GXColor3u8(const u8 x, const u8 y, const u8 z) {
    GXWGFifo.u8 = (u8)x;
    GXWGFifo.u8 = (u8)y;
    GXWGFifo.u8 = (u8)z;
}
static inline void GXPosition3f32(const f32 x, const f32 y, const f32 z) {
    GXWGFifo.f32 = (f32)x;
    GXWGFifo.f32 = (f32)y;
    GXWGFifo.f32 = (f32)z;
}
static inline void GXColor4u8(const u8 r, const u8 g, const u8 b, const u8 a) {
    GXWGFifo.u8 = (u8)r;
    GXWGFifo.u8 = (u8)g;
    GXWGFifo.u8 = (u8)b;
    GXWGFifo.u8 = (u8)a;
}
static inline void GXTexCoord2f32(const f32 s, const f32 t) {
    GXWGFifo.f32 = (f32)s;
    GXWGFifo.f32 = (f32)t;
}

/* A 2D debug line entry (0x30 bytes): two endpoints and an RGB colour. */
typedef struct Line2D {
    f32 x0, y0;      /* 0x00 */
    u8 pad_08[8];
    f32 x1, y1;      /* 0x10 */
    u8 pad_18[8];
    u8 r, g, b;      /* 0x20 */
} Line2D;

/* Draws one 2D line in immediate mode with its flat RGB colour. */
void Render_DrawLine2D(u8 *lineArg) {
    Line2D *line = (Line2D *)lineArg;
    Set2DLineVtxDesc();
    GXBegin(0xA8, 0, 2);
    GXPosition2f32(line->x0, line->y0);
    GXColor3u8(line->r, line->g, line->b);
    GXPosition2f32(line->x1, line->y1);
    GXColor3u8(line->r, line->g, line->b);
}
/* Selects the 2D line vertex layout (direct XY f32 position, RGB565 colour), once per change. */
static void Set2DLineVtxDesc(void) {
    if (m_VtxDescFlag == 1) {
        return;
    }
    m_VtxDescFlag = 1;
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, 0 /* GX_CLR_RGB */, 1 /* GX_RGB565 */, 0);
}

/* Selects the 3D line vertex layout (direct XYZ f32 position, RGB565 colour), once per change. */
static void Set3DLineVtxDesc(void) {
    if (m_VtxDescFlag == 4) {
        return;
    }
    m_VtxDescFlag = 4;
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, 1 /* GX_POS_XYZ */, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, 0 /* GX_CLR_RGB */, 1 /* GX_RGB565 */, 0);
}
