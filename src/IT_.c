#include "common.h"

u32 HAllocA_(s32);
u32 MemCpyA_(u32, u32, u32);
void DCFlushRange(void *, u32);
s32 FreeA_(s32);
void OSFreeToHeap(s32, s32);
extern s32 __OSCurrHeap;
extern s32 g_musicVol;
extern s32 g_aheap;

enum { IT_SAMPLE_FLAG_16BIT = 2 };
typedef struct ITModuleHeader {
    u8 pad_00[0x24];
    u16 sampleCount;
} ITModuleHeader;
typedef struct ITSampleHeader {
    u8 pad_00[0x12];
    u8 flags;
    u8 pad_13[0x30 - 0x13];
    s32 length;
    u8 pad_34[0x48 - 0x34];
    u32 sampleAddr;
} ITSampleHeader;

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma readonly_strings on
#pragma dont_inline on
#pragma pool_data off
#pragma use_lmw_stmw on
#pragma push

#pragma optimization_level 1
/* Allocates ARAM for an Impulse Tracker module's sample data, copies it from main
   memory, and patches each sample header's address to its ARAM address (halved for 16-bit). */
s32 CreateIT_(ITModuleHeader *module, ITSampleHeader **samples) {
    s32 totalSize;
    u32 i;

    i = module->sampleCount - 1;
    totalSize = samples[i]->sampleAddr + (samples[i]->length << ((samples[i]->flags & IT_SAMPLE_FLAG_16BIT) != 0));

    g_aheap = HAllocA_(totalSize);
    if ((u32)g_aheap == 0) {
        return 0;
    }

    DCFlushRange((void *)samples[0]->sampleAddr, totalSize);
    MemCpyA_(g_aheap, samples[0]->sampleAddr, totalSize);

    samples[0]->sampleAddr = 0;
    for (i = 0; i < module->sampleCount; i++) {
        samples[i]->sampleAddr += g_aheap;
        if (samples[i]->flags & IT_SAMPLE_FLAG_16BIT) {
            samples[i]->sampleAddr >>= 1;
        }
    }
    return 1;
}
#pragma pop
/* Frees the interrupt-table buffer from the current OS heap, releases the audio heap and clears its pointer. */
void DestroyIT_(s32 buffer) { u32 pad[2]; OSFreeToHeap(__OSCurrHeap, buffer); FreeA_(g_aheap); g_aheap = 0; }

/* The small IT/MIDI parsing helpers were hand-written asm functions (fralloc homes the arguments). */
/* IT group volume: (musicVol * it.globalVol >> 7) * (voice.vol * voice.envVol >> 6) >> 15. */
asm u32 GetITGVol_(u8 *it, u8 *voice) {
    fralloc
    lwz r5, g_musicVol
    lwz r3, 0x18(r3)
    lwz r6, 0x28(r4)
    lwz r4, 0x1C(r4)
    mullw r3, r3, r5
    mullw r4, r4, r6
    srwi r3, r3, 7
    srwi r4, r4, 6
    mullw r3, r3, r4
    srwi r3, r3, 15
    frfree
    blr
}
