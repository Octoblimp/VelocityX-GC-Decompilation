/* Geometry: the table of loaded geometry objects. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

void strcpy();
u32 strlen();
void Geometry_Destroy(void);
extern u32 Allocate(s32, s32, void *);
void *g_pGeometryHandler; /* the GeoHdl table */
typedef struct GeoEnt { void *data; char name[0x40]; s16 refs; s16 pad; } GeoEnt;
typedef struct GeoHdl { GeoEnt ents[0x800]; s32 count; u32 max; } GeoHdl;
/* the table entry at byte offset off (the code walks the table with byte offsets) */
/* A loaded geometry (.gn): its groups, each with a table of texture references. */
typedef struct GeoTexRef { u8 pad00[0x16]; u16 texIndex; s16 texture; u8 pad1A[6]; } GeoTexRef; /* 0x20 */
typedef struct GeoGroup {
    u16 pad00;
    u16 numTexRefs;         /* 0x02 */
    u8 pad04[4];
    GeoTexRef *texRefs;     /* 0x08 */
    u8 pad0C[8];
    s32 texBase;            /* 0x14 added to GeoTexRef.texIndex */
} GeoGroup;                 /* 0x18 */
typedef struct GeoData { u16 pad00; u16 numGroups; u8 pad04[4]; GeoGroup *groups; } GeoData;
#define GEO_SLOT(off) ((GeoEnt *)((u8 *)g_pGeometryHandler + (off)))
void Geometry_Init(s8 clearAll);
void Geometry_FreeGeometry(void *);
void Deallocate(void *);
void *LoadDataChunkFile(char *name);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Allocates the geometry handler: a table of 0x800 entries plus used count and capacity; clears every entry. Returns 0 on allocation failure. */
s32 Geometry_Create(void) {
    u32 i;

    g_pGeometryHandler = (void *)Allocate(0x24008, 0, "");
    if (g_pGeometryHandler == 0) {
        return 0;
    }
    ((GeoHdl *)g_pGeometryHandler)->max = 0x800;
    ((GeoHdl *)g_pGeometryHandler)->count = 0;
    for (i = 0; i < ((GeoHdl *)g_pGeometryHandler)->max; i++) {
        ((GeoHdl *)g_pGeometryHandler)->ents[i].data = 0;
        ((GeoHdl *)g_pGeometryHandler)->ents[i].refs = 0;
    }
    return 1;
}
/* Frees all geometry, then releases and clears the geometry handler. */
void Geometry_Destroy(void) {
    Geometry_Init(1);
    Deallocate(g_pGeometryHandler);
    g_pGeometryHandler = 0;
}
/* Frees every geometry in the handler's table; if clearAll == 1 the reference counts are zeroed first so each entry is released regardless of use. */
void Geometry_Init(s8 clearAll) {
    u32 i;

    for (i = 0; i < ((GeoHdl *)g_pGeometryHandler)->max; i++) {
        if (clearAll == 1) {
            ((GeoHdl *)g_pGeometryHandler)->ents[i].refs = 0;
        }
        Geometry_FreeGeometry(((GeoHdl *)g_pGeometryHandler)->ents[i].data);
    }
}
/* Drops one reference to a geometry in the handler's slot table. When the
   last reference goes, the data is freed and its slot is cleared. */
void Geometry_FreeGeometry(void *geometry) {
    u32 slotOff;
    u32 i;
    if (geometry != 0) {
        i = 0;
        slotOff = 0;
        while (i < ((GeoHdl *)g_pGeometryHandler)->max) {
            GeoEnt *slot = GEO_SLOT(slotOff);
            if (slot->data == geometry) {
                slot->refs -= 1;
                if (GEO_SLOT(slotOff)->refs < 1) {
                    Deallocate(geometry);
                    GEO_SLOT(slotOff)->data = 0;
                    GEO_SLOT(slotOff)->name[0] = 0;
                    ((GeoHdl *)g_pGeometryHandler)->count--;
                }
            }
            slotOff += sizeof(GeoEnt);
            i++;
        }
    }
}

/* Returns the loaded geometry for `name` (extension stripped), bumping its
   refcount; loads it from disk into a free cache slot and loads its textures
   if it isn't cached yet. Returns NULL if no slot is free or loading fails. */
void *Geometry_Get(char *name) {
    void strcpy(void *, void *);
    void strcat(void *, void *);
    u32 strlen(const char *);
    s32 stricmp(const char *, const char *);
    void *strrchr(void *, s32);
    void *LoadDataChunkFile(char *);
    s16 Gfx_LoadTexture(s32);
    char path[256];
    char *dot;
    s32 meshOff;
    void *geometry;
    u32 groupIdx;
    u32 i;
    s32 freeSlot;
    s32 slotOff;
    GeoGroup *group;
    GeoEnt *slot;
    s32 off;

    freeSlot = -1;
    if (name == NULL) {
        return NULL;
    }
    strcpy(path, name);
    dot = strrchr(path, 0x2E);
    if (dot != NULL && dot[1] == 'g') {
        dot[0] = 0;
    } else {
        strlen(path);
    }
    for (i = 0, slotOff = 0; i < ((GeoHdl *)g_pGeometryHandler)->max; slotOff += sizeof(GeoEnt), i++) {
        if (GEO_SLOT(slotOff)->data != 0 && stricmp(GEO_SLOT(slotOff)->name, path) == 0) {
            off = i * sizeof(GeoEnt);
            slot = GEO_SLOT(off);
            slot->refs = slot->refs + 1;
            return GEO_SLOT(off)->data;
        }
        if (GEO_SLOT(slotOff)->data == 0 && (u32)(freeSlot + 0x10000) == 0xFFFF) {
            freeSlot = i;
        }
    }
    if ((u32)(freeSlot + 0x10000) == 0xFFFF) {
        return NULL;
    }
    freeSlot = freeSlot * sizeof(GeoEnt);
    strcpy(GEO_SLOT(freeSlot)->name, path);
    strcat(path, ".gn");
    geometry = LoadDataChunkFile(path);
    if (geometry == NULL) {
        return NULL;
    }
    slot = GEO_SLOT(freeSlot);
    slot->refs = slot->refs + 1;
    GEO_SLOT(freeSlot)->data = geometry;
    ((GeoHdl *)g_pGeometryHandler)->count = ((GeoHdl *)g_pGeometryHandler)->count + 1;
    groupIdx = 0;
    meshOff = 0;
    while (groupIdx < ((GeoData *)geometry)->numGroups) {
        group = (GeoGroup *)((u8 *)((GeoData *)geometry)->groups + meshOff);
        i = 0;
        freeSlot = i;
        /* numTexRefs, texRefs[].texture and texBase stay byte offsets: the field forms change the object */
        while (i < *(u16 *)((u8 *)group + 2)) {
            u16 texIdx = ((GeoTexRef *)((u8 *)group->texRefs + freeSlot))->texIndex;
            if (texIdx != 0xFFFF) {
                *(s16 *)((u8 *)(*(u8 **)((u8 *)group + 8)) + freeSlot + 0x18) = Gfx_LoadTexture(*(s32 *)((u8 *)group + 0x14) + texIdx);
            }
            freeSlot += sizeof(GeoTexRef);
            i++;
        }
        meshOff += sizeof(GeoGroup);
        groupIdx++;
    }
    return geometry;
}
