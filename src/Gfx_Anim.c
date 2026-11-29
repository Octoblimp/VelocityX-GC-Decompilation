/* Animated (skinned) geometry: loads one GX matrix per bone and draws the selected LOD. */
#include "common.h"
#include "anim.h"
#include "render.h"

/* Bit 0: single full-screen view; bits 1-4: the active split-screen views. */
extern u8 g_CurrentViews;
extern u8 g_identity[64];

s32 Gfx_CalcGeometryLOD(void *, void *);
void Gfx_SetRenderWindow(s32);
void GXLoadPosMtxImm(void *, u32);
s32 Gfx_AddWorldMatrixState_CacheMatrix();
s32 Gfx_GetLightState(void);
DLSkinEntry *DisplayList_AddGroup_Skin(void);
void Gfx_DrawAnimGeometryAux_(void *geom, u8 *boneMatrices, u32 numMatrices, void *worldMatrix);
void MultiplyMatrix(void *a, void *b, void *out);
void AnimTraverseHeirarchyToMatrices();
void MatrixToMtxTranspose(void *, void *);
void PSMTXConcat(void *, void *, void *);
void Gfx_DrawGeometryLOD_Immediate(void *, void *);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

/* GX position/normal matrix slot for each bone: GX_PNMTX0.. in steps of 3. */
s32 matrixlookup[40] = {
    0,  3,  6,  9,  12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42, 45, 48, 51, 54, 57,
    64, 67, 70, 73, 76, 79, 82, 85, 88, 91, 94, 97, 100, 103, 106, 109, 112, 115, 118, 121,
};
s32 g_IsAnim; /* set while animated geometry is being drawn */

/* Wrapper: extracts the interpolated key frame of a track at the given time into out. */
void Gfx_AnimExtractKeyFrame(AnimTrack *track, AnimKeyOut *out, f32 time) {
    AnimExtractKeyFrame(track, out, time);
}

/* Wrapper: converts the animation hierarchy to matrices. */
void Gfx_AnimTraverseHeirarchyToMatrices(void) {
    AnimTraverseHeirarchyToMatrices();
}

/* Queues the skinned LOD's groups once per active split-screen view. */
static inline void Gfx_DrawAnimGeometryViews(void *geom, u8 *boneMatrices, u32 numMatrices, void *worldMatrix, void *combined) {
    u32 view;
    u32 j;
    DLSkinEntry *d;
    u32 lod;
    GeomLOD *grp;
    u16 cache;

        for (view = 1; view < 5; view++) {
            if (g_CurrentViews & (1 << view)) {
                Gfx_SetRenderWindow(view);
            }
            if (worldMatrix == NULL || worldMatrix == (void *)g_identity) {
                lod = Gfx_CalcGeometryLOD(geom, boneMatrices);
            } else {
                MultiplyMatrix(boneMatrices, worldMatrix, combined);
                lod = Gfx_CalcGeometryLOD(geom, combined);
            }
            if (lod + 0x10000 != 0xffff) {
                cache = Gfx_AddWorldMatrixState_CacheMatrix((s32)worldMatrix);
                grp = (GeomLOD *)(((LodGeometry *)geom)->lods + lod * sizeof(GeomLOD));
                for (j = 0; j < grp->numGroups; j++) {
                    d = DisplayList_AddGroup_Skin();
                    d->lod = grp;
                    d->groupIndex = j;
                    d->worldMatrix = cache;
                    d->boneMatrices = boneMatrices;
                    d->lightSet = Gfx_GetLightState();
                    d->window = g_currentWindow;
                    d->numMatrices = numMatrices;
                }
            }
        }
}

/* Draw animated (skinned) geometry across active views, or immediately for single-view mode. */
void Gfx_DrawAnimGeometryAux(void *geom, u8 *boneMatrices, u32 numMatrices, void *worldMatrix) {
    f32 combinedMatrix[4][4] __attribute__((aligned(16)));

    if (g_CurrentViews != 1) {
        Gfx_DrawAnimGeometryViews(geom, boneMatrices, numMatrices, worldMatrix, combinedMatrix);
    } else {
        Gfx_DrawAnimGeometryAux_(geom, boneMatrices, numMatrices, worldMatrix);
    }
}

/* Loads one GX position matrix per bone (view * bone) and draws the LOD with them. */
static inline void Gfx_DrawAnimGeometryLOD(void *geom, s32 lod, u8 *mats, u32 n) {
    f32 view[3][4];
    f32 m2[3][4];
    f32 m3[3][4];
    s32 *lookup;
    u8 *p;
    void *lodPtr;
    u32 i;

    lodPtr = ((LodGeometry *)geom)->lods + lod * sizeof(GeomLOD);
    MatrixToMtxTranspose(view, GetRenderWindow()->viewMtx);
    p = mats;
    lookup = matrixlookup;
    for (i = 0; i < n; i++) {
        MatrixToMtxTranspose(m3, p);
        PSMTXConcat(view, m3, m2);
        GXLoadPosMtxImm(m2, *lookup);
        p += 0x40;
        lookup++;
    }

    g_IsAnim = 1;
    Gfx_DrawGeometryLOD_Immediate(lodPtr, mats);
    g_IsAnim = 0;
}
/* Selects the LOD for animated geometry (combining with worldMatrix if non-identity) and draws it. */
void Gfx_DrawAnimGeometryAux_(void *geom, u8 *boneMatrices, u32 numMatrices, void *worldMatrix) {
    f32 combinedMatrix[4][4] __attribute__((aligned(16)));
    s32 lod;

    if (worldMatrix == NULL || worldMatrix == g_identity) {
        lod = Gfx_CalcGeometryLOD(geom, boneMatrices);
    } else {
        MultiplyMatrix(boneMatrices, worldMatrix, combinedMatrix);
        lod = Gfx_CalcGeometryLOD(geom, combinedMatrix);
    }

    Gfx_DrawAnimGeometryLOD(geom, lod, boneMatrices, numMatrices);
}
