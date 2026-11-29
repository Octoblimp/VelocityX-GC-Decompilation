#ifndef GBAPRIV_H
#define GBAPRIV_H

/* Internals of the SDK's GBA library. The SDK ships this library only as a binary,
   so these layouts are rebuilt from how the code uses them. */

#include <dolphin/gba.h>
#include <dolphin/dsp.h>

typedef void (*GBATransferCallback)(s32 chan);

typedef struct GBABootInfo {
    s32 paletteColor;     /* 0x00 */
    s32 paletteSpeed;     /* 0x04 */
    u8 *programp;         /* 0x08 */
    s32 length;           /* 0x0C */
    u8 *status;           /* 0x10 */
    GBACallback callback; /* 0x14 */
    u8 readbuf[4];        /* 0x18 */
    u8 writebuf[4];       /* 0x1C */
    int i;                /* 0x20 */
    OSTick start;         /* 0x24 */
    OSTime begin;         /* 0x28 */
    int firstXfer;        /* 0x30 */
    int curOffset;        /* 0x34 */
    u32 crc;              /* 0x38 */
    u32 dummyWord[7];     /* 0x3C */
    u32 keyA;             /* 0x58 */
    s32 keyB;             /* 0x5C */
    u32 initialCode;      /* 0x60 */
    int realLength;       /* 0x64 */
} GBABootInfo;

/* Parameters handed to the key-exchange DSP task (0x40 bytes per channel, SecParams in GBA.c). */
typedef struct GBASecParam {
    u8 readbuf[4];    /* 0x00: the 4 bytes the GBA sent */
    s32 paletteColor; /* 0x04 */
    s32 paletteSpeed; /* 0x08 */
    s32 length;       /* 0x0C */
    u32 *out;         /* 0x10: where the DSP writes its result (&keyA) */
    u8 pad14[0x20 - 0x14];
    u32 keyA;         /* 0x20 */
    s32 keyB;         /* 0x24 */
    u8 pad28[0x40 - 0x28];
} GBASecParam;

typedef struct GBAControl {
    u8 output[5];                /* 0x00 */
    u8 input[5];                 /* 0x05 */
    s32 outputBytes;             /* 0x0C */
    s32 inputBytes;              /* 0x10 */
    u8 *status;                  /* 0x14 */
    u8 *ptr;                     /* 0x18 */
    GBACallback callback;        /* 0x1C */
    s32 ret;                     /* 0x20 */
    OSThreadQueue threadQueue;   /* 0x24 */
    OSTime delay;                /* 0x30 */
    GBATransferCallback proc;    /* 0x38 */
    GBABootInfo bootInfo;        /* 0x40 */
    DSPTaskInfo task;            /* 0xA8: key-exchange DSP task */
    GBASecParam *param;          /* 0xF8 */
    u8 padFC[4];
} GBAControl;

/* __GBA in the SDK. */
extern GBAControl __GBA[GBA_MAX_CHAN];
extern BOOL __GBAReset;

/* GBAXfer.c */
void __GBASyncCallback(s32 chan);
s32 __GBASync(s32 chan);
s32 __GBATransfer(s32 chan, s32 outputBytes, s32 inputBytes, GBATransferCallback proc);
OSTime __GBASetDelay(s32 chan, OSTime delay);

/* GBAJoyBoot.c / GBAKey.c: the key exchange */
void __GBAX01(s32 chan, s32 ret);
void __GBAX02(s32 chan, u8 *readbuf);

#endif
