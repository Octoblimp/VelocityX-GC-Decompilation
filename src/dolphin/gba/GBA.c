/* Dolphin SDK GBA library: initialisation and the short (status/reset) JOY bus commands. */

#include "GBAPriv.h"
#include <dolphin/os/OSAlarm.h>
#include <dolphin/os/OSReset.h>
#include <dolphin/os/OSThread.h>

#define GBA_CMD_STATUS 0x00
#define GBA_CMD_RESET  0xFF

static BOOL OnReset(BOOL final);

/* static, as in the SDK (it also puts SecParams first in .bss). 32-byte aligned because
   GBAKey.c flushes and invalidates it for the DSP. */
static GBASecParam SecParams[GBA_MAX_CHAN] __attribute__((aligned(32)));
GBAControl __GBA[GBA_MAX_CHAN];
BOOL __GBAReset;

static OSResetFunctionInfo ResetFunctionInfo = {OnReset, 127};

/* ShortCommandProc in the SDK: checks the 3-byte reply and hands the status byte back. */
static void ShortCommandProc(s32 chan) {
    GBAControl *gba = &__GBA[chan];

    if (gba->ret != GBA_READY) {
        return;
    }
    if (gba->input[0] != 0 || gba->input[1] != 4) {
        gba->ret = GBA_NOT_READY;
        return;
    }
    *gba->status = gba->input[2] & GBA_JSTAT_MASK;
}

void GBAInit(void) {
    GBAControl *gba;
    s32 chan;

    for (chan = 0; chan < GBA_MAX_CHAN; chan++) {
        gba = &__GBA[chan];
        gba->delay = OSMicrosecondsToTicks(60);
        OSInitThreadQueue(&gba->threadQueue);
        gba->param = &SecParams[chan];
    }
    OSInitAlarm();
    DSPInit();
    __GBAReset = FALSE;
    OSRegisterResetFunction(&ResetFunctionInfo);
}

s32 GBAGetStatusAsync(s32 chan, u8 *status, GBACallback callback) {
    GBAControl *gba = &__GBA[chan];

    if (gba->callback != NULL) {
        return GBA_BUSY;
    }
    gba->output[0] = GBA_CMD_STATUS;
    gba->status = status;
    gba->callback = callback;
    return __GBATransfer(chan, 1, 3, ShortCommandProc);
}

s32 GBAGetStatus(s32 chan, u8 *status) {
    GBAControl *gba = &__GBA[chan]; /* unused, but it sizes the stack frame */
    s32 ret;

    ret = GBAGetStatusAsync(chan, status, (GBACallback)__GBASyncCallback);
    if (ret != GBA_READY) {
        return ret;
    }
    return __GBASync(chan);
}

s32 GBAResetAsync(s32 chan, u8 *status, GBACallback callback) {
    GBAControl *gba = &__GBA[chan];

    if (gba->callback != NULL) {
        return GBA_BUSY;
    }
    gba->output[0] = GBA_CMD_RESET;
    gba->status = status;
    gba->callback = callback;
    return __GBATransfer(chan, 1, 3, ShortCommandProc);
}

s32 GBAReset(s32 chan, u8 *status) {
    GBAControl *gba = &__GBA[chan]; /* unused, but it sizes the stack frame */
    s32 ret;

    ret = GBAResetAsync(chan, status, (GBACallback)__GBASyncCallback);
    if (ret != GBA_READY) {
        return ret;
    }
    return __GBASync(chan);
}

/* OnReset in the SDK: stops every transfer callback from running once a reset starts. */
static BOOL OnReset(BOOL final) {
    __GBAReset = TRUE;
    return TRUE;
}
