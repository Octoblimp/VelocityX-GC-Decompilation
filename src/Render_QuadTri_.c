/* 2D drawing: debug text, point sprites, screen sprites, billboards, alpha triangles, immediate triangle groups and rectangles. */
#include "common.h"
#include "render.h"

volatile union { u8 u8; u16 u16; u32 u32; f32 f32; } GXWGFifo : 0xCC008000;
typedef union HWWGPipe { u8 u8; u16 u16; u32 u32; s32 s32; f32 f32; } HWWGPipe;
#define HW_WGPIPE (*(volatile HWWGPipe *)0xCC008000)
static inline void HWPosition2f32(const f32 x, const f32 y) { HW_WGPIPE.f32 = x; HW_WGPIPE.f32 = y; }
static inline void HWColor4u8(const u8 r, const u8 g, const u8 b, const u8 a) { HW_WGPIPE.u8 = r; HW_WGPIPE.u8 = g; HW_WGPIPE.u8 = b; HW_WGPIPE.u8 = a; }
static inline void HWTexCoord2f32(f32 s, f32 t) { HW_WGPIPE.f32 = s; HW_WGPIPE.f32 = t; }
volatile HWWGPipe GXWGFifoA : 0xCC008000;
/* GameDisplayList.flatTris .. shadedTris, the four list pointers of the immediate triangle groups. */
typedef struct TriLists { GfxFlatTri *flatTris; GdlTriGroup *groups; GfxFlatTri *quads; GfxShadedTri *shadedTris; } TriLists;
static inline void HWTexCoord2f32c(const f32 s, const f32 t) { HW_WGPIPE.f32 = s; HW_WGPIPE.f32 = t; }
static inline void HWPosition3f32c(const f32 x, const f32 y, const f32 z) { HW_WGPIPE.f32 = x; HW_WGPIPE.f32 = y; HW_WGPIPE.f32 = z; }
static inline u8 *Render_GroupAddress(u8 *offset, u8 *base) { return base + (u32)offset; }
extern s32 m_cullMode;
void Render_StateCullMode(s32);
u32 FontManager_Print(char *, s32, f32, f32);
void Render_StateSetScissor(void);
enum { GX_VTXFMT0 = 0 };
void GXBegin(u8, u32, u16);
void GXSetCurrentMtx(u32);
extern u8 g_CurrentViews;
void Gfx_SetRenderWindow(s32);
extern u8 g_fontManager[0xA148];
extern u8 g_screenText[0xA00];
extern u8 g_textcolor[8];
void Render_SetTextureHandle(u16);
extern s32 g_debugTriCount;
extern u8 g_screenText[2560];
void Render_DrawRectangle(void *);
void Render_StateBlendMode(u32 mode);
void Render_StateAlphaBlendEnable(s32 enable);
void Render_StateZWriteEnable(s32 enable);
void Set2DRectVtxDesc(void);
void Set2DRectFlatVtxDesc(void);
void Set3DRectVtxDesc(void);
void SetTriFlatVtxDesc(void);
void Gfx_SetOrthoMatrix(void);
void SetTriVtxDesc(void);
#pragma pool_data off
#pragma use_lmw_stmw on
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
void Gfx_SetCameraMatrix(void *pos, void *forward, void *up, void *right);
void Render_SaveCamera(void);
void Render_LoadCamera(void);

/* Draws the 32x80 on-screen debug text buffer, one line per row, stacking each line below the previous by the height FontManager_Print returns. */
void Render_Print(void) {
    char line[81];
    f32 y = 0.0f;
    s32 row;
    s32 col;

    for (row = 0; (s32)row < 32; row++) {
        for (col = 0; col < 80; col++) {
            line[col] = g_screenText[row * 80 + col];
        }
        line[col] = 0;
        y += (f32)(u32)((u32 (*)(char *, f32, f32, s32))FontManager_Print)(line, 0.0f, y, g_state.debugFont);
    }
}
#pragma push
static inline void FontColor1u8(const u8 value) {
    GXWGFifo.u8 = value;
}
static inline u8 FontToUpper(u8 c) {
    if (c >= 0x61 && c <= 0x7A) {
        c -= 0x20;
    }
    return c;
}


/* Draws a string as textured quads with the given font slot at screen position (x, y); spaces are skipped, lowercase is drawn as uppercase. Returns the font's glyph height. */
u32 FontManager_Print(char *text, s32 fontIndex, f32 x, f32 y) {
    u32 i;
    s32 quadCount = 0;
    Font *font;
    u8 ch;
    f32 *glyphU0;
    f32 *glyphV1;
    f32 *glyphU1;
    f32 *glyphV0;
    f32 u0Val;
    f32 v0Val;
    f32 right;
    f32 bottom;

    font = &((FontManager *)g_fontManager)->fonts[fontIndex];
    Render_SetTextureHandle(font->texture);
    Set2DRectVtxDesc();
    for (i = 0; i < strlen(text); i++) {
        if ((u8)text[i] != 0x20) {
            quadCount++;
        }
    }
    GXBegin(0x80, 0, (quadCount * 4) & 0xFFFC);
    g_debugTriCount += quadCount * 2;
    for (i = 0; i < strlen(text); i++) {
        ch = text[i];
        if (ch >= 0x61 && ch <= 0x7A) {
            ch -= 0x20;
        }
        if (ch != 0x20) {
            /* g is the font shifted by ch glyphs, so g->glyphs[0] is the glyph of ch */
            Font *g = (Font *)((u8 *)font + ch * sizeof(FontGlyph));
            f32 texU, texV;
            glyphU0 = &g->glyphs[0].u0;
            glyphV0 = &g->glyphs[0].v0;
            glyphU1 = &g->glyphs[0].u1;
            glyphV1 = &g->glyphs[0].v1;
            bottom = y + font->height;
            right = 0.6f * (f32)g->glyphs[0].width + x;
            u0Val = *glyphU0;
            v0Val = *glyphV0;
            GXWGFifo.f32 = x;
            GXWGFifo.f32 = y;
            FontColor1u8(g_textcolor[0]);
            FontColor1u8(g_textcolor[1]);
            FontColor1u8(g_textcolor[2]);
            FontColor1u8(g_textcolor[3]);
            GXWGFifo.f32 = u0Val;
            GXWGFifo.f32 = v0Val;
            texU = *glyphU0; texV = *glyphV1;
            GXWGFifo.f32 = x;
            GXWGFifo.f32 = bottom;
            FontColor1u8(g_textcolor[0]);
            FontColor1u8(g_textcolor[1]);
            FontColor1u8(g_textcolor[2]);
            FontColor1u8(g_textcolor[3]);
            GXWGFifo.f32 = texU;
            GXWGFifo.f32 = texV;
            texU = *glyphU1; texV = *glyphV1;
            GXWGFifo.f32 = right;
            GXWGFifo.f32 = bottom;
            FontColor1u8(g_textcolor[0]);
            FontColor1u8(g_textcolor[1]);
            FontColor1u8(g_textcolor[2]);
            FontColor1u8(g_textcolor[3]);
            GXWGFifo.f32 = texU;
            GXWGFifo.f32 = texV;
            texU = *glyphU1; texV = *glyphV0;
            GXWGFifo.f32 = right;
            GXWGFifo.f32 = y;
            FontColor1u8(g_textcolor[0]);
            FontColor1u8(g_textcolor[1]);
            FontColor1u8(g_textcolor[2]);
            FontColor1u8(g_textcolor[3]);
            GXWGFifo.f32 = texU;
            GXWGFifo.f32 = texV;
        }
        x += 0.6f * (f32)font->glyphs[' '].width - 2.0f;
    }
    return (u32)font->height;
}

#define GX_POINTS 0xB8
#define GX_VTXFMT0 0
#define GX_TO_ONE 5

extern f32 k_float_0_0;
/* Draws all queued point sprites in g_pGDL with alpha blending, per-sprite
 * texture, blend mode, point size (scaled by 255.0f), position, RGBA color,
 * and (0, 0) texture coordinates. */
void Render_DrawPointSprites(void) {
    f32 pointSizeScale;
    s32 offset;
    u32 rgba;
    u32 index;
    GameDisplayList *view; /* the GDL shifted by offset bytes: view->pointSprites[0] is the current sprite */
    f32 posX;
    f32 posY;
    f32 posZ;

    SetTriVtxDesc();
    Render_StateAlphaBlendEnable(1);
    pointSizeScale = 255.0f;
    index = 0;
    offset = 0;
    while (index < g_pGDL->numPointSprites) {
        Render_SetTextureHandle(((GameDisplayList *)((u8 *)g_pGDL + offset))->pointSprites[0].texture);
        Render_StateBlendMode(((GameDisplayList *)((u8 *)g_pGDL + offset))->pointSprites[0].blendMode);
        GXSetPointSize((s32)(pointSizeScale * ((GameDisplayList *)((u8 *)g_pGDL + offset))->pointSprites[0].size), GX_TO_ONE);
        GXBegin(GX_POINTS, GX_VTXFMT0, 1);
        index += 1;
        view = (GameDisplayList *)((u8 *)g_pGDL + offset);
        offset += sizeof(GdlPointSprite);
        posZ = view->pointSprites[0].z;
        posY = view->pointSprites[0].y;
        posX = view->pointSprites[0].x;
        *(volatile f32 *)0xCC008000 = posX;
        *(volatile f32 *)0xCC008000 = posY;
        *(volatile f32 *)0xCC008000 = posZ;
        rgba = view->pointSprites[0].color;
        *(volatile u8 *)0xCC008000 = rgba >> 24;
        *(volatile u8 *)0xCC008000 = rgba >> 16;
        *(volatile u8 *)0xCC008000 = rgba >> 8;
        *(volatile u8 *)0xCC008000 = rgba;
        *(volatile f32 *)0xCC008000 = k_float_0_0;
        *(volatile f32 *)0xCC008000 = k_float_0_0;
    }
    Render_StateAlphaBlendEnable(0);
}

/* Draws the render window's screen overlay (Gfx_ScreenOverlay) as a flat full-window quad. */
void Render_ScreenFlash(void)
{
    f32 x;
    f32 y;

    if (GetRenderWindow()->overlay != 0) {
        Render_StateZWriteEnable(0);
        Render_StateAlphaBlendEnable(1);
        Render_StateBlendMode(GetRenderWindow()->overlay);
        Render_SetTextureHandle(0xFFFF);
        Set2DRectFlatVtxDesc();
        GXBegin(0x80, 0, 4);
        HWPosition2f32(k_float_0_0, k_float_0_0);
        HWColor4u8(GetRenderWindow()->overlayColor.rgba.r, GetRenderWindow()->overlayColor.rgba.g, GetRenderWindow()->overlayColor.rgba.b, GetRenderWindow()->overlayColor.rgba.a);
        HWPosition2f32(k_float_0_0, (f32)GetRenderWindow()->top);
        HWColor4u8(GetRenderWindow()->overlayColor.rgba.r, GetRenderWindow()->overlayColor.rgba.g, GetRenderWindow()->overlayColor.rgba.b, GetRenderWindow()->overlayColor.rgba.a);
        x = (f32)GetRenderWindow()->left;
        y = (f32)GetRenderWindow()->top;
        HWPosition2f32(x, y);
        HWColor4u8(GetRenderWindow()->overlayColor.rgba.r, GetRenderWindow()->overlayColor.rgba.g, GetRenderWindow()->overlayColor.rgba.b, GetRenderWindow()->overlayColor.rgba.a);
        x = (f32)GetRenderWindow()->left;
        HWPosition2f32(x, k_float_0_0);
        HWColor4u8(GetRenderWindow()->overlayColor.rgba.r, GetRenderWindow()->overlayColor.rgba.g, GetRenderWindow()->overlayColor.rgba.b, GetRenderWindow()->overlayColor.rgba.a);
        Render_StateZWriteEnable(1);
        Render_StateAlphaBlendEnable(0);
    }
}
void SinCos(f32 *, f32 *, f32);
extern f32 k_float_0_5;
extern f32 k_float_45_0;
extern f32 k_float_sqrt2;
extern f32 k_float_1_0;
extern f32 k_float_neg_2_0;
void XformVec4x4(void *, void *, void *);
static inline void BBColor4u8(u8 r, u8 g, u8 b, u8 a) {
    GXWGFifo.u8 = r;
    GXWGFifo.u8 = g;
    GXWGFifo.u8 = b;
    GXWGFifo.u8 = a;
}
/* Draws every queued screen sprite (GameDisplayList.screenSprites) as a coloured, optionally rotated textured quad. */
void Render_DrawSprite(void) {
    long off;
    u32 i;
    u32 prevWin;

    f32 v0y;
    f32 v2x, v3x, v0x, v1x, v3y, v1y, v2y, r;
    f32 sinOut, cosOut;
    f32 angle;
    f32 scale, cx, cy, zero;

    prevWin = 0;
    Render_StateZWriteEnable(0);
    scale = k_float_0_5;
    zero = k_float_0_0;
    i = 0;
    off = 0;
    while (i < g_pGDL->numScreenSprites) {
        GameDisplayList *p; /* the GDL shifted by off bytes: p->screenSprites[0] is sprite i */
        u8 c0, c1, c2, c3;
        g_debugTriCount += 2;
        Render_StateBlendMode(((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].blendMode);
        Render_SetTextureHandle(((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].texture);
        if (g_CurrentViews != 1) {
            register unsigned win = ((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].window;
            if (prevWin != win) {
                prevWin = win;
                Gfx_SetRenderWindow(win);
                Render_StateSetScissor();
            }
        }
        r = scale * ((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].size;
        angle = ((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].rotation;
        cx = ((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].x;
        cy = ((GameDisplayList *)((u8 *)g_pGDL + off))->screenSprites[0].y;
        if (zero == angle) {
            f32 x1 = cx - r;
            f32 y1 = cy - r;
            cx += r;
            cy += r;

            v0x = x1;
            v2x = cx;
            v3x = cx;
            v1x = x1;
            v0y = y1;
            v3y = y1;
            v1y = cy;
            v2y = cy;
        } else {
            SinCos(&sinOut, &cosOut, k_float_45_0 + angle);
            r = r * k_float_sqrt2;
            sinOut = sinOut * r;
            cosOut = cosOut * r;
            v3y = cy - sinOut;
            v3x = cx + cosOut;
            v1x = cx - cosOut;
            v1y = cy + sinOut;
            v2x = cx + sinOut;
            v2y = cy + cosOut;
            v0x = cx - sinOut;
            v0y = cy - cosOut;
        }
        Set2DRectVtxDesc();
        GXBegin(0x80, 0, 4);
        GXWGFifo.f32 = v0x;
        i++;
        GXWGFifo.f32 = v0y;
        p = (GameDisplayList *)((u8 *)g_pGDL + off);
        off += sizeof(GdlScreenSprite);
        HWColor4u8(p->screenSprites[0].color.r, p->screenSprites[0].color.g, p->screenSprites[0].color.b, p->screenSprites[0].color.a);
        GXWGFifo.f32 = 0.0f;
        GXWGFifo.f32 = 1.0f;
        GXWGFifo.f32 = v1x;
        GXWGFifo.f32 = v1y;
        HWColor4u8(p->screenSprites[0].color.r, p->screenSprites[0].color.g, p->screenSprites[0].color.b, p->screenSprites[0].color.a);
        GXWGFifo.f32 = 0.0f;
        GXWGFifo.f32 = 0.0f;
        GXWGFifo.f32 = v2x;
        GXWGFifo.f32 = v2y;
        HWColor4u8(p->screenSprites[0].color.r, p->screenSprites[0].color.g, p->screenSprites[0].color.b, p->screenSprites[0].color.a);
        GXWGFifo.f32 = 1.0f;
        GXWGFifo.f32 = 0.0f;
        GXWGFifo.f32 = v3x;
        GXWGFifo.f32 = v3y;
        HWColor4u8(p->screenSprites[0].color.r, p->screenSprites[0].color.g, p->screenSprites[0].color.b, p->screenSprites[0].color.a);
        GXWGFifo.f32 = 1.0f;
        GXWGFifo.f32 = 1.0f;
    }
    if (prevWin) {
        Gfx_SetRenderWindow(0);
        Render_StateSetScissor();
    }
    Render_StateZWriteEnable(1);
}
static inline void GXPosition3f32c(const f32 x, const f32 y, const f32 z) {
    HW_WGPIPE.f32 = x;
    HW_WGPIPE.f32 = y;
    HW_WGPIPE.f32 = z;
}
static inline void GXTexCoord2f32c(const f32 s, const f32 t) {
    HW_WGPIPE.f32 = s;
    HW_WGPIPE.f32 = t;
}
static inline void GXColor4u8c(const u8 r, const u8 g, const u8 b, const u8 a) {
    HW_WGPIPE.u8 = r;
    HW_WGPIPE.u8 = g;
    HW_WGPIPE.u8 = b;
    HW_WGPIPE.u8 = a;
}
/* Draws all queued billboard sprites: for each of the GDL_TEXTURE_CHAINS texture chains, walks the linked list of sprites,
   transforms each center to view space, skips those past the far limit, and emits a (optionally rotated) quad. */
void Render_DrawNewBBSprites(void) {
    s32 bucketOff;
    s32 spriteOff;
    u32 texIndex;
    u32 curBlendMode;
    s8 firstInBucket;
    u16 spriteIdx;
    f32 farLimit;
    f32 cz;
    f32 v0x;
    f32 cx;
    f32 cy;
    f32 v2x;
    f32 v3x;
    f32 v1x;
    f32 v0y;
    f32 v3y;
    f32 v1y;
    f32 v2y, halfSize;
    f32 angle;
    f32 sinOut, cosOut;
    f32 pos[4] __attribute__((aligned(16)));
    u8 *p; /* the GDL shifted to the current sprite: ((GameDisplayList *)p)->billboards[0] */

    curBlendMode = -1;
    if (g_pGDL->numBillboards != 0) {
        GXSetCurrentMtx(0x3C);
        texIndex = 0;
        bucketOff = 0;
        do {
            firstInBucket = 1;
            spriteIdx = ((GameDisplayList *)((u8 *)g_pGDL + bucketOff))->billboardChains[0];
            if (spriteIdx != 0xFFFF) {
                farLimit = k_float_neg_2_0;
                while (spriteIdx < 0xFFFF) {
                    p = (u8 *)g_pGDL + (spriteOff = spriteIdx * sizeof(BillboardSprite));
                    spriteIdx = ((GameDisplayList *)p)->billboards[0].next;
                    XformVec4x4(GetRenderWindow()->viewMtx, ((GameDisplayList *)p)->billboards[0].pos, pos);
                    if (pos[2] > farLimit) continue;
                    g_debugTriCount += 2;
                    if (curBlendMode != ((GameDisplayList *)((u8 *)g_pGDL + spriteOff))->billboards[0].blendMode) {
                        curBlendMode = ((GameDisplayList *)((u8 *)g_pGDL + spriteOff))->billboards[0].blendMode;
                        Render_StateBlendMode(curBlendMode);
                    }
                    if (firstInBucket != 0) {
                        Render_SetTextureHandle(texIndex);
                        firstInBucket = 0;
                    }
                    p = (u8 *)g_pGDL + spriteOff;
                    halfSize = k_float_0_5 * ((GameDisplayList *)p)->billboards[0].size;
                    angle = ((GameDisplayList *)p)->billboards[0].rotation;
                    cz = pos[2];
                    cx = pos[0];
                    cy = pos[1];
                    if (k_float_0_0 == angle) {
                        f32 x1 = cx - halfSize;
                        f32 y1 = cy - halfSize;
                        cx += halfSize;
                        cy += halfSize;
                        v0x = cx;
                        v2x = x1;
                        v3x = x1;
                        v1x = cx;
                        v0y = y1;
                        v3y = y1;
                        v1y = cy;
                        v2y = cy;
                    } else {
                        SinCos(&sinOut, &cosOut, k_float_45_0 + angle);
                        halfSize = halfSize * k_float_sqrt2;
                        sinOut = sinOut * halfSize;
                        cosOut = cosOut * halfSize;
                        v3y = cy + sinOut;
                        v3x = cx + cosOut;
                        v1x = cx - cosOut;
                        v1y = cy - sinOut;
                        v2x = cx + sinOut;
                        v2y = cy - cosOut;
                        v0x = cx - sinOut;
                        v0y = cy + cosOut;
                    }
                    Set3DRectVtxDesc();
                    GXBegin(0x80, 0, 4);
                    HW_WGPIPE.f32 = v0x;
                    HW_WGPIPE.f32 = v0y;
                    HW_WGPIPE.f32 = cz;
                    p = (u8 *)g_pGDL + spriteOff;
                    /* colour bytes: billboards[0].rgba (0x215E4) is addressed as 0x20000 + 0x15E4 */
                    { u8 * const colorBase = p + 0x20000; p = colorBase; }
                    GXColor4u8c(p[0x15E4], p[0x15E5], p[0x15E6], p[0x15E7]);
                    HW_WGPIPE.f32 = k_float_1_0;
                    HW_WGPIPE.f32 = k_float_0_0;
                    HW_WGPIPE.f32 = v1x;
                    HW_WGPIPE.f32 = v1y;
                    HW_WGPIPE.f32 = cz;
                    GXColor4u8c(p[0x15E4], p[0x15E5], p[0x15E6], p[0x15E7]);
                    HW_WGPIPE.f32 = k_float_1_0;
                    HW_WGPIPE.f32 = k_float_1_0;
                    HW_WGPIPE.f32 = v2x;
                    HW_WGPIPE.f32 = v2y;
                    HW_WGPIPE.f32 = cz;
                    GXColor4u8c(p[0x15E4], p[0x15E5], p[0x15E6], p[0x15E7]);
                    HW_WGPIPE.f32 = k_float_0_0;
                    HW_WGPIPE.f32 = k_float_1_0;
                    HW_WGPIPE.f32 = v3x;
                    HW_WGPIPE.f32 = v3y;
                    HW_WGPIPE.f32 = cz;
                    GXColor4u8c(p[0x15E4], p[0x15E5], p[0x15E6], p[0x15E7]);
                    HW_WGPIPE.f32 = k_float_0_0;
                    HW_WGPIPE.f32 = k_float_0_0;
                }
            }
            texIndex++;
            bucketOff += 2;
        } while (texIndex < GDL_TEXTURE_CHAINS);
    }
}

/* Draws one alpha-blended triangle from the GDL alpha triangle list immediately (3 vertices).
   alphaTris (GDL offset 0x38CC0) is addressed as g_pGDL + 0x40000 + off - 0x7340. */
void Render_DrawAlphaTriangle(u16 triIndex) {
    u8 *p;
    u8 *q;
    u32 off = triIndex * sizeof(GdlAlphaTri);

    g_debugTriCount = g_debugTriCount + 1;
    Render_StateBlendMode(((GdlAlphaTri *) (Render_GroupAddress((u8 *) off, (u8 *)g_pGDL + 0x40000) - 0x7340))->blendMode);
    q = (u8 *)g_pGDL + 0x40000;
    q = (u8 *)((u32)q + off);
    Render_SetTextureHandle(((GdlAlphaTri *) (q - 0x7340))->texture);
    Gfx_SetCameraMatrix(0, 0, 0, 0);
    if (g_state.unk84 == 0xFFFF) {
        SetTriFlatVtxDesc();
        GXBegin(0x90, 0, 3);
        p = Render_GroupAddress((u8 *) off, (u8 *)g_pGDL + 0x40000);
        HWPosition3f32c(((GdlAlphaTri *) (p - 0x7340))->v[0].pos[0], ((GdlAlphaTri *) (p - 0x7340))->v[0].pos[1], ((GdlAlphaTri *) (p - 0x7340))->v[0].pos[2]);
        HWColor4u8(((GdlAlphaTri *) (p - 0x7340))->v[0].color.r, ((GdlAlphaTri *) (p - 0x7340))->v[0].color.g, ((GdlAlphaTri *) (p - 0x7340))->v[0].color.b, ((GdlAlphaTri *) (p - 0x7340))->v[0].color.a);
        HWPosition3f32c(((GdlAlphaTri *) (p - 0x7340))->v[1].pos[0], ((GdlAlphaTri *) (p - 0x7340))->v[1].pos[1], ((GdlAlphaTri *) (p - 0x7340))->v[1].pos[2]);
        HWColor4u8(((GdlAlphaTri *) (p - 0x7340))->v[1].color.r, ((GdlAlphaTri *) (p - 0x7340))->v[1].color.g, ((GdlAlphaTri *) (p - 0x7340))->v[1].color.b, ((GdlAlphaTri *) (p - 0x7340))->v[1].color.a);
        HWPosition3f32c(((GdlAlphaTri *) (p - 0x7340))->v[2].pos[0], ((GdlAlphaTri *) (p - 0x7340))->v[2].pos[1], ((GdlAlphaTri *) (p - 0x7340))->v[2].pos[2]);
        HWColor4u8(((GdlAlphaTri *) (p - 0x7340))->v[2].color.r, ((GdlAlphaTri *) (p - 0x7340))->v[2].color.g, ((GdlAlphaTri *) (p - 0x7340))->v[2].color.b, ((GdlAlphaTri *) (p - 0x7340))->v[2].color.a);
        return;
    }
    SetTriVtxDesc();
    GXBegin(0x90, 0, 3);
    p = Render_GroupAddress((u8 *) off, (u8 *)g_pGDL + 0x40000);
    HWPosition3f32c(((GdlAlphaTri *) (p - 0x7340))->v[0].pos[0], ((GdlAlphaTri *) (p - 0x7340))->v[0].pos[1], ((GdlAlphaTri *) (p - 0x7340))->v[0].pos[2]);
    HWColor4u8(((GdlAlphaTri *) (p - 0x7340))->v[0].color.r, ((GdlAlphaTri *) (p - 0x7340))->v[0].color.g, ((GdlAlphaTri *) (p - 0x7340))->v[0].color.b, ((GdlAlphaTri *) (p - 0x7340))->v[0].color.a);
    HWTexCoord2f32c(((GdlAlphaTri *) (p - 0x7340))->v[0].u, ((GdlAlphaTri *) (p - 0x7340))->v[0].v);
    HWPosition3f32c(((GdlAlphaTri *) (p - 0x7340))->v[1].pos[0], ((GdlAlphaTri *) (p - 0x7340))->v[1].pos[1], ((GdlAlphaTri *) (p - 0x7340))->v[1].pos[2]);
    HWColor4u8(((GdlAlphaTri *) (p - 0x7340))->v[1].color.r, ((GdlAlphaTri *) (p - 0x7340))->v[1].color.g, ((GdlAlphaTri *) (p - 0x7340))->v[1].color.b, ((GdlAlphaTri *) (p - 0x7340))->v[1].color.a);
    HWTexCoord2f32c(((GdlAlphaTri *) (p - 0x7340))->v[1].u, ((GdlAlphaTri *) (p - 0x7340))->v[1].v);
    HWPosition3f32c(((GdlAlphaTri *) (p - 0x7340))->v[2].pos[0], ((GdlAlphaTri *) (p - 0x7340))->v[2].pos[1], ((GdlAlphaTri *) (p - 0x7340))->v[2].pos[2]);
    HWColor4u8(((GdlAlphaTri *) (p - 0x7340))->v[2].color.r, ((GdlAlphaTri *) (p - 0x7340))->v[2].color.g, ((GdlAlphaTri *) (p - 0x7340))->v[2].color.b, ((GdlAlphaTri *) (p - 0x7340))->v[2].color.a);
    HWTexCoord2f32c(((GdlAlphaTri *) (p - 0x7340))->v[2].u, ((GdlAlphaTri *) (p - 0x7340))->v[2].v);
}

/* Draws every queued triangle group (flat triangles, shaded triangles or quads, by GDL_TRI_* type) with Z writes off. */
void Render_DrawTriGroup(void)
{
    GdlTriGroup *group;
    s32 blend;
    u32 groupIdx;
    s32 vertIdx;
    TriLists *lists;
    GdlTriGroup **groups;
    u32 triIdx;
    GfxFlatTri *a;
    GfxShadedTri *b;

    Render_StateZWriteEnable(0);
    for (groupIdx = 0; groupIdx < g_pGDL->numTriGroups; groupIdx++) {
        group = &((TriLists *)&g_pGDL->flatTris)->groups[groupIdx];
        blend = group->blendMode;
        vertIdx = group->start;
        g_debugTriCount += group->count;
        Render_StateAlphaBlendEnable(blend > 1);
        Render_StateBlendMode(blend);
        Render_SetTextureHandle(((TriLists *)&g_pGDL->flatTris)->groups[groupIdx].texture);
        switch (((TriLists *)&g_pGDL->flatTris)->groups[groupIdx].type) {
        case GDL_TRI_FLAT:
            SetTriVtxDesc();
            GXBegin(0x90, 0, ((TriLists *)&g_pGDL->flatTris)->groups[groupIdx].count * 3);
            lists = (TriLists *)&g_pGDL->flatTris;
            groups = &lists->groups;
            triIdx = 0;
            while (triIdx < (*groups)[groupIdx].count) {
                a = lists->flatTris + vertIdx++;
                triIdx++;
                GXPosition3f32(a->p0[0], a->p0[1], a->p0[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                GXTexCoord2f32(a->u0, a->v0);
                GXPosition3f32(a->p1[0], a->p1[1], a->p1[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                GXTexCoord2f32(a->corner3[0], a->corner3[1]);
                GXPosition3f32(a->p2[0], a->p2[1], a->p2[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                GXTexCoord2f32(a->corner3[2], a->corner3[3]);
            }
            break;
        case GDL_TRI_QUAD:
            SetTriVtxDesc();
            GXBegin(0x90, 0, ((TriLists *)&g_pGDL->flatTris)->groups[groupIdx].count * 6);
            lists = (TriLists *)&g_pGDL->flatTris;
            groups = &lists->groups;
            triIdx = 0;
            while (triIdx < (*groups)[groupIdx].count) {
                a = lists->quads + vertIdx++;
                GXPosition3f32(a->p0[0], a->p0[1], a->p0[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                HWTexCoord2f32(0.0f, a->u0);
                GXPosition3f32(a->p1[0], a->p1[1], a->p1[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                HWTexCoord2f32(1.0f, a->u0);
                GXPosition3f32(a->p2[0], a->p2[1], a->p2[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                HWTexCoord2f32(0.0f, a->v0);
                GXPosition3f32(a->p1[0], a->p1[1], a->p1[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                HWTexCoord2f32(1.0f, a->u0);
                GXPosition3f32(a->corner3[0], a->corner3[1], a->corner3[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                HWTexCoord2f32(1.0f, a->v0);
                GXPosition3f32(a->p2[0], a->p2[1], a->p2[2]);
                GXColor4u8(a->color[0], a->color[1], a->color[2], a->color[3]);
                triIdx++;
                HWTexCoord2f32(0.0f, a->v0);
            }
            break;
        case GDL_TRI_SHADED:
            SetTriVtxDesc();
            GXBegin(0x90, 0, ((TriLists *)&g_pGDL->flatTris)->groups[groupIdx].count * 3);
            lists = (TriLists *)&g_pGDL->flatTris;
            groups = &lists->groups;
            triIdx = 0;
            while (triIdx < (*groups)[groupIdx].count) {
                b = lists->shadedTris + vertIdx++;
                triIdx++;
                GXPosition3f32(b->pos0[0], b->pos0[1], b->pos0[2]);
                GXColor4u8(b->color[0][0], b->color[0][1], b->color[0][2], b->color[0][3]);
                GXTexCoord2f32(b->s0, b->t0);
                GXPosition3f32(b->pos1[0], b->pos1[1], b->pos1[2]);
                GXColor4u8(b->color[1][0], b->color[1][1], b->color[1][2], b->color[1][3]);
                GXTexCoord2f32(b->st1[0], b->st1[1]);
                GXPosition3f32(b->pos2[0], b->pos2[1], b->pos2[2]);
                GXColor4u8(b->color[2][0], b->color[2][1], b->color[2][2], b->color[2][3]);
                GXTexCoord2f32(b->st2[0], b->st2[1]);
            }
            break;
        }
    }
    Render_StateZWriteEnable(1);
    Render_StateAlphaBlendEnable(1);
}
/* Draws every queued windowed 2D rectangle (GameDisplayList.rectWindows), switching render windows as needed. */
void Render_DrawRectanglesWindow(void) {
    s32 off;
    u32 rectIdx;
    u32 curWindow;
    s32 vert;
    f32 v, u, y, x;
    u8 r, g, b, a;
    u8 *vtx;
    u8 *rect;

    curWindow = 0;
    if (g_pGDL->numRectWindows != 0) {
        Set2DRectVtxDesc();
        rectIdx = 0;
        off = 0;
        while (rectIdx < g_pGDL->numRectWindows) {
            if (g_CurrentViews != 1) {
                u8 window = ((GameDisplayList *)((u8 *)g_pGDL + off))->rectWindows[0].window;
                if (curWindow != window) {
                    curWindow = window;
                    Gfx_SetRenderWindow(window);
                    Render_StateSetScissor();
                    Gfx_SetOrthoMatrix();
                }
            }
            Render_StateAlphaBlendEnable((u32)(1 - ((GameDisplayList *)((u8 *)g_pGDL + off))->rectWindows[0].mode) >> 31);
            Render_SetTextureHandle(((GameDisplayList *)((u8 *)g_pGDL + off))->rectWindows[0].texture);
            Render_StateBlendMode(((GameDisplayList *)((u8 *)g_pGDL + off))->rectWindows[0].mode);
            GXBegin(0x80, 0, 4);
            rect = (u8 *)g_pGDL + off;
            for (vert = 0; vert < 4; vert++) {
                /* rectWindows (GDL offset 0x9FA00) is addressed as 0xA0000 - 0x600 */
                vtx = rect + 0xA0000;
                y = *(f32 *)(vtx - 0x5FC);
                x = *(f32 *)(vtx - 0x600);
                GXWGFifo.f32 = x;
                GXWGFifo.f32 = y;
                a = vtx[-0x5E5];
                b = vtx[-0x5E6];
                g = vtx[-0x5E7];
                r = vtx[-0x5E8];
                GXWGFifo.u8 = r;
                GXWGFifo.u8 = g;
                GXWGFifo.u8 = b;
                GXWGFifo.u8 = a;
                v = *(f32 *)(vtx - 0x5EC);
                u = *(f32 *)(vtx - 0x5F0);
                GXWGFifo.f32 = u;
                GXWGFifo.f32 = v;
                rect += 0x20;
            }
            off += sizeof(Gfx2DQuad);
            rectIdx++;
        }
        if (curWindow != 0) {
            Gfx_SetRenderWindow(0);
            Render_StateSetScissor();
            Gfx_SetOrthoMatrix();
        }
        Render_StateAlphaBlendEnable(1);
    }
}

/* Draws every 2D rectangle queued this frame as one quad each, with its texture and blend mode. */
void Render_DrawRectangles(void) {
    s32 blend;
    f32 t, s, y, x;
    u8 r, g, b, a;
    s32 j;
    u32 offset;
    u32 i;
    u32 count;
    Gfx2DVertex *p;
    Gfx2DVertex *v;
    u8 *q;
    count = g_pGDL->numRects;
    if (count == 0) return;
    g_debugTriCount += count * 2;
    Render_StateZWriteEnable(0);
    Set2DRectVtxDesc();
    i = 0;
    offset = 0;
    for (; q = (u8 *)g_pGDL, i < ((GameDisplayList *)q)->numRects; i++) {
        blend = ((GameDisplayList *)(q + offset))->rects[0].mode;
        Render_StateAlphaBlendEnable(blend > 1);
        Render_StateBlendMode(blend);
        Render_SetTextureHandle(((GameDisplayList *)((u8 *)g_pGDL + offset))->rects[0].texture);
        GXBegin(0x80, 0, 4);
        v = (Gfx2DVertex *)((u8 *)g_pGDL + offset);
        for (j = 0; j < 4; j++) {
            p = ((GameDisplayList *)v)->rects[0].vtx; /* v walks the vertices of rect i from the GDL base */
            y = p->y; x = p->x;
            GXWGFifo.f32 = x;
            GXWGFifo.f32 = y;
            a = p->color.rgba.a; b = p->color.rgba.b; g = p->color.rgba.g; r = p->color.rgba.r;
            GXWGFifo.u8 = r;
            GXWGFifo.u8 = g;
            GXWGFifo.u8 = b;
            GXWGFifo.u8 = a;
            t = p->v; s = p->u;
            GXWGFifo.f32 = s;
            GXWGFifo.f32 = t;
            v++;
        }
        offset += sizeof(Gfx2DQuad);
    }
    Render_StateAlphaBlendEnable(1);
}


/* Draws a screen-space textured quad with an orthographic camera, restoring cull mode and camera afterwards. */
void Render_DrawRectangle(void *arg) {
    s32 oldCull = m_cullMode;
    Gfx2DVertex *v;
    s32 i;
    Gfx2DQuad *rect = (Gfx2DQuad *)arg;

    g_debugTriCount += 2;
    Render_StateCullMode(0);
    Render_StateAlphaBlendEnable((u32)(1 - rect->mode) >> 31);
    Render_SaveCamera();
    Gfx_SetOrthoMatrix();
    Render_StateZWriteEnable(0);
    Render_StateBlendMode(rect->mode);
    Render_SetTextureHandle(rect->texture);
    Set2DRectVtxDesc();
    GXBegin(0x80, 0, 4);
    v = rect->vtx;
    for (i = 0; i < 4; i++, v++) {
        HWPosition2f32(v->x, v->y);
        HWColor4u8(v->color.rgba.r, v->color.rgba.g, v->color.rgba.b, v->color.rgba.a);
        HWTexCoord2f32(v->u, v->v);
    }
    if (rect->mode) {
        Render_StateAlphaBlendEnable(0);
    }
    Render_StateZWriteEnable(1);
    Render_StateCullMode(oldCull);
    Render_LoadCamera();
}
/* Sets the current text color (RGBA) stored at g_textcolor. */
void Gfx_SetTextColor(u8 red, u8 green, u8 blue, u8 alpha) {
    struct { u8 r, g, b, a; } *color = (void *)g_textcolor;
    color->r = red;
    color->g = green;
    color->b = blue;
    color->a = alpha;
}

