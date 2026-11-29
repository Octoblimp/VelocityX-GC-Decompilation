#include <dolphin/card.h>
#include <dolphin/dvd.h>
#include <dolphin/os.h>
#include <dolphin/pad.h>
#include <dolphin/vi.h>

/* GameCube heap and memory helpers. */

/* This file was built with read-only string literals and with register save/restore
   done by lmw/stmw. */
#pragma readonly_strings on
#pragma use_lmw_stmw on

void Dprintf(const char *fmt, ...);
void *memcpy(void *dst, const void *src, u32 n);
void *memset(void *dst, int c, u32 n);

void *Allocate(u32 size, s32 alignment, const char *tag) {
    void *block;

    if (size == 0) {
        return NULL;
    }
    block = OSAllocFromHeap(__OSCurrHeap, size);
    if (block == NULL) {
        Dprintf("ALLOCATE ERROR Could not allocate the requested memory, going to crash!!\n");
    }
    return block;
}

void Deallocate(void *block) {
    if (block != NULL) {
        OSFreeToHeap(__OSCurrHeap, block);
    }
}

void MemCpy32(void *dst, const void *src, u32 size) {
    memcpy(dst, src, size);
}

void MemClr32(void *dst, u32 size) {
    memset(dst, 0, size);
}

void HeapDump(void) {
}
