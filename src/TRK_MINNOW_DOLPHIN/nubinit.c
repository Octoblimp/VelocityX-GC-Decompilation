/* MetroTRK: nub start-up and shutdown. */

#include <dolphin/trk.h>

s32 gTRKBigEndian; /* 1 when the target is big-endian (always, on the GameCube) */

/* Built with -inline deferred: functions come out in reverse source order, and the endian
   check defined last is still inlined into TRKInitializeNub. */

static inline s32 TRK_InitializeEndian(void);

/* Detects the host byte order, then brings up the event queue, message buffers, dispatcher,
   UART, serial handler and target. Returns the first error. */
s32 TRKInitializeNub(void) {
    s32 result;
    s32 uartErr;

    result = 0;
    result = TRK_InitializeEndian();

    if (result == 0) {
        usr_put_initialize();
    }
    if (result == 0) {
        result = TRKInitializeEventQueue();
    }
    if (result == 0) {
        result = TRKInitializeMessageBuffers();
    }
    if (result == 0) {
        result = TRKInitializeDispatcher();
    }
    if (result == 0) {
        uartErr = TRKInitializeIntDrivenUART(0xE100, 1, 0, &gTRKInputPendingPtr);
        TRKTargetSetInputPendingPtr(gTRKInputPendingPtr);
        if (uartErr != 0) {
            result = uartErr;
        }
    }
    if (result == 0) {
        result = TRKInitializeSerialHandler();
    }
    if (result == 0) {
        result = TRKInitializeTarget();
    }
    return result;
}

/* Shuts down the TRK debugger nub by terminating its serial handler. */
s32 TRKTerminateNub(void) {
    TRKTerminateSerialHandler();
    return 0;
}

/* Shows the MetroTRK debugger banner on the board display. */
void TRKNubWelcome(void) {
    TRK_board_display("MetroTRK for GAMECUBE v0.10");
}

/* Returns 1 if the byte order is neither big- nor little-endian. */
static inline s32 TRK_InitializeEndian(void) {
    u8 bendian[4];
    s32 result = 0;
    gTRKBigEndian = 1;
    bendian[0] = 0x12;
    bendian[1] = 0x34;
    bendian[2] = 0x56;
    bendian[3] = 0x78;
    if (*(u32 *)bendian == 0x12345678) {
        gTRKBigEndian = 1;
    } else if (*(u32 *)bendian == 0x78563412) {
        gTRKBigEndian = 0;
    } else {
        result = 1;
    }
    return result;
}
