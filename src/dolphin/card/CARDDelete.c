/* Dolphin SDK CARD library: deleting files. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

void *memset(void *, int, unsigned long);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 __CARDGetControlBlock();
s32 __CARDGetDirBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
void __CARDDefaultApiCallback(void);
s32 __CARDFreeBlock(s32 chan, u16 blockNo, void (*callback)(s32, s32));
s32 __CARDUpdateDir(s32 chan, s32 callback);
s32 __CARDGetFileNo(u8 *card, char *fileName, s32 *pfileNo);
s32 __CARDIsOpened(CARDControl *card, s32 fileNo);

/* Completion for CARDDeleteAsync: frees the deleted file's FAT chain, then reports the result to the pending API callback. */
static void DeleteCallback(s32 chan, s32 result) {
    CARDControl *card;
    void (*callback)(s32, s32);

    card = &__CARDBlock[chan];
    callback = card->apiCallback;
    card->apiCallback = NULL;
    if (result >= 0) {
        result = __CARDFreeBlock(chan, card->startBlock, callback);
        if (result >= 0) {
            return;
        }
    }
    __CARDPutControlBlock(card, result);
    if (callback != NULL) {
        callback(chan, result);
    }
}

/* Deletes a memory card file by name: clears its directory entry, then writes the directory back and frees the file's blocks in DeleteCallback. */
s32 CARDDeleteAsync(s32 chan, char *fileName, void *callback) {
    CARDControl *card;
    s32 fileNo;
    s32 result;
    CARDDir *dirEntry;

    result = __CARDGetControlBlock(chan, &card);
    if (result < 0) {
        return result;
    }
    result = __CARDGetFileNo((u8 *)card, fileName, &fileNo);
    if (result < 0) {
        return __CARDPutControlBlock(card, result);
    }
    if (__CARDIsOpened(card, fileNo)) {
        return __CARDPutControlBlock(card, -1);
    }
    dirEntry = (CARDDir *)((u8 *)__CARDGetDirBlock(card) + (fileNo << 6));
    card->startBlock = dirEntry->startBlock;
    memset(dirEntry, 0xFF, 0x40);
    card->apiCallback = callback ? callback : (void *)__CARDDefaultApiCallback;
    result = __CARDUpdateDir(chan, (s32)DeleteCallback);
    if (result < 0) {
        __CARDPutControlBlock(card, result);
    }
    return result;
}

/* Dolphin SDK CARD: deletes the file `fileName` on the memory card in `chan` and blocks until done. */
s32 CARDDelete(s32 chan, char *fileName) {
    s32 result = CARDDeleteAsync(chan, fileName, __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(chan);
}
