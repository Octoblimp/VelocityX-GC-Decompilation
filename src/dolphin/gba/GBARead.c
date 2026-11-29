/* Dolphin SDK GBA library: reading 4 bytes from a GBA (JOY bus command 0x14). */

#include "GBAPriv.h"

#define GBA_CMD_READ 0x14

void *memcpy(void *dst, const void *src, unsigned long n);

static void ReadProc(s32 chan) {
    GBAControl *gba = &__GBA[chan];

    if (gba->ret != GBA_READY) {
        return;
    }
    memcpy(gba->ptr, gba->input, 4);
    *gba->status = gba->input[4] & GBA_JSTAT_MASK;
}

s32 GBAReadAsync(s32 chan, u8 *dst, u8 *status, GBACallback callback) {
    GBAControl *gba = &__GBA[chan];

    if (gba->callback != NULL) {
        return GBA_BUSY;
    }
    gba->output[0] = GBA_CMD_READ;
    gba->ptr = dst;
    gba->status = status;
    gba->callback = callback;
    return __GBATransfer(chan, 1, 5, ReadProc);
}

s32 GBARead(s32 chan, u8 *dst, u8 *status) {
    /* unused, but they size the stack frame */
    GBAControl *gba = &__GBA[chan];
    s32 pad;
    s32 ret;

    ret = GBAReadAsync(chan, dst, status, (GBACallback)__GBASyncCallback);
    if (ret != GBA_READY) {
        return ret;
    }
    return __GBASync(chan);
}
