#include "LightManager.h"
#include "gfx.h"
#include "thing.h"

/* Lighting for things: each thing gets an ambient and a parallel light colour, worked out
   from the light volumes it is inside and the world's directional lights. The result is
   cached per thing and only recalculated every few frames, fading towards the new value
   in between. */

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

#define MAX_LIT_THINGS        0x400
#define MAX_DIRECTIONAL       6
#define WORLD_OBJ_LIGHTVOLUME 6
#define CACHE_FOREVER         ((u32)-1) /* never recalculated unless marked dirty */

/* Per-thing lighting state. */
typedef struct ThingLightCache {
    u32 period;            /* 0x00 frames between recalculations */
    u32 tick;              /* 0x04 */
    Thing *thing;          /* 0x08 */
    GXColor parallel;      /* 0x0C */
    GXColor parallelTarget; /* 0x10 */
    GXColor parallelStep;  /* 0x14 */
    GXColor ambient;       /* 0x18 */
    GXColor ambientTarget; /* 0x1C */
    GXColor ambientStep;   /* 0x20 */
    s8 dirty;              /* 0x24 */
} ThingLightCache;         /* 0x28 */

void *memset(void *dst, int c, u32 n);
f32 PSVECDotProduct(const void *a, const void *b);
s32 VertexColorSeqManager_GetLightIndex(VertexColorSeq *seq);
void VertexColorSeqManager_GetLightColor(u32 index, GXColor *color);
s32 VolumeManager_GetVolumeCellIndex(f32 *point);
u32 VolumeManager_GetNumVolumesOfTypeByCell(s32 type, s32 cell);
LightVolume *VolumeManager_GetVolumeTypeByIndexByCell(s32 type, u32 index, s32 cell);
s8 IsPointWithinVolume(f32 *point, LightVolume *volume, f32 *distance);
void LightHolder_SetRenderState(f32 *point);

extern u8 g_carAVTable[];

ThingLightCache g_ThingLightingData[MAX_LIT_THINGS];
Light *g_directionalLights[MAX_DIRECTIONAL];
GXColor g_ambientColor[2];
s8 g_bLightVolumesExist;
u32 g_numDirectionalLights;
u32 g_numThingsToLight;

/* Collects the directional lights and the sum of the ambient lights from the world's
   light volumes. */
void LightManager_Initialize(void) {
    u32 i;
    u32 ambientR, ambientG, ambientB;
    LightVolume *object;
    Light *light;
    u8 clamped;

    ambientR = 0;
    ambientG = 0;
    ambientB = 0;
    g_numDirectionalLights = 0;
    g_numThingsToLight = 0;
    g_bLightVolumesExist = 0;
    memset(g_ThingLightingData, 0, sizeof(g_ThingLightingData));

    for (i = 0; i < g_worldData[0]->numObjects; i++) {
        object = &g_worldData[0]->objects[i];
        if (object->type == WORLD_OBJ_LIGHTVOLUME) {
            light = object->light;
            g_bLightVolumesExist = 1;
            if (light->type == LIGHT_DIRECTIONAL) {
                g_directionalLights[g_numDirectionalLights++] = light;
            } else if (light->type == LIGHT_AMBIENT) {
                ambientR += light->color[0];
                ambientG += light->color[1];
                ambientB += light->color[2];
            } else if (light->type == LIGHT_COLORSEQ) {
                light->colorSeq =
                    VertexColorSeqManager_GetLightIndex(&g_worldData[0]->colorSeqs[light->colorSeq]);
            }
        }
    }

    clamped = 0xFF;
    if (ambientR <= 0xFF) {
        clamped = ambientR;
    }
    g_ambientColor[0].r = clamped;
    if (ambientG > 0xFF) {
        g_ambientColor[0].g = 0xFF;
    } else {
        g_ambientColor[0].g = ambientG;
    }
    if (ambientB > 0xFF) {
        g_ambientColor[0].b = 0xFF;
    } else {
        g_ambientColor[0].b = ambientB;
    }
}

/* Gives a thing a slot in the light cache. Returns 0 if the cache is full. */
static inline s8 LightManager_CacheThing(Thing *thing, u32 period) {
    static u32 offsetCount; /* staggers the recalculations of newly cached things */
    u32 index = thing->lightIndex;

    if (g_numThingsToLight >= MAX_LIT_THINGS) {
        thing->lightIndex = -1;
        return 0;
    }
    if (index < g_numThingsToLight && g_ThingLightingData[index].thing == thing) {
        g_ThingLightingData[index].dirty = 1;
        return 1;
    }
    index = g_numThingsToLight;
    g_ThingLightingData[index].thing = thing;
    g_ThingLightingData[index].period = period;
    g_ThingLightingData[index].tick = offsetCount % period;
    g_ThingLightingData[index].dirty = 1;
    thing->lightIndex = index;
    g_numThingsToLight++;
    offsetCount += 5;
    if (offsetCount == (u32)-1) {
        offsetCount = 0;
    }
    return 1;
}

static inline void LightManager_StoreRGB(GXColor *dst, f32 r, f32 g, f32 b) {
    if (r < 0.0f) dst->r = 0;
    else if (r > 255.0f) dst->r = 255;
    else dst->r = (s32)r;
    if (g < 0.0f) dst->g = 0;
    else if (g > 255.0f) dst->g = 255;
    else dst->g = (s32)g;
    if (b < 0.0f) dst->b = 0;
    else if (b > 255.0f) dst->b = 255;
    else dst->b = (s32)b;
}

/* The per-frame step that takes cur to target in *period frames. */
static inline void LightManager_CalcStep(GXColor *cur, GXColor *target, GXColor *step, u32 *period) {
    if ((u32)cur->r > (u32)target->r) step->r = (cur->r - target->r) / *period;
    else step->r = (target->r - cur->r) / *period;
    if ((u32)cur->g > (u32)target->g) step->g = (cur->g - target->g) / *period;
    else step->g = (target->g - cur->g) / *period;
    if ((u32)cur->b > (u32)target->b) step->b = (cur->b - target->b) / *period;
    else step->b = (target->b - cur->b) / *period;
}

static inline void LightManager_Step(GXColor *cur, GXColor *target, GXColor *step) {
    if ((u32)cur->r < (u32)target->r) cur->r += step->r;
    else cur->r -= step->r;
    if ((u32)cur->g < (u32)target->g) cur->g += step->g;
    else cur->g -= step->g;
    if ((u32)cur->b < (u32)target->b) cur->b += step->b;
    else cur->b -= step->b;
}

#define COLOR_EQUAL(a, b) (*(u32 *)&(a) == *(u32 *)&(b))

#pragma push
#pragma opt_loop_invariants off
/* Sets the renderer's ambient and parallel light colours for a thing about to be drawn. */
void LightManager_LightThing(Thing *thing) {
    s8 added = 0;
    s8 cached = 1;
    ThingLightCache *entry = NULL;
    GXColor localAmbient;
    GXColor localParallel;
    GXColor ambient;
    GXColor parallel;
    u32 count, i;
    s32 cell;
    LightVolume *volume;
    Light *light;
    f32 r, g, b, weight, distance;
    GXColor seqColor, seqColor2;
    Vec4 axis __attribute__((aligned(16)));

    if (!g_bLightVolumesExist || g_worldData[0] == NULL || g_worldData[0]->bounds == NULL) {
        ambient.r = 0xFF;
        ambient.g = 0xFF;
        ambient.b = 0xFF;
        parallel.r = 0xFF;
        parallel.g = 0xFF;
        parallel.b = 0xFF;
        Gfx_SetAmbientColor(ambient);
        Gfx_SetParallelLight(parallel, NULL);
        return;
    }

    *(u32 *)&localAmbient = 0;
    *(u32 *)&localParallel = 0;
    if (thing->lightIndex >= g_numThingsToLight ||
        g_ThingLightingData[thing->lightIndex].thing != thing) {
        /* cars are relit every 10 frames */
        if (thing->vtable == g_carAVTable) {
            cached = LightManager_CacheThing(thing, 10);
        } else {
            cached = LightManager_CacheThing(thing, CACHE_FOREVER);
        }
        added = 1;
    }
    if (cached) {
        entry = &g_ThingLightingData[thing->lightIndex];
    }

    if (added || entry->dirty || entry->tick == entry->period) {
        cell = VolumeManager_GetVolumeCellIndex(thing->position);
        count = VolumeManager_GetNumVolumesOfTypeByCell(WORLD_OBJ_LIGHTVOLUME, cell);
        r = g_ambientColor[0].r;
        g = g_ambientColor[0].g;
        b = g_ambientColor[0].b;
        entry->dirty = 0;
        if (entry->tick == entry->period) {
            entry->tick = 0;
        }

        /* parallel colour: the ambient lights plus the volumes the thing is in */
        for (i = 0; i < count; ++i) {
            volume = VolumeManager_GetVolumeTypeByIndexByCell(WORLD_OBJ_LIGHTVOLUME, i, cell);
            if (IsPointWithinVolume(thing->position, volume, &distance)) {
                light = volume->light;
                if (volume->falloff == 0 || distance < volume->innerRadius) {
                    if (light->type == LIGHT_COLORSEQ) {
                        VertexColorSeqManager_GetLightColor(light->colorSeq, &seqColor);
                        r += seqColor.r;
                        g += seqColor.g;
                        b += seqColor.b;
                    } else if (light->subtract) {
                        r -= light->color[0];
                        g -= light->color[1];
                        b -= light->color[2];
                    } else {
                        r += light->color[0];
                        g += light->color[1];
                        b += light->color[2];
                    }
                } else {
                    weight = 1.0f - (distance - volume->innerRadius) /
                                        (volume->outerRadius - volume->innerRadius);
                    if (light->type == LIGHT_COLORSEQ) {
                        VertexColorSeqManager_GetLightColor(light->colorSeq, &seqColor2);
                        r += weight * seqColor2.r;
                        g += weight * seqColor2.g;
                        b += weight * seqColor2.b;
                    } else if (light->subtract) {
                        r -= weight * light->color[0];
                        g -= weight * light->color[1];
                        b -= weight * light->color[2];
                    } else {
                        r += weight * light->color[0];
                        g += weight * light->color[1];
                        b += weight * light->color[2];
                    }
                }
            }
        }
        if (cached) {
            if (entry->period != CACHE_FOREVER && entry->period != 1) {
                LightManager_StoreRGB(&entry->parallelTarget, r, g, b);
                LightManager_CalcStep(&entry->parallel, &entry->parallelTarget, &entry->parallelStep,
                                      &entry->period);
            } else {
                LightManager_StoreRGB(&entry->parallel, r, g, b);
            }
        } else {
            LightManager_StoreRGB(&localParallel, r, g, b);
        }

        /* ambient colour: a base of 100 plus the directional lights facing the thing */
        r = 100.0f;
        b = r;
        g = r;
        for (i = 0; i < g_numDirectionalLights; ++i) {
            axis = *(Vec4 *)thing->axes[2];
            weight = PSVECDotProduct(g_directionalLights[i], &axis);
            if (!(weight <= 0.0f)) {
                r += weight * g_directionalLights[i]->color[0];
                g += weight * g_directionalLights[i]->color[1];
                b += weight * g_directionalLights[i]->color[2];
            }
        }
        if (cached) {
            if (entry->period != CACHE_FOREVER && entry->period != 1) {
                LightManager_StoreRGB(&entry->ambientTarget, r, g, b);
                LightManager_CalcStep(&entry->ambient, &entry->ambientTarget, &entry->ambientStep,
                                      &entry->period);
            } else {
                LightManager_StoreRGB(&entry->ambient, r, g, b);
            }
        } else {
            LightManager_StoreRGB(&localAmbient, r, g, b);
        }
    } else if (cached) {
        entry->tick++;
    }

    /* fade towards the targets, arriving on the last tick */
    if (cached) {
        u32 period = entry->period;

        if (period != CACHE_FOREVER && period != 1) {
            if (!COLOR_EQUAL(entry->parallel, entry->parallelTarget)) {
                if (entry->tick == period) {
                    entry->parallel = entry->parallelTarget;
                } else {
                    LightManager_Step(&entry->parallel, &entry->parallelTarget, &entry->parallelStep);
                }
            }
            if (!COLOR_EQUAL(entry->ambient, entry->ambientTarget)) {
                if (entry->tick == entry->period) {
                    entry->ambient = entry->ambientTarget;
                } else {
                    LightManager_Step(&entry->ambient, &entry->ambientTarget, &entry->ambientStep);
                }
            }
        }
    }

    if (cached) {
        Gfx_SetAmbientColor(entry->ambient);
        Gfx_SetParallelLight(entry->parallel, NULL);
        LightHolder_SetRenderState(thing->position);
    } else {
        Gfx_SetAmbientColor(localAmbient);
        Gfx_SetParallelLight(localParallel, NULL);
        LightHolder_SetRenderState(thing->position);
    }
}
#pragma pop
