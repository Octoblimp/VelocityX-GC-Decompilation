/* Dolphin SDK CARD library: writing files. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

typedef struct CARDDirEntryRaw {
    u8 pad_00[0x28];
    u32 time;
    u8 pad_2C[0x36 - 0x2C];
    u16 startBlock;
    u16 length;
} CARDDirEntryRaw;
void DCStoreRange(void *, u32);
s32 __CARDEraseSector(s32, s32, void (*)(s32, s32));
typedef s64 OSTime;
OSTime OSGetTime(void);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 __CARDGetFatBlock(void *card);
s32 __CARDGetDirBlock(void *card);
static void WriteCallback(s32, s32);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
void __CARDDefaultApiCallback(void);
s32 __CARDUpdateDir(s32 chan, s32 callback);
s32 __CARDAccess(void *card, u8 *dirEntry);
s32 __CARDSeek(u8 *fileInfoRaw, s32 length, s32 offset, CARDControl **pcard);

static void EraseCallback(s32 chan, s32 result);
/* Completion callback of a CARD sector write: advances to the next sector
   (erase + write) or updates the directory entry's timestamp when the file is done. */
static void WriteCallback(s32 chan, s32 result) {
    CARDControl *card;
    void (*callback)();
    CARDFileInfo *fileInfo;
    CARDDirEntryRaw *ent;
    u16 *fat;

    card = &__CARDBlock[chan];
    if (result < 0) {
        goto error;
    }
    fileInfo = card->fileInfo;
    if (fileInfo->length < 0) {
        result = -14;
        goto error;
    }
    fileInfo->length -= card->sectorSize;
    if (fileInfo->length <= 0) {
        ent = (CARDDirEntryRaw *)((u8 *)__CARDGetDirBlock(card) + (fileInfo->fileNo << 6));
        ent->time = (u32)(OSGetTime() / (*(u32 *)0x800000F8 / 4));
        callback = card->apiCallback;
        card->apiCallback = NULL;
        result = __CARDUpdateDir(chan, (s32)callback);
    } else {
        fat = (u16 *)__CARDGetFatBlock(card);
        fileInfo->offset += card->sectorSize;
        fileInfo->iBlock = fat[fileInfo->iBlock];
        if (fileInfo->iBlock < 5 || fileInfo->iBlock >= card->cBlock) {
            result = -6;
            goto error;
        }
        result = __CARDEraseSector(chan, card->sectorSize * fileInfo->iBlock, EraseCallback);
    }
    if (result >= 0) {
        return;
    }
error:
    callback = card->apiCallback;
    card->apiCallback = NULL;
    __CARDPutControlBlock(card, result);
    callback(chan, result);
}

/* Erase-done callback for a CARD write: starts writing the sector (WriteCallback is called when the write is done), or on error ends the operation with the result. */
static void EraseCallback(s32 chan, s32 result)
{
    CARDControl *card = &__CARDBlock[chan];
    void (*callback)(s32, s32);

    if (result >= 0) {
        result = __CARDWrite(chan, card->sectorSize * card->fileInfo->iBlock, card->sectorSize, card->buffer, WriteCallback);
        if (result >= 0) {
            return;
        }
    }
    callback = card->apiCallback;
    card->apiCallback = NULL;
    __CARDPutControlBlock(card, result);
    callback(chan, result);
}

/* Asynchronously writes `length` bytes from `buf` to a memory card file at `offset`,
   starting by erasing the target sector and invoking `callback` upon completion. */
s32 CARDWriteAsync(s32 *fileInfo, void *buf, s32 length, s32 offset, void *callback) {
    CARDControl *card;
    s32 result;
    CARDDir *ent;

    result = __CARDSeek((u8 *)fileInfo, length, offset, &card);
    if (result < 0) {
        return result;
    }
    if ((offset & (card->sectorSize - 1)) || (length & (card->sectorSize - 1))) {
        return __CARDPutControlBlock(card, CARD_RESULT_FATAL_ERROR);
    }
    ent = (CARDDir *)__CARDGetDirBlock(card) + ((CARDFileInfo *)fileInfo)->fileNo;
    result = __CARDAccess(card, (u8 *)ent);
    if (result < 0) {
        return __CARDPutControlBlock(card, result);
    }
    DCStoreRange(buf, length);
    card->apiCallback = callback ? callback : (void *)__CARDDefaultApiCallback;
    card->buffer = buf;
    result = __CARDEraseSector(((CARDFileInfo *)fileInfo)->chan, card->sectorSize * ((CARDFileInfo *)fileInfo)->iBlock, EraseCallback);
    if (result < 0) {
        __CARDPutControlBlock(card, result);
    }
    return result;
}

/* SDK: writes `length` bytes from `buf` to the open card file at `offset` and blocks until done. */
s32 CARDWrite(s32 *fileInfo, void *buf, s32 length, s32 offset) {
    s32 result = CARDWriteAsync(fileInfo, buf, length, offset, __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(*fileInfo); /* first field of CARDFileInfo is the channel */
}
