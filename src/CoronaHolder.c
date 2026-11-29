#include "common.h"
#include "GameSettings.h"
#include "TimeHandler.h"
#include "thing.h"
#include "colorkey.h"
#include "dolphin/mtx.h"
#include "gfx.h"

/* Coronas: glow sprites drawn over lights, faded in and out as they come into and out of view. */

#define MAX_CORONAS 64

/* What a level says a corona looks like. */
typedef struct CoronaDefinition {
    u8 kind;                    /* 0x00 sprite kind */
    u8 rotate;                  /* 0x01 nonzero: turns as it crosses the screen */
    u16 fadeDuration;           /* 0x02 ms */
    u8 limited;                 /* 0x04 nonzero: only drawn within distance (one player only) */
    u8 pad05[3];
    f32 distance;               /* 0x08 */
    f32 size;                   /* 0x0C */
    s32 rotation;               /* 0x10 degrees of turn across the screen, in quarters */
    u32 texture;                /* 0x14 */
    ColorKeyList colorKeys;     /* 0x18 colour over the fade */
    u32 lensFlareId;            /* 0x20 0: none */
} CoronaDefinition;

typedef struct Corona {
    CoronaDefinition *def;      /* 0x00 */
    u8 pad04[0xC];
    Vec4 position;              /* 0x10 */
    ColorKeyState colorState;   /* 0x20 */
    s32 lensFlareSlot;          /* 0x50 */
    u32 fadeTime;               /* 0x54 ms faded in */
    u8 visible;                 /* 0x58 not hidden behind anything */
    u8 pad59[7];
} Corona;                       /* 0x60 */

s32 g_coronaRayTest;            /* the corona whose visibility is checked this frame */
s32 g_totalCoronas;
Corona g_aCorona[MAX_CORONAS];

u32 LensFlare_Add(u32 id, s32 owner, Vec4 *pos);
void DistanceXYZ(f32 *a, f32 *b, f32 *dist);
s8 RayHitsTerrainAndObjects(f32 *origin, f32 *dir, f32 *t, void *hit);

void CoronaHolder_Init(void) {
    g_coronaRayTest = 0;
    g_totalCoronas = 0;
}

/* Adds a corona as def describes at pos, with its lens flare if it has one. Returns its index,
   or -1 if def is NULL or there is no room. */
u32 CoronaHolder_Add(CoronaDefinition *def, Vec4 *pos) {
    Corona *corona;
    s32 *flareSlot;

    if ((u32)g_totalCoronas >= MAX_CORONAS) {
        return -1;
    }
    if (def == NULL) {
        return -1;
    }

    /* stored through a byte offset: indexing the array here does not match */
    *(CoronaDefinition **)((u8 *)g_aCorona + g_totalCoronas * sizeof(Corona)) = def;
    corona = &g_aCorona[g_totalCoronas];
    corona->position = *pos;
    corona->lensFlareSlot = -1;
    corona->visible = 0;
    corona->fadeTime = 0;
    corona->colorState.reset = 1;
    flareSlot = &corona->lensFlareSlot;
    if (def->lensFlareId != 0) {
        *flareSlot = LensFlare_Add(def->lensFlareId, 0, pos);
    }
    return g_totalCoronas++;
}

/* Draws the coronas on screen as sprites. Each frame one of them is checked for whether
   anything is in the way. */
void CoronaHolder_Render(void) {
    f32 camPos[4] __attribute__((aligned(16)));
    f32 screen[4] __attribute__((aligned(16)));
    f32 toCorona[4] __attribute__((aligned(16)));
    f32 rayT;
    f32 dist;
    Corona *corona[2]; /* only [0] is used; a plain pointer does not match */
    u32 i;

    Gfx_GetCameraPosition(camPos);
    g_coronaRayTest++;
    if ((u32)g_coronaRayTest > (u32)g_totalCoronas) {
        g_coronaRayTest = 0;
    }
    for (corona[0] = g_aCorona, i = 0; i < (u32)g_totalCoronas; corona[0]++, i++) {
        Gfx_TransformVector(&corona[0]->position.x, screen);
        if (screen[2] <= 0.0f) {
            /* behind the camera */
            corona[0]->fadeTime = 0;
        } else if (screen[0] < -50.0f || screen[1] < -50.0f || screen[0] > 690.0f ||
                   screen[1] > 530.0f) {
            /* off screen */
            corona[0]->fadeTime = 0;
        } else {
            if (corona[0]->def->limited != 0 && GameSettings_GetNumOfPlayers() == 1) {
                DistanceXYZ(&corona[0]->position.x, camPos, &dist);
                if (dist > corona[0]->def->distance) {
                    continue;
                }
            }
            if (i == (u32)g_coronaRayTest) {
                PSVECSubtract((Vec *)&corona[0]->position, (Vec *)camPos, (Vec *)toCorona);
                rayT = 1.0f;
                if (RayHitsTerrainAndObjects(camPos, toCorona, &rayT, NULL) != 0) {
                    corona[0]->visible = 0;
                } else {
                    corona[0]->visible = 1;
                }
            }
            if (corona[0]->fadeTime != 0 && corona[0]->visible != 0) {
                CoronaDefinition *def = corona[0]->def;
                f32 rotation = 0.0f;
                if (def->rotate != 0) {
                    rotation = (screen[0] - 320.0f) *
                               (0.017453292f * (0.25f * -(f32)def->rotation));
                }
                Gfx_Add2DSprite(screen, corona[0]->def->texture, *(GXColor *)corona[0]->colorState.color, corona[0]->def->size, corona[0]->def->kind, rotation);
            }
        }
    }
}

/* Fades each corona in while it can be seen and out while it can't, and works out its colour. */
void CoronaHolder_Heartbeat(void) {
    Corona *corona[2]; /* [1] aliases [0] while fading out; two plain pointers do not match */
    u32 i;
    u32 dt = g_iDeltaTimeMS[0];

    for (corona[0] = g_aCorona, i = 0; i < (u32)g_totalCoronas; corona[0]++, i++) {
        if (corona[0]->visible != 0) {
            if (corona[0]->fadeTime < corona[0]->def->fadeDuration) {
                corona[0]->colorState.reset = 1;
                corona[0]->fadeTime = corona[0]->fadeTime + dt;
                ExtractColorKey(&corona[0]->def->colorKeys, &corona[0]->colorState, (f32)corona[0]->fadeTime);
            }
        } else if (corona[0]->fadeTime != 0) {
            corona[1] = corona[0];
            corona[0]->colorState.reset = 1;
            if (dt < corona[1]->fadeTime) {
                corona[1]->fadeTime = corona[1]->fadeTime - dt;
                ExtractColorKey(&corona[0]->def->colorKeys, &corona[0]->colorState, (f32)corona[0]->fadeTime);
            } else {
                corona[1]->fadeTime = 0;
            }
        }
    }
}
