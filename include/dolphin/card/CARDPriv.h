#ifndef DOLPHIN_CARD_CARDPRIV_H
#define DOLPHIN_CARD_CARDPRIV_H

/* Memory card library internals shared by the CARD*.c files (the SDK keeps these in a private header). */

#include <dolphin/types.h>

typedef enum CARDResult {
    CARD_RESULT_UNLOCKED = 1,
    CARD_RESULT_READY = 0,
    CARD_RESULT_BUSY = -1,
    CARD_RESULT_WRONGDEVICE = -2,
    CARD_RESULT_NOCARD = -3,
    CARD_RESULT_NOFILE = -4,
    CARD_RESULT_IOERROR = -5,
    CARD_RESULT_BROKEN = -6,
    CARD_RESULT_EXIST = -7,
    CARD_RESULT_NOENT = -8,
    CARD_RESULT_INSSPACE = -9,
    CARD_RESULT_NOPERM = -10,
    CARD_RESULT_LIMIT = -11,
    CARD_RESULT_NAMETOOLONG = -12,
    CARD_RESULT_ENCODING = -13,
    CARD_RESULT_CANCELED = -14,
    CARD_RESULT_FATAL_ERROR = -128
} CARDResult;

/* Open file handle (0x14 bytes). */
typedef struct CARDFileInfo {
    /* 0x00 */ s32 chan;
    /* 0x04 */ s32 fileNo;
    /* 0x08 */ s32 offset;
    /* 0x0C */ s32 length;
    /* 0x10 */ u16 iBlock;
} CARDFileInfo;

/* Card header block: the first 0x2000-byte block of the card (only the first 0x200 bytes are used). */
typedef struct CARDID {
    /* 0x000 */ u8 serial[32];   /* bytes 12-19 hold the format time */
    /* 0x020 */ u16 deviceID;
    /* 0x022 */ u16 size;
    /* 0x024 */ u16 encode;
    /* 0x026 */ u8 padding[0x1FC - 0x26];
    /* 0x1FC */ u16 checkSum;
    /* 0x1FE */ u16 checkSumInv;
} CARDID;

/* One directory entry (0x40 bytes); a directory block holds 127 of them followed by a CARDDirCheck. */
typedef struct CARDDir {
    /* 0x00 */ u8 gameName[4];
    /* 0x04 */ u8 company[2];
    /* 0x06 */ u8 _padding0;
    /* 0x07 */ u8 bannerFormat;
    /* 0x08 */ u8 fileName[32];
    /* 0x28 */ u32 time;
    /* 0x2C */ u32 iconAddr;
    /* 0x30 */ u16 iconFormat;
    /* 0x32 */ u16 iconSpeed;
    /* 0x34 */ u8 permission;
    /* 0x35 */ u8 copyTimes;
    /* 0x36 */ u16 startBlock;
    /* 0x38 */ u16 length;
    /* 0x3A */ u8 _padding1[2];
    /* 0x3C */ u32 commentAddr;
} CARDDir;

/* The last 0x40 bytes of a directory block (at 0x1FC0). */
typedef struct CARDDirCheck {
    /* 0x00 */ u8 padding0[64 - 2 * 4];
    /* 0x38 */ u16 padding1;
    /* 0x3A */ s16 checkCode;    /* the copy with the higher value is current */
    /* 0x3C */ u16 checkSum;
    /* 0x3E */ u16 checkSumInv;
} CARDDirCheck;

#define CARD_MAX_FILE 127

/* FAT block slots (u16 words); the block map proper starts at CARD_NUM_SYSTEM_BLOCK. */
#define CARD_FAT_CHECKSUM     0
#define CARD_FAT_CHECKSUMINV  1
#define CARD_FAT_CHECKCODE    2
#define CARD_FAT_FREEBLOCKS   3
#define CARD_FAT_LASTSLOT     4
#define CARD_NUM_SYSTEM_BLOCK 5

/* Per-channel control block (0x110 bytes). The DSP task, thread queue and alarm are kept as
 * raw storage so this header needs no OS/DSP headers. */
typedef struct CARDControl {
    /* 0x000 */ BOOL attached;
    /* 0x004 */ s32 result;
    /* 0x008 */ u16 size;           /* card size in megabits */
    /* 0x00A */ u16 pageSize;
    /* 0x00C */ s32 sectorSize;
    /* 0x010 */ u16 cBlock;         /* number of blocks */
    /* 0x012 */ u16 vendorID;
    /* 0x014 */ s32 latency;
    /* 0x018 */ u8 id[12];
    /* 0x024 */ s32 mountStep;
    /* 0x028 */ s32 formatStep;
    /* 0x02C */ u32 scramble;
    /* 0x030 */ u8 task[0x50];      /* DSPTaskInfo */
    /* 0x080 */ u8 *workArea;       /* CARDID, two directory blocks, two FAT blocks (0x2000 each) */
    /* 0x084 */ CARDDir *currentDir;
    /* 0x088 */ u16 *currentFat;
    /* 0x08C */ u8 threadQueue[8];  /* OSThreadQueue */
    /* 0x094 */ u8 cmd[9];
    /* 0x0A0 */ s32 cmdlen;
    /* 0x0A4 */ u32 mode;
    /* 0x0A8 */ s32 retry;
    /* 0x0AC */ s32 repeat;
    /* 0x0B0 */ u32 addr;
    /* 0x0B4 */ void *buffer;
    /* 0x0B8 */ s32 xferred;
    /* 0x0BC */ u16 freeNo;
    /* 0x0BE */ u16 startBlock;
    /* 0x0C0 */ CARDFileInfo *fileInfo;
    /* 0x0C4 */ CARDCallback extCallback;
    /* 0x0C8 */ CARDCallback txCallback;
    /* 0x0CC */ CARDCallback exiCallback;
    /* 0x0D0 */ CARDCallback apiCallback;
    /* 0x0D4 */ CARDCallback xferCallback;
    /* 0x0D8 */ CARDCallback eraseCallback;
    /* 0x0DC */ CARDCallback unlockCallback;
    /* 0x0E0 */ u8 alarm[0x28];     /* OSAlarm */
    /* 0x108 */ u32 cid;
    /* 0x10C */ u8 *diskID;         /* DVDDiskID: gameName[4], company[2] */
} CARDControl;

extern CARDControl __CARDBlock[2];

/* Segmented transfers between memory and card address addr (CARDRdwr.c). */
s32 __CARDRead(s32 chan, u32 addr, u32 length, void *dst, CARDCallback callback);
s32 __CARDWrite(s32 chan, u32 addr, s32 length, void *dst, CARDCallback callback);

#endif
