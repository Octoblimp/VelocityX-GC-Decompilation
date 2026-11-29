/* Dolphin SDK OS library: the interrupt enable bit, interrupt masks and external interrupt dispatch. */

#include <dolphin/os.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSException.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSThread.h>

/* The masks of the interrupts the OS (global) and the current thread (local) keep masked. */
#define OS_INTERRUPT_MASK_GLOBAL (*(OSInterruptMask *)0x800000C4)
#define OS_INTERRUPT_MASK_LOCAL  (*(OSInterruptMask *)0x800000C8)
#define OS_INTERRUPT_TABLE_ADDR  0x80003040
#define __OS_INTERRUPT_MAX       32

#define MSR_EE 0x8000

/* Hardware registers: MI, DSP, AI, EXI and PI. The PI ones are the interrupt cause (0) and mask (1). */
volatile u16 __IntMIRegs[64] : 0xCC004000;
volatile u16 __IntDSPRegs[32] : 0xCC005000;
volatile u32 __IntAIRegs[16] : 0xCC006C00;
volatile u32 __IntEXIRegs[16] : 0xCC006800;
volatile u32 __PIRegs[12] : 0xCC003000;

void *memset(void *dst, int c, unsigned long n);

static __OSInterruptHandler *InterruptHandlerTable;

/* This compiler lays the globals out in reverse declaration order. */
volatile OSTime __OSLastInterruptTime;
volatile __OSInterrupt __OSLastInterrupt;
volatile u32 __OSLastInterruptSrr0;

/* The order in which pending interrupts are served: the first group with a pending one wins. */
static OSInterruptMask InterruptPrioTable[] = {
    0x00000100, /* PI error */
    0x00000040, /* PI debug */
    0xF8000000, /* memory */
    0x00000200, /* PI reset switch */
    0x00000080, /* PI VI */
    0x00003000, /* PI PE token and finish */
    0x00000020, /* PI HSP */
    0x03FF8C00, /* DSP ARAM and DSP, AI, EXI, PI SI and DI */
    0x04000000, /* DSP AI */
    0x00004000, /* PI CP */
    0xFFFFFFFF,
};

asm BOOL OSDisableInterrupts(void) {
    nofralloc
    mfmsr r3
    rlwinm r4, r3, 0, 17, 15 /* clear MSR[EE] */
    mtmsr r4
    rlwinm r3, r3, 17, 31, 31 /* return the old MSR[EE] */
    blr
}

asm BOOL OSEnableInterrupts(void) {
    nofralloc
    mfmsr r3
    ori r4, r3, MSR_EE
    mtmsr r4
    rlwinm r3, r3, 17, 31, 31
    blr
}

asm BOOL OSRestoreInterrupts(register BOOL level) {
    nofralloc
    cmpwi level, 0
    mfmsr r4
    beq @disable
    ori r5, r4, MSR_EE
    b @restore
@disable:
    rlwinm r5, r4, 0, 17, 15
@restore:
    mtmsr r5
    rlwinm r3, r4, 17, 31, 31
    blr
}

__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler) {
    __OSInterruptHandler oldHandler;

    oldHandler = InterruptHandlerTable[interrupt];
    InterruptHandlerTable[interrupt] = handler;
    return oldHandler;
}

__OSInterruptHandler __OSGetInterruptHandler(__OSInterrupt interrupt) {
    return InterruptHandlerTable[interrupt];
}

static void ExternalInterruptHandler(register __OSException exception, register OSContext *context);

void __OSInterruptInit(void) {
    InterruptHandlerTable = (__OSInterruptHandler *)OS_INTERRUPT_TABLE_ADDR;
    memset(InterruptHandlerTable, 0, __OS_INTERRUPT_MAX * sizeof(__OSInterruptHandler));

    OS_INTERRUPT_MASK_GLOBAL = 0;
    OS_INTERRUPT_MASK_LOCAL = 0;
    __PIRegs[1] = 0xF0;
    __OSMaskInterrupts(0xFFFFFFE0); /* everything */
    __OSSetExceptionHandler(__OS_EXCEPTION_EXTERNAL_INTERRUPT, ExternalInterruptHandler);
}

/* Programs the mask register of the hardware block that owns the highest interrupt in `mask`, from
   `current` (the bits that should stay masked). Returns `mask` without that block's interrupts. */
static u32 SetInterruptMask(OSInterruptMask mask, OSInterruptMask current) {
    u32 reg;

    switch (__cntlzw(mask)) {
    case __OS_INTERRUPT_MEM_0:
    case __OS_INTERRUPT_MEM_1:
    case __OS_INTERRUPT_MEM_2:
    case __OS_INTERRUPT_MEM_3:
    case __OS_INTERRUPT_MEM_ADDRESS:
        reg = 0;
        if (!(current & 0x80000000)) reg |= 0x1;
        if (!(current & 0x40000000)) reg |= 0x2;
        if (!(current & 0x20000000)) reg |= 0x4;
        if (!(current & 0x10000000)) reg |= 0x8;
        if (!(current & 0x08000000)) reg |= 0x10;
        __IntMIRegs[0x1C / 2] = (u16)reg;
        mask &= ~0xF8000000;
        break;
    case 5: /* DSP AI */
    case 6: /* DSP ARAM */
    case 7: /* DSP */
        reg = __IntDSPRegs[5];
        reg &= ~0x1F8;
        if (!(current & 0x04000000)) reg |= 0x10;
        if (!(current & 0x02000000)) reg |= 0x40;
        if (!(current & 0x01000000)) reg |= 0x100;
        __IntDSPRegs[5] = (u16)reg;
        mask &= ~0x07000000;
        break;
    case 8: /* AI */
        reg = __IntAIRegs[0];
        reg &= ~0x2C;
        if (!(current & 0x00800000)) reg |= 0x4;
        __IntAIRegs[0] = reg;
        mask &= ~0x00800000;
        break;
    case 9:  /* EXI 0 */
    case 10: /* EXI 0 transfer complete */
    case 11: /* EXI 0 external */
        reg = __IntEXIRegs[0];
        reg &= ~0x2C0F;
        if (!(current & 0x00400000)) reg |= 0x1;
        if (!(current & 0x00200000)) reg |= 0x4;
        if (!(current & 0x00100000)) reg |= 0x400;
        __IntEXIRegs[0] = reg;
        mask &= ~0x00700000;
        break;
    case 12: /* EXI 1 */
    case 13: /* EXI 1 transfer complete */
    case 14: /* EXI 1 external */
        reg = __IntEXIRegs[5];
        reg &= ~0xC0F;
        if (!(current & 0x00080000)) reg |= 0x1;
        if (!(current & 0x00040000)) reg |= 0x4;
        if (!(current & 0x00020000)) reg |= 0x400;
        __IntEXIRegs[5] = reg;
        mask &= ~0x000E0000;
        break;
    case 15: /* EXI 2 */
    case 16: /* EXI 2 transfer complete */
        reg = __IntEXIRegs[10];
        reg &= ~0xF;
        if (!(current & 0x00010000)) reg |= 0x1;
        if (!(current & 0x00008000)) reg |= 0x4;
        __IntEXIRegs[10] = reg;
        mask &= ~0x00018000;
        break;
    case 17: /* PI CP */
    case 18: /* PI PE token */
    case 19: /* PI PE finish */
    case 20: /* PI SI */
    case 21: /* PI DI */
    case 22: /* PI reset switch */
    case 23: /* PI error */
    case 24: /* PI VI */
    case 25: /* PI debug */
    case 26: /* PI HSP */
        reg = 0xF0;
        if (!(current & 0x4000)) reg |= 0x800;
        if (!(current & 0x0800)) reg |= 0x8;
        if (!(current & 0x0400)) reg |= 0x4;
        if (!(current & 0x0200)) reg |= 0x2;
        if (!(current & 0x0100)) reg |= 0x1;
        if (!(current & 0x0080)) reg |= 0x100;
        if (!(current & 0x0040)) reg |= 0x1000;
        if (!(current & 0x2000)) reg |= 0x200;
        if (!(current & 0x1000)) reg |= 0x400;
        if (!(current & 0x0020)) reg |= 0x2000;
        __PIRegs[1] = reg;
        mask &= ~0x00007FE0;
        break;
    }
    return mask;
}

/* Adds `global` to the OS mask and updates the hardware; returns the previous OS mask. */
OSInterruptMask __OSMaskInterrupts(OSInterruptMask global) {
    BOOL enabled;
    OSInterruptMask prev;
    OSInterruptMask local;
    OSInterruptMask mask;

    enabled = OSDisableInterrupts();
    prev = OS_INTERRUPT_MASK_GLOBAL;
    local = OS_INTERRUPT_MASK_LOCAL;
    mask = ~(prev | local) & global;
    global |= prev;
    OS_INTERRUPT_MASK_GLOBAL = global;
    while (mask) {
        mask = SetInterruptMask(mask, global | local);
    }
    OSRestoreInterrupts(enabled);
    return prev;
}

/* Removes `global` from the OS mask and updates the hardware; returns the previous OS mask. */
OSInterruptMask __OSUnmaskInterrupts(OSInterruptMask global) {
    BOOL enabled;
    OSInterruptMask prev;
    OSInterruptMask local;
    OSInterruptMask mask;

    enabled = OSDisableInterrupts();
    prev = OS_INTERRUPT_MASK_GLOBAL;
    local = OS_INTERRUPT_MASK_LOCAL;
    mask = (prev | local) & global;
    global = prev & ~global;
    OS_INTERRUPT_MASK_GLOBAL = global;
    while (mask) {
        mask = SetInterruptMask(mask, global | local);
    }
    OSRestoreInterrupts(enabled);
    return prev;
}

/* Collects the pending interrupts from every hardware block, serves the highest-priority one that is
   not masked, and resumes the interrupted context. */
void __OSDispatchInterrupt(__OSException exception, OSContext *context) {
    u32 intsr;
    u32 reg;
    OSInterruptMask cause;
    OSInterruptMask unmasked;
    OSInterruptMask *prio;
    __OSInterruptHandler handler;
    __OSInterrupt interrupt;
    u32 padding[2];

    intsr = __PIRegs[0];
    intsr &= ~0x00010000; /* the reset switch state, not an interrupt */
    if (intsr == 0 || (intsr & __PIRegs[1]) == 0) {
        OSLoadContext(context);
    }

    cause = 0;
    if (intsr & 0x80) { /* MI */
        reg = __IntMIRegs[15];
        if (reg & 0x1) cause |= 0x80000000;
        if (reg & 0x2) cause |= 0x40000000;
        if (reg & 0x4) cause |= 0x20000000;
        if (reg & 0x8) cause |= 0x10000000;
        if (reg & 0x10) cause |= 0x08000000;
    }
    if (intsr & 0x40) { /* DSP */
        reg = __IntDSPRegs[5];
        if (reg & 0x8) cause |= 0x04000000;
        if (reg & 0x20) cause |= 0x02000000;
        if (reg & 0x80) cause |= 0x01000000;
    }
    if (intsr & 0x20) { /* AI */
        reg = __IntAIRegs[0];
        if (reg & 0x8) cause |= 0x00800000;
    }
    if (intsr & 0x10) { /* EXI */
        reg = __IntEXIRegs[0];
        if (reg & 0x2) cause |= 0x00400000;
        if (reg & 0x8) cause |= 0x00200000;
        if (reg & 0x800) cause |= 0x00100000;
        reg = __IntEXIRegs[5];
        if (reg & 0x2) cause |= 0x00080000;
        if (reg & 0x8) cause |= 0x00040000;
        if (reg & 0x800) cause |= 0x00020000;
        reg = __IntEXIRegs[10];
        if (reg & 0x2) cause |= 0x00010000;
        if (reg & 0x8) cause |= 0x00008000;
    }
    if (intsr & 0x2000) cause |= 0x00000020; /* HSP */
    if (intsr & 0x1000) cause |= 0x00000040; /* debug */
    if (intsr & 0x400) cause |= 0x00001000;  /* PE finish */
    if (intsr & 0x200) cause |= 0x00002000;  /* PE token */
    if (intsr & 0x100) cause |= 0x00000080;  /* VI */
    if (intsr & 0x8) cause |= 0x00000800;    /* SI */
    if (intsr & 0x4) cause |= 0x00000400;    /* DI */
    if (intsr & 0x2) cause |= 0x00000200;    /* reset switch */
    if (intsr & 0x800) cause |= 0x00004000;  /* CP */
    if (intsr & 0x1) cause |= 0x00000100;    /* error */

    unmasked = cause & ~(OS_INTERRUPT_MASK_GLOBAL | OS_INTERRUPT_MASK_LOCAL);
    if (unmasked != 0) {
        for (prio = InterruptPrioTable;; prio++) {
            if (unmasked & *prio) {
                interrupt = (__OSInterrupt)__cntlzw(unmasked & *prio);
                break;
            }
        }
        if ((handler = InterruptHandlerTable[interrupt]) != NULL) {
            if (interrupt > __OS_INTERRUPT_MEM_ADDRESS) {
                __OSLastInterrupt = interrupt;
                __OSLastInterruptTime = OSGetTime();
                __OSLastInterruptSrr0 = context->srr0;
            }
            OSDisableScheduler();
            handler(interrupt, context);
            OSEnableScheduler();
            __OSReschedule();
            OSLoadContext(context);
        }
    }
    OSLoadContext(context);
}

/* The external interrupt exception handler: saves the rest of the GPRs and the GQRs, then goes
   to __OSDispatchInterrupt (which never returns). */
static asm void ExternalInterruptHandler(register __OSException exception, register OSContext *context) {
    nofralloc
    stw r0, 0x0(context)
    stw r1, 0x4(context)
    stw r2, 0x8(context)
    stmw r6, 0x18(context)
    mfspr r0, 913 /* GQR1 */
    stw r0, 0x1A8(context)
    mfspr r0, 914
    stw r0, 0x1AC(context)
    mfspr r0, 915
    stw r0, 0x1B0(context)
    mfspr r0, 916
    stw r0, 0x1B4(context)
    mfspr r0, 917
    stw r0, 0x1B8(context)
    mfspr r0, 918
    stw r0, 0x1BC(context)
    mfspr r0, 919 /* GQR7 */
    stw r0, 0x1C0(context)
    stwu r1, -8(r1)
    b __OSDispatchInterrupt
}
