/* Dolphin SDK CARD library: formatting a card. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

void __CARDCheckSum(void *ptr, u32 length, void *checksum, void *checksumInv);
void DCStoreRange(void *, u32);
s32 __CARDEraseSector(s32, s32, void (*)(s32, s32));
void *__OSLockSramEx(void);
BOOL __OSUnlockSramEx(s32);
typedef s64 OSTime;
OSTime OSGetTime(void);
void *memset(void *, int, unsigned long);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 __CARDGetControlBlock();
s32 OSGetFontEncode(void);
s32 __CARDFormatRegionAsync(s32, s32, void *);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
void __CARDDefaultApiCallback(void);

/* Memory card format state machine: erases 5 sectors, writes 5 blocks,
 * then sets up the directory/FAT copies and completes the user callback. */
static void FormatCallback(s32 chan, s32 result) {
    CARDControl *card;
    void (*callback)(s32, s32);

    card = &__CARDBlock[chan];
    if (result < 0) {
        goto error;
    }

    ++card->formatStep;
    if (card->formatStep < 5) {
        result = __CARDEraseSector(chan, card->sectorSize * card->formatStep, FormatCallback);
        if (result >= 0) {
            return;
        }
    } else if (card->formatStep < 10) {
        s32 step = card->formatStep - 5;
        result = __CARDWrite(chan, card->sectorSize * step, 0x2000, card->workArea + (step << 13), FormatCallback);
        if (result >= 0) {
            return;
        }
    } else {
        card->currentDir = (CARDDir *)(card->workArea + 0x2000);
        memcpy(card->currentDir, card->workArea + 0x4000, 0x2000);
        card->currentFat = (u16 *)(card->workArea + 0x6000);
        memcpy(card->currentFat, card->workArea + 0x8000, 0x2000);
    }

error:
    callback = card->apiCallback;
    card->apiCallback = NULL;
    __CARDPutControlBlock(card, result);
    callback(chan, result);
}

s32 __CARDFormatRegionAsync(s32 chan, s32 encode, void *callback) {
    CARDControl *card;
    s32 ret;
    u8 *work;
    u8 *sram;
    u8 *sramCh;
    s64 t;
    s64 y;
    s64 a;
    s64 b;
    u32 i;
    u32 k;
    u16 r18;

    ret = __CARDGetControlBlock(chan, &card);
    if (ret < 0) {
        return ret;
    }
    work = card->workArea;
    memset(work, 0xFF, 0x2000);
    r18 = *(u16 *)0xCC00206E;
    /* NonMatching: the original stores the CARDID fields (encode, the SRAM words, the time, deviceID, size)
     * into work; this reconstruction addresses them from card, so they stay raw offsets until it matches. */
    *(s16 *)((u8 *)card + 0x24) = encode;
    sram = (u8 *)__OSLockSram(0xCC000000);
    *(u32 *)((u8 *)card + 0x14) = *(u32 *)(sram + 0xC);
    *(u32 *)((u8 *)card + 0x18) = *(u8 *)(sram + 0x12);
    __OSUnlockSram(0);
    t = OSGetTime();
    sramCh = (u8 *)__OSLockSramEx() + chan * 0xC;
    y = t;
    for (i = 0; i < 12; i++) {
        a = (y * 0x41C64E6D + 0x3039) >> 16;
        work[i] = (u8)((u32)a + sramCh[i]);
        b = (a * 0x41C64E6D + 0x3039) >> 16;
        y = (u32)b & 0x7FFF;
    }
    __OSUnlockSramEx(0);
    *(u16 *)((u8 *)card + 0x1C) = r18;
    r18 = 0;
    *(u32 *)((u8 *)card + 0x10) = (u32)t;
    *(u32 *)((u8 *)card + 0xC) = (u32)(t >> 32);
    *(u16 *)((u8 *)card + 0x20) = 0;
    *(u16 *)((u8 *)card + 0x22) = card->size;
    __CARDCheckSum(work, 0x1FC, work + 0x1FC, work + 0x1FE);
    for (k = 0; k < 2; k++) {
        CARDDir *dir = (CARDDir *)(card->workArea + ((k + 1) << 13));
        memset(dir, 0xFF, 0x2000);
        ((CARDDirCheck *)&dir[CARD_MAX_FILE])->checkCode = (u16)k;
        __CARDCheckSum(dir, 0x1FFC, &((CARDDirCheck *)&dir[CARD_MAX_FILE])->checkSum,
                       &((CARDDirCheck *)&dir[CARD_MAX_FILE])->checkSumInv);
    }
    for (k = 0; k < 2; k++) {
        u16 *fat = (u16 *)(card->workArea + ((k + 3) << 13));
        memset(fat, 0, 0x2000);
        fat[CARD_FAT_CHECKCODE] = k;
        fat[CARD_FAT_FREEBLOCKS] = card->cBlock - CARD_NUM_SYSTEM_BLOCK;
        fat[CARD_FAT_LASTSLOT] = CARD_NUM_SYSTEM_BLOCK - 1;
        __CARDCheckSum(&fat[CARD_FAT_CHECKCODE], 0x1FFC, &fat[CARD_FAT_CHECKSUM], &fat[CARD_FAT_CHECKSUMINV]);
    }
    card->apiCallback = callback != NULL ? (CARDCallback)callback : (CARDCallback)__CARDDefaultApiCallback;
    DCStoreRange(card->workArea, 0xA000);
    card->formatStep = 0;
    ret = __CARDEraseSector(chan, (u32)card->sectorSize * (u32)card->formatStep, FormatCallback);
    if (ret < 0) {
        __CARDPutControlBlock(card, ret);
    }
    return ret;
}

/* Formats the memory card in the given channel and waits for completion. */
s32 CARDFormat(s32 chan) {
    s32 result = __CARDFormatRegionAsync(chan, OSGetFontEncode(), __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(chan);
}
