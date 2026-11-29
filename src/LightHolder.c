/* Light: the holder of dynamic lights. */

#include "common.h"

s32 RandomAdd_s32(s32, s32);
void ExtractF32Key(u8 *, u8 *, f32);
extern u32 g_iDeltaTimeMS;
extern f32 g_fDeltaTimeMS;
/* A light's definition: radius keys (F32KeyAnim) at 0x0C, colour keys (ColorKeyList) at 0x14. */
typedef struct LightType {
    s32 flags;      /* 0x0: byte 0 screen overlay on, byte 1 point light on, byte 3 overlay mode */
    s32 lifeMin;    /* 0x4: ms, 0 = lives until deleted */
    s32 lifeRange;  /* 0x8 */
    s32 radiusKeyCount; /* 0xC */
} LightType;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
s16 g_lightTextureIndex;
void Gfx_SetTextureWrapMode();
typedef struct LightInstance {
    u8 position[0x10];      /* 0x00: used when it has no owner */
    u8 colorKey[0x24];      /* 0x10: ColorKeyState (colorkey.h) */
    s32 color;              /* 0x34: ColorKeyState.color */
    u8 colorKeyIndex[0x4];  /* 0x38 */
    u8 colorKeyReset;       /* 0x3C */
    u8 pad3D[0x3];
    f32 radius;             /* 0x40: F32KeyState.out of the radius keys */
    u8 radiusKeyTail[0xC];  /* 0x44 */
    u8 radiusKeyReset;      /* 0x50 */
    u8 pad51[0xF];
    void *type;             /* 0x60: LightType, NULL = free slot */
    void *owner;            /* 0x64: thing the light follows (its position at +0x40) */
    u8 unk68[0x4];
    u32 lifetimeMS;
    u8 unk70[0x8];
    f32 timeScale;
    u8 unk7C[0x4];
} LightInstance;
LightInstance g_pLight[16];
extern f32 DistanceXYZ(f32 *, f32 *, f32 *);
void Gfx_RemovePointLights(void);
u32 CompareDistances(s32, void *, f32);
void Gfx_AddPointLight(s32 *, void *, f32);
void ExtractColorKey(u8 *, u8 *, f32);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void Gfx_GetCameraPosition(void *);


/* Clears the type of each of the 16 light slots so all are free. */
void LightHolder_Init(void) {
    g_pLight[0].type = NULL;
    g_pLight[1].type = NULL;
    g_pLight[2].type = NULL;
    g_pLight[3].type = NULL;
    g_pLight[4].type = NULL;
    g_pLight[5].type = NULL;
    g_pLight[6].type = NULL;
    g_pLight[7].type = NULL;
    g_pLight[8].type = NULL;
    g_pLight[9].type = NULL;
    g_pLight[10].type = NULL;
    g_pLight[11].type = NULL;
    g_pLight[12].type = NULL;
    g_pLight[13].type = NULL;
    g_pLight[14].type = NULL;
    g_pLight[15].type = NULL;
}

/* Selects the light texture and sets its wrap mode. */
void LightHolder_SetTexture(s32 textureIndex) {
    g_lightTextureIndex = textureIndex;
    Gfx_SetTextureWrapMode(textureIndex, 1);
}

/* Allocates a free slot in g_pLight, initializes its position, owner, and randomized lifetime/time-scale, and returns the slot index (or -1 if full). */
s32 LightHolder_Add(LightType *lightType, Vec4Words *position, void *owner) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (g_pLight[i].type == NULL) {
            g_pLight[i].type = lightType;
            *(Vec4Words *)&g_pLight[i].position = *position;
            g_pLight[i].owner = owner;
            g_pLight[i].lifetimeMS = RandomAdd_s32(lightType->lifeMin, lightType->lifeRange);
            g_pLight[i].timeScale = 1.0f;
            if ((u32)lightType->lifeMin != 0 && (u32)lightType->lifeRange != 0) {
                g_pLight[i].timeScale = 1.0f / ((f32)g_pLight[i].lifetimeMS / (f32)(u32)lightType->lifeMin);
            }
            g_pLight[i].radiusKeyReset = 1;
            g_pLight[i].colorKeyReset = 1;
            return i;
        }
    }
    return -1;
}

/* Frees a light slot by clearing its type; negative handles (no light) are ignored. */
void LightHolder_Delete(s32 lightIndex) {
    if (lightIndex >= 0) {
        g_pLight[lightIndex].type = NULL;
    }
}

void LightHolder_Render(void) {
    f32 distance;
    s32 overlayParam;
    f32 camPos[4] __attribute__((aligned(16)));
    u32 i;
    void *pos;

    /* Draw a screen overlay for each active point light that is within its radius of the camera. */
    Gfx_GetCameraPosition(camPos);
    for (i = 0; i < 0x10; i++) {
        LightInstance *light = &g_pLight[i];
        if (light->type != NULL) {
            if (light->owner != NULL) {
                pos = (u8 *)light->owner + 0x40;
            } else {
                pos = light;
            }
            if (((u8 *)light->type)[0] != 0) {
                DistanceXYZ(camPos, pos, &distance);
                if (distance <= light->radius) {
                    overlayParam = light->color;
                    Gfx_ScreenOverlay((u8 *)&overlayParam, ((u8 *)light->type)[3]);
                }
            }
        }
    }
}

void LightHolder_Heartbeat(void) {
    u32 i;
    u32 deltaMS = g_iDeltaTimeMS;
    /* Advances each live light: counts down its lifetime and, while it runs,
     * steps its colour and scale keyframes by this frame's time. A light whose
     * lifetime has run out is released by clearing its type. */
    for (i = 0; i < 16; i++) {
        LightInstance *light = &g_pLight[i];
        if (light->type != NULL) {
            if (light->lifetimeMS == 0 || light->lifetimeMS > deltaMS) {
                if (light->lifetimeMS != 0) {
                    light->lifetimeMS -= deltaMS;
                }
                ExtractColorKey((u8 *)light->type + 0x14, (u8 *)light + 0x10, g_fDeltaTimeMS * light->timeScale);
                ExtractF32Key((u8 *)light->type + 0xC, (u8 *)light + 0x40, g_fDeltaTimeMS * light->timeScale);
            } else {
                s32 idx = i;
                if (idx >= 0) {
                    g_pLight[idx].type = NULL;
                }
            }
        }
    }
}

/* Rebuilds the render-side point light list for the viewpoint: every active light in g_pLight that is on and not culled by CompareDistances is added to the list. */
void LightHolder_SetRenderState(s32 viewpoint) {
    s32 color;
    u32 i;
    void *pos;

    Gfx_RemovePointLights();
    for (i = 0; i < 0x10; i++) {
        LightInstance *light = &g_pLight[i];
        if (light->type != NULL && ((u8 *)light->type)[1] != 0) {
            if (light->owner != NULL) pos = (u8 *)light->owner + 0x40;
            else pos = light;
            if (CompareDistances(viewpoint, pos, light->radius) != 1) {
                color = light->color;
                Gfx_AddPointLight(&color, pos, light->radius);
            }
        }
    }
}
