/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on
#include "common.h"
#include "render.h"

extern char str_tga_path_fmt[8];
typedef struct GXTexObj {
    u8 pad_00[0x20];
} GXTexObj;
typedef struct TexEnt {
    char name[0x24];
    u32 data;
    u8 pad_28[4];
    f32 lodBias;
    u16 width;      /* 0x30: the Texture layout (render.h) */
    u16 height;     /* 0x32 */
    u8 pad_34[2];
    s16 refs;
    u8 pad_38[2];
    u16 packData;   /* 0x3A: see Texture.packData */
    u16 view;
    u16 wrap;
} TexEnt;
/* .sbss is laid out in reverse declaration order. */
s32 m_texture;       /* the texture table (TexEnt[m_totalTextures]) */
s32 m_totalTextures;
extern s32 m_currentView;
s32 LoadBTF_RAM(s32, s32);
s32 sprintf(char *, const char *, ...);
s32 Allocate();
void Render_CreateTextureSlot();
void *memset(void *, s32, u32);
void Deallocate();
void Render_DestroyTextureSlot();
void *memcpy();
void Gfx_TextureHandler_Destroy(void);
s32 Gfx_TextureHandler_Create(void);
void strcpy(char *, const char *);
char *strstr(const char *s1, const char *s2);
int strcmp(const char *str1, const char *str2);
short strncpy(char *dst, const char *src, u32 n);
void strcpy(char *dst, const char *src);
u32 strlen(const char *s);
s32 Allocate(s32 size, s32 alignment, const char *tag);
void Deallocate(void *block);
void Gfx_FontManager_Init(void);
u32 strlen(const char *);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

/* Allocates and zeroes the texture table: 0x1FF entries of 0x40 bytes each. Always returns 1. */
s32 Gfx_TextureHandler_Create(void) {
    void *table;

    m_totalTextures = 0x1FF;
    table = (void *)Allocate(0x7FC0, 0, "");
    m_texture = (s32)table;
    memset(table, 0, m_totalTextures << 6);
    return 1;
}

/* Destroys every texture slot after 0, frees each slot's data unless it's shared, then frees the texture table. */
void Gfx_TextureHandler_Destroy(void) {
    s32 offset;
    u32 slot;
    u8 *entry;

    offset = 0x40;
    slot = 1;
    while (slot < (u32)m_totalTextures) {
        Render_DestroyTextureSlot(slot);
        entry = (u8 *)m_texture + offset;
        if ((((TexEnt *)entry)->data != 0) && (((TexEnt *)entry)->packData == 0)) {
            Deallocate((void *)((TexEnt *)entry)->data);
        }
        offset += 0x40;
        slot += 1;
    }
    Deallocate((void *)m_texture);
    m_texture = 0;
}

/* Frees the data of every texture slot after 0 (their TexEnt entries are 0x40 bytes) and clears the slots, then the font manager. */
void Gfx_TextureManager_Init(void) {
    s32 off;
    u32 i;

    off = 0x40;
    i = 1;
    for (; i < (u32)m_totalTextures; off += 0x40, i++) {
        Render_DestroyTextureSlot(i);
        if (((TexEnt *)((u8 *)m_texture + off))->data != 0 && ((TexEnt *)((u8 *)m_texture + off))->packData == 0) {
            Deallocate((void *)((TexEnt *)((u8 *)m_texture + off))->data);
        }
        memset((u8 *)m_texture + off, 0, 0x20);
        ((TexEnt *)((u8 *)m_texture + off))->refs = 0;
        ((TexEnt *)((u8 *)m_texture + off))->width = 0;
        ((TexEnt *)((u8 *)m_texture + off))->height = 0;
        ((TexEnt *)((u8 *)m_texture + off))->data = 0;
    }
    Gfx_FontManager_Init();
}

s32 LoadBTF(char *, s32);
s32 LoadTGA(char *, s32);
s32 stricmp(const char *, const char *);
extern char g_strNoTexture[7];
extern char g_strExtTgaLower[5];
extern char g_strExtTgaUpper[5];
extern char g_strExtBtf[5];
#pragma push
static inline void Gfx_TextureSetView(const s8 view, TexEnt * const entry) { entry->view = view; }
static inline TexEnt *Gfx_GetTexEnt(u16 index) {
    return &((TexEnt *)m_texture)[index];
}
/* Loads a texture by name (extension stripped, max 0x22 chars) into the texture table.
   Reuses an existing entry with the same name and view (bumping its refcount);
   otherwise loads a .btf or .tga into a free slot. Returns the slot, or 0xFFFF on failure. */
u16 Gfx_LoadTexture(char *fileName) {
char name[0x100];char *ext;u16 slot;u16 i;TexEnt *entry;s32 loaded;s32 view;u32 total;
if(strcmp(fileName,g_strNoTexture)==0)return 0xFFFF;
strcpy(name,fileName);
ext=strstr(name,g_strExtTgaLower);
if(ext!=NULL)*ext=0;
else {ext=strstr(name,g_strExtTgaUpper);if(ext!=NULL)*ext=0;
else {ext=strstr(name,g_strExtBtf);if(ext!=NULL)*ext=0;}}
if(strlen(name)>0x22)name[0x22]=0;
for(i=1;i<(u32)m_totalTextures;i++){
u32 offset = (u32)i * sizeof(TexEnt);
if(stricmp(name,((TexEnt*)(m_texture+offset))->name)==0&&
m_currentView==((u16 (*)[32])m_texture)[i][30]){
entry=(TexEnt*)m_texture;
entry=(TexEnt*)((u32)entry+offset);
entry->refs++;return i;
}}
for(slot=1;slot<(total=(u32)m_totalTextures);slot++){
if(((TexEnt*)m_texture)[slot].data==0)break;
}
if(slot>=total)slot=total-1;
entry=&((TexEnt*)m_texture)[slot];entry->wrap=0;
loaded=LoadBTF(name,slot);
if(loaded==0)loaded=LoadTGA(name,slot);
if(loaded==0)return 0xFFFF;
strncpy(((TexEnt*)m_texture)[slot].name,name,0x24);
entry=&((TexEnt*)m_texture)[slot];entry->refs++;
view=m_currentView;
((TexEnt*)(m_texture+6))[slot].refs=(s8)view;
entry=(TexEnt*)m_texture;
entry=(TexEnt*)((u32)entry+(u32)slot*0x40);
entry->lodBias=0.25f;
((TexEnt *)(m_texture + 4))[slot].refs = 0;
return slot;
}

s32 LoadBTF(char *name, s32 texIdx)
{
    struct BTFHeader {
        u8 version;
        u8 unk9;
        s16 height;
        s16 width;
        s16 format;
        s16 paletteCount;
        s16 mipCount;
        s32 unk14;
    } hdr;
    char path[64];
    u8 palette[0x400];
    s32 total;
    s32 fd;
    s32 size;
    s16 height;
    s16 mip;
    s16 width;
    s16 mips;
    s32 i;
    s16 idx;
    u8 *out;
    u8 *in;
    u8 *tmp;

    sprintf(path, "%s.btf", name);
    fd = File_Open(0, path, 0, 0);
    if (fd < 0) return 0;
    File_Read(fd, 1, &hdr);
    File_Seek(fd, -1, 1);
    if (hdr.version == 1) {
        File_Read(fd, 0xC, &hdr);
        hdr.unk9 = 0;
        hdr.unk14 = 0;
    } else if (hdr.version == 2) {
        File_Read(fd, 0xC, &hdr);
        hdr.unk14 = 0;
    } else if (hdr.version == 3) {
        File_Read(fd, 0x10, &hdr);
    }
    height = hdr.height;
    mips = hdr.mipCount;
    if (height > 0x400 || hdr.width > 0x400) return 0;
    if (height == 0 || hdr.width == 0) return 0;
    (*(Texture **)&m_texture)[texIdx].height = height;
    (*(Texture **)&m_texture)[texIdx].width = width = hdr.width;
    total = 0;
    mip = 1;
    while (width != 1 && height != 1) {
        if (mips-- == 0) break;
        total = total + width * height;
        width = width >> 1;
        if (width == 0) width = 1;
        height = height >> 1;
        if (height == 0) height = 1;
        mip++;
    }
    if (mip == 1) total = height * width;
    tmp = 0;
    (*(Texture **)&m_texture)[texIdx].mipmaps = mip;
    switch (hdr.format) {
    case 12:
        size = total / 2;
        out = (u8 *)Allocate(size, 0, "");
        (*(Texture **)&m_texture)[texIdx].data = out;
        tmp = (u8 *)Allocate(size, 0, "");
        (*(Texture **)&m_texture)[texIdx].format = 4;
        File_Read(fd, size, out);
        break;
    case 32:
        size = total * 4;
        out = (u8 *)Allocate(size, 0, "");
        (*(Texture **)&m_texture)[texIdx].data = out;
        in = tmp = (u8 *)Allocate(size, 0, "");
        (*(Texture **)&m_texture)[texIdx].format = 1;
        File_Read(fd, size, in);
        for (i = 0; i < total; i++) {
            out[0] = in[2];
            out[1] = in[1];
            out[2] = in[0];
            out[3] = in[3];
            in += 4;
            out += 4;
        }
        break;
    case 24:
        size = total * 3;
        out = (u8 *)Allocate(size, 0, "");
        (*(Texture **)&m_texture)[texIdx].data = out;
        in = tmp = (u8 *)Allocate(size, 0, "");
        (*(Texture **)&m_texture)[texIdx].format = 0;
        File_Read(fd, size, in);
        for (i = 0; i < total; i++) {
            out[0] = in[2];
            out[1] = in[1];
            out[2] = in[0];
            in += 3;
            out += 3;
        }
        break;
    case 9:
        out = (u8 *)Allocate(total * 4, 0, "");
        (*(Texture **)&m_texture)[texIdx].data = out;
        in = tmp = (u8 *)Allocate(total, 0, "");
        (*(Texture **)&m_texture)[texIdx].format = 1;
        memset(palette, 0, 0x400);
        if (hdr.paletteCount > 0) {
            File_Read(fd, hdr.paletteCount * 4, palette);
        } else {
            s32 gray;
            u8 *pal;
            for (gray = 0; gray < 0xFF; gray++) {
                pal = (u8 *)gray; /* two steps, needed for matching (palette + gray colours the unrolled loop differently) */
                pal = palette + (u32)pal;
                pal[2] = gray;
                pal[1] = gray;
                pal[0] = gray;
            }
        }
        File_Read(fd, total, in);
        for (i = 0; i < total; i++) {
            idx = (in[0] & 0xFF) * 4; /* the mask is needed for matching */
            out[0] = palette[idx + 2];
            out[1] = palette[idx + 1];
            out[2] = palette[idx];
            out[3] = palette[idx + 3];
            in++;
            out += 4;
        }
        break;
    case 8:
        out = (u8 *)Allocate(total * 3, 0, "");
        (*(Texture **)&m_texture)[texIdx].data = out;
        in = tmp = (u8 *)Allocate(total, 0, "");
        (*(Texture **)&m_texture)[texIdx].format = 0;
        memset(palette, 0, 0x300);
        if (hdr.paletteCount > 0) {
            File_Read(fd, hdr.paletteCount * 3, palette);
        } else {
            s32 gray;
            u8 *pal;
            for (gray = 0; gray < 0xFF; gray++) {
                pal = (u8 *)gray; /* two steps, needed for matching (palette + gray colours the unrolled loop differently) */
                pal = palette + (u32)pal;
                pal[2] = gray;
                pal[1] = gray;
                pal[0] = gray;
            }
        }
        File_Read(fd, total, in);
        for (i = 0; i < total; i++) {
            idx = in[0] * 3;
            out[0] = palette[idx + 2];
            out[1] = palette[idx + 1];
            out[2] = palette[idx];
            in++;
            out += 3;
        }
        break;
    }
    Deallocate(tmp);
    File_Close(fd);
    Render_CreateTextureSlot(texIdx, hdr.mipCount > 0);
    return 1;
}

/* Loads "<name>.tga" into texture slot `slot` as RGB/RGBA, swapping BGR(A) to RGB(A); returns 1 on success, 0 on failure. */
s32 LoadTGA(char *name, s32 slot)
{
    u8 header[0x12];
    char path[0x38];
    s32 fileSize;
    s32 fd;
    u8 *dst;
    u8 *src;
    u8 *fileBuf;
    s32 bytesPerPixel;
    s32 i;
    s16 height, width;

    sprintf(path, str_tga_path_fmt, name);
    fd = File_Open(0, path, 0, 0);
    if (fd == -1) {
        return 0;
    }
    File_Read(fd, 0x12, header);
    (*(Texture **)&m_texture)[slot].height = height = header[0xE] + (header[0xF] << 8);
    (*(Texture **)&m_texture)[slot].width = width = header[0xC] + (header[0xD] << 8);
    if (height > 0x400 || width > 0x400) {
        return 0;
    }
    if (height == 0 || width == 0) {
        return 0;
    }
    (*(Texture **)&m_texture)[slot].mipmaps = 0;
    i = width * height;
    bytesPerPixel = 3;
    if (header[0x10] == 0x20) {
        bytesPerPixel = 4;
    }
    dst = (u8 *)Allocate(i * bytesPerPixel, 0, "");
    (*(Texture **)&m_texture)[slot].data = dst;
    fileSize = (header[0x10] >> 3) * ((*(Texture **)&m_texture)[slot].width * (*(Texture **)&m_texture)[slot].height);
    src = fileBuf = (u8 *)Allocate(fileSize, 0, "");
    switch (header[0x10]) {
    case 8:
        break;
    case 32:
        (*(Texture **)&m_texture)[slot].format = 1;
        File_Read(fd, fileSize, src);
        for (i = 0; i < fileSize; i += 4) {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = src[3];
            src += 4;
            dst += 4;
        }
        break;
    case 24:
        (*(Texture **)&m_texture)[slot].format = 0;
        File_Read(fd, fileSize, src);
        for (i = 0; i < fileSize; i += 3) {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            src += 3;
            dst += 3;
        }
        break;
    case 16:
        (*(Texture **)&m_texture)[slot].format = 0;
        File_Read(fd, fileSize, src);
        for (i = 0; i < fileSize; i += 2) {
            dst[0] = (src[0] & 0x7C00) >> 7;
            dst[1] = (src[0] & 0x3E0) >> 2;
            dst[2] = (src[0] & 0x1F) << 3;
            src += 2;
            dst += 3;
        }
        break;
    }
    File_Close(fd);
    Deallocate(fileBuf);
    Render_CreateTextureSlot(slot, 1);
    return 1;
}

#pragma push
#pragma opt_propagation off
/* Allocates a free texture slot, loads a BTF texture from RAM at `*cursor` (advancing `*cursor`),
 * names it `"/pack:%d"`, and initializes its refcount, view, LOD bias, and wrap flags. */
u16 Gfx_LoadTexture_RAM(s32 *cursor) {
    u16 zero;
    u16 one;
    u8 name[0x20];
    u32 offset;
    u32 total;
    u16 index;
    u8 *entry;
    s8 view;

    for (index = 1; index < (total = (u32)m_totalTextures); index++) {
        if (((TexEnt *)m_texture)[index].data == 0)
            break;
    }
    if (index >= total)
        index = total - 1;
    *cursor = LoadBTF_RAM(*cursor, index);
    sprintf((char *)name, "/pack:%d", index);
    offset = (u32)index * sizeof(TexEnt);
    memcpy((u8 *)m_texture + offset, name, 0x20);
    entry = (u8 *)m_texture + offset;
    ((TexEnt *)entry)->refs += 1;
    view = m_currentView;
    entry = (u8 *)m_texture + offset;
    ((TexEnt *)entry)->view = view;
    entry = (u8 *)m_texture + offset;
    ((TexEnt *)entry)->lodBias = 0.25f;
    one = 1;
    entry = (u8 *)m_texture + offset;
    ((TexEnt *)entry)->packData = one;
    zero = 0;
    entry = (u8 *)m_texture + offset;
    ((TexEnt *)entry)->wrap = zero;
    return index;
}
#pragma pop
#pragma pop
/* Copies a BTF texture header (big-endian fields, byte-swapped here) into texture
 * slot `slot`, creates the slot, and returns the address just past the 16-byte header. */
s32 LoadBTF_RAM(s32 cursor, s32 slot) {
    struct BtfRam {
        u16 format;
        u16 width;
        u16 height;
        u16 mipmaps;
        u32 data;
        u32 unkC;
    } *hdr = (struct BtfRam *)cursor;

    (*(Texture **)&m_texture)[slot].height = ((hdr->height & 0xFF00) >> 8) | ((hdr->height & 0xFF) << 8);
    (*(Texture **)&m_texture)[slot].width = ((hdr->width & 0xFF00) >> 8) | ((hdr->width & 0xFF) << 8);
    (*(Texture **)&m_texture)[slot].mipmaps = ((hdr->mipmaps & 0xFF00) >> 8) | ((hdr->mipmaps & 0xFF) << 8);
    (*(Texture **)&m_texture)[slot].data = (void *)hdr->data;
    (*(Texture **)&m_texture)[slot].unk_28 = hdr->unkC;
    (*(Texture **)&m_texture)[slot].format = ((hdr->format & 0xFF00) >> 8) | ((hdr->format & 0xFF) << 8);
    Render_CreateTextureSlot(slot, 1);
    return cursor + 0x10;
}

void Render_CreateTextureSlot(u32, u32, void*);
/* Sets the wrap mode of texture slot `texture_index` (64-byte Texture entries in m_texture) and re-creates its render slot. */
void Gfx_SetTextureWrapMode(u16 texture_index, s16 wrap_mode) {
    Texture *texture = (Texture*)((u8*)m_texture + ((u32)texture_index << 6));
    texture->wrap = wrap_mode;
    Render_CreateTextureSlot(texture_index, 1, texture);
}

/* Loads palettes from RAM: empty on GameCube (no paletted textures to upload). */
void Gfx_LoadPalettes_RAM(void) {
}

#pragma push
#pragma opt_propagation off
/* Drops one reference to a texture slot. On the last reference, destroys the slot's GX texture object,
   frees its data if the slot owns it, and clears the slot's header. */
void Gfx_UnLoadTexture(u16 slot)
{
  Texture *tex;
  s16 refs;
  u32 off;
  u32 zero;
  s32 index = slot;

  if (((u32)index < ((u32)m_totalTextures)) && (((u32)m_texture) != 0))
  {
    off = ((u32)slot) << 6;
    tex = (Texture *)(((u8 *)m_texture) + off);
    refs = (tex->refCount = tex->refCount - 1);
    if (refs == 0)
    {
      Render_DestroyTextureSlot(index);
      tex = (Texture *)(((u8 *)m_texture) + off);
      if (tex->packData == 0)
      {
        Deallocate(tex->data);
      }
      memset(((u8 *)m_texture) + off, 0, 0x20);
      tex = (Texture *)(((u8 *)m_texture) + off);
      zero = 0;
      tex->refCount = zero;
      tex = (Texture *)(((u8 *)m_texture) + off);
      tex->width = zero;
      tex = (Texture *)(((u8 *)m_texture) + off);
      tex->height = zero;
      tex = (Texture *)(((u8 *)m_texture) + off);
      tex->data = (void *)zero;
    }
  }
}
#pragma pop
