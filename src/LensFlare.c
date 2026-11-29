/* LensFlare: lens flares drawn for bright light sources. */

#include "common.h"

typedef struct CoronaColor { u8 r, g, b, a; } CoronaColor;
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
void PSVECSubtract(s32, s32, void *);
void XformVec(void *, void *, void *);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
u8 g_pFlare[3072];
s32 g_activeFlares;
s32 g_LensFlareRayTest;
typedef struct FlareVec4 {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} FlareVec4;
u32 LensFlare_Add(u32 id, s32 owner, void *pos);
void Gfx_Add2DSprite(void *, u16, void *, s32, f32, f32);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
/* A thing's position (Thing.position at 0x40) for a flare that follows it. */
typedef struct LensFlareOwner { u8 pad00[0x40]; f32 position[4]; } LensFlareOwner;
typedef struct LensFlareEntry {
    u32 id;
    LensFlareOwner *follow; /* the thing it follows (LensFlare_Add's owner), NULL: fixed at pos */
    u8 pad8[8];
    FlareVec4 pos;
    s8 lensFlags; /* nonzero when the light is visible (last ray test missed) */
    u8 pad[15];
} LensFlareEntry;
typedef struct LensFlareLayer {
    CoronaColor color;
    f32 size;
    f32 offset; /* position along the line from screen centre through the light */
    u32 texture;
    u8 mode;
} LensFlareLayer;
typedef struct LensFlareOverlay {
    CoronaColor color;
    u8 mode;
    u8 pad5[3];
    f32 intensity;
} LensFlareOverlay;
typedef struct LensFlareDef {
    u32 layerCount;
    LensFlareLayer *layers;
    u8 testOcclusion;
    u8 hasOverlay;
    f32 fadeStart;
    f32 fadeEnd;
    LensFlareOverlay *overlay;
} LensFlareDef;

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Clears every flare slot and resets the active count and ray-test index. */
void LensFlare_Init(void) {
    s32 slot;

    for (slot = 0; slot < 0x40; slot++) {
        ((LensFlareEntry *)g_pFlare)[slot].id = 0;
    }
    g_activeFlares = 0;
    g_LensFlareRayTest = 1;
}

/* Adds a flare with the given id into the first free pool slot, copies pos into it when
 * given, and returns the slot index, or -1 when the pool is full. */
u32 LensFlare_Add(u32 id, s32 owner, void *pos) {
    u32 slot;

    if (id != 0) {
        for (slot = 0; slot < 0x40; slot++) {
            if (((LensFlareEntry *)g_pFlare)[slot].id == 0) {
                LensFlareEntry *flares = (LensFlareEntry *)g_pFlare;
                flares[slot].follow = (LensFlareOwner *)owner;
                flares[slot].id = id;
                flares[slot].lensFlags = 0;
                if (pos != NULL) {
                    flares[slot].pos = *(FlareVec4 *)pos;
                }
                break;
            }
        }
        if (slot != 0x40) {
            if (slot >= g_activeFlares) {
                g_activeFlares = slot + 1;
            }
            return slot;
        }
    }
    return -1;
}

void LensFlare_Delete(s32 flareIndex) {
    s32 slotIndex;

    /* Remove one lens flare and recompute the highest occupied slot. */
    if (flareIndex != -1) {
        g_activeFlares = 0;
        ((LensFlareEntry *)g_pFlare)[flareIndex].id = 0;
        for (slotIndex = 0; slotIndex < 64; slotIndex++) {
            if (((LensFlareEntry *)g_pFlare)[slotIndex].id != 0) {
                g_activeFlares = slotIndex + 1;
            }
        }
    }
}
void Gfx_GetCameraPosition(void *);
void Gfx_GetCameraVector(void *, void *, void *);
void Gfx_GetViewport(s32 *, s32 *, s32 *, s32 *);
static inline Vec4Words LensFlare_GetPosition(LensFlareEntry *flare) {
    if (flare->follow != NULL) return *(Vec4Words *)flare->follow->position;
    return *(Vec4Words *)&flare->pos;
}
static inline void LensFlare_ScaleColor(CoronaColor *c, u8 mode, f32 s) {
    u32 r, g, b;
    if (mode < 4) {
        r = c->r * s;
        g = c->g * s;
        b = c->b * s;
        if (r > 255) c->r = 255; else c->r = r;
        if (g > 255) c->g = 255; else c->g = g;
        if (b > 255) c->b = 255; else c->b = b;
    } else {
        r = c->a * s;
        if (r > 255) c->a = 255; else c->a = r;
    }
}
/* Projects every active lens flare to the screen, fades it by distance, occlusion-tests one
 * per frame with a ray cast, and queues its overlay tint and sprite layers. */
void LensFlare_Render(void) {
    f32 mtx[4][4];
    f32 dir[4] __attribute__((aligned(16)));
    Vec4Words pos __attribute__((aligned(16)));
    f32 spr[4] __attribute__((aligned(16)));
    f32 cam[4] __attribute__((aligned(16)));
    f32 v1[4] __attribute__((aligned(16)));
    f32 v2[4] __attribute__((aligned(16)));
    f32 v3[4] __attribute__((aligned(16)));
    CoronaColor col;
    f32 one;
    s32 vx;
    s32 vy;
    s32 w;
    s32 h;
    CoronaColor overlayColor;
    CoronaColor layerColor;
    f32 sx;
    f32 sy;
    f32 halfW;
    f32 halfH;
    f32 fade;
    u8 *slot;
    u32 i;
    u32 j;
    LensFlareLayer *layer;
    LensFlareDef *def;
    LensFlareOverlay *overlay;
    f32 *vec = (f32 *)&pos;

    Gfx_GetCameraPosition(cam);
    Gfx_GetCameraVector(v1, v2, v3);
    mtx[0][3] = 0.0f;
    mtx[1][3] = 0.0f;
    mtx[2][3] = 0.0f;
    mtx[3][0] = 0.0f; mtx[3][1] = 0.0f; mtx[3][2] = 0.0f; mtx[3][3] = 1.0f;
    mtx[0][0] = v3[0]; mtx[1][0] = v3[1]; mtx[2][0] = v3[2];
    mtx[0][1] = v2[0]; mtx[1][1] = v2[1]; mtx[2][1] = v2[2];
    mtx[0][2] = v1[0]; mtx[1][2] = v1[1]; mtx[2][2] = v1[2];
    Gfx_GetViewport(&vx, &vy, &w, &h);
    halfW = (f32)(w >> 1);
    halfH = (f32)(h >> 1);
    spr[2] = -1.0f;
    g_LensFlareRayTest++;
    if ((u32)g_LensFlareRayTest > g_activeFlares) {
        g_LensFlareRayTest = 0;
    }
    for (i = 0; i < g_activeFlares; i++) {
        slot = &g_pFlare[i * 0x30];
        if (*(u8 **)slot == NULL) {
            continue;
        }
        pos = LensFlare_GetPosition((LensFlareEntry *)slot);
        ((void (*)(void *, void *, void *))PSVECSubtract)(cam, &pos, dir);
        XformVec(mtx, dir, &pos);
        vec[2] *= -1.0f;
        if (!(vec[2] > 0.0f)) {
            continue;
        }
        sx = halfW + (-vec[0] * halfW) / vec[2];
        sy = halfH + (-vec[1] * halfH) / vec[2];
        if (sx < 0.0f || sx > (f32)w || sy < 0.0f || sy > (f32)h) {
            continue;
        }
        def = *(LensFlareDef **)slot;
        fade = 128.0f;
        if (vec[2] > def->fadeStart) {
            fade = fade - fade * ((vec[2] - def->fadeStart) / (def->fadeEnd - def->fadeStart));
        }
        if (fade <= 0.0f) {
            continue;
        }
        vx = (s32)(sx - halfW);
        vy = (s32)(sy - halfH);
        sy -= Sqrt((f32)(vx * vx + vy * vy));
        sy *= 1.0f / halfH;
        if (!(sy > 0.0f)) {
            continue;
        }
        if ((*(LensFlareDef **)slot)->testOcclusion != 0 && i == (u32)g_LensFlareRayTest) {
            one = 1.0f;
            if (RayHitsTerrainAndObjects(cam, dir, &one, 0)) {
                ((LensFlareEntry *)slot)->lensFlags = 0;
            } else {
                ((LensFlareEntry *)slot)->lensFlags = 1;
            }
        }
        if (((LensFlareEntry *)slot)->lensFlags == 0) {
            continue;
        }
        sy *= fade;
        if ((*(LensFlareDef **)slot)->hasOverlay != 0) {
            overlay = (*(LensFlareDef **)slot)->overlay;
            col = overlay->color;
            fade = sy * overlay->intensity / 128.0f;
            if (fade < 0.0f) {
                fade = 0.0f;
            }
            LensFlare_ScaleColor(&col, overlay->mode, fade);
            overlayColor = col;
            Gfx_ScreenOverlay((u8 *)&overlayColor, (*(LensFlareDef **)slot)->overlay->mode);
        }
        sy /= 128.0f;
        for (j = 0; j < (*(LensFlareDef **)slot)->layerCount; j++) {
            layer = (*(LensFlareDef **)slot)->layers + j;
            spr[0] = (f32)vx * layer->offset + halfW;
            spr[1] = (f32)vy * layer->offset + halfH;
            col = layer->color;
            LensFlare_ScaleColor(&col, (*(LensFlareDef **)slot)->layers[j].mode, sy);
            layerColor = col;
            ((void (*)(void *, u16, void *, f32, u8, f32))Gfx_Add2DSprite)(spr, layer->texture, &layerColor, layer->size, layer->mode, 0.0f);
        }
    }
}
