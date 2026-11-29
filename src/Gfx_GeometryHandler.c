#include "common.h"
/* As in Render_Geometry_.c, the game display list is declared as a byte pointer here; GDL()
   gives the typed view. */
#define RENDER_GDL_BYTE_POINTER
#include "render.h"
s32 Gfx_CalcGeometryLOD(void *, void *);
void Gfx_SetRenderWindow(s32);
extern u8 *g_pGDL;
#define GDL() ((GameDisplayList *)g_pGDL)
extern u8 g_CurrentViews;
s32 Gfx_FrustrumCullSphereTest(s32, f32);
extern f32 PSVECSquareMag(void *);
/* The geometry records are addressed from 0xE0000 - 0x340 (= GDL_OFFSET(geoms)), as the
   original code does. */
#define GDL_GEOMS ((GdlGeom *)(g_pGDL + 0xE0000 - 0x340))
s32 Gfx_AddWorldMatrixState_CacheMatrix();
s32 Gfx_GetLightState(void);
f32 Sqrt(f32 x);
f32 PSVECDotProduct();
#pragma use_lmw_stmw on
static inline s32 Gfx_CullSpherePlanes(f32 *center, f32 radius)
{
    s32 off;
    s32 state;
    u32 i;
    i = 0;
    state = 2;
    off = i;
    for (; i < 5; i++, off += 16) {
        f32 d;
        f32 normal[4] __attribute__((aligned(16)));
        normal[0] = ((RenderWindow *)((u8 *)GetRenderWindow() + off))->cullPlanes[0][0];
        normal[1] = ((RenderWindow *)((u8 *)GetRenderWindow() + off))->cullPlanes[0][1];
        normal[2] = ((RenderWindow *)((u8 *)GetRenderWindow() + off))->cullPlanes[0][2];
        d = PSVECDotProduct(center, normal) + ((RenderWindow *)((u8 *)GetRenderWindow() + off))->cullPlanes[0][3];
        if (d > radius) {
            state = 0;
            break;
        }
        if (d > -radius) {
            state = 1;
        }
    }

    return state;
}
void XformVec(f32 *m, f32 *v, f32 *out);
void PSVECSubtract(void *, void *, void *);
s32 Gfx_GetEnvmapState(void);
u32 Gfx_AddWorldMatrixState_NonCached(u32 matrixState);
s32 Gfx_AddWorldMatrixState_CacheMatrixQuaternionScalePos(s32 quat, s32 scale, s32 pos);
u32 Gfx_GetCullLODGX(s32, void *, u8 *, u8);


/* Tests a sphere against the frustum of every active split-screen window;
   returns nonzero as soon as one window's test is nonzero. */
s32 Gfx_FrustrumCullSphereTestAllWindows(s32 pos, s32 result, f32 radius) {
    s32 visible;
    s32 lastResult;
    u32 window;

    lastResult = result;
    if (g_CurrentViews != 1) {
        window = 1;
        while (window < 5) {
            if (g_CurrentViews & (1 << window)) {
                Gfx_SetRenderWindow(window);
                visible = Gfx_FrustrumCullSphereTest(pos, radius);
                lastResult = visible;
                if (lastResult != 0) {
                    return visible;
                }
            }
            window += 1;
        }
        return lastResult;
    }
    return Gfx_FrustrumCullSphereTest(pos, radius);
}

/* Tests a sphere against the render window's five frustum planes. */
s32 Gfx_FrustrumCullSphereTest(s32 position, f32 radius) {
    s32 result = 2;
    u32 planeIndex;
    f32 planeNormal[3] __attribute__((aligned(16)));

    for (planeIndex = 0; planeIndex < 5; planeIndex++) {
        u32 planeOffset = planeIndex * 0x10;
        f32 signedDistance;
        planeNormal[0] = ((RenderWindow *)((u8 *)GetRenderWindow() + planeOffset))->cullPlanes[0][0];
        planeNormal[1] = ((RenderWindow *)((u8 *)GetRenderWindow() + planeOffset))->cullPlanes[0][1];
        planeNormal[2] = ((RenderWindow *)((u8 *)GetRenderWindow() + planeOffset))->cullPlanes[0][2];
        signedDistance = PSVECDotProduct(position, planeNormal) + ((RenderWindow *)((u8 *)GetRenderWindow() + planeOffset))->cullPlanes[0][3];
        if (signedDistance > radius) {
            return 0;
        }
        if (signedDistance > -radius) {
            result = 1;
        }
    }
    return result;
}

/* Picks the LOD entry for a distance from the camera: the first LOD whose switch
   distance is beyond it (a lone LOD with distance 0 is always used); in split
   screen the next coarser LOD. Returns 0 when the geometry is too far away. */
static u32 Gfx_SelectLOD(LodGeometry *geom, f32 dist)
{
    extern void Gfx_EnableState(s32);
    u16 lod;
    u16 lodCount;

    lodCount = geom->lodCount;
    for (lod = 0; lod < lodCount; lod++) {
        if (dist < geom->lodDistances[lod]) {
            break;
        }
    }
    if (lodCount == 1 && 0.0f == geom->lodDistances[0]) {
        lod = 0;
    }
    if (lod < lodCount) {
        if (g_CurrentViews != 1 && lod + 1 < lodCount) {
            return (u32)((GeomLOD *)geom->lods + (lod + 1));
        }
        return (u32)((GeomLOD *)geom->lods + lod);
    }
    Gfx_EnableState(0x20000);
    return 0;
}

u32 Gfx_GetCullLODGX(s32 lodGeomAddr, void *xform, u8 *outFullyInside, u8 unused)
{
    extern f32 PSVECSquareMag(void *);
    extern f32 Sqrt(f32);
    extern void Gfx_EnableState(s32);
    typedef struct { f64 a, b; } V128;
    f32 toCamera[4] __attribute__((aligned(16)));
    f32 worldCenter[4] __attribute__((aligned(16)));
    f32 localCenter[4] __attribute__((aligned(16)));
    f32 dist;
    f32 radius;
    u32 i;
    s32 cullResult;
    s32 off;
    u8 *mtx;
    LodGeometry *geom = (LodGeometry *)lodGeomAddr;
    RenderWindow *win = GetRenderWindow();

    /* Culls a bounding sphere against the view frustum and picks the LOD entry
       for its distance from the camera; returns the entry, or 0 if culled. */
    localCenter[0] = geom->center[0];
    localCenter[1] = geom->center[1];
    localCenter[2] = geom->center[2];
    localCenter[3] = 1.0f;
    if (xform == 0) {
        *(V128 *)worldCenter = *(V128 *)localCenter;
        radius = geom->radius;
    } else {
        mtx = (u8 *)xform;
        XformVec((f32 *)mtx, localCenter, worldCenter);
#define MAXF(a, b) ((a) >= (b) ? (a) : (b))
        radius = geom->radius * Sqrt(MAXF(MAXF(PSVECSquareMag(mtx), PSVECSquareMag(mtx + 0x10)), PSVECSquareMag(mtx + 0x20)));
    }
    PSVECSubtract(worldCenter, win->camPos, toCamera);
    dist = PSVECDotProduct(toCamera, win->camForward);
    dist = dist * win->fovSin;
    /* groups drawn as wireframe are never distance-culled */
    if (!(((GeomLOD *)geom->lods)->groups->flags & GEOM_GROUP_WIREFRAME) && g_state.farClip > 0.0f && dist >= g_state.farClip) {
        return 0;
    }
    cullResult = Gfx_CullSpherePlanes(worldCenter, radius);
    switch (cullResult) {
    case 1:
        *outFullyInside = 1;
        break;
    case 2:
        *outFullyInside = 0;
        break;
    default:
        return 0;
    }
    return Gfx_SelectLOD(geom, dist);
}
/* Appends one geometry draw record to the GDL geometry list: the model, its
   world matrix cache index, light and envmap state and the render colour. */
void Gfx_DrawGeometry(s32 geom, s32 mtx) {
    s32 r;
    GDL_GEOMS[GDL()->numGeoms].geom = (LodGeometry *)geom;
    r = Gfx_AddWorldMatrixState_CacheMatrix(mtx, (void *)mtx);
    GDL_GEOMS[GDL()->numGeoms].matrixIndex = r;
    GDL_GEOMS[GDL()->numGeoms].useConstColor = (g_state.flags >> 4) & 1; /* RENDER_STATE_CONST_COLOR */
    GDL_GEOMS[GDL()->numGeoms].constColor = g_state.constColor.rgba;
    r = Gfx_GetLightState();
    GDL_GEOMS[GDL()->numGeoms].lightSet = r;
    r = Gfx_GetEnvmapState();
    GDL_GEOMS[GDL()->numGeoms].envmap = r;
    GDL_GEOMS[GDL()->numGeoms].lod = 0;
    GDL()->numGeoms += 1;
}

/* Appends one geometry draw record to the GDL geometry list, with the world matrix
   added through the uncached path. */
void Gfx_DrawGeometry_MatrixNotCached(s32 geom, s32 matrix) {
    s32 r;
    GDL_GEOMS[GDL()->numGeoms].geom = (LodGeometry *)geom;
    r = Gfx_AddWorldMatrixState_NonCached(matrix);
    GDL_GEOMS[GDL()->numGeoms].matrixIndex = r;
    GDL_GEOMS[GDL()->numGeoms].useConstColor = (g_state.flags >> 4) & 1; /* RENDER_STATE_CONST_COLOR */
    GDL_GEOMS[GDL()->numGeoms].constColor = g_state.constColor.rgba;
    r = Gfx_GetLightState();
    GDL_GEOMS[GDL()->numGeoms].lightSet = r;
    r = Gfx_GetEnvmapState();
    GDL_GEOMS[GDL()->numGeoms].envmap = r;
    GDL_GEOMS[GDL()->numGeoms].lod = 0;
    GDL()->numGeoms += 1;
}
void Gfx_DrawGeometry_QuaternionScalePos(s32 geom, s32 quat, s32 scale, s32 pos) {
    s32 r;
    GDL_GEOMS[GDL()->numGeoms].geom = (LodGeometry *)geom;
    r = Gfx_AddWorldMatrixState_CacheMatrixQuaternionScalePos(quat,scale,pos);
    GDL_GEOMS[GDL()->numGeoms].matrixIndex = r;
    GDL_GEOMS[GDL()->numGeoms].useConstColor = (g_state.flags >> 4) & 1; /* RENDER_STATE_CONST_COLOR */
    GDL_GEOMS[GDL()->numGeoms].constColor = g_state.constColor.rgba;
    r = Gfx_GetLightState();
    GDL_GEOMS[GDL()->numGeoms].lightSet = r;
    r = Gfx_GetEnvmapState();
    GDL_GEOMS[GDL()->numGeoms].envmap = r;
    GDL_GEOMS[GDL()->numGeoms].lod = 0;
    GDL()->numGeoms += 1;
}
void PSVECAdd(void *a, void *b, void *c);
void PSVECScale(void *a, f32 k, void *c);
/* Picks the LOD index for a geometry: transforms the centre of its bounds
 * into view space, scales the depth by the window's LOD factor and returns
 * the first level whose threshold exceeds it (-1 if none, 0 if single-level). */
s32 Gfx_CalcGeometryLOD(void *geomPtr, void *transform) {
    f32 corner1[4] __attribute__((aligned(16)));
    f32 corner2[4] __attribute__((aligned(16)));
    f32 center[4] __attribute__((aligned(16)));
    f32 dist;
    u16 numLevels;
    u16 level;
    u8 *xf = transform;
    LodGeometry *geom = geomPtr;

    if (geom->lodCount == 1) {
        return 0;
    }
    PSVECAdd(xf + 0x30, geom->boxMin, corner1); /* xf + 0x30: the matrix's translation row */
    PSVECAdd(xf + 0x30, geom->boxMax, corner2);
    PSVECAdd(corner1, corner2, center);
    PSVECScale(center, 0.5f, center);
    PSVECSubtract(center, GetRenderWindow()->camPos, corner1);
    dist = PSVECDotProduct(corner1, GetRenderWindow()->camForward);
    dist = dist * GetRenderWindow()->fovSin;
    numLevels = geom->lodCount;
    for (level = 0; level < numLevels; level++) {
        if (dist < geom->lodDistances[level]) {
            break;
        }
    }
    if (level < numLevels) {
        if (g_CurrentViews != 1) {
            if (level + 1 < numLevels) {
                return level + 1;
            }
        }
        return level;
    }
    return -1;
}
