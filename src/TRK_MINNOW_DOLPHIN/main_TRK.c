/* MetroTRK: entry point. */

#include <dolphin/trk.h>

static s32 TRK_mainError;

/* Initializes the nub, runs its main loop and shuts it down, recording the result. */
void TRK_main(void) {
    s32 result;
    result = TRKInitializeNub();
    TRK_mainError = result;
    if (result == 0) {
        TRKNubWelcome();
        TRKNubMainLoop();
    }
    TRK_mainError = TRKTerminateNub();
}
