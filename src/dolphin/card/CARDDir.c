/* Dolphin SDK CARD library: the directory block. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

static void EraseCallback(s32, s32);
void __CARDCheckSum(void *ptr, u32 length, void *checksum, void *checksumInv);
void DCStoreRange(void *, u32);
s32 __CARDEraseSector(s32, s32, void (*)(s32, s32));
static void WriteCallback(s32, s32);
s32 __CARDGetDirBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);

/* Returns the address of the current directory block of a memory card channel. */
s32 __CARDGetDirBlock(void *card) {
    return (s32)((CARDControl *)card)->currentDir;
}

static void WriteCallback(s32 channel, s32 result) {
    CARDControl *card;
    void (*writeCallback)(s32, s32);
    u8 *workArea;
    CARDDir *nextBuffer;

    /* Copy the completed memory card buffer and notify the write callback. */
    card = &__CARDBlock[channel];
    if (result >= 0) {
        workArea = card->workArea;
        nextBuffer = (CARDDir *)(workArea + 0x4000);
        if (card->currentDir == (CARDDir *)(workArea + 0x2000)) {
            card->currentDir = nextBuffer;
            memcpy(nextBuffer, workArea + 0x2000, 0x2000);
        } else {
            card->currentDir = (CARDDir *)(workArea + 0x2000);
            memcpy(workArea + 0x2000, nextBuffer, 0x2000);
        }
    }
    if (card->apiCallback == NULL) {
        __CARDPutControlBlock(card, result);
    }
    writeCallback = card->eraseCallback;
    if (writeCallback != NULL) {
        card->eraseCallback = NULL;
        writeCallback(channel, result);
    }
}
static void EraseCallback(s32 chan, s32 result) {
    CARDControl *card = &__CARDBlock[chan];
    if (result < 0) {
        goto done;
    }
    result = __CARDWrite(chan, card->sectorSize * (((u8 *)card->currentDir - card->workArea) >> 13), 0x2000, card->currentDir, WriteCallback);
done:
    if (result < 0) {
        if (card->apiCallback == 0) {
            __CARDPutControlBlock(card, result);
        }
        if (card->eraseCallback != 0) {
            void (*callback)(s32, s32) = card->eraseCallback;
            card->eraseCallback = 0;
            callback(chan, result);
        }
    }
}

s32 __CARDUpdateDir(s32 chan, s32 callback) {
    CARDDir *dir;
    CARDControl *card;
    CARDDirCheck *check;
    s32 sector;
    card = &__CARDBlock[chan];
    if (!card->attached) return -3;
    dir = card->currentDir;
    check = (CARDDirCheck *)&dir[CARD_MAX_FILE];
    /* addressed from dir rather than check: going through check reorders the loads */
    ((CARDDirCheck *)&dir[CARD_MAX_FILE])->checkCode += 1;
    __CARDCheckSum(dir, 0x1FFC, &check->checkSum, &check->checkSumInv);
    DCStoreRange(dir, 0x2000);
    card->eraseCallback = (CARDCallback)callback;
    sector = card->sectorSize * ((u32)((u8 *)dir - card->workArea) >> 13);
    return __CARDEraseSector(chan, sector, EraseCallback);
}
