/* Renderer data shared by the Gfx and Render units: render windows (one per split-screen
   view), the global render state, and the two per-frame display-list blocks. */
#ifndef RENDER_H
#define RENDER_H

#include "common.h"
#include <dolphin/gx.h>

#define RENDER_WINDOW_COUNT 5 /* window 0 = full screen, 1-4 = split-screen views */

/* A colour that some code copies as bytes and some as one word. */
typedef union RenderColor {
    GXColor rgba;
    u32 packed;
} RenderColor;

/* A 16-byte vector that is copied as four words; f gives the float components. */
typedef union RenderVec4Words {
    s32 w[4];
    f32 f[4];
} RenderVec4Words;

/* A 16-byte vector copied as a struct. */
typedef struct RenderVec4 {
    f32 x, y, z, w;
} RenderVec4;

/* One render window (g_window, 0x2D0 bytes each). The matrices are 4x4 row-vector
   matrices; GX gets the transposed 3x4 form (MatrixToMtxTranspose). */
typedef struct RenderWindow {
    f32 worldMtx[4][4];         /* 0x000: current object's world matrix */
    f32 viewMtx[4][4];          /* 0x040: camera view matrix */
    f32 modelViewMtx[4][4];     /* 0x080: world * view */
    f32 screenMtx[4][4];        /* 0x0C0: view space to screen (pixels and depth) */
    f32 modelScreenMtx[4][4];   /* 0x100: model-view * screen */
    f32 cameraMtx[4][4];        /* 0x140: world matrix state 0xFFFF (camera-relative objects) */
    f32 camPos[4];              /* 0x180 */
    f32 camForward[4];          /* 0x190 */
    f32 camUp[4];               /* 0x1A0 */
    f32 camRight[4];            /* 0x1B0 */
    f32 cullPlanes[5][4];       /* 0x1C0: top, bottom, left, right, near (widened field of view) */
    u8 pad210[0x10];
    f32 clipPlanes[5][4];       /* 0x220: top, bottom, left, right, near */
    f32 fov;                    /* 0x270: degrees */
    f32 fovSin;                 /* 0x274 */
    f32 halfMarginX;            /* 0x278 */
    f32 halfMarginY;            /* 0x27C */
    u32 width;                  /* 0x280 */
    u32 height;                 /* 0x284 */
    u32 halfWidth;              /* 0x288 */
    u32 halfHeight;             /* 0x28C */
    f32 offsetX;                /* 0x290 */
    f32 offsetY;                /* 0x294 */
    f32 scaleX;                 /* 0x298 */
    f32 scaleY;                 /* 0x29C */
    f32 depthScale;             /* 0x2A0 */
    f32 depthOffset;            /* 0x2A4 */
    f32 centerX;                /* 0x2A8 */
    f32 centerY;                /* 0x2AC */
    u32 left;                   /* 0x2B0: viewport rectangle, inclusive */
    u32 right;                  /* 0x2B4 */
    u32 top;                    /* 0x2B8 */
    u32 bottom;                 /* 0x2BC */
    RenderColor overlayColor;   /* 0x2C0: screen overlay, per-channel maximum of this frame's requests */
    u32 overlay;                /* 0x2C4: overlay kind (0 = none) */
    s32 mode;                   /* 0x2C8 */
    f32 coronaScale;            /* 0x2CC: 1 / sin(fov / 2) scaled */
} RenderWindow;                 /* 0x2D0 */

/* Geometry group flags (GeomGroup.flags). */
#define GEOM_GROUP_ALPHA      0x0001
#define GEOM_GROUP_DECAL      0x0002  /* decal list; RenderGroup draws it with EnvMap */
#define GEOM_GROUP_LIT        0x0004
#define GEOM_GROUP_SORTED     0x0010  /* RenderGroup adds a second EnvMap pass in single view */
#define GEOM_GROUP_HIDDEN     0x0040
#define GEOM_GROUP_ALPHA_SORT 0x0080
#define GEOM_GROUP_FLAGGED    0x0100  /* RenderGroup draws it with DrawGroupWireframe */
#define GEOM_GROUP_SHADOW     0x4000  /* tested on a LOD's first group: a shadow-volume LOD (edge lists, drawn by Render_DrawShadows); RenderGroup skips such groups */
#define GEOM_GROUP_WIREFRAME  0x8000

/* One entry of the texture table (m_texture, 0x40 bytes each). */
typedef struct Texture {
    u8 pad_00[0x24];
    void *data;                 /* 0x24 */
    u32 unk_28;
    u8 pad_2C[4];
    u16 width;                  /* 0x30 */
    u16 height;                 /* 0x32 */
    u16 mipmaps;                /* 0x34 */
    s16 refCount;               /* 0x36 */
    u16 format;                 /* 0x38: TEXTURE_FORMAT_* */
    u16 packData;               /* 0x3A: 1 = data lies in a loaded pack (Gfx_LoadTexture_RAM), not freed */
    u8 pad_3C[0x3E - 0x3C];
    u16 wrap;                   /* 0x3E */
} Texture;                      /* 0x40 */

/* Texture.format 4 textures drawn with blend mode 5 are alpha-tested cut-outs. */
#define TEXTURE_FORMAT_CUTOUT 4
#define BLEND_MODE_CUTOUT     5

/* Texture scrolling of a geometry group. */
typedef struct GeomTexAnim {
    f32 scrollU;                /* 0x00 */
    f32 scrollV;                /* 0x04 */
    RenderColor color;          /* 0x08: constant colour when flags & GEOM_TEXANIM_COLOR */
    u32 flags;                  /* 0x0C */
} GeomTexAnim;
#define GEOM_TEXANIM_COLOR 2

/* One material group of a geometry LOD: a GX display list with its texture and flags. */
typedef struct GeomGroup {
    u16 unk00;
    u16 flags;                  /* 0x02: GEOM_GROUP_* */
    u8 envColor[4];             /* 0x04: RGBA tint of the env-map pass */
    u8 pad08[4];
    struct GeomTexAnim *texAnim; /* 0x0C: optional texture scroll */
    u32 displayListSize;        /* 0x10: 0 = empty group */
    u16 blendMode;              /* 0x14: 5 = alpha-tested cut-out with a format-4 texture */
    u8 pad16[2];
    u16 texture;                /* 0x18 */
    u16 altTexture;             /* 0x1A: used when texture == 0 */
    void *displayList;          /* 0x1C */
} GeomGroup;                    /* 0x20 */

/* One level of detail of a geometry (LodGeometry.lods, 0x18 bytes each). */
typedef struct GeomLOD {
    u16 unk00;
    u16 numGroups;              /* 0x02 */
    u16 vertexStride;           /* 0x04 */
    u8 pad06[2];
    GeomGroup *groups;          /* 0x08 */
    s32 vertexBuffer;           /* 0x0C */
    u8 pad10[8];
} GeomLOD;                      /* 0x18 */

/* A point light of the render state. */
typedef struct RenderPointLight {
    f32 pos[4];                 /* 0x00 */
    f32 range;                  /* 0x10 */
    RenderColor color;          /* 0x14 */
    u8 pad18[8];
} RenderPointLight;             /* 0x20 */

#define RENDER_MAX_POINT_LIGHTS 3

/* Render state flags (RenderState.flags). */
#define RENDER_STATE_CONST_COLOR 0x10    /* draw geometry with constColor */
#define RENDER_STATE_FLAG_40000  0x40000

/* The global render state (g_state). */
typedef struct RenderState {
    RenderPointLight lights[RENDER_MAX_POINT_LIGHTS]; /* 0x00 */
    f32 dirLightDir[4];         /* 0x60 */
    RenderColor dirLightColor;  /* 0x70 */
    RenderColor constColor;     /* 0x74 */
    RenderColor ambientColor;   /* 0x78 */
    u32 flags;                  /* 0x7C: RENDER_STATE_* */
    f32 unk80;                  /* 0x80 */
    s32 unk84;                  /* 0x84: 0xFFFF draws alpha triangles untextured */
    s32 unk88;                  /* 0x88 */
    u16 debugFont;              /* 0x8C */
    s8 lightsDirty;             /* 0x8E: lights changed since the last light set was stored */
    s8 defaultEnvmap;           /* 0x8F: nonzero = use envmap entry 0 */
    u8 numLights;               /* 0x90 */
    u8 unk91;                   /* 0x91 */
    u8 unk92;                   /* 0x92 */
    u8 worldIsIdentity;         /* 0x93: the identity world matrix is loaded */
    s8 envMapMode;              /* 0x94 */
    u8 pad95[3];
    f32 farClip;                /* 0x98: LOD / far clipping distance */
    u8 pad9C[4];
} RenderState;                  /* 0xA0 */

/* ---- The game display list (g_pGDL): everything queued for one frame. ---- */

/* An entry of the depth-sorted alpha pass: a draw callback and its argument. */
typedef struct GdlAlphaDraw {
    void (*draw)(u16);          /* 0x00 */
    u16 arg;                    /* 0x04 */
    u16 next;                   /* 0x06: next entry in the same depth bucket (0 = end) */
} GdlAlphaDraw;

/* A queued screen sprite or corona (Gfx_Add2DSprite, Gfx_AddCorona). */
typedef struct GdlScreenSprite {
    f32 x;                      /* 0x00 */
    f32 y;                      /* 0x04 */
    f32 z;                      /* 0x08 */
    f32 size;                   /* 0x0C */
    u8 pad10[0x0C];
    f32 rotation;               /* 0x1C */
    u8 pad20[4];
    GXColor color;              /* 0x24 */
    u16 texture;                /* 0x28 */
    u8 blendMode;               /* 0x2A */
    u8 window;                  /* 0x2B */
    u8 pad2C[4];
} GdlScreenSprite;              /* 0x30 */

/* A billboard sprite entry, as Gfx_AddBillBoardSprite hands them out. */
typedef struct BillboardSprite {
    f32 pos[3];                 /* 0x00 */
    f32 size;                   /* 0x0C */
    u8 pad_10[0x1C - 0x10];
    f32 rotation;               /* 0x1C: degrees, 0 = unrotated */
    u32 next;                   /* 0x20: next billboard with the same texture */
    s32 rgba;                   /* 0x24 */
    u8 pad_28[0x2A - 0x28];
    u8 blendMode;               /* 0x2A */
    u8 pad_2B[5];
} BillboardSprite;              /* 0x30 */

/* One vertex of an alpha triangle. */
typedef struct GdlAlphaVertex {
    f32 pos[4];                 /* 0x00: w = 1 (view-space z sorts the triangle) */
    f32 u, v;                   /* 0x10 */
    GXColor color;              /* 0x18 */
    u8 pad1C[4];
} GdlAlphaVertex;               /* 0x20 */

typedef struct GdlAlphaTri {
    GdlAlphaVertex v[3];        /* 0x00 */
    u16 texture;                /* 0x60 */
    s16 blendMode;              /* 0x62 */
} GdlAlphaTri;                  /* 0x64 */

/* An alpha-blended geometry group, drawn in the depth-sorted pass. */
typedef struct GdlAlphaGroup {
    f32 modelViewMtx[4][4];     /* 0x00 */
    GeomLOD *lod;               /* 0x40 */
    s32 groupIndex;             /* 0x44 */
    u8 pad48[4];
    GXColor constColor;         /* 0x4C */
    u8 useConstColor;           /* 0x50 */
    u8 window;                  /* 0x51 */
    u16 next;                   /* 0x52: next group with the same texture */
} GdlAlphaGroup;                /* 0x54 */

/* A screen-space quad, as Gfx_Add2DRectangle hands them out. */
typedef struct Gfx2DVertex {
    f32 x, y, z;                /* 0x00 */
    f32 pad0C;
    f32 u, v;                   /* 0x10 */
    RenderColor color;          /* 0x18 RGBA */
    f32 pad1C;
} Gfx2DVertex;                  /* 0x20 */

typedef struct Gfx2DQuad {
    Gfx2DVertex vtx[4];         /* 0x00 */
    u16 texture;                /* 0x80 */
    u8 mode;                    /* 0x82: blend mode, 0 = opaque */
    u8 window;                  /* 0x83: render window (windowed rectangles only) */
} Gfx2DQuad;                    /* 0x84 */

typedef struct GdlWireLine {
    RenderVec4Words a;          /* 0x00 */
    RenderVec4Words b;          /* 0x10 */
    GXColor color;              /* 0x20 */
    u8 pad24[0xC];
} GdlWireLine;                  /* 0x30 */

typedef struct GdlLine2D {
    f32 x0, y0;                 /* 0x00 */
    u8 pad08[8];
    f32 x1, y1;                 /* 0x10 */
    u8 pad18[8];
    u8 r, g, b;                 /* 0x20 */
    u8 pad23[0xD];
} GdlLine2D;                    /* 0x30 */

/* A line with two end colours and a blend mode (the 2D and 3D effect line lists). */
typedef struct GdlFXLine {
    RenderVec4Words v0;         /* 0x00 */
    RenderVec4Words v1;         /* 0x10 */
    GXColor c0;                 /* 0x20 */
    GXColor c1;                 /* 0x24 */
    u8 blendMode;               /* 0x28 */
    u8 pad29[7];
} GdlFXLine;                    /* 0x30 */

typedef struct GdlDebugSphere {
    f32 x, y, z;                /* 0x00 */
    u8 pad0C[8];
    f32 radius;                 /* 0x14 */
    u8 pad18[8];
} GdlDebugSphere;               /* 0x20 */

typedef struct GdlDebugBox {
    u8 pad00[0x10];
    RenderVec4 min;             /* 0x10 */
    RenderVec4 max;             /* 0x20 */
    u8 pad30[0x10];
    GXColor color;              /* 0x40 */
    u8 pad44[0xC];
} GdlDebugBox;                  /* 0x50 */

/* Triangle group types (GdlTriGroup.type). */
#define GDL_TRI_FLAT   0        /* GfxFlatTri, flatTris list */
#define GDL_TRI_SHADED 1        /* GfxShadedTri, shadedTris list */
#define GDL_TRI_QUAD   4        /* GfxFlatTri used as a quad, quads list */
#define GDL_TRI_GROUP_OPEN 0xFFFE /* GdlTriGroup.limit of a group still being filled */

/* A run of immediate-mode triangles sharing a texture and blend mode. */
typedef struct GdlTriGroup {
    u8 type;                    /* 0x00: GDL_TRI_* */
    u8 reserved;                /* 0x01 */
    s8 flags;                   /* 0x02 */
    u8 pad03;
    u16 texture;                /* 0x04 */
    u16 blendMode;              /* 0x06 */
    u32 start;                  /* 0x08: first entry in its vertex list */
    u32 count;                  /* 0x0C */
    u32 limit;                  /* 0x10 */
    u32 pad14;
    f32 scrollU;                /* 0x18 */
    f32 scrollV;                /* 0x1C */
} GdlTriGroup;                  /* 0x20 */

/* A snapshot of the render state's lights, shared by the geometry queued after it. */
typedef struct GdlLightSet {
    f32 pointLights[RENDER_MAX_POINT_LIGHTS][4]; /* 0x00: x, y, z, range */
    RenderVec4Words dirLightDir;                 /* 0x30 */
    u32 numPointLights;                          /* 0x40 */
    RenderColor pointColors[RENDER_MAX_POINT_LIGHTS]; /* 0x44: alpha unused */
    RenderColor dirLightColor;                   /* 0x50 */
    RenderColor ambientColor;                            /* 0x54 */
    u8 pad58[8];
} GdlLightSet;                  /* 0x60 */

/* A queued geometry (Gfx_DrawGeometry): culled and split into groups by DisplayList_RenderGXList. */
typedef struct GdlGeom {
    LodGeometry *geom;          /* 0x00 */
    GXColor constColor;         /* 0x04 */
    u32 matrixIndex;            /* 0x08: world matrix state */
    s32 lightSet;               /* 0x0C */
    u8 useConstColor;           /* 0x10 */
    u8 lod;                     /* 0x11 */
    u8 envmap;                  /* 0x12 */
    u8 pad13;
} GdlGeom;                      /* 0x14 */

/* A queued geometry LOD, drawn without culling. */
typedef struct GdlLodGeom {
    GeomLOD *lod;               /* 0x00 */
    u32 matrixIndex;            /* 0x04 */
} GdlLodGeom;

typedef struct GdlPointSprite {
    f32 x, y, z;                /* 0x00 */
    f32 size;                   /* 0x0C */
    u32 color;                  /* 0x10 */
    u16 texture;                /* 0x14 */
    u8 blendMode;               /* 0x16 */
    u8 pad17;
} GdlPointSprite;               /* 0x18 */

/* An environment map: entry 0 is the default one (RenderState.defaultEnvmap). */
typedef struct GdlEnvmap {
    f32 scaleU;                 /* 0x00 */
    f32 scaleV;                 /* 0x04 */
    u16 texture;                /* 0x08 */
    u16 texture2;               /* 0x0A */
} GdlEnvmap;                    /* 0x0C */

/* A flat-coloured triangle or quad. For a triangle, corner 3 holds the second and third
   texture coordinates; for a quad, it is the fourth corner. */
typedef struct GfxFlatTri {
    u32 color[4];               /* 0x00 */
    f32 p0[3];                  /* 0x10 */
    f32 u0;                     /* 0x1C */
    f32 p1[3];                  /* 0x20 */
    f32 v0;                     /* 0x2C */
    f32 p2[3];                  /* 0x30 */
    f32 pad3C;
    f32 corner3[4];             /* 0x40 */
} GfxFlatTri;                   /* 0x50 */

/* A Gouraud-shaded triangle as Gfx_Begin_GroupTriShaded hands them out. The first
   vertex's texture coordinate sits in the spare w slots of the first two positions. */
typedef struct GfxShadedTri {
    u32 color[3][4]; /* 0x00 per vertex: r, g, b, a */
    f32 pos0[3];     /* 0x30 */
    f32 s0;          /* 0x3C */
    f32 pos1[3];     /* 0x40 */
    f32 t0;          /* 0x4C */
    f32 pos2[3];     /* 0x50 */
    f32 pad5C;
    f32 st1[2];      /* 0x60 */
    f32 st2[2];      /* 0x68 */
} GfxShadedTri;      /* 0x70 */

#define GDL_MAX_ALPHA_DRAWS    5000
#define GDL_MAX_SCREEN_SPRITES 2000
#define GDL_MAX_BILLBOARDS     2000  /* the ring wraps at GDL_MAX_BILLBOARDS - 1 */
#define GDL_MAX_ALPHA_TRIS     2000
#define GDL_MAX_ALPHA_GROUPS   0x400
#define GDL_MAX_RECTS          0x400
#define GDL_MAX_RECT_WINDOWS   0x20
#define GDL_MAX_WIRE_LINES     1000
#define GDL_MAX_LINES_2D       1000
#define GDL_MAX_FX_LINES_2D    200
#define GDL_MAX_DEBUG_SPHERES  200
#define GDL_MAX_DEBUG_BOXES    100
#define GDL_MAX_FX_LINES_3D    0x100
#define GDL_MAX_TRI_GROUPS     500
#define GDL_MAX_LIGHT_SETS     0x80
#define GDL_MAX_MATRICES       0x578
#define GDL_MAX_GEOMS          0x800
#define GDL_MAX_POINT_SPRITES  1000
#define GDL_MAX_ENVMAPS        0x20
#define GDL_MAX_FLAT_TRIS      4000
#define GDL_MAX_QUADS          2000
#define GDL_MAX_SHADED_TRIS    2000
#define GDL_ALPHA_BUCKETS      0x100
#define GDL_TEXTURE_CHAINS     0x1FF

/* World matrix state indices with a special meaning. */
#define WORLD_MATRIX_IDENTITY 0xFFFE
#define WORLD_MATRIX_CAMERA   0xFFFF   /* RenderWindow.cameraMtx */

typedef struct GameDisplayList {
    u32 numAlphaDraws;          /* 0x00: entry 0 is unused (0 ends a bucket chain) */
    u32 numScreenSprites;       /* 0x04 */
    u32 numBillboards;          /* 0x08 */
    u32 numAlphaGroups;         /* 0x0C */
    u32 unk10;
    u32 numAlphaTris;           /* 0x14 */
    u32 numRects;               /* 0x18 */
    u32 unk1C;
    u32 numRectWindows;         /* 0x20 */
    s32 numWireLines;           /* 0x24 */
    u32 numLines2D;             /* 0x28 */
    u32 numDebugSpheres;        /* 0x2C */
    u32 numDebugBoxes;          /* 0x30 */
    u32 numFXLines3D;           /* 0x34 */
    u32 numFlatTris;            /* 0x38 */
    u32 numShadedTris;          /* 0x3C */
    u32 numQuads;               /* 0x40 */
    u32 numTriGroups;           /* 0x44 */
    u32 unk48;
    u32 numLightSets;           /* 0x4C */
    u32 numCachedMatrices;      /* 0x50 */
    u32 numGeoms;               /* 0x54 */
    u32 numLodGeoms;            /* 0x58 */
    u8 pad5C[0x68 - 0x5C];
    u32 numPointSprites;        /* 0x68 */
    u32 numEnvmaps;             /* 0x6C */
    u32 numFXLines2D;           /* 0x70 */
    u32 numWorldMatrices;       /* 0x74 */
    u8 pad78[8];
    u16 alphaBuckets[GDL_ALPHA_BUCKETS];                /* 0x80: first alpha draw per depth bucket */
    GdlAlphaDraw alphaDraws[GDL_MAX_ALPHA_DRAWS];       /* 0x280 */
    GdlScreenSprite screenSprites[GDL_MAX_SCREEN_SPRITES]; /* 0x9EC0 */
    BillboardSprite billboards[GDL_MAX_BILLBOARDS];     /* 0x215C0 */
    GdlAlphaTri alphaTris[GDL_MAX_ALPHA_TRIS];          /* 0x38CC0 */
    GdlAlphaGroup alphaGroups[GDL_MAX_ALPHA_GROUPS];    /* 0x69A00 */
    Gfx2DQuad rects[GDL_MAX_RECTS];                     /* 0x7EA00 */
    Gfx2DQuad rectWindows[GDL_MAX_RECT_WINDOWS];        /* 0x9FA00 */
    u8 padA0A80[0xA2B80 - 0xA0A80];
    GdlWireLine wireLines[GDL_MAX_WIRE_LINES];          /* 0xA2B80 */
    GdlLine2D lines2D[GDL_MAX_LINES_2D];                /* 0xAE700 */
    GdlFXLine fxLines2D[GDL_MAX_FX_LINES_2D];           /* 0xBA280 */
    GdlDebugSphere debugSpheres[GDL_MAX_DEBUG_SPHERES]; /* 0xBC800 */
    GdlDebugBox debugBoxes[GDL_MAX_DEBUG_BOXES];        /* 0xBE100 */
    GdlFXLine fxLines3D[GDL_MAX_FX_LINES_3D];           /* 0xC0040 */
    GdlTriGroup triGroupBuf[GDL_MAX_TRI_GROUPS];        /* 0xC3040 */
    GdlLightSet lightSets[GDL_MAX_LIGHT_SETS];          /* 0xC6EC0 */
    f32 cachedMatrices[GDL_MAX_MATRICES][4][4];         /* 0xC9EC0 */
    GdlGeom geoms[GDL_MAX_GEOMS];                       /* 0xDFCC0 */
    GdlLodGeom lodGeoms[GDL_MAX_GEOMS];                 /* 0xE9CC0 */
    GdlPointSprite pointSprites[GDL_MAX_POINT_SPRITES]; /* 0xEDCC0 */
    GdlEnvmap envmaps[GDL_MAX_ENVMAPS];                 /* 0xF3A80 */
    f32 *worldMatrices[GDL_MAX_MATRICES];               /* 0xF3C00 */
    /* The vertex lists are double-buffered: one half is filled while the other is drawn. */
    GfxFlatTri flatTriBuf[2][GDL_MAX_FLAT_TRIS];        /* 0xF51E0 */
    GfxFlatTri quadBuf[2][GDL_MAX_QUADS];               /* 0x1915E0 */
    GfxShadedTri shadedTriBuf[2][GDL_MAX_SHADED_TRIS];  /* 0x1DF7E0 */
    GfxFlatTri *flatTris;                               /* 0x24CDE0 */
    GdlTriGroup *triGroups;                             /* 0x24CDE4 */
    GfxFlatTri *quads;                                  /* 0x24CDE8 */
    GfxShadedTri *shadedTris;                           /* 0x24CDEC */
    GdlPointSprite *pointSpriteList;                    /* 0x24CDF0 */
    u16 billboardChains[GDL_TEXTURE_CHAINS];            /* 0x24CDF4: first billboard per texture */
    u8 unk24D1F2;                                       /* 0x24D1F2 */
    u8 pad24D1F3[0xD];
} GameDisplayList;              /* 0x24D200 */

/* ---- The geometry display list (g_pDL): geometry groups sorted by material. ---- */

/* A queued geometry group. */
typedef struct DLEntry {
    GeomLOD *lod;               /* 0x00 */
    s32 lightSet;               /* 0x04 */
    u16 matrixIndex;            /* 0x08 */
    u16 next;                   /* 0x0A: next entry with the same texture */
    u8 groupIndex;              /* 0x0C */
    u8 lodLevel;                /* 0x0D */
    u8 blendMode;               /* 0x0E: the group's blend mode */
    u8 window;                  /* 0x0F */
} DLEntry;                      /* 0x10 */

/* A queued skinned geometry LOD. */
typedef struct DLSkinEntry {
    GeomLOD *lod;               /* 0x00 */
    s32 lightSet;               /* 0x04 */
    u8 *boneMatrices;           /* 0x08 */
    u32 numMatrices;            /* 0x0C */
    u16 worldMatrix;            /* 0x10 */
    u8 groupIndex;              /* 0x12 */
    u8 window;                  /* 0x13 */
} DLSkinEntry;                  /* 0x14 */

#define DL_MAX_OPAQUE    2500
#define DL_MAX_SORTED    600
#define DL_MAX_OVERLAY   0x100
#define DL_MAX_DECAL     0x100
#define DL_MAX_FLAGGED   0x200
#define DL_MAX_SPECIAL   0x80
#define DL_MAX_SKIN      0x100

typedef struct DisplayList {
    u16 numOpaque;              /* 0x00 */
    u16 numSorted;              /* 0x02 */
    u16 numOverlay;             /* 0x04 */
    u16 numDecal;               /* 0x06 */
    u8 pad08[8];
    u16 numSkin;                /* 0x10 */
    u16 unk12;
    u16 numFlagged;             /* 0x14 */
    u16 numSpecial;             /* 0x16 */
    u8 pad18[8];
    DLEntry opaque[DL_MAX_OPAQUE];          /* 0x20 */
    DLEntry sorted[DL_MAX_SORTED];          /* 0x9C60: chained per texture through sortedChains */
    DLEntry overlay[DL_MAX_OVERLAY];        /* 0xC1E0 */
    DLEntry decal[DL_MAX_DECAL];            /* 0xD1E0 */
    DLEntry flagged[DL_MAX_FLAGGED];        /* 0xE1E0 */
    DLEntry special[DL_MAX_SPECIAL];        /* 0x101E0 */
    DLSkinEntry skin[DL_MAX_SKIN];          /* 0x109E0 */
    u16 opaqueChains[GDL_TEXTURE_CHAINS];   /* 0x11DE0 */
    u16 sortedChains[GDL_TEXTURE_CHAINS];   /* 0x121DE */
} DisplayList;                  /* 0x125DC */

/* ---- Fonts (g_fontManager) ---- */

/* One character of a font: its texture rectangle and width in texels. */
typedef struct FontGlyph {
    f32 u0;                     /* 0x00 */
    f32 v0;                     /* 0x04 */
    f32 u1;                     /* 0x08 */
    f32 v1;                     /* 0x0C */
    u8 width;                   /* 0x10 */
    u8 spacing;                 /* 0x11 */
    u8 pad12[2];
} FontGlyph;                    /* 0x14 */
typedef struct Font {
    f32 height;
    f32 width;
    char *charset;
    u16 texture;
    u8 type;
    u8 numChars;
    s8 active;
    u8 pad11;
    u16 refs;
    FontGlyph glyphs[0x80];     /* 0x14: indexed by character */
} Font;                         /* 0xA14 */
typedef struct FontManager {
    s32 numFonts;
    Font fonts[16];             /* 0x04 */
} FontManager;                  /* 0xA148 */

extern RenderState g_state;
extern RenderWindow g_window[RENDER_WINDOW_COUNT];
extern s32 g_currentWindow;
/* Byte offset of a member, for code that addresses the display lists from a moving or byte base. */
#define GDL_OFFSET(member) ((u32)&((GameDisplayList *)0)->member)
#define DL_OFFSET(member) ((u32)&((DisplayList *)0)->member)

#ifndef RENDER_GDL_BYTE_POINTER /* see Render_Geometry_.c */
extern GameDisplayList *g_pGDL;
#endif
extern DisplayList *g_pDL;

RenderWindow *GetRenderWindow(void);

#endif
