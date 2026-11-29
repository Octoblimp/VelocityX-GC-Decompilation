#include "common.h"
#include "TimeHandler.h"
#include "ProcessManager.h"
#include "input.h"
#include "RandomNumberGenerator.h"
#include "dolphin/mtx.h"
#include "thing.h"

/* Render test state: a debug scene of a grid of spinning cars and one car circling them, with a
   camera the pad orbits around the grid. Also the trivial shutdown state and the title screen's
   menu file setter. */

/* This file was built with register save/restore done by lmw/stmw, no inlining, and without
   common subexpression elimination or copy propagation. */
#pragma use_lmw_stmw on

#define TWO_PI  6.2831854820251465f
#define HALF_PI 1.5707963705062866f

#define GRID_ROWS    8
#define GRID_COLUMNS 10
#define NUM_CARS     (GRID_ROWS * GRID_COLUMNS)
#define CAR_SPACING  15
#define CAR_Y        -20.0f

/* Input_KeyDown keys used to steer the camera */
#define KEY_ORBIT_LEFT  2
#define KEY_ORBIT_RIGHT 3
#define KEY_ZOOM_IN     4
#define KEY_ZOOM_OUT    5

#define CAMERA_ORBIT_SPEED 0.075f /* radians per frame */
#define CAR_SPIN_SPEED     0.02f
#define CIRCLING_SPEED     0.01f

typedef struct Camera {
    u8 pad00[0x60];
    Vec position;   /* 0x60 */
    u8 pad6C[0x14];
    Vec forward;    /* 0x80 */
    f32 pad8C;
    Vec up;         /* 0x90 */
    f32 pad9C;
    Vec right;      /* 0xA0 */
} Camera;

/* A flat-shaded triangle as Gfx_Begin_GroupTriFlat hands them out. The first vertex's texture
   coordinate sits in the spare w slots of the first two positions. */
typedef struct GfxFlatTri {
    u32 color[4];   /* 0x00 r, g, b, a */
    f32 pos0[3];    /* 0x10 */
    f32 s0;         /* 0x1C */
    f32 pos1[3];    /* 0x20 */
    f32 t0;         /* 0x2C */
    f32 pos2[3];    /* 0x30 */
    f32 pad3C;
    f32 st1[2];     /* 0x40 */
    f32 st2[2];     /* 0x48 */
} GfxFlatTri;       /* 0x50 */

f32 g_cameraRange[2] = {60.0f};
u16 g_dirt[4];
void *pCar;
Camera *g_pCamera;
f32 g_cameraAngle;
f32 g_yaw;                      /* of the circling car */

/* pool_data makes these one block in .bss, reached through one base register */
static Vec4 g_carPos[NUM_CARS];
static f32 g_carYaw[NUM_CARS];
static f32 g_cameraTarget[4];      /* camera target */
static f32 g_flockPoint[4];

/* These name two of this file's own pool constants (2 pi and 0). The heartbeat reads them by
   name in three places: as plain literals MWCC puts the operands of the add and compares the
   other way round. */
extern u8 g_cameraManagerPause;
extern s32 g_debugDataFlag;
extern Vec g_jBasis;
extern f32 g_identity[16];

f64 sin(f64);
f64 cos(f64);
void *memcpy(void *dst, const void *src, u32 size);

void Geometry_Init(s32 clearAll);
void *Geometry_Get(char *name);
void Gfx_SetEnviroMapMode(s32 mode);
void Gfx_SetProjectionMatrix(f32 fov);
void Gfx_SetCameraMatrix(s32 pos, s32 forward, s32 up, s32 right);
void Gfx_SetWorldMatrix(s32 matrix);
void Gfx_StateTextureBlendMode(s32 mode);
u16 Gfx_LoadTexture(char *name);
void Gfx_FontManager_AddFont(u16 texture, s32 type, f32 charWidth, f32 charHeight, f32 spaceWidth);
void Gfx_SetDebugFont(void);
GfxFlatTri *Gfx_Begin_GroupTriFlat(u16 texture, s32 blendMode, s32 flags);
void Gfx_End_GroupTri(s32 numTris);
void Gfx_DrawGeometry(void *geometry, f32 *matrix);
void Gfx_GetRenderStats(s32 *stats);
void CameraManager_Init(void);
Camera *CameraManager_GetNewCamera(void);
void Camera_PrepareForRender(Camera *camera);
void ProcessManager_Render(s32 renderAll);
void ShowStats_StartFrame(void);
void ShowStats_BeginScene(void);
void ShowStats_EndScene(void);
void AccumulateVector(Vec *a, Vec *b, Vec *out, f32 scale);
void SetOrientation(f32 *matrix, f32 yaw, f32 pitch, f32 roll);

#pragma push
/* set explicitly: the grid loop is strength-reduced differently under the default -O4,p */
#pragma readonly_strings on
/* Sets up the camera, the car model, the processes, the debug font and a grid of randomly
   turned cars. */
s32 StateRenderTest_Init(void) {
    s32 row;
    s32 col;
    u16 fontTexture;
    f32 *lookAt;

    Geometry_Init(1);
    Gfx_SetEnviroMapMode(1);
    CameraManager_Init();
    g_pCamera = CameraManager_GetNewCamera();
    g_cameraManagerPause = 1;
    Gfx_SetProjectionMatrix(90.0f);
    Gfx_SetCameraMatrix(0, 0, 0, 0);
    Gfx_SetWorldMatrix(0);
    Gfx_StateTextureBlendMode(2);
    pCar = Geometry_Get("car");
    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", 0, TimeHandler_Heartbeat, 0, 0);
    ProcessManager_Add("Input", Input_Init, Input_Heartbeat, 0, 0);
    fontTexture = Gfx_LoadTexture("font36");
    Gfx_FontManager_AddFont(fontTexture, 1, 18.285f, 18.285f, 18.285f);
    Gfx_SetDebugFont();
    g_dirt[0] = Gfx_LoadTexture("dirt");
    for (row = 0; row < GRID_ROWS; row++) {
        for (col = 0; col < GRID_COLUMNS; col++) {
            g_carPos[row * GRID_COLUMNS + col].x = (f32)(col * CAR_SPACING) - 25.0f;
            g_carPos[row * GRID_COLUMNS + col].z = 60.0f + (f32)(row * CAR_SPACING);
            g_carYaw[row * GRID_COLUMNS + col] = RandomNumberGenerator_GetRandomFloat(0.0f, TWO_PI);
        }
    }
    lookAt = g_cameraTarget;
    g_cameraTarget[0] = 50.0f;
    lookAt[1] = CAR_Y;
    lookAt[2] = 120.0f;
    g_debugDataFlag = 100;
    return 1;
}
#pragma pop

/* Orbits and zooms the camera from the pad, turns the cars, then draws the ground (two
   triangles) and the cars. Always returns 1. */
s32 StateRenderTest_Heartbeat(void) {
    f32 matrix[16] __attribute__((aligned(16)));
    s32 stats[64];
    GfxFlatTri *tri;
    f32 mag;
    f32 groundY, minX, maxX, minZ, maxZ, texMin, texMax;
    s32 i;

    ShowStats_StartFrame();
    ProcessManager_Heartbeat(0);
    if (Input_KeyDown(0, KEY_ORBIT_LEFT) != 0) {
        g_cameraAngle -= CAMERA_ORBIT_SPEED;
        if (g_cameraAngle < 0.0f) {
            g_cameraAngle += TWO_PI;
        }
    }
    if (Input_KeyDown(0, KEY_ORBIT_RIGHT) != 0) {
        g_cameraAngle += CAMERA_ORBIT_SPEED;
        if (g_cameraAngle > TWO_PI) {
            g_cameraAngle -= TWO_PI;
        }
    }
    if (Input_KeyDown(0, KEY_ZOOM_IN) != 0 && g_cameraRange[0] > 1.0f) {
        g_cameraRange[0] -= 1.0f;
    }
    if (Input_KeyDown(0, KEY_ZOOM_OUT) != 0) {
        g_cameraRange[0] += 1.0f;
    }

    /* camera on a circle around the look-at point, looking at it with the world up */
    g_pCamera->position.y = 0.0f;
    g_pCamera->position.x = g_cameraRange[0] * (f32)sin(g_cameraAngle) + 50.0f;
    g_pCamera->position.z = g_cameraRange[0] * (f32)cos(g_cameraAngle) + 120.0f;
    PSVECSubtract((Vec *)g_cameraTarget, &g_pCamera->position, &g_pCamera->forward);
    mag = PSVECSquareMag(&g_pCamera->forward);
    if (mag) {
        PSVECNormalize(&g_pCamera->forward, &g_pCamera->forward);
    }
    AccumulateVector(&g_pCamera->forward, &g_jBasis, &g_pCamera->up, -g_pCamera->forward.y);
    mag = PSVECSquareMag(&g_pCamera->up);
    if (mag) {
        PSVECNormalize(&g_pCamera->up, &g_pCamera->up);
    }
    PSVECCrossProduct(&g_pCamera->up, &g_pCamera->forward, &g_pCamera->right);

    g_yaw += CIRCLING_SPEED;
    if (g_yaw > TWO_PI) {
        g_yaw -= TWO_PI;
    }
    g_flockPoint[1] = CAR_Y;
    g_flockPoint[0] = 150.0f * (f32)sin(g_yaw);
    g_flockPoint[2] = 150.0f * (f32)cos(g_yaw) + 150.0f;
    for (i = 0; i < NUM_CARS; i++) {
        g_carYaw[i] += CAR_SPIN_SPEED;
        if (g_carYaw[i] > TWO_PI) {
            g_carYaw[i] -= TWO_PI;
        }
    }

    Camera_PrepareForRender(g_pCamera);
    ShowStats_BeginScene();

    /* the ground: a dirt quad, tiled 4 times each way */
    tri = Gfx_Begin_GroupTriFlat(g_dirt[0], 0, 1);
    groundY = -21.75f;
    minX = -150.0f;
    maxX = 230.0f;
    minZ = -60.0f;
    maxZ = 300.0f;
    texMin = 0.0f;
    texMax = 4.0f;
    tri[0].color[0] = tri[0].color[1] = tri[0].color[2] = tri[0].color[3] = 128;
    tri[0].pos0[1] = tri[0].pos1[1] = tri[0].pos2[1] = groundY;
    tri[0].pos0[0] = tri[0].pos1[0] = minX;
    tri[0].pos2[0] = maxX;
    tri[0].pos0[2] = minZ;
    tri[0].pos1[2] = tri[0].pos2[2] = maxZ;
    tri[0].s0 = tri[0].t0 = tri[0].st1[1] = texMin;
    tri[0].st2[0] = tri[0].st1[0] = tri[0].st2[1] = texMax;
    tri[1].color[0] = tri[1].color[1] = tri[1].color[2] = tri[1].color[3] = 128;
    tri[1].pos0[1] = tri[1].pos1[1] = tri[1].pos2[1] = groundY;
    tri[1].pos0[0] = tri[1].pos1[0] = maxX;
    tri[1].pos2[0] = minX;
    tri[1].pos0[2] = maxZ;
    tri[1].pos1[2] = tri[1].pos2[2] = minZ;
    tri[1].s0 = tri[1].t0 = tri[1].st1[1] = texMax;
    tri[1].st1[0] = tri[1].st2[0] = tri[1].st2[1] = texMin;
    Gfx_End_GroupTri(2);

    for (i = 0; i < NUM_CARS; i++) {
        memcpy(matrix, g_identity, sizeof(matrix));
        SetOrientation(matrix, g_carYaw[i], 0.0f, 0.0f);
        matrix[12] = g_carPos[i].x;
        matrix[13] = CAR_Y;
        matrix[14] = g_carPos[i].z;
        Gfx_DrawGeometry(pCar, matrix);
    }
    /* the circling car faces along its path */
    memcpy(matrix, g_identity, sizeof(matrix));
    SetOrientation(matrix, HALF_PI + g_yaw, 0.0f, 0.0f);
    matrix[12] = g_flockPoint[0];
    matrix[13] = g_flockPoint[1];
    matrix[14] = g_flockPoint[2];
    Gfx_DrawGeometry(pCar, matrix);

    ProcessManager_Render(1);
    ShowStats_EndScene();
    Gfx_GetRenderStats(stats);
    return 1;
}

s32 StateRenderTest_Shutdown(void) {
    return 1;
}
