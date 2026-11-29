/* Dolphin SDK GBA library: writing 4 bytes to a GBA (JOY bus command 0x15). */

#include "GBAPriv.h"

#define GBA_CMD_WRITE 0x15

void *memcpy(void *dst, const void *src, unsigned long n);

static void WriteProc(s32 chan) {
    GBAControl *gba = &__GBA[chan];

    if (gba->ret != GBA_READY) {
        return;
    }
    *gba->status = gba->input[0] & GBA_JSTAT_MASK;
}

s32 GBAWriteAsync(s32 chan, u8 *src, u8 *status, GBACallback callback) {
    GBAControl *gba = &__GBA[chan];

    if (gba->callback != NULL) {
        return GBA_BUSY;
    }
    gba->output[0] = GBA_CMD_WRITE;
    memcpy(&gba->output[1], src, 4);
    gba->ptr = src;
    gba->status = status;
    gba->callback = callback;
    return __GBATransfer(chan, 5, 1, WriteProc);
}

s32 GBAWrite(s32 chan, u8 *src, u8 *status) {
    /* unused, but they size the stack frame */
    GBAControl *gba = &__GBA[chan];
    s32 pad;
    s32 ret;

    ret = GBAWriteAsync(chan, src, status, (GBACallback)__GBASyncCallback);
    if (ret != GBA_READY) {
        return ret;
    }
    return __GBASync(chan);
}
