/* Dolphin SDK OS library: debug output, panics and the fatal exception report. */

#include <dolphin/os.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSException.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSThread.h>
#include <dolphin/base/PPCArch.h>
#include <stdarg.h>

#define OS_ERROR_PROTECTION 15 /* memory protection, raised by OSMemory's MI interrupt handler */
#define OS_ERROR_MAX        16

#define SRR1_RI 0x00000002 /* the exception is recoverable */

volatile u16 __DSPRegs[32] : 0xCC005000;
volatile u32 __DIRegs[16] : 0xCC006000;

int vprintf(const char *fmt, va_list args);

OSErrorHandler __OSErrorTable[OS_ERROR_MAX];

void OSReport(const char *msg, ...) {
    va_list args;

    va_start(args, msg);
    vprintf(msg, args);
    va_end(args);
}

/* Prints the message with its source location and a back trace of at most 16 frames, then halts. */
void OSPanic(const char *file, int line, const char *msg, ...) {
    va_list args;
    u32 i;
    u32 *p;

    OSDisableInterrupts();
    va_start(args, msg);
    vprintf(msg, args);
    va_end(args);
    OSReport(" in \"%s\" on line %d.\n", file, line);

    OSReport("\nAddress:      Back Chain    LR Save\n");
    for (i = 0, p = (u32 *)OSGetStackPointer(); p && (u32)p != 0xFFFFFFFF && i++ < 16; p = (u32 *)*p) {
        OSReport("0x%08x:   0x%08x    0x%08x\n", p, p[0], p[1]);
    }
    PPCHalt();
}

/* Installs a handler for an OS error (exception number or OS_ERROR_*); returns the previous one. */
OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler) {
    OSErrorHandler oldHandler;

    oldHandler = __OSErrorTable[error];
    __OSErrorTable[error] = handler;
    return oldHandler;
}

/* Called for any exception without an OS handler: hands it to the application's error handler, or
   dumps the processor state and halts. */
void __OSUnhandledException(__OSException exception, OSContext *context, u32 dsisr, u32 dar) {
    if (!(context->srr1 & SRR1_RI)) {
        OSReport("Non-recoverable Exception %d", exception);
    } else {
        if (__OSErrorTable[exception]) {
            OSDisableScheduler();
            __OSErrorTable[exception](exception, context, dsisr, dar);
            OSEnableScheduler();
            __OSReschedule();
            OSLoadContext(context);
        }

        /* A decrementer exception nobody handles is harmless: just resume. */
        if (exception == __OS_EXCEPTION_DECREMENTER) {
            OSLoadContext(context);
        }

        OSReport("Unhandled Exception %d", exception);
    }

    OSReport("\n");
    OSDumpContext(context);
    OSReport("\nDSISR = 0x%08x                   DAR  = 0x%08x\n", dsisr, dar);
    OSReport("TB = 0x%016llx\n", OSGetTime());

    switch (exception) {
    case __OS_EXCEPTION_DSI:
        OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access invalid address 0x%x (read from DAR)\n",
                 context->srr0, dar);
        break;
    case __OS_EXCEPTION_ISI:
        OSReport("\nAttempted to fetch instruction from invalid address 0x%x (read from SRR0)\n", context->srr0);
        break;
    case __OS_EXCEPTION_ALIGNMENT:
        OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access unaligned address 0x%x (read from DAR)\n",
                 context->srr0, dar);
        break;
    case __OS_EXCEPTION_PROGRAM:
        OSReport("\nProgram exception : Possible illegal instruction/operation at or around 0x%x (read from SRR0)\n",
                 context->srr0, dar);
        break;
    case OS_ERROR_PROTECTION:
        OSReport("\n");
        OSReport("AI DMA Address =   0x%04x%04x\n", __DSPRegs[0x18], __DSPRegs[0x19]);
        OSReport("ARAM DMA Address = 0x%04x%04x\n", __DSPRegs[0x10], __DSPRegs[0x11]);
        OSReport("DI DMA Address =   0x%08x\n", __DIRegs[5]);
        break;
    }

    OSReport("\nLast interrupt (%d): SRR0 = 0x%08x  TB = 0x%016llx\n", __OSLastInterrupt, __OSLastInterruptSrr0,
             __OSLastInterruptTime);
    PPCHalt();
}
