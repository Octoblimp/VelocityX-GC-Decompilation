/* Dolphin SDK AXFX library: the delay effect. */

#include "common.h"

typedef struct AXFX_BUFFERUPDATE {
    s32* left;
    s32* right;
    s32* surround;
} AXFX_BUFFERUPDATE;
typedef struct AXFX_DELAY {
    u32 currentSize[3];
    u32 currentPos[3];
    u32 currentFeedback[3];
    u32 currentOutput[3];
    s32* left;
    s32* right;
    s32* sur;
} AXFX_DELAY;
extern void (*__AXFXFree)();
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);

/* Per-frame delay effect: for each of the 3 channels (L/R/surround), mixes the delayed sample back into the delay line with feedback and replaces the output with the delayed sample scaled by the output gain. Delay positions advance circularly. */
void AXFXDelayCallback(AXFX_BUFFERUPDATE* bufferUpdate, AXFX_DELAY* delay) {
    s32 delayedL, delayedR, delayedS;
    s32 *delayLineL, *delayLineR, *delayLineS;
    s32 *outL, *outR, *outS;
    int i;

    outL = bufferUpdate->left;
    outR = bufferUpdate->right;
    outS = bufferUpdate->surround;
    delayLineL = delay->left + delay->currentPos[0] * 160;
    delayLineR = delay->right + delay->currentPos[1] * 160;
    delayLineS = delay->sur + delay->currentPos[2] * 160;
    for (i = 0; i < 160; i++) {
        delayedL = *delayLineL;
        delayedR = *delayLineR;
        delayedS = *delayLineS;
        *delayLineL++ = *outL + ((s32)(delayedL * delay->currentFeedback[0]) >> 7);
        *delayLineR++ = *outR + ((s32)(delayedR * delay->currentFeedback[1]) >> 7);
        *delayLineS++ = *outS + ((s32)(delayedS * delay->currentFeedback[2]) >> 7);
        *outL++ = (s32)(delayedL * delay->currentOutput[0]) >> 7;
        *outR++ = (s32)(delayedR * delay->currentOutput[1]) >> 7;
        *outS++ = (s32)(delayedS * delay->currentOutput[2]) >> 7;
    }
    delay->currentPos[0] = (delay->currentPos[0] + 1) % delay->currentSize[0];
    delay->currentPos[1] = (delay->currentPos[1] + 1) % delay->currentSize[1];
    delay->currentPos[2] = (delay->currentPos[2] + 1) % delay->currentSize[2];
}

extern void *(*__AXFXAlloc)(u32);
s32 AXFXDelayShutdown(u32 *delay);
/* Recomputes the AXFX delay effect's per-channel buffer sizes and
   feedback/output gains from its parameters, then allocates and clears
   the three channel buffers. Layout of delay[]: 0-2 sizes, 3-5 write
   positions, 6-8 feedback, 9-11 output, 12-14 buffers, 15-17 delay ms,
   18-20 feedback %, 21-23 output %. */
s32 AXFXDelaySettings(u8 *fx) {
    s32 intrState;
    u32 i;
    s32 *left, *right, *surround;
    u32 *delay;

    delay = (u32 *)fx;
    AXFXDelayShutdown(delay);
    intrState = OSDisableInterrupts();
    for (i = 0; i < 3; i++) {
        delay[i] = ((delay[15 + i] - 5) * 32 + 159) / 160;
        delay[3 + i] = 0;
        delay[6 + i] = (delay[18 + i] * 128) / 100;
        delay[9 + i] = (delay[21 + i] * 128) / 100;
    }
    delay[12] = (u32)__AXFXAlloc(delay[0] * 640);
    delay[13] = (u32)__AXFXAlloc(delay[1] * 640);
    delay[14] = (u32)__AXFXAlloc(delay[2] * 640);
    left = (s32 *)delay[12];
    right = (s32 *)delay[13];
    surround = (s32 *)delay[14];
    for (i = 0; i < delay[0] * 160; i++) {
        *left++ = 0;
    }
    for (i = 0; i < delay[1] * 160; i++) {
        *right++ = 0;
    }
    for (i = 0; i < delay[2] * 160; i++) {
        *surround++ = 0;
    }
    OSRestoreInterrupts(intrState);
    return 1;
}

/* Clears the three delay-line buffer pointers of an AXFX delay effect, then builds its settings. */
void AXFXDelayInit(AXFX_DELAY *delay) {
    s32 level;
    u32 zero;
    level = OSDisableInterrupts();
    zero = 0;
    delay->left = (s32 *)zero;
    delay->right = (s32 *)zero;
    delay->sur = (s32 *)zero;
    OSRestoreInterrupts(level);
    AXFXDelaySettings((u8 *)delay);
}

/* AXFX delay effect state: three delay-line buffers live at word 12 */
typedef struct AXFXDelayState {
    u32 pad_00[12];
    u32 line[3];
} AXFXDelayState;
/* Frees the delay effect's three delay-line buffers with interrupts disabled; always returns 1. */
s32 AXFXDelayShutdown(u32 *delay) {
    AXFXDelayState *fx = (AXFXDelayState *)delay;
    u32 old;

    old = OSDisableInterrupts();
    if (fx->line[0] != 0) {
        __AXFXFree(fx->line[0]);
    }
    if (fx->line[1] != 0) {
        __AXFXFree(fx->line[1]);
    }
    if (fx->line[2] != 0) {
        __AXFXFree(fx->line[2]);
    }
    OSRestoreInterrupts(old);
    return 1;
}
