/* Vertex colour sequences: animated vertex lighting of the level tiles. */

#include "common.h"

void VertexColorSeqManager_Create(void);
extern u8 g_worldData[];
extern f32 g_fDeltaTimeMS;
extern u8 g_worldData[24];
void VertexColorSeqManager_RemoveVertices();
void VertexColorSeqManager_Destroy(void);
void VertexColorSeqManager_AddVertices(void *seq);
typedef struct {
    void **sequence;  /* 0x00: sequence data, [1] = color key table */
    u8 keyState[0x24]; /* 0x04: playback state passed to ExtractColorKey */
    s32 lightColor;
    u8 pad_2c[0x34 - 0x2c];
} UnkStride34;
#define VERTEX_COLOR_MAX 64
/* .bss/.sbss come out in reverse definition order. */
void *g_pVertexColorSeqList[VERTEX_COLOR_MAX];
UnkStride34 g_VertexColorTiles[VERTEX_COLOR_MAX];
s32 g_iTotalVertexColorSeq;
u32 g_iTotalVertexColorTiles;
void ExtractColorKey(u8 *, u8 *, f32);


typedef struct VertexColorSeq {
    u32 pad0[2];
    u32 enabled; /* 0x08: 0 = off, 1 = on */
} VertexColorSeq;
typedef struct VertexColorSeqChangeAction {
    u32 mode;           /* 0 = off, 1 = on, 2 = toggle */
    u32 count;          /* number of targets */
    VertexColorSeq *targets[1];
} VertexColorSeqChangeAction;
/* Script action: switches each target vertex-colour sequence off, on or (mode 2) toggles it. */
s32 ActionVertexColorSeqChangeMode(u32 *a) {
    VertexColorSeqChangeAction *action = (VertexColorSeqChangeAction *)a;
    u32 i;
    u32 n = action->count;
    VertexColorSeq **p = (VertexColorSeq **)a;
    for (i = 0; i < n; i++) {
        VertexColorSeq *t = p[2];
        switch (action->mode) {
        case 0:
            t->enabled = 0;
            break;
        case 1:
            t->enabled = 1;
            break;
        case 2:
            if (t->enabled == 0) {
                t->enabled = 1;
            } else {
                t->enabled = 0;
            }
            break;
        }
        p++;
    }
    return 1;
}

/* Intentionally empty: stub, the manager needs no setup. */
void VertexColorSeqManager_Create(void) {
}

/* Resets the vertex color sequence and tile counts, discarding all entries. */
void VertexColorSeqManager_Destroy(void) {
    g_iTotalVertexColorSeq = 0;
    g_iTotalVertexColorTiles = 0;
}

void VertexColorSeqManager_Init(void) {
    typedef struct { u8 pad_00[0x14]; void *sequenceData; u8 pad_18[4]; u32 sequenceType; u8 pad_20[0x30]; } VertexColorSequenceEntry;
    typedef struct { u8 pad_00[0x20]; u32 sequenceCount; VertexColorSequenceEntry *sequences; u8 pad_28[0x38]; u32 tileCount; u8 *tileData; } VertexColorWorldData;
    VertexColorWorldData *world;
    u32 i;

    g_iTotalVertexColorSeq = 0;
    g_iTotalVertexColorTiles = 0;
    world = *(VertexColorWorldData **)g_worldData;
    if (world != NULL) {
        for (i = 0; i < world->tileCount; i++) {
            *(u8 **)((u8 *)g_VertexColorTiles + i * 0x34) = world->tileData + i * 0x10;
            *((u8 *)g_VertexColorTiles + i * 0x34 + 0x30) = 1;
            g_iTotalVertexColorTiles++;
        }
        world = *(VertexColorWorldData **)g_worldData;
        for (i = 0; i < world->sequenceCount; i++) {
            if (world->sequences[i].sequenceType == 0) {
                if ((*(VertexColorWorldData **)g_worldData)->sequences[i].sequenceData != NULL) {
                    VertexColorSeqManager_AddVertices((*(VertexColorWorldData **)g_worldData)->sequences[i].sequenceData);
                }
                break;
            }
        }
    }
}

/* Per-frame update: advances every vertex color tile's color key by the frame time. */
void VertexColorSeqManager_Heartbeat(void) {
    u32 tile;
    f32 deltaMs = g_fDeltaTimeMS;

    for (tile = 0; tile < (u32)g_iTotalVertexColorTiles; tile++) {
        ExtractColorKey(g_VertexColorTiles[tile].sequence[1], g_VertexColorTiles[tile].keyState, deltaMs);
    }
}

/* Appends a vertex color sequence to the global list, ignoring NULL. */
void VertexColorSeqManager_AddVertices(void *seq) {
    if (seq != 0) {
        int index = g_iTotalVertexColorSeq;
        g_iTotalVertexColorSeq = index + 1;
        *(void **)((u32)g_pVertexColorSeqList + (index << 2)) = seq;
    }
}

/* Removes a sequence from the manager's list by swapping in the last entry. */
void VertexColorSeqManager_RemoveVertices(void *seq) {
    u32 i;
    for (i = 0; i < (u32)g_iTotalVertexColorSeq; i++) {
        if (g_pVertexColorSeqList[i] == seq) {
            s32 last = --g_iTotalVertexColorSeq;
            g_pVertexColorSeqList[i] = g_pVertexColorSeqList[last];
            return;
        }
    }
}

/* Returns the index of the vertex color tile whose first word (its id) equals lightId, or -1 if none. */
s32 VertexColorSeqManager_GetLightIndex(u32 lightId) {
    u32 i = 0;
    u32 count = g_iTotalVertexColorTiles;
    while (i < count) {
        if (lightId == *(u32 *)((u8 *)g_VertexColorTiles + i * 0x34)) {
            return i;
        }
        i++;
    }
    return -1;
}

/* Writes the light color of vertex color tile `tileIndex` to *outColor, if the index is valid. */
void VertexColorSeqManager_GetLightColor(u32 tileIndex, s32 *outColor) {
    if (tileIndex < g_iTotalVertexColorTiles) {
        *outColor = g_VertexColorTiles[tileIndex].lightColor;
    }
}
