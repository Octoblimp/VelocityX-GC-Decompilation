#include "common.h"
#include "TimeHandler.h"
#include "player.h"
#include "world.h"
#include "creature.h"
#include "camera.h"

/* The creature AI: wandering creatures spawned around the cameras, from creature tiles and
   from spawn volumes. */

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

extern CameraManager g_cameraManager;

/* Creatures are kept within this distance of a camera's focus, 150 units ahead of it. */
#define CREATURE_FOCUS_AHEAD    150.0f
#define CREATURE_RANGE_SQ       360000.0f       /* 600 units */
#define CREATURE_MIN_SPAWN_SQ   160000.0f       /* 400 units: not spawned in plain view */
#define CREATURE_NEAR_SQ        25.0f           /* 5 units: reached */

/* ---------------------------------------------------------------------------------------- */
/* Creature things and where they come from. */

/* The thing type a creature is made from. */
typedef struct CreatureDef {
    u8 pad00[0x44];
    u32 aiScripts[4];           /* 0x44: AI script per difficulty */
} CreatureDef;

/* A creature thing, as far as its AI is concerned. */
typedef struct CreatureThing {
    u8 pad000[0x30];
    f32 forward[4];             /* 0x030 */
    f32 position[4];            /* 0x040 */
    u8 pad050[0x24];
    u32 flags;                  /* 0x074: 0x1000 = being removed */
    u8 pad078[0x18];
    CreatureTile *tile;         /* 0x090: the tile it was spawned from */
    u8 pad094[0x120];
    s32 carried;                /* 0x1B4: nonzero while something holds it */
    u32 state;                  /* 0x1B8: bit 0 = scared */
    u8 pad1BC[4];
    f32 scale;                  /* 0x1C0: 1.0 when fully grown in */
} CreatureThing;

/* A point in a spawn volume. Creatures spawn on them and wander between linked ones. */
typedef struct SpawnPoint {
    f32 position[4];            /* 0x00 */
    u8 pad10[4];
    u32 enabled;                /* 0x14 */
    u32 numLinks;               /* 0x18 */
    struct SpawnPoint **links;  /* 0x1C */
} SpawnPoint;

typedef struct CreatureDefList {
    u32 count;
    CreatureDef **defs;
} CreatureDefList;

typedef struct SpawnVolumeData {
    u8 disabled;                /* 0x00 */
    u8 pad01[3];
    u32 maxCreatures;           /* 0x04 */
    CreatureDefList *defs;      /* 0x08: the creatures it spawns, picked at random */
    u32 numPoints;              /* 0x0C */
    SpawnPoint **points;        /* 0x10 */
} SpawnVolumeData;

/* A volume of type VOLUME_CREATURE_SPAWN (VolumeManager_GetVolumeTypeByIndex). */
typedef struct Volume {
    u8 pad00[4];
    u32 enabled;                /* 0x04 */
    u8 pad08[0x24];
    SpawnVolumeData *data;      /* 0x2C */
} Volume;

#define VOLUME_CREATURE_SPAWN 5
#define MAX_SPAWN_VOLUMES     256
#define MAX_SPAWN_POINTS      32

/* What has been spawned in a spawn volume. */
typedef struct SpawnVolume {
    Volume *volume;             /* 0x00 */
    u32 count;                  /* 0x04: creatures in it */
    u32 lastPoint;              /* 0x08: last point spawned at, the search starts after it */
    u32 pointCounts[MAX_SPAWN_POINTS]; /* 0x0C: creatures from each point */
} SpawnVolume;                  /* 0x8C */

/* A car the creatures keep an eye on. */
typedef struct NearestCar {
    PlayerCar *car;             /* 0x00 NULL ends the list */
    u8 pad04[0xC];
    f32 position[4];            /* 0x10 a little ahead of the car */
    f32 speedSq;                /* 0x20 */
    f32 fearRange;              /* 0x24 */
    u8 pad28[8];
} NearestCar;                   /* 0x30 */

#define MAX_NEAREST_CARS 8

/* An AI script, as the creature AI reads it. */
typedef struct AIScript {
    u8 pad00[0x18];
    f32 alertRangeSq;           /* 0x18: cars nearer than this are noticed */
} AIScript;

/* A creature AI player: a Player slot (with the AI's controls at its start) followed by the
   creature AI's own state. */
typedef struct AICreature {
    u8 pad00;
    s8 throttle;                /* 0x01 */
    u8 pad02[2];
    f32 heading;                /* 0x04: wanted heading, radians */
    f32 speed;                  /* 0x08 */
    u8 pad0C[8];
    u8 sprint;                  /* 0x14 */
    u8 pad15[0x17];
    CreatureThing *creature;    /* 0x2C NULL while not spawned */
    u8 pad30[0x3C];
    u32 flags;                  /* 0x6C as Player */
    u8 pad70[0x38];
    CreatureTile *tile;         /* 0xA8: the tile it was spawned from, NULL if a volume */
    u8 padAC[4];
    struct AICreature *next;    /* 0xB0 player list */
    struct AICreature *prev;    /* 0xB4 */
    struct AICreature *self;    /* 0xB8 */
    void (*asyncHeartbeat)(struct AICreature *); /* 0xBC */
    u8 padC0[4];
    u8 unkC4;
    u8 padC5[3];
    s32 thinkDelay;             /* 0xC8: ms before the AI looks again */
    s8 paused;                  /* 0xCC */
    u8 state;                   /* 0xCD: CREATURE_* */
    u8 padCE[2];
    AIScript *script;           /* 0xD0 */
    struct AICreature *ringNext; /* 0xD4: the ring of creature AIs */
    SpawnVolume *volume;        /* 0xD8: the volume it was spawned in, NULL if a tile */
    u32 volumePoint;            /* 0xDC: the point in it, -1 if a tile */
    SpawnPoint *target;         /* 0xE0: the point it is heading for */
    NearestCar *nearestCar;     /* 0xE4 */
    f32 nearestCarDist;         /* 0xE8 */
    u8 wanderTime;              /* 0xEC: frames before it picks a new wander */
    u8 sprinting;               /* 0xED */
    u8 padEE[2];
    f32 speedScale;             /* 0xF0: below 0 it backs off */
    f32 wanderHeading;          /* 0xF4 */
    u32 leaving;                /* 0xF8: heading off to a point to be removed */
    s32 unkFC;
} AICreature;                   /* 0x100 */

/* AICreature.state */
#define CREATURE_FREE    0
#define CREATURE_SPAWNED 2
#define CREATURE_INIT    3

/* A position copied word by word. */
typedef struct Vec4Bits {
    u32 x, y, z, w;
} Vec4Bits;

/* The parameters ThingManager_DARYL_CreateThing takes for a creature. */
typedef struct CreatureCreate {
    Vec4Bits position;
    f32 angle;
    CreatureDef *def;
    AICreature *owner;
} CreatureCreate;

#define THING_CREATURE 7

/* ---------------------------------------------------------------------------------------- */

void PSVECAdd(f32 *a, f32 *b, f32 *ab);
void PSVECScale(f32 *src, f32 scale, f32 *dst);
f32 PSVECSquareMag(f32 *v);
f32 PSVECSquareDistance(f32 *a, f32 *b);
f32 ArcTan(f32 x, f32 y);
void MemClr32(void *dst, s32 size);

void Player_SetThing(void *player, void *thing);
void AI_Init(void);
Player *PlayerManager_NewAIPlayer(AIPlayerParams *params);
void AI_Reset(u8 *player);
void AI_AsyncHeartbeat(void *player);
void Control_ClearControl(void *player);
s32 GameSettings_GetDifficulty(void);
void *ThingManager_DARYL_CreateThing(s32 type, void *params);
s32 ThingManager_GetActiveCars(PlayerCar **cars, s32 max);
void Creature_Release(CreatureThing *creature);
u32 World_GetTotalTiles_Creature(void);
CreatureTile *World_GetTileCreature(u32 index);
s32 VolumeManager_GetNumVolumesOfType(u32 type);
Volume *VolumeManager_GetVolumeTypeByIndex(u32 type, u32 index);
s8 IsPointWithinVolume(f32 *point, Volume *volume, f32 *out);

static void AI_Creature_AsyncHeartbeat(AICreature *self);

static u32 gs_currentVolume[2];        /* [0] the spawn volume last spawned in */
u32 g_volumeTotal;              /* spawn volumes in the level, -1 before the first update */
u32 gs_nearestCarUpdate;        /* the nearest car whose speed is updated next */
u32 gs_creatureTile;            /* the creature tile last tried */
static AICreature *gs_pCurrentAICreature;
static SpawnVolume gs_aSpawnVolumes[MAX_SPAWN_VOLUMES];

/* The point a camera's creatures are kept around: CREATURE_FOCUS_AHEAD in front of it. */
#define CAMERA_FOCUS(camera, focus)                                                 \
    PSVECScale((camera)->fwd, CREATURE_FOCUS_AHEAD, focus);                     \
    PSVECAdd((camera)->pos, focus, focus)

/* Takes the creature out of play once no camera is near it (or its thing is going away).
   Returns 1 if it was. */
static s32 AI_Creature_Deactivate(AICreature *self) {
    f32 focus[3] __attribute__((aligned(16)));
    CreatureThing *creature;
    Camera *camera;
    CameraManager *cameras;
    u32 i;
    f32 *position;
    f32 dist;
    f32 minDist;

    creature = self->creature;
    if (creature != NULL && !(creature->flags & 0x1000)) {
        minDist = CREATURE_RANGE_SQ;
        position = creature->position;
        cameras = &g_cameraManager;
        camera = cameras->cameras;
        for (i = 0; i < cameras->numCameras; camera++, i++) {
            CAMERA_FOCUS(camera, focus);
            dist = PSVECSquareDistance(focus, position);
            if (minDist > dist) {
                minDist = dist;
            }
        }
        if (CREATURE_RANGE_SQ == minDist) {
            SpawnVolume *volume;
            CreatureTile *tile;

            self->state = CREATURE_FREE;
            volume = self->volume;
            if (volume != NULL) {
                volume->count--;
                self->volume->pointCounts[self->volumePoint]--;
            } else {
                /* let its tile spawn again */
                creature = self->creature;
                tile = creature->tile;
                if (tile != NULL && creature->carried == 0 && self->leaving == 0) {
                    tile->available = 1;
                    self->creature->tile->creature = NULL;
                }
            }
            Creature_Release(self->creature);
            return 1;
        }
    } else {
        SpawnVolume *volume;

        self->state = CREATURE_FREE;
        volume = self->volume;
        if (volume != NULL) {
            volume->count--;
            self->volume->pointCounts[self->volumePoint]--;
        }
        return 1;
    }
    return 0;
}

static void AI_Creature_Reset(AICreature *self) {
    AI_Reset((u8 *)self);
    self->nearestCar = NULL;
    self->wanderTime = 0;
    self->unkFC = 0;
    self->leaving = 0;
    self->state = CREATURE_FREE;
    self->thinkDelay = 0;
    self->volume = NULL;
    self->volumePoint = -1;
    self->target = NULL;
    self->speedScale = (f32)(rand() % 251 + 750) / 1000.0f;
    if (rand() % 4) {
        self->sprinting = 1;
    } else {
        self->sprinting = 0;
    }
}

/* Spawns the creature: at point pointIndex of a spawn volume, as a creature picked at random
   from the volume's list and turned any way, or (pointIndex -1) as a creature tile says.
   Returns 1 if the creature thing was made. */
static s32 AI_Creature_Spawn(AICreature *self, void *from, s32 pointIndex) {
    CreatureCreate params[1] __attribute__((aligned(16)));
    u32 index = pointIndex;
    SpawnVolumeData *data;
    CreatureThing *creature;

    AI_Creature_Reset(self);
    self->script = NULL;
    if (index != -1) {
        CreatureDefList *defs;

        self->volume = from;
        data = ((SpawnVolume *)from)->volume->data;
        self->target = data->points[index];
        defs = data->defs;
        params->def = defs->defs[(u32)rand() % defs->count];
        params->position = *(Vec4Bits *)self->target;
        params->angle = 0.017453292f * (f32)(rand() % 360);
        self->tile = NULL;
    } else {
        CreatureTile *tile = from;

        params->def = tile->def;
        params->position = *(Vec4Bits *)tile;
        params->angle = tile->angle;
        self->volume = NULL;
        self->tile = tile;
        switch (GameSettings_GetDifficulty()) {
        case 0: self->script = (AIScript *)tile->aiScripts[0]; break;
        case 1: self->script = (AIScript *)tile->aiScripts[1]; break;
        case 2: self->script = (AIScript *)tile->aiScripts[2]; break;
        case 3: self->script = (AIScript *)tile->aiScripts[3]; break;
        }
    }
    params->owner = self;
    ((f32 *)&params->position)[1] += 0.1f; /* just off the ground */
    if (self->script == NULL && params->def != NULL) {
        switch (GameSettings_GetDifficulty()) {
        case 0: self->script = (AIScript *)params->def->aiScripts[0]; break;
        case 1: self->script = (AIScript *)params->def->aiScripts[1]; break;
        case 2: self->script = (AIScript *)params->def->aiScripts[2]; break;
        case 3: self->script = (AIScript *)params->def->aiScripts[3]; break;
        }
    }
    creature = ThingManager_DARYL_CreateThing(THING_CREATURE, params);
    if (creature != NULL) {
        self->state = CREATURE_SPAWNED;
        self->thinkDelay = 1;
        self->volumePoint = index;
        Player_SetThing(params->owner, creature);
        self->flags |= 0x100;
        creature->tile = self->tile;
        return 1;
    }
    return 0;
}

/* If a creature AI is free, spawns it in the next spawn volume (round-robin) that has room, at
   its next point that is short of its share of the volume's creatures and is out of plain view
   but in range of a camera. */
static void AI_Creature_PopulateVolumes(void) {
    u32 volIdx;
    u32 pointIdx;
    SpawnVolumeData *data;
    SpawnPoint *point;
    AICreature *creature = gs_pCurrentAICreature;
    AICreature *start = creature;
    u32 numPoints;
    Volume *volume;
    u32 i;
    f32 minDist, dist;
    f32 focus[4] __attribute__((aligned(16)));

    while (creature->state != CREATURE_FREE && (creature = creature->ringNext) != start) {
    }
    if (creature->state != CREATURE_FREE) {
        return;
    }
    volIdx = gs_currentVolume[0];
    do {
        volIdx++;
        if (volIdx == g_volumeTotal) {
            volIdx = 0;
        }
        volume = gs_aSpawnVolumes[volIdx].volume;
        data = volume->data;
        if (volume->enabled && data->maxCreatures != gs_aSpawnVolumes[volIdx].count &&
            data->numPoints && !data->disabled) {
            pointIdx = gs_aSpawnVolumes[volIdx].lastPoint;
            do {
                numPoints = data->numPoints;
                pointIdx++;
                if (pointIdx == numPoints) {
                    pointIdx = 0;
                }
                point = data->points[pointIdx];
                if (point->enabled == 0) {
                    continue;
                }
                {
                    u32 volCount = data->maxCreatures;
                    u32 pointCount = gs_aSpawnVolumes[volIdx].pointCounts[pointIdx];
                    if ((f32)pointCount >= 1.0f + (f32)(volCount / numPoints)) {
                        continue;
                    }
                }
                minDist = CREATURE_RANGE_SQ;
                for (i = 0; i < g_cameraManager.numCameras; i++) {
                    CAMERA_FOCUS(&g_cameraManager.cameras[i], focus);
                    dist = PSVECSquareDistance(focus, point->position);
                    if (minDist > dist) {
                        minDist = dist;
                    }
                }
                if (minDist > CREATURE_MIN_SPAWN_SQ && minDist < CREATURE_RANGE_SQ) {
                    gs_currentVolume[0] = volIdx;
                    gs_aSpawnVolumes[volIdx].lastPoint = pointIdx;
                    if ((s8)AI_Creature_Spawn(creature, &gs_aSpawnVolumes[volIdx], pointIdx)) {
                        creature->volume->count++;
                        creature->volume->pointCounts[pointIdx]++;
                    }
                    return;
                }
            } while (pointIdx != gs_aSpawnVolumes[volIdx].lastPoint);
        }
    } while (volIdx != gs_currentVolume[0]);
}

static NearestCar gs_aNearestCars[MAX_NEAREST_CARS];

static inline void AI_Creature_InitSpawnVolumes(void) {
    SpawnVolume *volume = gs_aSpawnVolumes;
    u32 i;

    for (i = 0; i < g_volumeTotal; i++) {
        volume->volume = VolumeManager_GetVolumeTypeByIndex(VOLUME_CREATURE_SPAWN, i);
        volume++;
    }
}

/* Copies the cars into gs_aNearestCars, each with a point a little ahead of it. Returns how
   many. */
static inline u32 AI_Creature_SetNearestCars(PlayerCar **cars, u32 numCars) {
    NearestCar *nearest = gs_aNearestCars;
    PlayerCar **car = cars;
    u32 i;

    for (i = 0; i < numCars; i++) {
        nearest->car = *car;
        PSVECScale((*car)->velocity, 0.18f, nearest->position);
        PSVECAdd((*car)->position, nearest->position, nearest->position);
        car++;
        nearest++;
    }
    return i;
}

/* Finds the nearest car within the current creature's alert range. A new one makes it think
   again at once, at a new speed. */
static inline void AI_Creature_FindNearestCar(void) {
    NearestCar *nearest;
    u32 i;
    AICreature *ai;
    f32 best, dist;

    ai = gs_pCurrentAICreature;
    nearest = gs_aNearestCars;
    best = ai->script->alertRangeSq;
    for (i = 0; i < MAX_NEAREST_CARS; i++) {
        if (nearest->car == NULL) {
            break;
        }
        dist = PSVECSquareDistance(ai->creature->position, nearest->position);
        if (best > dist) {
            if (ai->nearestCar != nearest) {
                ai->nearestCar = nearest;
                ai->speedScale = (f32)(rand() % 501 + 750) / 1000.0f;
                ai->wanderTime = 0;
                ai->thinkDelay = 1;
            }
            ai->nearestCarDist = best;
            best = dist;
        }
        nearest++;
    }
}

/* The AI's update for the creatures. The first time, it sets up the spawn volumes and the ring
   of creature AIs. Then it keeps track of the cars, lets a few creatures notice the nearest
   ones (or go away if out of range), spawns a free creature on a creature tile near a camera,
   and fills the spawn volumes. */
void AI_Creature_AsyncProcess(void) {
    u32 i;
    u32 numCars;

    if (g_volumeTotal == -1) {
        AICreature *ai;
        AIPlayerParams params;

        gs_pCurrentAICreature = NULL;
        g_volumeTotal = VolumeManager_GetNumVolumesOfType(VOLUME_CREATURE_SPAWN);
        if (g_volumeTotal != 0) {
            gs_currentVolume[0] = 0;
            MemClr32(gs_aSpawnVolumes, g_volumeTotal * sizeof(SpawnVolume));
            AI_Creature_InitSpawnVolumes();
        } else if (World_GetTotalTiles_Creature() == 0) {
            goto noCreatures;
        }
        MemClr32(gs_aNearestCars, sizeof(gs_aNearestCars));
        for (i = 0; i < 1; i++) {
            params.script = i;
            params.kind = AI_KIND_CREATURE;
            ai = (AICreature *)PlayerManager_NewAIPlayer(&params);
            if (gs_pCurrentAICreature == NULL) {
                gs_pCurrentAICreature = ai;
                ai->ringNext = ai;
            } else {
                ai->ringNext = gs_pCurrentAICreature->ringNext;
                gs_pCurrentAICreature->ringNext = ai;
            }
            ai->state = i;
        }
    }
noCreatures:
    if (gs_pCurrentAICreature != NULL) {
        PlayerCar *cars[8];
        NearestCar *nearest;

        numCars = ThingManager_GetActiveCars(cars, 9);
        if (numCars != 0) {
            i = AI_Creature_SetNearestCars(cars, numCars);
            if (i < MAX_NEAREST_CARS) {
                gs_aNearestCars[i].car = NULL;
            }
            /* one car a frame: the faster it goes, the nearer it must come to be noticed */
            if (gs_nearestCarUpdate >= numCars) {
                gs_nearestCarUpdate = 0;
            }
            gs_aNearestCars[gs_nearestCarUpdate].speedSq =
                PSVECSquareMag(gs_aNearestCars[gs_nearestCarUpdate].car->velocity);
            {
                f32 one = 1.0f;

                nearest = &gs_aNearestCars[gs_nearestCarUpdate];
                if (nearest->speedSq > one) {
                    nearest->fearRange = 400.0f * (one - nearest->speedSq / 100000.0f);
                } else {
                    nearest->fearRange = 400.0f;
                }
            }
            gs_nearestCarUpdate++;
        }

        for (i = 0; i < 10; i++) {
            AICreature *ai = gs_pCurrentAICreature;

            if (ai->state != CREATURE_FREE && ai->leaving == 0 &&
                (s8)AI_Creature_Deactivate(ai) == 0) {
                AI_Creature_FindNearestCar();
            }
            gs_pCurrentAICreature = gs_pCurrentAICreature->ringNext;
        }

        if (World_GetTotalTiles_Creature() != 0) {
            AICreature *start = gs_pCurrentAICreature;
            AICreature *ai = start;

            do {
                if (ai->state == CREATURE_FREE) {
                    break;
                }
                ai = ai->ringNext;
            } while (ai != start);
            if (ai->state == CREATURE_FREE) {
                CreatureTile *tile;

                gs_creatureTile++;
                if (gs_creatureTile >= World_GetTotalTiles_Creature()) {
                    gs_creatureTile = 0;
                }
                tile = World_GetTileCreature(gs_creatureTile);
                if (tile->available != 0 && tile->creature == NULL) {
                    u32 j;
                    Camera *camera = g_cameraManager.cameras;
                    f32 focus[4];

                    for (j = 0; j < g_cameraManager.numCameras; j++) {
                        CAMERA_FOCUS(camera, focus);
                        if (CREATURE_RANGE_SQ > PSVECSquareDistance(focus, tile->position)) {
                            if ((s8)AI_Creature_Spawn(ai, tile, -1)) {
                                ai->creature->tile = tile;
                                tile->creature = ai->creature;
                                tile->available = 0;
                            }
                            break;
                        }
                        camera++;
                    }
                }
            }
        }

        if (g_volumeTotal != 0) {
            AI_Creature_PopulateVolumes();
        }
    }
}

void AI_Creature_Heartbeat(void) {
}

#pragma push
/* Heads for a point at full throttle (backwards if speedScale is below 0). */
static void AI_Creature_SteerToward(AICreature *self, SpawnPoint *target) {
    f32 heading;
    f32 diff;

    heading = ArcTan(target->position[0] - self->creature->position[0],
                     target->position[2] - self->creature->position[2]);
    self->heading = heading;
    diff = ArcTan(self->creature->forward[0], self->creature->forward[2]) - heading;
    while (diff > 3.1415927f) {
        diff -= 6.2831855f;
    }
    while (diff < -3.1415927f) {
        diff += 6.2831855f;
    }
    if (self->speedScale >= 0.0f) {
        self->throttle = 127;
    } else {
        self->throttle = -127;
    }
}

static s32 AI_Creature_IsNear(f32 *a, f32 *b) {
    return PSVECSquareDistance(a, b) < CREATURE_NEAR_SQ;
}

#pragma opt_common_subs off
/* A spawn volume creature: inside its volume it wanders, now and then picking a new speed and
   heading (sometimes backing off); outside it, it heads back to its target point. */
static void AI_Creature_VolumeState(AICreature *self) {
    f32 out[2];
    u8 roll;

    if (IsPointWithinVolume(self->creature->position, self->volume->volume, out) != 0 ||
        self->target->enabled == 0) {
        if (self->wanderTime == 0) {
            roll = rand() % 50;
            if (roll == 0) {
                self->speedScale = (f32)(rand() % 501 + 500) / -1000.0f;
                self->wanderHeading = 0.017453292f * (f32)(rand() % 360 - 180);
                self->sprinting = 0;
            } else if (roll < 3) {
                self->speedScale = (f32)(rand() % 251 + 750) / 1000.0f;
                self->sprinting = 0;
            } else {
                self->speedScale = (f32)(rand() % 251 + 750) / 1000.0f;
                self->wanderHeading = 0.017453292f * (f32)(rand() % 360 - 180);
                if (rand() % 4) {
                    self->sprinting = 1;
                } else {
                    self->sprinting = 0;
                }
            }
            self->wanderTime = (u8)(rand() % 128 + 127);
        }
        self->heading = self->wanderHeading;
        self->throttle = (s8)(127.0f * self->speedScale);
    } else {
        if (self->speedScale <= 0.75f) {
            self->speedScale = (f32)(rand() % 251 + 750) / 1000.0f;
        }
        self->thinkDelay = 250;
        AI_Creature_SteerToward(self, self->target);
        self->wanderTime = (u8)(rand() % 128 + 127);
        self->wanderHeading = self->heading;
    }
    if ((s8)self->sprinting != 0) {
        self->sprint = 0xFF;
    }
}
#pragma pop

/* The creature's AI update: moves its target on along the links when reached; a leaving
   creature heads for a point and is removed there; a scared one runs about at random; a tile
   creature that has strayed heads back to its tile; a volume creature wanders its volume. */
static void AI_Creature_AsyncHeartbeat(AICreature *self) {
    SpawnVolumeData *data;
    SpawnPoint *point;
    f32 heading;
    f32 diff;

    if (self->state == CREATURE_FREE || self->paused != 0 || self->creature == NULL) {
        self->thinkDelay = 0;
        return;
    }
    AI_AsyncHeartbeat(self);
    Control_ClearControl(self);
    if (self->target != NULL &&
        (self->target->enabled == 0 ||
         AI_Creature_IsNear(self->target->position, self->creature->position))) {
        point = self->target;
        if (point->numLinks != 0) {
            point = point->links[(u32)rand() % point->numLinks];
            if (point->enabled != 0) {
                self->target = point;
            }
        }
    }
    if (self->leaving != 0) {
        if (self->unkFC != 0 || 1.0f != self->creature->scale) {
            self->thinkDelay = 1000;
        } else {
            /* a leaving creature's volume field holds the volume data it is to leave by */
            data = (SpawnVolumeData *)self->volume;
            if (self->target == NULL) {
                if (data->numPoints == 0) {
                    goto done;
                }
                self->target = data->points[(u32)rand() % data->numPoints];
            }
            if (AI_Creature_IsNear(self->target->position, self->creature->position)) {
                Creature_Release(self->creature);
                self->state = CREATURE_FREE;
            } else {
                self->thinkDelay = 250;
                point = self->target;
                heading = ArcTan(point->position[0] - self->creature->position[0],
                                 point->position[2] - self->creature->position[2]);
                self->heading = heading;
                diff = ArcTan(self->creature->forward[0], self->creature->forward[2]) - heading;
                while (diff > 3.1415927f) {
                    diff -= 6.2831855f;
                }
                while (diff < -3.1415927f) {
                    diff += 6.2831855f;
                }
                if (self->speedScale >= 0.0f) {
                    self->throttle = 127;
                } else {
                    self->throttle = -127;
                }
                self->sprint = 0xFF;
            }
        }
    } else if (self->creature->state & 1) {
        /* scared: run about */
        if (self->wanderTime == 0) {
            self->speedScale = (f32)(rand() % 201 + 800) / 1000.0f;
            self->wanderHeading = 0.017453292f * (f32)(rand() % 360 - 180);
            self->sprinting = 1;
            self->wanderTime = (u8)(rand() % 64 + 64);
        }
        self->heading = self->wanderHeading;
        if (self->speedScale >= 0.0f) {
            self->throttle = 127;
        } else {
            self->throttle = -127;
        }
        if ((s8)self->sprinting != 0) {
            self->sprint = 0xFF;
        }
    } else if (self->nearestCar == NULL || self->nearestCar->car == NULL) {
        if (self->volumePoint == -1) {
            /* a tile creature: back to its tile */
            if (PSVECSquareDistance(self->creature->position,
                                    self->creature->tile->position) > CREATURE_NEAR_SQ) {
                CreatureTile *tile;
                CreatureThing *creature;

                creature = self->creature;
                tile = creature->tile;

                heading = ArcTan(tile->position[0] - creature->position[0],
                                 tile->position[2] - creature->position[2]);
                self->heading = heading;
                diff = ArcTan(self->creature->forward[0], self->creature->forward[2]) - heading;
                while (diff > 3.1415927f) {
                    diff -= 6.2831855f;
                }
                while (diff < -3.1415927f) {
                    diff += 6.2831855f;
                }
                if (self->speedScale >= 0.0f) {
                    self->throttle = 127;
                } else {
                    self->throttle = -127;
                }
                self->sprint = 0xFF;
                self->thinkDelay = 250;
            }
        } else {
            AI_Creature_VolumeState(self);
        }
    }
done:
    if (self->speedScale >= 0.0f) {
        self->speed = self->speedScale;
    } else {
        self->speed = -self->speedScale;
    }
}

/* Sets up a creature AI player; params->script is its place in the ring of creature AIs. */
void AI_Creature_Init(AICreature *self, AIPlayerParams *params) {
    AI_Init();
    *(u32 *)&self->script = params->script;
    self->self = self;
    self->asyncHeartbeat = AI_Creature_AsyncHeartbeat;
    self->unkC4 = 0;
    AI_Reset((u8 *)self);
    self->nearestCar = NULL;
    self->wanderTime = 0;
    self->unkFC = 0;
    self->leaving = 0;
    self->state = CREATURE_FREE;
    self->thinkDelay = 0;
    self->volume = NULL;
    self->volumePoint = -1;
    self->target = NULL;
    self->speedScale = (f32)(rand() % 251 + 750) / 1000.0f;
    if (rand() % 4) {
        self->sprinting = 1;
    } else {
        self->sprinting = 0;
    }
    self->state = CREATURE_INIT;
}
