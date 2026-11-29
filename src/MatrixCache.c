/* MatrixCache: pools of scratch matrix buffers. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

void MatrixCache_Create(void);
void MatrixCache_Init(void);
void MatrixCache_Destroy(void);
extern u32 Allocate(s32, s32, void *);
typedef struct MatrixCacheEntry { u32 used; u32 matrix; } MatrixCacheEntry;
typedef struct MatrixCacheTables { MatrixCacheEntry small[96]; MatrixCacheEntry medium[128]; MatrixCacheEntry large[4]; } MatrixCacheTables;
void *g_pMatrixCacheData;
void Deallocate(void *);
s32 MatrixCache_Get(u32, void *);
void MatrixCache_Free();

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on
#pragma optimization_level 3

/* Allocates the matrix cache and sets up three pools of slot tables
 * (12 groups of 8 slots of 0x100 bytes, 16 groups of 8 slots of 0x400 bytes,
 * one group of 4 slots of 0x1000 bytes). Each slot is {owner = NULL, buffer}. */
void MatrixCache_Create(void) {
    u8 *buffer;
    s32 group;
    s32 slot;

    g_pMatrixCacheData = (void *)Allocate(0x2A720, 0, "");
    buffer = (u8 *)g_pMatrixCacheData + sizeof(MatrixCacheTables);
    /* small/medium slots by byte offset: indexing [group * 8 + slot] changes the code */
    for (group = 0; group < 12; group++) {
        for (slot = 0; slot < 8; slot++) {
            *(u8 **)((u8 *)g_pMatrixCacheData + group * 0x40 + (slot * 8 + 4)) = buffer + slot * 0x100;
            *(u8 **)((u8 *)g_pMatrixCacheData + group * 0x40 + slot * 8) = 0;
        }
        buffer += 0x800;
    }
    for (group = 0; group < 16; group++) {
        for (slot = 0; slot < 8; slot++) {
            *(u8 **)((u8 *)g_pMatrixCacheData + group * 0x40 + (slot * 8 + 0x304)) = buffer + slot * 0x400;
            *(u8 **)((u8 *)g_pMatrixCacheData + group * 0x40 + (slot * 8 + 0x300)) = 0;
        }
        buffer += 0x2000;
    }
    for (slot = 0; slot < 4; slot++) {
        ((MatrixCacheTables *)g_pMatrixCacheData)->large[slot].matrix = (u32)(buffer + slot * 0x1000);
        ((MatrixCacheTables *)g_pMatrixCacheData)->large[slot].used = 0;
    }
}

/* Stub: the original build left this empty (does nothing). */
void MatrixCache_Init(void) {

}

/* Frees the matrix cache's data block and clears the pointer. */
void MatrixCache_Destroy(void) {
    Deallocate(g_pMatrixCacheData);
    g_pMatrixCacheData = 0;
}

/* Gives `owner` a free slot of the pool that fits `count` matrices (over 16: large, over 4: medium,
   else small) and returns its buffer, or 0 when that pool is full. The slots are walked with byte
   cursors over MatrixCacheTables (small at 0x0, medium at 0x300, large at 0x700). */
s32 MatrixCache_Get(u32 count, void *owner) {
    u8 *p;
    u8 *base;
    s32 i;
    u8 *q;
    s32 off;
    if (count > 0x10) {
        base = g_pMatrixCacheData;
        p = base;
        for (i = 0; i < 4; p += 8, i++) {
            if (*(u32 *)(p + 0x700) == 0) {
                off = i << 3;
                q = base + off;
                *(void **)(q + 0x700) = owner;
                q = (u8 *)g_pMatrixCacheData + off;
                return *(s32 *)(q + 0x704);
            }
        }
    } else if (count > 4) {
        u8 *p2;
        u8 *base2;
        s32 i2;
        s32 off2;
        base2 = g_pMatrixCacheData;
        p2 = base2;
        for (i2 = 0; i2 < 0x80; p2 += 8, i2++) {
            if (*(u32 *)(p2 + 0x300) == 0) {
                off2 = i2 << 3;
                q = base2 + off2;
                *(void **)(q + 0x300) = owner;
                q = (u8 *)g_pMatrixCacheData + off2;
                return *(s32 *)(q + 0x304);
            }
        }
    } else {
        base = g_pMatrixCacheData;
        p = base;
        for (i = 0; i < 0x60; p += 8, i++) {
            if (*(u32 *)p == 0) {
                i = i << 3;
                q = base + i;
                *(void **)q = owner;
                q = (u8 *)g_pMatrixCacheData + i;
                return *(s32 *)(q + 4);
            }
        }
    }
    return 0;
}

/* Marks the cache slot holding `matrix` as free, searching the large, medium and small tables in that order. */
void MatrixCache_Free(u32 matrix) {
    s32 i;
    MatrixCacheTables *base = g_pMatrixCacheData;
    for (i=0; i<4; i++) {
        if (((MatrixCacheTables *)g_pMatrixCacheData)->large[i].matrix == matrix) { base->large[i].used = 0; return; }
    }
    for (i=0; i<128; i++) {
        if (((MatrixCacheTables *)g_pMatrixCacheData)->medium[i].matrix == matrix) { base->medium[i].used = 0; return; }
    }
    for (i=0; i<96; i++) {
        u32 slotMatrix = ((MatrixCacheTables *)g_pMatrixCacheData)->small[i].matrix;
        if (slotMatrix == matrix) { base->small[i].used = 0; return; }
    }
}
