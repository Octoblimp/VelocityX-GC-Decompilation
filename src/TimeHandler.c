#include "TimeHandler.h"

/* g_timer78 and g_iDeltaTimeMS are 8 bytes in the original, but only their first
   word is ever used. The second word can't be a separate variable: the linker strips
   unreferenced globals, and the original keeps that space. */

/* .sbss is laid out in reverse declaration order, so keep the order below. */

s32 g_timer300 = 300;
s32 g_timer163 = 163;
s32 g_timer78[2] = {78};

s32 g_iDeltaTimeMS[2];
s32 g_iLastDeltaTimeMS;
u32 g_iDeltaTime60th;
f32 g_fDeltaTimeMS;
f32 g_fDeltaTime60th;
s32 g_iLastTimeMS;
f32 g_fDeltaTimeSec;
f32 g_fDeltaTimeSec_inv;
u8 g_iTimeShift;

void TimeHandler_SetSlowMotion(void) {
    if (g_iTimeShift) {
        g_iTimeShift = 0;
    } else {
        g_iTimeShift = 1;
    }
}

/* Counts the three timers down by the frame delta; each one restarts its
   period once it has gone below zero. */
void Timer_Heartbeat(void) {
    if (g_timer300 < 0) g_timer300 += 300;
    g_timer300 -= g_iDeltaTimeMS[0];
    if (g_timer163 < 0) g_timer163 += 163;
    g_timer163 -= g_iDeltaTimeMS[0];
    if (g_timer78[0] < 0) g_timer78[0] += 78;
    g_timer78[0] -= g_iDeltaTimeMS[0];
}

/* TRUE on the frames where the 300 ms timer has run out. */
s8 Timer_Interrupt300(void) {
    return g_timer300 < 0;
}
