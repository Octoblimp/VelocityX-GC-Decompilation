/* The camera manager's cameras (g_cameraManager). */
#ifndef CAMERA_H
#define CAMERA_H

#include "common.h"

/* One camera of the camera manager (four slots, 0x190 bytes each). */
typedef struct Camera {
    struct Player *player;  /* 0x00: player it follows */
    u8 pad04[0xC];
    union {
        f32 mtx[4][4];      /* 0x10: view matrix */
        struct {
            f32 rows[3][4];
            f32 lookAt[4];  /* 0x40: row 3, the look-at point */
        };
    };
    u8 pad50[0x10];
    f32 pos[4];             /* 0x60 */
    f32 vel[4];             /* 0x70 */
    f32 fwd[4];             /* 0x80 */
    f32 up[4];              /* 0x90 */
    f32 right[4];           /* 0xA0 */
    u8 padB0[4];
    u32 *params;            /* 0xB4: current mode parameters (g_triggerAction_params_default = follow the player) */
    f32 angle;              /* 0xB8: wobble angle; also the time in the current mode */
    f32 trim;               /* 0xBC: how far GetTrimmedCameraPos pulled the camera in */
    f32 unkC0[4];           /* 0xC0 */
    f32 unkD0[4];           /* 0xD0 */
    f32 lookDir[4];         /* 0xE0: wanted look direction (car velocity plus lead) */
    u8 padF0[0x10];
    s32 unk100;             /* 0x100 */
    u8 pad104[0xC];
    f32 look[4];            /* 0x110: look direction, sprung towards lookDir */
    f32 lookVel[4];         /* 0x120 */
    f32 springUp[4];        /* 0x130: up vector sprung towards the car */
    f32 springUpSpin[4];    /* 0x140 */
    f32 springRoll[4];      /* 0x150: second sprung up vector */
    f32 springRollSpin[4];  /* 0x160 */
    u8 pad170[0xC];
    s32 noLeadTimer;        /* 0x17C: ms the look-ahead stays off after the car tips over */
    struct PhysicalObject *obj; /* 0x180: thing that carries the camera (its position follows the camera) */
    u8 pad184[0xC];
} Camera;                   /* 0x190 */
#define CAMERA_MAX 4

/* g_cameraManager (CameraManager.c declares it as raw bytes for its own offset walks). */
typedef struct CameraManager {
    Camera cameras[CAMERA_MAX]; /* 0x000 */
    u8 numCameras;              /* 0x640 */
} CameraManager;

#endif
