/* Dolphin SDK CARD library: reading files. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

typedef struct CARDDirEntryRaw {
    u8 pad_00[0x28];
    u32 time;
    u8 pad_2C[0x36 - 0x2C];
    u16 startBlock;
    u16 length;
} CARDDirEntryRaw;
void DCInvalidateRange(void *, u32);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 __CARDGetControlBlock();
s32 CARDReadAsync(CARDFileInfo *, void *, s32, s32, void *);
s32 __CARDGetFatBlock(void *card);
s32 __CARDGetDirBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
void __CARDDefaultApiCallback(void);
s32 __CARDAccess(void *card, u8 *dirEntry);
s32 __CARDIsPublic(u8 *dirEntry);

/* Dolphin SDK CARD: positions a CARDFileInfo at `offset` by walking the FAT chain; validates range, returns the locked card via *pcard. */
s32 __CARDSeek(u8 *fileInfoRaw, s32 length, s32 offset, CARDControl **pcard) {
    CARDFileInfo *fileInfo = (CARDFileInfo *)fileInfoRaw;
    CARDControl *card;
    u8 *dir;
    CARDDirEntryRaw *entry;
    u16 *fat;
    s32 result;

    result = __CARDGetControlBlock(fileInfo->chan, &card);
    if (result < 0) {
        return result;
    }
    if (fileInfo->iBlock < 5 || fileInfo->iBlock >= card->cBlock
        || card->cBlock * card->sectorSize <= fileInfo->offset) {
        return __CARDPutControlBlock(card, -0x80);
    }
    dir = (u8 *)__CARDGetDirBlock(card);
    entry = (CARDDirEntryRaw *)(dir + (fileInfo->fileNo << 6));
    if (entry->length * card->sectorSize <= offset || entry->length * card->sectorSize < offset + length) {
        return __CARDPutControlBlock(card, -0xB);
    }
    card->fileInfo = fileInfo;
    fileInfo->length = length;
    if (offset < fileInfo->offset) {
        fileInfo->offset = 0;
        fileInfo->iBlock = entry->startBlock;
        if (fileInfo->iBlock < 5 || fileInfo->iBlock >= card->cBlock) {
            return __CARDPutControlBlock(card, -6);
        }
    }
    fat = (u16 *)__CARDGetFatBlock(card);
    while ((u32)fileInfo->offset < (u32)(offset & ~(card->sectorSize - 1))) {
        fileInfo->offset += card->sectorSize;
        fileInfo->iBlock = fat[fileInfo->iBlock];
        if (fileInfo->iBlock < 5 || fileInfo->iBlock >= card->cBlock) {
            return __CARDPutControlBlock(card, -6);
        }
    }
    fileInfo->offset = offset;
    *pcard = card;
    return 0;
}

static void ReadCallback(s32 chan, s32 result) {
    CARDControl *card;
    void (*callback)(s32, s32);
    CARDFileInfo *fileInfo;
    u16 *fat;
    s32 length;

    /* Continues a file read across memory-card blocks and reports completion or failure. */
    card = &__CARDBlock[chan];
    if (result < 0) {
        goto error;
    }
    fileInfo = card->fileInfo;
    if (fileInfo->length < 0) {
        result = -14;
        goto error;
    }
    length = (~(card->sectorSize - 1) & (u32)(fileInfo->offset + card->sectorSize)) - fileInfo->offset;
    fileInfo->length -= length;
    if (fileInfo->length <= 0) {
        goto error;
    }
    fat = (u16 *)__CARDGetFatBlock(card);
    fileInfo->offset += length;
    fileInfo->iBlock = fat[fileInfo->iBlock];
    if (fileInfo->iBlock < 5 || fileInfo->iBlock >= card->cBlock) {
        result = -6;
        goto error;
    }
    result = __CARDRead(chan, card->sectorSize * fileInfo->iBlock, fileInfo->length < card->sectorSize ? fileInfo->length : card->sectorSize, card->buffer, ReadCallback);
    if (result >= 0) {
        return;
    }
error:
    callback = card->apiCallback;
    card->apiCallback = NULL;
    __CARDPutControlBlock(card, result);
    callback(chan, result);
}

/* Starts an asynchronous read of `length` bytes at `offset` within the open card file; returns a CARD result code (negative on error). */
s32 CARDReadAsync(CARDFileInfo *fileInfo, void *buf, s32 length, s32 offset, void *callback) {
    CARDControl *card;
    s32 result;
    u8 *dirEntry;

    if ((offset & 0x1FF) || (length & 0x1FF)) {
        return -0x80;
    }
    result = __CARDSeek((u8 *)fileInfo, length, offset, &card);
    if (result < 0) {
        return result;
    }
    dirEntry = (u8 *)__CARDGetDirBlock(card) + (fileInfo->fileNo << 6);
    result = __CARDAccess(card, dirEntry);
    if (result == -10) {
        result = __CARDIsPublic(dirEntry);
    }
    if (result < 0) {
        return __CARDPutControlBlock(card, result);
    }
    DCInvalidateRange(buf, length);
    card->apiCallback = callback ? callback : (void *)__CARDDefaultApiCallback;
    offset = fileInfo->offset & (card->sectorSize - 1);
    length = (length < card->sectorSize - offset) ? length : card->sectorSize - offset;
    result = __CARDRead(fileInfo->chan, card->sectorSize * fileInfo->iBlock + offset, length, buf, ReadCallback);
    if (result < 0) {
        __CARDPutControlBlock(card, result);
    }
    return result;
}

/* Synchronous memory card read: starts an async read and waits for it on the file's channel (first word of fileInfo). */
s32 CARDRead(s32 *fileInfo, void *buf, s32 length, s32 offset) {
    s32 result = CARDReadAsync((CARDFileInfo *)fileInfo, buf, length, offset, __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(*fileInfo);
}
