#include "common.h"

u32 HAllocA_(s32);
u32 MemCpyA_(u32, u32, u32);
void DCFlushRange(void *, u32);
s32 FreeA_(s32);
void OSFreeToHeap(s32, s32);
extern s32 __OSCurrHeap;
extern s32 g_aheap;
extern u32 g_pitchTab[128];

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma readonly_strings on
#pragma dont_inline on
#pragma pool_data off
#pragma use_lmw_stmw on

typedef struct MidiSoundbankHeader {
    u8 pad_00[4];
    s32 chunkSize;
    u8 pad_08[8];
    s32 sampleCount;
    s32 sampleDataAddr;
    u8 pad_18[8];
} MidiSoundbankHeader;

typedef struct MidiSampleHeader {
    u32 sampleAddr;
    u32 length;
    s32 loopStart;
    u8 pad_0C[5];
    u8 bitsPerSample;
    u8 pad_12[0x0E];
} MidiSampleHeader;

#pragma optimization_level 1
/* Allocates ARAM for a MIDI soundbank's sample data, flushes and copies the samples to ARAM, and patches each 0x20-byte sample header's ARAM address (converting byte offsets/lengths to 16-bit sample units for 16-bit samples). */
s32 CreateMIDI_(void *soundbank) {
    typedef struct MidiSoundbankHeader {
        u8 pad_00[4];
        s32 chunkSize;
        u8 pad_08[8];
        s32 sampleCount;
        s32 sampleDataAddr;
        u8 pad_18[8];
    } MidiSoundbankHeader;
    typedef struct MidiSampleHeader {
        u32 sampleAddr;
        u32 length;
        s32 loopStart;
        u8 pad_0C[5];
        u8 bitsPerSample;
        u8 pad_12[0x0E];
    } MidiSampleHeader;
    MidiSoundbankHeader *hdr = soundbank;
    u8 *sampleData = (u8 *)hdr + (hdr->sampleCount << 5) + sizeof(MidiSoundbankHeader);
    s32 size = hdr->chunkSize - ((sampleData - (u8 *)hdr) - 8);
    u32 sampleIdx;
    MidiSampleHeader *sample;
    g_aheap = HAllocA_(size);
    if ((u32)g_aheap == 0) {
        return 0;
    }
    DCFlushRange((u8 *)hdr + (hdr->sampleCount << 5) + sizeof(MidiSoundbankHeader), size);
    MemCpyA_(g_aheap, hdr->sampleDataAddr, size);
    sample = (MidiSampleHeader *)((u8 *)hdr + sizeof(MidiSoundbankHeader));
    for (sampleIdx = 0; sampleIdx < (u32)hdr->sampleCount; sampleIdx++) {
        sample->sampleAddr += g_aheap;
        if (sample->bitsPerSample == 16) {
            sample->sampleAddr = sample->sampleAddr >> 1;
            sample->length = sample->length >> 1;
            sample->loopStart = sample->loopStart >> 1;
        }
        sample++;
    }
    return 1;
}
#pragma optimization_level reset
/* Frees the MIDI data block from the current heap, then releases the audio heap. */
void DestroyMIDI_(s32 midiData) {
    OSFreeToHeap(__OSCurrHeap, midiData);
    FreeA_(g_aheap);
}

/* Reads a MIDI variable-length quantity (7 bits per byte, high bit = more) and advances *cursor past it. */
asm s32 ReadVar_(u8 **cursor) {
    fralloc
    lwz r7, 0(r3)
    addi r7, r7, -1
    li r4, 0
loop:
    lbzu r6, 1(r7)
    slwi r4, r4, 7
    andi. r5, r6, 0x7F
    or r4, r4, r5
    cmplw r5, r6
    bne loop
    addi r7, r7, 1
    stw r7, 0(r3)
    mr r3, r4
    frfree
    blr
}

/* Pitch-bend factor: pitchTab[wheel] raised to the 2^(range-1) power in 16.16 fixed point (repeated squaring). */
asm u32 GetPitchWheel_(u8 wheel, u8 range) {
    fralloc
    lis r5, g_pitchTab@ha
    slwi r3, r3, 2
    addi r5, r5, g_pitchTab@l
    addic. r4, r4, -1
    lwzx r3, r3, r5
    beq done
    mr r5, r3
loop:
    mulhwu r6, r3, r5
    mullw r3, r3, r5
    slwi r6, r6, 2
    srwi r3, r3, 30
    addic. r4, r4, -1
    or r3, r3, r6
    bgt loop
done:
    srwi r3, r3, 14
    frfree
    blr
}
