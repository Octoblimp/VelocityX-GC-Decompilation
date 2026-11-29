#ifndef DOLPHIN_OS_OSEXCEPTION_H
#define DOLPHIN_OS_OSEXCEPTION_H

/* Processor exception numbers and the OS handler table (the parts of the SDK's OSException.h used here). */

#include <dolphin/os.h>

typedef u8 __OSException;
typedef void (*__OSExceptionHandler)(__OSException exception, OSContext *context);

#define __OS_EXCEPTION_SYSTEM_RESET         0
#define __OS_EXCEPTION_MACHINE_CHECK        1
#define __OS_EXCEPTION_DSI                  2
#define __OS_EXCEPTION_ISI                  3
#define __OS_EXCEPTION_EXTERNAL_INTERRUPT   4
#define __OS_EXCEPTION_ALIGNMENT            5
#define __OS_EXCEPTION_PROGRAM              6
#define __OS_EXCEPTION_FLOATING_POINT       7
#define __OS_EXCEPTION_DECREMENTER          8
#define __OS_EXCEPTION_SYSTEM_CALL          9
#define __OS_EXCEPTION_TRACE                10
#define __OS_EXCEPTION_PERFORMACE_MONITOR   11
#define __OS_EXCEPTION_BREAKPOINT           12
#define __OS_EXCEPTION_SYSTEM_INTERRUPT     13
#define __OS_EXCEPTION_THERMAL_INTERRUPT    14
#define __OS_EXCEPTION_MAX                  15

__OSExceptionHandler __OSSetExceptionHandler(__OSException exception, __OSExceptionHandler handler);
__OSExceptionHandler __OSGetExceptionHandler(__OSException exception);

/* OSError.c */
typedef u16 OSError;
typedef void (*OSErrorHandler)(OSError error, OSContext *context, ...);
#define OS_ERROR_MACHINE_CHECK 1
OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler);
void OSReport(const char *msg, ...);

/* The debugger's printf (no-op on retail hardware). */
void DBPrintf(const char *fmt, ...);

#endif
