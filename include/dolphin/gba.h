#ifndef __GBA_H__
#define __GBA_H__

/* The Dolphin SDK's GBA library interface (gba_20-Nov-2001 <dolphin/gba.h>). */

#include <dolphin/types.h>
#include <dolphin/os.h>

typedef void (*GBACallback)(s32 chan, s32 ret);

#define GBA_CHAN0    0
#define GBA_CHAN1    1
#define GBA_CHAN2    2
#define GBA_CHAN3    3
#define GBA_MAX_CHAN 4

#define GBA_READY                 0
#define GBA_NOT_READY             1
#define GBA_BUSY                  2
#define GBA_JOYBOOT_UNKNOWN_STATE 3
#define GBA_JOYBOOT_ERR_INVALID   4

/* JOY bus status byte (the `status` argument of every call) */
#define GBA_JSTAT_MASK       0x3a
#define GBA_JSTAT_FLAGS_MASK 0x30
#define GBA_JSTAT_PSF1       0x20
#define GBA_JSTAT_PSF0       0x10
#define GBA_JSTAT_SEND       0x08
#define GBA_JSTAT_RECV       0x02

#define GBA_JOYBOOT_PROGRAM_SIZE_MAX 0x40000
#define GBA_JOYBOOT_BOOTPARAM_OFFSET 0xc8

void GBAInit(void);
s32 GBAGetStatus(s32 chan, u8 *status);
s32 GBAGetStatusAsync(s32 chan, u8 *status, GBACallback callback);
s32 GBAReset(s32 chan, u8 *status);
s32 GBAResetAsync(s32 chan, u8 *status, GBACallback callback);
s32 GBAGetProcessStatus(s32 chan, u8 *percentp);
s32 GBARead(s32 chan, u8 *dst, u8 *status);
s32 GBAReadAsync(s32 chan, u8 *dst, u8 *status, GBACallback callback);
s32 GBAWrite(s32 chan, u8 *src, u8 *status);
s32 GBAWriteAsync(s32 chan, u8 *src, u8 *status, GBACallback callback);
s32 GBAJoyBoot(s32 chan, s32 palette_color, s32 palette_speed, u8 *programp, s32 length, u8 *status);
s32 GBAJoyBootAsync(s32 chan, s32 palette_color, s32 palette_speed, u8 *programp, s32 length, u8 *status,
                    GBACallback callback);

#endif
