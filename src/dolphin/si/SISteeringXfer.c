/* Dolphin SDK SI library: steering wheel SI transfers. */

#include "common.h"
#include <dolphin/os/OSContext.h>

s32 SITransfer(s32, void *, u32, void *, u32, void *, s64);
extern u8 __SISteering[160];
extern s32 __SIResetSteering;
s32 __SISteeringTransfer(s32 chan, s32 outputBytes, s32 inputBytes, s32 proc);
void __OSReschedule(void);
s32 SIGetTypeAsync(s32, void *);
static void TypeAndStatusCallback(s32 chan, u32 type);

#pragma optimization_level 2

/* Steering channel interrupt handler: records the transfer result, then runs the channel's pending proc and callback. Does nothing while a reset is in progress. */
static void __SISteeringHandler(s32 chan, u32 error, void *context) {
    f64 ctx[0x2D0 / 8];
    SISteeringControl *steering = (SISteeringControl *)(__SISteering + chan * sizeof(SISteeringControl));

    if (__SIResetSteering == 0) {
        if (error & 8) {
            steering->ret = SI_STEERING_ERR_NO_STEERING;
        } else if (error & 7) {
            steering->ret = -3;
        } else {
            steering->ret = 0;
        }

        if (steering->proc != NULL) {
            void (*proc)(s32) = steering->proc;
            steering->proc = NULL;
            proc(chan);
        }

        if (steering->callback != NULL) {
            void (*callback)(s32, s32);
            OSClearContext((OSContext *)ctx);
            OSSetCurrentContext((OSContext *)ctx);
            callback = steering->callback;
            steering->callback = NULL;
            callback(chan, steering->ret);
            OSClearContext((OSContext *)ctx);
            OSSetCurrentContext(context);
        }
    }
}

/* SI type-and-status callback for the steering wheel: starts the queued SI transfer
 * if a steering wheel is connected, or invokes the error/completion callbacks. */
static void TypeAndStatusCallback(s32 chan, u32 type) {
    SISteeringControl *steering = (SISteeringControl *)(__SISteering + chan * sizeof(SISteeringControl));
    OSContext *oldContext;
    f64 exceptionContext[0x2D0 / 8];

    if (__SIResetSteering == 0) {
        if ((type & SI_TYPE_MASK) == SI_GC_STEERING) {
            if (SITransfer(chan, steering->output, steering->outputBytes, steering->input,
                           steering->inputBytes, __SISteeringHandler, 0)) {
                return;
            }
            steering->ret = SI_STEERING_ERR_TRANSFER;
        } else {
            steering->ret = SI_STEERING_ERR_NO_STEERING;
        }

        if (steering->proc != NULL) {
            void (*proc)(s32) = steering->proc;
            steering->proc = NULL;
            proc(chan);
        }

        if (steering->callback != NULL) {
            void (*callback)(s32, s32);
            oldContext = OSGetCurrentContext();
            OSClearContext((OSContext *)exceptionContext);
            OSSetCurrentContext((OSContext *)exceptionContext);
            callback = steering->callback;
            steering->callback = NULL;
            callback(chan, steering->ret);
            OSClearContext((OSContext *)exceptionContext);
            OSSetCurrentContext(oldContext);
            __OSReschedule();
        }
    }
}

/* Queues a steering wheel SI transfer on a channel: stores byte counts and the completion proc, then fetches the type to start it. */
s32 __SISteeringTransfer(s32 chan, s32 outputBytes, s32 inputBytes, s32 proc) {
    s32 enabled;
    SISteeringControl *steering = (SISteeringControl *)(__SISteering + chan * sizeof(SISteeringControl));
    enabled = OSDisableInterrupts();
    *(s32 *)&steering->proc = proc;
    steering->outputBytes = outputBytes;
    steering->inputBytes = inputBytes;
    SIGetTypeAsync(chan, TypeAndStatusCallback);
    OSRestoreInterrupts(enabled);
    return 0;
}
