#ifndef DOLPHIN_GX_GXPRIV_H
#define DOLPHIN_GX_GXPRIV_H

/* GX library internals shared by the dolphin/gx files (the SDK's __gx.h): the GX state block,
   the write-gather FIFO and the internal state-flush helpers. */

#include <dolphin/types.h>

/* The SDK's __GXData: shadow copies of the BP/CP/XF registers plus dirty flags (0x4F8 bytes). */
typedef struct GXData {
    /* 0x000 */ u16 vNumNot;
    /* 0x002 */ u16 bpSentNot;      /* cleared after any BP write */
    /* 0x004 */ u16 vNum;
    /* 0x006 */ u16 vLim;
    /* 0x008 */ u32 cpEnable;
    /* 0x00C */ u32 cpStatus;
    /* 0x010 */ u32 cpClr;
    /* 0x014 */ u32 vcdLo;
    /* 0x018 */ u32 vcdHi;
    /* 0x01C */ u32 vatA[8];
    /* 0x03C */ u32 vatB[8];
    /* 0x05C */ u32 vatC[8];
    /* 0x07C */ u32 lpSize;
    /* 0x080 */ u32 matIdxA;
    /* 0x084 */ u32 matIdxB;
    /* 0x088 */ u32 indexBase[4];
    /* 0x098 */ u32 indexStride[4];
    /* 0x0A8 */ u32 ambColor[2];
    /* 0x0B0 */ u32 matColor[2];
    /* 0x0B8 */ u32 suTs0[8];
    /* 0x0D8 */ u32 suTs1[8];
    /* 0x0F8 */ u32 suScis0;
    /* 0x0FC */ u32 suScis1;
    /* 0x100 */ u32 tref[8];        /* TEV order (BP 0x28-0x2F) */
    /* 0x120 */ u32 iref;
    /* 0x124 */ u32 bpMask;
    /* 0x128 */ u32 IndTexScale0;
    /* 0x12C */ u32 IndTexScale1;
    /* 0x130 */ u32 tevc[16];
    /* 0x170 */ u32 teva[16];
    /* 0x1B0 */ u32 tevKsel[8];
    /* 0x1D0 */ u32 cmode0;         /* blend mode */
    /* 0x1D4 */ u32 cmode1;
    /* 0x1D8 */ u32 zmode;
    /* 0x1DC */ u32 peCtrl;
    /* 0x1E0 */ u32 cpDispSrc;
    /* 0x1E4 */ u32 cpDispSize;
    /* 0x1E8 */ u32 cpDispStride;
    /* 0x1EC */ u32 cpDisp;         /* display copy control */
    /* 0x1F0 */ u32 cpTexSrc;
    /* 0x1F4 */ u32 cpTexSize;
    /* 0x1F8 */ u32 cpTexStride;
    /* 0x1FC */ u32 cpTex;          /* texture copy control */
    /* 0x200 */ u8 cpTexZ;
    /* 0x204 */ u32 genMode;
    /* 0x208 */ u32 TexRegions[8][4];
    /* 0x288 */ u32 TexRegionsCI[4][4];
    /* 0x2C8 */ u32 nextTexRgn;
    /* 0x2CC */ u32 nextTexRgnCI;
    /* 0x2D0 */ u32 TlutRegions[20][4];
    /* 0x410 */ void *texRegionCallback;
    /* 0x414 */ void *tlutRegionCallback;
    /* 0x418 */ u32 nrmType;
    /* 0x41C */ u8 hasNrms;
    /* 0x41D */ u8 hasBiNrms;
    /* 0x420 */ u32 projType;
    /* 0x424 */ f32 projMtx[6];
    /* 0x43C */ f32 vpLeft;
    /* 0x440 */ f32 vpTop;
    /* 0x444 */ f32 vpWd;
    /* 0x448 */ f32 vpHt;
    /* 0x44C */ f32 vpNearz;
    /* 0x450 */ f32 vpFarz;
    /* 0x454 */ u8 fgRange;
    /* 0x458 */ f32 fgSideX;
    /* 0x45C */ u32 tImage0[8];
    /* 0x47C */ u32 tMode0[8];
    /* 0x49C */ u32 texmapId[16];
    /* 0x4DC */ u32 tcsManEnab;
    /* 0x4E0 */ u32 tevTcEnab;
    /* 0x4E4 */ u32 perf0;
    /* 0x4E8 */ u32 perf1;
    /* 0x4EC */ u32 perfSel;
    /* 0x4F0 */ u8 inDispList;
    /* 0x4F1 */ u8 dlSaveContext;
    /* 0x4F2 */ u8 dirtyVAT;
    /* 0x4F4 */ u32 dirtyState;     /* state still to be flushed by __GXSetDirtyState */
} GXData;

extern u8 *gx;
#define __GXData ((GXData *)gx)

/* The CPU write-gather pipe: every GX command and register value is written here. */
volatile union {
    u8 u8;
    u16 u16;
    u32 u32;
    f32 f32;
} GXWGFifo : 0xCC008000;

void __GXSetDirtyState(void);
void __GXSendFlushPrim(void);
void __GXFlushTextureState(void);
void __GXSetSUTexRegs(void);
void __GXUpdateBPMask(void);
void __GXSetGenMode(void);
void __GXSetVCD(void);
void __GXSetVAT(void);
void __GXCalculateVLim(void);

#endif
