/* Screen flashes: full-screen colour overlays played from key frames. */

#include "common.h"
#include "colorkey.h"
#include "TimeHandler.h"
#include "gfx.h"

/* A word-wise copy of a 4-float vector (moved with lwz/stw, not lfs/stfs). */
typedef struct Vec4Words {
    u32 x, y, z, w;
} Vec4Words;

#define MAX_FLASHES 16
#define FLASH_OVERLAY_ALPHA_ONLY 5 /* the intensity scales only the alpha */

/* Point keyframe playback state (ExtractPointKey). */
typedef struct PointKeyState {
    f32 x, y, dx, dy, time;
    u16 key, prevKey;
    u8 reset;               /* 0x18 */
    u8 pad19[3];
} PointKeyState;            /* 0x1C */

/* How a flash looks. */
typedef struct FlashOverlay {
    u8 mode;                /* 0x00 overlay blend mode, FLASH_OVERLAY_ALPHA_ONLY */
    u8 pad01[3];
    ColorKeyList colorKeys; /* 0x04 */
} FlashOverlay;

/* A flash effect's script. */
typedef struct FlashEffect {
    u8 pad00;
    u8 visible;             /* 0x01 */
    u8 pad02[0xA];
    s32 duration;           /* 0x0C ms, 0 = until removed */
    u8 pad10[0x10];
    FlashOverlay *overlay;  /* 0x20 */
    u8 pad24[8];
    u8 pointKeys[4];        /* 0x2C */
} FlashEffect;

typedef struct FlashSlot {
    Vec4Words origin;       /* 0x00 */
    ColorKeyState color;    /* 0x10 the overlay colour (color.color) */
    PointKeyState point;    /* 0x40 */
    FlashEffect *effect;    /* 0x5C NULL: the slot is free */
    s32 param;              /* 0x60 */
    u8 pad64[4];
    u32 timeLeft;           /* 0x68 ms, 0 = no limit */
    u8 pad6C[8];
    f32 intensity;          /* 0x74 */
    u8 pad78[8];
} FlashSlot;                /* 0x80 */

extern FlashSlot g_pFlash[MAX_FLASHES];

void ExtractPointKey(void *keys, PointKeyState *state, f32 dt);
void Gfx_ScreenOverlay(void *color, u8 mode);

void FlashHolder_Init(void) {
    s32 none = 0;

    g_pFlash[0].effect = (FlashEffect *)none;
    g_pFlash[1].effect = (FlashEffect *)none;
    g_pFlash[2].effect = (FlashEffect *)none;
    g_pFlash[3].effect = (FlashEffect *)none;
    g_pFlash[4].effect = (FlashEffect *)none;
    g_pFlash[5].effect = (FlashEffect *)none;
    g_pFlash[6].effect = (FlashEffect *)none;
    g_pFlash[7].effect = (FlashEffect *)none;
    g_pFlash[8].effect = (FlashEffect *)none;
    g_pFlash[9].effect = (FlashEffect *)none;
    g_pFlash[10].effect = (FlashEffect *)none;
    g_pFlash[11].effect = (FlashEffect *)none;
    g_pFlash[12].effect = (FlashEffect *)none;
    g_pFlash[13].effect = (FlashEffect *)none;
    g_pFlash[14].effect = (FlashEffect *)none;
    g_pFlash[15].effect = (FlashEffect *)none;
}

/* Starts a flash in the first free slot; returns the slot, or -1 when all are in use. */
s32 FlashHolder_Add(FlashEffect *effect, Vec4Words *origin, s32 param, f32 intensity) {
    FlashSlot *flash;
    FlashSlot *p = g_pFlash;
    s32 i;

    for (i = 0; i < MAX_FLASHES; p++, i++) {
        if (p->effect == NULL) {
            flash = &g_pFlash[i];
            flash->effect = effect;
            flash->origin = *origin;
            flash->param = param;
            flash->timeLeft = effect->duration;
            flash->color.reset = 1;
            flash->point.reset = 1;
            flash->intensity = intensity;
            return i;
        }
    }
    return -1;
}

/* Frees a flash's slot. */
static inline void FlashHolder_Remove(s32 index) {
    if (index >= 0) {
        g_pFlash[index].effect = NULL;
    }
}

/* Plays each flash's colour and point keys, scales its colour by its intensity and frees it
   when its time is up. */
void FlashHolder_Heartbeat(void) {
    u32 i;
    u32 dt;
    FlashSlot *flash;

    dt = g_iDeltaTimeMS[0];
    for (i = 0; i < MAX_FLASHES; i++) {
        flash = &g_pFlash[i];
        if (flash->effect != NULL) {
            if (flash->timeLeft == 0 || flash->timeLeft > dt) {
                if (flash->timeLeft != 0) {
                    flash->timeLeft -= dt;
                }
                ExtractColorKey(&flash->effect->overlay->colorKeys, &flash->color, g_fDeltaTimeMS);
                ExtractPointKey(flash->effect->pointKeys, &flash->point, g_fDeltaTimeMS);
                if (flash->effect->overlay->mode == FLASH_OVERLAY_ALPHA_ONLY) {
                    flash->color.color[3] = (u8)(s32)((f32)flash->color.color[3] * flash->intensity);
                } else {
                    flash->color.color[0] = (u8)(s32)((f32)flash->color.color[0] * flash->intensity);
                    flash->color.color[1] = (u8)(s32)((f32)flash->color.color[1] * flash->intensity);
                    flash->color.color[2] = (u8)(s32)((f32)flash->color.color[2] * flash->intensity);
                }
            } else {
                FlashHolder_Remove(i);
            }
        }
    }
}

/* Draws each visible flash as a full-screen overlay. */
void FlashHolder_Render(void) {
    u32 color;
    f32 cameraPos[4] __attribute__((aligned(16)));
    u32 i;

    Gfx_GetCameraPosition(cameraPos); /* not used */
    for (i = 0; i < MAX_FLASHES; i++) {
        FlashEffect *effect = g_pFlash[i].effect;
        if (effect != NULL && effect->visible != 0) {
            color = *(u32 *)g_pFlash[i].color.color;
            Gfx_ScreenOverlay(&color, effect->overlay->mode);
        }
    }
}

/* .bss */
FlashSlot g_pFlash[MAX_FLASHES];
