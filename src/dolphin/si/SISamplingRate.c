/* Dolphin SDK SI library: controller sampling rate (SI XY poll timing per TV format). */

#include "common.h"

void OSReport(const char *, ...);
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
void SISetSamplingRate(u32);
extern u8 XYNTSC_800D9F40[];
extern u32 SamplingRate_803C75A0;

void SISetSamplingRate(u32 msec)
{
    u8 *base;
    u8 *tbl;
    s32 irq;
    s32 xy;
    s32 tv;
    u32 idx;

    idx = msec;
    if (idx > 0xB) {
        idx = 0xB;
    }
    base = XYNTSC_800D9F40;
    irq = OSDisableInterrupts();
    SamplingRate_803C75A0 = idx;
    tv = VIGetTvFormat();
    switch (tv) {
    case 2:
    case 5:
    case 0:
        tbl = base;
        break;
    case 1:
        tbl = base + 0x30;
        break;
    default:
        OSReport((const char *)(base + 0x60));
        idx = 0;
        tbl = base;
        break;
    }
    if (*(u16 *)0xCC00206C & 1) {
        xy = 2;
    } else {
        xy = 1;
    }
    SISetXY(xy * *(u16 *)(tbl + idx * 4), tbl[idx * 4 + 2]);
    OSRestoreInterrupts(irq);
}

/* Re-applies the current serial interface (controller) sampling rate. */
void SIRefreshSamplingRate(void) {
    SISetSamplingRate(SamplingRate_803C75A0);
}
