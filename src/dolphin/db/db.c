/* Dolphin SDK DB library: hooks the debugger interface's exception destination. */

#include <dolphin/db.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/base/PPCArch.h>

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma optimization_level 1

#define MSR_IR 0x20 /* instruction address translation */
#define MSR_DR 0x10 /* data address translation */

/* .sbss is laid out in reverse declaration order. */
BOOL DBVerbose;
DBInterface *__DBInterface;

char str_DBExceptionDestination[] = "DBExceptionDestination\n";

void __DBExceptionDestination(void);

void DBInit(void) {
    __DBInterface = (DBInterface *)(OS_BASE_CACHED | OS_DBINTERFACE_ADDR);
    __DBInterface->ExceptionDestination = (void (*)(void))((u32)__DBExceptionDestination - OS_BASE_CACHED);
    DBVerbose = TRUE;
}

/* Runs with translation on: dumps the context the debugger stub saved and halts. */
void __DBExceptionDestinationAux(void) {
    s32 contextPhys = *(s32 *)OS_CURRENTCONTEXT_PADDR;
    s32 contextCached = contextPhys + OS_BASE_CACHED;
    s32 pad[2];

    OSReport(str_DBExceptionDestination, contextPhys);
    OSDumpContext((OSContext *)contextCached);
    PPCHalt();
    pad[0] = 0;
}

/* Entered from the debugger stub in real mode: turn address translation back on first. */
void __DBExceptionDestination(void) {
    u32 msr = __mfmsr();
    __mtmsr(msr | MSR_IR | MSR_DR);
    __DBExceptionDestinationAux();
}

BOOL __DBIsExceptionMarked(__OSException exception) {
    return __DBInterface->exceptionMask & (1 << exception);
}

/* The release build discards debugger output. */
void DBPrintf(const char *fmt, ...) {
}
