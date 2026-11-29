/* Camera and projection setup for the current render window, and the view frustum planes. */
#include "common.h"
#include "render.h"

extern u8 g_identity[];
void Gfx_SetWorldMatrix(s32);
/* The camera-space matrix GX gets (a 3x4 Mtx, 0x30 bytes), followed by a saved copy of the
   window's camera position and basis vectors (Render_SaveCamera). */
static u8 GXCameraSpace[112];
#define NEAR_CLIP 1.0f
#define FAR_CLIP 20000.0f
#define DEG_TO_RAD 0.017453292f
#define HALF_DEG_TO_RAD 0.008726646f
void C_MTXOrtho(void *, f32, f32, f32, f32, f32, f32);
void GXSetProjection(void *, s32);
void PSMTXIdentity(void *);
void GXLoadPosMtxImm(void *, u32);
void GXSetCurrentMtx(u32);
/* Copy unit of the camera vectors: two words. */
typedef struct S32Pair {
    s32 a;
    s32 b;
} S32Pair;
void *memcpy();
void MatrixToMtxTranspose(f32 *, f32 *);
void Gfx_SetProjectionMatrix(f32);
f64 sin(f64);
f64 cos(f64);
f64 atan(f64);
f32 PSVECDotProduct(void *, void *);
void Gfx_SetOrthoMatrix(void);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off
/* The literals below are loaded once per use, never kept in registers. */
#pragma opt_propagation off

/* Sets the world matrix for the current render window. mtx is a 4x4 matrix, or 0 for identity.
 * g_state.worldIsIdentity remembers whether the identity matrix is already loaded, so repeated identity
 * calls are skipped. The window's matrix slots hold the world matrix, the view product and the
 * camera-space transpose, which is what GXLoadPosMtxImm takes. */
void Gfx_SetWorldMatrix(s32 worldMtx) {
    if (worldMtx == 0) {
        if (g_state.worldIsIdentity != 0) {
            return;
        }
        g_state.worldIsIdentity = 1;
        worldMtx = (s32)g_identity;
    } else {
        g_state.worldIsIdentity = 0;
    }
    memcpy(GetRenderWindow()->worldMtx, (void *)worldMtx, 0x40);
    MultiplyMatrix4x4(GetRenderWindow()->worldMtx, GetRenderWindow()->viewMtx, GetRenderWindow()->modelViewMtx);
    MultiplyMatrix4x4(GetRenderWindow()->modelViewMtx, GetRenderWindow()->screenMtx, GetRenderWindow()->modelScreenMtx);
    MatrixToMtxTranspose((f32 *)GXCameraSpace, &GetRenderWindow()->modelViewMtx[0][0]);
    GXLoadPosMtxImm(GXCameraSpace, 0);
    GXSetCurrentMtx(0);
}

void Render_SetClipPlanes(f32);
/* Builds the camera view matrix from position/forward/up/right vectors (defaults
 * used when NULL), stores the vectors and matrices in the render window, and
 * loads the camera-space matrix into GX. */
void Gfx_SetCameraMatrix(void *pos, void *forward, void *up, void *right) {
    f32 defPos[4];
    f32 defForward[4];
    f32 defUp[4];
    f32 defRight[4];
    f32 view[16] __attribute__((aligned(16)));
    RenderWindow *rw;

    if (pos == NULL) {
        pos = defPos;
        defPos[0] = 0.0f;
        defPos[1] = 0.0f;
        defPos[2] = 0.0f;
    }
    if (forward == NULL) {
        forward = defForward;
        up = defUp;
        right = defRight;
        defForward[0] = 0.0f;
        defForward[1] = 0.0f;
        defForward[2] = -1.0f;
        defUp[0] = 0.0f;
        defUp[1] = 1.0f;
        defUp[2] = 0.0f;
        defRight[0] = -1.0f;
        defRight[1] = 0.0f;
        defRight[2] = 0.0f;
    }

    rw = GetRenderWindow();
    ((S32Pair *)rw->camPos)[0] = ((S32Pair *)pos)[0];
    ((S32Pair *)rw->camPos)[1] = ((S32Pair *)pos)[1];
    rw = GetRenderWindow();
    ((S32Pair *)rw->camForward)[0] = ((S32Pair *)forward)[0];
    ((S32Pair *)rw->camForward)[1] = ((S32Pair *)forward)[1];
    rw = GetRenderWindow();
    ((S32Pair *)rw->camUp)[0] = ((S32Pair *)up)[0];
    ((S32Pair *)rw->camUp)[1] = ((S32Pair *)up)[1];
    rw = GetRenderWindow();
    ((S32Pair *)rw->camRight)[0] = ((S32Pair *)right)[0];
    ((S32Pair *)rw->camRight)[1] = ((S32Pair *)right)[1];

    view[0] = -((f32 *)right)[0];
    view[4] = -((f32 *)right)[1];
    view[8] = -((f32 *)right)[2];
    view[1] = ((f32 *)up)[0];
    view[5] = ((f32 *)up)[1];
    view[9] = ((f32 *)up)[2];
    view[2] = -((f32 *)forward)[0];
    view[6] = -((f32 *)forward)[1];
    view[10] = -((f32 *)forward)[2];
    view[12] = -(view[8]*((f32 *)pos)[2] + (view[0]*((f32 *)pos)[0] + view[4]*((f32 *)pos)[1]));
    view[13] = -(view[9]*((f32 *)pos)[2] + (view[1]*((f32 *)pos)[0] + view[5]*((f32 *)pos)[1]));
    view[14] = -(view[10]*((f32 *)pos)[2] + (view[2]*((f32 *)pos)[0] + view[6]*((f32 *)pos)[1]));
    view[11] = 0.0f;
    view[7] = 0.0f;
    view[3] = 0.0f;
    view[15] = 1.0f;

    memcpy(GetRenderWindow()->viewMtx, view, 0x40);

    {
        RenderWindow *p1 = GetRenderWindow();
        RenderWindow *p2 = GetRenderWindow();
        MultiplyMatrix4x4(GetRenderWindow()->worldMtx, p2->viewMtx, p1->modelViewMtx);
    }
    {
        RenderWindow *p1 = GetRenderWindow();
        RenderWindow *p2 = GetRenderWindow();
        MultiplyMatrix4x4(GetRenderWindow()->modelViewMtx, p2->screenMtx, p1->modelScreenMtx);
    }
    MatrixToMtxTranspose((f32 *)GXCameraSpace, &GetRenderWindow()->modelViewMtx[0][0]);
    GXLoadPosMtxImm(GXCameraSpace, 0);
    GXSetCurrentMtx(0);
    Render_SetClipPlanes(GetRenderWindow()->fov);
    g_state.worldIsIdentity = 0;
}

f32 Gfx_GetProjectionMatrix(void);
void Gfx_SetCameraMatrix(void *, void *, void *, void *);
void C_MTXPerspective(void *, f32, f32, f32, f32);
/* Sets the render window's field of view, screen scale and camera matrix, then loads the perspective projection into GX. */
void Gfx_SetProjectionMatrix(f32 fov)
{
  f32 tmp;
  f32 savedFov;
  f32 proj[4][4];
  f64 invSin;
  RenderWindow *win0;
  RenderWindow *win1;
  RenderWindow *win2;
  RenderWindow *win;
  savedFov = fov;
  tmp = sin(DEG_TO_RAD * (0.9f * fov));
  GetRenderWindow()->fovSin = tmp;
  win = GetRenderWindow();
  tmp = 9.0e1f;
  win->fov = fov;
  fov = tmp / fov;
  tmp = -(fov * (f32)GetRenderWindow()->right);
  GetRenderWindow()->screenMtx[0][0] = tmp;
  tmp = 1.333f * (fov * (f32)GetRenderWindow()->bottom);
  GetRenderWindow()->screenMtx[1][1] = tmp;
  tmp = NEAR_CLIP;
  GetRenderWindow()->screenMtx[2][3] = tmp;
  tmp = FAR_CLIP;
  GetRenderWindow()->screenMtx[3][2] = tmp;
  tmp = (f32)GetRenderWindow()->right;
  GetRenderWindow()->screenMtx[2][0] = tmp;
  tmp = (f32)GetRenderWindow()->bottom;
  GetRenderWindow()->screenMtx[2][1] = tmp;
  win0 = GetRenderWindow();
  win1 = GetRenderWindow();
  win2 = GetRenderWindow();
  Gfx_SetCameraMatrix(GetRenderWindow()->camPos, win2->camForward, win1->camUp, win0->camRight);
  invSin = 1.0 / sin(HALF_DEG_TO_RAD * Gfx_GetProjectionMatrix());
  tmp = (f32)invSin;
  GetRenderWindow()->coronaScale = tmp;
  tmp = (f32)GetRenderWindow()->height;
  tmp = (f32)GetRenderWindow()->width / tmp;
  fov = (f32)GetRenderWindow()->width;
  C_MTXPerspective(proj, (1.0714285f * savedFov) * (f32)GetRenderWindow()->height / fov, tmp, NEAR_CLIP, FAR_CLIP);
  GXSetProjection(proj, 0);
}

/* Returns the field of view (degrees) stored in the current render window. */
f32 Gfx_GetProjectionMatrix(void) {
    RenderWindow *renderWindow = GetRenderWindow();
    return renderWindow->fov;
}

/* Sets the projection to an orthographic matrix covering the render window's
 * width and height, and loads an identity model-view matrix. */
void Gfx_SetOrthoMatrix(void) {
    f32 identity[3][4];
    f32 projection[3][4];
    f32 width;
    width = (f32)GetRenderWindow()->width;
    C_MTXOrtho(projection, 0.0f, (f32)GetRenderWindow()->height, 0.0f, width, NEAR_CLIP, -1.0f);
    GXSetProjection(projection, 1);
    PSMTXIdentity(identity);
    GXLoadPosMtxImm(identity, 0);
    GXSetCurrentMtx(0);
}

/* Copies the camera parameters of the current render window into GXCameraSpace,
 * eight bytes at a time, so the camera can be restored for the render pass. */
void Render_SaveCamera(void) {
    S32Pair *camera;
    RenderWindow *window;
    camera = (S32Pair *)GXCameraSpace;
    window = GetRenderWindow();
    camera[6] = ((S32Pair *)window->camPos)[0];
    camera[7] = ((S32Pair *)window->camPos)[1];
    window = GetRenderWindow();
    camera[8] = ((S32Pair *)window->camForward)[0];
    camera[9] = ((S32Pair *)window->camForward)[1];
    window = GetRenderWindow();
    camera[10] = ((S32Pair *)window->camUp)[0];
    camera[11] = ((S32Pair *)window->camUp)[1];
    window = GetRenderWindow();
    camera[12] = ((S32Pair *)window->camRight)[0];
    camera[13] = ((S32Pair *)window->camRight)[1];
}

/* Copies the GX camera-space matrix into the render window, derives the
   FOV-dependent scale values, and loads the camera and projection matrices. */
void Render_LoadCamera(void)
{
 f32 projection[4][4]; f32 value; f32 fov; f32 invFovScale; f32 fovSin; f64 farScale;
 u32 *camSpace; RenderWindow *window; u32 t1; u32 t0; u32 u1; u32 u0;
 RenderWindow *window2; RenderWindow *window1; RenderWindow *window0;
 camSpace=(u32 *)GXCameraSpace;
 window=GetRenderWindow();
 ((S32Pair *)window->camPos)[0]=((S32Pair *)camSpace)[6];
 ((S32Pair *)window->camPos)[1]=((S32Pair *)camSpace)[7];
 window=GetRenderWindow();
 ((S32Pair *)window->camForward)[0]=((S32Pair *)camSpace)[8];
 ((S32Pair *)window->camForward)[1]=((S32Pair *)camSpace)[9];
 window=GetRenderWindow();
 ((S32Pair *)window->camUp)[0]=((S32Pair *)camSpace)[10];
 ((S32Pair *)window->camUp)[1]=((S32Pair *)camSpace)[11];
 window=GetRenderWindow();
 ((S32Pair *)window->camRight)[0]=((S32Pair *)camSpace)[12];
 ((S32Pair *)window->camRight)[1]=((S32Pair *)camSpace)[13];
 fov=GetRenderWindow()->fov;
 fovSin=sin(DEG_TO_RAD*(0.9f*fov));
 GetRenderWindow()->fovSin=fovSin;
 window=GetRenderWindow();
 window->fov=fov;
 invFovScale=90.0f/fov;
 value=-(invFovScale*(f32)GetRenderWindow()->right);
 GetRenderWindow()->screenMtx[0][0]=value;
 value=1.333f*(invFovScale*(f32)GetRenderWindow()->bottom);
 GetRenderWindow()->screenMtx[1][1]=value;
 value=NEAR_CLIP;
 GetRenderWindow()->screenMtx[2][3]=value;
 value=FAR_CLIP;
 GetRenderWindow()->screenMtx[3][2]=value;
 value=(f32)GetRenderWindow()->right;
 GetRenderWindow()->screenMtx[2][0]=value;
 value=(f32)GetRenderWindow()->bottom;
 GetRenderWindow()->screenMtx[2][1]=value;
 window2=GetRenderWindow(); window1=GetRenderWindow(); window0=GetRenderWindow();
 Gfx_SetCameraMatrix(GetRenderWindow()->camPos,window0->camForward,window1->camUp,window2->camRight);
 farScale=1.0/sin(HALF_DEG_TO_RAD*GetRenderWindow()->fov);
 value=(f32)farScale;
 GetRenderWindow()->coronaScale=value;
 value=(f32)GetRenderWindow()->height;
 value=(f32)GetRenderWindow()->width/value;
 invFovScale=(f32)GetRenderWindow()->width;
 C_MTXPerspective(projection,(1.0714285f*fov)*(f32)GetRenderWindow()->height/invFovScale,value,NEAR_CLIP,FAR_CLIP);
 GXSetProjection(projection,0);
}

void XformVecOrientation(f32 *, f32 *, f32 *);
static inline void Render_SetFrustumPlanes(f32 *m, f32 *vi, f32 *vo, f32 cy, f32 sy, f32 cx, f32 sx) {
    vi[0] = 0.0f;
    vi[1] = cy;
    vi[2] = -sy;
    XformVecOrientation(m, vi, vo);
    GetRenderWindow()->cullPlanes[0][0] = vo[0];
    GetRenderWindow()->cullPlanes[0][1] = vo[1];
    GetRenderWindow()->cullPlanes[0][2] = vo[2];
    GetRenderWindow()->cullPlanes[0][3] = -PSVECDotProduct(vo, GetRenderWindow()->camPos);

    vi[0] = 0.0f;
    vi[1] = -cy;
    vi[2] = -sy;
    XformVecOrientation(m, vi, vo);
    GetRenderWindow()->cullPlanes[1][0] = vo[0];
    GetRenderWindow()->cullPlanes[1][1] = vo[1];
    GetRenderWindow()->cullPlanes[1][2] = vo[2];
    GetRenderWindow()->cullPlanes[1][3] = -PSVECDotProduct(vo, GetRenderWindow()->camPos);

    vi[0] = -cx;
    vi[1] = 0.0f;
    vi[2] = -sx;
    XformVecOrientation(m, vi, vo);
    GetRenderWindow()->cullPlanes[2][0] = vo[0];
    GetRenderWindow()->cullPlanes[2][1] = vo[1];
    GetRenderWindow()->cullPlanes[2][2] = vo[2];
    GetRenderWindow()->cullPlanes[2][3] = -PSVECDotProduct(vo, GetRenderWindow()->camPos);

    vi[0] = cx;
    vi[1] = 0.0f;
    vi[2] = -sx;
    XformVecOrientation(m, vi, vo);
    GetRenderWindow()->cullPlanes[3][0] = vo[0];
    GetRenderWindow()->cullPlanes[3][1] = vo[1];
    GetRenderWindow()->cullPlanes[3][2] = vo[2];
    GetRenderWindow()->cullPlanes[3][3] = -PSVECDotProduct(vo, GetRenderWindow()->camPos);
    GetRenderWindow()->cullPlanes[4][0] = -GetRenderWindow()->camForward[0];
    GetRenderWindow()->cullPlanes[4][1] = -GetRenderWindow()->camForward[1];
    GetRenderWindow()->cullPlanes[4][2] = -GetRenderWindow()->camForward[2];
    GetRenderWindow()->cullPlanes[4][3] = PSVECDotProduct(GetRenderWindow()->camForward, GetRenderWindow()->camPos);
}
/* Computes the view frustum planes (top/bottom/left/right/near: cullPlanes from a widened
   field of view, clipPlanes from the real one) from the field of view and the camera orientation. */
void Render_SetClipPlanes(f32 fov) {
    f32 planeOut[3] __attribute__((aligned(16)));
    f32 planeIn[3] __attribute__((aligned(16)));
    f32 orient[4][4] __attribute__((aligned(16)));
    f32 cosHoriz, sinHoriz, cosHalfFov, cosVert, sinVert, sinHalfFov, halfFovTan;
    f32 adjustedFov;
    f32 negSinVert;
    f32 nearClip;

    adjustedFov = (f32)(8.699999809265137 * sin(2.0 * (0.017453293 * fov)) + fov);
    halfFovTan = 0.5f * (DEG_TO_RAD * adjustedFov);
    cosHoriz = (f32)cos(halfFovTan);
    sinHoriz = (f32)sin(halfFovTan);
    halfFovTan = (0.75f * sinHoriz) / cosHoriz;
    sinHalfFov = (f32)atan(halfFovTan);
    halfFovTan = (f32)atan(halfFovTan * (4096.0f / (f32)GetRenderWindow()->width));
    cosHalfFov = (f32)cos(sinHalfFov);
    sinHalfFov = (f32)sin(sinHalfFov);
    cosVert = (f32)cos(halfFovTan);
    sinVert = (f32)sin(halfFovTan);
    /* Unused leftover: with propagation off, the assignment's value goes straight to the call as a float load. */
    cos(nearClip = NEAR_CLIP);

    orient[0][0] = GetRenderWindow()->camRight[0];
    orient[0][1] = GetRenderWindow()->camRight[1];
    orient[0][2] = GetRenderWindow()->camRight[2];
    orient[0][3] = 0.0f;
    orient[1][0] = GetRenderWindow()->camUp[0];
    orient[1][1] = GetRenderWindow()->camUp[1];
    orient[1][2] = GetRenderWindow()->camUp[2];
    orient[1][3] = 0.0f;
    orient[2][0] = GetRenderWindow()->camForward[0];
    orient[2][1] = GetRenderWindow()->camForward[1];
    orient[2][2] = GetRenderWindow()->camForward[2];
    orient[2][3] = 0.0f;
    orient[3][0] = 0.0f;
    orient[3][1] = 0.0f;
    orient[3][2] = 0.0f;
    orient[3][3] = 1.0f;

    Render_SetFrustumPlanes(&orient[0][0], planeIn, planeOut, cosHalfFov, sinHalfFov, cosHoriz, sinHoriz);
    negSinVert = -sinVert;
    planeIn[0] = 0.0f;
    planeIn[1] = cosVert;
    planeIn[2] = negSinVert;
    XformVecOrientation(&orient[0][0], planeIn, planeOut);
    GetRenderWindow()->clipPlanes[0][0] = planeOut[0];
    GetRenderWindow()->clipPlanes[0][1] = planeOut[1];
    GetRenderWindow()->clipPlanes[0][2] = planeOut[2];
    GetRenderWindow()->clipPlanes[0][3] = -PSVECDotProduct(planeOut, GetRenderWindow()->camPos);

    planeIn[0] = 0.0f;
    planeIn[1] = -cosVert;
    planeIn[2] = negSinVert;
    XformVecOrientation(&orient[0][0], planeIn, planeOut);
    GetRenderWindow()->clipPlanes[1][0] = planeOut[0];
    GetRenderWindow()->clipPlanes[1][1] = planeOut[1];
    GetRenderWindow()->clipPlanes[1][2] = planeOut[2];
    GetRenderWindow()->clipPlanes[1][3] = -PSVECDotProduct(planeOut, GetRenderWindow()->camPos);

    planeIn[0] = -cosVert;
    planeIn[1] = 0.0f;
    planeIn[2] = negSinVert;
    XformVecOrientation(&orient[0][0], planeIn, planeOut);
    GetRenderWindow()->clipPlanes[2][0] = planeOut[0];
    GetRenderWindow()->clipPlanes[2][1] = planeOut[1];
    GetRenderWindow()->clipPlanes[2][2] = planeOut[2];
    GetRenderWindow()->clipPlanes[2][3] = -PSVECDotProduct(planeOut, GetRenderWindow()->camPos);

    planeIn[0] = cosVert;
    planeIn[1] = 0.0f;
    planeIn[2] = negSinVert;
    XformVecOrientation(&orient[0][0], planeIn, planeOut);
    GetRenderWindow()->clipPlanes[3][0] = planeOut[0];
    GetRenderWindow()->clipPlanes[3][1] = planeOut[1];
    GetRenderWindow()->clipPlanes[3][2] = planeOut[2];
    GetRenderWindow()->clipPlanes[3][3] = -PSVECDotProduct(planeOut, GetRenderWindow()->camPos);
    GetRenderWindow()->clipPlanes[4][0] = -GetRenderWindow()->camForward[0];
    GetRenderWindow()->clipPlanes[4][1] = -GetRenderWindow()->camForward[1];
    GetRenderWindow()->clipPlanes[4][2] = -GetRenderWindow()->camForward[2];
    GetRenderWindow()->clipPlanes[4][3] = PSVECDotProduct(GetRenderWindow()->camForward, GetRenderWindow()->camPos);
}
/* Multiplies two row-major 4x4 float matrices: out = lhs * rhs. */
int MultiplyMatrix4x4(void *lhsPtr, void *rhsPtr, void *outPtr) {
    f32 *a = lhsPtr;
    f32 *b = rhsPtr;
    f32 *o = outPtr;

    o[0] = b[12] * a[3] + (b[8] * a[2] + (b[0] * a[0] + b[4] * a[1]));
    o[1] = b[13] * a[3] + (b[9] * a[2] + (b[1] * a[0] + b[5] * a[1]));
    o[2] = b[14] * a[3] + (b[10] * a[2] + (b[2] * a[0] + b[6] * a[1]));
    o[3] = b[15] * a[3] + (b[11] * a[2] + (b[3] * a[0] + b[7] * a[1]));
    o[4] = b[12] * a[7] + (b[8] * a[6] + (b[0] * a[4] + b[4] * a[5]));
    o[5] = b[13] * a[7] + (b[9] * a[6] + (b[1] * a[4] + b[5] * a[5]));
    o[6] = b[14] * a[7] + (b[10] * a[6] + (b[2] * a[4] + b[6] * a[5]));
    o[7] = b[15] * a[7] + (b[11] * a[6] + (b[3] * a[4] + b[7] * a[5]));
    o[8] = b[12] * a[11] + (b[8] * a[10] + (b[0] * a[8] + b[4] * a[9]));
    o[9] = b[13] * a[11] + (b[9] * a[10] + (b[1] * a[8] + b[5] * a[9]));
    o[10] = b[14] * a[11] + (b[10] * a[10] + (b[2] * a[8] + b[6] * a[9]));
    o[11] = b[15] * a[11] + (b[11] * a[10] + (b[3] * a[8] + b[7] * a[9]));
    o[12] = b[12] * a[15] + (b[8] * a[14] + (b[0] * a[12] + b[4] * a[13]));
    o[13] = b[13] * a[15] + (b[9] * a[14] + (b[1] * a[12] + b[5] * a[13]));
    o[14] = b[14] * a[15] + (b[10] * a[14] + (b[2] * a[12] + b[6] * a[13]));
    o[15] = b[15] * a[15] + (b[11] * a[14] + (b[3] * a[12] + b[7] * a[13]));
}

/* Writes the 3x4 Mtx (row-major) from a column-major 4x4 matrix, i.e. the transpose of its first three columns. */
void MatrixToMtxTranspose(f32 *mtx, f32 *matrix) {
    mtx[0] = matrix[0];
    mtx[1] = matrix[4];
    mtx[2] = matrix[8];
    mtx[3] = matrix[12];
    mtx[4] = matrix[1];
    mtx[5] = matrix[5];
    mtx[6] = matrix[9];
    mtx[7] = matrix[13];
    mtx[8] = matrix[2];
    mtx[9] = matrix[6];
    mtx[10] = matrix[10];
    mtx[11] = matrix[14];
}

/* If the screen point is inside the render window's viewport, makes it
   viewport-relative and returns 1; otherwise returns 0. */
s32 isInWindow(f32 *pt) {
    if ((f32)GetRenderWindow()->left > pt[0] ||
        (f32)GetRenderWindow()->right < pt[0]) {
        return 0;
    }
    if ((f32)GetRenderWindow()->top > pt[1] ||
        (f32)GetRenderWindow()->bottom < pt[1]) {
        return 0;
    }
    pt[0] -= (f32)GetRenderWindow()->left;
    pt[1] -= (f32)GetRenderWindow()->top;
    return 1;
}

void Render_StateSetScissor(void);
void GXGetViewportv(f32 *);
void GXGetProjectionv(f32 *);
void GXProject(f32 x, f32 y, f32 z, void *mtx, f32 *pm, f32 *vp, f32 *sx, f32 *sy, f32 *sz);
// Projects a 3D point to the viewport and computes its camera-space depth.
void Gfx_TransformVector(f32 *position, f32 *screenPosition) {
    f32 projection[7];
    f32 viewport[6];

    Render_StateSetScissor();
    GXGetViewportv(viewport);
    GXGetProjectionv(projection);
    viewport[3] *= 1.0714f;
    GXProject(position[0], position[1], position[2], GXCameraSpace, projection, viewport, &screenPosition[0], &screenPosition[1], &screenPosition[2]);
    screenPosition[3] = -(position[0] * GetRenderWindow()->modelScreenMtx[0][3] +
                          position[1] * GetRenderWindow()->modelScreenMtx[1][3] +
                          position[2] * GetRenderWindow()->modelScreenMtx[2][3] +
                          GetRenderWindow()->modelScreenMtx[3][3]);
}
