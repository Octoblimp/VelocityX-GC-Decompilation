#include "common.h"
#include "render.h"

void Gfx_SetRenderWindow(s32);
void Gfx_SetProjectionMatrix(f32);
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
void *memset(void *, s32, u32);
void Render_ClearScreen(void);
void *memcpy();
void Render_FlipBuffers(void);
extern u8 g_textcolor[8];
extern f32 PSVECSquareMag(void *);
void PSVECNormalize(void *, void *);
void FontManager_Destroy(void);
void Gfx_DisplayList_Destroy(void);
void Gfx_TextureHandler_Destroy(void);
void Render_Destroy(void);
void Render_BeginScene(void *);
void Render_InitDisplayList(void);
void Init_Math3D(void);
void RenderState_Init(void);
void Render_Create(void);
void TimeHandler_Init(void);
void FontManager_Create(void);
s32 Gfx_TextureHandler_Create(void);
s32 Gfx_DisplayList_Create(void);
void Render_EndScene(void);
f32 PSVECSquareDistance(void *, void *);

/* .sbss and .bss come out in reverse definition order. */
u8 g_CurrentViews;              /* bit mask of the active split-screen views; 1 = full screen */
void *g_pWindow;
s32 g_currentWindow;
u8 g_screenTextY;
u8 g_screenTextX;

RenderWindow g_window[RENDER_WINDOW_COUNT];
s32 g_renderStats[64];
RenderState g_state;
u8 g_screenText[0xA00];         /* debug text printed on screen this frame */


/* Initializes the graphics subsystems and text state; returns 0 if texture or display-list setup fails. */
s32 Gfx_Create(void) {
    Init_Math3D();
    RenderState_Init();
    Render_Create();
    TimeHandler_Init();
    FontManager_Create();
    g_textcolor[3] = 0xFF;
    g_textcolor[2] = 0xFF;
    g_textcolor[1] = 0xFF;
    g_textcolor[0] = 0xFF;
    g_screenTextY = 0;
    g_screenTextX = 0;
    g_CurrentViews = 1;
    memset(g_screenText, 0, 0xA00);
    if (Gfx_TextureHandler_Create() == 0) {
        return 0;
    }
    return Gfx_DisplayList_Create() != 0;
}

/* Shuts down the graphics subsystem: fonts, display lists, textures, renderer. */
void Gfx_Destroy(void) {
    FontManager_Destroy();
    Gfx_DisplayList_Destroy();
    Gfx_TextureHandler_Destroy();
    Render_Destroy();
}

/* Creates the graphics view by forwarding to Render_CreateView. */
int Gfx_CreateView() {
    extern s32 Render_CreateView();
    return Render_CreateView();
}

/* Starts a frame: resets the render state, display list and per-frame stats, then sets the projection and world matrices. */
void Gfx_BeginScene(void) {
    g_state.flags = 0;
    Render_BeginScene(&g_state);
    Render_InitDisplayList();
    memset(g_renderStats, 0, sizeof(g_renderStats));
    Gfx_SetProjectionMatrix(GetRenderWindow()->fov);
    Gfx_SetWorldMatrix(0);
}

/* Ends the rendered scene and resets the on-screen text cursor to the origin. */
void Gfx_EndScene(void) {
    Render_EndScene();
    g_screenTextX = g_screenTextY = 0;
}

/* Flips the render buffers and clears the on-screen text buffer for the next frame. */
void Gfx_FlipBuffers(void) {
    Render_FlipBuffers();
    memset(&g_screenText, 0, sizeof(g_screenText));
}

/* Reset the render state to its defaults at the start of a frame. */
void RenderState_Init(void) {
    RenderState *state = &g_state;
    f32 lodDistance;
    f32 unk80Value;
    unk80Value = 64.0f;
    lodDistance = 0.0f;
    state->flags = 1;
    state->numLights = 0;
    state->unk80 = unk80Value;
    state->unk91 = 255;
    state->lightsDirty = 1;
    state->defaultEnvmap = 1;
    state->unk92 = 255;
    state->envMapMode = 0;
    state->unk88 = 0;
    state->farClip = lodDistance;
}

/* Sets the given flag bits in the global render state's stateFlags. */
void Gfx_EnableState(s32 flags) { g_state.flags |= flags; }

/* Clears the given render-state flag bits. */
void Gfx_DisableState(u32 flags) {
    g_state.flags &= ~flags;
}

/* Stores the environment-map mode in the graphics state. */
void Gfx_SetEnviroMapMode(s8 mode) { g_state.envMapMode = mode; }

/* Stores the far clipping plane distance in the graphics state. */
void Gfx_SetFarClippingPlane(f32 farPlane) {
    g_state.farClip = farPlane;
}

/* Clears the point light list (if any) and marks lighting dirty. */
void Gfx_RemovePointLights(void) {
    RenderState *lightState = &g_state;
    u8 zero;
    if (lightState->numLights != 0) {
        zero = 0;
        lightState->numLights = zero;
        lightState->lightsDirty = 1;
    }
}

/* Appends a point light (color, position, intensity) to the global light list, up to 3 lights, and marks lighting dirty. */
void Gfx_AddPointLight(RenderColor *color, s32 *pos, f32 intensity) {
    /* through a byte pointer: &g_state directly lets the compiler drop the u8 index mask */
    RenderState *lightState = (RenderState *)(u8 *)&g_state;
    if (lightState->numLights >= RENDER_MAX_POINT_LIGHTS) return;
    lightState->lights[lightState->numLights].color = *color;
    *(Vec4Words *)lightState->lights[lightState->numLights].pos = *(Vec4Words *)pos;
    lightState->lights[lightState->numLights].range = intensity;
    lightState->lightsDirty = 1;
    lightState->numLights++;
}

/* Sets the directional light's color and, if given, its direction (normalized unless zero-length). */
void Gfx_SetParallelLight(s32 *color, s32 *direction) {
    struct V4 { s32 v[4]; } *dir;
    f32 magSq;

    g_state.dirLightColor.packed = *color;
    if (direction != NULL) {
        dir = (struct V4 *)g_state.dirLightDir;
        *dir = *(struct V4 *) direction;
        magSq = PSVECSquareMag((void *) dir);
        if (magSq) {
            PSVECNormalize((void *) dir, (void *) dir);
        }
    }
    g_state.lightsDirty = 1;
}

/* Copies the packed RGBA ambient color into the graphics light state. */
void Gfx_SetAmbientColor(s32 *color) {
    g_state.ambientColor.packed = *color;
}

/* Sets the constant (base) color used when rendering geometry from the given packed RGBA value. */
void Gfx_SetBaseColor(u32 *color) {
    g_state.constColor.packed = *color;
}

/* Selects render window `index` as the current one. */
void Gfx_SetRenderWindow(s32 index) {
    g_pWindow = &g_window[index];
    g_currentWindow = index;
}

/* Returns the index of the render window currently being drawn to. */
s32 Gfx_GetRenderWindowIndex(void) {
    return g_currentWindow;
}

/* Returns the render window selected by g_currentWindow. */
RenderWindow *GetRenderWindow(void) { return &g_window[g_currentWindow]; }

/* Sets the render window's viewport rectangle (x0,y0)-(x1,y1) and derived
 * scale/offset values (in 1/16 pixel units for a 640x480 screen), resets
 * the camera matrix and clears the current window's flag. */
void Gfx_SetRenderWindowSize(s32 x0, s32 y0, s32 x1, s32 y1, s32 mode) {
    RenderWindow *win = (RenderWindow *)GetRenderWindow();
    u32 w = x1 - x0;
    u32 h = y1 - y0;
    u32 invW = 0x1000 - w;
    u32 invH = 0x1000 - h;
    RenderWindow *cur;
    win->mode = mode;
    win->left = x0 + 1;
    win->top = y0 + 1;
    win->right = x1 - 1;
    win->bottom = y1 - 1;
    win->width = w;
    win->halfWidth = w >> 1;
    win->height = h;
    win->halfHeight = h >> 1;
    win->halfMarginX = (f32)invW / 2.0f;
    win->halfMarginY = (f32)invH / 2.0f;
    win->scaleX = (f32)(w << 4) / 640.0f;
    win->scaleY = (f32)(h << 4) / 480.0f;
    win->offsetX = (f32)(((invW >> 1) - x0) << 4);
    win->offsetY = (f32)(((invH >> 1) - y0) << 4);
    win->depthScale = 16.0f;
    win->depthOffset = 15.966666259765625f;
    win->centerX = (f32)((invW >> 1) << 4);
    win->centerY = (f32)((invH >> 1) << 4);
    Gfx_SetCameraMatrix(0, 0, 0, 0);
    memcpy(((RenderWindow *)GetRenderWindow())->cameraMtx, ((RenderWindow *)GetRenderWindow())->viewMtx, 0x40);
    (cur = (RenderWindow *)GetRenderWindow())->overlay = 0;
    cur->fov = g_window[0].fov;
}
/* Copies the camera position (4 words) of every active view (bit set in g_CurrentViews, up to 5) into out; returns how many were copied. */
s32 Gfx_GetCameraPositions(u8 *out)
{
  s32 view;
  s32 count = 0;
  for (view = 0; view < 5; view++)
  {
    if (g_CurrentViews & (1 << view))
    {
      ((Vec4Words *) out)[count++] = *(Vec4Words *)g_window[view].camPos;
    }
  }

  return count;
}

/* Squared distance from pos to the nearest active render window's camera position (window 0 when only one view is on). */
f32 Gfx_GetMinCameraDistSquared(void *pos) {
    f32 best;
    f32 dist;
    RenderWindow *window;
    u32 view;
    if (g_CurrentViews != 1) {
        best = 99999.9f;
        view = 1;
        window = &g_window[1];
        do {
            if (g_CurrentViews & (1 << view)) {
                dist = PSVECSquareDistance(pos, window->camPos);
                if (best > dist) best = dist;
            }
            view++;
            window++;
        } while (view < 5);
        return best;
    }
    return PSVECSquareDistance(pos, g_window[0].camPos);
}

/* Clears the screen by delegating to the renderer's clear routine. */
void Gfx_ClearScreen(void) {
    Render_ClearScreen();
}
