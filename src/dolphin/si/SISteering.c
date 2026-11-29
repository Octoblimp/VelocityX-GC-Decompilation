/* Dolphin SDK SI library: steering wheel reset. */

#include "common.h"

static void DefaultCallback(void);
static void ResetProc();
void __SISteeringEnable(s32);
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
s32 __SISteeringTransfer(s32 chan, s32 outputBytes, s32 inputBytes, s32 proc);

#pragma optimization_level 2

SISteeringControl __SISteering[4];  /* per channel */
s32 __SIResetSteering;

/* Default no-op callback installed when no user callback is registered. */
static void DefaultCallback(void) {
}

/* Reset transfer completion proc: re-enables polling on the channel if its last transfer succeeded and no reset is in progress. */
static void ResetProc(s32 chan) {
    SISteeringControl *steering = &__SISteering[chan];

    if (steering->ret == 0 && __SIResetSteering == 0) {
        __SISteeringEnable(chan);
    }
}

/* Starts a steering reset on a channel: claims the channel's callback slot (or fails with -2 if a reset is already pending), then transfers the reset command. */
s32 SIResetSteeringAsync(s32 chan, void *callback) {
    SISteeringControl *steering;
    s32 ret;
    s32 level;
    void *cb;
    u32 pad[2];

    steering = &__SISteering[chan];
    cb = callback != NULL ? callback : DefaultCallback;
    level = OSDisableInterrupts();
    if (steering->callback != NULL) {
        ret = SI_STEERING_ERR_TRANSFER;
    } else {
        steering->callback = cb;
        ret = 0;
    }
    OSRestoreInterrupts(level);
    if (ret != 0) {
        return ret;
    }
    steering->output[0] = 0xFF;
    return __SISteeringTransfer(chan, 1, 3, (s32)ResetProc);
}
