/* Dolphin SDK GX library: CPU/GP FIFO setup and the CP interrupt handler. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

void OSClearContext(void *);
void OSSetCurrentContext(void *);
typedef struct GXCPRegs {
    u16 status;
    u16 control;
} GXCPRegs;
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(s32);
extern u32 *__piReg;

static s32 CPUFifo;                     /* GXFifoObj * */
static s32 GPFifo;                      /* GXFifoObj * */
static s32 __GXCurrentThread;           /* thread suspended on FIFO overflow */
static u8 CPGPLinked;                   /* CPU and GP use the same FIFO */
static s32 GXOverflowSuspendInProgress;
static void (*BreakPointCB)(void);
static s32 __GXOverflowCount;
extern void *__cpReg;
typedef struct {
    u8 pad_00[0x20];
    u16 fifoBaseLo;
    u16 fifoBaseHi;
    u16 fifoEndLo;
    u16 fifoEndHi;
    u16 fifoHiWatermarkLo;
    u16 fifoHiWatermarkHi;
    u16 fifoLoWatermarkLo;
    u16 fifoLoWatermarkHi;
    u16 fifoRwDistLo;
    u16 fifoRwDistHi;
    u16 fifoWritePtrLo;
    u16 fifoWritePtrHi;
    u16 fifoReadPtrLo;
    u16 fifoReadPtrHi;
} CPFifoRegs;
typedef struct {
    u16 status;
    u16 control;
    u16 clear;               
} CPCtrlRegs;
static void __GXFifoLink(u8 en);
static void __GXWriteFifoIntEnable(u8 a, u8 b);
static void __GXWriteFifoIntReset(u8 hiWatermarkClr, u8 loWatermarkClr);
static void __GXFifoReadEnable(void);
static void __GXFifoReadDisable(void);
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);

s32 OSResumeThread(s32);
s32 OSSuspendThread(s32);
/* GX command-processor interrupt handler: suspends the GX thread on FIFO overflow,
   resumes it once the FIFO drains, and runs the breakpoint callback on a CP breakpoint. */
static void GXCPInterruptHandler(s16 interrupt, void *interruptContext) {
    u8 breakpointContext[0x2C8];

    __GXData->cpStatus = ((CPCtrlRegs *)__cpReg)->status;
    /* FIFO underflow (below low watermark) while overflow-suspended: resume */
    if (((__GXData->cpEnable >> 3) & 1) && ((__GXData->cpStatus >> 1) & 1)) {
        OSResumeThread(__GXCurrentThread);
        GXOverflowSuspendInProgress = 0;
        __GXWriteFifoIntReset(1, 1);
        __GXWriteFifoIntEnable(1, 0);
    }
    /* FIFO overflow (above high watermark): suspend the GX thread */
    if (((__GXData->cpEnable >> 2) & 1) && (__GXData->cpStatus & 1)) {
        __GXOverflowCount++;
        __GXWriteFifoIntEnable(0, 1);
        __GXWriteFifoIntReset(1, 0);
        GXOverflowSuspendInProgress = 1;
        OSSuspendThread(__GXCurrentThread);
    }
    /* CP breakpoint hit: disable it and call the user callback */
    if (((__GXData->cpEnable >> 5) & 1) && ((__GXData->cpStatus >> 4) & 1)) {
        __GXData->cpEnable = (__GXData->cpEnable & ~0x20) | (0 << 5);
        ((CPCtrlRegs *)__cpReg)->control = __GXData->cpEnable;
        if (BreakPointCB != NULL) {
            OSClearContext(breakpointContext);
            OSSetCurrentContext(breakpointContext);
            BreakPointCB();
            OSClearContext(breakpointContext);
            OSSetCurrentContext(interruptContext);
        }
    }
}

void GXInitFifoLimits(void *fifo, s32 hiWaterMark, s32 loWaterMark);
void GXInitFifoPtrs(void *, void *, void *);
typedef struct GXFifoObjLayout {
    u32 base;
    u32 end;
    s32 size;
    u8 pad_0C[8];
    s32 rdPtr;
    s32 wrPtr;
    s32 rdWrDist;
} GXFifoObjLayout;

/* Initializes a GX FIFO object over the buffer at base of the given size, with default watermarks, and empties it. */
void GXInitFifoBase(void *fifo_, void *base, u32 size) {
    GXFifoObjLayout *fifo = (GXFifoObjLayout *)fifo_;
    fifo->base = (u32)base;
    fifo->end = (u32)base + size - 4;
    fifo->size = size;
    fifo->rdWrDist = 0;
    GXInitFifoLimits(fifo_, size - 0x4000, (size >> 1) & ~0x1F);
    GXInitFifoPtrs(fifo_, base, base);
}

/* Sets a GX FIFO object's read and write pointers and recomputes the distance between them (wrapping by the FIFO size). */
void GXInitFifoPtrs(void *fifo_, void *rd_, void *wr_) {
    GXFifoObjLayout *fifo = fifo_;
    s32 rd = (s32)rd_;
    s32 wr = (s32)wr_;
    s32 level = OSDisableInterrupts();
    fifo->rdPtr = rd;
    fifo->wrPtr = wr;
    fifo->rdWrDist = wr - rd;
    if (fifo->rdWrDist < 0) {
        fifo->rdWrDist += fifo->size;
    }
    OSRestoreInterrupts(level);
}

/* Sets the FIFO object's high watermark (0xC) and low watermark (0x10). */
void GXInitFifoLimits(void *fifo, s32 hiWatermark, s32 loWatermark) {
    M2C_FIELD(fifo, s32 *, 0xC) = hiWatermark;
    M2C_FIELD(fifo, s32 *, 0x10) = loWatermark;
}

void GXSetCPUFifo(u32 *fifoBase) {
    BOOL interruptsEnabled;
    u32 fifoControl;

    // Installs the CPU FIFO and updates the processor-interface FIFO registers.
    interruptsEnabled = OSDisableInterrupts();
    CPUFifo = (s32)fifoBase;
    if ((u32)fifoBase == (u32)GPFifo) {
        __piReg[3] = fifoBase[0] & 0x3FFFFFFF;
        __piReg[4] = fifoBase[1] & 0x3FFFFFFF;
        fifoControl = fifoBase[6] & 0x3FFFFFE0;
        fifoControl &= ~0x04000000;
        __piReg[5] = fifoControl;
        CPGPLinked = 1;
        __GXWriteFifoIntReset(1, 1);
        __GXWriteFifoIntEnable(1, 0);
        __GXFifoLink(1);
    } else {
        if (CPGPLinked) {
            __GXFifoLink(0);
            CPGPLinked = 0;
        }
        __GXWriteFifoIntEnable(0, 0);
        __piReg[3] = fifoBase[0] & 0x3FFFFFFF;
        __piReg[4] = fifoBase[1] & 0x3FFFFFFF;
        fifoControl = fifoBase[6] & 0x3FFFFFE0;
        fifoControl &= ~0x04000000;
        __piReg[5] = fifoControl;
    }
    __sync();
    OSRestoreInterrupts(interruptsEnabled);
}

/* Points the GP (graphics processor) at the given FIFO object: programs the CP
 * FIFO registers (base, end, watermarks, rw distance, write/read pointers) from it,
 * and links or unlinks the CPU and GP FIFOs depending on whether they are the same. */
void GXSetGPFifo(u32 *fifo) {
    s32 intrEnabled;

    intrEnabled = OSDisableInterrupts();
    __GXFifoReadDisable();
    __GXWriteFifoIntEnable(0, 0);
    GPFifo = (s32)fifo;
    ((CPFifoRegs *)__cpReg)->fifoBaseLo = fifo[0];
    ((CPFifoRegs *)__cpReg)->fifoEndLo = fifo[1];
    ((CPFifoRegs *)__cpReg)->fifoRwDistLo = fifo[7];
    ((CPFifoRegs *)__cpReg)->fifoWritePtrLo = fifo[6];
    ((CPFifoRegs *)__cpReg)->fifoReadPtrLo = fifo[5];
    ((CPFifoRegs *)__cpReg)->fifoHiWatermarkLo = fifo[3];
    ((CPFifoRegs *)__cpReg)->fifoLoWatermarkLo = fifo[4];
    ((CPFifoRegs *)__cpReg)->fifoBaseHi = (fifo[0] >> 16) & 0x3FFF;
    ((CPFifoRegs *)__cpReg)->fifoEndHi = (fifo[1] >> 16) & 0x3FFF;
    ((CPFifoRegs *)__cpReg)->fifoRwDistHi = (s32)fifo[7] >> 16;
    ((CPFifoRegs *)__cpReg)->fifoWritePtrHi = (fifo[6] >> 16) & 0x3FFF;
    ((CPFifoRegs *)__cpReg)->fifoReadPtrHi = (fifo[5] >> 16) & 0x3FFF;
    ((CPFifoRegs *)__cpReg)->fifoHiWatermarkHi = fifo[3] >> 16;
    ((CPFifoRegs *)__cpReg)->fifoLoWatermarkHi = fifo[4] >> 16;
    __sync();
    if ((u32)CPUFifo == (u32)GPFifo) {
        CPGPLinked = 1;
        __GXWriteFifoIntEnable(1, 0);
        __GXFifoLink(1);
    } else {
        CPGPLinked = 0;
        __GXWriteFifoIntEnable(0, 0);
        __GXFifoLink(0);
    }
    __GXWriteFifoIntReset(1, 1);
    __GXFifoReadEnable();
    OSRestoreInterrupts(intrEnabled);
}

s32 OSGetCurrentThread(void);
/* SDK: installs the CP FIFO interrupt handler and resets the FIFO state. */
void __GXFifoInit(void) {
    __OSSetInterruptHandler(0x11, GXCPInterruptHandler);
    __OSUnmaskInterrupts(0x4000);
    __GXCurrentThread = OSGetCurrentThread();
    GXOverflowSuspendInProgress = 0;
    CPUFifo = 0;
    GPFifo = 0;
}

/* Set the FIFO read-enable bit in the CP control shadow and write it to the CP control register. */
static void __GXFifoReadEnable(void) {
    u32 *controlShadow = &__GXData->cpEnable;
    *controlShadow = (*controlShadow & ~1) | 1;
    ((CPCtrlRegs *)__cpReg)->control = __GXData->cpEnable;
}

/* Clears the CP read-enable bit in the cached CP control word and writes it to the CP register. */
static void __GXFifoReadDisable(void) {
    u32 *cpCtrl = &__GXData->cpEnable;
    *cpCtrl = *cpCtrl & ~1;
    ((GXCPRegs *)__cpReg)->control = __GXData->cpEnable;
}

typedef struct CPRegs { u16 sr; u16 cr; } CPRegs;
/* Sets or clears the FIFO-link bit (bit 4) in the shadowed CP control register and writes it to hardware. */
static void __GXFifoLink(u8 link) {
    u32 linkBit;
    u32 *cpCr;
    if (link) linkBit = 1; else linkBit = 0;
    cpCr = &__GXData->cpEnable;
    *cpCr = (*cpCr & ~0x10) | (linkBit << 4);
    ((CPRegs *)__cpReg)->cr = __GXData->cpEnable;
}

/* Sets the CP FIFO high/low-watermark interrupt enable bits in the shadowed control register and writes it to hardware. */
static void __GXWriteFifoIntEnable(u8 hiWatermarkEnable, u8 loWatermarkEnable) {
    u32 *shadow;
    u32 hiBit = (u32)hiWatermarkEnable << 2;
    u32 loBit = (u32)loWatermarkEnable << 3;
    shadow = &__GXData->cpEnable;
    *shadow = (*shadow & ~4U) | hiBit;
    shadow = &__GXData->cpEnable;
    *shadow = (*shadow & ~8U) | loBit;
    ((CPCtrlRegs *)__cpReg)->control = __GXData->cpEnable;
}

/* Sets the FIFO overflow/underflow clear bits in the CP clear shadow and writes it to the CP clear register. */
static void __GXWriteFifoIntReset(u8 overflowClear, u8 underflowClear) {
    u32 *shadow;
    shadow = &__GXData->cpClr;
    *shadow = (*shadow & ~1) | overflowClear;
    shadow = &__GXData->cpClr;
    *shadow = (*shadow & ~2) | (underflowClear << 1);
    ((CPCtrlRegs *)__cpReg)->clear = __GXData->cpClr;
}
