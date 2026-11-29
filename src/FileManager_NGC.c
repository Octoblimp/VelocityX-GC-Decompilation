/* File manager, GameCube side: file access on disc (DVD) and memory card, save-device status, and the disc lid watcher. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

typedef struct MCStat { char fileName[32]; u32 length; u32 time; u8 gameName[4]; u8 company[2]; u8 bannerFormat; u8 pad2f; u32 iconAddr; u16 iconFormat; u16 iconSpeed; u32 commentAddr; u8 rest[0x44]; } MCStat;
extern s64 g_resetTicks;
extern const char s_fileErrorMsg[];
extern u8 g_appInfo[];
/* g_appInfo: five 0x40-byte game info strings; string 3 is the memory card file name. */
#define APP_INFO_SIZE 0x40
#define APP_INFO(i) ((char *)g_appInfo + (i) * APP_INFO_SIZE)
#define APP_INFO_CARD_FILE 3
extern s32 m_cd_drive_status;
s32 DVDReadPrio(void *, void *, s32, s32, s32);
s32 Allocate();
void *memset(void *, s32, u32);
void Deallocate();
void Render_FlipBuffers(void);
extern u8 CardWorkArea[];
extern s32 memCardBlockSize[2];
extern u8 memCardfileInfo[];
typedef struct MemCardFileInfo {
    s32 chan;
    s32 fileNo;
    s32 offset;
    s32 length;
    u16 iBlock;
    u16 pad;
} MemCardFileInfo;
s32 FileManager_GetDeviceStatus(void *);
int CARDMount(int, void *, void (*)(int, int));
s32 CARDOpen(s32, void *, void *);
s32 CARDCreate(s32, void *, u32, void *);
s32 CARDUnmount(s32);
s32 CARDGetSectorSize(s32, u32 *);
void OSReport(const char *, ...);
/* One open-file slot (g_files, 4 of them). */
typedef struct HWSlot {
    s32 device;       /* 0x00: device kind; >= 0xB is a memory card */
    u8 pad04[8];
    s32 size;         /* 0x0C: file length */
    u8 pad10[4];
    s32 position;     /* 0x14: read position */
    s8 state;         /* 0x18: -1 = free, else the handle's tag byte */
    u8 pad19[3];
} HWSlot; /* 0x1C */
#define FILE_SLOT_FREE -1
/* Per-slot disc file (g_filedata_PC, 0x104 bytes each). */
typedef struct FileEntry {
    DVDFileInfo *dvdFile; /* 0x00 */
    char path[0x100]; /* 0x04 */
} FileEntry;
extern HWSlot g_files[4];
s8 isInThread(void);
extern u8 g_filedata_PC[];
s32 CARDFormat(s32);
int sprintf(void *, void *, ...);
s32 MemCard_Write__FUllPv();
extern const u8 s_bsfile[7];
s32 DVDOpen(void *, void *);
extern u8 cd_test_block[0x20];

/* Message strings, addressed by offset (s_fileErrorMsg + 0x38 ...). */
const char s_fileErrorMsg[0x60] = "File error: Attempting to read past end of file in:\n %s\0" "CARDMount\n\0\0" "failed. (%d)\n\0\0\0" "CARDCreate\n";
const char str_CARDClose[0x40] = "CARDClose\n\0\0Hot Wheels(TM) Velocity X\0\0\0Save Data\0\0\0" "CARDWrite\n\0";
/* .bss and .sbss come out in reverse declaration order. */
static u8 m_fileInfo[0x40];
u8 cd_test_block[0x20];
u8 CardWorkArea[0xA000];
u8 memCardfileInfo[0x40];
u8 g_filedata_PC[4 * sizeof(FileEntry)];
HWSlot g_files[4];
static u32 m_curtime;
static u32 m_isopen;
s32 memCardBlockSize[2];
s32 m_cd_drive_status;
static unsigned int m_memcardstatus[2];
void DVDClose();
void File_Close();
void Render_BeginScene();
void Render_EndScene(void);
extern int g_iDeltaTimeMS;
extern s64 OSGetTime(void);
void VISetBlack(u8);
void *memcpy(void *, const void *, u32);
s32 DVDReadAsyncPrio(void *, void *, s32, s32, void *, s32);
u64 __div2i(u64, u64);
s32 File_Open(s32, s32, s32, s32);
u32 File_Read();

/* Compiler settings this file was built with. */
#pragma pool_data off
#pragma use_lmw_stmw on

/* Case-insensitive string comparison; returns <0, 0 or >0. */
int stricmp(unsigned char *str1, unsigned char *str2) {
    extern int tolower(int);
    signed char c1, c2;
    signed char last;
    while ((signed char)*str1 != 0) {
        c2 = tolower(*str2);
        c1 = tolower(*str1);
        if (c1 != c2) {
            c1 = tolower(*str1);
            c2 = tolower(*str2);
            return c1 - c2;
        }
        str1++;
        str2++;
    }
    last = *str2;
    return (-last | last) >> 31;
}

/* Maps the last error of a storage device to a FileManager error code.
 * Devices 0xB and 0xC are the memory cards (slot index = device - 0xB);
 * device 1 is the disc drive. Returns 0 when there is no error to report. */
s32 FileManager_GetDeviceLastError(u32 device) {
    s32 status;
    s32 slot;

    if (device == 0xb || device == 0xc) {
        slot = device - 0xb;
        if (slot < 0) {
            return 0;
        }
        status = m_memcardstatus[slot];
        switch (status) {
        case -6:
            return -3;
        case -128:
        case -5:
            return -4;
        case -2:
            return -6;
        case -9:
            return -1;
        case -100:
            return -2;
        case -13:
            return -5;
        }
    }
    if (device == 1) {
        switch (m_cd_drive_status + 1) {
        case 0:
            return -11;
        case 12:
            return -10;
        case 7:
            return -9;
        case 6:
            return -7;
        case 5:
            return -8;
        case 1:
        case 2:
        case 3:
        case 4:
        case 8:
        case 9:
        case 10:
        case 11:
            break;
        }
    }
    return 0;
}

/* Stub: reports a fixed 0x32000 for both free bytes and free files on the device. */
s32 FileManager_GetDeviceFreeSpace(void *device, u64 *freeBytes, u64 *freeFiles) {
    *freeBytes = 0x32000;
    *freeFiles = 0x32000;
    return 1;
}

/* Returns 1 if the memory card status for the device (ids start at 11) is 0. */
signed char FileManager_IsDeviceFormatted(int device) {
    return (signed char)(m_memcardstatus[device - 11] == 0);
}

/* Formats the memory card in the given device slot (device ids start at 11); returns 1 on success. */
s8 FileManager_FormatDevice(s32 device) {
    m_memcardstatus[device - 11] = CARDFormat(device - 11);
    if (m_memcardstatus[device - 11] == 0) {
        return 1;
    }
    return 0;
}
s32 MemCard_Open__FUlPCScUlPl(s32 slot, const char *name, u32 flags, s32 *blockSize);
/* Opens a file (DVD, or memory card for device kinds >= 0xB) into a free slot
   of the 4-entry file table. The path is lower-cased with '\' turned into '/'.
   Returns a handle (slot | state << 8 [| kind << 16]), 0 if no slot is free,
   -1 if the open failed. */
s32 File_Open(s32 deviceKind, s32 path, s32 param, s32 outSize)
{
    u32 kind;
    u8 *p;
    HWSlot *slot;
    s32 idx;
    s8 ok;
    s32 off;

    kind = deviceKind;
    p = (u8 *)path;
    strrchr((u8 *)path, 0x2E);
    while ((s8)*p != 0) {
        *p = tolower(*p);
        if ((s8)*p == 0x5C) {
            *p = 0x2F;
        }
        p++;
    }
    slot = g_files;
    for (idx = 0; idx < 4; idx++, slot++) {
        if ((s8)slot->state == -1) {
            break;
        }
    }
    if (idx == 4) {
        return 0;
    }
    if (kind >= 0xB) {
        ok = MemCard_Open__FUlPCScUlPl(deviceKind, (const char *)path, param, (s32 *)outSize);
    } else {
        ((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile = (void *)Allocate(0x3C, 0, "");
        ok = DVDOpen((u8 *)path, ((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile);
    }
    if (ok == 0) {
        return -1;
    }
    off = idx;
    g_files[off].state = 1;
    g_files[off].position = 0;
    if (kind < 0xB) {
        g_files[off].size = ((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile->length;
    }
    strcpy(((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->path, (const char *)path);
    if ((u32)outSize != 0) {
        *(s32 *)outSize = g_files[off].size;
    }
    if (kind >= 0xB) {
        return idx | ((deviceKind << 0x10) | ((s8)g_files[off].state << 8));
    }
    return idx | ((s8)g_files[off].state << 8);
}
/* Defined after the code above so the "" literal comes first in .sdata2. */
const u8 s_bsfile[7] = "bsfile";
void MemCard_Close__Fl(int);
/* Closes a file handle returned by File_Open: handles with a device kind of 0xB or more belong to the memory card, others to DVD. */
void File_Close(u32 handle)
{
  s32 deviceKind = (s8) ((handle & 0x00FF0000) >> 16);
  s32 tag = (s8) ((handle & 0x0000FF00) >> 8);
  s32 slot = (s8) ((u8) handle);
  s8 *status;
  s32 *info;
  if (((s8) ((handle & 0x00FF0000) >> 16)) >= 0xB)
  {
    MemCard_Close__Fl((s8) ((handle & 0x00FF0000) >> 16));
    g_files[slot].state = -1;
    return;
  }
  if ((slot < 0) || (slot >= 4) || (tag != *(status = &((s8 *)&g_files[0].state)[slot * sizeof(HWSlot)]))) {
    return;
  }
  info = (s32 *) (g_filedata_PC + slot * sizeof(FileEntry));
  DVDClose(*info);
  Deallocate(*info);
  *info = 0;
  *status = -1;
}

/* Sets a file's read position to offset (whence == 0) or advances it by offset (otherwise); always returns 0. */
s32 File_Seek(s32 fileIndex, s32 offset, s8 whence) {
    u8 b = fileIndex;
    s32 idx = (s8)b;

    if (whence == 0) {
        g_files[idx].position = offset;
    } else {
        g_files[idx].position += offset;
    }
    return 0;
}

extern u32 shithack;
extern s32 m_reset;
#pragma push
#pragma opt_propagation off
/* Reads `size` bytes from the open file handle into `dest`: memory-card handles go to MemCard_Read, disc files are read through DVD (via an aligned bounce buffer for small reads), pumping the reset/render loop while waiting when not in a thread. Returns the DVD result, 1 for an empty read, 0 on an out-of-range read. */
u32 File_Read(s32 handle, s32 size, void *dest)
{
    s32 cur;
    s8 idx;
    s32 *pos;
    void *rawBuf;
    s32 buf;
    s32 len;
    s32 status;
    s32 result;
    s8 slot;
    u64 t;
    char msg[0x108];

    slot = (s8)((handle >> 16) & 0xFF);
    if (slot >= 0xB) {
        return MemCard_Read__FUllPv((void *)(s32)slot);
    }
    if (size == 0) {
        return 1;
    }
    idx = (s8)(u8)handle;
    /* pos walks the slot as words: [5] = position, then [-2] from there = size */
    pos = (s32 *)&g_files[idx];
    cur = pos[5];

    pos += 5;
    if (size + cur <= pos[-2]) {
        if (size < 0xC800) {
            len = (size + 0x1F) & ~0x1F;
            rawBuf = (void *)Allocate(len + 0x40, 0, "");
            buf = ((s32)rawBuf + 0x1F) & ~0x1F;
            if (isInThread()) {
                result = DVDReadPrio(((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile, (void *)buf, len, *pos, 2);
            } else {
                result = DVDReadAsyncPrio(((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile, (void *)buf, len, *pos, 0, 2);
                do {
                    status = DVDGetDriveStatus();
                    m_cd_drive_status = status;
                    switch (status) {
                    case -1:
                    case 4:
                    case 5:
                    case 6:
                    case 11:
                        shithack = 1;
                        Render_BeginScene();
                        Render_EndScene();
                        Render_FlipBuffers();
                        break;
                    }
                    if (OSGetResetButtonState() != 0) {
                        m_reset = 1;
                    }
                    if (shithack != 0 && m_reset != 0 && OSGetResetButtonState() == 0) {
                        VISetBlack(1);
                        VIWaitForRetrace();
                        VIFlush();
                        VIWaitForRetrace();
                        VIFlush();
                        VIWaitForRetrace();
                        t = OSGetTime() - g_resetTicks;
                        if ((s64)__div2i(t, (u32)(*(u32 *)0x800000F8) >> 2) < 8) {
                            OSResetSystem(1, 0, 0);
                        } else {
                            OSResetSystem(0, 0, 0);
                        }
                    }
                } while (m_cd_drive_status != 0);
            }
            memcpy(dest, (void *)buf, size);
            Deallocate(rawBuf);
            *pos += size;
        } else {
            if (isInThread()) {
                result = DVDReadPrio(((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile, dest, (size + 0x1F) & ~0x1F, *pos, 2);
            } else {
                result = DVDReadAsyncPrio(((FileEntry *)(g_filedata_PC + idx * sizeof(FileEntry)))->dvdFile, dest, (size + 0x1F) & ~0x1F, *pos, 0, 2);
                do {
                    status = DVDGetDriveStatus();
                    m_cd_drive_status = status;
                    switch (status) {
                    case -1:
                    case 4:
                    case 5:
                    case 6:
                    case 11:
                        shithack = 1;
                        Render_BeginScene();
                        Render_EndScene();
                        Render_FlipBuffers();
                        break;
                    }
                    if (OSGetResetButtonState() != 0) {
                        m_reset = 1;
                    }
                    if (shithack != 0 && m_reset != 0 && OSGetResetButtonState() == 0) {
                        VISetBlack(1);
                        VIWaitForRetrace();
                        VIFlush();
                        VIWaitForRetrace();
                        VIFlush();
                        VIWaitForRetrace();
                        t = OSGetTime() - g_resetTicks;
                        if ((s64)__div2i(t, (u32)(*(u32 *)0x800000F8) >> 2) < 8) {
                            OSResetSystem(1, 0, 0);
                        } else {
                            OSResetSystem(0, 0, 0);
                        }
                    }
                } while (m_cd_drive_status != 0);
            }
            *pos += size;
        }
    } else {
        sprintf(msg, (char *)s_fileErrorMsg, (u8 *)g_filedata_PC + idx * sizeof(FileEntry) + 4);
        return 0;
    }
    return result;
}
#pragma pop
/* Writes to a file handle; the device id is in bits 16-23 of the handle, and only memory-card devices (id >= 0xB) are supported. Returns 0 otherwise. */
s32 File_Write(u32 handle, s32 size, void *buffer) {
    s8 device;

    device = (s8) ((handle >> 16) & 0xFF);
    if (device >= 0xB) {
        return MemCard_Write__FUllPv(device, size, buffer);
    }
    return 0;
}

/* Deletes a memory card file: mounts the card (slot = channel - 0xB), deletes the file
   and unmounts. Returns 1 on success, 0 on failure. */
int File_Delete(int channel, int fileNo) {
    extern s32 CARDMount(s32, void *, void *);
    extern int CARDDelete(int, int);
    extern int CARDUnmount(int);
    int slot = channel - 0xB;
    int result;
    if (CARDMount(slot, CardWorkArea, 0) != 0) {
        result = 0;
    } else if (CARDDelete(slot, fileNo) == 0) {
        CARDUnmount(slot);
        result = 1;
    } else {
        CARDUnmount(slot);
        result = 0;
    }
    return result;
}

s32 CARDProbeEx(s32, s32 *, s32 *);
s32 CARDCheck(s32);
s32 CARDClose(void *);
s32 CARDFreeBlocks(s32, s32 *, s32 *);
s32 CARDGetEncoding(s32, u16 *);
/* Checks whether a memory card slot (device 0xB/0xC) is usable for saving; returns 1 if ok, 3 on error (error code stored in m_memcardstatus). Devices 0/1 are always ok/ok-if-1. */
s32 FileManager_GetDeviceStatus(void *msg) {
    s32 fileInfo[5];
    s32 memSize;
    s32 sectorSize;
    s32 freeBlocks;
    s32 freeFiles;
    u16 encoding;
    s32 result;
    u32 device = (u32) msg;

    if (device == 0xB || device == 0xC) {
        result = CARDProbeEx(device - 0xB, &memSize, &sectorSize);
        if (result != 0) {
            (&m_memcardstatus[device])[-11] = result;
            return 3;
        }
        if (sectorSize != 0x2000) {
            (&m_memcardstatus[device])[-11] = -0x64;
            return 3;
        }
        result = CARDMount(device - 0xB, CardWorkArea, 0);
        if (result == -6) {
            s32 *status = (s32 *)&m_memcardstatus[device];
            result = *(status -= 11) != -5 ? CARDCheck(device - 0xB) : *status;
        }
        (&m_memcardstatus[device])[-11] = result;
        if (result != 0) {
            return 3;
        }
        CARDGetEncoding(device - 0xB, &encoding);
        if (encoding != 0) {
            (&m_memcardstatus[device])[-11] = -0xD;
            CARDUnmount(device - 0xB);
            return 3;
        }
        CARDFreeBlocks(device - 0xB, &freeBlocks, &freeFiles);
        result = CARDOpen(device - 0xB, APP_INFO(APP_INFO_CARD_FILE), fileInfo);
        if (result == 0) {
            CARDClose(fileInfo);
        }
        CARDUnmount(device - 0xB);
        if (result == -4 && (freeBlocks == 0 || freeFiles == 0)) {
            (&m_memcardstatus[device])[-11] = -9;
            return 3;
        }
        return 1;
    }
    if (device == 0) {
        return 1;
    }
    return device == 1;
}

s32 MemCard_Open__FUlPCScUlPl(s32 slot, const char *name, u32 flags, s32 *blockSize) {
    s32 card;
    s32 status;
    u8 *fileInfo;
    u32 *blockOut;
    char *msg;
    const char *fname;
    int chan; /* separate int copy of the card number (permuter-found): gives the original scheduling */
    u32 mode;

    fname = name;
    mode = flags;
    msg = (char *)s_fileErrorMsg;
    chan = slot - 0xB;
    if ((u32)FileManager_GetDeviceStatus((void *)slot) == 3) {
        return 0;
    }
    card = chan;
    m_memcardstatus[card] = CARDMount(card, CardWorkArea, 0);
    OSReport(msg + 0x38);
    status = m_memcardstatus[card];
    if (status < 0) {
        OSReport(msg + 0x44, status);
        return 0;
    }
    blockOut = (u32 *)&memCardBlockSize + card;
    CARDGetSectorSize(card, blockOut);
    fileInfo = memCardfileInfo + card * 0x14;
    m_memcardstatus[card] = CARDOpen(card, (void *)fname, fileInfo);
    status = m_memcardstatus[card];
    if (status == 0) {
        return 1;
    }
    if (status == -4 && (mode & 1)) {
        m_memcardstatus[card] = CARDCreate(card, (void *)fname, *blockOut, fileInfo);
        if ((s32)m_memcardstatus[card] < 0) {
            m_memcardstatus[card] = CARDUnmount(card);
            OSReport(msg + 0x44, m_memcardstatus[card]);
            return 0;
        }
        OSReport(msg + 0x54);
    } else {
        m_memcardstatus[card] = CARDUnmount(card);
        return 0;
    }
    return 1;
}
void MemCard_Close__Fl(int channelId) {
    extern int CARDClose(void *, int);
    extern int CARDUnmount(int);
    extern void OSReport(const char *, ...);
    int chan = channelId - 0xB;
    int offset = chan * 0x14;
    /* Closes the card file for the channel, unmounts the card, and logs it. */
    m_memcardstatus[chan] = CARDClose(memCardfileInfo + offset, offset);
    m_memcardstatus[chan] = CARDUnmount(chan);
    OSReport(str_CARDClose);
}

/* Reads the save file from the memory card in the given device (0xB/0xC = slot 0/1) into a sector-aligned buffer, then copies `size` bytes of payload (past the 0x840-byte header) to `dest`. Returns `size`. */
int MemCard_Read__FUllPv(u32 device, s32 size, void *dest) {
    s32 slot;
    u8 buf[0x2000] __attribute__((aligned(32)));

    slot = (s32) device - 0xB;
    m_memcardstatus[slot] = CARDRead(memCardfileInfo + slot * 0x14, buf, memCardBlockSize[slot], 0);
    memcpy(dest, buf + 0x840, size);
    return size;
}

static u8 rawData[2052];
/* Writes a save file (comment block, icon data, then payload) to the memory card in the given slot; returns 1 on success, 0 on failure. */
s32 MemCard_Write__FUllPv(u32 slotId, s32 dataSize, void *data) {
    s32 slot;
    MCStat stat;
    u8 buf[0x2000] __attribute__((aligned(32)));
    u8 *msg;
    slot = (s32)slotId - 0xB;
    msg = (u8 *)s_fileErrorMsg;
    memset(buf, 0, 0x40);
    sprintf(buf, msg + 0x6C);
    sprintf(buf + 0x20, msg + 0x88);
    memcpy(buf + 0x40, rawData, 0x800);
    memcpy(buf + 0x840, data, dataSize);
    m_memcardstatus[slot] = CARDWrite(memCardfileInfo + slot * 0x14, buf, memCardBlockSize[slot], 0);
    if ((s32)m_memcardstatus[slot] < 0) {
        if ((s32)m_memcardstatus[slot] == -5) CARDDelete(slot, APP_INFO(APP_INFO_CARD_FILE));
        m_memcardstatus[slot] = CARDUnmount(slot);
        OSReport((char *)msg + 0x44, m_memcardstatus[slot]);
        return 0;
    }
    OSReport((char *)msg + 0x94);
    m_memcardstatus[slot] = CARDGetStatus(slot, ((MemCardFileInfo *)(memCardfileInfo + 4))[slot].chan, &stat);
    stat.commentAddr = 0;
    stat.bannerFormat = (u8)((stat.bannerFormat & ~3) | 0);
    stat.iconAddr = 0x40;
    stat.bannerFormat = (u8)((stat.bannerFormat & ~4) | 0);
    stat.iconFormat = (u16)((stat.iconFormat & ~3) | 2);
    stat.iconSpeed = (u16)((stat.iconSpeed & ~3) | 3);
    stat.iconSpeed = (u16)((stat.iconSpeed & ~0xC) | 0);
    m_memcardstatus[slot] = CARDSetStatus(slot, ((MemCardFileInfo *)(memCardfileInfo + 4))[slot].chan, (s32)&stat);
    return 1;
}

/* Opens the "bsfile" DVD file once and resets the lid handler's timer. */
void LidHandler_Init(void) {
    if ((u32) m_isopen == 0U) {
        DVDOpen((void *)&s_bsfile, &m_fileInfo);
    }
    m_isopen = 1U;
    m_curtime = 0;
}

/* Every 500 ms, if the DVD drive is idle, issues a small test read to detect the disc lid being opened. */
void LidHandler_Heartbeat(void) {
    m_curtime = m_curtime + g_iDeltaTimeMS;
    if (m_curtime > 0x1F4U && DVDGetCommandBlockStatus(&m_fileInfo) == 0) {
        DVDReadAsyncPrio(&m_fileInfo, cd_test_block, 0x20, 0, 0, 2);
        m_curtime = 0;
    }
}

/* Defined after the code so they follow the switch table and the "" literal, as in the original. */
/* Memory card banner and icon image (extracted from the DOL at build time, config.yml extract). */
static u8 rawData[2052] = {
#include "FileManager/rawData.inc"
};
