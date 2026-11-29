#ifndef WORLD_H
#define WORLD_H

#include "common.h"
#include "nav.h"
#include "player.h"
#include "quadpack.h"

/* The loaded world (level). */

typedef struct WorldBounds {
    f32 min[4];
    f32 max[4];
} WorldBounds;

/* Level settings. */
typedef struct WorldInfo {
    u8 fogMode;             /* 0x00 default fog (where no fog volume applies) */
    u8 pad01[0x13];
    f32 fogStart;           /* 0x14 */
    f32 fogEnd;             /* 0x18 */
    u8 pad1C[8];
    f32 reverbLevel;        /* 0x24 default reverb, 0-1 */
    f32 reverbWet;          /* 0x28 */
    f32 reverbParam;        /* 0x2C 0-1 */
    f32 musicVolume;        /* 0x30 scales the music actions' volume */
    f32 musicPitch;         /* 0x34 ... pitch */
    f32 musicTempo;         /* 0x38 ... tempo */
    f32 cameraLead;         /* 0x3C the camera's thing sits this many seconds of car velocity ahead */
    u8 pad40[0x28];
    f32 crashSpeedMin;      /* 0x68 car-car crashes faster than this spawn a crash effect */
    f32 crashSpeedMax;      /* 0x6C ... the last one at this speed */
    u8 pad70[0xC];
    u32 radarBlip;          /* 0x7C texture */
    u8 pad80[8];
    u32 lightTexture;       /* 0x88 */
    u8 pad8C[0x14];
    char *vehiclePack;      /* 0xA0 the level's cars, one script per car (DATAPACK_CAR): placed cars and
                               the cars of the Armageddon drop ships */
    char *wildCardPack;     /* 0xA4 */
    u8 padA8[0x18];
    u32 *fogColor;          /* 0xC0 default fog colour */
    void *cameraThing;      /* 0xC4 thing info of the thing each camera carries, NULL = none */
    u8 padC8[4];
    u32 pauseMenu;          /* 0xCC interface script, 0: the game cannot be paused */
    u8 padD0[0x20];
    u32 numCrashEffects;    /* 0xF0 */
    u32 *crashEffects;      /* 0xF4 event sequences, weakest crash first */
    u8 padF8[8];
    CameraPointList cameraPoints[2]; /* 0x100 default camera points: [1] for view format 2 */
} WorldInfo;

typedef struct VertexColorSeq {
    u8 data[0x10];
} VertexColorSeq;

/* A placed sound. */
typedef struct WorldSpeakerSound {
    u8 type;                /* 0x00 0: has a range */
    u8 pad01[7];
    f32 volume;             /* 0x08 */
    f32 pitch;              /* 0x0C */
    u8 pad10[4];
    s32 sound;              /* 0x14 */
    f32 *range;             /* 0x18 min, max */
} WorldSpeakerSound;

typedef struct WorldSpeaker {
    f32 position[4];        /* 0x00 */
    u8 pad10[4];
    WorldSpeakerSound *sound; /* 0x14 */
    u8 pad18[4];
    s32 mode;               /* 0x1C */
    u8 pad20[0xC];
    u32 thing;              /* 0x2C nonzero: a thing to create at the speaker */
} WorldSpeaker;

typedef struct WorldLight {
    f32 position[4];        /* 0x00 */
    void *light;            /* 0x10 */
} WorldLight;

typedef struct WorldPath {
    u8 pad00[4];
    u32 track;              /* 0x04: PhysicsTrack it moves along (PhysicalObjectParams.track) */
    f32 trackSpeed;         /* 0x08 */
    u32 model;              /* 0x0C: ThingModel */
    void *thing;            /* 0x10 the path thing made for it */
    u32 enabled;            /* 0x14 */
    u8 pad18;
    u8 hasDrawDistance;     /* 0x19 */
    u8 pad1A[2];
    f32 drawDistance;       /* 0x1C */
} WorldPath;

/* NavPoint: see nav.h */

typedef struct NavPointList {
    NavPoint *points;
    u32 count;
} NavPointList;

/* VolumeCell.types[]: the volume lists a cell keeps. */
#define VOLUME_TYPE_FORCE   1
#define VOLUME_TYPE_REVERB  2
#define VOLUME_TYPE_FOG     4
#define VOLUME_NUM_TYPES    7

/* WorldVolume.shape */
#define VOLUME_SHAPE_BSP    0 /* inside the BSP tree at bspNode */
#define VOLUME_SHAPE_SPHERE 1 /* within radiusSq of center */

/* A volume of the world's volume table (World.volumes, 0x30 bytes each): triggers, force
   boxes, reverb, fog and light volumes. */
typedef struct WorldVolume {
    u8 pad00[4];
    s32 mode;               /* 0x04: set by ActionVolumeChangeMode */
    union {
        s32 shape;          /* 0x08: VOLUME_SHAPE_* */
        u32 falloff;        /* 0x08: light volumes: nonzero = fades out between innerRadius and outerRadius */
    };
    u32 type;               /* 0x0C */
    f32 center[4];          /* 0x10 */
    f32 innerRadius;        /* 0x20 */
    union {
        f32 radiusSq;       /* 0x24 */
        f32 outerRadius;    /* 0x24 */
    };
    s32 bspNode;            /* 0x28 */
    union {
        void *params;       /* 0x2C: VolumeReverb / VolumeFog */
        struct Light *light; /* 0x2C */
    };
} WorldVolume;              /* 0x30 */

/* VOLUME_TYPE_REVERB volume parameters. */
typedef struct VolumeReverb {
    u32 channel;            /* 0x00: 0 or 1, anything else sets both */
    u16 level;              /* 0x04 */
    u16 param;              /* 0x06 */
} VolumeReverb;

/* VOLUME_TYPE_FOG volume parameters. */
typedef struct VolumeFog {
    u8 mode;                /* 0x00 */
    u8 pad01[3];
    f32 start;              /* 0x04 */
    f32 end;                /* 0x08 */
    u32 color;              /* 0x0C */
} VolumeFog;

/* One cell of the volume grid: a list of volumes per type. */
typedef struct VolumeCell {
    struct {
        u32 count;
        WorldVolume **list;
    } types[VOLUME_NUM_TYPES];
} VolumeCell;               /* 0x38 */

/* The world's volume grid (World.volumeGrid): which volumes touch which cell. */
typedef struct VolumeGrid {
    f32 origin[3];          /* 0x00 */
    u8 pad_0C[4];
    VolumeCell *cells;      /* 0x10 */
    s32 *cellIndex;         /* 0x14: cell per grid position */
    u8 pad_18[8];
    f32 cellSize[3];        /* 0x20 */
    s32 count[3];           /* 0x2C: positions per axis */
} VolumeGrid;

/* Script values the HUD can show (an interface object shows the one whose id matches its own). */
typedef struct WorldCounter {
    u8 pad00;
    u8 shown;               /* 0x01 */
    u8 id;                  /* 0x02 */
    u8 pad03;
    f32 value;              /* 0x04 */
    u8 pad08[4];
    u8 *owner;              /* 0x0C its first byte is WORLD_OBJECTIVE_KIND for a mission objective's value */
} WorldCounter;

typedef struct WorldScriptObject {
    u8 pad00;
    u8 shown;               /* 0x01 */
    u8 id;                  /* 0x02 */
    u8 countsUp;            /* 0x03 a timer: 0 counts down to 0, else counts up (TimerManager_Heartbeat) */
    u8 pad04[4];
    f32 time;               /* 0x08 a timer's time */
    u8 *owner;              /* 0x0C as WorldCounter.owner */
} WorldScriptObject;

/* A code variable shown by a mission objective. */
typedef struct WorldCodeRef {
    u32 variable;           /* 0x0 below WORLD_CODE_PER_PLAYER: indexed by the objective's player */
    u32 index;              /* 0x4 */
} WorldCodeRef;
#define WORLD_CODE_PER_PLAYER 0xA

/* WorldObjective.format: how the value replaces the text's '#' characters. */
#define WORLD_OBJECTIVE_TEXT    0  /* plain text */
#define WORLD_OBJECTIVE_COUNTER 1
#define WORLD_OBJECTIVE_TIMER   2  /* mm:ss */
#define WORLD_OBJECTIVE_CODE    3
#define WORLD_OBJECTIVE_KIND 0x17  /* WorldObjective.kind */

typedef struct WorldObjective {
    u8 format;              /* 0x00 WORLD_OBJECTIVE_* */
    u8 kind;                /* 0x01 WORLD_OBJECTIVE_KIND */
    u8 id;                  /* 0x02 the interface object that shows it */
    u8 pad03[9];
    WorldCounter *done;     /* 0x0C nonzero value: completed (show doneText) */
    union {
        WorldCounter *counter;
        WorldScriptObject *timer;
        WorldCodeRef *code;
    } source;               /* 0x10 */
    u32 *text;              /* 0x14 text source (pointer to the string) */
    u32 *doneText;          /* 0x18 */
} WorldObjective;

typedef struct WorldObjectiveRef {
    u32 player;             /* 0x0 */
    WorldObjective *objective; /* 0x4 */
} WorldObjectiveRef;

#define WILDCARD_NONE 0xFFFF /* ItemPlacement.wildCard: no wild card */

/* Teleporter.flags */
#define TELEPORTER_KEEP_ORIENTATION 0x1 /* destination: arrive turned relative to it, as entered */
#define TELEPORTER_KEEP_VELOCITY    0x2 /* destination: keep the speed */
#define TELEPORTER_BELOW            0x4 /* entered by dropping below it (or leaving the world), not by radius */
#define TELEPORTER_KEEP_OFFSET      0x8 /* destination: keep the offset from the teleporter */

/* A teleporter of the world (World.teleporters). */
typedef struct Teleporter {
    u8 xform[0x30];         /* 0x00: orientation rows; the 4x4 matrix continues with pos */
    f32 pos[3];             /* 0x30 */
    u8 pad3C[8];
    u32 effectType;         /* 0x44: effect thing spawned on arrival or departure, 0 = none */
    u32 spawnScript;        /* 0x48: World_InitTeleporters creates a thing from this script, 0 = none */
    f32 radius;             /* 0x4C */
    u32 destCount;          /* 0x50 */
    u32 flags;              /* 0x54: TELEPORTER_* */
    u32 *destinations;      /* 0x58: teleporter indices */
    s32 damage;             /* 0x5C: taken off health (never below 1) */
    void *spawnedThing;     /* 0x60: the thing created from spawnScript */
    u8 pad64[0xC];
} Teleporter;               /* 0x70 */

/* The loaded world. */
typedef struct World {
    WorldBounds *bounds;    /* 0x00 NULL until loaded */
    VolumeGrid *volumeGrid; /* 0x04 */
    u32 numPlacements;      /* 0x08 */
    VehiclePlacement *placements; /* 0x0C */
    u32 numPaths;           /* 0x10 */
    WorldPath *paths;       /* 0x14 */
    u8 pad18[8];
    u32 numEntities;        /* 0x20 */
    QuadPack *entities;     /* 0x24 the quadrants */
    u32 numSpeakers;        /* 0x28 */
    u8 *speakers;           /* 0x2C WorldSpeaker, 0x40 bytes each */
    u32 numTeleporters;     /* 0x30 */
    struct Teleporter *teleporters; /* 0x34 0x70 bytes each */
    u32 numLights;          /* 0x38 */
    u8 *lights;             /* 0x3C WorldLight, 0x20 bytes each */
    u32 numCreatureTiles;   /* 0x40 */
    struct CreatureTile *creatureTiles; /* 0x44 0x40 bytes each, see creature.h */
    u32 numCounters;        /* 0x48 */
    WorldCounter **counters; /* 0x4C */
    u32 numScriptObjects;   /* 0x50 */
    WorldScriptObject **scriptObjects; /* 0x54 */
    u32 numObjectives;      /* 0x58 */
    WorldObjectiveRef *objectives; /* 0x5C */
    u8 pad60[4];
    VertexColorSeq *colorSeqs; /* 0x64 */
    u32 numObjects;         /* 0x68 */
    WorldVolume *objects;   /* 0x6C: the volume table */
    u8 pad70[8];
    u32 *nav;               /* 0x78 */
    char *basePackName;     /* 0x7C DATAPACK_WORLD_BASE (also the world's file name) */
    s32 basePackKey;        /* 0x80 */
    char *sharedPackName;   /* 0x84 DATAPACK_WORLD_SHARED: the pack the quadrant packs point into */
    s32 sharedPackKey;      /* 0x88 */
    char *dirName;          /* 0x8C base name of its files (the quad pack file adds a suffix) */
    u32 worldId;            /* 0x90 quad file directory entries carry it */
    u8 pad94[8];
    WorldInfo *info;        /* 0x9C */
} World;

#ifndef WORLD_DATA_BYTE_ARRAY /* World.c declares g_worldData as bytes */
extern World *g_worldData[6]; /* [0]: the current world, see LoadedWorld */
#endif

/* g_worldData as a whole: the world and the data packs it was loaded from (LoadWorldProcess). */
typedef struct LoadedWorld {
    World *world;           /* 0x00 */
    u32 sweep;              /* 0x04 World_NextSweep counter */
    struct DataPack *pack;  /* 0x08 DATAPACK_WORLD: holds the World */
    struct DataPack *basePack; /* 0x0C DATAPACK_WORLD_BASE */
    struct DataPack *sharedPack; /* 0x10 DATAPACK_WORLD_SHARED */
    u8 loading;             /* 0x14 set when a world load starts */
} LoadedWorld;
#define LOADED_WORLD ((LoadedWorld *)g_worldData)

VehiclePlacement *World_GetTileCar(u32 index);
WorldSpeaker *World_GetTileSpeaker(u32 index);
WorldLight *World_GetTileLight(u32 index);
WorldPath *World_GetTilePath(u32 index);
WorldVolume *World_GetVolume(u32 index);
NavPointList *World_GetNavHolder(void);
void World_InitTeleporters(void);
void World_Unload(void);
void World_Render(void);

#endif
