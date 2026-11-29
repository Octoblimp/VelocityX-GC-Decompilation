/* Dolphin SDK EXI library: UART (debug serial output) setup. */

#include "common.h"

extern s32 BarnacleEnabled;
extern s32 Enabled;
extern s32 Chan;
extern s32 Dev;
u32 OSGetConsoleType(void);

/* Initializes the EXI UART debug channel: returns 0 if already enabled (magic value present) or newly enabled on a development console, 2 if the console isn't a dev unit. */
s32 InitializeUART(void) {
    if ((u32) (BarnacleEnabled + 0x5A010000) == 0x5AU) {
        return 0;
    }
    if (!(OSGetConsoleType() & 0x10000000)) {
        Enabled = 0;
        return 2;
    }
    Enabled = 0xA5FF005A;
    Chan = 0;
    Dev = 1;
    return 0;
}
