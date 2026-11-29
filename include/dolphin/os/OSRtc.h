#ifndef DOLPHIN_OS_OSRTC_H
#define DOLPHIN_OS_OSRTC_H

/* The battery-backed SRAM (the SDK's OSRtc.h). The OS keeps a 64-byte copy of it in memory:
   OSSram followed by OSSramEx. */

#include <dolphin/os.h>

typedef struct OSSram {
    u16 checkSum;       /* 0x00 */
    u16 checkSumInv;    /* 0x02 */
    u32 ead0;           /* 0x04 */
    u32 ead1;           /* 0x08 */
    u32 counterBias;    /* 0x0C */
    s8 displayOffsetH;  /* 0x10 */
    u8 ntd;             /* 0x11 */
    u8 language;        /* 0x12 */
    u8 flags;           /* 0x13: OS_SRAM_FLAG_* */
} OSSram;

typedef struct OSSramEx {
    u8 flashID[2][12];      /* 0x00 */
    u32 wirelessKeyboardID; /* 0x18 */
    u16 wirelessPadID[4];   /* 0x1C */
    u8 dvdErrorCode;        /* 0x24 */
    u8 _padding0;           /* 0x25 */
    u8 flashIDCheckSum[2];  /* 0x26 */
    u16 gbs;                /* 0x28 */
    u8 _padding1[2];        /* 0x2A */
} OSSramEx;

#define OS_SRAM_FLAG_VIDEO_MODE 0x03 /* VI_NTSC, VI_PAL or VI_MPAL */
#define OS_SRAM_FLAG_STEREO     0x04
#define OS_SRAM_FLAG_FORCE_MENU 0x40
#define OS_SRAM_FLAG_PROGRESSIVE 0x80

OSSram *__OSLockSram(void);
OSSramEx *__OSLockSramEx(void);
BOOL __OSUnlockSram(BOOL commit);
BOOL __OSUnlockSramEx(BOOL commit);
BOOL __OSSyncSram(void);
BOOL __OSReadROM(void *buffer, s32 length, s32 offset);

#define OS_SOUND_MODE_MONO   0
#define OS_SOUND_MODE_STEREO 1
u32 OSGetSoundMode(void);
void OSSetSoundMode(u8 mode);

u16 OSGetWirelessID(s32 chan);
int OSSetWirelessID(s32 chan, u16 id); /* the SDK returns void; this build's definition is int */

#endif
