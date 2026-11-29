/* Dolphin SDK AX library: the auxiliary effect buses A and B (their buffers and callbacks). */

#include "common.h"

extern u8 __AXBufferAuxA[5760];
extern u8 __AXBufferAuxB[5760];
extern s32 __AXAuxDspReadPosition;
extern s32 __AXAuxDspWritePosition;
extern s32 __AXAuxDspWritePositionDpl2;
extern s32 __AXAuxDspReadPositionDpl2;
extern u32 __AXCallbackAuxA;
extern u32 __AXCallbackAuxB;
extern s32 __AXContextAuxA;
extern s32 __AXContextAuxB;

/* Resets the two AUX send buffers (A and B) and their DSP and CPU read/write
   positions, then clears the 30 blocks of 16 samples in each buffer. */
void __AXAuxInit(void) {
    extern s32 __AXAuxCpuReadWritePosition;
    s32 i;
    s32 *bufA;
    s32 *bufB;

    __AXCallbackAuxA = 0;
    __AXCallbackAuxB = 0;
    __AXContextAuxA = 0;
    __AXContextAuxB = 0;
    __AXAuxDspWritePosition = 0;
    __AXAuxDspReadPosition = 1;
    __AXAuxDspWritePositionDpl2 = 0;
    __AXAuxDspReadPositionDpl2 = 1;
    __AXAuxCpuReadWritePosition = 2;

    bufA = (s32 *)__AXBufferAuxA;
    bufB = (s32 *)__AXBufferAuxB;
    for (i = 0; i < 30; i++) {
        bufA[0] = 0; bufB[0] = 0;
        bufA[1] = 0; bufB[1] = 0;
        bufA[2] = 0; bufB[2] = 0;
        bufA[3] = 0; bufB[3] = 0;
        bufA[4] = 0; bufB[4] = 0;
        bufA[5] = 0; bufB[5] = 0;
        bufA[6] = 0; bufB[6] = 0;
        bufA[7] = 0; bufB[7] = 0;
        bufA[8] = 0; bufB[8] = 0;
        bufA[9] = 0; bufB[9] = 0;
        bufA[10] = 0; bufB[10] = 0;
        bufA[11] = 0; bufB[11] = 0;
        bufA[12] = 0; bufB[12] = 0;
        bufA[13] = 0; bufB[13] = 0;
        bufA[14] = 0; bufB[14] = 0;
        bufA[15] = 0; bufB[15] = 0;
        bufA += 16;
        bufB += 16;
    }
}

/* Shuts down the AX auxiliary buses by clearing both aux callbacks. */
void __AXAuxQuit(void) {
    __AXCallbackAuxA = 0;
    __AXCallbackAuxB = 0;
}

/* Returns the current AUX A input buffer (or NULL if no AUX A callback is set). */
void __AXGetAuxAInput(void **outBuffer) {
    if (__AXCallbackAuxA != 0) {
        *outBuffer = __AXBufferAuxA + (__AXAuxDspWritePosition * 0x780);
        return;
    }
    *outBuffer = NULL;
}

/* Returns the Dolby Pro Logic II (right-surround) channel section of the AuxB input buffer for the current DSP write position. */
void __AXGetAuxAInputDpl2(void **outBuffer) {
    *outBuffer = __AXBufferAuxB + (__AXAuxDspWritePosition * 0x780) + 0x500;
}

/* Returns the AUX A output buffer for the current DSP read position (0x780 bytes per frame). */
void __AXGetAuxAOutput(void **outBuffer) {
    *outBuffer = __AXBufferAuxA + (__AXAuxDspReadPosition * 0x780);
}

/* Returns the AUX A Dolby Pro Logic II right-surround buffer for the current DSP read position. */
void __AXGetAuxAOutputDpl2R(void **outBuffer) {
    *outBuffer = __AXBufferAuxA + (__AXAuxDspReadPosition * 0x780) + 0x280;
}

/* Returns a pointer to the Dolby Pro Logic II left-surround buffer of the current AUX A output block. */
void __AXGetAuxAOutputDpl2Ls(void **outBuffer) {
    *outBuffer = __AXBufferAuxA + (__AXAuxDspReadPosition * 0x780) + 0x500;
}

/* Returns the Dolby Pro Logic II right-surround buffer of the current aux A output block (in AuxB storage). */
void __AXGetAuxAOutputDpl2Rs(void **outBuffer) {
    *outBuffer = __AXBufferAuxB + (__AXAuxDspReadPosition * 0x780) + 0x500;
}

/* Returns the current AUX B input buffer (or NULL if no AUX B callback is set). */
void __AXGetAuxBInput(void **outBuffer) {
    if ((u32)__AXCallbackAuxB != 0U) {
        *outBuffer = __AXBufferAuxB + (__AXAuxDspWritePosition * 0x780);
        return;
    }
    *outBuffer = NULL;
}

/* Returns a pointer to the aux B output buffer at the current DSP read position. */
void __AXGetAuxBOutput(void **out) {
    *out = __AXBufferAuxB + (__AXAuxDspReadPosition * 0x780);
}

/* Returns the AuxB buffer for the current DPL2 write position (each slot is 0x780 bytes). */
void __AXGetAuxBForDPL2(void **outBuffer) {
    *outBuffer = __AXBufferAuxB + (__AXAuxDspWritePositionDpl2 * 0x780);
}

/* Stores the current Dolby Pro Logic II AuxB output buffer (0x780 bytes per slot) into *outBuffer. */
void __AXGetAuxBOutputDPL2(void **outBuffer) {
    *outBuffer = __AXBufferAuxB + (__AXAuxDspReadPositionDpl2 * 0x780);
}

/* Registers the AUX A callback and its context argument. */
void AXRegisterAuxACallback(s32 callback, s32 context) {
    __AXCallbackAuxA = callback;
    __AXContextAuxA = context;
}

/* Registers the AUX B bus callback and its context. */
void AXRegisterAuxBCallback(s32 callback, s32 context) {
    __AXCallbackAuxB = callback;
    __AXContextAuxB = context;
}
