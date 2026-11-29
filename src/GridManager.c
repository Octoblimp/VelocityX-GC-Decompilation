/* Grid: the spatial grid used to find nearby objects. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

/* The grid covers the world's XZ bounds with up to 16x16 cells. Every cell keeps one
 * linked list of references per layer (layerMask bit), so a query can pick which kinds
 * of object it wants. An object covering several cells owns one reference per cell. */
#define GRID_NUM_LAYERS  7
#define GRID_MAX_CELLS   256
#define GRID_NUM_REFS    0xFD0
#define GRID_NUM_OBJECTS 0x400

typedef struct GridRef GridRef;

typedef struct GridCell {
    /* 0x0 */ GridRef *refs; /* head of the cell's reference list */
    /* 0x4 */ s32 count;     /* number of references in the cell */
} GridCell;

/* What a query returns for each object found. */
typedef struct GridKey {
    /* 0x0 */ s32 layer;
    /* 0x4 */ void *object;
} GridKey;

/* Bounds are copied as four words. */
typedef struct GridWords {
    u32 a, b, c, d;
} GridWords;

/* One object's entry in one cell. */
struct GridRef {
    /* 0x00 */ GridKey key;
    /* 0x08 */ GridRef *next;     /* next in cell list / free list */
    /* 0x0C */ GridRef *cellPrev; /* previous in cell list */
    /* 0x10 */ GridRef *prevRef;  /* previous reference of the same object */
    /* 0x14 */ GridCell *cell;
};

/* A registered object: the handle Grid_AddObject returns. */
typedef struct GridObject {
    /* 0x00 */ GridKey key;
    /* 0x08 */ GridRef *lastRef; /* newest cell reference; older ones via prevRef */
    /* 0x0C */ u32 minX;
    /* 0x10 */ u32 maxX;
    /* 0x14 */ u32 minZ;
    /* 0x18 */ u32 maxZ;
    /* 0x1C */ struct GridObject *next; /* free list */
} GridObject;

typedef struct GridManager {
    /* 0x00000 */ GridCell cells[GRID_NUM_LAYERS][GRID_MAX_CELLS];
    /* 0x03800 */ u32 width;    /* cells along X */
    /* 0x03804 */ u32 height;   /* cells along Z */
    /* 0x03808 */ u32 numCells;
    /* 0x0380C */ u32 pad380C;
    /* 0x03810 */ f32 min[4];
    /* 0x03820 */ f32 max[4];
    /* 0x03830 */ f32 cellWidth;
    /* 0x03834 */ f32 cellHeight;
    /* 0x03838 */ GridRef refs[GRID_NUM_REFS];
    /* 0x1B3B8 */ GridRef *freeRefs;
    /* 0x1B3BC */ GridObject objects[GRID_NUM_OBJECTS];
    /* 0x233BC */ GridObject *freeObjects;
    /* 0x233C0 */ s32 numFreeObjects;
} GridManager;

/* Cell (x, z) of the grid, as Grid_PosToCell writes it. */
typedef struct GridCellPos {
    u32 z;
    u32 x;
} GridCellPos;

u8 gGridManager[144336];
#define GRID ((GridManager *)gGridManager)


void Dprintf(void *, ...);
void Grid_FreeObject(GridObject *);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Initialise the spatial grid: set dimensions and bounds, clear all cells, and build the free lists of reference nodes and object nodes. */
void Grid_Init(f32 *boundsMin, f32 *boundsMax, s32 width, s32 height, f32 unused) {
    GridCell *cells;
    u16 i;
    u16 j;

    GRID->width = width;
    GRID->height = height;
    GRID->numCells = width * height;
    *(GridWords *)&GRID->min = *(GridWords *)boundsMin;
    *(GridWords *)&GRID->max = *(GridWords *)boundsMax;
    GRID->cellWidth = (boundsMax[0] - boundsMin[0]) / (f32)(u32)width;
    GRID->cellHeight = (boundsMax[2] - boundsMin[2]) / (f32)(u32)height;
    for (i = 0; i < GRID_NUM_LAYERS; i++) {
        cells = GRID->cells[i];
        for (j = 0; j < GRID->numCells; j++) {
            cells[j].count = 0;
            cells[j].refs = 0;
        }
    }
    {
        GridManager *g = GRID;
        GRID->freeRefs = NULL;
        for (i = 0; i < GRID_NUM_REFS; i++) {
            g->refs[i].next = GRID->freeRefs;
            GRID->freeRefs = &g->refs[i];
        }
    }
    {
        GridManager *g = GRID;
        GRID->freeObjects = NULL;
        GRID->numFreeObjects = 0;
        for (i = 0; i < GRID_NUM_OBJECTS; i++) {
            g->objects[i].next = GRID->freeObjects;
            GRID->freeObjects = &g->objects[i];
            GRID->numFreeObjects++;
        }
    }
}
/* Releases the grid; nothing to free in this build (no-op). */
void Grid_Release(void) {

}

/* World position -> cell column/row, clamped to the grid. */
static inline void Grid_AddPosToCell(f32 *pos, s32 *outx, s32 *outz) {
    f32 fx;
    f32 fz;
    fx = (pos[0] - GRID->min[0]) / GRID->cellWidth;
    if (fx < 0.0f) {
        fx = 0.0f;
    } else if (fx >= (f32)GRID->width) {
        fx = (f32)GRID->width - 1.0f;
    }
    fz = (pos[2] - GRID->min[2]) / GRID->cellHeight;
    if (fz < 0.0f) {
        fz = 0.0f;
    } else if (fz >= (f32)GRID->height) {
        fz = (f32)GRID->height - 1.0f;
    }
    *outx = (s32)fx;
    *outz = (s32)fz;
}

/* Takes a free object node from the grid manager, computes the range of grid cells covered by
 * [boundsMin, boundsMax], and links one cell reference per covered cell.
 * Returns the node, or NULL if no free node is left. */
s32 Grid_AddObject(void *layer, void *object, f32 *boundsMin, f32 *boundsMax)
{
    GridObject *result;
    GridObject *node;
    GridRef *prevRef;
    u32 cellZ;
    u32 cellX;
    GridRef *freeRef;
    GridRef *newRef;

    result = NULL;
    node = GRID->freeObjects;
    if (node != NULL) {
        GRID->freeObjects = node->next;
        GRID->numFreeObjects = GRID->numFreeObjects - 1;

        Grid_AddPosToCell(boundsMin, (s32 *)&node->minX, (s32 *)&node->minZ);
        Grid_AddPosToCell(boundsMax, (s32 *)&node->maxX, (s32 *)&node->maxZ);
        *(void **)&node->key.layer = layer;
        node->key.object = object;
        prevRef = NULL;
        for (cellX = node->minX; cellX <= node->maxX; cellX++) {
            for (cellZ = node->minZ; cellZ <= node->maxZ; cellZ++) {
                freeRef = GRID->freeRefs;
                newRef = NULL;
                if (freeRef != NULL) {
                    GRID->freeRefs = freeRef->next;
                    newRef = freeRef;
                    freeRef->key = node->key;
                    freeRef->prevRef = prevRef;
                    freeRef->cell = &GRID->cells[freeRef->key.layer][cellZ + cellX * GRID->height];
                    freeRef->cellPrev = NULL;
                    freeRef->next = GRID->cells[freeRef->key.layer][cellZ + cellX * GRID->height].refs;
                    if (freeRef->next != NULL) {
                        freeRef->next->cellPrev = freeRef;
                    }
                    GRID->cells[freeRef->key.layer][cellZ + cellX * GRID->height].refs = freeRef;
                    GRID->cells[freeRef->key.layer][cellZ + cellX * GRID->height].count++;
                }
                prevRef = newRef;
            }
        }
        node->lastRef = prevRef;
        result = node;
        node->next = NULL;
    }
    return (s32)result;
}

/* Unlinks a chain of cell references (newest first) and returns them to the free list. */
static inline void Grid_ReleaseRefs(GridRef *ref) {
    GridRef *prevRef;
    GridCell *cell;
    for (; ref != NULL; ref = prevRef) {
        prevRef = ref->prevRef;
        if (ref->next != NULL) {
            ref->next->cellPrev = ref->cellPrev;
        }
        if (ref->cellPrev != NULL) {
            ref->cellPrev->next = ref->next;
        } else {
            ref->cell->refs = ref->next;
        }
        cell = ref->cell;
        cell->count = cell->count - 1;
        ref->next = GRID->freeRefs;
        GRID->freeRefs = ref;
    }
}

/* Links one reference of obj into each cell of column x; *prev chains them, *ref is scratch. */
static inline void Grid_LinkColumn(GridObject *obj, u32 x, GridRef **prev, GridRef **ref)
{
    GridRef *got;
    u32 z;
    for (z = obj->minZ; z <= obj->maxZ; z++) {
        (*ref) = GRID->freeRefs;
        got = NULL;
        if ((*ref) != NULL) {
            GRID->freeRefs = (*ref)->next;
            got = (*ref);
            (*ref)->key = obj->key;
            (*ref)->prevRef = *prev;
            (*ref)->cell = &GRID->cells[(*ref)->key.layer][z + x * GRID->height];
            (*ref)->cellPrev = NULL;
            (*ref)->next = GRID->cells[(*ref)->key.layer][z + x * GRID->height].refs;
            if ((*ref)->next != NULL) {
                (*ref)->next->cellPrev = (*ref);
            }
            GRID->cells[(*ref)->key.layer][z + x * GRID->height].refs = (*ref);
            GRID->cells[(*ref)->key.layer][z + x * GRID->height].count++;
        }
        *prev = got;
    }
}

/* Moves an object to new bounds; its cell references are rebuilt only when the covered cell range changed. */
void Grid_MoveObject(s32 handle, f32 *boundsMin, f32 *boundsMax) {
    GridCellPos lo;
    u32 xz[2]; /* [0]: column x, [1]: 0. Permuter-found; gives the original register use. */
    GridCellPos hi;
    GridRef *prev;
    GridObject *obj;
    u32 z;
    GridRef *ref;
    GridRef *got;
    obj = (GridObject *)handle;
    if (obj == NULL) {
        return;
    }
    Grid_AddPosToCell(boundsMin, (s32 *)&lo.x, (s32 *)&lo.z);
    Grid_AddPosToCell(boundsMax, (s32 *)&hi.x, (s32 *)&hi.z);
    if (lo.x != obj->minX || lo.z != obj->minZ || hi.x != obj->maxX || hi.z != obj->maxZ) {
        Grid_ReleaseRefs(obj->lastRef);
        obj->minX = lo.x;
        obj->minZ = lo.z;
        obj->maxX = hi.x;
        obj->maxZ = hi.z;
        xz[1] = 0;
        prev = (GridRef *)xz[1];
        for (xz[0] = obj->minX; xz[0] <= obj->maxX; xz[0]++) {
            Grid_LinkColumn(obj, xz[0], &prev, &ref);
        }
        obj->lastRef = prev;
        obj->next = NULL;
    }
}
/* Unlinks every cell reference of a grid object, returns those references to
   the free list, then returns the object itself to the object free list. */
void Grid_FreeObject(GridObject *obj) {
    GridCell *cell;
    GridRef *nextRef;
    GridRef *ref;
    GridRef *cellPrev;
    GridRef **freeRefs;

    if (obj != 0) {
        ref = obj->lastRef;
        freeRefs = &GRID->freeRefs;
        while (ref != 0) {
            cellPrev = ref->next;
            nextRef = ref->prevRef;
            if (cellPrev != 0) {
                cellPrev->cellPrev = ref->cellPrev;
            }
            cellPrev = ref->cellPrev;
            if (cellPrev != 0) {
                cellPrev->next = ref->next;
            } else {
                ref->cell->refs = ref->next;
            }
            cell = ref->cell;
            cell->count = cell->count - 1;
            ref->next = *freeRefs;
            *freeRefs = ref;
            ref = nextRef;
        }
        obj->next = GRID->freeObjects;
        GRID->freeObjects = obj;
        GRID->numFreeObjects = GRID->numFreeObjects + 1;
    }
}

/* Same as Grid_AddPosToCell; out is a GridCellPos (z, x). */
static inline void Grid_PosToCell(f32 *pos, s32 *out) {
    f32 fx;
    f32 fz;
    fx = (pos[0] - GRID->min[0]) / GRID->cellWidth;
    if (fx < 0.0f) {
        fx = 0.0f;
    } else if (fx >= (f32)GRID->width) {
        fx = (f32)GRID->width - 1.0f;
    }
    fz = (pos[2] - GRID->min[2]) / GRID->cellHeight;
    if (fz < 0.0f) {
        fz = 0.0f;
    } else if (fz >= (f32)GRID->height) {
        fz = (f32)GRID->height - 1.0f;
    }
    out[1] = (s32)fx;
    out[0] = (s32)fz;
}

/* Collects the unique objects in all grid cells overlapping the box [minPos, maxPos] on the layers selected by layerMask into outRefs (up to maxRefs); returns the count. */
u32 Grid_GetObjects(void *minPos, void *maxPos, s32 layerMask, void *outRefs, s32 maxRefs) {
    GridCellPos min, max;
    u32 count;
    u32 x;
    u32 z;
    u32 layer;
    GridKey *seen;
    GridKey *dest;
    GridRef *node;
    u32 k;
    s8 found;

    count = 0;
    Grid_PosToCell((f32 *)minPos, (s32 *)&min);
    Grid_PosToCell((f32 *)maxPos, (s32 *)&max);

    for (x = min.x; x <= max.x; x++) {
        for (z = min.z; z <= max.z; z++) {
            for (layer = 0; layer < GRID_NUM_LAYERS; layer++) {
                if (layerMask & (1 << layer)) {
                    node = GRID->cells[layer][z + x * GRID->height].refs;
                    dest = (GridKey *)outRefs + count;
                    while (node != NULL) {
                        seen = (GridKey *)outRefs;
                        found = 0;
                        for (k = 0; k < count && !found; k++) {
                            if (seen->object == node->key.object) {
                                found = 1;
                            }
                            seen++;
                        }
                        if (!found) {
                            if (count < (u32)maxRefs) {
                                *dest++ = node->key;
                                count++;
                            } else {
                                Dprintf("%d\n", count);
                                break;
                            }
                        }
                        node = node->next;
                    }
                }
            }
        }
    }
    return count;
}
/* Collects unique objects from the spatial grid cells between two world positions
 * into outRefs (up to maxCount). layerMask selects which of the 7 grid layers to scan.
 * If nothing is found, the cell rectangle is grown by one ring and the scan repeats
 * until the whole grid is covered. Optional filter(node, filterArg) must return 1 to accept. */
u32 Grid_GetNearestObjects(void *minPos, void *maxPos, s32 layerMask, void *outRefs, u32 maxCount, s8 (*filter)(void *, s32), s32 filterArg) {
    GridCellPos min, max;
    u32 count;
    u32 x;
    u32 z;
    u32 layer;
    u32 maxx;
    u32 maxz;
    s8 firstPass;
    GridRef *node;
    GridKey *out;
    u32 k;
    s8 duplicate;

    firstPass = 1;
    count = 0;
    Grid_PosToCell((f32 *)minPos, (s32 *)&min);
    Grid_PosToCell((f32 *)maxPos, (s32 *)&max);

    while (count == 0) {
        x = min.x;
        maxz = max.z;
        maxx = max.x;
        for (; x <= maxx; x++) {
            for (z = min.z; z <= maxz; z++) {
                /* after the first pass only the newly added border ring is scanned */
                if (firstPass || x == min.x || x == max.x || z == min.z || z == maxz) {
                    for (layer = 0; layer < GRID_NUM_LAYERS; layer++) {
                        if (layerMask & (1 << layer)) {
                            node = GRID->cells[layer][z + x * GRID->height].refs;
                            while (node != NULL) {
                                out = (GridKey *)outRefs;
                                duplicate = 0;
                                for (k = 0; k < count && !duplicate; k++) {
                                    if (out->object == node->key.object) {
                                        duplicate = 1;
                                    }
                                    out++;
                                }
                                if (!duplicate) {
                                    if (count < maxCount) {
                                        if (filter == NULL || filter(node, filterArg) == 1) {
                                            ((GridKey *)outRefs)[count] = node->key;
                                            count++;
                                        }
                                    } else {
                                        node = NULL;
                                    }
                                }
                                if (node != NULL) {
                                    node = node->next;
                                }
                            }
                        }
                    }
                }
            }
        }
        if (count == 0) {
            firstPass = 0;
            if (min.x != 0 || min.z != 0 || maxx < GRID->width - 1 || max.z < GRID->height - 1) {
                if (min.x != 0) {
                    min.x--;
                }
                if (min.z != 0) {
                    min.z--;
                }
                max.x = (maxx < GRID->width - 1) ? max.x + 1 : GRID->width - 1;
                if (max.z < GRID->height - 1) {
                    max.z++;
                } else {
                    max.z = GRID->height - 1;
                }
            } else {
                break;
            }
        }
    }
    return count;
}
