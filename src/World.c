/* The world: loading, drawing and tile lookups for the level, placed items, quadrants, and the
   level's timers and variables. */

#include "common.h"
#define WORLD_DATA_BYTE_ARRAY
#include "world.h"

s32 World_Create(void);
typedef struct DropShipVector { f32 x,y,z,w; } DropShipVector;
typedef struct DropShipCreateParams { DropShipVector position, rotation, velocity; s32 script; u32 unk34, unk38; u32 player; } DropShipCreateParams;
void SubMatrixToQuaternion(void *, void *);
VehiclePlacement *World_GetTileCar(u32);
void FileStreaming_SetActiveQuadrants(void **, u32);
void FileStreaming_LoadQuadPacks(void **, u32, u32);
extern u8 *g_worldRootQuadPack;
extern u32 g_cameraQuadPacks[5];
void RenderQuadrant(void *);
void VolumeManager_SetFogLevel(void *);
void VolumeManager_SetReverbLevel(void *);
s8 BSPN0_CollideWithVector(s32, void *);
u32 GameSettings_GetCodeVariable();
extern u32 g_iDeltaTimeMS;
extern u8 g_worldData[];
extern u8 g_worldData[24];
void Gfx_DrawGeometry();
void QuaternionToSubMatrix(void *, void *);
void Thing_DrawSharedSlaves(void *, void *);
f32 Gfx_GetMinCameraDistSquared(void *);
s32 ViewManager_GetViewFormat(void);
/* 1.0f pool literal: written inline the unit's .sdata2 order (and score) drops */
extern f32 lbl_803C862C;
void *ThingManager_DARYL_CreateThing(s32, void *);
void World_Destroy(void);
s32 FileStreaming_ReleaseAllDataPacks(s32, s8);
f32 GetCodeVariable(void **, u32);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void FileStreaming_ReleaseQuadPacks(void);
s32 Gfx_FrustrumCullSphereTestAllWindows(void *, f32);
void VolumeManager_Release(void);

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

extern s32 g_drawShadowsFlag;
extern s32 m_VertIn;
/* Resets world state: clears the vertex-in counter, enables shadows and clears the loaded world pointer. Always succeeds. */
s32 World_Create(void) {
    m_VertIn = 0;
    g_drawShadowsFlag = 1;
    *(void **)g_worldData = NULL;
    return 1;
}

void World_Unload(void);
/* Unloads the world if one is currently loaded. */
void World_Destroy(void) {
    if (*(void **)g_worldData != NULL) {
        World_Unload();
    }
}

void World_ClearSweep(void);
/* Initialises the world by clearing its sweep state. */
void World_Init(void) {
    World_ClearSweep();
}

typedef struct WorldGameData {
    u8 pad_00[0xC];
    f32 envmapParamA;
    f32 envmapParamB;
    f32 fogStart;
    f32 fogEnd;
    u8 pad_1C[4];
    f32 farClip;
    u8 pad_24[0x68];
    u32 envmapTexA;
    u32 envmapTexB;
    u8 pad_94[0x2C];
    s32 *fogColor;
} WorldGameData;
void *World_GetGameData(void);
void Gfx_SetEnvmap(u16, u16, f32, f32, s32);
void Gfx_SetFog(s32 *, s32, f32, f32);
void SongManager_PlaySong(void);
void Gfx_SetFarClippingPlane(f32);
extern f32 kZeroF32;
/* Re-applies the current world's environment map, fog, song and far clipping plane; with no world loaded, only resets the far clipping plane to zero. */
void World_Refresh(void) {
    WorldGameData *world = (WorldGameData *)World_GetGameData();
    if (world != 0) {
        s32 fogVal[4];
        Gfx_SetEnvmap(world->envmapTexA, world->envmapTexB, world->envmapParamA, world->envmapParamB, 1);
        fogVal[0] = *world->fogColor;
        Gfx_SetFog(fogVal, 0, world->fogStart, world->fogEnd);
        SongManager_PlaySong();
        Gfx_SetFarClippingPlane(world->farClip);
    } else {
        Gfx_SetFarClippingPlane(kZeroF32);
    }
}

void World_Unload(void) {
    s32 fogParams[2];

    /* Frees the quad packs and every data pack of the current world, clears the
       world's pointer table and the volume manager, then resets fog to zero. */
    FileStreaming_ReleaseQuadPacks();
    FileStreaming_ReleaseAllDataPacks(4, 1);
    FileStreaming_ReleaseAllDataPacks(5, 1);
    FileStreaming_ReleaseAllDataPacks(6, 1);
    FileStreaming_ReleaseAllDataPacks(0, 1);
    FileStreaming_ReleaseAllDataPacks(2, 1);
    FileStreaming_ReleaseAllDataPacks(8, 1);
    FileStreaming_ReleaseAllDataPacks(1, 1);
    FileStreaming_ReleaseAllDataPacks(9, 1);
    LOADED_WORLD->world = 0;
    LOADED_WORLD->pack = 0;
    LOADED_WORLD->basePack = 0;
    LOADED_WORLD->sharedPack = 0;
    VolumeManager_Release();
    fogParams[1] = 0;
    fogParams[0] = 0;
    Gfx_SetFog(fogParams, 0, lbl_803C862C, kZeroF32);
}

void World_Render(void)
{
  u8 *toLoad[20];
  u8 *active[20];
  f32 cams[5][4] __attribute__((aligned(16)));
  u8 *wp = g_worldData;
  u8 *world = *((u8 **) wp);
  u8 *list;
  u32 nLoad = 0;
  u32 nActive = 0;
  u32 loadFlag = 1;
  u32 i;
  u32 j;
  u8 *q;
  u32 n;
  u8 *cand;
  u32 cnt;
  if (world != NULL)
  {
    if (((s8) wp[0x14]) /* LoadedWorld refresh flag */ != 0)
    {
      wp[0x14] = 0;
      for (i = 0; i < ((World *)world)->numEntities; i++)
      {
        list = (u8 *)((World *)world)->entities;
        if (((QuadPack *)((u8 *)&((QuadPack *)list)[i]))->bspNode == 0)
        {
          g_worldRootQuadPack = (u8 *)&((QuadPack *)list)[i];
          break;
        }
      }

      FileStreaming_LoadQuadPacks((void **) (&g_worldRootQuadPack), 1, 0);
      FileStreaming_SetActiveQuadrants((void **) (&g_worldRootQuadPack), 1);
      g_cameraQuadPacks[0] = 0;
      g_cameraQuadPacks[1] = 0;
      g_cameraQuadPacks[2] = 0;
      g_cameraQuadPacks[3] = 0;
      g_cameraQuadPacks[4] = 0;
    }
    for (i = 0; i < (*(World **)g_worldData)->numEntities; i++)
    {
      (*(World **)g_worldData)->entities[i].visible = 0;
    }

    n = Gfx_GetCameraPositions(cams);
    for (i = 0; i < n; i++)
    {
      VolumeManager_SetReverbLevel(cams[i]);
      VolumeManager_SetFogLevel(cams[i]);
      if ((((u8 **) g_cameraQuadPacks)[i] != NULL) && BSPN0_CollideWithVector(((QuadPack **) g_cameraQuadPacks)[i]->bspNode, cams[i]))
      {
        ((QuadPack **) g_cameraQuadPacks)[i]->visible = 1;
        for (j = 0; j < ((QuadPack **) g_cameraQuadPacks)[i]->numRefs; j++)
        {
          (*(World **)g_worldData)->entities[((QuadPack **) g_cameraQuadPacks)[i]->refs[j]].visible = 1;
        }

      }
      else if (((u8 **) g_cameraQuadPacks)[i] != NULL)
      {
        {
          cnt = ((QuadPack **) g_cameraQuadPacks)[i]->numRefs;
          j = (int) 0;
          for (; j < cnt; j++)
          {
            cand = (u8 *)&(*(World **)g_worldData)->entities[((QuadPack **) g_cameraQuadPacks)[i]->refs[j]];
            if (BSPN0_CollideWithVector(((QuadPack *)cand)->bspNode, cams[i]))
            {
              ((u8 **) g_cameraQuadPacks)[i] = cand;
              break;
            }
          }

          if (j == cnt)
          {
            ((u8 **) g_cameraQuadPacks)[i] = NULL;
          }
          else
          {
            ((QuadPack **) g_cameraQuadPacks)[i]->visible = 1;
            for (j = 0; j < ((QuadPack **) g_cameraQuadPacks)[i]->numRefs; j++)
            {
              (*(World **)g_worldData)->entities[((QuadPack **) g_cameraQuadPacks)[i]->refs[j]].visible = 1;
            }

          }
        }
      }
      if (((u8 **) g_cameraQuadPacks)[i] == NULL)
      {
        loadFlag = 0;
        for (j = 0; j < (*(World **)g_worldData)->numEntities; j++)
        {
          cand = (u8 *)&(*(World **)g_worldData)->entities[j];
          if ((cand != g_worldRootQuadPack) && BSPN0_CollideWithVector(((QuadPack *)cand)->bspNode, cams[i]))
          {
            ((u8 **) g_cameraQuadPacks)[i] = cand;
            break;
          }
        }

        if (((u8 **) g_cameraQuadPacks)[i] != NULL)
        {
          ((QuadPack **) g_cameraQuadPacks)[i]->visible = 1;
          for (j = 0; j < ((QuadPack **) g_cameraQuadPacks)[i]->numRefs; j++)
          {
            (*(World **)g_worldData)->entities[((QuadPack **) g_cameraQuadPacks)[i]->refs[j]].visible = 1;
          }

        }
      }
    }

    for (i = 0; i < (*(World **)g_worldData)->numEntities; i++)
    {
      u8 *w = *((u8 **) g_worldData);
      q = (u8 *)&((World *)w)->entities[i];
      if (((QuadPack *)q)->visible != 0)
      {
        active[nActive++] = q;
        q = (u8 *)&((World *)w)->entities[i];
        if (((QuadPack *)q)->ready == 0)
        {
          toLoad[nLoad++] = q;
        }
        else
        {
          RenderQuadrant(q);
        }
      }
    }

    FileStreaming_SetActiveQuadrants((void **) active, nActive);
    if (nLoad != 0)
    {
      FileStreaming_LoadQuadPacks((void **) toLoad, nLoad, loadFlag);
    }
    if ((g_worldRootQuadPack != NULL) && (((QuadPack *)g_worldRootQuadPack)->ready != 0))
    {
      RenderQuadrant(g_worldRootQuadPack);
      return;
    }
    if (g_worldRootQuadPack != NULL)
    {
      FileStreaming_LoadQuadPacks((void **) (&g_worldRootQuadPack), 1, 0);
    }
  }
}
/* World data header: g_worldData holds a pointer to it. */
/* Returns the total tile count from the world data header. */
s32 World_GetTotalTiles_Car(void) {
    return (*(World **)g_worldData)->numPlacements;
}

/* Returns the total creature tile count from the world data header. */
s32 World_GetTotalTiles_Creature(void) {
    return (*(World **)g_worldData)->numCreatureTiles;
}

/* Returns tile car entry `index` from the loaded world, or NULL if out of range. */
VehiclePlacement *World_GetTileCar(u32 index) {
    World *world = *(World **)g_worldData;
    if (index < world->numPlacements) {
        return &world->placements[index];
    }
    return 0;
}

/* Returns tile creature entry `index` (0x40 bytes each) from the loaded world, or NULL if out of range. */
void *World_GetTileCreature(u32 index) {
    World *world = *(World **)g_worldData;
    if (index < world->numCreatureTiles) {
        return (u8 *)world->creatureTiles + (index << 6);
    }
    return 0;
}

/* Returns tile path entry `index` (0x20 bytes each) from the loaded world, or NULL if out of range. */
WorldPath *World_GetTilePath(u32 index) {
    World *world = *(World **)g_worldData;
    if (index < world->numPaths) {
        return (WorldPath *)((u8 *)world->paths + (index << 5));
    }
    return 0;
}

/* Returns tile speaker entry `index` (0x40 bytes each) from the loaded world, or NULL if out of range. */
WorldSpeaker *World_GetTileSpeaker(u32 index) {
    World *world = *(World **)g_worldData;
    if (index < world->numSpeakers) {
        return (WorldSpeaker *)(world->speakers + (index << 6));
    }
    return 0;
}

/* Returns tile light entry `index` (0x20 bytes each) from the loaded world, or NULL if out of range. */
WorldLight *World_GetTileLight(u32 index) {
    World *world = *(World **)g_worldData;
    if (index < world->numLights) {
        return (WorldLight *)(world->lights + (index << 5));
    }
    return 0;
}

/* Returns volume entry `index` from the loaded world, or NULL if out of range. */
WorldVolume *World_GetVolume(u32 index) {
    World *world = *(World **)g_worldData;
    if (index < world->numObjects) {
        return &world->objects[index];
    }
    return 0;
}

/* Returns the nav holder of the currently loaded world. */
NavPointList *World_GetNavHolder(void) {
    extern u8 g_worldData[];
    return (NavPointList *)(*(World **)g_worldData)->nav;
}


/* Returns the level info block of the loaded world, or NULL if no world is loaded. */
void *World_GetGameData(void) {
    World *world = *(World **)g_worldData;
    if (world != 0) {
        return world->info;
    }
    return 0;
}

void World_ClearSweep(void) {
    typedef struct { u8 pad[0x18]; u32 flag; u8 pad2[4]; } SweepA;
    typedef struct { u8 pad[0x20]; u32 flag; u8 pad2[0xC]; } SweepB;
    typedef struct { u8 pad[0x48]; u32 countA; SweepA *listA; u32 countB; SweepB *listB; u32 type; } SweepWorld;
    typedef struct { SweepWorld ***worldRef; u32 done; } SweepState;
    SweepWorld ***wp = (SweepWorld ***)g_worldData;
    u32 i;
    /* Clears the sweep flag on every entry of the current world's list (A or B, by world type),
       then marks the sweep as done. */
    if ((**wp)->type == 0) {
        for (i = 0; i < (**wp)->countA; i++) {
            (**wp)->listA[i].flag = 0;
        }
    } else if ((**wp)->type == 1) {
        for (i = 0; i < (**wp)->countB; i++) {
            (**wp)->listB[i].flag = 0;
        }
    }
    ((SweepState *)g_worldData)->done = 1;
}

typedef struct { u8 pad[0x18]; u32 flag; u8 pad2[4]; } SweepA;
typedef struct { u8 pad[0x20]; u32 flag; u8 pad2[0xC]; } SweepB;
typedef struct { u8 pad[0x48]; u32 countA; SweepA *listA; u32 countB; SweepB *listB; u32 type; } SweepWorld;

static inline void World_ResetSweep(SweepWorld ***wp) {
    u32 i;
    if ((**wp)->type == 0) {
        for (i = 0; i < (**wp)->countA; i++) {
            (**wp)->listA[i].flag = 0;
        }
    } else if ((**wp)->type == 1) {
        for (i = 0; i < (**wp)->countB; i++) {
            (**wp)->listB[i].flag = 0;
        }
    }
}

/* Advances the sweep counter (g_worldData + 4). When it wraps to 0, clears the
   flags of the current world's entries and restarts the counter at 1. */
void World_NextSweep(void) {
    u32 *sweepCounter = (u32 *)(g_worldData + 4);
    if (++*sweepCounter == 0) {
        World_ResetSweep((SweepWorld ***)g_worldData);
        *sweepCounter = 1;
    }
}
/* Spawns a DropShip-created thing for every teleporter that names a script:
   it gets the teleporter's position, zero velocity and the rotation of its
   matrix, and is stored back in the teleporter. */
void World_InitTeleporters(void) {
    DropShipCreateParams params __attribute__((aligned(16)));
    u32 i;
    Teleporter *entry;
    u32 model;
    f32 zero;

    for (i = 0; i < (*(World **)g_worldData)->numTeleporters; i++) {
        entry = &(*(World **)g_worldData)->teleporters[i];
        model = entry->spawnScript;
        if (model != 0) {
            zero = kZeroF32;
            params.script = model;
            *(f32 *)&params.unk38 = zero;
            params.position = *(DropShipVector *)entry->pos;
            params.velocity.z = zero;
            params.velocity.y = zero;
            params.velocity.x = zero;
            SubMatrixToQuaternion(entry->xform, &params.rotation);
            params.unk34 = 0;
            entry->spawnedThing = ThingManager_DARYL_CreateThing(2, &params);
        }
    }
}

/* An item thing's vtable: slot 1 releases it. */
typedef struct ActionItemThing {
    u8 pad_00[0x8C];
    void **vtable;          /* 0x8C */
} ActionItemThing;

/* The placed item an action targets (same layout as ItemPlacement in item.h). */
typedef struct ActionItemPlacement {
    u8 pad_00[0x14];
    u32 linked;             /* 0x14 */
    u32 respawnTimer;       /* 0x18: ms */
    u8 pad_1C[8];
    ActionItemThing *thing; /* 0x24: the item spawned for it */
    u32 actionMode;         /* 0x28 */
} ActionItemPlacement;

typedef struct ActionItemList {
    u32 mode;               /* 0x00: 0 = release, 1 = enable, 2 = toggle */
    u32 count;              /* 0x04 */
    ActionItemPlacement *placements[1]; /* 0x08 */
} ActionItemList;

/* Applies an action mode (release / enable / toggle) to each placed item in the list. */
s32 ActionItemChangeMode(void *actionArg) {
    ActionItemPlacement **itemPtr = (ActionItemPlacement **)actionArg;
    ActionItemList *list = (ActionItemList *)actionArg;
    unsigned int i = 0, zero = 0;
    while (i < list->count) {
        ActionItemPlacement *item = itemPtr[2];
        if (list->mode == 2) {
            if (item->actionMode == 1) {
                item->actionMode = zero;
                if (item->thing) {
                    ActionItemThing *thing = item->thing;
                    void **vtable = thing->vtable;
                    ((void (*)(void *))vtable[1])(thing);
                    item->respawnTimer = item->linked;
                    item->thing = (ActionItemThing *)zero;
                }
            } else {
                item->actionMode = 1;
                item->respawnTimer = 1;
            }
        } else {
            item->actionMode = list->mode;
            if (list->mode == 1) item->respawnTimer = 1;
            if (list->mode == zero && item->thing) {
                ActionItemThing *thing = item->thing;
                void **vtable = thing->vtable;
                ((void (*)(void *))vtable[1])(thing);
                item->respawnTimer = item->linked;
                item->thing = (ActionItemThing *)zero;
            }
        }
        itemPtr++; i++;
    }
    return 1;
}

typedef struct { s32 a, b, c, d; } RQ_V4;
typedef struct QuadGeom {
    void *mesh;
    u8 skipMesh;
    u8 pad_05;
    u8 hasCullRadius;
    u8 visible;
    f32 cullRadius;
    u8 pad_0C[0xC];
    u8 sharedSlaves[1];
} QuadGeom;
typedef struct QuadEntry {
    RQ_V4 pos;
    RQ_V4 rot;
    u8 pad_20[4];
    QuadGeom *geom;
    f32 cullRadius;
    u8 pad_2C[8];
    u8 useOwnRadius;
    u8 pad_35[7];
    f32 boundRadius;
} QuadEntry;
typedef struct QuadEntryList {
    u8 pad_00[4];
    u32 count;
    QuadEntry *entries;
} QuadEntryList;
typedef struct QuadMeshRef {
    u8 pad_00[8];
    void *geometry;
} QuadMeshRef;
typedef struct Quadrant {
    u8 pad_00[0xC];
    u32 meshCount;
    QuadMeshRef *meshes;
    u8 pad_14[0x1C];
    QuadEntryList *entryList;
    s8 enabled;
} Quadrant;
typedef struct QuadDrawBuf {
    u8 pad_00[0x10];
    u8 matrix[0x30];
    RQ_V4 pos;
    RQ_V4 rot;
    u8 pad_60[0x14];
    s32 flag;
    u8 pad_78[0x78];
} QuadDrawBuf;
/* Draws a quadrant: its static meshes, then each visible, non-culled entry
   (distance and frustum tested) with its shared slaves and geometry. */
void RenderQuadrant(void *qArg) {
    QuadDrawBuf buf __attribute__((aligned(16)));
    Quadrant *q = qArg;
    QuadGeom *temp;
    f32 dist, radius;
    u32 i;
    if (q == NULL || !q->enabled || q->meshes == NULL) {
        return;
    }
    for (i = 0; i < q->meshCount; i++) {
        Gfx_DrawGeometry(((QuadMeshRef *)((u8 *)q->meshes + i * 12))->geometry, 0);
    }
    {
        s32 off;
        u32 j;
        for (j = 0, off = 0; j < q->entryList->count; off += 0x40, j++) {
            QuadEntry *entry = (QuadEntry *)((u8 *)q->entryList->entries + off);
            QuadGeom *geom = entry->geom;
            if (geom->visible) {
                QuadDrawBuf *sp = &buf;
                dist = Gfx_GetMinCameraDistSquared(entry);
                if ((u32)ViewManager_GetViewFormat() > 1) dist *= 4.0f;
                if (entry->useOwnRadius) {
                    radius = entry->cullRadius;
                    if (dist > radius * radius) continue;
                } else {
                    temp = entry->geom;
                    if (temp->hasCullRadius) {
                        radius = temp->cullRadius;
                        if (dist > radius * radius) continue;
                    }
                }
                if (Gfx_FrustrumCullSphereTestAllWindows(entry, entry->boundRadius) != 0) {
                    sp->flag = 0;
                    sp->rot = entry->rot;
                    QuaternionToSubMatrix(&sp->rot, sp->matrix);
                    *(f32 *)&entry->pos.d = lbl_803C862C;
                    sp->pos = entry->pos;
                    Thing_DrawSharedSlaves(sp, geom->sharedSlaves);
                    if (!geom->skipMesh) Gfx_DrawGeometry(geom->mesh, sp->matrix);
                }
            }
        }
    }
}

/* 0.1f pool literal, kept for the same .sdata2 order reason */
extern f32 lbl_803C863C;
void TimerManager_Heartbeat(void) {
    u8 *world = *(u8 **)g_worldData;
    WorldScriptObject *timer;
    u32 i;
    u8 speedMode;

    /* Update every world timer using the selected game speed. */
    if (world != NULL) {
        speedMode = GameSettings_GetCodeVariable(0x6C, 7);
        for (i = 0; i < ((World *)world)->numScriptObjects; i++) {
            WorldScriptObject **timers = ((World *)world)->scriptObjects;
            timer = timers[i];
            if (timer->owner[1] != 7) {
                u32 elapsedMs = g_iDeltaTimeMS;
                if (speedMode == 1) {
                    elapsedMs >>= 1;
                } else if (speedMode == 2) {
                    elapsedMs = (u32)(lbl_803C863C * (f32)elapsedMs);
                }
                if (timer->countsUp == 0) {
                    timer->time -= (f32)elapsedMs;
                    if (timers[i]->time < 0.0f) {
                        timers[i]->time = 0.0f;
                    }
                } else {
                    timer->time += (f32)elapsedMs;
                }
            }
        }
    }
}

/* Trigger condition: compares a value read from each watched object (count
 * = cond[0], object pointers follow) against a reference value, using the
 * comparison opcode in the trailing operand. Returns 1 if any object passes. */
s32 TriggerVariableValueCheck(u32 *cond, s32 unused, f32 unusedF) {

    f32 refValue;
    s32 compareOp;
    u32 *objPtr;
    u32 i;
    u32 *object;

    switch (cond[cond[0] + 1]) {
    case 0:
        compareOp = cond[cond[0] + 3];
        refValue = *(f32 *)&cond[cond[0] + 2];
        break;
    case 1:
        compareOp = cond[cond[0] + 3];
        refValue = ((f32 *)*(u32 **)cond[cond[0] + 2])[1];
        break;
    case 2:
        refValue = GetCodeVariable((void **)cond[cond[0] + 2], cond[cond[0] + 3]);
        if (cond[cond[0] + 2] < 0x14U) {
            compareOp = cond[cond[0] + 4];
        } else {
            compareOp = cond[cond[0] + 3];
        }
        break;
    }
    objPtr = cond;
    for (i = 0; i < cond[0]; i++) {
        object = (u32 *)objPtr[1];
        switch (compareOp) {
        case 20:
            if (((f32 *)*(u32 **)object)[1] < refValue) {
                return 1;
            }
            break;
        case 21:
            if (((f32 *)*(u32 **)object)[1] > refValue) {
                return 1;
            }
            break;
        case 22:
            if (((f32 *)*(u32 **)object)[1] == refValue) {
                return 1;
            }
            break;
        case 47:
            if (((f32 *)*(u32 **)object)[1] >= refValue) {
                return 1;
            }
            break;
        case 48:
            if (((f32 *)*(u32 **)object)[1] <= refValue) {
                return 1;
            }
            break;
        }
        objPtr += 1;
    }
    return 0;
}

/* Script action: applies an operation (add, subtract, multiply, divide, set) to each
   target variable using an operand that is a literal, another variable, or a code variable. */
s32 ActionVariableChangeValue(s32 *action) {
    f32 value;
    u32 i;
    s32 *operand;

    operand = action + action[1];
    switch (operand[2]) {
    case 0:
        value = *(f32 *)&action[action[1] + 3];
        break;
    case 1:
        value = *(f32 *)(*(u8 **)operand[3] + 4);
        break;
    case 2:
        value = GetCodeVariable((void **)operand[3], operand[4]);
        break;
    }
    for (i = 0; i < (u32)action[1]; i++) {
        u8 **target = (u8 **)action[i + 2];
        switch (action[0]) {
        case 0xF:
            *(f32 *)(*target + 4) += value;
            break;
        case 0x10:
            *(f32 *)(*target + 4) -= value;
            break;
        case 0x2D:
            *(f32 *)(*target + 4) *= value;
            break;
        case 0x2E:
            if (value != kZeroF32) {
                *(f32 *)(*target + 4) /= value;
            }
            break;
        case 0x11:
            *(f32 *)(*target + 4) = value;
            break;
        }
    }
    return 1;
}

/* Action: writes the mode byte (action[0]) into each of the action[1] target variables listed from action[2]. */
s32 ActionVariableChangeMode(s32 *action) {
    s32 *entry;
    u32 i;
    i = 0;
    entry = action;
    while (i < (u32)action[1]) {
        u8 *modePtr = (u8 *)(*(s32 **)(entry[2]))[3];
        if (modePtr != 0) *modePtr = (u8)action[0];
        entry++;
        i++;
    }
    return 1;
}

/* Script action: applies an operation (add/sub/mul/div/set, chosen by action[0]) to the timer value
   of each target object, using an operand taken from a constant, an object field or a code variable. */
s32 ActionTimerChangeValue(u32 *action, f32 defaultOperand) {
    f32 operand;
    u32 *targetPtr;
    u32 i;
    u32 *target;

    operand = defaultOperand;
    switch (action[action[1] + 2]) {
    case 0:
        operand = *(f32 *)&action[action[1] + 3];
        break;
    case 1:
        operand = ((f32 *)*(u32 **)action[action[1] + 3])[1];
        break;
    case 2:
        operand = GetCodeVariable((void **)action[action[1] + 3], action[action[1] + 4]);
        break;
    }
    targetPtr = action;
    for (i = 0; i < action[1]; i++) {
        target = (u32 *)targetPtr[2];
        switch (action[0]) {
        case 15:
            ((f32 *)*(u32 **)target)[2] += operand;
            break;
        case 16:
            ((f32 *)*(u32 **)target)[2] -= operand;
            break;
        case 45:
            ((f32 *)*(u32 **)target)[2] *= operand;
            break;
        case 46:
            if (operand != kZeroF32) {
                ((f32 *)*(u32 **)target)[2] /= operand;
            }
            break;
        case 17:
            ((f32 *)*(u32 **)target)[2] = operand;
            break;
        }
        targetPtr += 1;
    }
    return 1;
}

typedef struct TimerModeBytes { u8 mode; u8 submode; } TimerModeBytes;
typedef struct TimerTargetData { u8 pad_00[0xC]; TimerModeBytes *modeBytes; } TimerTargetData;
typedef struct TimerTarget { TimerTargetData *data; } TimerTarget;
typedef struct ActionTimerAction {
    s32 mode;               /* 0x00 */
    s32 submode;            /* 0x04 */
    u32 targetCount;        /* 0x08 */
    TimerTarget *targets[1]; /* 0x0C: targetCount entries */
} ActionTimerAction;

/* Writes the action's mode and submode bytes into every target's mode record. Always returns 1. */
s32 ActionTimerChangeMode(s32 *actionArg) {
    ActionTimerAction *action = (ActionTimerAction *)actionArg;
    TimerTarget **p = (TimerTarget **)actionArg;
    TimerTarget *item;
    u32 i = 0;
    while (i < action->targetCount) {
        item = p[3];
        p++;
        i++;
        item->data->modeBytes->mode = (u8)action->mode;
        item->data->modeBytes->submode = (u8)action->submode;
    }
    return 1;
}

/* Trigger condition: returns 1 if any object in the trigger's object list has a
 * timer value (field at +8 of its timer block) satisfying the comparison
 * (<, >, ==, >=, <=) against a reference value. The reference comes from a
 * literal, an object's value, or a code variable, depending on the source type. */
s32 TriggerTimerValueCheck(u32 *trigger, s32 unused, f32 defaultValue) {
    f32 compareValue = defaultValue; s32 compareType; u32 objectCount = trigger[0]; u32 *params = trigger + objectCount; u32 i;
    switch (params[1]) {
    case 0: compareType = params[3]; compareValue = *(f32 *)(trigger + (objectCount + 2)); break;
    case 1: compareType = params[3]; compareValue = *(f32 *)(*(u32 *)params[2] + 4); break;
    case 2: compareValue = GetCodeVariable((void **)params[2], params[3]); params = trigger + trigger[0]; if (params[2] < 0x14) compareType = params[4]; else compareType = params[3]; break;
    }
    params = trigger;
    for (i = 0; i < trigger[0]; i++) {
        u32 *obj = (u32 *)params[1];
        switch (compareType) {
        case 20: if (*(f32 *)(*obj + 8) < compareValue) return 1; break;
        case 21: if (*(f32 *)(*obj + 8) > compareValue) return 1; break;
        case 22: if (*(f32 *)(*obj + 8) == compareValue) return 1; break;
        case 47: if (*(f32 *)(*obj + 8) >= compareValue) return 1; break;
        case 48: if (*(f32 *)(*obj + 8) <= compareValue) return 1; break;
        }
        params++;
    }
    return 0;
}
