/* The game display list: queues geometry, sprites, lines, lights and matrices for the frame, and builds the depth-sorted alpha pass. */
#include "common.h"
#include "anim.h"
#include "render.h"

/* Bit 0: single full-screen view; bits 1-4: the active split-screen views. */
extern u8 g_CurrentViews;
extern u8 g_identity[64];
extern u32 g_DLBufferOn;
extern f32 kZeroF;
extern f32 kOneF;
extern f32 g_alphaTestMin;
extern f32 g_AlphaTestMax;
extern f32 g_AlphaScale;
extern s32 lbl_803C9030; /* default constant colour of unculled LODs: a zero GXColor image in .sbss2 */

void Gfx_SetRenderWindow(s32);
void QuaternionToSubMatrix(void *, void *);
s32 Allocate(s32 size, s32 flags, f32 *tag);
void *memset(void *, s32, u32);
void Deallocate(void *);
void *memcpy();
s32 Gfx_AddWorldMatrixState_CacheMatrix();
s32 Gfx_GetLightState(void);
DLSkinEntry *DisplayList_AddGroup_Skin(void);
void Gfx_DisplayList_Destroy(void);
void Render_InitDisplayList(void);
s32 Gfx_DisplayList_Create(void);
void CopyVector(u32 *dst, u32 *src);
void CopyMatrix(void *dst, void *src);
void XformVec(f32 *m, f32 *v, f32 *out);
void ScaleMatrix(f32 *m, f32 *scale);
Gfx2DQuad *Gfx_Add2DRectangle(void);
void Render_DrawRectangle(void);
void *Gfx_GetWorldMatrixState(u32 index);
void Render_DrawAlphaGroup(u16);
void Render_DrawAlphaTriangle(void);
void XformVec4x4(f32 *m, f32 *v, f32 *out);
void MemClr32(void *, s32);
GeomLOD *Gfx_GetCullLODGX(LodGeometry *, void *, u8 *, u8);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

/* w of vertex v of alpha triangle tri, from a base that moves eight triangles per step. */
#define ALPHA_TRI_W(off, tri, vtx) (*(f32 *)((u8 *)g_pGDL + (off) + GDL_OFFSET(alphaTris[tri].v[vtx].pos[3])))

/* Allocates the game display list and sets w = 1 on every alpha triangle vertex.
   Returns 0 if the allocation fails. */
s32 Gfx_DisplayList_Create(void)
{
    s32 i;
    s32 off;
    f32 one;

    g_pGDL = (GameDisplayList *)Allocate(sizeof(GameDisplayList), 0, (void *)&kZeroF);
    if (g_pGDL == NULL) {
        return 0;
    }
    one = kOneF;
    off = 0;
    for (i = 0; i < GDL_MAX_ALPHA_TRIS / 8; i++) {
        ALPHA_TRI_W(off, 0, 0) = one;
        ALPHA_TRI_W(off, 0, 1) = one;
        ALPHA_TRI_W(off, 0, 2) = one;
        ALPHA_TRI_W(off, 1, 0) = one;
        ALPHA_TRI_W(off, 1, 1) = one;
        ALPHA_TRI_W(off, 1, 2) = one;
        ALPHA_TRI_W(off, 2, 0) = one;
        ALPHA_TRI_W(off, 2, 1) = one;
        ALPHA_TRI_W(off, 2, 2) = one;
        ALPHA_TRI_W(off, 3, 0) = one;
        ALPHA_TRI_W(off, 3, 1) = one;
        ALPHA_TRI_W(off, 3, 2) = one;
        ALPHA_TRI_W(off, 4, 0) = one;
        ALPHA_TRI_W(off, 4, 1) = one;
        ALPHA_TRI_W(off, 4, 2) = one;
        ALPHA_TRI_W(off, 5, 0) = one;
        ALPHA_TRI_W(off, 5, 1) = one;
        ALPHA_TRI_W(off, 5, 2) = one;
        ALPHA_TRI_W(off, 6, 0) = one;
        ALPHA_TRI_W(off, 6, 1) = one;
        ALPHA_TRI_W(off, 6, 2) = one;
        ALPHA_TRI_W(off, 7, 0) = one;
        ALPHA_TRI_W(off, 7, 1) = one;
        ALPHA_TRI_W(off, 7, 2) = one;
        off += 8 * sizeof(GdlAlphaTri);
    }
    g_pGDL->unk24D1F2 = 0;
    return 1;
}

/* Frees the GDL and display list buffers. */
void Gfx_DisplayList_Destroy(void) {
    Deallocate(g_pGDL);
    Deallocate(g_pDL);
}

/* Starts a new frame's display lists: clears the GDL counters and the texture chains, points
 * the vertex lists at the half chosen by g_DLBufferOn, then flips the double-buffer flag and
 * resets the render state. */
void Render_InitDisplayList(void) {
    memset(g_pGDL, 0, GDL_OFFSET(alphaBuckets));
    memset(g_pGDL->billboardChains, 0xFF, sizeof(g_pGDL->billboardChains));
    memset(g_pDL->opaqueChains, 0xFF, sizeof(g_pDL->opaqueChains));
    memset(g_pDL->sortedChains, 0xFF, sizeof(g_pDL->sortedChains));
    if (g_DLBufferOn != 0) {
        g_pGDL->shadedTris = g_pGDL->shadedTriBuf[0];
        g_pGDL->flatTris = g_pGDL->flatTriBuf[0];
        g_pGDL->quads = g_pGDL->quadBuf[0];
    } else {
        g_pGDL->shadedTris = g_pGDL->shadedTriBuf[1];
        g_pGDL->flatTris = g_pGDL->flatTriBuf[1];
        g_pGDL->quads = g_pGDL->quadBuf[1];
    }
    g_pGDL->triGroups = g_pGDL->triGroupBuf;
    g_pGDL->pointSpriteList = g_pGDL->pointSprites;
    g_DLBufferOn = !g_DLBufferOn;
    Gfx_SetRenderWindow(0);
    GetRenderWindow()->overlay = 0;
    g_state.numLights = 0;
    g_state.lightsDirty = 1;
    g_state.defaultEnvmap = 1;
    g_pGDL->numEnvmaps = 1;
}

/* Allocates the next 3D effect line from its ring of 0x100 and returns it. */
GdlFXLine *Gfx_Add3DLineFX(void)
{
  u32 slotInfo[2]; /* entry size, index: the original keeps them on the stack */
  GameDisplayList *gdl = g_pGDL;
  if (gdl->numFXLines3D >= GDL_MAX_FX_LINES_3D)
  {
    gdl->numFXLines3D = 0;
  }
  gdl = g_pGDL;
  slotInfo[1] = gdl->numFXLines3D;
  gdl->numFXLines3D = slotInfo[1] + 1;
  slotInfo[0] = sizeof(GdlFXLine);
  return (GdlFXLine *)(((u8 *)gdl + GDL_OFFSET(fxLines3D)) + (slotInfo[1] * slotInfo[0]));
}

/* Appends a 2D effect line, unless the list is already full. */
void Gfx_Add2DFXLine(RenderVec4Words *v0, RenderVec4Words *v1, GXColor *c0, GXColor *c1, u8 blendMode) {
    u32 n = g_pGDL->numFXLines2D;
    if (n != GDL_MAX_FX_LINES_2D) {
        GdlFXLine *line = (GdlFXLine *)((u8 *)g_pGDL + GDL_OFFSET(fxLines2D)) + n;
        line->v0 = *v0;
        g_pGDL->fxLines2D[g_pGDL->numFXLines2D].v1 = *v1;
        g_pGDL->fxLines2D[g_pGDL->numFXLines2D].c0 = *c0;
        g_pGDL->fxLines2D[g_pGDL->numFXLines2D].c1 = *c1;
        g_pGDL->fxLines2D[g_pGDL->numFXLines2D].blendMode = blendMode;
        g_pGDL->numFXLines2D++;
    }
}

/* Allocates the next billboard sprite from its ring and links it at the head of the chain of
   billboards using the same texture. */
BillboardSprite *Gfx_AddBillBoardSprite(u16 texture) {
    u32 index;
    BillboardSprite *sprite;
    if (g_pGDL->numBillboards == GDL_MAX_BILLBOARDS - 1) g_pGDL->numBillboards = 0;
    sprite = &g_pGDL->billboards[g_pGDL->numBillboards];
    sprite->next = g_pGDL->billboardChains[texture];
    index = g_pGDL->numBillboards;
    g_pGDL->numBillboards = index + 1;
    g_pGDL->billboardChains[texture] = index;
    return sprite;
}
/* Begins a flat-shaded triangle group. Reuses the previous group if it is an open flat group
   with the same texture and blend mode; returns the next free flat triangle. */
GfxFlatTri *Gfx_Begin_GroupTriFlat(u16 texture, u16 blendMode, s8 flags) {
    u32 index;

    index = g_pGDL->numTriGroups;
    if (index >= GDL_MAX_TRI_GROUPS) {
        index = 0;
        g_pGDL->numTriGroups = 0;
    }

    if (index != 0 && g_pGDL->triGroups[index - 1].type == GDL_TRI_FLAT && g_pGDL->triGroups[index - 1].limit >= GDL_TRI_GROUP_OPEN && texture == g_pGDL->triGroups[index - 1].texture && blendMode == g_pGDL->triGroups[index - 1].blendMode) {
        g_pGDL->numTriGroups -= 1;
    } else {
        g_pGDL->triGroups[index].type = GDL_TRI_FLAT;
        g_pGDL->triGroups[index].reserved = 0;
        g_pGDL->triGroups[index].flags = flags;
        g_pGDL->triGroups[index].start = g_pGDL->numFlatTris;
        g_pGDL->triGroups[index].count = 0;
        g_pGDL->triGroups[index].texture = texture;
        g_pGDL->triGroups[index].blendMode = blendMode;
        g_pGDL->triGroups[index].limit = GDL_TRI_GROUP_OPEN;
        g_pGDL->triGroups[index].scrollU = 0.0f;
        g_pGDL->triGroups[index].scrollV = 0.0f;
    }
    return g_pGDL->flatTris + g_pGDL->numFlatTris;
}

/* Begins a flat quad group, as Gfx_Begin_GroupTriFlat; returns the next free quad. */
GfxFlatTri *Gfx_Begin_GroupQuadFlat(u16 texture, u16 blendMode, s8 flags) {
    u32 index = g_pGDL->numTriGroups;

    if (index >= GDL_MAX_TRI_GROUPS) {
        index = 0;
        g_pGDL->numTriGroups = 0;
    }

    if (index != 0 && g_pGDL->triGroups[index - 1].type == GDL_TRI_QUAD && g_pGDL->triGroups[index - 1].limit >= GDL_TRI_GROUP_OPEN && texture == g_pGDL->triGroups[index - 1].texture && blendMode == g_pGDL->triGroups[index - 1].blendMode) {
        g_pGDL->numTriGroups = g_pGDL->numTriGroups - 1;
    } else {
        g_pGDL->triGroups[index].type = GDL_TRI_QUAD;
        g_pGDL->triGroups[index].reserved = 0;
        g_pGDL->triGroups[index].flags = flags;
        g_pGDL->triGroups[index].start = g_pGDL->numQuads;
        g_pGDL->triGroups[index].count = 0;
        g_pGDL->triGroups[index].texture = texture;
        g_pGDL->triGroups[index].blendMode = blendMode;
        g_pGDL->triGroups[index].limit = GDL_TRI_GROUP_OPEN;
        g_pGDL->triGroups[index].scrollU = 0.0f;
        g_pGDL->triGroups[index].scrollV = 0.0f;
    }

    return g_pGDL->quads + g_pGDL->numQuads;
}

/* Begins a Gouraud-shaded triangle group, as Gfx_Begin_GroupTriFlat; returns the next free
   shaded triangle. */
GfxShadedTri *Gfx_Begin_GroupTriShaded(u16 texture, u16 blendMode, s8 flags) {
    u32 index = g_pGDL->numTriGroups;

    if (index >= GDL_MAX_TRI_GROUPS) {
        index = 0;
        g_pGDL->numTriGroups = 0;
    }

    if (index != 0 && g_pGDL->triGroups[index - 1].type == GDL_TRI_SHADED && g_pGDL->triGroups[index - 1].limit >= GDL_TRI_GROUP_OPEN && texture == g_pGDL->triGroups[index - 1].texture && blendMode == g_pGDL->triGroups[index - 1].blendMode) {
        g_pGDL->numTriGroups = g_pGDL->numTriGroups - 1;
    } else {
        g_pGDL->triGroups[index].type = GDL_TRI_SHADED;
        g_pGDL->triGroups[index].reserved = 0;
        g_pGDL->triGroups[index].flags = flags;
        g_pGDL->triGroups[index].start = g_pGDL->numShadedTris;
        g_pGDL->triGroups[index].count = 0;
        g_pGDL->triGroups[index].texture = texture;
        g_pGDL->triGroups[index].blendMode = blendMode;
        g_pGDL->triGroups[index].limit = GDL_TRI_GROUP_OPEN;
        g_pGDL->triGroups[index].scrollU = 0.0f;
        g_pGDL->triGroups[index].scrollV = 0.0f;
    }

    return g_pGDL->shadedTris + g_pGDL->numShadedTris;
}

/* Adds count primitives to the group being built and closes it. The vertex list of the
 * group's type advances by the same count. */
void Gfx_End_GroupTri(s32 count) {
    GdlTriGroup *groups = g_pGDL->triGroups;
    groups[g_pGDL->numTriGroups].count += count;
    groups = g_pGDL->triGroups;
    if (groups[g_pGDL->numTriGroups].count != 0) {
        switch (groups[g_pGDL->numTriGroups].type) {
        case GDL_TRI_FLAT: g_pGDL->numFlatTris += count; break;
        case GDL_TRI_SHADED: g_pGDL->numShadedTris += count; break;
        case 2: break;
        case GDL_TRI_QUAD: g_pGDL->numQuads += count; break;
        }
        g_pGDL->numTriGroups = g_pGDL->numTriGroups + 1;
    }
}

/* Queues a screen sprite; ignored once the list is full. */
void Gfx_Add2DSprite(f32 *position, s16 texture, GXColor *color, s8 blendMode, f32 size, f32 rotation) {
    if (g_pGDL->numScreenSprites == GDL_MAX_SCREEN_SPRITES) {
        return;
    }
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].x = position[0];
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].y = position[1];
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].z = position[2];
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].size = size;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].rotation = rotation;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].color = *color;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].texture = texture;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].blendMode = blendMode;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].window = g_currentWindow;
    g_pGDL->numScreenSprites++;
}

/* Queues a corona (light flare sprite), scaled by the render window's corona scale; ignored
   once the list is full. */
void Gfx_AddCorona(f32 *position, s16 texture, GXColor *color, s8 blendMode, f32 size, f32 rotation) {
    if (g_pGDL->numScreenSprites == GDL_MAX_SCREEN_SPRITES) {
        return;
    }
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].x = position[0];
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].y = position[1];
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].z = position[2];
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].size = size * GetRenderWindow()->coronaScale;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].rotation = rotation;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].color = *color;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].texture = texture;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].blendMode = blendMode;
    g_pGDL->screenSprites[g_pGDL->numScreenSprites].window = g_currentWindow;
    g_pGDL->numScreenSprites++;
}

/* Returns the next 2D rectangle from the ring of windowed rectangles, tagged with the current
   render window. */
Gfx2DQuad *Gfx_Add2DRectangleRenderWindow(void) {
    u32 index;
    u8 *gdl; /* byte pointer: the returned address is built as gdl + index * 0x84 + offset */
    Gfx2DQuad *slots;
    if (g_pGDL->numRectWindows >= GDL_MAX_RECT_WINDOWS) {
        g_pGDL->numRectWindows = 0;
    }
    slots = g_pGDL->rectWindows;
    slots[g_pGDL->numRectWindows].window = (u8)g_currentWindow;
    gdl = (u8 *)g_pGDL;
    index = ((GameDisplayList *)gdl)->numRectWindows;
    ((GameDisplayList *)gdl)->numRectWindows = index + 1;
    return (Gfx2DQuad *)(gdl + index * sizeof(Gfx2DQuad) + GDL_OFFSET(rectWindows));
}

/* Returns the next 2D rectangle from its ring. */
Gfx2DQuad *Gfx_Add2DRectangle(void)
{
  GameDisplayList *gdl = g_pGDL;
  if (gdl->numRects >= GDL_MAX_RECTS)
  {
    gdl->numRects = 0;
  }
  gdl = g_pGDL;
  return (Gfx2DQuad *)(((u8 *)gdl + GDL_OFFSET(rects)) + (gdl->numRects++ * sizeof(Gfx2DQuad)));
}

/* Queues a 2D rectangle on the back blendMode: tail-calls Render_DrawRectangle with the same arguments. */
void Gfx_Add2DRectangleBack(void) {
    Render_DrawRectangle();
    return;
}

/* Appends one alpha-blended group to the alpha group list: the LOD and group, the current
   window, the model-view matrix of the given world matrix and the constant colour. Does
   nothing when the list is full. */
void DisplayList_AddAlphaGroup(GeomLOD *lod, s32 groupIndex, u32 matrixIndex, u8 useConstColor, GXColor constColor) {
    if (g_pGDL->numAlphaGroups != GDL_MAX_ALPHA_GROUPS) {
        g_pGDL->alphaGroups[g_pGDL->numAlphaGroups].lod = lod;
        g_pGDL->alphaGroups[g_pGDL->numAlphaGroups].groupIndex = groupIndex;
        g_pGDL->alphaGroups[g_pGDL->numAlphaGroups].window = g_currentWindow;
        if (g_CurrentViews != 1) {
            Gfx_SetWorldMatrix(Gfx_GetWorldMatrixState(matrixIndex));
        }
        memcpy(g_pGDL->alphaGroups[g_pGDL->numAlphaGroups].modelViewMtx, GetRenderWindow()->modelViewMtx, 0x40);
        g_pGDL->alphaGroups[g_pGDL->numAlphaGroups].useConstColor = useConstColor;
        g_pGDL->alphaGroups[g_pGDL->numAlphaGroups].constColor = constColor;
        g_pGDL->numAlphaGroups++;
    }
}

/* Links alpha draw `key` into the bucket of depth z, widening the depth range as needed. */
static inline void Gfx_AlphaBucketAdd(u32 key, f32 z)
{
    u32 bucket;
    f32 scale;

    if (g_alphaTestMin > z) {
        g_alphaTestMin = z;
    }
    if (g_AlphaTestMax < z) {
        g_AlphaTestMax = z;
    }
    scale = 255.0f / (g_AlphaTestMax - g_alphaTestMin);
    g_AlphaScale = scale;
    bucket = (u32)(scale * (z - g_alphaTestMin));
    if (bucket >= GDL_ALPHA_BUCKETS) {
        bucket = GDL_ALPHA_BUCKETS - 1;
    }
    g_pGDL->alphaDraws[key].next = g_pGDL->alphaBuckets[bucket];
    g_pGDL->alphaBuckets[bucket] = key;
}
static inline void Gfx_AlphaSetEntry(GdlAlphaDraw *slot, void (*draw)(u16), u16 arg)
{
    slot->draw = draw;
    slot->arg = arg;
}
/* Builds the alpha-pass draw list: sorts each alpha triangle into a depth bucket by view-space z,
   then chains the alpha groups by texture and appends one group draw per entry. */
void Gfx_SortAlpha(void) {
    u16 bucket;
    GdlAlphaDraw *drawSlot;
    u32 drawCount;
    u16 groupHead[GDL_TEXTURE_CHAINS];
    u16 tri;
    f32 z;
    GdlAlphaGroup *group;
    u16 groupIdx;
    u16 cur;

    MemClr32(g_pGDL->alphaBuckets, sizeof(g_pGDL->alphaBuckets));
    g_pGDL->numAlphaDraws = 1;
    for (tri = 0; tri < g_pGDL->numAlphaTris; tri++) {
        XformVec4x4(&GetRenderWindow()->viewMtx[0][0], g_pGDL->alphaTris[(u16)tri].v[0].pos, g_pGDL->alphaTris[(u16)tri].v[0].pos);
        XformVec4x4(&GetRenderWindow()->viewMtx[0][0], g_pGDL->alphaTris[(u16)tri].v[1].pos, g_pGDL->alphaTris[(u16)tri].v[1].pos);
        XformVec4x4(&GetRenderWindow()->viewMtx[0][0], g_pGDL->alphaTris[(u16)tri].v[2].pos, g_pGDL->alphaTris[(u16)tri].v[2].pos);
        z = 0.333333f * (g_pGDL->alphaTris[(u16)tri].v[2].pos[2] + (g_pGDL->alphaTris[(u16)tri].v[0].pos[2] + g_pGDL->alphaTris[(u16)tri].v[1].pos[2]));
        g_pGDL->alphaDraws[g_pGDL->numAlphaDraws].draw = (void (*)(u16))Render_DrawAlphaTriangle;
        g_pGDL->alphaDraws[g_pGDL->numAlphaDraws].arg = tri;
        Gfx_AlphaBucketAdd(g_pGDL->numAlphaDraws++, z);
    }
    group = g_pGDL->alphaGroups;
    memset(groupHead, -1, sizeof(groupHead));
    for (groupIdx = 0; groupIdx < g_pGDL->numAlphaGroups; groupIdx++) {
        u16 texture = group->lod->groups[group->groupIndex].texture;
        group->next = groupHead[texture];
        group++;
        groupHead[texture] = groupIdx;
    }
    drawCount = g_pGDL->numAlphaDraws;
    if (g_pGDL->numAlphaGroups != 0) {
        drawSlot = &g_pGDL->alphaDraws[drawCount];
        for (bucket = 0; bucket < GDL_TEXTURE_CHAINS; bucket++) {
            cur = groupHead[bucket];
            while (cur != 0xFFFF) {
                group = &g_pGDL->alphaGroups[cur];
                Gfx_AlphaSetEntry(drawSlot, Render_DrawAlphaGroup, cur);
                Gfx_AlphaBucketAdd(drawCount++, 0.0f);
                drawSlot++;
                cur = group->next;
            }
        }
    }
    g_pGDL->numAlphaDraws = drawCount;
}
/* Walks the alpha bucket chains from back to front and calls every queued draw. */
void DrawAlphaTable(void) {
    u32 index;
    u16 next;
    u16 bucket;
    for (bucket = 0; bucket < GDL_ALPHA_BUCKETS; bucket++) {
        next = g_pGDL->alphaBuckets[bucket];
        while (next != 0) {
            index = next & 0xFFFF;
            g_pGDL->alphaDraws[index].draw(g_pGDL->alphaDraws[index].arg);
            next = g_pGDL->alphaDraws[index].next;
        }
    }
}

/* Stores the render state's lights as a new light set if they changed; returns the index of
   the current light set. */
s32 Gfx_GetLightState(void) {
    u32 i;
    u32 index;
    GdlLightSet *dst;
    RenderState *state = &g_state;

    if (state->lightsDirty == 0) {
        return g_pGDL->numLightSets - 1;
    }
    if (g_pGDL->numLightSets >= GDL_MAX_LIGHT_SETS) {
        g_pGDL->numLightSets = 0;
    }
    index = g_pGDL->numLightSets;
    g_pGDL->numLightSets = index + 1;
    state->lightsDirty = 0;
    dst = (GdlLightSet *)((u8 *)g_pGDL + index * sizeof(GdlLightSet) + GDL_OFFSET(lightSets));
    dst->ambientColor.packed = g_state.ambientColor.packed;
    dst->dirLightColor.packed = g_state.dirLightColor.packed;
    dst->dirLightDir = *(RenderVec4Words *)g_state.dirLightDir;
    dst->numPointLights = g_state.numLights;
    for (i = 0; i < dst->numPointLights; i++) {
        dst->pointLights[i][0] = g_state.lights[i].pos[0];
        dst->pointLights[i][1] = g_state.lights[i].pos[1];
        dst->pointLights[i][2] = g_state.lights[i].pos[2];
        dst->pointLights[i][3] = g_state.lights[i].range;
        dst->pointColors[i].packed = g_state.lights[i].color.packed;
    }
    return index;
}

#pragma push
#pragma opt_propagation off
/* Adds an environment map unless an identical one is already queued (useDefault = 0), or
   replaces the default entry 0; then selects which of the two the following geometry uses. */
void Gfx_SetEnvmap(u16 texture, u16 texture2, s8 useDefault, f32 scaleU, f32 scaleV) {
    u8 *slot;
    GameDisplayList *entry;
    GameDisplayList *gdl;
    u32 count;
    s32 i;

    if (useDefault == 0) {
        gdl = g_pGDL;
        count = gdl->numEnvmaps;
        /* entry slides one envmap per step, so entry->envmaps[0] is envmap i */
        entry = (GameDisplayList *)((u8 *)gdl + sizeof(GdlEnvmap));
        for (i = 1; i < count; i++) {
            if (entry->envmaps[0].scaleU == scaleU && entry->envmaps[0].scaleV == scaleV && entry->envmaps[0].texture2 == texture2 && entry->envmaps[0].texture == texture) {
                return;
            }
            entry = (GameDisplayList *)((u8 *)entry + sizeof(GdlEnvmap));
        }
        /* the envmap address is built as 0xF0000 + count * 0xC + 0x3A80 */
        slot = (u8 *)gdl + 0xF0000;
        slot += count * sizeof(GdlEnvmap);
        ((GdlEnvmap *)(slot + GDL_OFFSET(envmaps) - 0xF0000))->scaleU = scaleU;
        slot = (u8 *)g_pGDL + 0xF0000;
        slot += g_pGDL->numEnvmaps * sizeof(GdlEnvmap);
        ((GdlEnvmap *)(slot + GDL_OFFSET(envmaps) - 0xF0000))->scaleV = scaleV;
        slot = (u8 *)g_pGDL + 0xF0000;
        slot += g_pGDL->numEnvmaps * sizeof(GdlEnvmap);
        ((GdlEnvmap *)(slot + GDL_OFFSET(envmaps) - 0xF0000))->texture2 = texture2;
        slot = (u8 *)g_pGDL + 0xF0000;
        slot += g_pGDL->numEnvmaps * sizeof(GdlEnvmap);
        ((GdlEnvmap *)(slot + GDL_OFFSET(envmaps) - 0xF0000))->texture = texture;
        g_pGDL->numEnvmaps += 1;
    } else {
        g_pGDL->envmaps[0].scaleU = scaleU;
        g_pGDL->envmaps[0].scaleV = scaleV;
        g_pGDL->envmaps[0].texture2 = texture2;
        g_pGDL->envmaps[0].texture = texture;
    }
    g_state.defaultEnvmap = useDefault;
}
#pragma pop
/* Returns the index of the last envmap entry, or 0 when the default envmap is selected. */
s32 Gfx_GetEnvmapState(void) {
    s8 useDefault = g_state.defaultEnvmap;
    if (useDefault) return 0;
    return g_pGDL->numEnvmaps - 1;
}

/* Registers a caller-owned world matrix; returns its world matrix index, or
   WORLD_MATRIX_IDENTITY for a null matrix. */
u32 Gfx_AddWorldMatrixState_NonCached(u32 matrix) {
    u32 index;
    u32 *slots;
    if (!matrix) return WORLD_MATRIX_IDENTITY;
    if (g_pGDL->numWorldMatrices >= GDL_MAX_MATRICES) g_pGDL->numWorldMatrices = 0;
    index = g_pGDL->numWorldMatrices;
    slots = (u32 *)g_pGDL->worldMatrices;
    slots[index] = matrix;
    index = g_pGDL->numWorldMatrices;
    g_pGDL->numWorldMatrices = index + 1;
    return index;
}

/* Copies a matrix into the next matrix cache slot and registers it as the next world matrix;
   returns that world matrix index (WORLD_MATRIX_IDENTITY for a null matrix). */
s32 Gfx_AddWorldMatrixState_CacheMatrix(s32 mtx, void *unused)
{
    s32 index;
    int cacheIndex;
    u8 *slot;
    u32 offset;
    if (((u32) mtx) == 0)
    {
        return WORLD_MATRIX_IDENTITY;
    }
    if (g_pGDL->numWorldMatrices >= GDL_MAX_MATRICES)
    {
        g_pGDL->numWorldMatrices = 0;
    }
    if (g_pGDL->numCachedMatrices >= GDL_MAX_MATRICES)
    {
        g_pGDL->numCachedMatrices = 0;
    }
    offset = (g_pGDL->numCachedMatrices << 6) + GDL_OFFSET(cachedMatrices);
    CopyMatrix((u8 *)g_pGDL + offset, (void *) mtx);
    /* worldMatrices = 0xF0000 + 0x3C00, built in two steps */
    slot = ((u8 *) g_pGDL + 0xF0000) + (GDL_OFFSET(worldMatrices) - 0xF0000);
    offset = ((cacheIndex = g_pGDL->numCachedMatrices) << 6) + GDL_OFFSET(cachedMatrices);
    *((u32 *) (slot + (g_pGDL->numWorldMatrices << 2))) = (u32) ((u8 *)g_pGDL + offset);
    g_pGDL->numCachedMatrices += 1;
    index = g_pGDL->numWorldMatrices;
    g_pGDL->numWorldMatrices = index + 1;
    return index;
}

/* Builds a world matrix from a quaternion, an optional scale and a position in the next matrix
   cache slot, registers it as the next world matrix and returns its index. */
s32 Gfx_AddWorldMatrixState_CacheMatrixQuaternionScalePos(s32 quat, s32 scale, s32 pos) {
    s32 index;

    ((f32 *)pos)[3] = 1.0f;
    if (g_pGDL->numWorldMatrices >= GDL_MAX_MATRICES) {
        g_pGDL->numWorldMatrices = 0;
    }
    if (g_pGDL->numCachedMatrices >= GDL_MAX_MATRICES) {
        g_pGDL->numCachedMatrices = 0;
    }
    QuaternionToSubMatrix((void *)quat, g_pGDL->cachedMatrices[g_pGDL->numCachedMatrices]);
    if ((f32 *)scale != NULL) {
        ScaleMatrix(&g_pGDL->cachedMatrices[g_pGDL->numCachedMatrices][0][0], (f32 *)scale);
    }
    CopyVector((u32 *)g_pGDL->cachedMatrices[g_pGDL->numCachedMatrices][3], (u32 *)pos);
    g_pGDL->worldMatrices[g_pGDL->numWorldMatrices] = &g_pGDL->cachedMatrices[g_pGDL->numCachedMatrices][0][0];
    g_pGDL->numCachedMatrices += 1;
    index = g_pGDL->numWorldMatrices;
    g_pGDL->numWorldMatrices = index + 1;
    return index;
}

/* Looks up a world matrix state by index: WORLD_MATRIX_IDENTITY is the identity matrix,
   WORLD_MATRIX_CAMERA the current render window's camera matrix. */
void *Gfx_GetWorldMatrixState(u32 index) {
    if (index == WORLD_MATRIX_IDENTITY) return (void *)g_identity;
    if (index == WORLD_MATRIX_CAMERA) return GetRenderWindow()->cameraMtx;
    return g_pGDL->worldMatrices[index];
}

typedef struct WireVec { s32 v[4]; } __attribute__((aligned(16))) WireVec;
static inline void Gfx_AddWireLine(WireVec *a, WireVec *b, GXColor *color) {
    g_pGDL->wireLines[g_pGDL->numWireLines].a = *(RenderVec4Words *)a;
    g_pGDL->wireLines[g_pGDL->numWireLines].b = *(RenderVec4Words *)b;
    g_pGDL->wireLines[g_pGDL->numWireLines].color = *color;
    g_pGDL->numWireLines += 1;
}
/* Draws the triangles of one LOD group as wireframe lines, transforming each triangle's
   vertices by the given matrix. In such a group, 0x10 is the triangle count and 0x1C the
   triangle index list. */
void DrawGroupWireframe(void *lodArg, s32 groupIndex, s32 matrix) {
    typedef struct {
        u8 pad0[0x10];
        u32 triCount;
        u8 pad14[8];
        u16 (*tris)[3];
    } WireGroup;
    GeomLOD *lod = (GeomLOD *)lodArg;
    WireVec tri[3];
    WireGroup *group;
    u32 triIndex;
    u32 triCount;
    s32 corner;

    triIndex = 0;
    group = (WireGroup *)((u8 *)lod->groups + (groupIndex << 5));
    triCount = group->triCount;
    while (triIndex < triCount) {
        corner = 0;
        do {
            XformVec((f32 *)matrix, (f32 *)(lod->vertexBuffer + group->tris[triIndex][corner] * 0x30), (f32 *)&tri[corner]);
            corner += 1;
        } while (corner < 3);
        Gfx_AddWireLine(&tri[0], &tri[1], (GXColor *)(lod->vertexBuffer + group->tris[triIndex][0] * 0x30 + 0x1C));
        Gfx_AddWireLine(&tri[1], &tri[2], (GXColor *)(lod->vertexBuffer + group->tris[triIndex][1] * 0x30 + 0x1C));
        Gfx_AddWireLine(&tri[2], &tri[0], (GXColor *)(lod->vertexBuffer + group->tris[triIndex][2] * 0x30 + 0x1C));
        triIndex += 1;
    }
}
/* Copies the current render window's camera position into outPos. */
void Gfx_GetCameraPosition(u32 *outPos) {
    *(RenderVec4Words *)outPos = *(RenderVec4Words *)GetRenderWindow()->camPos;
}

typedef struct S32Pair {
    s32 a;
    s32 b;
} S32Pair;

/* Copies the current render window's forward, up and right vectors (two words at a time). */
void Gfx_GetCameraVector(S32Pair *forward, S32Pair *up, S32Pair *right) {
    S32Pair *w;
    w = (S32Pair *)GetRenderWindow()->camForward;
    forward[0] = w[0];
    forward[1] = w[1];
    w = (S32Pair *)GetRenderWindow()->camUp;
    up[0] = w[0];
    up[1] = w[1];
    w = (S32Pair *)GetRenderWindow()->camRight;
    right[0] = w[0];
    right[1] = w[1];
}

/* Keeps the overlay's per-channel maxima for the render window: when the requested overlay
   changes, the window restarts from this colour; otherwise each channel only rises to the new value. */
void Gfx_ScreenOverlay(GXColor *color, u32 overlay) {
    if (overlay != GetRenderWindow()->overlay) {
        RenderWindow *w = GetRenderWindow();
        w->overlayColor.packed = *(u32 *)color;
        GetRenderWindow()->overlay = overlay;
        return;
    }
    if (color->r > GetRenderWindow()->overlayColor.rgba.r) {
        GetRenderWindow()->overlayColor.rgba.r = color->r;
    }
    if (color->g > GetRenderWindow()->overlayColor.rgba.g) {
        GetRenderWindow()->overlayColor.rgba.g = color->g;
    }
    if (color->b > GetRenderWindow()->overlayColor.rgba.b) {
        GetRenderWindow()->overlayColor.rgba.b = color->b;
    }
    if (color->a > GetRenderWindow()->overlayColor.rgba.a) {
        GetRenderWindow()->overlayColor.rgba.a = color->a;
    }
}

/* Allocates the next skinned group entry; returns NULL when the list is full. */
DLSkinEntry *DisplayList_AddGroup_Skin(void)
{
  u16 count;
  DisplayList *dl = g_pDL;
  u16 *numSkin = &dl->numSkin;
  count = (*numSkin) & 0xFFFF;
  if (count == DL_MAX_SKIN)
  {
    return 0;
  }
  *numSkin = count + 1;
  return (DLSkinEntry *)(((u8 *)dl + count * sizeof(DLSkinEntry)) + DL_OFFSET(skin));
}

static inline void DisplayList_FillEntry(DLEntry *entry, GeomLOD *lod, u8 groupIndex, u16 matrixIndex, u8 blendMode, u8 lodLevel) {
  entry->lod = lod;
  entry->groupIndex = groupIndex;
  entry->matrixIndex = matrixIndex;
  entry->blendMode = blendMode;
  entry->lodLevel = lodLevel;
  entry->window = g_currentWindow;
}
/* Takes the next free entry of a fixed-size display list (the caller checks the count first). */
static inline DLEntry *DisplayList_SpecialSlot(DisplayList *dl)
{
  return &dl->special[dl->numSpecial++];
}
static inline DLEntry *DisplayList_DecalSlot(DisplayList *dl)
{
  return &dl->decal[dl->numDecal++];
}
static inline DLEntry *DisplayList_FlaggedSlot(DisplayList *dl)
{
  return &dl->flagged[dl->numFlagged++];
}
/* Sorts each non-empty group of a LOD into the display list it is drawn from, by its flags. */
void DisplayList_AddGeometry(GeomLOD *lod, u16 matrixIndex, s32 lightSet, u32 lodLevel, u32 useConstColor, GXColor constColor)
{
  GeomGroup *group;
  DLEntry *entry;
  DisplayList *dl;
  u16 flags;
  u8 blendMode;
  u16 i;
  if (lod->groups[0].flags & GEOM_GROUP_SHADOW)
  {
    for (i = 0; i < lod->numGroups; i++)
    {
      if (lod->groups[i].displayListSize != 0)
      {
        dl = g_pDL;
        if (dl->numSpecial == DL_MAX_SPECIAL)
        {
          entry = NULL;
        }
        else
        {
          entry = DisplayList_SpecialSlot(dl);
        }
        if (entry != NULL)
        {
          DisplayList_FillEntry(entry, lod, i, matrixIndex, 0, lodLevel);
        }
      }
    }

    return;
  }

  for (i = 0; i < lod->numGroups; i++)
  {
    group = &lod->groups[i];
    if (lod->groups[i].displayListSize == 0)
    {
      continue;
    }
    flags = group->flags;
    blendMode = group->blendMode;
    if (flags & GEOM_GROUP_DECAL)
    {
      dl = g_pDL;
      if (dl->numDecal == DL_MAX_DECAL)
      {
        entry = NULL;
      }
      else
      {
        entry = DisplayList_DecalSlot(dl);
      }
      if (entry != NULL)
      {
        DisplayList_FillEntry(entry, lod, i, matrixIndex, blendMode, lodLevel);
        entry->lightSet = lightSet;
      }
    }
    else if (flags & GEOM_GROUP_ALPHA_SORT)
    {
      DisplayList_AddAlphaGroup(lod, i, matrixIndex, useConstColor, constColor);
    }
    else if (flags & GEOM_GROUP_ALPHA)
    {
      DisplayList_AddAlphaGroup(lod, i, matrixIndex, useConstColor, constColor);
    }
    else
      if (!(flags & GEOM_GROUP_HIDDEN))
    {
      if ((flags & GEOM_GROUP_LIT) || (flags & GEOM_GROUP_SORTED))
      {
        u16 key = group->texture;
        u16 n;
        DLEntry *e;
        n = g_pDL->numSorted;
        if (n == DL_MAX_SORTED)
        {
          e = NULL;
        }
        else
        {
          e = &g_pDL->sorted[n];
          e->next = g_pDL->sortedChains[key];
          g_pDL->sortedChains[key] = g_pDL->numSorted++;
        }
        if (e != NULL)
        {
          e->lod = lod;
          e->groupIndex = i;
          e->matrixIndex = matrixIndex;
          e->blendMode = blendMode;
          e->lodLevel = lodLevel;
          e->lightSet = lightSet;
          e->window = g_currentWindow;
        }
      }
      else
        if (flags & GEOM_GROUP_FLAGGED)
      {
        dl = g_pDL;
        if (dl->numFlagged == DL_MAX_FLAGGED)
        {
          entry = NULL;
        }
        else
        {
          entry = DisplayList_FlaggedSlot(dl);
        }
        if (entry != NULL)
        {
          DisplayList_FillEntry(entry, lod, i, matrixIndex, blendMode, lodLevel);
        }
      }
      else
      {
        u16 key = group->texture;
        u16 n;
        DLEntry *e;
        n = g_pDL->numOpaque;
        if (n == DL_MAX_OPAQUE)
        {
          e = NULL;
        }
        else
        {
          e = &g_pDL->opaque[n];
          e->next = g_pDL->opaqueChains[key];
          g_pDL->opaqueChains[key] = g_pDL->numOpaque++;
        }
        if (e != NULL)
        {
          DisplayList_FillEntry(e, lod, i, matrixIndex, blendMode, lodLevel);
        }
      }
    }
    if (lod->groups[i].flags & GEOM_GROUP_SORTED)
    {
      /* sorted groups get a second, overlay pass in single-view mode */
      if (g_CurrentViews != 1)
      {
        entry = NULL;
      }
      else
      {
        dl = g_pDL;
        if (dl->numOverlay == DL_MAX_OVERLAY)
        {
          entry = NULL;
        }
        else
        {
          entry = &dl->overlay[dl->numOverlay++];
        }
      }
      if (entry != NULL)
      {
        DisplayList_FillEntry(entry, lod, i, matrixIndex, blendMode, lodLevel);
      }
    }
  }

}
#pragma push
static inline void *DisplayList_GetMatrix(u32 index) {
    if (index == WORLD_MATRIX_IDENTITY) return g_identity;
    if (index == WORLD_MATRIX_CAMERA) return GetRenderWindow()->cameraMtx;
    return g_pGDL->worldMatrices[index];
}
/* Culls the queued geometries and sorts the visible LODs' groups into the display lists, once
 * for a single view or once per active view otherwise. The LOD-only list is not culled.
 * `row` is the display list shifted by i entries, so row->geoms[0] is geometry i. */
void DisplayList_RenderGXList(void) {
    u32 defaultColor;
    u8 lodSingle, lodMulti;
    void *matrix;
    GeomLOD *cull;
    u32 view;
    GameDisplayList *row;
    defaultColor = *(u32 *)&lbl_803C9030;
    if (g_CurrentViews == 1) {
        u32 i;
        for (i=0;i<g_pGDL->numGeoms;i++) {
            matrix=DisplayList_GetMatrix(g_pGDL->geoms[i].matrixIndex);
            row=(GameDisplayList *)((u8 *)g_pGDL+i*sizeof(GdlGeom));
            cull=Gfx_GetCullLODGX(row->geoms[0].geom,matrix,&lodSingle,row->geoms[0].lod);
            if(cull!=0) {
                row=(GameDisplayList *)((u8 *)g_pGDL+i*sizeof(GdlGeom));
                DisplayList_AddGeometry(cull,(u16)row->geoms[0].matrixIndex,row->geoms[0].lightSet,lodSingle,row->geoms[0].useConstColor,row->geoms[0].constColor);
            }
        }
        for(i=0;i<g_pGDL->numLodGeoms;i++) {
            row=(GameDisplayList *)((u8 *)g_pGDL+i*sizeof(GdlLodGeom));
            DisplayList_AddGeometry(row->lodGeoms[0].lod,(u16)row->lodGeoms[0].matrixIndex,-1,1,0,*(GXColor *)&defaultColor);
        }
    } else {
        u32 i, offset;
        for(i=0;i<g_pGDL->numGeoms;i++) {
            matrix=DisplayList_GetMatrix(g_pGDL->geoms[i].matrixIndex);
            for(view=1;view<5;view++) {
                if(g_CurrentViews & (1<<view)) {
                    Gfx_SetRenderWindow(view);
                    offset=i*sizeof(GdlGeom); offset+=(u32)g_pGDL; row=(GameDisplayList *)offset;
                    cull=Gfx_GetCullLODGX(row->geoms[0].geom,matrix,&lodMulti,row->geoms[0].lod);
                    if(cull!=0) {
                        offset=i*sizeof(GdlGeom); offset+=(u32)g_pGDL; row=(GameDisplayList *)offset;
                        DisplayList_AddGeometry(cull,(u16)row->geoms[0].matrixIndex,row->geoms[0].lightSet,lodMulti,row->geoms[0].useConstColor,row->geoms[0].constColor);
                    }
                }
            }
        }
        for(i=0;i<g_pGDL->numLodGeoms;i++) {
            for(view=1;view<5;view++) {
                if(g_CurrentViews & (1<<view)) {
                    Gfx_SetRenderWindow(view);
                    offset=i*sizeof(GdlLodGeom); offset+=(u32)g_pGDL; row=(GameDisplayList *)offset;
                    DisplayList_AddGeometry(row->lodGeoms[0].lod,(u16)row->lodGeoms[0].matrixIndex,-1,1,0,*(GXColor *)&defaultColor);
                }
            }
        }
    }
}
