/* Dolphin SDK AXFX library: the effect memory allocator hooks. */

#include "common.h"

typedef void *(*AXFXAlloc)(u32);
typedef void (*AXFXFree)(void *);

extern s32 __OSCurrHeap;
void *OSAllocFromHeap(s32 heap, u32 size);
void OSFreeToHeap(s32 heap, void *ptr);

/* Default hooks: the current OS heap. */
static void *__AXFXAllocFunction(u32 size) {
    return OSAllocFromHeap(__OSCurrHeap, size);
}

static void __AXFXFreeFunction(void *ptr) {
    OSFreeToHeap(__OSCurrHeap, ptr);
}

AXFXAlloc __AXFXAlloc = __AXFXAllocFunction;
AXFXFree __AXFXFree = __AXFXFreeFunction;
