#ifndef DOLPHIN_GX_H
#define DOLPHIN_GX_H

/* The parts of the Dolphin SDK's <dolphin/gx.h> this project uses so far. */

#include <dolphin/types.h>

typedef struct GXColor {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} GXColor;

typedef struct GXRenderModeObj {
    u32 viTVmode;           /* 0x00 */
    u16 fbWidth;            /* 0x04 */
    u16 efbHeight;          /* 0x06 */
    u16 xfbHeight;          /* 0x08 */
    u16 viXOrigin;          /* 0x0A */
    u16 viYOrigin;          /* 0x0C */
    u16 viWidth;            /* 0x0E */
    u16 viHeight;           /* 0x10 */
    u32 xFBmode;            /* 0x14 */
    u8 field_rendering;     /* 0x18 */
    u8 aa;                  /* 0x19 */
    u8 sample_pattern[12][2]; /* 0x1A */
    u8 vfilter[7];          /* 0x32 */
} GXRenderModeObj;

extern GXRenderModeObj GXNtsc480IntDf;
extern GXRenderModeObj GXPal528IntDf;
extern GXRenderModeObj GXMpal480IntDf;

void GXAdjustForOverscan(GXRenderModeObj *rmin, GXRenderModeObj *rmout, u16 hor, u16 ver);

#endif
