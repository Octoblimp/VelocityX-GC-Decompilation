#include "common.h"

/* The views: the parts of the screen each camera is drawn into, for one to four players. */

/* View 0 is the whole screen; views 1 to 4 are the split-screen windows. */
#define NUM_VIEWS 5

/* ViewManager_GetViewFormat */
#define VIEWFORMAT_NONE           0
#define VIEWFORMAT_SINGLE         1
#define VIEWFORMAT_TWO_HORIZONTAL 2 /* one above the other */
#define VIEWFORMAT_THREE          4
#define VIEWFORMAT_FOUR           5

extern u8 g_cameraManager[];
extern u8 g_CurrentViews;   /* bit n set: view n is drawn */

void Gfx_SetRenderWindow(s32 view);
void Gfx_SetRenderWindowSize(s32 left, s32 top, s32 right, s32 bottom, s32 mode);
void Camera_PrepareForRender(void *camera);

static void *m_Views[8];           /* the camera drawn in each view */
s32 g_viewFormat[2];        /* [0] VIEWFORMAT_* */

/* Points every view at the camera manager's first camera. */
void ViewManager_Init(void) {
    m_Views[0] = g_cameraManager;
    m_Views[1] = g_cameraManager;
    m_Views[2] = g_cameraManager;
    m_Views[3] = g_cameraManager;
    m_Views[4] = g_cameraManager;
    g_viewFormat[0] = VIEWFORMAT_NONE;
}

void ViewManager_SetCamera(void *camera, u32 view) {
    m_Views[view] = camera;
}

/* Gets each view that is drawn ready to render through its camera. */
void ViewManager_PrepForRender(void) {
    u32 view;

    for (view = 0; view < NUM_VIEWS; view++) {
        if (g_CurrentViews & (1 << view)) {
            Gfx_SetRenderWindow(view);
            Camera_PrepareForRender(m_Views[view]);
        }
    }
}

void ViewManager_EnableView(s32 view, s8 enable) {
    u8 views = g_CurrentViews;
    u32 bit = 1 << view;
    u8 newViews = (u8)(views & ~bit);

    if (enable != 0) {
        newViews = (u8)(views | bit);
    }
    g_CurrentViews = newViews;
}

s32 ViewManager_GetViewFormat(void) {
    return g_viewFormat[0];
}

/* One player: the whole screen. */
void ViewManager_SetSinglePlayer(void) {
    Gfx_SetRenderWindow(0);
    g_CurrentViews |= 1 << 0;
    g_viewFormat[0] = VIEWFORMAT_SINGLE;
    g_CurrentViews &= ~(1 << 1);
    g_CurrentViews &= ~(1 << 2);
    g_CurrentViews &= ~(1 << 3);
    g_CurrentViews &= ~(1 << 4);
}

/* Two players: the top and bottom halves of the 640x480 screen. */
void ViewManager_SetTwoPlayerHorizontal(void) {
    g_CurrentViews &= (u8)~(1 << 0);
    Gfx_SetRenderWindow(1);
    Gfx_SetRenderWindowSize(0, 0, 639, 239, 0);
    Gfx_SetRenderWindow(2);
    Gfx_SetRenderWindowSize(0, 240, 639, 479, 0);
    g_CurrentViews &= ~(1 << 3);
    g_viewFormat[0] = VIEWFORMAT_TWO_HORIZONTAL;
    g_CurrentViews &= ~(1 << 4);
}

/* Three players: the top two quarters and the bottom left one. */
void ViewManager_SetThreePlayer(void) {
    g_CurrentViews &= (u8)~(1 << 0);
    Gfx_SetRenderWindow(1);
    Gfx_SetRenderWindowSize(0, 0, 319, 239, 0);
    Gfx_SetRenderWindow(2);
    Gfx_SetRenderWindowSize(320, 0, 639, 239, 0);
    Gfx_SetRenderWindow(3);
    Gfx_SetRenderWindowSize(0, 240, 319, 479, 0);
    g_CurrentViews &= ~(1 << 4);
    g_viewFormat[0] = VIEWFORMAT_THREE;
}

/* Four players: a quarter of the screen each. */
void ViewManager_SetFourPlayer(void) {
    g_CurrentViews &= (u8)~(1 << 0);
    Gfx_SetRenderWindow(1);
    Gfx_SetRenderWindowSize(0, 0, 319, 239, 0);
    Gfx_SetRenderWindow(2);
    Gfx_SetRenderWindowSize(320, 0, 639, 239, 0);
    Gfx_SetRenderWindow(3);
    Gfx_SetRenderWindowSize(0, 240, 319, 479, 0);
    Gfx_SetRenderWindow(4);
    Gfx_SetRenderWindowSize(320, 240, 639, 479, 0);
    g_viewFormat[0] = VIEWFORMAT_FOUR;
}
