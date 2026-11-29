/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on
#include "common.h"
#include "render.h"

typedef struct GXTexObj {
    u8 pad_00[0x20];
} GXTexObj;
void GXInitTexObj(void *, s32, u16, u16, u16, u32, u32, u32);
void GXInitTexObjLOD(void *obj, u32 minFilt, u32 magFilt, f32 minLod, f32 maxLod, f32 lodBias, u8 biasClamp, u8 doEdgeLod, u32 maxAniso);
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
void *GXGetTexObjData(void *);
void DCFlushRange(void *, u32);
extern s32 m_texture;
static u8 m_gxTexObjArray[511 * sizeof(GXTexObj)]; /* one GXTexObj per texture slot */
void Render_CreateTextureSlot();
void Render_DestroyTextureSlot();

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

/* Builds (or refreshes) the GX texture object for a texture slot: picks the GX format
   (RGBA8 or I8-style 0xE), flushes the data cache for new textures, rejects sizes over
   512, and sets up trilinear LOD limits when the texture has mipmaps. */
void Render_CreateTextureSlot(u32 slot, u32 unused1, void *unused2) {
    GXTexObj *texObj;
    u32 clampMode = (*(Texture **)&m_texture)[slot].wrap == 0;
    u16 gxFormat;
    void *texData;
    u32 hasMips;

    texObj = (GXTexObj *)m_gxTexObjArray + slot;
    if (GXGetTexObjData(texObj) != NULL) {
        Texture *textures = *(Texture **)&m_texture;
        void *existingData;
        switch (textures[slot].format) {
        case 0:
        case 2:
            break;
        case 1:
            gxFormat = 6;
            break;
        case 4:
            gxFormat = 0xE;
            break;
        }
        hasMips = textures[slot].mipmaps > 1;
        existingData = GXGetTexObjData(texObj);
        GXInitTexObj(texObj, (s32)existingData,
                     textures[slot].width,
                     textures[slot].height,
                     gxFormat, clampMode, clampMode, hasMips);
        return;
    }

    switch ((*(Texture **)&m_texture)[slot].format) {
    case 0:
    case 2:
        break;
    case 1:
        DCFlushRange((*(Texture **)&m_texture)[slot].data,
                     (*(Texture **)&m_texture)[slot].width * ((*(Texture **)&m_texture)[slot].height * 4));
        gxFormat = 6;
        texData = (*(Texture **)&m_texture)[slot].data;
        (*(Texture **)&m_texture)[slot].mipmaps = 0;
        break;
    case 4:
        DCFlushRange((*(Texture **)&m_texture)[slot].data,
                     (*(Texture **)&m_texture)[slot].width * (*(Texture **)&m_texture)[slot].height);
        gxFormat = 0xE;
        texData = (*(Texture **)&m_texture)[slot].data;
        break;
    }

    if ((*(Texture **)&m_texture)[slot].width > 0x200 || (*(Texture **)&m_texture)[slot].height > 0x200) return;
    GXInitTexObj(texObj, (s32)texData,
                 (*(Texture **)&m_texture)[slot].width,
                 (*(Texture **)&m_texture)[slot].height,
                 gxFormat, clampMode, clampMode,
                 (*(Texture **)&m_texture)[slot].mipmaps > 1);
    if ((*(Texture **)&m_texture)[slot].mipmaps > 1) {
        GXInitTexObjLOD(texObj, 5, 1, 0.0f, (f32)((*(Texture **)&m_texture)[slot].mipmaps - 1) / 1.15f,
                        -1.0f, 1, 1, 0);
    }
}
/* Resets a texture slot to a blank 32x32 texture object. */
void Render_DestroyTextureSlot(s32 slot) {
    GXInitTexObj((u8*)m_gxTexObjArray + (slot << 5), 0, 0x20, 0x20, 6, 0, 0, 0);
}

u32 m_curTexture; /* texture loaded into GX_TEXMAP0 */
void GXSetNumTexGens();
void GXSetTevOp();
void GXSetTevOrder();
void GXLoadTexObj();
/* Binds texture slot texHandle to TEV stage 0 and loads its texture object; 0xFFFF disables texturing. Skips the reload when that slot is already current. */
void Render_SetTextureHandle(u32 texHandle)
{
  u16 tex = texHandle;
  u8 *texObj;
  u16 newHandle;
  newHandle = tex;
  if (tex == 0xFFFF)
  {
    GXSetNumTexGens(0);
    GXSetTevOp(0, 4);
    GXSetTevOrder(0, 0xFF, 0xFF, 4);
    m_curTexture = 0xFFFF;
    return;
  }
  if (m_curTexture != newHandle)
  {
    GXSetNumTexGens(1);
    tex = texHandle;
    GXSetTevOp(0, 0);
    texObj = m_gxTexObjArray + (((u16) tex) << 5);
    GXSetTevOrder(0, 0, 0, 4);
    GXLoadTexObj(texObj, 0);
    m_curTexture = (u16) tex;
  }
}
