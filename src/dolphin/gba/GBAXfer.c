/* Dolphin SDK GBA library: the SI transfer engine every GBA command runs through. */

#include "GBAPriv.h"
#include <dolphin/si.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSThread.h>

#define SI_GBA 0x00040000 /* SIGetType: a GBA on the JOY bus */

static void __GBAHandler(s32 chan, u32 error, OSContext *context) {
    GBAControl *gba = &__GBA[chan];
    GBATransferCallback proc;
    GBACallback callback;
    OSContext exceptionContext;

    if (__GBAReset) {
        return;
    }
    if (error & 0xF) {
        gba->ret = GBA_NOT_READY;
    } else {
        gba->ret = GBA_READY;
    }

    if (gba->proc != NULL) {
        proc = gba->proc;
        gba->proc = NULL;
        proc(chan);
    }

    if (gba->callback != NULL) {
        /* the callback may use the FPU, so give it a context of its own */
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        callback = gba->callback;
        gba->callback = NULL;
        callback(chan, gba->ret);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
    }
}

void __GBASyncCallback(s32 chan) {
    OSWakeupThread(&__GBA[chan].threadQueue);
}

s32 __GBASync(s32 chan) {
    GBAControl *gba = &__GBA[chan];
    BOOL enabled;
    s32 ret;

    enabled = OSDisableInterrupts();
    while (gba->callback != NULL) {
        OSSleepThread(&gba->threadQueue);
    }
    ret = gba->ret;
    OSRestoreInterrupts(enabled);
    return ret;
}

/* TypeAndStatusCallback in the SDK: once the device type is known, start the transfer if a GBA
   is attached, or fail the command right away. */
static void TypeAndStatusCallback(s32 chan, u32 type) {
    GBAControl *gba = &__GBA[chan];
    GBATransferCallback proc;
    GBACallback callback;
    OSContext *context;
    OSContext exceptionContext;

    if (__GBAReset) {
        return;
    }
    if ((type & 0xFF) != 0 || (type & 0xFFFF0000) != SI_GBA) {
        gba->ret = GBA_NOT_READY;
    } else if (SITransfer(chan, gba->output, gba->outputBytes, gba->input, gba->inputBytes, __GBAHandler,
                          gba->delay)) {
        return;
    } else {
        gba->ret = GBA_BUSY;
    }

    if (gba->proc != NULL) {
        proc = gba->proc;
        gba->proc = NULL;
        proc(chan);
    }

    if (gba->callback != NULL) {
        context = OSGetCurrentContext();
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        callback = gba->callback;
        gba->callback = NULL;
        callback(chan, gba->ret);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
        __OSReschedule();
    }
}

s32 __GBATransfer(s32 chan, s32 outputBytes, s32 inputBytes, GBATransferCallback proc) {
    BOOL enabled;
    GBAControl *gba = &__GBA[chan];

    enabled = OSDisableInterrupts();
    gba->proc = proc;
    gba->outputBytes = outputBytes;
    gba->inputBytes = inputBytes;
    SIGetTypeAsync(chan, TypeAndStatusCallback);
    OSRestoreInterrupts(enabled);
    return GBA_READY;
}

OSTime __GBASetDelay(s32 chan, OSTime delay) {
    GBAControl *gba = &__GBA[chan];
    OSTime oldDelay;

    oldDelay = gba->delay;
    gba->delay = delay;
    return oldDelay;
}
