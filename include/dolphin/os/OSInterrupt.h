#ifndef DOLPHIN_OS_OSINTERRUPT_H
#define DOLPHIN_OS_OSINTERRUPT_H

/* External interrupt sources, their masks and handlers (the parts of the SDK's OSInterrupt.h used here).
   OSDisableInterrupts/OSRestoreInterrupts are in <dolphin/os.h>. */

#include <dolphin/os.h>
#include <dolphin/os/OSException.h>

typedef s16 __OSInterrupt;
typedef void (*__OSInterruptHandler)(__OSInterrupt interrupt, OSContext *context);
typedef u32 OSInterruptMask;

#define __OS_INTERRUPT_MEM_0       0
#define __OS_INTERRUPT_MEM_1       1
#define __OS_INTERRUPT_MEM_2       2
#define __OS_INTERRUPT_MEM_3       3
#define __OS_INTERRUPT_MEM_ADDRESS 4
#define __OS_INTERRUPT_PI_DI       21

/* One bit per interrupt, highest priority in the MSB so cntlzw gives the interrupt number. */
#define OS_INTERRUPTMASK(interrupt) (0x80000000u >> (interrupt))
#define OS_INTERRUPTMASK_MEM_0       OS_INTERRUPTMASK(__OS_INTERRUPT_MEM_0)
#define OS_INTERRUPTMASK_MEM_1       OS_INTERRUPTMASK(__OS_INTERRUPT_MEM_1)
#define OS_INTERRUPTMASK_MEM_2       OS_INTERRUPTMASK(__OS_INTERRUPT_MEM_2)
#define OS_INTERRUPTMASK_MEM_3       OS_INTERRUPTMASK(__OS_INTERRUPT_MEM_3)
#define OS_INTERRUPTMASK_MEM_ADDRESS OS_INTERRUPTMASK(__OS_INTERRUPT_MEM_ADDRESS)
#define OS_INTERRUPTMASK_MEM_RESET \
    (OS_INTERRUPTMASK_MEM_0 | OS_INTERRUPTMASK_MEM_1 | OS_INTERRUPTMASK_MEM_2 | OS_INTERRUPTMASK_MEM_3)
#define OS_INTERRUPTMASK_PI_DI       OS_INTERRUPTMASK(__OS_INTERRUPT_PI_DI)

BOOL OSEnableInterrupts(void);

__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler);
__OSInterruptHandler __OSGetInterruptHandler(__OSInterrupt interrupt);
void __OSInterruptInit(void);
OSInterruptMask __OSMaskInterrupts(OSInterruptMask mask);
OSInterruptMask __OSUnmaskInterrupts(OSInterruptMask mask);
void __OSDispatchInterrupt(__OSException exception, OSContext *context);

/* The last interrupt dispatched, for the unhandled exception report. */
extern volatile __OSInterrupt __OSLastInterrupt;
extern volatile u32 __OSLastInterruptSrr0;
extern volatile OSTime __OSLastInterruptTime;

#endif
