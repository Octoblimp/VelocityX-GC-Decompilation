/* Data packs: loading the .xgc pack files (and their cached tables of contents),
   quad packs, and fixing up the pointers inside a loaded pack. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "datapack.h"

s32 Trigger_ReleaseTrigger(u8 *trigger);
void *memcpy();
void strcpy();
u32 strlen();
int sprintf(void *, void *, ...);
extern u32 File_Read(s32, s32, void *);
typedef struct FileTOCEntry {
    u32 version;
    u32 type;
    u32 id;
    u32 unkC;
    u32 unk10;
    u32 offset;
} FileTOCEntry;
typedef struct FileTOC {
    FileTOCEntry entries[50];
    u32 count;
    char name[0x4C];
} FileTOC;
#define DATAPACK_TOC_SLOTS 11 /* cached tables of contents; also "no pack open" in g_openFileDataPackType */
#define DATAPACK_VERSION 0xB7 /* the BrainCore pack format this code reads */
#define DATAPACK_MAGIC0 0x020100A0
#define DATAPACK_MAGIC1 0x040100AE
extern FileTOC g_fileTOCCache[DATAPACK_TOC_SLOTS];
extern u8 g_buffer[2048];
extern char str_xgc_ext;
extern char str_mcp;
extern s32 g_fileID;
extern s32 g_openFileDataPackType;
void File_Close();
void ShaderHolder_RemoveGX(s32);
void VertexColorSeqManager_RemoveVertices();
void Dprintf(void *, ...);
extern u32 Allocate(s32, s32, void *);
void ShaderHolder_AddGX(u32 gx, u32 index);
s16 ShaderHolder_AddShader(s32);
s32 Trigger_AddTrigger(s32 *trig);
void VertexColorSeqManager_AddVertices(void *seq);
void Deallocate(void *);
void *memset(void *, int, unsigned long);
void Action_ReleaseAllActions(void);
void SongManager_LoadSong();

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on
#pragma dont_inline on

/* Sets whether loading sounds are enabled. */
void DataPack_EnableLoadingSounds(s8 enabled) {
    extern s8 g_bSoundLoadingEnabled;
    g_bSoundLoadingEnabled = enabled;
}

/* Marks every cached data pack TOC slot as empty by clearing its pack name. */
void DataPack_Initialize(void) {
    u32 i;

    for (i = 0; i < DATAPACK_TOC_SLOTS; i++) {
        g_fileTOCCache[i].name[0] = 0;
    }
}

/* Closes the currently open data pack file, if any, and resets the open-pack state. */
void DataPack_CloseFiles(void) {
    if (0 < g_fileID) {
        File_Close(g_fileID);
        g_fileID = -1;
        g_openFileDataPackType = DATAPACK_TOC_SLOTS;
    }
}

s32 strcmp();
s32 File_Seek();
void DataPack_LoadDataPack();
/* Opens the "<packName>.xgc" data pack (caching its table of contents in slot packSlot), finds entry packId and loads it into dest; returns 1 on success, 0 on failure. */
s32 DataPack_LoadFile(u32 packName, void *dest, u32 packSlot, u32 packId, void *unused) {
    u32 *header;
    char *cachedName;
    u32 i;
    FileTOC *toc;
    s8 found;
    char packPath[0x80];
    char msgOpenFail[0x80];
    char msgOutdatedToc[0x80];
    char msgOutdatedEntry[0x80];
    char msgNotFound[0x80];
    u32 count;

    found = 0;
    strcpy(packPath, (char *)packName);
    strcat(packPath, &str_xgc_ext);
    if ((g_fileID != -1 && g_fileTOCCache[packSlot].name == NULL) || strcmp(g_fileTOCCache[packSlot].name, (char *)packName) != 0) {
        for (i = 0; i < DATAPACK_TOC_SLOTS; i++) {
            if (i != packSlot && g_fileTOCCache[i].name != NULL && strcmp(g_fileTOCCache[i].name, (char *)packName) == 0) {
                memcpy(&g_fileTOCCache[packSlot], &g_fileTOCCache[i], sizeof(FileTOC));
                if (g_fileID && g_openFileDataPackType == i) {
                    g_openFileDataPackType = packSlot;
                } else if (g_openFileDataPackType == packSlot) {
                    File_Close(g_fileID);
                    g_fileID = -1;
                    g_openFileDataPackType = DATAPACK_TOC_SLOTS;
                }
                break;
            }
        }
    }
    if (g_fileID == -1 || (cachedName = g_fileTOCCache[packSlot].name) == NULL || strcmp(cachedName, (char *)packName) != 0 || (g_openFileDataPackType != packSlot && strcmp(cachedName, g_fileTOCCache[g_openFileDataPackType].name) != 0)) {
        if (g_fileID != -1) {
            File_Close(g_fileID);
            g_openFileDataPackType = DATAPACK_TOC_SLOTS;
        }
        g_fileID = File_Open(0, packPath, 0, 0);
        if (g_fileID == -1) {
            if (strcmp((char *)packName, &str_mcp) != 0) {
                sprintf(msgOpenFail, "Could not open the data pack: %s\n", packPath);
                Dprintf(msgOpenFail);
            }
            return 0;
        }
        g_openFileDataPackType = packSlot;
    }
    if (g_fileTOCCache[packSlot].name == NULL || strcmp(g_fileTOCCache[packSlot].name, (char *)packName) != 0) {
        File_Read(g_fileID, 0x800, g_buffer);
        header = (u32 *)g_buffer;
        if (header[0] != DATAPACK_MAGIC0 || header[1] != DATAPACK_MAGIC1) {
            File_Close(g_fileID);
            g_fileID = -1;
            g_openFileDataPackType = DATAPACK_TOC_SLOTS;
            return 0;
        }
        if (header[2] != DATAPACK_VERSION) {
            File_Close(g_fileID);
            g_fileID = -1;
            g_openFileDataPackType = DATAPACK_TOC_SLOTS;
            sprintf(msgOutdatedToc, "The data pack is out of date: %s. Packfile:%d,  Code:%d\nYou need to repack the data using the latest BrainCore\n", packPath, header[2], DATAPACK_VERSION);
            Dprintf(msgOutdatedToc);
            return 0;
        }
        g_fileTOCCache[packSlot].count = header[3];
        memcpy(&g_fileTOCCache[packSlot], header + 4, g_fileTOCCache[packSlot].count * sizeof(FileTOCEntry));
        if (strlen((char *)packName) >= 0x4C) {
            strncpy(g_fileTOCCache[packSlot].name, (char *)packName, 0x4C);
            g_fileTOCCache[packSlot].name[0x4B] = 0;
        } else {
            strcpy(g_fileTOCCache[packSlot].name, (char *)packName);
        }
    }
    toc = &g_fileTOCCache[packSlot];
    count = toc->count;
    for (i = 0; i < count; i++) {
        if (packSlot == toc->entries[i].type && packId == toc->entries[i].id) {
            if (toc->entries[i].version != DATAPACK_VERSION) {
                sprintf(msgOutdatedEntry, "The data pack is out of date: %s. Packfile:%d,  Code:%d\nYou need to repack the data using the latest BrainCore\n", packPath, toc->entries[i].version, DATAPACK_VERSION);
                Dprintf(msgOutdatedEntry);
                File_Close(g_fileID);
                g_fileID = -1;
                g_openFileDataPackType = DATAPACK_TOC_SLOTS;
                return 0;
            }
            /* entry offsets count from the end of the 0x10 byte file header and the TOC */
            File_Seek(g_fileID, g_fileTOCCache[packSlot].entries[i].offset + 0x10 + g_fileTOCCache[packSlot].count * sizeof(FileTOCEntry), 0);
            found = 1;
            break;
        }
    }
    if (found == 0) {
        sprintf(msgNotFound, "Could not load the data pack with Pack ID: %d. Within the file: %s\n.Check the PackID and repack using the latest BrainCore.\n", packId, packPath);
        Dprintf(msgNotFound);
        File_Close(g_fileID);
        g_fileID = -1;
        g_openFileDataPackType = DATAPACK_TOC_SLOTS;
        return 0;
    }
    DataPack_LoadDataPack(g_fileID, dest);
    return 1;
}
/* The ref a relocation names is the first if its id matches, else the second:
   OWNER_REF slides a view of the owning pack/header along by one ref, so that
   view's refs[0] is the one (kept in that shape, as compiled). */
#define OWNER_REF(T, owner, id) ((T *)((u8 *)(owner) + ((owner)->refs[0].packId != (id)) * 0x14))
/* The header at the start of each pack in a .xgc file (counts, and offsets
   into the pack's data or sound block). */
typedef struct DataPackFileHeader {
    u32 dataSize;           /* 0x00 */
    u32 soundSize;          /* 0x04: 0 = no sounds */
    u32 soundPointerCount;  /* 0x08: pointers to fix up at the start of the sound block */
    u32 pointerCount;       /* 0x0C: pointers to fix up in the data block */
    u32 texPatchCount;      /* 0x10 */
    u32 textureCount;       /* 0x14 */
    u32 textureData;        /* 0x18 */
    u32 sfxPatchCount;      /* 0x1C */
    u32 sfxCount;           /* 0x20 */
    u32 sfxHeaders;         /* 0x24: in the sound block */
    u32 paletteCount;       /* 0x28 */
    u32 paletteData;        /* 0x2C */
    u32 shaderCount;        /* 0x30 */
    u32 gxShaderCount;      /* 0x34 */
    u32 relocCount;         /* 0x38 */
    u32 shaders;            /* 0x3C */
    u32 triggerCount;       /* 0x40 */
    u32 triggers;           /* 0x44 */
    u32 songData;           /* 0x48: in the sound block */
    u32 songInfo;           /* 0x4C: in the sound block */
    DataPackRef refs[2];    /* 0x50 */
} DataPackFileHeader;       /* 0x78 */

/* A sound effect description (0x20 bytes, CreateSFX). */
typedef struct DataPackSfx {
    u32 unk0;
    u32 id;                 /* 0x4 */
    u8 pad8[0x18];
} DataPackSfx;

extern DataPackFileHeader g_dataPackHeader; /* the header of the pack being loaded */
extern s8 g_bSoundLoadingEnabled;
extern void UpdatePointers(u32, u32, u32);
extern u16 CreateSFX(void *);

/* Reads the pack's sound block (into the space left in mem, or a temporary
   allocation), creates its sound effects and starts its song. */
static inline void DataPack_LoadSounds(s32 file, DataPack *dp, u8 *mem, u32 size, u32 used)
{
  char buf[0x68];
  s8 flag;
  u32 len;
  u32 p;
  u32 q;
  u32 i;
  u32 off;
  u8 *e;
  DataPackFileHeader *h = (DataPackFileHeader *) &g_dataPackHeader; /* the cast matters to register allocation */
  if (h->soundSize == 0)
  {
    return;
  }
  flag = 0;
  {
    u32 n = (h->soundPointerCount & 7) * 4;
    len = h->soundPointerCount * 4;
    len += (n == 0) ? (0) : (0x20 - n);
  }
  len += h->soundSize;
  if ((len + 0x60) <= (size - used))
  {
    dp->soundMemory = mem + used;
  }
  else
  {
    dp->soundMemory = (void *) Allocate(len + 0x60, 0, "");
    flag = 1;
  }
  p = ((u32) dp->soundMemory + 0x3F) & (~0x3F);
  File_Read(file, len, (void *) p);
  q = p;
  p += h->soundPointerCount * 4;
  dp->soundData = (p + 0x1F) & (~0x1F);
  UpdatePointers(q, h->soundPointerCount, dp->soundData);
  dp->sfxHeaders = (u8 *) (g_dataPackHeader.sfxHeaders + dp->soundData);
  if ((g_dataPackHeader.songData != 0) || ((h->soundSize != 0) && (g_dataPackHeader.sfxPatchCount == 0)))
  {
    dp->songData = g_dataPackHeader.songData + dp->soundData;
  }
  if (g_dataPackHeader.songInfo != 0)
  {
    dp->songInfo = g_dataPackHeader.songInfo + dp->soundData;
  }
  dp->soundSize = h->soundSize;
  if (((dp->songData != 0) && (dp->songInfo != 0)) && g_bSoundLoadingEnabled)
  {
    SongManager_LoadSong(dp->songData, dp->songInfo);
    dp->songLoaded = 1;
  }
  e = dp->sfxHeaders;
  for (off = 0, i = 0; i < dp->sfxCount; off += 2, i++)
  {
    if (g_bSoundLoadingEnabled)
    {
      *(u16 *) ((u8 *) dp->sfxIds + off) = CreateSFX(e);
    }
    else
    {
      *(u16 *) ((u8 *) dp->sfxIds + off) = 0;
    }
    if ((*(u16 *) ((u8 *) dp->sfxIds + off) == 0) && g_bSoundLoadingEnabled)
    {
      sprintf(buf, "Could not load the SFX, out of sound space.  SFX size = %d\n", ((DataPackSfx *) e)->id);
      Dprintf(buf);
    }
    e += sizeof(DataPackSfx);
  }
  /* the sound block is not kept once the effects and the song are made */
  if (flag)
  {
    Deallocate(dp->soundMemory);
    dp->soundMemory = 0;
    dp->soundData = 0;
    dp->sfxHeaders = 0;
    dp->songData = 0;
    dp->songInfo = 0;
  }
  dp->soundMemory = 0;
  dp->soundData = 0;
  dp->sfxHeaders = 0;
  dp->songData = 0;
  dp->songInfo = 0;
}

/* Reads the pack's data block after the id tables in mem, resolves its
   relocations (local, or into a referenced pack) and fixes up its pointers. */
static inline void DataPack_LoadData(s32 file, DataPack *dp, u8 *mem, u32 used, u32 rel)
{
  u32 off;
  u32 n;
  u32 i;
  u32 pad;
  u32 size;
  u8 *end;
  dp->textureIds = (u16 *) (mem + used);
  off = used;
  off = off + (dp->textureCount * 2);
  dp->shaderIds = (u16 *) (mem + off);
  n = g_dataPackHeader.gxShaderCount + g_dataPackHeader.sfxPatchCount;
  n = g_dataPackHeader.texPatchCount + n;
  off += dp->shaderCount * 2;
  pad = (n & 3) * 8;
  pad = (pad == 0) ? (0) : (0x20 - pad);
  size = (n * 8) + pad;
  size += g_dataPackHeader.dataSize;
  size += rel;
  end = mem + off;
  mem = (u8 *) ((((u32) end) + 0x3F) & (~0x3F));
  File_Read(file, size, mem);
  dp->texPatches = (DataPackPatch *) mem;
  off = g_dataPackHeader.texPatchCount * 8;
  dp->gxShaders = (DataPackGXShader *) (mem + off);
  off += (g_dataPackHeader.gxShaderCount * 2) * 4;
  dp->sfxPatches = (DataPackPatch *) (mem + off);
  off += g_dataPackHeader.sfxPatchCount * 8;
  dp->data = mem + off;
  n = g_dataPackHeader.dataSize + off;
  dp->data = (u8 *) (((u32) dp->data + 0x1F) & (~0x1F));
  off = pad + n;
  mem += off;
  end = mem + (g_dataPackHeader.relocCount * 8);
  for (i = 0; i < g_dataPackHeader.relocCount; i++)
  {
    u32 hi;
    if ((hi = ((u32 *) mem)[1] & 0xFFFF0000) != 0)
    {
      DataPack *sub;
      hi >>= 16;
      sub = OWNER_REF(DataPack, dp, hi);
      if (sub->refs[0].pack == 0)
      {
        sub->refs[0].pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(sub->refs[0].name, DATAPACK_TOC, hi, 0), DATAPACK_TOC, 1);
      }
      *(u32 *) ((u32) dp->data + ((u32 *) mem)[0]) = ((u32 *) sub->refs[0].pack->data)[((u32 *) mem)[1] & 0xFFFF];
    }
    else
    {
      *(u32 *) ((u32) dp->data + ((u32 *) mem)[0]) += (u32) dp->data;
    }
    mem += 8;
  }
  UpdatePointers((u32) end, g_dataPackHeader.pointerCount, (u32) dp->data);
}

#pragma push
#pragma dont_inline off
#pragma inline_max_size(4000)
/* Loads the pack at the file's current position into dp: one allocation holds
   the id tables, the data block and (if it fits) the sound block. */
void DataPack_LoadDataPack(s32 file, void *dpArg)
{
  u32 sfxIdBytes;
  DataPack *dp;
  u8 *mem;
  u32 size;
  u32 rel;
  memset(dp = dpArg, 0, sizeof(DataPack));
  File_Read(file, sizeof(DataPackFileHeader), &g_dataPackHeader);
  dp->texPatchCount = g_dataPackHeader.texPatchCount;
  dp->sfxPatchCount = g_dataPackHeader.sfxPatchCount;
  dp->textureCount = g_dataPackHeader.textureCount;
  dp->sfxCount = g_dataPackHeader.sfxCount;
  dp->paletteCount = g_dataPackHeader.paletteCount;
  dp->shaderCount = g_dataPackHeader.shaderCount;
  dp->gxShaderCount = g_dataPackHeader.gxShaderCount;
  dp->triggerCount = g_dataPackHeader.triggerCount;
  dp->songLoaded = 0;
  dp->size = g_dataPackHeader.dataSize;
  memcpy(dp->refs, g_dataPackHeader.refs, sizeof(dp->refs));
  {
    u32 n;
    n = (dp->sfxCount + dp->textureCount) * 2;
    n += dp->shaderCount * 2;
    /* `size` briefly holds the sfx patch bytes: reusing it is needed for matching. */
    size = g_dataPackHeader.sfxPatchCount * 8;
    n += g_dataPackHeader.gxShaderCount * 8;
    n += size;
    n += g_dataPackHeader.dataSize;
    size = n + 0x60;
  }
  size += g_dataPackHeader.texPatchCount * 8;
  rel = (g_dataPackHeader.relocCount * 8) + (g_dataPackHeader.pointerCount * 4);
  size += rel;
  mem = (u8 *) Allocate(size, 0, "");
  if (mem == NULL)
  {
    return;
  }
  dp->sfxIds = (u16 *) mem;
  sfxIdBytes = dp->sfxCount << 1;
  DataPack_LoadSounds(file, dp, mem, size, sfxIdBytes);
  DataPack_LoadData(file, dp, mem, sfxIdBytes, rel);
  dp->paletteData = g_dataPackHeader.paletteData + (u32) dp->data;
  dp->shaders = (DataPackShader *) (g_dataPackHeader.shaders + (u32) dp->data);
  dp->textureData = g_dataPackHeader.textureData + (u32) dp->data;
  dp->triggers = (u8 *) (g_dataPackHeader.triggers + (u32) dp->data);
}
#pragma pop


/* Loads a quad pack's data block from file, lays out its sections (tables,
 * relocation list), resolves the relocation entries (local offsets or
 * references into other data packs) and fixes up the pack's pointers. */
void DataPack_LoadQuadPack(file, packArg, worldId) s32 file; void *packArg; void *worldId; {
    QuadPack *pack = (QuadPack *)packArg;
    u32 *reloc;
    u32 base;
    u32 ptrs;
    u32 i;
    u32 *relocTable;
    u32 off;
    u32 count;
    u8 *mem;
    QuadPackHeader *hdr;
    relocTable = NULL;

    if (pack->numGX != 0) {
        if (pack->fileOffset == 0) {
            pack->numGX = 0;
            return;
        }
        File_Seek(file, pack->fileOffset, 0);
        mem = (u8 *)Allocate(pack->fileSize + 0x40, 0, "");
        pack->memory = mem;
        if (mem != NULL) {
            base = ((u32)mem + 0x3F) & ~0x3F;
            File_Read(file, pack->fileSize, (void *)base);
            pack->header = (QuadPackHeader *)base;
            off = sizeof(QuadPackHeader);
            hdr = pack->header;
            if (hdr->root == 0) {
                pack->root = 0;
                return;
            }
            count = hdr->texPatchCount;
            if (count) {
                off = count * 8 + sizeof(QuadPackHeader);
                hdr->texPatches = (DataPackPatch *)(base + sizeof(QuadPackHeader));
            }
            hdr = pack->header;
            count = hdr->gxShaderCount;
            if (count) {
                hdr->gxShaders = (DataPackGXShader *)(base + off);
                off += count * 8;
            }
            hdr = pack->header;
            count = hdr->relocCount;
            if (count) {
                relocTable = (u32 *)(base + off);
                off += count * 8;
            }
            ptrs = base + off;
            off += hdr->pointerCount * 4;
            off += hdr->dataSize;
            reloc = relocTable;
            pack->data = (u8 *)(base + off);
            for (i = 0; i < pack->header->relocCount; i++) {
                u32 target = reloc[1];
                u32 packIndex = target & 0xFFFF0000;
                u8 *dataBase = pack->data;
                if (packIndex) {
                    QuadPackHeader *h = pack->header;
                    QuadPackHeader *ref = OWNER_REF(QuadPackHeader, h, packIndex >> 16);
                    if (ref->refs[0].pack == NULL) {
                        ref->refs[0].pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(ref->refs[0].name, DATAPACK_TOC, packIndex >> 16, 0), DATAPACK_TOC, 1);
                    }
                    *(u32 *)(dataBase + reloc[0]) = ((u32 *)ref->refs[0].pack->data)[reloc[1] & 0xFFFF];
                } else {
                    *(u32 *)(dataBase + reloc[0]) += (u32)dataBase;
                }
                reloc += 2;
            }
            UpdatePointers(ptrs, pack->header->pointerCount, (u32)pack->data);
            pack->root = *(u32 *)pack->data;
            pack->vertexColorSeq = ((void **)pack->data)[1];
        }
    }
}

/* Re-resolves a quad pack's texture ids into its data block (using dataPack's own
   textures, or those of the sub pack it references), re-registers its GX shaders
   and queues its vertex-color sequence. */
void DataPack_RefreshQuadPackPtrs(DataPack *dataPack, QuadPack *quadPack) {
    u32 *textureEntries;
    u32 *shaderEntries;
    u32 packed;
    QuadPackHeader *hdr;
    u8 *data;
    u32 i;

    hdr = quadPack->header;
    data = quadPack->data;
    textureEntries = hdr ? (u32 *) hdr->texPatches : NULL;
    shaderEntries = hdr ? (u32 *) hdr->gxShaders : NULL;
    if (hdr) {
        i = 0;
        while (i < hdr->texPatchCount) {
            u32 texture;

            packed = textureEntries[1];
            if (packed & 0xffff0000) {
                QuadPackHeader *ref = OWNER_REF(QuadPackHeader, hdr, packed >> 16);

                if (ref->refs[0].pack == NULL) {
                    ref->refs[0].pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(ref->refs[0].name, DATAPACK_TOC, packed >> 16, 0), DATAPACK_TOC, 1);
                }
                texture = ref->refs[0].pack->textureIds[packed & 0xffff];
            } else {
                texture = dataPack->textureIds[packed];
            }
            *(u32 *) (data + textureEntries[0]) = texture;
            textureEntries += 2;
            i++;
        }
        {
            u32 j = 0;

            while (j < hdr->gxShaderCount) {
                ShaderHolder_AddGX((u32) (data + shaderEntries[0]), dataPack->shaderIds[shaderEntries[1]]);
                shaderEntries += 2;
                j++;
            }
        }
        if (quadPack->vertexColorSeq) {
            VertexColorSeqManager_AddVertices(quadPack->vertexColorSeq);
        }
    }
}

/* Reloads a data pack's palettes and textures from RAM, then patches texture
   references in the pack's data block (loading referenced sub-packs on demand). */
void DataPack_RefreshTextures(DataPack *dataPack) {
    extern void Gfx_LoadPalettes_RAM(s32, s32);
    extern u16 Gfx_LoadTexture_RAM(s32 *);
    u32 texRef;
    DataPack *refPack;
    u32 i;
    s32 cursor;
    u8 *dataBase = dataPack->data;

    Gfx_LoadPalettes_RAM(dataPack->paletteData, dataPack->paletteCount);
    cursor = dataPack->textureData;
    for (i = 0; i < dataPack->textureCount; i++) {
        s32 rem;
        dataPack->textureIds[i] = Gfx_LoadTexture_RAM(&cursor);
        rem = cursor & 0x1F;
        if (rem != 0) {
            cursor += 0x20 - rem;
        }
    }
    for (i = 0; i < dataPack->texPatchCount; i++) {
        u32 texId;
        texRef = dataPack->texPatches[i].id;
        if (texRef & 0xFFFF0000) {
            u32 packIdx = texRef >> 16;
            refPack = OWNER_REF(DataPack, dataPack, packIdx);
            if (refPack->refs[0].pack == NULL) {
                refPack->refs[0].pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(refPack->refs[0].name, DATAPACK_TOC, packIdx, 0), DATAPACK_TOC, 1);
            }
            texId = refPack->refs[0].pack->textureIds[texRef & 0xFFFF];
        } else {
            texId = dataPack->textureIds[texRef];
        }
        *(u32 *)(dataBase + dataPack->texPatches[i].offset) = texId;
    }
}

/* Re-resolves everything a loaded pack points to: textures, sound effect ids,
   shaders, GX display lists, and re-adds its triggers. */
void DataPack_RefreshPtrs(void *p) {
    DataPack *pack = (DataPack *)p;
    u8 *dst = pack->data;
    u32 i;
    if (dst) {
        DataPack_RefreshTextures(pack);
        for (i = 0; i < pack->sfxPatchCount; i++) {
            u32 tex;
            u32 v = pack->sfxPatches[i].id;
            if (v & 0xFFFF0000) {
                u32 idx = v >> 16;
                DataPack *s = OWNER_REF(DataPack, pack, idx);
                if (s->refs[0].pack == NULL) {
                    s->refs[0].pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(s->refs[0].name, DATAPACK_TOC, idx, 0), DATAPACK_TOC, 1);
                }
                tex = s->refs[0].pack->sfxIds[v & 0xFFFF];
            } else {
                tex = pack->sfxIds[v];
            }
            *(u32 *)(dst + pack->sfxPatches[i].offset) = tex;
        }
        for (i = 0; i < pack->shaderCount; i++) {
            pack->shaderIds[i] = ShaderHolder_AddShader(pack->shaders[i].shader);
        }
        for (i = 0; i < pack->gxShaderCount; i++) {
            DataPackGXShader *g = &pack->gxShaders[i];
            ShaderHolder_AddGX((u32)(dst + g->offset), pack->shaderIds[g->shader]);
        }
        {
            u32 j;
            u32 *trigger = (u32 *)pack->triggers;
            for (j = 0; j < pack->triggerCount; trigger += 0xB, j++) {
                Trigger_AddTrigger((s32 *)trigger);
            }
        }
    }
}

/* Releases everything a loaded data pack owns (sound effects, shaders, textures,
 * triggers and its tables), then clears the pack. Does nothing if it isn't loaded. */
void DataPack_ReleaseDataPack(void *packArg) {
    u8 *trigger;
    DataPackGXShader *gxShaders;
    u32 i;
    s8 hadTriggers = 0;
    DataPack *pack = (DataPack *)packArg;
    if (pack->sfxIds != 0) {
        for (i = 0; i < pack->sfxCount; i++)
            if (pack->sfxIds[i] != 0) DestroySFX(pack->sfxIds[i]);
        gxShaders = pack->gxShaders;
        for (i = 0; i < pack->gxShaderCount; i++)
            ShaderHolder_RemoveGX((s32)pack->data + gxShaders[i].offset);
        for (i = 0; i < pack->shaderCount; i++)
            ShaderHolder_RemoveShader(pack->shaders[i].shader);
        for (i = 0; i < pack->textureCount; i++)
            Gfx_UnLoadTexture(pack->textureIds[i]);
        trigger = pack->triggers;
        for (i = 0; i < pack->triggerCount; i++, trigger += 0x2C) {
            Trigger_ReleaseTrigger(trigger);
            hadTriggers = 1;
        }
        if (hadTriggers) Action_ReleaseAllActions();
        Deallocate(pack->sfxIds);
        Deallocate(pack->soundMemory);
        pack->sfxIds = 0;
        pack->soundMemory = 0;
        memset(pack, 0, sizeof(DataPack));
    }
}

/* Releases a loaded quadrant pack: removes its shader entries and vertices, frees its
 * memory and clears the pack's pointers. */
void DataPack_ReleaseQuadPack(void *quadArg) {
    QuadPack *quad = (QuadPack *)quadArg;
    QuadPackHeader *header = quad->header;
    if (header != NULL) {
        u8 *entry;
        s32 base;
        u32 i = 0;
        base = (s32)quad->data;
        entry = (u8 *)header->gxShaders;
        while (i < quad->header->gxShaderCount) {
            ShaderHolder_RemoveGX(base + ((DataPackGXShader *)entry)->offset);
            entry += 8;
            i++;
        }
        if (quad->vertexColorSeq != 0) {
            VertexColorSeqManager_RemoveVertices(quad->vertexColorSeq);
        }
        Deallocate(quad->memory);
        quad->memory = NULL;
        quad->root = 0;
        quad->vertexColorSeq = 0;
        quad->data = NULL;
        quad->header = NULL;
        quad->ready = 0;
    }
}

/* The script table at the start of a pack's data block. */
typedef struct ScriptEntry {
    s32 script;
    u32 id;
} ScriptEntry;
typedef struct ScriptTable {
    u32 count;
    ScriptEntry *entries;
} ScriptTable;

/* Looks up a script by id in the pack's script table; returns 0 if there's no table or no match. */
s32 DataPack_GetScript(DataPack *pack, s32 script)
{
  s32 off;
  ScriptEntry *entries;
  u32 i;
  ScriptTable *table = (ScriptTable *) pack->data;
  if (table == NULL)
  {
    return 0;
  }
  for (i = 0, off = 0; i < table->count; i++)
  {
    entries = table->entries;
    if ((u32) script == ((ScriptEntry *)((u8 *)entries + off))->id)
    {
      return entries[i].script;
    }
    off += sizeof(ScriptEntry);
  }
  return 0;
}
