#ifndef DOLPHIN_VI_H
#define DOLPHIN_VI_H

/* The parts of the Dolphin SDK's <dolphin/vi.h> this project uses so far. */

#include <dolphin/gx.h>

#define VI_NTSC 0
#define VI_PAL  1
#define VI_MPAL 2

#define VI_DISPLAY_PIX_SZ 2
#define VIPadFrameBufferWidth(width) ((u16)(((u16)(width) + 15) & ~15))

void VIInit(void);
void VIConfigure(const GXRenderModeObj *rm);
void VIFlush(void);
void VIWaitForRetrace(void);
void VISetNextFrameBuffer(void *fb);
void VISetBlack(BOOL black);
u32 VIGetTvFormat(void);

#endif
