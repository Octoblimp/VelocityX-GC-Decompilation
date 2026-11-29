/* MetroTRK: resuming the stopped program. */

#include <dolphin/trk.h>

/* Resumes the program: releases the EXI2 port, switches to the program's context and runs it,
   and reserves the port again once the debugger is re-entered. */
s32 TRKTargetContinue(void) {
    TRKTargetSetStopped(0);
    UnreserveEXI2Port();
    TRKSwapAndGo();
    ReserveEXI2Port();
    return 0;
}
