/* Dolphin SDK GX library: flush/draw-done sync and the pixel engine pokes and interrupts. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

void OSClearContext(void *);
void OSSetCurrentContext(void *);
void OSSleepThread(void *);
void OSInitThreadQueue(void *);
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(s32);
static void GXFinishInterruptHandler(s32, void *);
static void GXTokenInterruptHandler(s32, void *);
extern void __GXSetDirtyState(void);
extern void PPCSync(void);
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
void OSWakeupThread(void *);

void GXSetMisc(s32 token, u32 val) {
    switch (token) {
    case 1:
        __GXData->vNum = val;
        __GXData->vNumNot = (u32)__cntlzw(__GXData->vNum) >> 5;
        __GXData->bpSentNot = 1;
        if (__GXData->vNum != 0) __GXData->dirtyState |= 8;
        break;
    case 2:
        __GXData->dlSaveContext = (val != 0);
        break;
    }
}

/* GXFlush: applies pending GX state, then pushes 32 zero bytes through the write-gather FIFO (0xCC008000) so the pipe flushes to the GPU. */
void GXFlush(void) {
    if (__GXData->dirtyState != 0) {
        __GXSetDirtyState();
    }
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    *(volatile u32 *)0xCC008000 = 0;
    PPCSync();
}

#pragma dont_inline on
static inline void GXSetDrawDone(void) {
    extern u8 DrawDone;
    s32 enabled = OSDisableInterrupts();
    *(volatile s8 *)0xCC008000 = 0x61;
    *(volatile u32 *)0xCC008000 = 0x45000002;
    GXFlush();
    DrawDone = 0;
    OSRestoreInterrupts(enabled);
}

static inline void GXWaitDrawDone(void) {
    extern u8 DrawDone;
    extern s32 FinishQueue;
    s32 enabled = OSDisableInterrupts();
    while (DrawDone == 0) {
        OSSleepThread(&FinishQueue);
    }
    OSRestoreInterrupts(enabled);
}

/* Flushes the GX FIFO with a draw-done token and blocks until the GPU signals the finish interrupt. */
void GXDrawDone(void)
{
  int cmdDrawDone;
  extern u8 DrawDone;
  extern s32 FinishQueue;
  s32 interruptState;
  cmdDrawDone = 0x61;
  interruptState = OSDisableInterrupts();
  *((volatile s8 *) 0xCC008000) = cmdDrawDone;
  *((volatile u32 *) 0xCC008000) = 0x45000002;
  GXFlush();
  DrawDone = 0;
  OSRestoreInterrupts(interruptState);
  interruptState = OSDisableInterrupts();
  while (DrawDone == 0)
  {
    OSSleepThread(&FinishQueue);
  }

  OSRestoreInterrupts(interruptState);
}


/* Writes the cached BP pixel-mode register (0x61 command) to the GX FIFO and clears the dirty flags. */
void GXPixModeSync(void) {
    u8 *g;
    GXWGFifo.u8 = 0x61;
    if (1) {
        GXWGFifo.u32 = __GXData->peCtrl;
        __GXData->bpSentNot = 0;
    }
}

/* Writes the alpha compare function and reference value straight to the PE alpha-config register (halfword 3). */
void GXPokeAlphaMode(u32 compareFunc, u8 threshold) {
    extern u16 *__peReg;
    __peReg[3] = (u16)((compareFunc << 8) | threshold);
}

/* Sets the alpha-read mode bits in the PE alpha-read register (offset 8), forcing bit 2 on. */
void GXPokeAlphaRead(s32 mode) {
    extern void *__peReg;
    M2C_FIELD(__peReg, u16 *, 8) = (u16)((mode & 0xFFFFFFFB) | 4);
}

extern void *__peReg;
/* Sets or clears the PE control register's alpha-update bit (bit 4). */
void GXPokeAlphaUpdate(s32 enable) {
    extern void *__peReg;
    u16 ctrl;

    ctrl = ((u16 *)__peReg)[1];
    ctrl = (ctrl & ~0x10) | ((enable & 0xFF) << 4);
    ((u16 *)__peReg)[1] = ctrl;
}

void GXPokeBlendMode(s32 type, s32 src_factor, s32 dst_factor, s32 op) {
    extern void *__peReg;
    volatile u16 *p;
    u32 v;
    u32 t = 1;

    p = (volatile u16 *)__peReg + 1;
    v = *p;
    if (type != 1 && type != 3) {
        t = 0;
    }
    v = (v & ~1) | t;
    v = (v & ~0x800) | ((type == 3) << 11);
    v = (v & ~2) | ((type == 2) << 1);
    v = (v & ~0xF000) | (op << 12);
    v = (v & ~0x700) | (src_factor << 8);
    v = (v & ~0xE0) | (dst_factor << 5);
    v = (v & 0xFFFFFF) | 0x41000000;
    *p = v;
}

/* Enables or disables color buffer updates (bit 3 of the PE control register). */
void GXPokeColorUpdate(s32 enable) {
    u16 *reg = (u16 *)__peReg + 1;
    u16 val = *reg;
    val = (val & ~8) | ((enable & 0xFF) << 3);
    *reg = val;
}

/* Pokes the PE destination-alpha register: enable flag in bit 8, alpha value in the low byte. */
void GXPokeDstAlpha(s32 enable, s32 alpha) {
    extern void *__peReg;
    u32 reg = (alpha & 0xFF) | ((enable & 0xFF) << 8);
    ((u16 *)__peReg)[2] = reg;
}

/* Enables or disables dithering in the PE control register (bit 2). */
void GXPokeDither(s32 enable) {
    extern void *__peReg;
    u16 reg;

    reg = ((u16 *)__peReg)[1];
    reg = (reg & ~4) | ((enable & 0xFF) << 2);
    ((u16 *)__peReg)[1] = reg;
}

/* Set the EFB poke Z mode (compare enable, compare function, update enable) in the PE register. */
void GXPokeZMode(s32 compare_enable, s32 func, s32 update_enable) {
    extern void *__peReg;
    u32 reg = compare_enable & 0xFF;
    reg = (reg & ~0xE) | (func << 1);
    reg = (reg & ~0x10) | ((update_enable & 0xFF) << 4);
    *(u16 *)__peReg = reg;
}

/* GX PE token interrupt handler: reads the token from the PE registers, calls the user
   token callback in a scratch context, then acknowledges the interrupt. */
static void GXTokenInterruptHandler(s32 interrupt, void *context) {
    extern void *__peReg;
    extern void (*TokenCB)(u16);
    extern void OSClearContext(void *);
    extern void OSSetCurrentContext(void *);
    u8 scratchContext[0x2c8];
    u16 token;
    u16 *peIntStatus;

    token = ((u16 *)__peReg)[7];
    if (TokenCB != NULL) {
        OSClearContext(scratchContext);
        OSSetCurrentContext(scratchContext);
        TokenCB(token);
        OSClearContext(scratchContext);
        OSSetCurrentContext(context);
    }
    peIntStatus = (u16 *)__peReg + 5;
    *peIntStatus = (*peIntStatus & 0xFFFFFFFB) | 4;
}

typedef void (*DrawDoneCallback)(void);
/* GX PE finish interrupt: acknowledges the interrupt, marks draw done, runs the user DrawDone callback in a scratch context, and wakes threads waiting on the finish queue. */
static void GXFinishInterruptHandler(s32 interrupt, void *context) {
    extern void *__peReg;
    extern DrawDoneCallback DrawDoneCB;
    extern u8 DrawDone;
    extern u32 FinishQueue;
    extern void OSClearContext(void *);
    extern void OSSetCurrentContext(void *);
    extern void OSWakeupThread(void *);
    u8 scratchContext[0x2c8];
    u16 *peIntStatus = (u16 *)__peReg + 5;

    *peIntStatus = (u16)((*peIntStatus & ~8) | 8);
    DrawDone = 1;
    if (DrawDoneCB) {
        OSClearContext(scratchContext);
        OSSetCurrentContext(scratchContext);
        DrawDoneCB();
        OSClearContext(scratchContext);
        OSSetCurrentContext(context);
    }
    OSWakeupThread(&FinishQueue);
}

/* Initializes the GX pixel engine: installs the token and finish interrupt handlers, unmasks them, and enables their PE_ISR bits. */
void __GXPEInit(void) {
    extern void *__peReg;
    extern s32 FinishQueue;
    __OSSetInterruptHandler(0x12, GXTokenInterruptHandler);
    __OSSetInterruptHandler(0x13, GXFinishInterruptHandler);
    OSInitThreadQueue(&FinishQueue);
    __OSUnmaskInterrupts(0x2000);
    __OSUnmaskInterrupts(0x1000);
    ((u16 *)__peReg)[5] = (u16)((((((((((u16 *)__peReg)[5] & 0xFFFFFFFB) | 4) & 0xFFFFFFF7) | 8) & 0xFFFFFFFE) | 1) & 0xFFFFFFFD) | 2);
}
