#ifndef QUADPACK_H
#define QUADPACK_H

#include "common.h"

/* World quadrants (World.entities): the streamed parts of a level, each with its
   own quad pack (loaded by DataPack_LoadQuadPack) and its placed objects. */

struct QuadPackHeader;
struct DestructiblePlacement;
struct ItemPlacement;
struct PhysicalObject;

/* An FX point placed in a quadrant (0x40 bytes): an emitter and/or a corona. */
typedef struct FXPointPlacement {
    f32 position[4];        /* 0x00 */
    f32 rotation[4];        /* 0x10 quaternion */
    u8 pad20[4];
    u8 *emitter;            /* 0x24 emitter type, 0 = none */
    void *corona;           /* 0x28 corona, NULL = none */
    f32 drawDistance;       /* 0x2C used when hasDrawDistance */
    struct PhysicalObject *thing; /* 0x30 the emitter spawned for it */
    u32 mode;               /* 0x34 see ActionFXPointChangeMode */
    u8 hasDrawDistance;     /* 0x38 */
    u8 roundStartMode;      /* 0x39 mode saved at the round start (GameRules_ResetEntity) */
    u8 pad3A[6];
} FXPointPlacement;

/* Argument block of ActionFXPointChangeMode (see Emitter.c). */
typedef struct FXPointAction {
    u32 mode;
    u32 count;
    FXPointPlacement *points[1];
} FXPointAction;

/* The objects placed in a quadrant: three lists of 0x40-byte placements. */
typedef struct QuadPackObjects {
    s8 active;              /* 0x00 their things exist (FileStreaming_SetActiveQuadrants) */
    u8 pad01[3];
    u32 numDestructibles;   /* 0x04 */
    struct DestructiblePlacement *destructibles; /* 0x08 */
    u32 numFXPoints;        /* 0x0C */
    FXPointPlacement *fxPoints; /* 0x10 */
    u32 numItems;           /* 0x14 */
    struct ItemPlacement *items; /* 0x18 wild card pickups */
} QuadPackObjects;

/* A quadrant of the world (0x50 bytes), streamed in and out as the cameras move. */
typedef struct QuadPack {
    u32 id;                 /* 0x00 */
    u8 pad04[8];
    u32 numGX;              /* 0x0C GX lists in its pack; 0 = nothing to load */
    u32 root;               /* 0x10 first word of the data; 0 = not loaded */
    void *vertexColorSeq;   /* 0x14 second word of the data (VertexColorSeqManager), may be NULL */
    u8 pad18[4];
    u32 bspNode;            /* 0x1C the area it covers, 0 for the part that is always loaded */
    u32 numRefs;            /* 0x20 */
    u32 *refs;              /* 0x24 quadrants loaded with it (ids, turned into indices into World.entities) */
    struct QuadPackHeader *header; /* 0x28 NULL when not loaded */
    u8 *data;               /* 0x2C its data block */
    QuadPackObjects *objects; /* 0x30 */
    s8 ready;               /* 0x34 loaded and its pointers refreshed */
    s8 visible;             /* 0x35 a camera is in it or in a quadrant that references it (World_Render) */
    u8 pad36[2];
    u32 packKey;            /* 0x38 low 16 bits: pack id, high 16: numGX (the quad file directory key) */
    u32 fileOffset;         /* 0x3C in the quad file, 0 = nothing to load */
    u32 fileSize;           /* 0x40 */
    u8 *memory;             /* 0x44 the allocation (header aligned up to 0x40 inside) */
    u8 pad48[8];
} QuadPack;                 /* 0x50 */

#endif
