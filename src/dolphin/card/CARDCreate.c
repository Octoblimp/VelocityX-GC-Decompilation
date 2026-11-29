/* Dolphin SDK CARD library: creating files. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

#define OS_BUS_CLOCK (*(u32 *)0x800000F8)
#define OS_TIMER_CLOCK (OS_BUS_CLOCK >> 2)

typedef s64 OSTime;
OSTime OSGetTime(void);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
s32 CARDCreateAsync(s32, s32, s32, s32, void *);
s32 __CARDGetDirBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
s32 __CARDUpdateDir(s32 chan, s32 callback);

/* Callback after FAT allocation for CARDCreate: populate the new directory entry and write the updated directory. */
static void CreateCallbackFat(s32 chan, s32 result) {
    CARDControl *card = &__CARDBlock[chan];
    CARDDir *ent;
    void (*callback)(s32, s32) = (void (*)(s32, s32))card->apiCallback;

    card->apiCallback = NULL;
    if (result >= 0) {
        ent = &((CARDDir *)__CARDGetDirBlock(card))[card->freeNo];
        memcpy(ent->gameName, (u8 *)card->diskID, 4);
        memcpy(ent->company, (u8 *)card->diskID + 4, 2);
        ent->permission = 4;
        ent->copyTimes = 0;
        ent->startBlock = card->startBlock;
        ent->bannerFormat = 0;
        ent->iconAddr = (u32)-1;
        ent->iconFormat = 0;
        ent->iconSpeed = 0;
        ent->commentAddr = (u32)-1;
        ent->iconSpeed = (ent->iconSpeed & ~3) | 1;
        ((CARDFileInfo *)card->fileInfo)->offset = 0;
        ((CARDFileInfo *)card->fileInfo)->iBlock = ent->startBlock;
        ent->time = OSGetTime() / OS_TIMER_CLOCK;
        result = __CARDUpdateDir(chan, (s32)callback);
        if (result >= 0) {
            return;
        }
    }
    __CARDPutControlBlock(card, result);
    if (callback != NULL) {
        callback(chan, result);
    }
}

/* Dolphin SDK CARD: creates a file on the memory card in `chan` and blocks until done. */
s32 CARDCreate(s32 chan, s32 fileName, s32 size, s32 fileInfo) {
    s32 result = CARDCreateAsync(chan, fileName, size, fileInfo, __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(chan);
}
