/* Dolphin SDK CARD library: segmented reads and page writes. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

static void BlockWriteCallback(s32, s32);
s32 __CARDWritePage();
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
s32 __CARDReadSegment(s32 chan, void *callback);

static void BlockReadCallback(s32 channel, s32 result) {
    CARDControl *card;
    void (*callback)(s32, s32);

    /* Advance each completed 512-byte read and finish the request when done. */
    card = &__CARDBlock[channel];
    if (result >= 0) {
        card->xferred += 0x200;
        card->addr += 0x200;
        card->buffer = (u8 *)card->buffer + 0x200;
        if (--card->repeat > 0) {
            result = __CARDReadSegment(channel, BlockReadCallback);
            if (result >= 0) return;
        }
    }
    if (card->apiCallback == NULL) __CARDPutControlBlock(card, result);
    callback = card->xferCallback;
    if (callback != NULL) {
        card->xferCallback = NULL;
        callback(channel, result);
    }
}
/* Starts a segmented memory card read of `length` bytes (in 512-byte segments); returns -3 (no card) if the channel isn't attached. */
s32 __CARDRead(s32 chan, u32 addr, u32 length, void *dst, CARDCallback callback) {
    CARDControl *card = &__CARDBlock[chan];
    if (card->attached == 0)
        return -3;
    card->xferCallback = callback;
    card->repeat = length >> 9;
    card->addr = addr;
    card->buffer = dst;
    return __CARDReadSegment(chan, BlockReadCallback);
}

static void BlockWriteCallback(s32 channel, s32 result) {
    extern s32 __CARDWritePage(s32, void (*)(s32, s32));
    CARDControl *card;
    void (*callback)(s32, s32);

    /* Advances a memory-card page write and dispatches completion after the final page. */
    card = &__CARDBlock[channel];
    if (result >= 0) {
        card->xferred += 0x80;
        card->addr += 0x80;
        card->buffer = (u8 *)card->buffer + 0x80;
        if (--card->repeat > 0) {
            result = __CARDWritePage(channel, BlockWriteCallback);
            if (result >= 0) {
                return;
            }
        }
    }
    if (card->apiCallback == 0) {
        __CARDPutControlBlock(card, result);
    }
    callback = card->xferCallback;
    if (callback != NULL) {
        card->xferCallback = NULL;
        callback(channel, result);
    }
}

/* Starts a memory card write of `length` bytes in 128-byte pages; returns -3 (no card) if the channel isn't attached. */
s32 __CARDWrite(s32 chan, u32 addr, s32 length, void *dst, CARDCallback callback) {
    extern s32 __CARDWritePage();
    CARDControl *card = &__CARDBlock[chan];
    if (card->attached == 0) return -3;
    card->xferCallback = callback;
    card->repeat = (u32)length >> 7;
    card->addr = addr;
    card->buffer = dst;
    return __CARDWritePage(chan, BlockWriteCallback);
}
