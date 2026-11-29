/* Volumes: the level's trigger and force volumes, and the reverb and fog levels they set. */

#include "common.h"
#include "world.h"

void VolumeManager_Create(void);
void VolumeManager_SetFogLevel(void *);
void VolumeManager_SetReverbLevel(void *);
void PSVECSubtract();
f32 PSVECSquareMag(f32 *);
void SetReverb();
void Gfx_SetFog(s32 *, s32, f32, f32);
s8 BSPN0_CollideWithVector(s32, void *);
/* Definition order matters: .sdata keeps the order below, .sbss is laid out last-defined first. */
u8 g_bReset = 1;               /* set on world load: reapply the defaults */
extern VolumeGrid *g_VolumeHolder; /* the current world's volume grid, NULL when none (defined at the end) */

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

/* Initializes the volume manager by clearing the volume holder. */
void VolumeManager_Create(void) {
    g_VolumeHolder = 0;
}

/* Clears the volume holder and turns off both reverb channels. */
void VolumeManager_Release(void) {
    u32 pad[2];
    g_VolumeHolder = 0;
    SetReverb(0, 0, 0, 0);
    SetReverb(1, 0, 0, 0);
}

/* Clears the volume holder, resets both reverb channels, then caches the world's volume grid and flags a reset. */
void VolumeManager_Initialize(void) {
    u32 pad[4];
    g_VolumeHolder = 0;
    SetReverb(0, 0, 0, 0);
    SetReverb(1, 0, 0, 0);
    g_VolumeHolder = g_worldData[0]->volumeGrid;
    g_bReset = 1;
}

/* Returns the volume cell index for a world position, or 0 if there is no grid or the position is outside it. */
s32 VolumeManager_GetVolumeCellIndex(f32 *pos) {
    s32 x, y, z;
    s32 *cells;
    if ((u32)g_VolumeHolder == 0) return 0;
    x = (s32)((pos[0] - g_VolumeHolder->origin[0]) / g_VolumeHolder->cellSize[0]);
    y = (s32)((pos[1] - g_VolumeHolder->origin[1]) / g_VolumeHolder->cellSize[1]);
    z = (s32)((pos[2] - g_VolumeHolder->origin[2]) / g_VolumeHolder->cellSize[2]);
    if (x < 0 || x >= g_VolumeHolder->count[0]) return 0;
    if (y < 0 || y >= g_VolumeHolder->count[1]) return 0;
    if (z < 0 || z >= g_VolumeHolder->count[2]) return 0;
    cells = g_VolumeHolder->cellIndex;
    return cells[(y * g_VolumeHolder->count[0]) * g_VolumeHolder->count[2] + z * g_VolumeHolder->count[0] + x];
}

/* Counts the volumes in the current world whose type equals `type`. */
s32 VolumeManager_GetNumVolumesOfType(u32 type) {
    s32 count = 0;
    u32 i;
    for (i = 0; i < g_worldData[0]->numObjects; i++) {
        if (g_worldData[0]->objects[i].type == type) count++;
    }
    return count;
}

/* Returns the nth (by skip count) volume record whose type matches, or NULL. */
void *VolumeManager_GetVolumeTypeByIndex(u32 type, u32 n) {
    WorldVolume *recs;
    u32 off;
    World *world;
    u32 i = 0;
    world = *(World **)g_worldData; /* not g_worldData[0]: that form loses the @l fold */
    off = 0;
    for (; i < world->numObjects; i++) {
        recs = world->objects;
        /* off walks the table in bytes */
        if (type == ((WorldVolume *)((u8 *)recs + off))->type) {
            if (n == 0) return &recs[i];
            n--;
        }
        off += sizeof(WorldVolume);
    }
    return 0;
}

/* Returns the volume count of `type` stored for grid cell `cell` (0 if no volume grid is loaded). */
s32 VolumeManager_GetNumVolumesOfTypeByCell(s32 type, s32 cell) {
    VolumeGrid *holder = g_VolumeHolder;
    if (holder != NULL) {
        return holder->cells[cell].types[type].count;
    }
    return 0;
}

/* Returns the volume at slot `index` of the `type` list of grid cell `cell`. */
u32 VolumeManager_GetVolumeTypeByIndexByCell(s32 type, s32 index, s32 cell) {
    return (u32)g_VolumeHolder->cells[cell].types[type].list[index];
}

/* Tests whether a point lies inside a trigger volume: shape BSP uses the BSP tree, shape sphere
   compares squared distance to the centre with radiusSq (and returns that distance in outDistSq). */
s8 IsPointWithinVolume(s32 point, u8 *volumePtr, f32 *outDistSq) {
    WorldVolume *volume = (WorldVolume *)volumePtr;
    f32 delta[4] __attribute__((aligned(16)));
    switch (volume->shape) {
    case VOLUME_SHAPE_BSP:
        return BSPN0_CollideWithVector(volume->bspNode, (void *)point);
    case VOLUME_SHAPE_SPHERE:
        PSVECSubtract(point, (s32)volume->center, delta);
        *outDistSq = PSVECSquareMag(delta);
        return *outDistSq < volume->radiusSq;
    }
    return 0;
}

/* VolumeManager_GetVolumeCellIndex, inlined into the lookups below. */
static inline u32 VolumeHolder_GetCellIndex(f32 *p) {
    s32 xi, yi, zi;
    VolumeGrid *holder = g_VolumeHolder;
    if (holder == NULL) return 0;
    xi = (s32)((p[0] - holder->origin[0]) / holder->cellSize[0]);
    yi = (s32)((p[1] - holder->origin[1]) / holder->cellSize[1]);
    zi = (s32)((p[2] - holder->origin[2]) / holder->cellSize[2]);
    if (xi < 0 || xi >= holder->count[0]) return 0;
    if (yi < 0 || yi >= holder->count[1]) return 0;
    if (zi < 0 || zi >= holder->count[2]) return 0;
    return holder->cellIndex[zi * holder->count[0] + holder->count[2] * (yi * holder->count[0]) + xi];
}

/* The lists below are walked as (cell byte offset + &cells->types[t].list), then a byte offset into the list. */
#define VOLUME_LIST_AT(cellOffset, base, offset) \
    (*(WorldVolume **)(*(u8 **)((u8 *)(cellOffset) + (base)) + (offset)))

#pragma push
#pragma opt_propagation off
/* Returns the first force volume of the point's grid cell that contains the point, or NULL. */
void *IsPointWithinForceBox(void *point) {
    VolumeGrid *holder = g_VolumeHolder;
    u32 cellIdx;
    u32 count;
    WorldVolume *vol;
    u32 offset;
    u32 cellOffset;
    u32 i;
    s8 inside;
    f32 diff[3];
    f32 pad;

    cellIdx = VolumeHolder_GetCellIndex((f32 *)point);
    count = (holder != NULL) ? holder->cells[cellIdx].types[VOLUME_TYPE_FORCE].count : 0;
    cellOffset = cellIdx * sizeof(VolumeCell);
    i = 0;
    offset = 0;
    while (i < count) {
        u32 base = (u32)&g_VolumeHolder->cells->types[VOLUME_TYPE_FORCE].list;
        vol = VOLUME_LIST_AT(cellOffset, base, offset);
        switch (vol->shape) {
        case VOLUME_SHAPE_BSP:
            inside = BSPN0_CollideWithVector(vol->bspNode, point);
            break;
        case VOLUME_SHAPE_SPHERE:
            PSVECSubtract((s32)point, (s32)vol->center, diff);
            if (PSVECSquareMag(diff) < vol->radiusSq) {
                inside = 1;
            } else {
                inside = 0;
            }
            break;
        default:
            inside = 0;
            break;
        }
        if (inside) {
            return vol;
        }
        offset += 4;
        i++;
    }
    return 0;
}
/* Sets the reverb for the listener position: uses the reverb parameters of the
   first volume containing the point, otherwise the world's default reverb. */
void VolumeManager_SetReverbLevel(void *point) {
    static u16 sfx_volume = 0xFFFF;   /* reverb channel 1 level, as last set */
    static u16 sfx_feedback = 0xFFFF;   /* reverb channel 1 param */
    static u16 music_volume = 0xFFFF;   /* reverb channel 0 level */
    static u16 music_feedback = 0xFFFF;   /* reverb channel 0 param */
    WorldInfo *info = g_worldData[0]->info;
    s32 defaultLevel = (s32)(32767.0f * info->reverbLevel);
    s32 defaultParam = (s32)(32767.0f * info->reverbParam);
    s32 wetLevel = (s32)info->reverbWet;
    VolumeReverb *par;
    VolumeGrid *holder = g_VolumeHolder;
    u32 idx;
    u32 count;
    WorldVolume *ent;
    u32 offset;
    u32 cell;
    u32 i;
    s8 hit;
    f32 d[3];

    idx = VolumeHolder_GetCellIndex((f32 *)point);
    if (holder != NULL) {
        count = holder->cells[idx].types[VOLUME_TYPE_REVERB].count;
    } else {
        count = 0;
    }
    cell = idx * sizeof(VolumeCell);
    i = 0;
    offset = 0;
    while (i < count) {
        u32 base = (u32)&g_VolumeHolder->cells->types[VOLUME_TYPE_REVERB].list;
        ent = VOLUME_LIST_AT(cell, base, offset);
        switch (ent->shape) {
        case VOLUME_SHAPE_BSP:
            hit = BSPN0_CollideWithVector(ent->bspNode, point);
            break;
        case VOLUME_SHAPE_SPHERE:
            PSVECSubtract((s32)point, (s32)ent->center, d);
            if (PSVECSquareMag(d) < ent->radiusSq) {
                hit = 1;
            } else {
                hit = 0;
            }
            break;
        default:
            hit = 0;
            break;
        }
        if (hit) {
            par = ent->params;
            if (par->channel == 0) {
                if (par->level != music_volume || par->param != music_feedback) {
                    SetReverb(0, par->level, par->param, (u16)wetLevel);
                    music_volume = par->level;
                    music_feedback = par->param;
                }
            } else if (par->channel == 1) {
                if (par->level != sfx_volume || par->param != sfx_feedback) {
                    SetReverb(1, par->level, par->param, (u16)wetLevel);
                    sfx_volume = par->level;
                    sfx_feedback = par->param;
                }
            } else {
                /* both channels, at the world's level */
                if (par->level != music_volume || par->param != music_feedback) {
                    SetReverb(0, (u16)defaultLevel, par->param, (u16)wetLevel);
                    music_volume = par->level;
                    music_feedback = par->param;
                }
                if (par->level != sfx_volume || par->param != sfx_feedback) {
                    SetReverb(1, (u16)defaultLevel, par->param, (u16)wetLevel);
                    sfx_volume = par->level;
                    sfx_feedback = par->param;
                }
            }
            return;
        }
        offset += 4;
        i++;
    }
    if ((s8)g_bReset != 0 || (u16)defaultLevel != music_volume || (u16)defaultParam != music_feedback) {
        SetReverb(0, (u16)defaultLevel, (u16)defaultParam, (u16)wetLevel);
        music_volume = (u16)defaultLevel;
        music_feedback = (u16)defaultParam;
    }
    if ((s8)g_bReset != 0 || (u16)defaultLevel != sfx_volume || (u16)defaultParam != sfx_feedback) {
        SetReverb(1, (u16)defaultLevel, (u16)defaultParam, (u16)wetLevel);
        sfx_volume = (u16)defaultLevel;
        sfx_feedback = (u16)defaultParam;
    }
    g_bReset = 0;
}

/* Applies fog for the given position: uses the fog of the first volume in the position's cell that contains it, otherwise the level's default fog. Only calls Gfx_SetFog when the settings changed. */
void VolumeManager_SetFogLevel(void *pos) {
    static u32 fogColor;
    static u8 fogType = 0xFF;
    static f32 fogNearDistance = -1.0f;
    static f32 fogFarDistance = -1.0f;
    VolumeGrid *holder = g_VolumeHolder;
    WorldInfo *levelInfo = g_worldData[0]->info;
    u32 cellIdx;
    u32 count;
    WorldVolume *volume;
    u32 offset;
    u32 cellOffset;
    u32 i;
    s8 hit;
    s32 volFogColor;
    s32 defaultFogColor;
    f32 delta[3];

    cellIdx = VolumeHolder_GetCellIndex((f32 *)pos);
    if (holder != NULL) {
        count = holder->cells[cellIdx].types[VOLUME_TYPE_FOG].count;
    } else {
        count = 0;
    }
    cellOffset = cellIdx * sizeof(VolumeCell);
    i = 0;
    offset = 0;
    while (i < count) {
        u32 base = (u32)&g_VolumeHolder->cells->types[VOLUME_TYPE_FOG].list;
        volume = VOLUME_LIST_AT(cellOffset, base, offset);
        switch (volume->shape) {
        case VOLUME_SHAPE_BSP:
            hit = BSPN0_CollideWithVector(volume->bspNode, pos);
            break;
        case VOLUME_SHAPE_SPHERE:
            PSVECSubtract((s32)pos, (s32)volume->center, delta);
            if (PSVECSquareMag(delta) < volume->radiusSq) {
                hit = 1;
            } else {
                hit = 0;
            }
            break;
        default:
            hit = 0;
            break;
        }
        if (hit) {
            VolumeFog *fog = volume->params;
            if (fog->color != fogColor || fogType != fog->mode ||
                fogNearDistance != fog->start || fogFarDistance != fog->end) {
                volFogColor = *(s32 *)&fog->color;
                Gfx_SetFog(&volFogColor, fog->mode, fog->start, fog->end);
                fogColor = fog->color;
                fogType = fog->mode;
                fogNearDistance = fog->start;
                fogFarDistance = fog->end;
            }
            return;
        }
        offset += 4;
        i++;
    }
    if (*levelInfo->fogColor != fogColor || fogType != levelInfo->fogMode ||
        fogNearDistance != levelInfo->fogStart || fogFarDistance != levelInfo->fogEnd) {
        defaultFogColor = *(s32 *)levelInfo->fogColor;
        Gfx_SetFog(&defaultFogColor, levelInfo->fogMode, levelInfo->fogStart, levelInfo->fogEnd);
        fogColor = *levelInfo->fogColor;
        fogType = levelInfo->fogMode;
        fogNearDistance = levelInfo->fogStart;
        fogFarDistance = levelInfo->fogEnd;
    }
}
#pragma pop

/* Defined after VolumeManager_SetFogLevel and its statics, which fixes its .sbss position. */
VolumeGrid *g_VolumeHolder;
