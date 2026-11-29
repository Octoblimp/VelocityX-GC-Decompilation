/* Dolphin SDK DVD library: loading the disc's FST at boot. */

#include "common.h"

void DVDReset(void);
s32 DVDReadDiskID(u8 *block, s32 id, s32 callback);
s32 DVDReadAbsAsyncForBS(u8 *block, s32 addr, s32 length, s32 offset, s32 callback);
s32 DVDGetDriveStatus(void);
void OSReport(const char *, ...);
void *OSGetArenaHi(void);
void OSSetArenaHi(void *);

/* The loader's state (.sbss): the read stage, and 32-byte aligned pointers into the boot block buffer
   and the disc ID buffer. */
extern s32 status;
extern s32 bb2_803C735C;
extern s32 idTmp_803C7360;

static void cb(s32 result, s32 commandBlock) {
    DVDBB2 *bb2;

    /* Read the FST header and payload, restarting the disc read after a drive error. */
    if (result > 0) {
        switch (status) {
        case 0:
            status = 1;
            DVDReadAbsAsyncForBS((u8 *)commandBlock, bb2_803C735C, 0x20, 0x420, (s32)cb);
            return;
        case 1:
            status = 2;
            bb2 = (DVDBB2 *)bb2_803C735C;
            DVDReadAbsAsyncForBS((u8 *)commandBlock, (s32)bb2->FSTAddress, (bb2->FSTLength + 0x1F) & ~0x1F, bb2->FSTPosition, (s32)cb);
            return;
        }
    } else {
        if (result == -1) {
            return;
        }
        if (result == -4) {
            status = 0;
            DVDReset();
            DVDReadDiskID((u8 *)commandBlock, idTmp_803C7360, (s32)cb);
        }
    }
}

void __fstLoad(void) {
    extern u8 bb2Buf_802EFA38[];
    static u8 block[0x30];
    void *arenaHi;
    u8 idTmpBuf[0x3F];
    OSBootInfo *bootInfo;
    s8 *id;
    arenaHi = OSGetArenaHi();
    idTmp_803C7360 = (s32)((u32)(idTmpBuf + 0x1F) & ~0x1F);
    bb2_803C735C = (s32)((u32)(bb2Buf_802EFA38 + 0x1F) & ~0x1F);
    DVDReset();
    DVDReadDiskID(block, idTmp_803C7360, (s32)cb);
    while (DVDGetDriveStatus() != 0) {
    }
    bootInfo = (OSBootInfo *)0x80000000;
    id = (s8 *)0x80000000;
    bootInfo->FSTLocation = ((DVDBB2 *)bb2_803C735C)->FSTAddress;
    bootInfo->FSTMaxLength = ((DVDBB2 *)bb2_803C735C)->FSTMaxLength;
    memcpy(id, (void *)idTmp_803C7360, 0x20);
    OSReport("\n");
    OSReport("  Game Name ... %c%c%c%c\n", id[0], id[1], id[2], id[3]);
    OSReport("  Company ... %c%c\n", id[4], id[5]);
    OSReport("  Disk # .... %d\n", (u8)id[6]);
    OSReport("  Game ver ... %d\n", (u8)id[7]);
    OSReport("  Streaming ... %s\n", (bootInfo->DVDDiskID.streaming == 0) ? "OFF" : "ON");
    OSReport("\n");
    OSSetArenaHi(((DVDBB2 *)bb2_803C735C)->FSTAddress);
}
