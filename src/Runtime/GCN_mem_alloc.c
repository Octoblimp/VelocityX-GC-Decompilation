/* malloc's system hooks on GameCube: allocate and free through the OS heap
 * (GCN_mem_alloc.c in the original runtime). */

#include "common.h"

extern s32 __OSCurrHeap;
const char sNoHeapAvailableMsg[] = "GCN_Mem_Alloc.c : InitDefaultHeap. No Heap Available\n";
const char sInitDefaultHeapMsg[] = "Metrowerks CW runtime library initializing default heap\n";

void *OSGetArenaLo(void);
void *OSGetArenaHi(void);
void OSSetArenaLo(void *);
void OSReport(const char *, ...);
void *OSInitAlloc(void *, void *, s32);
void OSCreateHeap(u32, u32);
void OSSetCurrentHeap(void);
void OSFreeToHeap(s32, s32);
int OSAllocFromHeap();

/* Frees a block back to the current heap. On the first use, when no heap exists
 * yet, it reports the init to the console and creates the default heap from the
 * free arena (aligned to 32 bytes) before freeing. */
void __sys_free(s32 block) {
    u32 arenaLo;
    u32 arenaHi;

    if (__OSCurrHeap == -1) {
        OSReport(sNoHeapAvailableMsg);
        OSReport(sInitDefaultHeapMsg);
        arenaLo = (u32)OSGetArenaLo();
        arenaHi = (0, (u32)OSGetArenaHi());
        arenaLo = (u32)OSInitAlloc((void *)arenaLo, (void *)arenaHi, 1);
        OSSetArenaLo((void *)arenaLo);
        arenaLo = (arenaLo + 0x1F) & ~0x1F;
        arenaHi = arenaHi & ~0x1F;
        OSCreateHeap(arenaLo, arenaHi);
        OSSetCurrentHeap();
        OSSetArenaLo((void *)arenaHi);
    }
    OSFreeToHeap(__OSCurrHeap, block);
}

/* Allocates a block of the given size from the current heap, creating the default
 * heap first in the same way as __sys_free. */
void *__sys_alloc(u32 size) {
    u32 arenaLo;
    u32 arenaHi;

    if (__OSCurrHeap == -1) {
        OSReport(sNoHeapAvailableMsg);
        OSReport(sInitDefaultHeapMsg);
        arenaLo = (u32)OSGetArenaLo();
        arenaHi = (0, (u32)OSGetArenaHi());
        arenaLo = (u32)OSInitAlloc((void *)arenaLo, (void *)arenaHi, 1);
        OSSetArenaLo((void *)arenaLo);
        arenaLo = (arenaLo + 0x1F) & ~0x1F;
        arenaHi = arenaHi & ~0x1F;
        OSCreateHeap(arenaLo, arenaHi);
        OSSetCurrentHeap();
        OSSetArenaLo((void *)arenaHi);
    }
    return (void *)OSAllocFromHeap(__OSCurrHeap, size);
}
