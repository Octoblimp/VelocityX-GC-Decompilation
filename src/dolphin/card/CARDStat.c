/* Dolphin SDK CARD library: file status (icons, banner, comment). */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

typedef s64 OSTime;
OSTime OSGetTime(void);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 __CARDGetControlBlock();
s32 __CARDGetDirBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
s32 __CARDUpdateDir(s32 chan, s32 callback);
s32 __CARDAccess(void *card, u8 *dirEntry);
s32 __CARDIsPublic(u8 *dirEntry);

typedef struct CARDDirEntry {
    u8 gameName[4];
    u8 company[2];
    u8 pad_06;
    u8 bannerFormat;
    u8 fileName[0x20];
    u32 time;
    u32 iconAddr;
    u16 iconFormat;
    u16 iconSpeed;
    u8 permission;
    u8 copyTimes;
    u16 startBlock;
    u16 length;
    u8 pad_3A[2];
    u32 commentAddr;
} CARDDirEntry;

typedef struct CARDStatInfo {
    char fileName[0x20];
    u32 length;
    u32 time;
    u8 gameName[4];
    u8 company[2];
    u8 bannerFormat;
    u8 pad_2f;
    u32 iconAddr;
    u16 iconFormat;
    u16 iconSpeed;
    u32 commentAddr;
    u32 offsetBanner;
    u32 offsetBannerTlut;
    u32 offsetIcon[8];
    u32 offsetIconTlut;
    u32 offsetData;
} CARDStatInfo;

/* Computes the memory card file layout offsets (banner, banner TLUT, icons,
   icon TLUT, data) in the stat info from the directory entry's formats. */
static void UpdateIconOffsets(u8 *dirEntry, u8 *statInfo) {
    CARDDirEntry *ent = (CARDDirEntry *)dirEntry;
    CARDStatInfo *stat = (CARDStatInfo *)statInfo;
    u32 offset;
    BOOL iconTlut;
    int i;

    offset = ent->iconAddr;
    if (offset == 0xffffffff) {
        stat->bannerFormat = 0;
        stat->iconFormat = 0;
        stat->iconSpeed = 0;
        offset = 0;
    }
    iconTlut = FALSE;
    switch (ent->bannerFormat & 3) {
    case 1:
        stat->offsetBanner = offset;
        offset += 96 * 32;
        stat->offsetBannerTlut = offset;
        offset += 2 * 256;
        break;
    case 2:
        stat->offsetBanner = offset;
        offset += 2 * 96 * 32;
        stat->offsetBannerTlut = 0xffffffff;
        break;
    default:
        stat->offsetBanner = 0xffffffff;
        stat->offsetBannerTlut = 0xffffffff;
        break;
    }
    for (i = 0; i < 8; ++i) {
        switch ((ent->iconFormat >> (2 * i)) & 3) {
        case 1:
            stat->offsetIcon[i] = offset;
            offset += 32 * 32;
            iconTlut = TRUE;
            break;
        case 2:
            stat->offsetIcon[i] = offset;
            offset += 2 * 32 * 32;
            break;
        default:
            stat->offsetIcon[i] = 0xffffffff;
            break;
        }
    }
    if (iconTlut) {
        stat->offsetIconTlut = offset;
        offset += 2 * 256;
    } else {
        stat->offsetIconTlut = 0xffffffff;
    }
    stat->offsetData = offset;
}

/* Retrieves file status (metadata, size, and icon/banner layout offsets) for a memory card file. */
s32 CARDGetStatus(s32 chan, s32 fileNo, CARDStatInfo *stat) {
    CARDControl *card;
    CARDDirEntry *ent;
    s32 result;
    if (fileNo < 0 || fileNo >= 127) {
        return CARD_RESULT_FATAL_ERROR;
    }
    result = __CARDGetControlBlock(chan, &card);
    if (result < 0) {
        return result;
    }
    ent = (CARDDirEntry *)__CARDGetDirBlock(card) + fileNo;
    result = __CARDAccess(card, (u8 *)ent);
    if (result == CARD_RESULT_NOPERM) {
        result = __CARDIsPublic((u8 *)ent);
    }
    if (result >= 0) {
        memcpy(stat->gameName, ent->gameName, 4);
        memcpy(stat->company, ent->company, 2);
        stat->length = ent->length * card->sectorSize;
        memcpy(stat->fileName, ent->fileName, 0x20);
        stat->time = ent->time;
        stat->bannerFormat = ent->bannerFormat;
        stat->iconAddr = ent->iconAddr;
        stat->iconFormat = ent->iconFormat;
        stat->iconSpeed = ent->iconSpeed;
        stat->commentAddr = ent->commentAddr;
        UpdateIconOffsets((u8 *)ent, (u8 *)stat);
    }
    return __CARDPutControlBlock(card, result);
}

/* Updates a memory card file's directory entry (banner format, icon/comment offsets, icon
   format/speed, modification time) from a CARDStat, then writes the directory asynchronously. */
s32 CARDSetStatusAsync(s32 chan, s32 fileNo, s32 statp, void *callback) {
    typedef struct { u8 pad0[0x2E]; u8 bannerFormat; u8 pad2F; u32 iconAddr; u16 iconFormat; u16 iconSpeed; u32 commentAddr; } CardStat;
    typedef struct { u8 pad0[7]; u8 bannerFormat; u8 pad8[0x20]; u32 time; u32 iconAddr; u16 iconFormat; u16 iconSpeed; u8 pad34[8]; u32 commentAddr; } CardDirEntry;
    CARDControl *card;
    CardDirEntry *ent;
    s32 result;
    s32 cb = (s32)callback;
    CardStat *stat = (CardStat *)statp;
    if (fileNo < 0 || fileNo >= 0x7F
        || (stat->iconAddr != 0xFFFFFFFF && stat->iconAddr >= 0x200)
        || (stat->commentAddr != 0xFFFFFFFF && (stat->commentAddr & 0x1FFF) > 0x1FC0)) {
        return -0x80;
    }
    result = __CARDGetControlBlock(chan, &card);
    if (result < 0) {
        return result;
    }
    ent = (CardDirEntry *)((u8 *)__CARDGetDirBlock(card) + (fileNo << 6));
    result = __CARDAccess(card, (u8 *)ent);
    if (result < 0) {
        return __CARDPutControlBlock(card, result);
    }
    ent->bannerFormat = stat->bannerFormat;
    ent->iconAddr = stat->iconAddr;
    ent->iconFormat = stat->iconFormat;
    ent->iconSpeed = stat->iconSpeed;
    ent->commentAddr = stat->commentAddr;
    UpdateIconOffsets((u8 *)ent, (u8 *)stat);
    if (ent->iconAddr == 0xFFFFFFFF) {
        ent->iconSpeed = (ent->iconSpeed & ~3) | 1;
    }
    ent->time = (u32)(OSGetTime() / (*(u32 *)0x800000F8 / 4));
    result = __CARDUpdateDir(chan, cb);
    if (result < 0) {
        __CARDPutControlBlock(card, result);
    }
    return result;
}

/* Synchronous version of CARDSetStatusAsync: sets a file's status on `chan` and waits for completion. */
s32 CARDSetStatus(s32 chan, s32 fileNo, s32 stat) {
    s32 result = CARDSetStatusAsync(chan, fileNo, stat, __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(chan);
}
