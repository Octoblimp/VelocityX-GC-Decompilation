#ifndef DOLPHIN_OS_OSMUTEX_H
#define DOLPHIN_OS_OSMUTEX_H

/* Recursive mutexes (the parts of the SDK's OSMutex.h used here). OSMutex is declared in <dolphin/os.h>. */

#include <dolphin/os.h>

typedef struct OSMutexLink {
    OSMutex *next;
    OSMutex *prev;
} OSMutexLink;

struct OSMutex {
    OSThreadQueue queue; /* 0x00: threads waiting for it */
    OSThread *thread;    /* 0x08: the owner, NULL while free */
    s32 count;           /* 0x0C: lock depth */
    OSMutexLink link;    /* 0x10: in the owner's queueMutex */
};

void __OSUnlockAllMutex(OSThread *thread);

#endif
