/* Dolphin SDK CARD library: the FAT (block allocation table). */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

static void EraseCallback(s32, s32);
static void WriteCallback(s32, s32);
void __CARDCheckSum(void *ptr, u32 length, void *checksum, void *checksumInv);
void DCStoreRange(void *, u32);
s32 __CARDEraseSector(s32, s32, void (*)(s32, s32));
s32 __CARDGetFatBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);

/* Returns the card's current FAT block pointer. */
s32 __CARDGetFatBlock(void *card) {
    return (s32)((CARDControl *)card)->currentFat;
}

/* Write completion for a memory card block: if the result is good, swaps the 8 KB write buffer, then releases the block
   unless a transfer is pending and calls the caller's callback. */
static void WriteCallback(s32 chan, s32 result) {
    CARDControl *block = &__CARDBlock[chan];
    void (*cb)(s32, s32);

    if (result >= 0) {
        u8 *workArea = block->workArea;
        u16 *bufferA = (u16 *)(workArea + 0x6000);
        u16 *bufferB = (u16 *)(workArea + 0x8000);
        if (block->currentFat == bufferA) {
            block->currentFat = bufferB;
            memcpy(bufferB, bufferA, 0x2000);
        } else {
            block->currentFat = bufferA;
            memcpy(bufferA, bufferB, 0x2000);
        }
    }
    if (block->apiCallback == NULL) {
        __CARDPutControlBlock(block, result);
    }
    cb = block->eraseCallback;
    if (cb != NULL) {
        block->eraseCallback = NULL;
        cb(chan, result);
    }
}
static void EraseCallback(s32 chan, s32 result) {
    CARDControl *block = &__CARDBlock[chan];
    if (result >= 0)
        result = __CARDWrite(chan, block->sectorSize * (((s32)block->buffer - block->mountStep) >> 13), 0x2000, block->buffer, WriteCallback);
    if (result < 0) {
        if (block->diskID == 0)
            __CARDPutControlBlock(block, result);
        if (block->apiCallback != 0) {
            void (*callback)(s32, s32) = block->apiCallback;
            block->apiCallback = 0;
            callback(chan, result);
        }
    }
}

s32 __CARDUpdateFatBlock(s32, void *, s32);
s32 __CARDFreeBlock(s32 chan, u16 blockNo, void (*callback)(s32, s32)) {
    CARDControl *card = &__CARDBlock[chan];
    u16 *fat;
    u16 next;
    if (!card->attached) return -3;
    fat = card->currentFat;
    while (blockNo != 0xFFFF) {
        if (blockNo < CARD_NUM_SYSTEM_BLOCK || blockNo >= card->cBlock) return -6;
        next = fat[blockNo];
        fat[blockNo] = 0;
        fat[CARD_FAT_FREEBLOCKS] += 1;
        blockNo = next;
    }
    return __CARDUpdateFatBlock(chan, fat, (s32)callback);
}

s32 __CARDUpdateFatBlock(s32 chan, void *block, s32 callback) {
    CARDControl *card;
    u32 offset;
    s32 sector;
    card = &__CARDBlock[chan];
    ((u16 *)block)[2] = ((u16 *)block)[2] + 1; /* check code */
    __CARDCheckSum((u16 *)block + 2, 0x1FFC, block, (u16 *)block + 1);
    DCStoreRange(block, 0x2000);
    card->eraseCallback = (void (*)(s32, s32))callback;
    offset = (u32)((u8 *)block - (u8 *)card->workArea) >> 13;
    sector = card->sectorSize * offset;
    return __CARDEraseSector(chan, sector, EraseCallback);
}
