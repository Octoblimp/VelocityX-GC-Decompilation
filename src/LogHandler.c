/* Log: the log handler (disabled in this build). */

#include "common.h"

typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
typedef struct LookerMat64B {
    f64 d[8];
} LookerMat64B;
void LogHandler_Destroy(void);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);


/* Stub: logging is disabled in the release build, so no handler is created. */
s32 LogHandler_Create() {
    return 0;
}

/* Log handler teardown: nothing to release, intentionally empty. */
void LogHandler_Destroy(void) {
}

typedef struct LookerPad {
    s8 lookX;
    s8 lookY;
    s8 strafeStick;
    s8 moveStick;
    char pad_04[0xC];
    u8 modifier;
    char pad_11[1];
    u8 backBtn;
    u8 leftBtn;
    u8 forwardBtn;
    u8 rightBtn;
    char pad_16[4];
    u8 fastBtn;
    char pad_1B[0x17];
    u8 action;
} LookerPad;

typedef struct LookerVTable {
    char pad_00[0x1C];
    void (*getCameraOrientationInfo)(void *self, u32 viewIndex, void *out);
} LookerVTable;

typedef struct LookerCameraInfo {
    char pad_00[0x14];
    f32 fov;                /* 0x14 */
    char pad_18[8];
    LookerMat64B transform; /* 0x20 */
    Vec4Words pos;          /* 0x60 */
    Vec4Words lookPos;      /* 0x70 */
    u32 flags;              /* 0x80 */
    u32 pointAddr;          /* 0x84 */
} LookerCameraInfo;

typedef struct Looker {
    f32 vel[3];
    char pad_0C[4];
    f32 right[3];
    char pad_1C[0x14];
    f32 forward[3];
    char pad_3C[4];
    f32 pos[3];
    char pad_4C[4];
    f32 quat[4];
    char pad_60[0x14];
    u32 flags;              /* 0x74 */
    char pad_78[8];
    s16 mode;               /* 0x80 */
    char pad_82[6];
    u8 slaves[4];           /* 0x88: ThingManagerList of its slaves */
    LookerVTable *vtable;
    char pad_90[4];
    LookerPad *pad;
    char pad_98[0x1C];
    f32 yaw;
    f32 pitch;
    struct Looker *target;
    char pad_C0[4];
    s32 targetIndex[2];     /* 0xC4 */
    f32 fov;
} Looker;

/* The world data's player start positions. */
typedef struct WorldStarts {
    u8 pad_00[8];
    u32 startCount;         /* 0x08 */
    Vec4Words *starts;      /* 0x0C: first entry is the free-look start */
} WorldStarts;
