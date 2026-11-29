/* Dolphin SDK SI library: steering wheel auto-polling and force feedback commands. */

#include "common.h"

void OSClearContext(void *);
void OSSetCurrentContext(void *);
extern u8 __SISteering[160];
void __SISteeringEnable(s32);
s32 SIRegisterPollingHandler(void *);
s32 SIUnregisterPollingHandler(void *);
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
s32 SIGetResponse(s32, void *);
void SISetCommand(s32, s32);
u32 SIEnablePolling(u32);
static void SamplingHandler(void *, void *);
void SITransferCommands(void);

static u32 SamplingCallback;    /* void (*)(void), run after each steering poll */
s32 __SISteeringEnableBits;     /* SI channel bits being polled */

/* Enable polling of the steering-wheel controller on a SI channel: record
   the channel bit, flush any pending response, send the 0x300680 command and
   update the polling mask. */
void __SISteeringEnable(s32 chan)
{
  u8 response[0xC];
  u32 chanBit;
  chanBit = 0x80000000U >> chan;
  if (!(__SISteeringEnableBits & chanBit))
  {
    __SISteeringEnableBits |= chanBit;
    SIGetResponse(chan, response);
    SISetCommand(chan, chanBit = 0x300680);
    SIEnablePolling(__SISteeringEnableBits);
  }
}

/* Per-channel steering wheel SI state (0x28 bytes). */
typedef struct SteeringChan {
    u8 pad_00[0x18];
    s32 result; /* last result code */
    u8 pad_1C[0xC];
} SteeringChan;

/* Decoded wheel packet written by SIReadSteering. */
typedef struct SteeringStatus {
    u16 buttons;
    u8 b2;
    u8 wheel;
    u8 b4;
    u8 b5;
    u8 b6;
    u8 b7;
    s8 result;
} SteeringStatus;

/* Reads the steering wheel's SI response for a channel: decodes it into the status buffer
   and returns the channel's result code (0 ok, -1 no device, -2 busy, -3 bad response). */
s32 SIReadSteering(s32 chan, SteeringStatus *status) {
    u32 resp[2];
    s32 enabled;
    SteeringChan *dev;
    u32 chanBit;
    s32 ret;

    enabled = OSDisableInterrupts();
    dev = (SteeringChan *)(__SISteering + chan * 0x28);
    chanBit = 0x80000000U >> chan;
    if (SIIsChanBusy(chan)) {
        dev->result = -2;
    } else if (!(__SISteeringEnableBits & chanBit)) {
        dev->result = -1;
    } else if (SIGetStatus(chan) & 8) {
        SIGetResponse(chan, resp);
        SIDisablePolling(chanBit);
        __SISteeringEnableBits &= ~chanBit;
        dev->result = -1;
    } else if (!SIGetResponse(chan, resp) || (resp[0] & 0x80000000)) {
        dev->result = -3;
    } else {
        dev->result = 0;
        if (status) {
            status->buttons = resp[0] >> 16;
            status->b2 = resp[0] >> 8;
            status->wheel = (u8)resp[0] - 0x80;
            status->b4 = resp[1] >> 24;
            status->b5 = resp[1] >> 16;
            status->b6 = resp[1] >> 8;
            status->b7 = resp[1];
        }
    }
    if (status) {
        status->result = (s8)dev->result;
    }
    ret = dev->result;
    OSRestoreInterrupts(enabled);
    return ret;
}

/* Runs the registered sampling callback on a scratch OS context, then restores the interrupted context. */
static void SamplingHandler(void *interruptType, void *interruptedContext) {
    u8 scratchContext[0x2c8];

    if (SamplingCallback != 0) {
        OSClearContext(scratchContext);
        OSSetCurrentContext(scratchContext);
        ((void (*)(void))SamplingCallback)();
        OSClearContext(scratchContext);
        OSSetCurrentContext(interruptedContext);
    }
}

/* Sets the steering sampling callback, (un)registering the SI polling handler; returns the previous callback. */
u32 SISetSteeringSamplingCallback(u32 callback) {
    u32 prevCallback;

    prevCallback = SamplingCallback;
    SamplingCallback = callback;
    if (callback != 0U) {
        SIRegisterPollingHandler(&SamplingHandler);
    } else {
        SIUnregisterPollingHandler(&SamplingHandler);
    }
    return prevCallback;
}

/* Sends a steering-wheel force command to the controller on `chan`:
   `motorMode` selects the mode bits (0x600) and `force` (-128..128) the strength. */
void SIControlSteering(s32 chan, s32 motorMode, s32 force) {
    s32 intrEnabled;
    u32 command;

    motorMode &= 0x600;
    if (force <= -0x80) {
        command = 0;
    } else if (force >= 0x80) {
        command = 0x100;
    } else {
        command = force + 0x80;
    }
    command |= motorMode;
    command &= 0x7FF;
    intrEnabled = OSDisableInterrupts();
    if (__SISteeringEnableBits & (0x80000000U >> chan)) {
        command |= 0x300000;
        SISetCommand(chan, command);
        SITransferCommands();
    }
    OSRestoreInterrupts(intrEnabled);
}
