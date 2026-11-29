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
extern s32 m_cullMode;
void Render_StateCullMode(s32);
void GXSetAlphaCompare(s32, s32, s32, s32, s32);
extern u8 g_identity[];
extern s32 m_curLightState;
s32 Gfx_GetWorldMatrixState(s32);
void Gfx_SetWorldMatrix(s32);
void RenderGroup(void *, u32, u32);
void Render_StateSetScissor(void);
void Render_UpdateLightState(s32);
void Render_UseLighting(u8);
static void SetTriNormVtxDescIdx(void);
static void SetTriVtxDescIdx(void);
void DCFlushRange(void *, u32);
extern u32 m_VtxDescFlag;
enum { GX_VA_POS = 9, GX_VA_CLR0 = 11, GX_VA_TEX0 = 13 };
enum { GX_DIRECT = 1 };
enum { GX_VTXFMT0 = 0 };
enum { GX_POS_XY = 0, GX_CLR_RGBA = 1, GX_TEX_ST = 1 };
enum { GX_F32 = 4, GX_RGBA8 = 5 };
extern u32 g_onebitflag;
void GXBegin(u8, u32, u16);
void GXSetChanAmbColor(u8, s32 *);
void GXSetChanMatColor(u8, s32 *);
void GXLoadPosMtxImm(void *, u32);
void GXSetCurrentMtx(u32);
void GXClearVtxDesc(void);
void GXSetVtxDesc(u8, u8);
void GXSetVtxAttrFmt(u8, u8, u8, u8, u8);
extern u8 *m_texture;
void *memset(void *, s32, u32);
extern u8 g_CurrentViews;
void Gfx_SetRenderWindow(s32);
int Gfx_FrustrumCullSphereTest(void *, float);
void Render_SetTextureHandle(u16);
void MatrixToMtxTranspose(f32 *, f32 *);
extern s32 g_debugTriCount;
f32 PSVECDotProduct(void *, void *);
extern u32 m_curTexture;
extern void *m_vertexBuffer;
void GXSetChanCtrl(s32, s32, s32, s32, s32, s32, s32);
void GXSetArray(s32, void *, s32);
void Render_StateBlendMode(u32 mode);
void Render_StateAlphaBlendEnable(s32 enable);
void Render_StateZWriteEnable(s32 enable);
void SetTriFlatVtxDesc(void);

/* GX channel colours for unlit geometry. */
#pragma push
#pragma explicit_zero_data on
static s32 white = -1;
static s32 black = 0;
#pragma pop

/* .sbss is laid out in reverse declaration order. */
static s32 m_pointLightMask; /* GX_LIGHT* bits of the point lights loaded for this geometry */
static u8 m_totalLights;
static s32 m_triCount;
s32 m_curEnvmapState;

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off

#pragma use_lmw_stmw on

#pragma opt_loop_invariants off
/* Renders the opaque, sorted and decal display lists once for each active split-screen view. */
void Render_GeometryListSplitScreen(void) {
    u8 view;
    for (view = 1; view < 5; view++) {
        if (g_CurrentViews & (1 << view)) {
            u32 i;
            Gfx_SetRenderWindow(view);
            Render_StateSetScissor();
            for (i = 0; i < g_pDL->numOpaque; i++) {
                u32 group, matrix;
                group = (u32)g_pDL->opaque[i].lod;
                matrix = Gfx_GetWorldMatrixState(g_pDL->opaque[i].matrixIndex);
                if (g_pDL->opaque[i].window == view) {
                    if (matrix == (u32)g_identity) Gfx_SetWorldMatrix(0);
                    else Gfx_SetWorldMatrix(matrix);
                    RenderGroup((void *)group, g_pDL->opaque[i].groupIndex, matrix);
                }
            }
            for (i = 0; i < g_pDL->numSorted; i++) {
                u32 group, matrix;
                group = (u32)g_pDL->sorted[i].lod;
                matrix = Gfx_GetWorldMatrixState(g_pDL->sorted[i].matrixIndex);
                m_curLightState = g_pDL->sorted[i].lightSet;
                if (g_pDL->sorted[i].window == view) {
                    if (matrix == (u32)g_identity) Gfx_SetWorldMatrix(0);
                    else Gfx_SetWorldMatrix(matrix);
                    RenderGroup((void *)group, g_pDL->sorted[i].groupIndex, matrix);
                }
            }
            for (i = 0; i < g_pDL->numDecal; i++) {
                u32 group, matrix;
                group = (u32)g_pDL->decal[i].lod;
                matrix = Gfx_GetWorldMatrixState(g_pDL->decal[i].matrixIndex);
                if (g_pDL->decal[i].window == view) {
                    if (matrix == (u32)g_identity) Gfx_SetWorldMatrix(0);
                    else Gfx_SetWorldMatrix(matrix);
                    RenderGroup((void *)group, g_pDL->decal[i].groupIndex, matrix);
                }
            }
        }
    }
}
#pragma opt_loop_invariants reset
void Gfx_EnableState(s32);
void Gfx_DisableState(s32);
void Gfx_SetBaseColor(void *);
void Render_Geometry(s32, s32);
void Gfx_DrawGeometryLOD_Immediate(void *, u32);
/* Draws the queued geometries (GameDisplayList.geoms, with optional constant colour), then the queued
   LODs (lodGeoms) immediately. `entry` is the GDL shifted by the entry offset, so entry->geoms[0] is entry i. */
void Render_GeometryList(void) {
    u32 offset;
    u32 i;

    offset = 0;
    for (i = 0; i < GDL()->numGeoms; i++) {
        GameDisplayList *entry = (GameDisplayList *)(g_pGDL + offset);
        s32 geom = (s32)entry->geoms[0].geom;
        s32 mtx = Gfx_GetWorldMatrixState(entry->geoms[0].matrixIndex);
        if (((GameDisplayList *)(g_pGDL + offset))->geoms[0].useConstColor != 0) {
            u32 color;
            Gfx_EnableState(RENDER_STATE_CONST_COLOR);
            color = *(u32 *)&((GameDisplayList *)(g_pGDL + offset))->geoms[0].constColor;
            Gfx_SetBaseColor(&color);
        }
        entry = (GameDisplayList *)(g_pGDL + offset);
        m_curLightState = entry->geoms[0].lightSet;
        m_curEnvmapState = entry->geoms[0].envmap;
        Render_Geometry(geom, mtx);
        if (((GameDisplayList *)(g_pGDL + offset))->geoms[0].useConstColor != 0) {
            Gfx_DisableState(RENDER_STATE_CONST_COLOR);
        }
        offset += sizeof(GdlGeom);
    }

    i = 0;
    for (offset = 0; i < GDL()->numLodGeoms; i++) {
        GameDisplayList *entry = (GameDisplayList *)(g_pGDL + offset);
        void *lod = entry->lodGeoms[0].lod;
        u32 mtx = Gfx_GetWorldMatrixState(entry->lodGeoms[0].matrixIndex);
        Gfx_DrawGeometryLOD_Immediate(lod, mtx);
        offset += sizeof(GdlLodGeom);
    }
}

#pragma push
#pragma opt_common_subs off
/* Frustum-culls a geometry node's bounding box and, if visible, picks a level of detail by distance to the camera and draws it. */
void Render_Geometry(long geometryAddr, long xformAddr)
{
    extern void XformVecOrientation(f32 *, f32 *, f32 *);
    extern float _fabs(float);
    extern void PSVECAdd(void *, void *, void *);
    extern void PSVECScale(void *, void *, float);
    extern void PSVECSubtract(void *, void *, void *);
    extern float PSVECDotProduct(void *, void *);
    f32 boxMin[4] __attribute__((aligned(16)));
    f32 boxMax[4] __attribute__((aligned(16)));
    f32 center[4] __attribute__((aligned(16)));
    f32 scaleVec[4] __attribute__((aligned(16)));
    f32 extent[4] __attribute__((aligned(16)));
    f32 radius;
    u16 lodCount;
    u16 lodIndex;
    LodGeometry *geom = (LodGeometry *)geometryAddr;
    u8 *geomMin = (u8 *)geom + 0x10;
    u8 *geomMax = (u8 *)geom + 0x20;

    if (geom->hidden != 0) {
        return;
    }
    PSVECAdd((u8 *)xformAddr + 0x30, geomMin, boxMin);
    PSVECAdd((u8 *)xformAddr + 0x30, geomMax, boxMax);
    PSVECAdd(boxMin, boxMax, center);
    PSVECScale(center, center, 0.5f);
    scaleVec[0] = geom->boundScale;
    scaleVec[1] = scaleVec[0];
    scaleVec[2] = scaleVec[0];
    scaleVec[3] = 0.0f;
    XformVecOrientation((f32 *)xformAddr, scaleVec, extent);
    radius = _fabs(extent[0]);
    extent[1] = _fabs(extent[1]);
    extent[2] = _fabs(extent[2]);
    if (extent[1] > radius) {
        radius = extent[1];
    }
    if (extent[2] > radius) {
        radius = extent[2];
    }
    switch (Gfx_FrustrumCullSphereTest(center, radius)) {
    case 1:
        Gfx_EnableState(0x20000);
        break;
    case 2:
        Gfx_DisableState(0x20000);
        break;
    default:
        return;
    }
    PSVECSubtract(center, GetRenderWindow()->camPos, boxMin);
    radius = PSVECDotProduct(boxMin, GetRenderWindow()->camForward);
    radius = radius * GetRenderWindow()->fovSin;
    lodCount = geom->lodCount;
    for (lodIndex = 0; lodIndex < lodCount; lodIndex++) {
        if (radius < geom->lodDistances[lodIndex]) {
            break;
        }
    }
    if (lodCount == 1 && 0.0f == geom->lodDistances[0]) {
        lodIndex = 0;
    }
    if (lodIndex < lodCount) {
        Gfx_DrawGeometryLOD_Immediate(geom->lods + lodIndex * 0x18, xformAddr);
    }
    Gfx_EnableState(0x20000);
}
#pragma pop
extern s32 m_fillMode;
/* Draws every render group of a geometry LOD immediately with the given world
   matrix, temporarily OR-ing the current fill mode into each group's flags. */
void Gfx_DrawGeometryLOD_Immediate(void *lod, u32 matrix) {
    s32 i;

    if (lod != NULL) {
        if (matrix == (u32)g_identity) {
            Gfx_SetWorldMatrix(0);
        } else {
            Gfx_SetWorldMatrix(matrix);
        }
        for (i = 0; (u16)i < ((GeomLOD *)lod)->numGroups; i++) {
            ((GeomLOD *)lod)->groups[(u16)i].flags |= m_fillMode;
            RenderGroup(lod, (u16)i, matrix);
            ((GeomLOD *)lod)->groups[(u16)i].flags &= ~m_fillMode;
        }
    }
}

void DisplayList_AddAlphaGroup(void *, u32, u32, u8, s32 *);
void DrawGroupWireframe(void *, u32, u32);
/* EnvMap flags. */
#define ENVMAP_OPAQUE   1  /* env-mapped group on its own: no blending, the envmap's second texture */
#define ENVMAP_ADDITIVE 2  /* blended over an opaque group: blend mode 2 instead of 5 */
void EnvMap(void *, s32, s32, s32);
void Render_DrawOpaqueGroup();
#pragma push
#pragma opt_propagation off
/* Draws one group (display-list batch) of a model, dispatching on its flags: skipped, alpha group,
   env-mapped, wireframe, or opaque (plus a second env-map pass in single-view mode). */
void RenderGroup(void *model, u32 groupIndex, u32 matrix) {
    s32 spC;
    s32 sp8;
    u16 flags;
    GeomGroup *e;

    u32 offset = groupIndex << 5;
    e = (GeomGroup *)((u8 *)((GeomLOD *)model)->groups + offset);
    flags = e->flags;
    if (!(flags & GEOM_GROUP_SHADOW)) {
        if (flags & GEOM_GROUP_ALPHA_SORT) {
            spC = g_state.constColor.packed;
            DisplayList_AddAlphaGroup(model, groupIndex, 0, (g_state.flags >> 4) & 1, &spC);
        } else if (flags & GEOM_GROUP_ALPHA) {
            sp8 = g_state.constColor.packed;
            DisplayList_AddAlphaGroup(model, groupIndex, 0, (g_state.flags >> 4) & 1, &sp8);
        } else if (flags & GEOM_GROUP_DECAL) {
            EnvMap(model, groupIndex, matrix, ENVMAP_OPAQUE);
        } else if (flags & GEOM_GROUP_FLAGGED) {
            DrawGroupWireframe(model, groupIndex, matrix);
        } else {
            u32 index = groupIndex;
            Render_DrawOpaqueGroup(model, groupIndex, matrix);
            e = (GeomGroup *)((u8 *)((GeomLOD *)model)->groups + offset);
            if ((e->flags & GEOM_GROUP_SORTED) && g_CurrentViews == 1) {
                EnvMap(model, index, matrix, ENVMAP_ADDITIVE);
            }
        }
    }
}
#pragma pop
void GXLoadTexMtxImm(f32 (*)[4], u32, s32);
void GXSetTexCoordGen2(s32, s32, s32, s32, s32, s32);
static void Render_SetConstColor(s32 *);
static void SetTriEnvVtxDescIdx(void);
static void SetVertexBuffer(s32, u16, u16);
void GXCallDisplayList(void *, u32);
extern u32 g_IsAnim;
/* Draws one display-list batch of a model with a sphere-mapped environment texture; flags: ENVMAP_OPAQUE or ENVMAP_ADDITIVE. */
void EnvMap(void *modelArg, s32 entryIndex, s32 unused, s32 flags) {
    u32 opaquePass;
    GeomGroup *entry;
    void *dl;
    GeomLOD *model = (GeomLOD *)modelArg;
    u8 color[4];
    f32 mtx[3][4];
    s32 blendMode;

    opaquePass = flags & ENVMAP_OPAQUE;
    entry = (GeomGroup *)((u8 *)model->groups + (entryIndex << 5));
    dl = entry->displayList;
    color[0] = entry->envColor[0];
    color[1] = entry->envColor[1];
    color[2] = entry->envColor[2];
    color[3] = entry->envColor[3];
    if (opaquePass == 0) {
        /* stepped as u16s from envmaps[0] (6 per GdlEnvmap) */
        Render_SetTextureHandle(((u16 *)(g_pGDL + GDL_OFFSET(envmaps[0].texture)))[m_curEnvmapState * 6]);
        blendMode = 5;
        if (flags & ENVMAP_ADDITIVE) {
            blendMode = 2;
        }
        Render_StateAlphaBlendEnable(1);
        Render_StateBlendMode(blendMode);
        MatrixToMtxTranspose((f32 *)mtx, &GetRenderWindow()->modelViewMtx[0][0]);
        color[0] = entry->envColor[0] >> 2;
        color[1] = entry->envColor[1] >> 2;
        color[2] = entry->envColor[2] >> 2;
    } else {
        Render_SetTextureHandle(((u16 *)(g_pGDL + GDL_OFFSET(envmaps[0].texture)))[m_curEnvmapState * 6 + 1]);
        MatrixToMtxTranspose((f32 *)mtx, &GetRenderWindow()->modelViewMtx[0][0]);
    }
    mtx[0][0] *= 0.5f;
    mtx[0][1] *= 0.5f;
    mtx[0][2] *= 0.5f;
    mtx[0][3] = 0.5f;
    mtx[1][0] *= 0.5f;
    mtx[1][1] *= 0.5f;
    mtx[1][2] *= 0.5f;
    mtx[1][3] = 0.5f;
    GXLoadTexMtxImm(mtx, 0x1E, 1);
    GXSetTexCoordGen2(0, 1, 1, 0x1E, 0, 0x7D);
    Render_SetConstColor((s32 *)color);
    SetTriEnvVtxDescIdx();
    if (g_IsAnim != 0) {
        GXSetVtxDesc(0, 1);
        m_VtxDescFlag = 0;
    }
    SetVertexBuffer(model->vertexBuffer, entry->flags, model->vertexStride);
    DCFlushRange(dl, entry->displayListSize);
    GXCallDisplayList(dl, entry->displayListSize);
    Render_SetConstColor(NULL);
    GXSetTexCoordGen2(0, 1, 4, 0x3C, 0, 0x7D);
    if (opaquePass == 0) {
        Render_StateAlphaBlendEnable(0);
    }
}

/* Draws one opaque group of a model: binds its texture, sets up vertex descriptors,
   lighting and texture scrolling, then submits its display list. */
void Render_DrawOpaqueGroup(GeomLOD *model, s32 groupIdx) {
    GeomGroup *group;
    s32 vertexBuffer;
    void *displayList;
    f32 litTexMtx[3][4];
    f32 texMtx[3][4];
    GeomTexAnim *texAnim;

    vertexBuffer = model->vertexBuffer;
    group = (GeomGroup *) ((u8 *) model->groups + (groupIdx << 5));
    displayList = group->displayList;
    if (group->texture == 0) {
        Render_SetTextureHandle(group->altTexture);
    } else {
        Render_SetTextureHandle(group->texture);
    }
    g_debugTriCount += group->displayListSize;
    if ((g_state.flags & RENDER_STATE_CONST_COLOR) || (g_state.flags & RENDER_STATE_FLAG_40000)) {
        g_state.constColor.rgba.a = 0xFF;
        Render_SetConstColor((s32 *) &g_state.constColor);
        SetTriVtxDescIdx();
        SetVertexBuffer(vertexBuffer, group->flags, model->vertexStride);
        DCFlushRange(displayList, group->displayListSize);
        GXCallDisplayList(displayList, group->displayListSize);
        Render_SetConstColor(NULL);
        return;
    }
    if (group->flags & GEOM_GROUP_LIT) {
        Render_UpdateLightState(m_curLightState);
        Render_UseLighting(1);
        if (group->texAnim != NULL) {
            litTexMtx[0][0] = 1.0f;
            litTexMtx[0][1] = 0.0f;
            litTexMtx[0][2] = 0.0f;
            litTexMtx[0][3] = group->texAnim->scrollU;
            litTexMtx[1][0] = 0.0f;
            litTexMtx[1][1] = 1.0f;
            litTexMtx[1][2] = 0.0f;
            litTexMtx[1][3] = group->texAnim->scrollV;
            GXLoadTexMtxImm(litTexMtx, 0x1E, 1);
            GXSetTexCoordGen2(0, 1, 4, 0x1E, 0, 0x7D);
        }
        SetTriNormVtxDescIdx();
        if (g_IsAnim != 0) {
            GXSetVtxDesc(0, 1);
            m_VtxDescFlag = 0;
        }
        SetVertexBuffer(vertexBuffer, group->flags, model->vertexStride);
        DCFlushRange(displayList, group->displayListSize);
        GXCallDisplayList(displayList, group->displayListSize);
        if (group->texAnim != NULL) {
            GXSetTexCoordGen2(0, 1, 4, 0x3C, 0, 0x7D);
        }
        Render_UseLighting(0);
        return;
    }
    texAnim = group->texAnim;
    if (texAnim != NULL) {
        texMtx[0][0] = 1.0f;
        texMtx[0][1] = 0.0f;
        texMtx[0][2] = 0.0f;
        texMtx[0][3] = texAnim->scrollU;
        texMtx[1][0] = 0.0f;
        texMtx[1][1] = 1.0f;
        texMtx[1][2] = 0.0f;
        texMtx[1][3] = texAnim->scrollV;
        GXLoadTexMtxImm(texMtx, 0x1E, 1);
        GXSetTexCoordGen2(0, 1, 4, 0x1E, 0, 0x7D);
        if (texAnim->flags & GEOM_TEXANIM_COLOR) {
            Render_SetConstColor((s32 *) &texAnim->color);
        }
        SetTriVtxDescIdx();
        SetVertexBuffer(vertexBuffer, group->flags, model->vertexStride);
        DCFlushRange(displayList, group->displayListSize);
        GXCallDisplayList(displayList, group->displayListSize);
        if (texAnim->flags & GEOM_TEXANIM_COLOR) {
            Render_SetConstColor(NULL);
        }
        GXSetTexCoordGen2(0, 1, 4, 0x3C, 0, 0x7D);
        return;
    }
    SetTriVtxDescIdx();
    SetVertexBuffer(vertexBuffer, group->flags, model->vertexStride);
    DCFlushRange(displayList, group->displayListSize);
    GXCallDisplayList(displayList, group->displayListSize);
}
static void SetTriVtxDescIdxAlpha(void);
/* A TEXTURE_FORMAT_CUTOUT texture drawn with BLEND_MODE_CUTOUT is an alpha-tested cut-out:
   it is drawn with alpha compare and z writes in the pass where g_onebitflag is set, and
   skipped in the other pass. */
#pragma push
/* Draws one queued alpha group (GameDisplayList.alphaGroups) if it belongs to the current window. */
void Render_DrawAlphaGroup(u16 groupIndex) {
    GeomTexAnim *texAnim;
    void *displayList;
    f32 mtx[12];
    f32 tm[12];
    GeomLOD *lod2;
    GeomLOD *lod;
    GeomGroup *group;
    u32 vertexBuffer;
    GdlAlphaGroup *alpha;
    u8 *ent;
    u32 off;
    u8 *gdl;
    u32 flag;
    u8 *tex;

    off = groupIndex * sizeof(GdlAlphaGroup);
    gdl = g_pGDL;
    /* Addressed from gdl + 0x70000 with negative offsets, as the original code does. */
    ent = (u8 *)&((GdlAlphaGroup *)(gdl + 0x70000))[groupIndex];
    if ((u32)ent[GDL_OFFSET(alphaGroups[0].window) - 0x70000] == g_currentWindow) {
        alpha = &((GameDisplayList *)gdl)->alphaGroups[groupIndex];
        lod = alpha->lod;
        vertexBuffer = lod->vertexBuffer;
        group = (GeomGroup *)((u8 *)lod->groups + (*(u32 *)(ent + (GDL_OFFSET(alphaGroups[0].groupIndex) - 0x70000)) << 5));
        if (group->texture == 0) {
            Render_SetTextureHandle(group->altTexture);
        } else {
            Render_SetTextureHandle(group->texture);
        }
        flag = g_onebitflag;
        if (flag == 0) {
            if (Render_TextureFormat(m_texture, m_curTexture) == TEXTURE_FORMAT_CUTOUT && group->blendMode == BLEND_MODE_CUTOUT) {
                Gfx_SetWorldMatrix(0);
                return;
            }
        }
        if (flag != 0) {
            if (Render_TextureFormat(m_texture, m_curTexture) != TEXTURE_FORMAT_CUTOUT || group->blendMode != BLEND_MODE_CUTOUT) {
                Gfx_SetWorldMatrix(0);
                return;
            }
        } else {
            if (Render_TextureFormat(m_texture, m_curTexture) == TEXTURE_FORMAT_CUTOUT && group->blendMode == BLEND_MODE_CUTOUT) {
                Gfx_SetWorldMatrix(0);
                return;
            }
        }
        tex = m_texture;
        tex += m_curTexture << 6;
        if (((Texture *)tex)->format == TEXTURE_FORMAT_CUTOUT && group->blendMode == BLEND_MODE_CUTOUT) {
            GXSetAlphaCompare(6, 0x80, 0, 6, 0);
            GXSetZCompLoc(0);
            Render_StateZWriteEnable(1);
        }
        Render_StateBlendMode(group->blendMode);
        MatrixToMtxTranspose(mtx, (f32 *)alpha->modelViewMtx);
        GXLoadPosMtxImm(mtx, 0);
        GXSetCurrentMtx(0);
        g_state.worldIsIdentity = 0;
        texAnim = group->texAnim;
        displayList = group->displayList;
        if (texAnim != NULL) {
            tm[0] = 1.0f;
            tm[1] = 0.0f;
            tm[2] = 0.0f;
            tm[3] = texAnim->scrollU;
            tm[4] = 0.0f;
            tm[5] = 1.0f;
            tm[6] = 0.0f;
            tm[7] = texAnim->scrollV;
            GXLoadTexMtxImm((f32 (*)[4])tm, 0x1E, 1);
            GXSetTexCoordGen2(0, 1, 4, 0x1E, 0, 0x7D);
            if (texAnim->flags & GEOM_TEXANIM_COLOR) {
                Render_SetConstColor((s32 *)&texAnim->color);
            } else if (alpha->useConstColor != 0) {
                Render_SetConstColor((s32 *)&alpha->constColor);
            }
            lod2 = alpha->lod;
            SetVertexBuffer(vertexBuffer, lod2->groups->flags, lod2->vertexStride);
            SetTriVtxDescIdxAlpha();
            DCFlushRange(displayList, group->displayListSize);
            GXCallDisplayList(displayList, group->displayListSize);
            if ((texAnim->flags & GEOM_TEXANIM_COLOR) || alpha->useConstColor != 0) {
                Render_SetConstColor(NULL);
            }
            GXSetTexCoordGen2(0, 1, 4, 0x3C, 0, 0x7D);
        } else if (alpha->useConstColor != 0) {
            Render_SetConstColor((s32 *)&alpha->constColor);
            lod2 = alpha->lod;
            SetVertexBuffer(vertexBuffer, lod2->groups->flags, lod2->vertexStride);
            SetTriVtxDescIdxAlpha();
            DCFlushRange(displayList, group->displayListSize);
            GXCallDisplayList(displayList, group->displayListSize);
            Render_SetConstColor(NULL);
        } else {
            lod2 = alpha->lod;
            SetVertexBuffer(vertexBuffer, lod2->groups->flags, lod2->vertexStride);
            SetTriVtxDescIdxAlpha();
            DCFlushRange(displayList, group->displayListSize);
            GXCallDisplayList(displayList, group->displayListSize);
        }
        tex = m_texture;
        tex += m_curTexture << 6;
        if (((Texture *)tex)->format == TEXTURE_FORMAT_CUTOUT && group->blendMode == BLEND_MODE_CUTOUT) {
            GXSetAlphaCompare(7, 0, 1, 7, 0);
            GXSetZCompLoc(1);
            Render_StateZWriteEnable(0);
        }
        Gfx_SetWorldMatrix(0);
    }
}
/* Sets up colour channel 4 (COLOR0A0): lit by vertex colours and the active light mask when
   enabled, otherwise unlit with the register colour. */
void Render_UseLighting(u8 enable) {
    if (enable != 0) {
        GXSetChanCtrl(4, 1, 0, 0, m_pointLightMask | 1, 2, 2);
        return;
    }
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
}

void InverseXformVecOrientation(void *, f32 *);
void GXInitLightPos(void *, f32, f32, f32);
void GXInitLightColor(void *, u8 *);
void GXLoadLightObjImm(void *, s32);
void GXInitLightDistAttn(void *, f32, f32, s32);
void GXInitLightAttnK(void *, f32, f32, f32);
/* Loads a light set into the GX hardware: one directional light (slot 1, relative to the render window), the ambient colour, and up to five point lights. */
void Render_UpdateLightState(s32 lightSetIndex) {
    u8 dirLight[0x40];
    u8 pointLight[0x40];
    f32 dirLocal[4];
    u8 ambient[4], ambientCopy[4], dirColorCopy[4], dirColor[4], pointColorCopy[4], pointColor[4];
    f32 *pointPos;
    u8 i;
    GdlLightSet *lightSet;
    if ((u32)lightSetIndex == -1) lightSetIndex = 0;
    lightSet = &GDL()->lightSets[lightSetIndex];
    dirColor[0] = lightSet->dirLightColor.rgba.r; dirColor[1] = lightSet->dirLightColor.rgba.g; dirColor[2] = lightSet->dirLightColor.rgba.b; dirColor[3] = 0xff;
    memset(dirLight, 0, 0x40);
    ((void (*)(void *, void *, f32 *))InverseXformVecOrientation)(GetRenderWindow()->worldMtx, lightSet->dirLightDir.w, dirLocal);
    GXInitLightPos(dirLight, -1.0e4f * dirLocal[0], 1.0e4f * dirLocal[1], -1.0e4f * dirLocal[2]);
    *(u32 *)dirColorCopy = *(u32 *)dirColor;
    GXInitLightColor(dirLight, dirColorCopy);
    GXLoadLightObjImm(dirLight, 1);
    ambient[0] = lightSet->ambientColor.rgba.r; ambient[1] = lightSet->ambientColor.rgba.g; ambient[2] = lightSet->ambientColor.rgba.b; ambient[3] = 0xff;
    *(u32 *)ambientCopy = *(u32 *)ambient;
    GXSetChanAmbColor(4, (s32 *)ambientCopy);
    m_pointLightMask = 0;
    m_totalLights = 0;
    for (i = 0; i < lightSet->numPointLights; i++) {
        if (m_totalLights <= 4) {
            m_totalLights++;
            pointColor[0] = lightSet->pointColors[i].rgba.r;
            pointColor[1] = lightSet->pointColors[i].rgba.g;
            pointColor[2] = lightSet->pointColors[i].rgba.b;
            pointColor[3] = 0xff;
            memset(pointLight, 0, 0x40);
            pointPos = lightSet->pointLights[i];
            GXInitLightPos(pointLight, pointPos[0], pointPos[1], pointPos[2]);
            *(u32 *)pointColorCopy = *(u32 *)pointColor;
            GXInitLightColor(pointLight, pointColorCopy);
            GXInitLightDistAttn(pointLight, pointPos[3], 0.99999f, 1);
            GXInitLightAttnK(pointLight, 0.0f, 0.0f, 0.01f);
            GXLoadLightObjImm(pointLight, 1 << m_totalLights);
            m_pointLightMask |= 1 << m_totalLights;
        }
    }
}

void GXDrawSphere(u32 numMajor, u32 numMinor);
#pragma push
#pragma opt_loop_invariants off
#pragma opt_common_subs off
/* Draws all debug/collision spheres queued in the display list. */
void Render_DrawSpheres(void) {
    typedef struct { f32 m[4][4]; } __attribute__((aligned(16))) Mtx44S;
    u32 i;
    s32 oldCull;
    Mtx44S worldMtx;
    f32 radius;
    GameDisplayList *gdl;

    oldCull = m_cullMode;
    Render_SetTextureHandle(0xFFFF);
    Render_StateCullMode(2);
    worldMtx = *(Mtx44S *)g_identity;
    for (i = 0; i < (gdl = GDL())->numDebugSpheres; i++) {
        worldMtx.m[3][0] = gdl->debugSpheres[i].x;
        worldMtx.m[3][1] = GDL()->debugSpheres[i].y;
        worldMtx.m[3][2] = GDL()->debugSpheres[i].z;
        radius = GDL()->debugSpheres[i].radius;
        worldMtx.m[2][2] = radius;
        worldMtx.m[1][1] = radius;
        worldMtx.m[0][0] = radius;
        Gfx_SetWorldMatrix((s32)worldMtx.m);
        GXDrawSphere(8, 16);
    }
    Render_StateCullMode(oldCull);
}
#pragma pop
/* Draws every bounding box in the GDL as a 6-quad cube (12 tris counted), culling disabled. */
void Render_DrawBoundingBoxes(void) {
    RenderVec4 corners[8] __attribute__((aligned(16)));
    u32 boxIdx;
    s32 savedCull;
    GameDisplayList *gdl;

    savedCull = m_cullMode;
    Render_StateCullMode(0);
    for (boxIdx = 0; boxIdx < GDL()->numDebugBoxes; boxIdx++) {
        corners[0] = corners[1] = corners[2] = corners[3] = GDL()->debugBoxes[boxIdx].min;
        corners[1].x = GDL()->debugBoxes[boxIdx].max.x;
        corners[2].x = GDL()->debugBoxes[boxIdx].max.x;
        corners[2].z = GDL()->debugBoxes[boxIdx].max.z;
        corners[3].z = GDL()->debugBoxes[boxIdx].max.z;
        corners[4] = corners[5] = corners[6] = corners[7] = GDL()->debugBoxes[boxIdx].max;
        corners[5].x = GDL()->debugBoxes[boxIdx].min.x;
        corners[6].x = GDL()->debugBoxes[boxIdx].min.x;
        corners[6].z = GDL()->debugBoxes[boxIdx].min.z;
        corners[7].z = GDL()->debugBoxes[boxIdx].min.z;
        SetTriFlatVtxDesc();
        GXBegin(0x80, 0, 0x18);
#define BBP(i) \
        *(volatile f32 *)0xCC008000 = corners[i].x; *(volatile f32 *)0xCC008000 = corners[i].y; *(volatile f32 *)0xCC008000 = corners[i].z;
#define BBC() \
        { const u8 b3 = gdl->debugBoxes[boxIdx].color.a; const u8 b2 = gdl->debugBoxes[boxIdx].color.b; const u8 b1 = gdl->debugBoxes[boxIdx].color.g; const u8 b0 = gdl->debugBoxes[boxIdx].color.r; \
        *(volatile u8 *)0xCC008000 = b0; *(volatile u8 *)0xCC008000 = b1; *(volatile u8 *)0xCC008000 = b2; *(volatile u8 *)0xCC008000 = b3; }
#define BBV(i) BBP(i) BBC()
        BBP(0)
        gdl = GDL();
        BBC()
        BBV(1) BBV(2) BBV(3)
        BBV(4) BBV(5) BBV(6) BBV(7)
        BBV(0) BBV(6) BBV(7) BBV(1)
        BBV(3) BBV(5) BBV(4) BBV(2)
        BBV(0) BBV(6) BBV(5) BBV(3)
        BBV(2) BBV(4) BBV(7) BBV(1)
#undef BBV
#undef BBP
#undef BBC
    }
    Render_StateCullMode(savedCull);
    m_triCount += 0xC;
}

// Points the GX vertex arrays (position, normal, colour, texcoord) at the vertex buffer
// header block vb, and flushes it to memory. Does nothing if vb is already current.
static void SetVertexBuffer(s32 vbArg, u16 unused1, u16 unused2) {
    u8 *base;
    u32 *vb = (u32 *)vbArg;
    if (vb != m_vertexBuffer) {
        base = (u8 *)(vb + 4);
        m_vertexBuffer = vb;
        GXSetArray(9, base, 0xC);
        GXSetArray(0xD, base + vb[0], 8);
        if (vb[1] != 0) {
            GXSetArray(0xB, base + vb[1], 4);
        }
        if (vb[2] != 0) {
            GXSetArray(0xA, base + vb[2], 0xC);
        }
        DCFlushRange(vb, vb[3]);
    }
}

/* Selects the indexed (GX_INDEX16) position/color/texcoord vertex layout, once, caching it in m_VtxDescFlag. */
static void SetTriVtxDescIdx(void) {
    if (m_VtxDescFlag == 0x100) {
        return;
    }
    m_VtxDescFlag = 0x100;
    GXClearVtxDesc();
    GXSetVtxDesc(9 /* GX_VA_POS */, 3 /* GX_INDEX16 */);
    GXSetVtxDesc(11 /* GX_VA_CLR0 */, 3 /* GX_INDEX16 */);
    GXSetVtxDesc(13 /* GX_VA_TEX0 */, 3 /* GX_INDEX16 */);
    GXSetVtxAttrFmt(0, 9, 1, 4, 0);
    GXSetVtxAttrFmt(0, 11, 0, 1, 0);
    GXSetVtxAttrFmt(0, 13, 1, 4, 0);
}

/* Selects the vertex layout for indexed triangles (16-bit indexed position, color, texcoord; RGBA8 color), only if not already active. */
static void SetTriVtxDescIdxAlpha(void) {
    if (m_VtxDescFlag == 0x400) {
        return;
    }
    m_VtxDescFlag = 0x400;
    GXClearVtxDesc();
    GXSetVtxDesc(9 /* GX_VA_POS */, 3 /* GX_INDEX16 */);
    GXSetVtxDesc(11 /* GX_VA_CLR0 */, 3);
    GXSetVtxDesc(13 /* GX_VA_TEX0 */, 3);
    GXSetVtxAttrFmt(0, 9, 1 /* GX_POS_XYZ */, 4 /* GX_F32 */, 0);
    GXSetVtxAttrFmt(0, 11, 1 /* GX_CLR_RGBA */, 5 /* GX_RGBA8 */, 0);
    GXSetVtxAttrFmt(0, 13, 1 /* GX_TEX_ST */, 4 /* GX_F32 */, 0);
}

/* Selects the indexed position/normal/texcoord vertex layout, once, caching it in m_VtxDescFlag. */
static void SetTriNormVtxDescIdx(void) {
    if (m_VtxDescFlag != 0x200) {
        m_VtxDescFlag = 0x200;
        GXClearVtxDesc();
        GXSetVtxDesc(9 /* GX_VA_POS */, 3 /* GX_INDEX16 */);
        GXSetVtxDesc(10 /* GX_VA_NRM */, 3 /* GX_INDEX16 */);
        GXSetVtxDesc(13 /* GX_VA_TEX0 */, 3 /* GX_INDEX16 */);
        GXSetVtxAttrFmt(0, 9, 1, 4, 0);
        GXSetVtxAttrFmt(0, 10, 0, 4, 0);
        GXSetVtxAttrFmt(0, 13, 1, 4, 0);
    }
}

/* Selects the vertex layout for indexed environment-mapped triangles (16-bit indexed position, normal, color), only if not already active. */
static void SetTriEnvVtxDescIdx(void) {
    if (m_VtxDescFlag != 0x800) {
        m_VtxDescFlag = 0x800;
        GXClearVtxDesc();
        GXSetVtxDesc(9 /* GX_VA_POS */, 3 /* GX_INDEX16 */);
        GXSetVtxDesc(10 /* GX_VA_NRM */, 3);
        GXSetVtxDesc(11 /* GX_VA_CLR0 */, 3);
        GXSetVtxAttrFmt(0, 9, 1 /* GX_POS_XYZ */, 4 /* GX_F32 */, 0);
        GXSetVtxAttrFmt(0, 10, 0 /* GX_NRM_XYZ */, 4 /* GX_F32 */, 0);
        GXSetVtxAttrFmt(0, 11, 1 /* GX_CLR_RGBA */, 5 /* GX_RGBA8 */, 0);
    }
}

/* Selects the direct position/color/texcoord vertex layout, once, caching it in m_VtxDescFlag. */
void SetTriVtxDesc(void) {
    if (m_VtxDescFlag != 8) {
        m_VtxDescFlag = 8;
        GXClearVtxDesc();
        GXSetVtxDesc(9 /* GX_VA_POS */, 1 /* GX_DIRECT */);
        GXSetVtxDesc(11 /* GX_VA_CLR0 */, 1 /* GX_DIRECT */);
        GXSetVtxDesc(13 /* GX_VA_TEX0 */, 1 /* GX_DIRECT */);
        GXSetVtxAttrFmt(0, 9, 1, 4, 0);
        GXSetVtxAttrFmt(0, 11, 1, 5, 0);
        GXSetVtxAttrFmt(0, 13, 1, 4, 0);
    }
}

/* Sets the GX colour channel 4 for constant-colour rendering: with a colour given,
 * the material colour is that colour and the ambient is white, lit; with NULL,
 * the material is white and the ambient black, unlit. */
static void Render_SetConstColor(s32 *color) {
    s32 matColor;
    s32 ambColor;
    s32 ambBlack;
    s32 matWhite;

    if (color != NULL) {
        matColor = *color;
        GXSetChanMatColor(4, &matColor);
        ambColor = white;
        GXSetChanAmbColor(4, &ambColor);
        GXSetChanCtrl(4, 1, 0, 0, 1, 2, 2);
        return;
    }
    GXSetChanCtrl(4, 0, 0, 1, 0, 0, 2);
    ambBlack = black;
    GXSetChanAmbColor(4, &ambBlack);
    matWhite = white;
    GXSetChanMatColor(4, &matWhite);
}
