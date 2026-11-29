#ifndef DATAPACK_H
#define DATAPACK_H

#include "common.h"
#include "quadpack.h"

/* Data packs: files of scripts, textures and models, streamed in by FileStreaming. */

/* Pack types: FileStreaming keeps a table of loaded packs per type. */
#define DATAPACK_CAR       0  /* a car script (MCP.carPackName, WorldInfo.vehiclePack) */
#define DATAPACK_INTERFACE 1
#define DATAPACK_WILDCARD  2
#define DATAPACK_MCP       3
#define DATAPACK_WORLD     4  /* the World itself */
#define DATAPACK_WORLD_BASE   5 /* World.basePackName */
#define DATAPACK_WORLD_SHARED 6 /* World.sharedPackName */
#define DATAPACK_TOC       8  /* a pack file's table of contents, cached in slot `key` (DATAPACK_TOC_*) */

/* DATAPACK_TOC slots */
#define DATAPACK_TOC_GARAGE    1
#define DATAPACK_TOC_CARS      2
#define DATAPACK_TOC_WILDCARDS 3

/* Another pack a pack refers to (relocations with a nonzero high half name it
   by packId); loaded as a DATAPACK_TOC pack on first use. */
typedef struct DataPackRef {
    char name[0xC];         /* 0x00: its file name */
    u32 packId;             /* 0x0C */
    struct DataPack *pack;  /* 0x10: NULL until loaded */
} DataPackRef;              /* 0x14 */

/* A GX display list in a pack's data block (ShaderHolder_AddGX) and its shader. */
typedef struct DataPackGXShader {
    s32 offset;             /* 0x0: in the data block */
    u32 shader;             /* 0x4: index into DataPack.shaderIds */
} DataPackGXShader;

typedef struct DataPackShader {
    s32 shader;             /* 0x0: ShaderHolder_AddShader parameter */
    u32 unk4;
    u32 unk8;
} DataPackShader;

/* A pointer to patch in a pack's data block: high half of id = DataPackRef.packId
   for a resource of another pack, 0 for one of this pack. */
typedef struct DataPackPatch {
    u32 offset;             /* 0x0: in the data block */
    u32 id;                 /* 0x4 */
} DataPackPatch;

/* A loaded data pack (0x94 bytes): its data block and the resources it owns. */
typedef struct DataPack {
    u8 *data;               /* 0x00: the data block (starts with the script table) */
    u32 texPatchCount;      /* 0x04 */
    DataPackPatch *texPatches; /* 0x08: texture ids to write into the data block */
    u32 sfxPatchCount;      /* 0x0C */
    DataPackPatch *sfxPatches; /* 0x10: sound effect ids to write into the data block */
    s32 paletteCount;       /* 0x14 */
    u32 shaderCount;        /* 0x18 */
    u32 gxShaderCount;      /* 0x1C */
    u16 *shaderIds;         /* 0x20: ShaderHolder ids, one per shader */
    DataPackGXShader *gxShaders; /* 0x24 */
    u32 size;               /* 0x28: of the data block */
    u32 textureCount;       /* 0x2C */
    u16 *textureIds;        /* 0x30: loaded textures */
    u32 sfxCount;           /* 0x34 */
    u16 *sfxIds;            /* 0x38: created sound effects (0 = failed); the allocation also holds textureIds and shaderIds */
    void *soundMemory;      /* 0x3C: sound block while loading (freed once the effects are made) */
    u32 soundData;          /* 0x40: aligned start of its contents */
    s32 textureData;        /* 0x44: textures, read by Gfx_LoadTexture_RAM */
    u8 *sfxHeaders;         /* 0x48: in the sound block, 0x20 bytes each (CreateSFX) */
    s32 paletteData;        /* 0x4C */
    DataPackShader *shaders; /* 0x50 */
    u32 triggerCount;       /* 0x54 */
    u8 *triggers;           /* 0x58: 0x2C bytes each */
    u32 songData;           /* 0x5C: in the sound block (SongManager_LoadSong), 0 = none */
    u32 songInfo;           /* 0x60 */
    s8 songLoaded;          /* 0x64 */
    u8 pad65[3];
    DataPackRef refs[2];    /* 0x68 */
    u32 soundSize;          /* 0x90 */
} DataPack;                 /* 0x94 */

/* A slot of FileStreaming's pack table for one pack type (0xA8 bytes). */
typedef struct StreamingDataPack {
    s8 used;                /* 0x00 */
    s8 loaded;              /* 0x01 its file has been read (LoadDataPack) */
    s8 initialized;         /* 0x02 its pointers have been refreshed (FileStreaming_InitializeDataPack) */
    u8 pad03;
    char *name;             /* 0x04 the pack file */
    u32 key;                /* 0x08 script or slot of the type */
    u32 refCount;           /* 0x0C */
    s8 unk10;               /* 0x10 cleared when the slot is taken */
    u8 pad11[3];
    DataPack pack;          /* 0x14 */
} StreamingDataPack;        /* 0xA8 */

/* The header of a quad pack's data (0x54 bytes, the data block follows the tables). */
typedef struct QuadPackHeader {
    u32 root;               /* 0x00: first word of the data; 0 = empty quad */
    u32 pointerCount;       /* 0x04: pointers to fix up in the data block */
    u32 texPatchCount;      /* 0x08 */
    DataPackPatch *texPatches; /* 0x0C: texture ids to write (ids of the world's pack) */
    u8 pad_10[0xC];
    u32 gxShaderCount;      /* 0x1C */
    DataPackGXShader *gxShaders; /* 0x20: shader ids of the world's pack */
    u32 dataSize;           /* 0x24 */
    u32 relocCount;         /* 0x28 */
    DataPackRef refs[2];    /* 0x2C */
} QuadPackHeader;

s32 FileStreaming_LoadDataPack(char *name, s32 type, s32 script, s32 wait);
DataPack *FileStreaming_InitializeDataPack(u32 packID, s32 type, s8 refresh);
s32 FileStreaming_GetPackID(char *name, s32 type, s32 script);
s32 FileStreaming_ReleaseDataPack(u32 packID, s32 type);
s32 FileStreaming_ReleaseAllDataPacks(s32 type, s8 flush);
void FileStreaming_HeartBeat(void);
void FileStreaming_HeartBeatItems(void);
s32 DataPack_GetScript(DataPack *pack, s32 script);
void DataPack_RefreshTextures(DataPack *pack);

#endif
