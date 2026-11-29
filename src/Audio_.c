#include "common.h"

s32 MAllocA_(s32);
s32 OSDisableInterrupts(void);
void OSRestoreInterrupts(s32);
void *memset(void *, s32, u32);
u32 HAllocA_(s32);
u32 MemCpyA_(u32, u32, u32);
s32 FreeA_(s32);
static void Audio_Update_(void);
void ARInit(s32, s32);
void ARQInit(void);
void AIInit(s32);
void AXInit(void);
void AISetDSPSampleRate(s32);
void AXRegisterCallback(void *);
void ARQPostRequest(void *, u32, u32, u32, u32, u32, u32, void *);
void PPCSync(void);
static void MemCpyDone(void);
extern s32 __OSCurrHeap;

/* .sbss is laid out in reverse definition order. */
static u32 g_heap;
static s32 g_size;
s32 g_silence;
static s32 g_free;
static s32 g_last;
static u32 g_arqWait;

typedef struct HeapPool {
    u32 cur;
    s32 remaining;
    s32 prev;
    s32 next;
} HeapPool;
static HeapPool g_memblk[255];

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma readonly_strings on
#pragma dont_inline on
#pragma pool_data off
#pragma use_lmw_stmw on

/* Initializes the audio hardware stack (ARAM, ARQ, AI, AX), sets the DSP sample rate and registers the per-frame audio callback. */
s8 Audio_Create_(void) {
    ARInit(0, 0);
    ARQInit();
    AIInit(0);
    AXInit();
    AISetDSPSampleRate(1);
    AXRegisterCallback(Audio_Update_);
    return 1;
}

#pragma push
#pragma optimization_level 1
/* Sets up the ARAM allocator: reserves a 0x800-byte silence buffer at the ARAM base,
   turns the rest into one free block plus a free list of empty block slots, and zero-fills the silence buffer. */
s32 Audio_Init_(void) {
    u32 i;
    s32 intState;
    s32 tmpBuf;

    ARQFlushQueue();
    g_silence = ARGetBaseAddress();
    g_heap = g_silence + 0x800;
    g_size = ARGetSize() - g_heap;
    g_memblk[0].cur = g_heap;
    g_memblk[0].remaining = g_size;
    g_memblk[0].prev = -1;
    g_memblk[0].next = -1;
    g_last = 0;
    g_memblk[1].remaining = 0;
    g_memblk[1].prev = -1;
    g_memblk[1].next = 2;
    g_free = 1;
    for (i = 2; i < 0xFF; i++) {
        g_memblk[i].remaining = 0;
        g_memblk[i].prev = i - 1;
        g_memblk[i].next = i + 1;
    }
    g_memblk[0xFE].next = -1;
    intState = OSDisableInterrupts();
    tmpBuf = OSAllocFromHeap(__OSCurrHeap, 0x800);
    OSRestoreInterrupts(intState);
    memset((void *)tmpBuf, 0, 0x800);
    MemCpyA_(g_silence, tmpBuf, 0x800);
    intState = OSDisableInterrupts();
    OSFreeToHeap(__OSCurrHeap, tmpBuf);
    OSRestoreInterrupts(intState);
    printf("Audio :: Initialized (%ik available RAM)\n", g_size >> 10);
    return 1;
}
#pragma pop
/* Shuts down the audio stack: AX mixer, audio interface, then the ARAM queue and ARAM. */
void Audio_Destroy_(void) {
    AXQuit();
    AIReset();
    ARQReset();
    ARReset();
}

/* Frame callback: runs one audio update tick (the argument is ignored by Audio_Update). */
static void Audio_Update_(void) {
    u32 pad[4];
    Audio_Update(0xD05);
}

#pragma optimization_level 1
/* Bump-allocates `size` bytes (rounded up to 32) from the end of the last ARAM block.
   Returns the heap base, or 0 if the last block is unusable or too small. */
u32 HAllocA_(s32 size) {
    size = (size + 0x1F) & ~0x1F;
    if (g_memblk[g_last].remaining < 0 || g_heap != g_memblk[g_last].cur || g_memblk[g_last].remaining < size) {
        return 0;
    }
    g_memblk[g_last].cur += size;
    g_memblk[g_last].remaining -= size;
    return g_heap;
}
/* First-fit allocator over the g_memblk free list: carves a 32-byte-aligned
   block off the end of the first free block that is big enough. Allocated
   blocks keep a negated size in `remaining`. Returns the address, or 0. */
s32 MAllocA_(s32 size) {
    register s32 blk;
    s32 nextFree;
    s32 newBlk;

    size = (size + 0x1F) & ~0x1F;
    for (blk = 0; blk != 0xFFFFFFFF; blk = g_memblk[blk].next) {
        if (g_memblk[blk].remaining >= size) {
            if (g_memblk[blk].remaining > size) {
                if (g_free == 0xFFFFFFFF) {
                    return 0;
                }
                newBlk = g_free;
                nextFree = g_memblk[newBlk].next;
                g_memblk[newBlk].cur = g_memblk[blk].cur;
                g_memblk[newBlk].remaining = g_memblk[blk].remaining - size;
                g_memblk[newBlk].prev = blk;
                g_memblk[newBlk].next = g_memblk[blk].next;
                g_free = nextFree;
                if (g_memblk[newBlk].next == 0xFFFFFFFF) {
                    g_last = newBlk;
                }
                g_memblk[blk].next = newBlk;
            }
            g_memblk[blk].cur += g_memblk[blk].remaining - size;
            g_memblk[blk].remaining = -size;
            return g_memblk[blk].cur;
        }
    }
    printf("Audio :: MAllocA_ - Insufficient ARAM  size: %i\n", size);
    return 0;
}
/* Frees the ARAM block starting at `addr`: marks it free and coalesces it with
   free neighbours; returns the freed size. Pointers into the top heap region
   are released by moving the last block back. */
s32 FreeA_(s32 addr) {
    u32 i;
    s32 freedSize;
    u32 nextIdx;
    u32 prevIdx;

    for (i = 0; i != 0xFFFFFFFF; i = g_memblk[i].next) {
        if ((u32)addr == g_memblk[i].cur) {
            freedSize = -g_memblk[i].remaining;
            g_memblk[i].remaining = freedSize;
            nextIdx = g_memblk[i].next;
            prevIdx = g_memblk[i].prev;
            if (nextIdx != 0xFFFFFFFF && g_memblk[nextIdx].remaining > 0) {
                g_memblk[i].cur = g_memblk[nextIdx].cur;
                g_memblk[i].remaining += g_memblk[nextIdx].remaining;
                g_memblk[i].next = g_memblk[nextIdx].next;
                g_memblk[g_memblk[i].next].prev = i;
                g_memblk[nextIdx].next = g_free;
                g_memblk[nextIdx].remaining = 0;
                g_free = nextIdx;
            }
            if (prevIdx != 0xFFFFFFFF && g_memblk[prevIdx].remaining > 0) {
                g_memblk[prevIdx].cur = g_memblk[i].cur;
                g_memblk[prevIdx].remaining += g_memblk[i].remaining;
                g_memblk[prevIdx].next = g_memblk[i].next;
                g_memblk[g_memblk[prevIdx].next].prev = prevIdx;
                g_memblk[i].next = g_free;
                g_memblk[i].remaining = 0;
                g_free = i;
                i = prevIdx;
            }
            if (g_memblk[i].next == 0xFFFFFFFF) {
                g_last = i;
            }
            return freedSize;
        }
    }
    if (g_heap == (u32)addr) {
        freedSize = g_memblk[g_last].cur - g_heap;
        g_memblk[g_last].remaining += freedSize;
        g_memblk[g_last].cur = g_heap;
        return freedSize;
    }
    printf("Audio :: FreeA_ - Invalid pointer: %06X\n", addr);
    return 0;
}
/* ARAM copy completion callback: clears the wait flag so the waiting loop can continue. */
static void MemCpyDone(void) {
    g_arqWait = 0;
}

/* Copies length bytes between main memory and ARAM with the ARQ queue and waits for the copy to finish.
   aramAddr is the ARAM address; its top bit selects the direction (set: main RAM to ARAM, clear: ARAM to main RAM).
   Returns the main RAM address just past the copied block. */
u32 MemCpyA_(u32 mramAddr, u32 aramAddr, u32 length) {
    u8 sp8[0x20];

    g_arqWait = 1;
    if (aramAddr & 0x80000000) {
        ARQPostRequest(sp8, 0, 0, 1, aramAddr, mramAddr, length, MemCpyDone);
    } else {
        ARQPostRequest(sp8, 0, 1, 1, aramAddr, mramAddr, length, MemCpyDone);
    }
    while (g_arqWait != 0) {
        PPCSync();
    }
    return mramAddr + length;
}

/* 16.16 fixed-point multiply: the middle 32 bits of the 64-bit product. */
asm u32 Mul16_(u32 a, u32 b) {
    fralloc
    mulhwu r5, r3, r4
    mullw r3, r3, r4
    slwi r5, r5, 16
    srwi r3, r3, 16
    or r3, r3, r5
    frfree
    blr
}
