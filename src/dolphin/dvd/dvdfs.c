/* Dolphin SDK DVD library: the FST (file system table) lookups, directory reads and file reads. */

#include "common.h"

/* The first part was built with the compiler state left over from the earlier SDK files in its link
   group; the rest of the file was built with the default state, hence the push/pop. */
#pragma push
#pragma optimization_level 1

extern u32 currentDirectory;
extern u32 __DVDLongFileNameFlag;
extern s32 FstStart_803C72F4;
typedef struct FSTEntryLocal { u32 nameOff; u32 start; u32 len; } FSTEntryLocal;
extern s32 FstStringStart_803C72F8;
extern char sDVDConvertEntrynumToPathMsg[];
extern s32 sDvdfsFileName;
extern char sDVDReadAsyncRangeMsg[];
void OSPanic(void *file, s32 line, void *msg, ...);
static void cbForReadAsync();
s32 DVDReadAbsAsyncPrio();
void OSReport(const char *, ...);

/* Initializes the DVD filesystem: reads the FST pointer from the boot info block at 0x80000000 and caches the FST start, entry count and string table start. */
void __DVDFSInit(void) {
    extern struct { u8 pad[0x38]; u32 *FSTLocation; } *BootInfo_803C72F0;
    extern u32 MaxEntryNum_803C72FC;
    struct { u8 pad[0x38]; u32 *FSTLocation; } *bootInfo;
    u32 *fst;

    bootInfo = (void *)0x80000000;
    BootInfo_803C72F0 = (void *)bootInfo;
    FstStart_803C72F4 = (s32)bootInfo->FSTLocation;
    fst = (u32 *)FstStart_803C72F4;
    if (fst != 0) {
        /* root entry's length field holds the total entry count; names follow the 12-byte entries */
        MaxEntryNum_803C72FC = fst[2];
        FstStringStart_803C72F8 = (s32)((u8 *)fst + MaxEntryNum_803C72FC * 12);
    }
}

extern int tolower(int);
static inline BOOL FstIsDir(u32 i) {
    return ((((FSTEntryLocal *)FstStart_803C72F4)[i].nameOff & 0xff000000) == 0) ? FALSE : TRUE;
}
static inline char *FstName(u32 i) {
    return (char *)(FstStringStart_803C72F8 + (((FSTEntryLocal *)FstStart_803C72F4)[i].nameOff & 0x00ffffff));
}
static inline BOOL FstIsSame(const char *path, const char *name) {
    while (*name != '\0') {
        if (tolower(*name++) != tolower(*path++)) {
            return FALSE;
        }
    }
    if (*path == '/' || *path == '\0') {
        return TRUE;
    }
    return FALSE;
}
#pragma push
#pragma optimization_level 4
u32 DVDConvertPathToEntrynum(char *pathPtr) {
    extern int tolower(int);
    const char *ptr;
    char *stringPtr;
    BOOL isDir;
    u32 length;
    u32 dirLookAt;
    u32 i;
    const char *origPathPtr = pathPtr;
    const char *extentionStart;
    BOOL illegal;
    BOOL extention;

    dirLookAt = currentDirectory;

    while (1) {
        if (*pathPtr == '\0') {
            return dirLookAt;
        } else if (*pathPtr == '/') {
            dirLookAt = 0;
            pathPtr++;
            continue;
        } else if (*pathPtr == '.') {
            if (*(pathPtr + 1) == '.') {
                if (*(pathPtr + 2) == '/') {
                    dirLookAt = ((FSTEntryLocal *)FstStart_803C72F4)[dirLookAt].start;
                    pathPtr += 3;
                    continue;
                } else if (*(pathPtr + 2) == '\0') {
                    return ((FSTEntryLocal *)FstStart_803C72F4)[dirLookAt].start;
                }
            } else if (*(pathPtr + 1) == '/') {
                pathPtr += 2;
                continue;
            } else if (*(pathPtr + 1) == '\0') {
                return dirLookAt;
            }
        }

        if (__DVDLongFileNameFlag == 0) {
            extention = FALSE;
            illegal = FALSE;

            for (ptr = pathPtr; (*ptr != '\0') && (*ptr != '/'); ptr++) {
                if (*ptr == '.') {
                    if ((ptr - pathPtr > 8) || (extention == TRUE)) {
                        illegal = TRUE;
                        break;
                    }
                    extentionStart = ptr + 1;
                    extention = TRUE;
                } else if (*ptr == ' ') {
                    illegal = TRUE;
                }
            }

            if ((extention == TRUE) && (ptr - extentionStart > 3)) {
                illegal = TRUE;
            }

            if (illegal) {
                OSPanic(&sDvdfsFileName, 0x178, &sDVDConvertEntrynumToPathMsg, origPathPtr);
            }
        } else {
            for (ptr = pathPtr; (*ptr != '\0') && (*ptr != '/'); ptr++)
                ;
        }

        isDir = (*ptr == '\0') ? FALSE : TRUE;
        length = (u32)(ptr - pathPtr);

        for (i = dirLookAt + 1; i < ((FSTEntryLocal *)FstStart_803C72F4)[dirLookAt].len;
             i = ((((FSTEntryLocal *)FstStart_803C72F4)[i].nameOff & 0xff000000) == 0 ? FALSE : TRUE) ? ((FSTEntryLocal *)FstStart_803C72F4)[i].len : (i + 1)) {
            if (((((FSTEntryLocal *)FstStart_803C72F4)[i].nameOff & 0xff000000) == 0 ? FALSE : TRUE) == FALSE && isDir == TRUE) {
                continue;
            }

            stringPtr = (char *)(FstStringStart_803C72F8 + (((FSTEntryLocal *)FstStart_803C72F4)[i].nameOff & 0x00ffffff));

            {
                const char *p1 = pathPtr;
                const char *p2 = stringPtr;
                BOOL same;
                while (*p2 != '\0') {
                    if (tolower(*p2++) != tolower(*p1++)) {
                        same = FALSE;
                        goto done;
                    }
                }
                if (*p1 == '/' || *p1 == '\0') {
                    same = TRUE;
                } else {
                    same = FALSE;
                }
            done:
                if (same == TRUE) {
                    goto next_hier;
                }
            }
        }

        return 0xffffffff;

    next_hier:
        if (!isDir) {
            return i;
        }

        dirLookAt = i;
        pathPtr += length + 1;
    }
}
#pragma pop
s32 DVDOpen(char *fileName, DVDFileInfo *fileInfo) {
    extern char sDVDOpenNotFoundMsg[];
    char dir[128];
    s32 entry;
    s32 off;
    s32 isDir;
    entry = DVDConvertPathToEntrynum(fileName);
    if (entry < 0) {
        DVDGetCurrentDir(dir, 0x80);
        OSReport(sDVDOpenNotFoundMsg, fileName, dir);
        return 0;
    }
    off = entry * 12;
    if ((*(u32 *)(FstStart_803C72F4 + off) & 0xFF000000) == 0) isDir = 0;
    else isDir = 1;
    if (isDir != 0) return 0;
    fileInfo->startAddr = ((u32 *)(FstStart_803C72F4 + off))[1];
    fileInfo->length = ((u32 *)(FstStart_803C72F4 + off))[2];
    fileInfo->callback = 0;
    fileInfo->cb.state = 0;
    return 1;
}

/* Closes a DVD file by cancelling any pending command on it. Always returns TRUE. */
s32 DVDClose(s32 *fileInfo) {
    DVDCancel(fileInfo);
    return 1;
}

static inline u32 myStrncpy(char *dest, char *src, u32 maxlen) {
    u32 i = maxlen;

    while ((i > 0) && (*src != 0)) {
        *dest++ = *src++;
        i--;
    }
    return maxlen - i;
}

static u32 entryToPath(u32 entry, char *path, u32 maxlen) {
    char *name;
    char *name2;
    u32 loc;
    u32 parent;
    u32 n;
    u32 i;
    char *src;
    char *dst;

    if (entry == 0) {
        return 0;
    }
    name = (char *)(FstStringStart_803C72F8 + (*(u32 *)(FstStart_803C72F4 + entry * 12) & 0xFFFFFF));
    parent = *(u32 *)(FstStart_803C72F4 + entry * 12 + 4);
    if (parent == 0) {
        loc = 0;
    } else {
        name2 = (char *)(FstStringStart_803C72F8 + (*(u32 *)(FstStart_803C72F4 + parent * 12) & 0xFFFFFF));
        loc = entryToPath(*(u32 *)(FstStart_803C72F4 + parent * 12 + 4), path, maxlen);
        if (loc != maxlen) {
            path[loc++] = '/';
            n = maxlen - loc;
            i = n;
            dst = path + loc;
            src = name2;
            while (i != 0 && *src != 0) {
                *dst++ = *src++;
                i--;
            }
            loc += n - i;
        }
    }
    if (loc == maxlen) {
        return loc;
    }
    path[loc++] = '/';
    n = maxlen - loc;
    i = n;
    dst = path + loc;
    src = name;
    while (i != 0 && *src != 0) {
        *dst++ = *src++;
        i--;
    }
    loc += n - i;
    return loc;
}

static inline BOOL DVDConvertEntrynumToPath(u32 entrynum, char *path, u32 maxlen) {
    u32 loc;
    loc = entryToPath(entrynum, path, maxlen);
    if (loc == maxlen) {
        path[maxlen - 1] = '\0';
        return FALSE;
    }
    if (((((u32 *)FstStart_803C72F4)[entrynum * 3] & 0xFF000000) == 0) ? FALSE : TRUE) {
        if (loc == maxlen - 1) {
            path[loc] = '\0';
            return FALSE;
        }
        path[loc++] = '/';
    }
    path[loc] = '\0';
    return TRUE;
}

#pragma optimization_level 4
/* Writes the path of the current DVD directory into path (at most maxlen bytes). */
BOOL DVDGetCurrentDir(char *path, u32 maxlen) {
    u32 currentDir = currentDirectory;
    return DVDConvertEntrynumToPath(currentDir, path, maxlen);
}

/* Starts an async read of [offset, offset + length) of a DVD file into addr. The range must lie inside the file (the end may be up to 0x20 bytes past its length, as sizes are padded to 32); the file's callback is called when the read completes. */
s32 DVDReadAsyncPrio(DVDFileInfo *fileInfo, s32 addr, s32 length, s32 offset, s32 callback, s32 prio) {
    s32 end;
    if (!((0 <= offset) && ((u32)offset < fileInfo->length))) {
        OSPanic(&sDvdfsFileName, 0x2E3, sDVDReadAsyncRangeMsg);
    }
    end = offset + length;
    if (!((0 <= end) && ((u32)end < fileInfo->length + 0x20))) {
        OSPanic(&sDvdfsFileName, 0x2E9, sDVDReadAsyncRangeMsg);
    }
    fileInfo->callback = (void (*)(s32, DVDFileInfo *))callback;
    DVDReadAbsAsyncPrio(fileInfo, addr, length, (s32)(fileInfo->startAddr + offset), cbForReadAsync, prio);
    return 1;
}

#pragma pop


void OSRestoreInterrupts();
extern u8 sDVDReadRangeMsg[];
static void cbForReadSync(void);
void OSWakeupThread(void *);
void OSSleepThread(void *);
extern u32 __DVDThreadQueue[2];
BOOL OSDisableInterrupts(void);

/* DVD read completion callback: forwards to the callback stored in the DVDFileInfo, if any. */
static void cbForReadAsync(s32 result, DVDFileInfo *fileInfo) {
    if (fileInfo->callback != NULL) {
        fileInfo->callback(result, fileInfo);
    }
}

/* Synchronously reads length bytes from a DVD file at the given offset and priority,
 * blocking the current thread until the transfer completes, fails, or is canceled. */
s32 DVDReadPrio(u8 *fileInfo, s32 addr, s32 length, s32 offset, s32 prio) {
    s32 result;
    u8 *block;
    s32 state;
    s32 enabled;
    s32 retVal;

    /* sDvdfsFileName = "dvdfs.c", sDVDReadRangeMsg = "DVDRead(): specified area is out of the file  " */
    if (!((0 <= offset) && ((u32)offset < ((DVDFileInfo *)fileInfo)->length))) {
        OSPanic((char *)&sDvdfsFileName, 809, (char *)sDVDReadRangeMsg);
    }
    if (!((0 <= offset + length) && ((u32)(offset + length) < ((DVDFileInfo *)fileInfo)->length + 0x20))) {
        OSPanic((char *)&sDvdfsFileName, 815, (char *)sDVDReadRangeMsg);
    }
    block = fileInfo;
    result = DVDReadAbsAsyncPrio(block, addr, length, (s32)(((DVDFileInfo *)fileInfo)->startAddr + offset), (s32)cbForReadSync, prio);
    if (result == 0) {
        return -1;
    }
    enabled = OSDisableInterrupts();
    for (;;) {
        state = ((DVDCommandBlock *)block)->state;
        if (state == 0) { /* DVD_STATE_END */
            retVal = ((DVDCommandBlock *)block)->transferredSize;
            break;
        }
        if (state == -1) { /* DVD_STATE_FATAL_ERROR */
            retVal = -1;
            break;
        }
        if (state == 10) { /* DVD_STATE_CANCELED */
            retVal = -3;
            break;
        }
        OSSleepThread(__DVDThreadQueue);
    }
    OSRestoreInterrupts(enabled);
    return retVal;
}

/* DVD read completion callback: wakes the thread blocked in the synchronous read. */
static void cbForReadSync(void) {
    OSWakeupThread(&__DVDThreadQueue);
}
