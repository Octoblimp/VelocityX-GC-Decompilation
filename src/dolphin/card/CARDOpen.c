/* Dolphin SDK CARD library: file lookup, access checks, open and close. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

extern u8 __CARDDiskNone[];
s32 __CARDGetControlBlock();
s32 __CARDGetDirBlock(void *card);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);

/* Compares a NUL-terminated name against the 32-byte file name stored in a CARD directory entry. */
s32 __CARDCompareFileName(u8 *dirEntry, char *fileName)
{
  char *entryName = ((char *) dirEntry) + 8;
  char c1;
  char c0;
  s32 count = 32;

  goto start;
  for (;;)
  {
    c0 = *(entryName++);
    c1 = *(fileName++);
    if (c0 != c1)
    {
      return 0;
    }
    if (c1 == 0)
    {
      return 1;
    }
    start:
    if ((--count) < 0)
    {
      break;
    }
  }

  if ((*fileName) == 0)
  {
    return 1;
  }
  return 0;
}

static inline s32 CARDOpen_GetFileNo(CARDControl *card, char *fileName, s32 *pfileNo) {
    u8 *dir;
    u8 *ent;
    s32 fileNo;
    u8 *diskID;
    s32 access;

    if (card->attached == 0) {
        return -3;
    }
    dir = (u8 *)__CARDGetDirBlock(card);
    diskID = __CARDDiskNone;
    for (fileNo = 0; fileNo < 127; fileNo++, dir += 0x40) {
        ent = dir;
        if (ent[0] == 0xFF) {
            access = -4;
        } else if ((u8 *)card->diskID == diskID
                   || (memcmp(ent, (void *)card->diskID, 4) == 0
                       && memcmp(ent + 4, (u8 *)card->diskID + 4, 2) == 0)) {
            access = 0;
        } else {
            access = -10;
        }
        if (access >= 0 && __CARDCompareFileName(dir, fileName)) {
            *pfileNo = fileNo;
            return 0;
        }
    }
    return -4;
}

/* Checks that a directory entry may be accessed by the card's inserted disk:
 * -4 if the entry is unused (0xFF), 0 if the disk ID is unset or matches the entry's game name
 * and company code, -10 otherwise (permission denied). */
s32 __CARDAccess(void *cardPtr, u8 *dirEntry) {
    CARDControl *card = (CARDControl *)cardPtr;
    if (*dirEntry == 0xFF) {
        return -4;
    }
    if ((u8 *)card->diskID == __CARDDiskNone
        || (memcmp(dirEntry, (void *)card->diskID, 4) == 0
            && memcmp(dirEntry + 4, (u8 *)card->diskID + 4, 2) == 0)) {
        return 0;
    }
    return -10;
}

/* Checks a memory card directory entry: -4 (NOFILE) if the slot is unused (first byte 0xFF),
 * 0 if the file's permission byte has the public flag (0x04), else -10 (NOPERM). */
s32 __CARDIsPublic(u8 *dirEntry) {
    if (dirEntry[0] == 0xFF) {
        return -4;
    }
    if (dirEntry[0x34] & 4) {
        return 0;
    }
    return -10;
}
/* Start of a CARD directory entry (64 bytes): game id, then file name. */
typedef struct CARDDirNameEntry {
    u8 gameName[4];
    u8 company[2];
    u8 pad_06[2];
    char fileName[32];
    u8 pad_28[0x40 - 0x28];
} CARDDirNameEntry;
/* Looks up fileName in the memory card directory (only entries readable with the current disk ID);
   stores the entry's index in *pfileNo, returns 0 or a CARD error code (-3 no card, -4 not found). */
s32 __CARDGetFileNo(u8 *card, char *fileName, s32 *pfileNo) {
    CARDControl *callback = (CARDControl *)card;
    u8 *diskID;
    s32 result;
    s32 n;
    s32 same;
    char c;
    char *a;
    char *b;
    CARDDirNameEntry *dir;
    s32 fileNo;

    if (callback->attached == 0) {
        return -3;
    }
    dir = (CARDDirNameEntry *)__CARDGetDirBlock(card);
    diskID = (u8 *)__CARDDiskNone;
    for (fileNo = 0; fileNo < 127; fileNo++, dir++) {
        if (dir->gameName[0] == 0xFF) {
            result = -4;
        } else if ((u8 *)callback->diskID == diskID ||
                   (memcmp(dir->gameName, (u8 *)callback->diskID, 4) == 0 &&
                    memcmp(dir->company, (u8 *)callback->diskID + 4, 2) == 0)) {
            result = 0;
        } else {
            result = -10;
        }
        if (result < 0) {
            continue;
        }
        a = dir->fileName;
        b = fileName;
        n = 32;
        while (--n >= 0) {
            if (*a++ != (c = *b++)) {
                same = 0;
                goto done;
            }
            if (c == '\0') {
                same = 1;
                goto done;
            }
        }
        if (*b == '\0') {
            same = 1;
        } else {
            same = 0;
        }
done:
        if (same) {
            *pfileNo = fileNo;
            return 0;
        }
    }
    return -4;
}

/* Closes a memory card file: releases its control block and invalidates the channel handle. */
s32 CARDClose(s32 *chan) {
    CARDControl *card;
    s32 result = __CARDGetControlBlock(*chan, &card);

    if (result < 0) {
        return result;
    }
    *chan = -1;
    return __CARDPutControlBlock(card, 0);
}
/* Stub: reports that the given file is never open (returns FALSE). */
s32 __CARDIsOpened(CARDControl *card, s32 fileNo) {
    return 0;
}
