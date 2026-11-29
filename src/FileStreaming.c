/* FileStreaming: background loading of quadrant packs and data packs. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "world.h"
#include "datapack.h"
#include "physical_object.h"
#include "item.h"
#include "thing_params.h"



/* The quadrant pack file: a 16-byte header, then numEntries directory entries. */
typedef struct QuadFileHeader {
    u32 magic0;
    u32 magic1;
    u32 version;
    u32 numEntries;
} QuadFileHeader;

typedef struct QuadDirEntry {
    u32 version;
    u32 type;               /* QUAD_DIR_QUADRANT for a quadrant pack */
    u32 worldId;
    u32 packKey;            /* low 16 bits: pack id, high 16: numGX (QuadPack.packKey) */
    s32 size;
    s32 offset;             /* from the end of the directory */
} QuadDirEntry;

#define QUAD_FILE_VERSION  0xB7
#define QUAD_DIR_QUADRANT  7
#define NUM_PACK_TYPES     11
#define PACK_TYPE_NO_TABLE 7    /* never gets a pack table */
#define MAX_QUAD_PACKS     11
#define ITEM_RESPAWN_TICK  1500 /* ms between item respawn timer updates */
#define CODEVAR_ITEMS_RESPAWN_ONCE 0x12D
#define CODEVAR_ITEMS_RESPAWN_ALWAYS 0x136

extern u8 g_thingManager[];
extern u8 g_zeroVector[32];
extern u32 g_iDeltaTimeMS;

void ThingManager_Invalidate(void *, void *);
void FileStreaming_SetActiveQuadrants(QuadPack **, u32);
void strcpy();
int sprintf(void *, void *, ...);
extern u32 File_Read(s32, s32, void *);
void File_Close();
void *ThingManager_DARYL_CreateThing(s32, void *);
void FileStreaming_Destroy(void);
void Dprintf(void *, ...);
extern u32 Allocate(s32, s32, void *);
void Trigger_PauseTACSystem(s8 paused);
s8 Trigger_IsTACSystemPaused(void);
u32 GameSettings_GetCodeVariable(s32, s32);
void Deallocate(void *);
void *memset(void *, int, unsigned long);
void ThingManagerList_RemoveReleasedThings();
u32 CoronaHolder_Add(void *def, void *pos);
s32 strcmp();
s32 DataPack_LoadFile(u32 name, void *dest, u32 type, u32 key, void *info);
void DataPack_LoadQuadPack();
void DataPack_RefreshQuadPackPtrs(DataPack *dataPack, QuadPack *quadPack);
void DataPack_RefreshPtrs(void *p);
void DataPack_ReleaseDataPack(void *packArg);
void DataPack_ReleaseQuadPack(void *quadArg);
f32 GetBoundingBoxRadius(f32 *box, f32 *offset);
s32 ActionDestructibleChangeMode(void *actionArg);
s32 ActionFXPointChangeMode(s32 *argsArg);
u8 SharedSlaveHolder_Get(void *);
void LoadQuadrants(s32);
void FileStreaming_LoadingThread(void);
void LoadDataPack(void);
void EndThread(void);
extern void (*DestroyMusic)(void);

/* How many packs of each type can be streamed in at once (type 7 has no table). */
u32 g_MaxStreamingDataPacks[12] = {8, 2, 40, 1, 1, 2, 2, 11, 3, 20, 5, 0};

/* .sdata keeps definition order; .bss/.sbss come out in reverse definition order. */
u32 g_dataPackToLoadType = NUM_PACK_TYPES;
s32 g_itemTimer = ITEM_RESPAWN_TICK;
s32 g_quadFileID = -1;

s32 g_loadingThreadID;
s32 g_numDataPacksToRelease;
s32 g_numQuadPacksToRelease;
s32 g_numQuadPacksToLoad;
s32 g_numQuadPacksInMemory;
QuadPack *g_pWorldQuadrant;
StreamingDataPack *g_pDataPackToLoad;
u8 g_bLoadDataPack;
u8 g_bLoadQuadrants;
u8 g_bLoadingThreadRunning;

StreamingDataPack *g_pPacksToBeReleased[12];
QuadPack *g_QuadrantsToLoad[15];
QuadPack *g_pQuadPackToBeReleased[MAX_QUAD_PACKS];
QuadPack *g_LoadedQuadrants[MAX_QUAD_PACKS];
StreamingDataPack *g_StreamingDataPacks[NUM_PACK_TYPES];

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Resets streaming counters and allocates a zeroed pack table for each pack
   type that has a non-zero maximum. */
void FileStreaming_Initialize(void) {
    u32 type;
    s32 tableSize;

    g_numQuadPacksInMemory = 0;
    g_numQuadPacksToLoad = 0;
    g_itemTimer = 0;
    for (type = 0; type < NUM_PACK_TYPES; type++) {
        if (type != PACK_TYPE_NO_TABLE && g_MaxStreamingDataPacks[type] != 0) {
            tableSize = g_MaxStreamingDataPacks[type] * sizeof(StreamingDataPack);
            g_StreamingDataPacks[type] = (StreamingDataPack *)Allocate(tableSize, 0, "");
            memset(g_StreamingDataPacks[type], 0, tableSize);
        } else {
            g_StreamingDataPacks[type] = 0;
        }
    }
    g_pDataPackToLoad = 0;
}

/* Releases every data pack of each pack type and frees its pack table. */
void FileStreaming_Destroy(void) {
    u32 type;

    for (type = 0; type < NUM_PACK_TYPES; type++) {
        FileStreaming_ReleaseAllDataPacks(type, 1);
        Deallocate(g_StreamingDataPacks[type]);
    }
}

/* Returns nonzero while the loading thread is running. */
u8 IsLoadingThreadRunning(void) {
    return g_bLoadingThreadRunning;
}

/* The number of quad packs that can be in memory at once. */
s32 FileStreaming_GetNumAvailableQuadPacks(void) {
    return MAX_QUAD_PACKS;
}

/* Waits for the loading thread to finish, releases every loaded quadrant pack
   that is ready, clears the pack counts and closes the quad file. */
void FileStreaming_ReleaseQuadPacks(void) {
    u32 i;
    u32 running;
    do {
        running = g_bLoadingThreadRunning;
    } while ((s8)running != 0);
    for (i = 0; i < (u32)g_numQuadPacksInMemory; i++) {
        if (g_LoadedQuadrants[i] != NULL && g_LoadedQuadrants[i]->ready != 0) {
            DataPack_ReleaseQuadPack(g_LoadedQuadrants[i]);
        }
    }
    if (g_pWorldQuadrant != NULL && g_pWorldQuadrant->ready != 0) {
        DataPack_ReleaseQuadPack(g_pWorldQuadrant);
    }
    g_numQuadPacksInMemory = 0;
    g_numQuadPacksToLoad = 0;
    FileStreaming_HeartBeat();
    FileStreaming_HeartBeat();
    FileStreaming_SetActiveQuadrants(0, 0);
    g_itemTimer = 0;
    if (g_quadFileID != -1) {
        File_Close(g_quadFileID);
        g_quadFileID = -1;
    }
}

/* Turns each quadrant's referenced quadrant ids into indices into World.entities,
   and records the world's own (always loaded) quadrant. */
void FileStreaming_InitializeAllQuads(void) {
    u32 i;
    u32 j;
    u32 k;
    QuadPack *quad;

    if (g_worldData[0] != NULL) {
        for (i = 0; i < g_worldData[0]->numEntities; i++) {
            quad = &g_worldData[0]->entities[i];
            if (quad->bspNode == 0) {
                g_pWorldQuadrant = quad;
            } else {
                for (j = 0; j < quad->numRefs; j++) {
                    for (k = 0; k < g_worldData[0]->numEntities; k++) {
                        if (k != i && g_worldData[0]->entities[k].id == quad->refs[j]) {
                            quad->refs[j] = k;
                            break;
                        }
                    }
                }
            }
        }
    }
}

/* Puts every object placed in a quadrant back in its round-start mode. */
static inline void FileStreaming_ResetQuadItems(QuadPack *quad) {
    u32 j;
    FXPointPlacement *point;
    u32 off;

    for (j = 0, off = 0; j < quad->objects->numFXPoints; j++, off += sizeof(FXPointPlacement)) {
        point = (FXPointPlacement *)((u8 *)quad->objects->fxPoints + off);
        point->mode = point->roundStartMode;
    }
    for (j = 0; j < quad->objects->numItems; j++) {
        ItemPlacement *items = quad->objects->items;
        items[j].actionMode = items[j].roundStartMode;
        quad->objects->items[j].spawned = 0;
    }
    for (j = 0; j < quad->objects->numDestructibles; j++) {
        DestructiblePlacement *destructibles = quad->objects->destructibles;
        destructibles[j].mode = destructibles[j].roundStartMode;
    }
}

#define RELEASE_THING(t) ((void (*)(PhysicalObject *))(t)->vtable[THING_VT_RELEASE])(t)

/* Starts a round over: releases the things of every loaded quadrant (they are
   spawned again, enabled), puts the placed objects back in their round-start
   modes and re-activates the quadrants. */
void FileStreaming_ResetQuadResources(void) {
    u32 quadIdx;
    u8 *entry;
    QuadPackObjects *objects;
    PhysicalObject *thing;
    u32 entryIdx;
    s8 wasPaused;

    wasPaused = Trigger_IsTACSystemPaused();
    Trigger_PauseTACSystem(1);
    g_LoadedQuadrants[g_numQuadPacksInMemory] = g_pWorldQuadrant;
    for (quadIdx = 0; quadIdx < (u32)(g_numQuadPacksInMemory + 1); quadIdx++) {
        if (g_LoadedQuadrants[quadIdx] != NULL) {
            objects = g_LoadedQuadrants[quadIdx]->objects;
            if (objects->active != 0) {
                objects->active = 0;
                for (entryIdx = 0; entryIdx < g_LoadedQuadrants[quadIdx]->objects->numDestructibles; entryIdx++) {
                    entry = (u8 *)g_LoadedQuadrants[quadIdx]->objects->destructibles + entryIdx * sizeof(DestructiblePlacement);
                    thing = ((DestructiblePlacement *)entry)->thing;
                    if (thing != NULL && ((DestructiblePlacement *)entry)->model->noThing == 0) {
                        RELEASE_THING(thing);
                        ((DestructiblePlacement *)entry)->thing = NULL;
                        ((DestructiblePlacement *)entry)->mode = 1;
                    }
                }
                for (entryIdx = 0; entryIdx < g_LoadedQuadrants[quadIdx]->objects->numFXPoints; entryIdx++) {
                    entry = (u8 *)g_LoadedQuadrants[quadIdx]->objects->fxPoints + entryIdx * sizeof(FXPointPlacement);
                    thing = ((FXPointPlacement *)entry)->thing;
                    if (thing != NULL) {
                        RELEASE_THING(thing);
                        ((FXPointPlacement *)entry)->thing = NULL;
                        ((FXPointPlacement *)entry)->mode = 1;
                    }
                }
                for (entryIdx = 0; entryIdx < g_LoadedQuadrants[quadIdx]->objects->numItems; entryIdx++) {
                    entry = (u8 *)g_LoadedQuadrants[quadIdx]->objects->items + entryIdx * sizeof(ItemPlacement);
                    thing = (PhysicalObject *)((ItemPlacement *)entry)->thing;
                    if (thing != NULL) {
                        RELEASE_THING(thing);
                        ((ItemPlacement *)entry)->thing = NULL;
                        ((ItemPlacement *)entry)->actionMode = ITEM_ACTION_ENABLE;
                    }
                }
            }
        }
    }
    for (quadIdx = 0; quadIdx < g_worldData[0]->numEntities; quadIdx++) {
        QuadPack *quad = (QuadPack *)((u8 *)g_worldData[0]->entities + quadIdx * sizeof(QuadPack));
        FileStreaming_ResetQuadItems(quad);
    }
    FileStreaming_SetActiveQuadrants(g_LoadedQuadrants, g_numQuadPacksInMemory + 1);
    Trigger_PauseTACSystem(wasPaused);
}

/* Makes the given quadrants the active set: releases the things of quadrants that
   are loaded but no longer wanted (queuing their packs for release), then spawns
   the things of the wanted ones (destructibles, emitters, coronas; models drawn
   without a thing get their shared slaves) and rebuilds the loaded-quadrant list. */
void FileStreaming_SetActiveQuadrants(QuadPack **activeQuads, u32 numActive)
{
    QuadPack *found[12];
    EmitterParams fp __attribute__((aligned(16)));
    DestructibleAction dArgs;
    FXPointAction fxArgs;
    PhysicalObjectParams dp __attribute__((aligned(16)));
    u32 i;
    u32 j;
    QuadPackObjects *objects;
    u8 *s;
    QuadPack *cur;
    u32 count;
    s8 paused;

    count = 0;
    paused = Trigger_IsTACSystemPaused();
    for (i = 0; i < g_numQuadPacksInMemory; i++) {
        cur = g_LoadedQuadrants[i];
        for (j = 0; j < numActive; j++) {
            if (cur == activeQuads[j]) {
                break;
            }
        }
        if (j == numActive && cur->bspNode != 0) {
            found[count++] = cur;
        }
    }
    Trigger_PauseTACSystem(1);
    for (i = 0; i < count; i++) {
        objects = found[i]->objects;
        if (objects->active != 0) {
            objects->active = 0;
            for (j = 0; j < found[i]->objects->numDestructibles; j++) {
                DestructiblePlacement *ent = &found[i]->objects->destructibles[j];
                if (ent->thing != NULL && ent->model->noThing == 0) {
                    RELEASE_THING(ent->thing);
                    ent->thing = NULL;
                }
            }
            for (j = 0; j < found[i]->objects->numFXPoints; j++) {
                FXPointPlacement *ent = &found[i]->objects->fxPoints[j];
                if (ent->thing != NULL) {
                    RELEASE_THING(ent->thing);
                    ent->thing = NULL;
                }
            }
            for (j = 0; j < found[i]->objects->numItems; j++) {
                ItemPlacement *ent = &found[i]->objects->items[j];
                if (ent->thing != NULL && ent->def->type != ITEM_TYPE_HELD) {
                    if (ent->respawnTimer == 0) {
                        ent->spawned = 0;
                    }
                    RELEASE_THING((PhysicalObject *)ent->thing);
                    ent->thing = NULL;
                }
            }
            if (found[i]->ready != 0) {
                g_pQuadPackToBeReleased[g_numQuadPacksToRelease++] = found[i];
            }
        }
    }
    ThingManagerList_RemoveReleasedThings(g_thingManager + THING_MANAGER_ACTIVE_LIST);
    Trigger_PauseTACSystem(paused);
    g_numQuadPacksInMemory = 0;
    for (i = 0; i < numActive; i++) {
        if (activeQuads[i]->bspNode != 0) {
            g_LoadedQuadrants[g_numQuadPacksInMemory++] = activeQuads[i];
        }
        objects = activeQuads[i]->objects;
        if (objects->active == 0) {
            objects->active = 1;
            for (j = 0; j < activeQuads[i]->objects->numDestructibles; j++) {
                DestructiblePlacement *ent = &activeQuads[i]->objects->destructibles[j];
                if (ent->mode == 3 && ent->resetOnLoad != 0) {
                    ent->mode = 1;
                } else if (ent->mode == 3) {
                    continue;
                } else if (ent->model->noThing != 0) {
                    u32 k;
                    /* model->sharedDrawList is a slave spawn table (count, then 0x20-byte
                       entries whose info at +0x18 is a SharedSlaveInfo, see ThingManager.c):
                       create each shared slave list once */
                    for (k = 0; k < *(u32 *)ent->model->sharedDrawList; k++) {
                        s = *(u8 **)(((u8 **)ent->model->sharedDrawList)[1] + k * 0x20 + 0x18);
                        if (*(u32 *)s == 0) {
                            *(u32 *)s = 1;
                            (*(u8 **)(s + 8))[0x1D] = SharedSlaveHolder_Get(s);
                        }
                    }
                    if (ent->model->cachesMatrix == 0) {
                        /* the bounds of the model's geometry (ModelGeometry, Destructible.c) */
                        ent->radius = GetBoundingBoxRadius((f32 *)((u8 *)ent->model->geometry + 0x10), (f32 *)g_zeroVector);
                    } else {
                        ent->radius = 1.0f;
                    }
                    continue;
                }
                dp.unk4C = 0;
                dp.kind = PLACED_KIND_DESTRUCTIBLE;
                dp.drawDistance = ent->hasDrawDistance ? ent->drawDistance : 0.0f;
                *(Vec4Words *)dp.position = *(Vec4Words *)ent->position;
                dp.model = ent->model;
                *(Vec4Words *)dp.quaternion = *(Vec4Words *)ent->quaternion;
                *(Vec4Words *)dp.angularVelocity = *(Vec4Words *)g_zeroVector;
                *(Vec4Words *)dp.velocity = *(Vec4Words *)g_zeroVector;
                ent->thing = ThingManager_DARYL_CreateThing(THING_KIND_DESTRUCTIBLE, &dp);
                if (ent->thing != NULL) {
                    ent->thing->placement = ent;
                    dArgs.mode = ent->mode;
                    dArgs.count = 1;
                    dArgs.entries[0] = ent;
                    ActionDestructibleChangeMode(&dArgs);
                }
            }
            for (j = 0; j < activeQuads[i]->objects->numFXPoints; j++) {
                FXPointPlacement *ent = &activeQuads[i]->objects->fxPoints[j];
                if (ent->emitter != 0) {
                    *(Vec4Words *)fp.position = *(Vec4Words *)ent->position;
                    fp.type = ent->emitter;
                    *(Vec4Words *)fp.rotation = *(Vec4Words *)ent->rotation;
                    fp.range = ent->hasDrawDistance ? ent->drawDistance : 0.0f;
                    fp.owner = 0;
                    ent->thing = ThingManager_DARYL_CreateThing(THING_KIND_EMITTER, &fp);
                }
                if (ent->corona != NULL) {
                    CoronaHolder_Add(ent->corona, ent);
                }
                fxArgs.mode = ent->mode;
                fxArgs.count = 1;
                fxArgs.points[0] = ent;
                ActionFXPointChangeMode((s32 *)&fxArgs);
            }
        }
    }
}

/* Every ITEM_RESPAWN_TICK ms, counts down the respawn timers of the items placed in
 * the loaded quadrants and spawns the item (and its spawn effect) when one expires. */
void FileStreaming_HeartBeatItems(void)
{
    ItemThingParams itemParams __attribute__((aligned(16)));
    EventSeqParams effectParams __attribute__((aligned(16)));
    u32 quadIdx;
    u32 itemIdx;
    ItemPlacement *placement;
    ItemThing *thing;

    g_LoadedQuadrants[g_numQuadPacksInMemory] = g_pWorldQuadrant;
    g_itemTimer += g_iDeltaTimeMS;
    if (g_itemTimer > ITEM_RESPAWN_TICK) {
        g_itemTimer -= ITEM_RESPAWN_TICK;
        for (quadIdx = 0; quadIdx < g_numQuadPacksInMemory + 1; quadIdx++) {
            for (itemIdx = 0; itemIdx < g_LoadedQuadrants[quadIdx]->objects->numItems; itemIdx++) {
                placement = (ItemPlacement *)((u8 *)g_LoadedQuadrants[quadIdx]->objects->items + itemIdx * sizeof(ItemPlacement));
                if (placement->respawnTimer == 0 && placement->spawned != 0) continue;
                if (placement->def == NULL) continue;
                if (placement->thing != NULL) continue;
                if (placement->actionMode != ITEM_ACTION_ENABLE) continue;
                placement->respawnTimer -= ITEM_RESPAWN_TICK;
                if (placement->respawnTimer > 0) continue;
                placement->respawnTimer = 0;
                itemParams.pos = *(Vec4Words *)placement->position;
                ((f32 *)&itemParams.pos)[1] += placement->def->spawnHeight;
                itemParams.vel[0] = 0.0f;
                itemParams.vel[1] = 0.0f;
                itemParams.vel[2] = 0.0f;
                itemParams.def = placement->def;
                itemParams.rot[3] = 1.0f;
                itemParams.rot[0] = 0.0f;
                itemParams.rot[1] = 0.0f;
                itemParams.rot[2] = 0.0f;
                itemParams.drawDistance = placement->hasDrawDistance ? placement->drawDistance : 0.0f;
                itemParams.spawnFlag = placement->spawnFlag;
                thing = ThingManager_DARYL_CreateThing(THING_KIND_ITEM, &itemParams);
                if (thing == NULL) continue;
                placement->spawned = 1;
                if (GameSettings_GetCodeVariable(CODEVAR_ITEMS_RESPAWN_ONCE, 0) != 0 && GameSettings_GetCodeVariable(CODEVAR_ITEMS_RESPAWN_ALWAYS, 0) == 0) {
                    placement->linked = 0;
                }
                placement->thing = thing;
                thing->owner = placement;
                thing->placement = placement;
                thing->flags |= 1;
                if (placement->linked != 0) {
                    thing->owner = placement;
                }
                if (placement->def->spawnEffect == 0) continue;
                effectParams.type = (u8 *)placement->def->spawnEffect;
                *(Vec4Words *)effectParams.position = *(Vec4Words *)placement->position;
                *(Vec4Words *)effectParams.rotation = *(Vec4Words *)&itemParams.rot;
                effectParams.velocity[2] = 0.0f;
                effectParams.velocity[1] = 0.0f;
                effectParams.velocity[0] = 0.0f;
                effectParams.owner = 0;
                effectParams.timeScale = 0.0f;
                effectParams.unk4c = 0.0f;
                *(Vec4Words *)effectParams.zero = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, &effectParams);
            }
        }
    }
}

/* Queues unloaded quadrant packs for streaming and refreshes already-loaded ones;
   starts the loading thread if async is nonzero, otherwise loads synchronously. */
void FileStreaming_LoadQuadPacks(QuadPack **packs, u32 count, s8 async) {
    QuadPack **p;
    u32 i;
    QuadPack *pack;

    if ((s8)g_bLoadingThreadRunning != 0 || (u32)g_numQuadPacksToRelease != 0) {
        return;
    }
    p = packs;
    for (i = 0; i < count; p++, i++) {
        pack = *p;
        if (pack->root != 0 && pack->ready == 0) {
            DataPack_RefreshQuadPackPtrs(LOADED_WORLD->sharedPack, pack);
            (*p)->ready = 1;
        } else if (pack->numGX == 0) {
            pack->ready = 1;
        } else if (pack->ready == 0) {
            g_QuadrantsToLoad[g_numQuadPacksToLoad++] = pack;
        }
    }
    if ((u32)g_numQuadPacksToLoad != 0) {
        if (async != 0) {
            g_bLoadQuadrants = 1;
            g_bLoadingThreadRunning = 1;
            g_loadingThreadID = RunThread(FileStreaming_LoadingThread, 0x63);
        } else {
            LoadQuadrants(1);
        }
    }
}

/* Loading thread entry: runs any pending quadrant/data-pack load, clears the
   request flags, then ends the thread. */
void FileStreaming_LoadingThread(void) {
    int unused;
    g_bLoadingThreadRunning = 1;
    if ((s8)g_bLoadQuadrants != 0) {
        LoadQuadrants(0);
    }
    if ((s8)g_bLoadDataPack != 0) {
        LoadDataPack();
    }
    g_bLoadQuadrants = 0;
    g_bLoadDataPack = 0;
    g_bLoadingThreadRunning = 0;
    EndThread();
    unused = 0;
}

static inline void LoadQuadrants_LoadPacks(s32 refresh) {
    u32 i;
    QuadPack **p;
    QuadPack *pack;

    for (i = 0, p = g_QuadrantsToLoad; i < g_numQuadPacksToLoad; p++, i++) {
        if ((*p)->root == 0) {
            DataPack_LoadQuadPack(g_quadFileID, *p, g_worldData[0]->worldId);
            if ((s8)refresh != 0) {
                DataPack_RefreshQuadPackPtrs(LOADED_WORLD->sharedPack, *p);
                (*p)->ready = 1;
            }
        }
    }
}
/* Opens the world's quad pack file, checks its header (magic and format version),
   finds each quadrant's entry in the file's directory to set its size and offset,
   then loads the queued quadrant packs. */
void LoadQuadrants(s32 refresh) {
    static u8 tocHeader[1200]; /* quad file header / directory buffer */
    char quadFilePath[128];
    char worldName[128];
    char errorMsg[256];
    u8 *dirEntry;
    u32 entryIdx;
    s32 dataOffset;
    u32 packIdx;
    u32 dirIdx;
    s8 badFile;
    u32 numDirEntries;
    QuadPack *packEntry;
    u32 foundNumGX;
    s32 dirSize;
    QuadDirEntry *matched;
    u32 entryFlags;
    u32 entryType;
    u32 numGX;

    strcpy(worldName, g_worldData[0]->dirName);
    strcpy(quadFilePath, g_worldData[0]->dirName);
    strcat(quadFilePath, ".xgc");
    if (g_quadFileID == -1) {
        badFile = 0;
        g_quadFileID = File_Open(0, quadFilePath, 0, 0);
        if (g_quadFileID != -1) {
            File_Read(g_quadFileID, sizeof(QuadFileHeader), tocHeader);
            if ((((QuadFileHeader *)tocHeader)->magic0 + 0xFDFF0000 != 0xA0) || (((QuadFileHeader *)tocHeader)->magic1 + 0xFBFF0000 != 0xAE)) {
                badFile = 1;
            } else if (((QuadFileHeader *)tocHeader)->version != QUAD_FILE_VERSION) {
                Dprintf("\n*The world format is different %s. Packfile:%d,  Code:%d\n", g_worldData[0]->basePackName, ((QuadFileHeader *)tocHeader)->version, QUAD_FILE_VERSION);
                badFile = 1;
            } else {
                numDirEntries = ((QuadFileHeader *)tocHeader)->numEntries;
                dirSize = numDirEntries * sizeof(QuadDirEntry);
                File_Read(g_quadFileID, dirSize, tocHeader);
                dataOffset = dirSize + sizeof(QuadFileHeader);
                packIdx = 0;
                entryIdx = 0;
                while (packIdx < g_worldData[0]->numEntities) {
                    foundNumGX = 0;
                    packEntry = (QuadPack *)((u8 *)g_worldData[0]->entities + entryIdx);
                    dirEntry = tocHeader;
                    for (dirIdx = 0; dirIdx < numDirEntries; dirEntry += sizeof(QuadDirEntry), dirIdx++) {
                        entryType = ((QuadDirEntry *)dirEntry)->type;
                        entryFlags = ((QuadDirEntry *)dirEntry)->packKey;
                        numGX = entryFlags >> 16;
                        if (entryType == QUAD_DIR_QUADRANT && g_worldData[0]->worldId == ((QuadDirEntry *)dirEntry)->worldId && packEntry->packKey == entryFlags && numGX == packEntry->numGX) {
                            matched = (QuadDirEntry *)(tocHeader + dirIdx * sizeof(QuadDirEntry));
                            if (matched->version != QUAD_FILE_VERSION) {
                                Dprintf("\n*The world format is different %s. Packfile:%d,  Code:%d\n", g_worldData[0]->dirName, matched->version, QUAD_FILE_VERSION);
                            } else {
                                packEntry->fileSize = matched->size;
                                packEntry->fileOffset = dataOffset + matched->offset;
                            }
                            break;
                        }
                        if (entryType == QUAD_DIR_QUADRANT && g_worldData[0]->worldId == ((QuadDirEntry *)dirEntry)->worldId && (u16)packEntry->packKey == (u16)entryFlags) {
                            foundNumGX = numGX;
                        }
                    }
                    if (dirIdx == numDirEntries) {
                        if (foundNumGX == 0) {
                            sprintf(errorMsg, "The quadrant pack could not be found, Pack ID = %d Num GX = %d\nYou need to repack the world using the latest BrainCore\n", packEntry->packKey & 0xFFFF, packEntry->numGX);
                        } else {
                            sprintf(errorMsg, "The quadrant pack could not be found, Pack ID = %d Num GX = %d\nThe quadrant pack contains a pack with the same ID however the Num GX = %d\nYou need to repack the world using the latest BrainCore\n", packEntry->packKey & 0xFFFF, packEntry->numGX, foundNumGX);
                        }
                        Dprintf(errorMsg);
                    }
                    entryIdx += sizeof(QuadPack);
                    packIdx += 1;
                }
            }
        }
        if (badFile != 0 || g_quadFileID == -1) {
            g_numQuadPacksToLoad = 0;
            return;
        }
    }
    LoadQuadrants_LoadPacks(refresh);
    g_numQuadPacksToLoad = 0;
}

static inline void FileStreaming_InitPacks(void) {
    u32 i;
    s32 size;

    g_numQuadPacksInMemory = 0;
    g_numQuadPacksToLoad = 0;
    g_itemTimer = 0;
    for (i = 0; i < NUM_PACK_TYPES; i++) {
        if (i != PACK_TYPE_NO_TABLE && g_MaxStreamingDataPacks[i] != 0) {
            size = g_MaxStreamingDataPacks[i] * sizeof(StreamingDataPack);
            g_StreamingDataPacks[i] = (StreamingDataPack *)Allocate(size, 0, "");
            memset(g_StreamingDataPacks[i], 0, size);
        } else {
            g_StreamingDataPacks[i] = 0;
        }
    }
    g_pDataPackToLoad = 0;
}

/* Finds or allocates a slot in the pack table of `type`, reusing an already-loaded
 * pack with the same name and key (bumping its refcount), then loads it now or on
 * the loading thread. Returns the slot index, or -1 on failure. */
s32 FileStreaming_LoadDataPack(char *name, s32 type, s32 key, s32 loadAsync) {
    u32 i;
    u32 freeSlot;
    u32 threadRunning;

#define PACKS (g_StreamingDataPacks[type])
    freeSlot = -1;
    if (type >= NUM_PACK_TYPES || ((s8) g_bLoadingThreadRunning != 0 && (s8) loadAsync != 0)) {
        return -1;
    }
    if (PACKS == 0) {
        FileStreaming_InitPacks();
    }
    for (i = 0; i < g_MaxStreamingDataPacks[type]; i++) {
        if (PACKS[i].used != 0 && (u32) key == PACKS[i].key && strcmp(name, PACKS[i].name) == 0) {
            if (PACKS[i].refCount != 0) {
                if (PACKS[i].pack.sfxIds == 0) {
                    /* its load failed: free the slot */
                    PACKS[i].used = 0;
                    PACKS[i].refCount = 0;
                    PACKS[i].loaded = 0;
                    PACKS[i].initialized = 0;
                } else {
                    PACKS[i].refCount++;
                    return i;
                }
            }
        }
        if (freeSlot == -1 && PACKS[i].used == 0) {
            freeSlot = i;
        }
    }
    if (freeSlot == -1) {
        return -1;
    }
    PACKS[freeSlot].used = 1;
    PACKS[freeSlot].loaded = 0;
    PACKS[freeSlot].initialized = 0;
    PACKS[freeSlot].name = name;
    PACKS[freeSlot].key = key;
    PACKS[freeSlot].refCount = 1;
    PACKS[freeSlot].unk10 = 0;
    g_dataPackToLoadType = type;
    g_pDataPackToLoad = &PACKS[freeSlot];
    if ((s8) loadAsync != 0) {
        do {
            threadRunning = g_bLoadingThreadRunning;
        } while ((s8) threadRunning != 0);
        g_bLoadDataPack = 1;
        g_bLoadingThreadRunning = 1;
        g_loadingThreadID = RunThread(FileStreaming_LoadingThread, 0x63);
    } else {
        LoadDataPack();
    }
    return freeSlot;
#undef PACKS
}

/* Returns the slot of the pack of `type` whose name and key match, or -1. */
s32 FileStreaming_GetPackID(char *name, s32 type, s32 key) {
    StreamingDataPack *p;
    s32 off;
    s32 shift;
    u32 i;

    if (type >= NUM_PACK_TYPES) {
        return -1;
    }
    /* both tables indexed through one byte offset */
    shift = type * 4;
    i = 0;
    off = 0;
    while (i < *(u32 *)((u8 *)g_MaxStreamingDataPacks + shift)) {
        p = (StreamingDataPack *)(*(u8 **)((u8 *)g_StreamingDataPacks + shift) + off);
        if (p->used != 0 && (u32)key == p->key && (name == p->name || strcmp(name, p->name) == 0)) {
            return i;
        }
        off += sizeof(StreamingDataPack);
        i += 1;
    }
    return -1;
}

/* Releases every in-use pack of `type` (`flush` nonzero also releases them now).
 * Returns 0 for an unknown type, 1 otherwise. */
s32 FileStreaming_ReleaseAllDataPacks(s32 type, s8 flush) {
    u32 j;

    if (type >= NUM_PACK_TYPES) {
        return 0;
    }
    for (j = 0; j < (u32)g_MaxStreamingDataPacks[type]; j++) {
        s8 *base = (s8 *)g_StreamingDataPacks[type];
        if (base != 0) {
            StreamingDataPack *p = (StreamingDataPack *)(base + j * sizeof(StreamingDataPack));
            if (p->loaded != 0) {
                p->refCount = 1;
                FileStreaming_ReleaseDataPack(j, type);
            }
        }
    }
    if (flush != 0) {
        FileStreaming_HeartBeat();
        FileStreaming_HeartBeat();
    }
    return 1;
}

/* Drops a reference to a pack; when none are left, invalidates the things using
   its data, destroys its music and queues it for release. */
s32 FileStreaming_ReleaseDataPack(u32 index, s32 type) {
    StreamingDataPack *pack;
    if (type >= NUM_PACK_TYPES || index >= g_MaxStreamingDataPacks[type]) {
        return 0;
    }
    pack = &g_StreamingDataPacks[type][index];
    if (pack->used == 0) {
        return 1;
    }
    if (pack->loaded == 0) {
        pack->used = 0;
        return 1;
    }
    if (--pack->refCount != 0) {
        return 1;
    }
    pack = &g_StreamingDataPacks[type][index];
    if (pack->initialized == 0) {
        /* never initialized: its textures were not loaded */
        pack->pack.textureCount = 0;
    }
    pack = &g_StreamingDataPacks[type][index];
    ThingManager_Invalidate(pack->pack.data, pack->pack.data + pack->pack.size);
    pack = &g_StreamingDataPacks[type][index];
    if (pack->pack.songLoaded != 0) {
        ((void (*)(StreamingDataPack *))DestroyMusic)(pack);
    }
    pack = &g_StreamingDataPacks[type][index];
    g_pPacksToBeReleased[g_numDataPacksToRelease++] = pack;
    return 1;
}

/* Releases the data packs and quad packs queued for release, and clears both queues. */
void FileStreaming_HeartBeat(void) {
    u32 idx;

    for (idx = 0; idx < g_numDataPacksToRelease; idx++) {
        DataPack_ReleaseDataPack(&g_pPacksToBeReleased[idx]->pack);
        g_pPacksToBeReleased[idx]->used = 0;
    }
    g_numDataPacksToRelease = 0;
    for (idx = 0; idx < g_numQuadPacksToRelease; idx++) {
        DataPack_ReleaseQuadPack(g_pQuadPackToBeReleased[idx]);
    }
    g_numQuadPacksToRelease = 0;
}

/* Marks the pack at (type, index) as initialized, refreshing its pointers first when
   `refresh` is set and it hasn't been yet. Returns the pack, or NULL if the slot is
   out of range or not loaded. */
DataPack *FileStreaming_InitializeDataPack(u32 index, s32 type, s8 refresh) {
    s8 *base;
    s32 off;
    StreamingDataPack *p;
    if (type >= NUM_PACK_TYPES || index >= g_MaxStreamingDataPacks[type]) return 0;
    off = index * sizeof(StreamingDataPack);
    p = (StreamingDataPack *)((s8 *)g_StreamingDataPacks[type] + off);
    if (!p->used || !p->loaded) return 0;
    if (!p->initialized && refresh) DataPack_RefreshPtrs(&p->pack);
    base = (s8 *)g_StreamingDataPacks[type];
    /* byte store at the slot's start + 2 (the struct field form folds the 2 differently) */
    (off + base)[2] = 1;
    return &g_StreamingDataPacks[type][index].pack;
}

/* If a data pack request is pending, clears it, marks the pack as loaded and reads its file. */
void LoadDataPack(void) {
    u8 outInfo[8];
    StreamingDataPack *request = g_pDataPackToLoad;

    if (request != NULL) {
        g_pDataPackToLoad = 0;
        request->loaded = 1;
        DataPack_LoadFile((u32)request->name, &request->pack, g_dataPackToLoadType, request->key, outInfo);
    }
}
