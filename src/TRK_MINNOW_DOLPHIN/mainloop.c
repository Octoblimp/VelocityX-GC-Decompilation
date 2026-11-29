/* MetroTRK: the debug nub's main event loop. */

#include <dolphin/trk.h>

/* Polls for and dispatches TRK events (requests, interrupts, support requests, shutdown), reads host
   input when idle or when input is pending, and resumes the target when it is not stopped. */
void TRKNubMainLoop(void) {
    TRKEvent event;
    s32 isShutdownRequested;
    s32 isIdle;
    isShutdownRequested = 0;
    isIdle = 0;
    while (isShutdownRequested == 0) {
        if (TRKGetNextEvent(&event) != 0) {
            isIdle = 0;
            switch (event.type) {
            case TRK_EVENT_NULL: break;
            case TRK_EVENT_REQUEST: TRKDispatchMessage(TRKGetBuffer((s32)event.data)); break;
            case TRK_EVENT_SHUTDOWN: isShutdownRequested = 1; break;
            case TRK_EVENT_BREAKPOINT:
            case TRK_EVENT_EXCEPTION: TRKTargetInterrupt(&event); break;
            case TRK_EVENT_SUPPORT: TRKTargetSupportRequest(); break;
            default: break;
            }
            TRKDestructEvent(&event);
        } else if (isIdle == 0 || *gTRKInputPendingPtr != 0) {
            isIdle = 1;
            TRKGetInput();
        } else {
            if (TRKTargetStopped() == 0) TRKTargetContinue();
            isIdle = 0;
        }
    }
}
