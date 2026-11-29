/* Dolphin SDK CARD library: checksums and the header/directory/FAT consistency check. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

/* Compiler settings this code was built with. */
#pragma dont_inline on

void __CARDCheckSum(void *ptr, u32 length, void *checksum, void *checksumInv);
void OSRestoreInterrupts(s32);
void *__OSLockSramEx(void);
BOOL __OSUnlockSramEx(s32);
BOOL OSDisableInterrupts(void);
void *memset(void *, int, unsigned long);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 __CARDGetControlBlock();
s32 OSGetFontEncode(void);
s32 __CARDUpdateFatBlock(s32, void *, s32);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
s32 __CARDUpdateDir(s32 chan, s32 callback);

static inline void CardCheckSumInline(void *ptr, int length, u16 *checksum, u16 *checksumInv) {
    u16 *p;
    int i;

    length /= 2;
    *checksum = *checksumInv = 0;
    for (i = 0, p = ptr; i < length; i++, p++) {
        *checksum += *p;
        *checksumInv += ~*p;
    }
    if (*checksum == 0xffff) {
        *checksum = 0;
    }
    if (*checksumInv == 0xffff) {
        *checksumInv = 0;
    }
}
static inline void CardCheckSumAlways(void *ptr, u32 length, u16 *checksum, u16 *checksumInv) {
    u16 *p;
    int i;
    int n;

    n = (int)length / 2;
    *checksum = *checksumInv = 0;
    for (i = 0, p = ptr; i < n; i++, p++) {
        *checksum += *p;
        *checksumInv += ~*p;
    }
    if (*checksum == 0xffff) {
        *checksum = 0;
    }
    if (*checksumInv == 0xffff) {
        *checksumInv = 0;
    }
}
/* Computes the memory card block checksum: the 16-bit sum of the data and the sum of its complements (0xFFFF becomes 0). */
void __CARDCheckSum(void* ptr, u32 length, void* checksum_, void* checksumInv_) {
    u16* data;
    int i;
    int wordCount;
    u16* checksum = checksum_;
    u16* checksumInv = checksumInv_;

    wordCount = (int)length / 2;
    *checksum = *checksumInv = 0;
    for (i = 0, data = ptr; i < wordCount; i++, data++) {
        *checksum += *data;
        *checksumInv += ~*data;
    }
    if (*checksum == 0xffff) {
        *checksum = 0;
    }
    if (*checksumInv == 0xffff) {
        *checksumInv = 0;
    }
}

#pragma push
#pragma dont_inline off
/* Dolphin SDK CARD: validates the memory card header block (device ID,
 * size, checksum, font encoding and the SRAM-derived serial signature).
 * Returns 0 on success or a CARD_RESULT_* error code. */
static s32 VerifyID(CARDControl *card) {
    CARDID *id;
    u16 checkSum;
    u16 checkSumInv;
    u8 *sramEx;
    s64 rand;
    int i;

    id = (CARDID *)(card)->workArea;
    if (id->deviceID != 0 || id->size != (card)->size) {
        return -6;
    }
    CardCheckSumInline((u8 *)id, 0x1FC, &checkSum, &checkSumInv);
    if (id->checkSum != checkSum || id->checkSumInv != checkSumInv) {
        return -6;
    }
    if (id->encode != (u16)OSGetFontEncode()) {
        return -0xD;
    }
    rand = *(s64 *)&id->serial[12];
    sramEx = (u8 *)__OSLockSramEx();
    for (i = 0; i < 12; i++) {
        rand = (rand * 1103515245 + 12345) >> 16;
        if (id->serial[i] != (u8)(sramEx[(card - __CARDBlock) * 12 + i] + rand)) {
            __OSUnlockSramEx(0);
            return -6;
        }
        rand = ((rand * 1103515245 + 12345) >> 16) & 0x7FFF;
    }
    __OSUnlockSramEx(0);
    return 0;
}
#pragma pop

/* Checks a memory card's ID block, directory and FAT; returns CARD_RESULT_READY if all are valid, else an error. */
s32 __CARDVerify(void *card) {
    s32 result;
    s32 dirErrors;

    result = VerifyID(card);
    if (result < 0) {
        return result;
    }
    dirErrors = VerifyDir(card, 0);
    result = dirErrors + VerifyFAT(card, 0);
    switch (result) {
    case 0:
        return 0;
    case 1:
        return CARD_RESULT_BROKEN;
    default:
        return CARD_RESULT_BROKEN;
    }
}

s32 CARDCheckExAsync(s32 chan, s32 *xferBytes, void (*callback)(s32)) {
    CARDControl *card;
    CARDDir *dir[2];
    u16 *fat[2];
    u16 *map;
    CARDDir *ent;
    s32 result;
    int errors;
    int currentFat;
    int currentDir;
    s32 fileNo;
    u16 iBlock;
    u16 cBlock;
    u16 cFree;
    int updateFat = 0;
    int updateDir = 0;
    int updateOrphan = 0;

    if (xferBytes) {
        *xferBytes = 0;
    }
    result = __CARDGetControlBlock(chan, &card);
    if (result < 0) {
        return result;
    }
    result = VerifyID(card);
    if (result < 0) {
        return __CARDPutControlBlock(card, result);
    }
    errors = VerifyDir(card, &currentDir);
    errors += VerifyFAT(card, &currentFat);
    if (1 < errors) {
        return __CARDPutControlBlock(card, -6);
    }

    dir[0] = (CARDDir *)(card->workArea + 0x2000);
    dir[1] = (CARDDir *)(card->workArea + 0x4000);
    fat[0] = (u16 *)(card->workArea + 0x6000);
    fat[1] = (u16 *)(card->workArea + 0x8000);

    switch (errors) {
    case 0:
        break;
    case 1:
        if (card->currentDir == 0) {
            card->currentDir = dir[currentDir];
            memcpy(dir[currentDir], dir[currentDir ^ 1], 0x2000);
            updateDir = 1;
        } else {
            card->currentFat = fat[currentFat];
            memcpy(fat[currentFat], fat[currentFat ^ 1], 0x2000);
            updateFat = 1;
        }
        break;
    }

    map = fat[currentFat ^ 1];
    memset(map, 0, 0x2000);

    for (fileNo = 0; fileNo < 127; fileNo++) {
        ent = &card->currentDir[fileNo];
        if (ent->gameName[0] == 0xFF) {
            continue;
        }
        for (iBlock = 0, cBlock = ent->startBlock; cBlock != 0xFFFF && iBlock < ent->length;
             cBlock = card->currentFat[cBlock], ++iBlock) {
            if (!(cBlock >= CARD_NUM_SYSTEM_BLOCK && cBlock < card->cBlock) || 1 < ++map[cBlock]) {
                return __CARDPutControlBlock(card, -6);
            }
        }
        if (iBlock != ent->length || cBlock != 0xFFFF) {
            return __CARDPutControlBlock(card, -6);
        }
    }

    cFree = 0;
    for (cBlock = CARD_NUM_SYSTEM_BLOCK; cBlock < card->cBlock; cBlock++) {
        u16 nextBlock = card->currentFat[cBlock];
        if (map[cBlock] == 0) {
            if (nextBlock != 0) {
                card->currentFat[cBlock] = 0;
                updateOrphan = 1;
            }
            cFree++;
        } else if (!(nextBlock >= CARD_NUM_SYSTEM_BLOCK && nextBlock < card->cBlock) && nextBlock != 0xFFFF) {
            return __CARDPutControlBlock(card, -6);
        }
    }
    if (cFree != card->currentFat[CARD_FAT_FREEBLOCKS]) {
        card->currentFat[CARD_FAT_FREEBLOCKS] = cFree;
        updateOrphan = 1;
    }
    if (updateOrphan) {
        u16 *ck = card->currentFat;
        u16 *p;
        int i;
        int n;

        n = 0x1FFC / 2;
        ck[0] = ck[1] = 0;
        for (i = 0, p = &ck[2]; i < n; i++, p++) {
            ck[0] += *p;
            ck[1] += ~*p;
        }
        if (ck[0] == 0xffff) {
            ck[0] = 0;
        }
        if (ck[1] == 0xffff) {
            ck[1] = 0;
        }
    }

    memcpy(fat[currentFat ^ 1], fat[currentFat], 0x2000);

    if (updateDir) {
        if (xferBytes) {
            *xferBytes = 0x2000;
        }
        return __CARDUpdateDir(chan, (s32)callback);
    }

    if (updateFat | updateOrphan) {
        if (xferBytes) {
            *xferBytes = 0x2000;
        }
        return __CARDUpdateFatBlock(chan, card->currentFat, (s32)callback);
    }

    __CARDPutControlBlock(card, 0);
    if (callback) {
        s32 enabled = OSDisableInterrupts();
        ((void (*)(s32, s32))callback)(chan, 0);
        OSRestoreInterrupts(enabled);
    }
    return 0;
}

/* Synchronously checks the memory card's file system on the given channel. */
s32 CARDCheck(s32 chan) {
    s32 xferBytes;
    s32 result = CARDCheckExAsync(chan, &xferBytes, __CARDSyncCallback);
    if (result >= 0) {
        if (&xferBytes == NULL) {
            return result;
        }
        return __CARDSync(chan);
    }
    return result;
}
