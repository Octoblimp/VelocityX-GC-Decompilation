#ifndef TRACER_H
#define TRACER_H

#include "common.h"
#include "colorkey.h"

/* Tracers: ribbons that trail behind a moving thing (skid marks, light streaks).
   Each is a ring of nodes; every update adds a node at the thing's position and the
   older ones drift, fade and shrink. */

#define TRACER_MAX       32
#define TRACER_MAX_NODES 15

typedef struct TracerNode {
    f32 edgeA[4];               /* 0x00 one side of the ribbon (w = 1) */
    f32 edgeB[4];               /* 0x10 the other side */
    f32 velA[4];                /* 0x20 per-update drift of edgeA */
    f32 velB[4];                /* 0x30 per-update drift of edgeB */
    f32 u;                      /* 0x40 texture coordinate along the ribbon */
    u8 color[4];                /* 0x44 */
    struct TracerNode *next;    /* 0x48 */
    u8 pad4C[4];
} TracerNode;                   /* 0x50 */

typedef struct Tracer {
    TracerNode nodes[TRACER_MAX_NODES]; /* 0x000 */
    TracerNode *tail;           /* 0x4B0 oldest node */
    TracerNode *head;           /* 0x4B4 the node the next update writes */
    s8 colorStep[4];            /* 0x4B8 per-update fade of every node's colour */
    f32 uStep;                  /* 0x4BC per-update change of every node's u */
    f32 u;                      /* 0x4C0 u of the next node */
    u32 ageMs;                  /* 0x4C4 drives the colour keys */
    u32 frameTimeMs;            /* 0x4C8 drives the texture animation */
    u16 numNodes;               /* 0x4CC */
    u16 active;                 /* 0x4CE */
    u16 texture;                /* 0x4D0 0xFFFF: none */
    u16 blendMode;              /* 0x4D2 */
    u16 frame;                  /* 0x4D4 */
    u8 pad4D6[0x4E0 - 0x4D6];
} Tracer;                       /* 0x4E0 */

/* A tracer type from the level data. */
typedef struct TracerInfo {
    u8 pad00[0x20];
    u8 blendMode;               /* 0x20 */
    u8 axis;                    /* 0x21 the thing's axis the ribbon lies along */
    u8 pad22[0xE];
    f32 widthStart;             /* 0x30 */
    f32 widthEnd;               /* 0x34 */
    f32 uSpeed;                 /* 0x38 u per second */
    f32 vScale;                 /* 0x3C v of edge B (edge A has v 0) */
    f32 length;                 /* 0x40 u spanned by the whole ribbon */
    ColorKeyList colorsNew;     /* 0x44 colour of new nodes over the tracer's life */
    ColorKeyList colorsOld;     /* 0x4C colour they fade to */
    u32 numTextures;            /* 0x54 animation frames, 16 ms each */
    u32 *textures;              /* 0x58 */
} TracerInfo;

typedef struct TracerParams {
    f32 position[4];            /* 0x00 */
    u8 pad10[0x20];
    TracerInfo *info;           /* 0x30 */
} TracerParams;

/* The thing a tracer follows. */
typedef struct TracerThing {
    u8 pad00[0x10];
    f32 axes[3][4];             /* 0x10 orientation, one axis per row */
    f32 position[4];            /* 0x40 */
    u8 pad50[0x60];
    TracerInfo *info;           /* 0xB0 */
    s32 tracerIndex;            /* 0xB4 */
} TracerThing;


s32 Tracer_Init(TracerThing *thing, TracerParams *params);
s32 Tracer_Move(TracerThing *thing);
void Tracer_Release(TracerThing *thing);
void Tracer_ClearTracer(s32 index);
void Tracer_Render(TracerThing *thing);

#endif
