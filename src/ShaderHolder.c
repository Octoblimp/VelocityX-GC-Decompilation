/* Shader: the shader holder. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

void ShaderHolder_Create(void);
extern f32 g_fDeltaTimeMS;
void ShaderHolder_RemoveGX(s32);
void ShaderHolder_Destroy(void);
void *g_pShaderHolder;
typedef struct ShaderGXEntry { u32 gxObj; u32 shader; } ShaderGXEntry;
typedef struct ShaderSource {
    u8 isMovie;
    u8 pad_01[3];
    u32 textureCount;
    u8 pad_08[4];
    u32 layerCount;
    u8 pad_10[4];
    u32 *data;
} ShaderSource;
typedef struct ShaderEntry {
    u8 pad_00[0x24];
    u32 colorValue;
    u8 pad_28[4];
    u8 dirtyA;
    u8 pad_2D[3];
    u16 textureIndex;
    u8 pad_32[6];
    u8 dirtyB;
    u8 pad_39[7];
    f32 pointX;
    f32 pointY;
    u8 pad_48[0x10];
    u8 dirtyC;
    u8 pad_59[3];
    u32 source;
    u8 hasTextures;
    u8 hasData;
    u8 hasLayers;
    u8 pad_63;
    u32 refCount;
    u8 pad_68[4];
} ShaderEntry;
typedef struct ShaderGxSub {
    f32 pointX;
    f32 pointY;
    u32 colorValue;
    u32 mode;
} ShaderGxSub;
typedef struct ShaderGxObj {
    u8 pad_00[0xC];
    ShaderGxSub *sub;
    u8 pad_10[8];
    u16 textureIndex;
} ShaderGxObj;
typedef struct ShaderHolderT {
    u32 slot[0x700];
    ShaderGXEntry gxList[0x80];
    u32 slotCount;
    u32 gxCount;
} ShaderHolderT;
extern u32 Allocate(s32, s32, void *);
void ShaderHolder_Init(void);
void Deallocate(void *);
void *memset(void *, int, unsigned long);
void ExtractColorKey(u8 *, u8 *, f32);
void ExtractPointKey(void *keyListArg, void *stateArg, f32 dt);
void ExtractTextureKey(u32 *track, u8 *state, f32 dt);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Frees any existing shader holder, allocates a fresh zeroed one and initialises it. */
void ShaderHolder_Create(void) {
    void *holder;
    if (g_pShaderHolder != 0) {
        Deallocate(g_pShaderHolder);
    }
    holder = (void *)Allocate(0x2008, 0, "");
    g_pShaderHolder = holder;
    memset(holder, 0, 0x2008);
    ShaderHolder_Init();
}

/* Frees the global shader holder if it exists and clears the pointer. */
void ShaderHolder_Destroy(void) {
    if (g_pShaderHolder != 0) {
        Deallocate(g_pShaderHolder);
        g_pShaderHolder = 0;
    }
}
/* Resets the shader holder's active shader and GX-entry counts to zero. */
void ShaderHolder_Init(void) {
    ((ShaderHolderT *)g_pShaderHolder)->slotCount = 0;
    ((ShaderHolderT *)g_pShaderHolder)->gxCount = 0;
}

/* Returns the slot index of the shader source, registering it in a free pool entry if new. */
u32 ShaderHolder_AddShader(u32 source) {
    u32 i;
    s32 freeIdx = -1;
    u32 idx;

    for (i = 0; i < ((ShaderHolderT *)g_pShaderHolder)->slotCount; i++) {
        ShaderEntry *entry = (ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[i];
        if (entry->source == source) {
            return i;
        }
    }

    for (i = 0; i < 64; i++) {
        if (((ShaderEntry *)((u8 *)g_pShaderHolder + 0x100 + i * 0x6C))->refCount == 0) {
            freeIdx = i;
            break;
        }
    }

    idx = ((ShaderHolderT *)g_pShaderHolder)->slotCount++;
    ((ShaderHolderT *)g_pShaderHolder)->slot[idx] = (u32)((u8 *)g_pShaderHolder + 0x100 + freeIdx * 0x6C);
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->source = source;
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->dirtyA = 1;
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->dirtyB = 1;
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->dirtyC = 1;
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->hasTextures = (((ShaderSource *)source)->textureCount > 1U);
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->hasData = (*((ShaderSource *)source)->data != 0);
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->hasLayers = (((ShaderSource *)source)->layerCount > 1U);
    ((ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[idx])->refCount = 1;
    return idx;
}

#pragma push
/* Drops one reference from the shader whose source matches `source`; when the count hits zero the slot is removed by moving the last slot into its place. */
void ShaderHolder_RemoveShader(u32 source) {
    ShaderEntry **slotPtr;
    ShaderHolderT *holder = (ShaderHolderT *)g_pShaderHolder;
    u32 i;
    if (holder == 0)
        return;
    slotPtr = (ShaderEntry **)holder;
    for (i = 0; i < holder->slotCount; slotPtr++, i++) {
        ShaderEntry *entry = *slotPtr;
        if (entry->source == source) {
            entry = (ShaderEntry *)holder->slot[i];
            if (--entry->refCount == 0) {
                ((ShaderHolderT *)g_pShaderHolder)->slotCount--;
                ((ShaderHolderT *)g_pShaderHolder)->slot[i] = ((ShaderHolderT *)g_pShaderHolder)->slot[((ShaderHolderT *)g_pShaderHolder)->slotCount];
            }
            return;
        }
    }
}
/* Registers a GX object with the shader holder (ignoring duplicates), paired with the shader at slot `slotIndex`. */
void ShaderHolder_AddGX(u32 gxObj, u32 slotIndex) {
    ShaderHolderT *holder;
    u32 i;
    u8 *entryBase;
    u32 shader;
    if (gxObj == 0 || slotIndex >= (holder = (ShaderHolderT *)g_pShaderHolder)->slotCount) return;
    for (i = 0; i < holder->gxCount; i++) {
        if (holder->gxList[i].gxObj == gxObj) return;
    }
    i = holder->gxCount++;
    /* entryBase is the holder shifted by i entries, so gxList[0] is entry i */
    entryBase = (u8 *)g_pShaderHolder + i * 8;
    ((ShaderHolderT *)entryBase)->gxList[0].gxObj = gxObj;
    entryBase = (u8 *)g_pShaderHolder;
    shader = ((ShaderHolderT *)entryBase)->slot[slotIndex];
    entryBase += i * 8;
    ((ShaderHolderT *)entryBase)->gxList[0].shader = shader;
}
/* Removes the GX entry keyed by `key` from the shader holder by overwriting it with the last entry (swap-remove). */
void ShaderHolder_RemoveGX(s32 key) {
    ShaderHolderT *holder = g_pShaderHolder;
    u32 i;
    if (holder == NULL) return;
    for (i = 0; i < holder->gxCount; i++) {
        if (holder->gxList[i].gxObj == (u32)key) {
            ShaderGXEntry *list;
            holder->gxCount--;
            list = ((ShaderHolderT *)g_pShaderHolder)->gxList;
            list[i] = list[((ShaderHolderT *)g_pShaderHolder)->gxCount];
            return;
        }
    }
}

s32 MovieManager_GetTextureIndex(void);
/* Per-frame update of all shaders: advances colour/point/texture key
   animations, then pushes the results into every attached GX object. */
void ShaderHolder_Heartbeat(void) {
    u32 i;
    f32 dt = g_fDeltaTimeMS;

    for (i = 0; i < ((ShaderHolderT *)g_pShaderHolder)->slotCount; i++) {
        ShaderEntry *s = (ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[i];
        if (s->hasTextures != 0) {
            ExtractColorKey((u8 *)&((ShaderSource *)s->source)->textureCount, (u8 *)s, dt);
        }
        s = (ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[i];
        if (s->hasLayers != 0) {
            ExtractPointKey(&((ShaderSource *)s->source)->layerCount, &s->pointX, dt);
        }
        s = (ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->slot[i];
        if (s->hasData != 0) {
            ExtractTextureKey(((ShaderSource *)s->source)->data, (u8 *)&s->textureIndex, dt);
        }
    }

    for (i = 0; i < ((ShaderHolderT *)g_pShaderHolder)->gxCount; i++) {
        ShaderEntry *s = (ShaderEntry *)((ShaderHolderT *)g_pShaderHolder)->gxList[i].shader;
        ShaderGxObj *gxObj = (ShaderGxObj *)((ShaderHolderT *)g_pShaderHolder)->gxList[i].gxObj;
        ShaderGxSub *sub = gxObj->sub;
        if (((ShaderSource *)s->source)->isMovie != 0) {
            gxObj->textureIndex = MovieManager_GetTextureIndex();
        }
        if (s->textureIndex != 0) {
            gxObj->textureIndex = s->textureIndex;
        }
        if (sub != NULL) {
            if (s->hasTextures != 0) {
                sub->colorValue = s->colorValue;
                sub->mode = 2;
            }
            if (s->hasLayers != 0) {
                sub->pointX = s->pointX;
                sub->pointY = s->pointY;
            }
        }
    }
}
