/* File manager: slot table, app info and checksums. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

typedef struct MCStat { char fileName[32]; u32 length; u32 time; u8 gameName[4]; u8 company[2]; u8 bannerFormat; u8 pad2f; u32 iconAddr; u16 iconFormat; u16 iconSpeed; u32 commentAddr; u8 rest[0x44]; } MCStat;
extern u8 g_appInfo[];
/* g_appInfo: five 0x40-byte game info strings; string 3 is the memory card file name. */
#define APP_INFO_SIZE 0x40
#define APP_INFO(i) ((char *)g_appInfo + (i) * APP_INFO_SIZE)
#define APP_INFO_CARD_FILE 3
typedef struct MemCardFileInfo {
    s32 chan;
    s32 fileNo;
    s32 offset;
    s32 length;
    u16 iBlock;
    u16 pad;
} MemCardFileInfo;
s32 CARDOpen(s32, void *, void *);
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
extern u8 g_filedata_PC[];

/* .bss and .sbss come out in reverse declaration order. */
s32 g_gameLanguage; /* GameSettings language index, read by the font manager */
u8 g_appInfo[5 * APP_INFO_SIZE];

void File_Close();
void FileManager_Release(void);

/* Compiler settings this file was built with. */
#pragma pool_data off
#pragma use_lmw_stmw on

/* Initializes the file manager: marks the four slots unused and clears the five app-info entries (0x40 bytes apart). */
s32 FileManager_Create(void) {
    HWSlot *files = g_files;
    u8 *appInfo = g_appInfo;

    files[0].state = -1;
    files[1].state = -1;
    files[2].state = -1;
    files[3].state = -1;
    appInfo[0 * APP_INFO_SIZE] = 0;
    appInfo[1 * APP_INFO_SIZE] = 0;
    appInfo[2 * APP_INFO_SIZE] = 0;
    appInfo[3 * APP_INFO_SIZE] = 0;
    appInfo[4 * APP_INFO_SIZE] = 0;
    return 1;
}

/* Destroys the file manager by releasing its resources. */
void FileManager_Destroy(void) {
    FileManager_Release();
}

/* Closes every open file slot (slots whose handle byte is not -1). */
void FileManager_Release(void) {
    s16 slot;

    for (slot = 0; slot < 4; slot++) {
        if ((s8)g_files[slot].state != -1) {
            File_Close(slot | ((*(s32 *)&g_files[slot] << 16) | ((s8)g_files[slot].state << 8)));
        }
    }
}

// Stores the five game info strings in g_appInfo, one 0x40-byte slot each.
// Slot 3 (0xC0) is the memory card file name passed to CARDOpen.
void FileManager_SetAppInfo(char *gameInfo0, char *gameInfo1, char *gameInfo2, char *gameInfo3, char *gameInfo4) {
    strcpy(APP_INFO(0), gameInfo0);
    strcpy(APP_INFO(1), gameInfo1);
    strcpy(APP_INFO(2), gameInfo2);
    strcpy(APP_INFO(3), gameInfo3);
    strcpy(APP_INFO(4), gameInfo4);
}
/* Checksum of a save-data buffer: the sum of every byte plus one. */
s32 FileManager_GetChecksum(u32 size, u8 *data) {
    u32 i;
    s32 sum = 0;

    for (i = 0; i < size; i++) {
        sum += data[i] + 1;
    }
    return sum;
}

