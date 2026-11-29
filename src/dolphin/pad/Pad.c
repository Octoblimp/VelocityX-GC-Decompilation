/* Dolphin SDK PAD library: controller reads, origin/recalibration and resets over SI. */

#include "common.h"

extern s32 g_padRecalibrateStarted;
u32 PADSetSamplingCallback(u32);
void OSRestoreInterrupts();
extern u16 CmdReadOrigin;
static void PADOriginUpdateCallback(s32, s32);
s32 SITransfer();
extern u32 __PADSpec;
extern u32 Spec;
extern void (*MakeStatus)(void);
extern s32 AnalogMode;
extern s32 EnabledBits;
extern s32 WaitingBits;
extern s32 CheckingBits;
extern s32 PendingBits;
extern s32 ResettingBits;
extern s32 RecalibrateBits;
extern u8 Origin[];
extern s32 ResettingChan;
extern void PADTypeAndStatusCallback(s32, u32);
static void UpdateOrigin(s32);
void SIDisablePolling(u32);
void OSSetWirelessID(s32, s32);
typedef struct PADStatus {
    u16 button;
    s8 stickX;
    s8 stickY;
    s8 substickX;
    s8 substickY;
    u8 triggerL;
    u8 triggerR;
    u8 analogA;
    u8 analogB;
    s8 err;
} PADStatus;
static void SPEC0_MakeStatus(s32 chan, PADStatus *status, u32 *data);
static void SPEC1_MakeStatus(s32 chan, u8 *status, u32 *data);
void SPEC2_MakeStatus(s32 chan, u8 *status, u32 *data);
extern s32 Initialized;
extern u32 __PADFixBits;
extern u32 Type[];
extern u8 ResetFunctionInfo[];
void SIRefreshSamplingRate(void);
void OSRegisterResetFunction(void *);
void SIGetTypeAsync(s32, void *);
void *memset(void *, int, unsigned long);
extern void (*SamplingCallback)(void);
void OSClearContext(void *);
void OSSetCurrentContext(void *);
static void SamplingHandler(void *, void *);
void SIRegisterPollingHandler(void *);
void SIUnregisterPollingHandler(void *);
typedef s64 OSTime;
OSTime OSGetTime(void);
BOOL OSDisableInterrupts(void);
extern s32 status;

extern s32 XPatchBits;
/* Normalises the origin (neutral position) read from a controller: clears the
   low nibbles of the analog fields not in use for the current analog mode,
   re-centres the sticks around 0 and patches the X stick of certain devices. */
static void UpdateOrigin(s32 chan) {
    PADStatus *origin;
    u32 mode;
    u32 chanBit;

    chanBit = 0x80000000U >> chan;
    origin = (PADStatus *)(Origin + chan * 0xC);
    mode = AnalogMode & 0x700;
    switch (mode) {
    case 0x0:
    case 0x500:
    case 0x600:
    case 0x700:
        origin->triggerL &= ~15;
        origin->triggerR &= ~15;
        origin->analogA &= ~15;
        origin->analogB &= ~15;
        break;
    case 0x100:
        origin->substickX &= ~15;
        origin->substickY &= ~15;
        origin->analogA &= ~15;
        origin->analogB &= ~15;
        break;
    case 0x200:
        origin->substickX &= ~15;
        origin->substickY &= ~15;
        origin->triggerL &= ~15;
        origin->triggerR &= ~15;
        break;
    case 0x300:
        break;
    case 0x400:
        break;
    }
    origin->stickX -= 0x80;
    origin->stickY -= 0x80;
    origin->substickX -= 0x80;
    origin->substickY -= 0x80;
    if ((XPatchBits & chanBit) && 0x40 < origin->stickX && (SIGetType(chan) & 0xFFFF0000) == 0x09000000) {
        origin->stickX = 0;
    }
}

/* SI callback after reading a controller's origin: enables polling for that channel, then moves on to the next channel waiting to be reset. */
static void PADOriginCallback(s32 chan, u32 error) {
    extern s32 ResettingChan;
    extern s32 ResettingBits;
    extern u8 Origin[];
    extern void PADTypeAndStatusCallback(s32, u32);
    u32 resetChan;
    u32 response[2];
    u32 pad[3];

    if (!(error & 0xF)) {
        UpdateOrigin(ResettingChan);
        resetChan = ResettingChan;
        EnabledBits |= 0x80000000U >> resetChan;
        SIGetResponse(resetChan, response);
        SISetCommand(resetChan, AnalogMode | 0x400000);
        SIEnablePolling(EnabledBits);
    }
    ResettingChan = __cntlzw(ResettingBits);
    if (ResettingChan != 0x20) {
        ResettingBits &= ~(0x80000000U >> ResettingChan);
        memset(Origin + ResettingChan * 0xC, 0, 0xC);
        SIGetTypeAsync(ResettingChan, PADTypeAndStatusCallback);
    }
}

/* Origin-update callback for pad channel chan: when the channel is enabled, refreshes its origin on a non-zero status and, on a disconnect (bit 8), drops it from the enabled, waiting, checking and pending sets and clears its wireless ID. */
static void PADOriginUpdateCallback(s32 chan, s32 status) {
    s32 level;
    u32 mask;
    u8 pad[8];

    if (!(EnabledBits & (mask = 0x80000000U >> chan))) {
        return;
    }
    if (!(status & 0xF)) {
        UpdateOrigin(chan);
    }
    if (status & 8) {
        level = OSDisableInterrupts();
        SIDisablePolling(mask);
        EnabledBits &= ~mask;
        WaitingBits &= ~mask;
        CheckingBits &= ~mask;
        PendingBits &= ~mask;
        OSSetWirelessID(chan, 0);
        OSRestoreInterrupts(level);
    }
}

static void PADProbeCallback(s32 channel, s32 error) {
    struct { u8 pad[0xC]; u32 response[3]; } responseBuffer;
    int nextChannel;

    /* Finishes probing one controller and starts probing the next pending channel. */
    if (!(error & 0xF)) {
        nextChannel = ResettingChan;
        EnabledBits |= 0x80000000U >> nextChannel;
        SIGetResponse(nextChannel, responseBuffer.response);
        SISetCommand(nextChannel, AnalogMode | 0x400000);
        SIEnablePolling(EnabledBits);
        WaitingBits |= 0x80000000U >> ResettingChan;
    }
    ResettingChan = __cntlzw(ResettingBits);
    if (ResettingChan != 0x20) {
        ResettingBits &= ~(0x80000000U >> ResettingChan);
        memset(Origin + ResettingChan * 0xC, 0, 0xC);
        SIGetTypeAsync(ResettingChan, PADTypeAndStatusCallback);
    }
}

static inline void PADDisable(s32 chan) {
    BOOL enabled;
    u32 chanBit;

    enabled = OSDisableInterrupts();
    chanBit = 0x80000000U >> chan;
    SIDisablePolling(chanBit);
    EnabledBits &= ~chanBit;
    WaitingBits &= ~chanBit;
    CheckingBits &= ~chanBit;
    PendingBits &= ~chanBit;
    OSSetWirelessID(chan, 0);
    OSRestoreInterrupts(enabled);
}

/* SI type-check callback for a PAD channel: read controller origin if a standard GC controller is connected, otherwise disable the channel. */
static void PADReceiveCheckCallback(s32 chan, u32 type) {
    u32 deviceType;
    u32 chanBit;

    chanBit = 0x80000000U >> chan;
    if (!(EnabledBits & chanBit)) {
        return;
    }
    WaitingBits &= ~chanBit;
    CheckingBits &= ~chanBit;
    deviceType = type & 0xFFFFFF00;
    if (!(type & 0xF) && (deviceType & 0x80000000) && (deviceType & 0x100000) && (deviceType & 0x40000000) && !(deviceType & 0x04000000) && !(deviceType & 0x80000) && !(deviceType & 0x40000)) {
        SITransfer(chan, &CmdReadOrigin, 1, &Origin[chan * 0xC], 0xA, &PADOriginUpdateCallback, (s64)0);
    } else {
        PADDisable(chan);
    }
}
s32 PADReset(u32 channelMask) {
    s32 interruptState;
    u32 channelsToDisable;
    u32 channelsInUse;

    /* Queue controller resets and start the next pending channel reset. */
    interruptState = OSDisableInterrupts();
    channelMask |= PendingBits;
    PendingBits = 0;
    channelsInUse = WaitingBits | CheckingBits;
    channelMask &= ~channelsInUse;
    ResettingBits |= channelMask;
    channelsToDisable = ResettingBits & EnabledBits;
    EnabledBits &= ~channelMask;
    if ((u32)Spec == PAD_SPEC_4) {
        RecalibrateBits |= channelMask;
    }
    SIDisablePolling(channelsToDisable);
    if (ResettingChan == 0x20) {
        ResettingChan = __cntlzw(ResettingBits);
        if (ResettingChan != 0x20) {
            ResettingBits &= ~(0x80000000U >> ResettingChan);
            memset(Origin + ResettingChan * 0xC, 0, 0xC);
            SIGetTypeAsync(ResettingChan, PADTypeAndStatusCallback);
        }
    }
    OSRestoreInterrupts(interruptState);
    return 1;
}

void PADSetSpec(s32);
s32 PADInit(void) {
    s32 enabled;
    u32 mask;
    u32 disable;
    u32 busy;
    OSTime time;
    u32 *type = Type;

    if (Initialized != 0) {
        return 1;
    }
    if (__PADSpec != 0) {
        PADSetSpec(__PADSpec);
    }
    Initialized = 1;
    if (__PADFixBits != 0) {
        time = OSGetTime();
        *(u16 *)0x800030E0 = ((time & 0xFFFF) + ((time >> 16) & 0xFFFF) + ((time >> 32) & 0xFFFF) + ((time >> 48) & 0xFFFF)) & 0x3FFF;
        RecalibrateBits = 0xF0000000;
    }
    type[16] = ((*(u16 *)0x800030E0 & 0x3FFF) << 8) | 0x4D000000;
    type[17] = ((*(u16 *)0x800030E0 & 0x3FFF) << 8) | 0x4D400000;
    type[18] = ((*(u16 *)0x800030E0 & 0x3FFF) << 8) | 0x4D800000;
    type[19] = ((*(u16 *)0x800030E0 & 0x3FFF) << 8) | 0x4DC00000;
    SIRefreshSamplingRate();
    OSRegisterResetFunction(&ResetFunctionInfo);
    mask = 0xF0000000;
    enabled = OSDisableInterrupts();
    mask |= PendingBits;
    PendingBits = 0;
    busy = WaitingBits | CheckingBits;
    mask &= ~busy;
    ResettingBits |= mask;
    disable = ResettingBits & EnabledBits;
    EnabledBits &= ~mask;
    if (Spec == 4) {
        RecalibrateBits |= mask;
    }
    SIDisablePolling(disable);
    if (ResettingChan == 32) {
        ResettingChan = __cntlzw(ResettingBits);
        if (ResettingChan != 32) {
            ResettingBits &= ~(0x80000000 >> ResettingChan);
            memset((u8 *)type + ResettingChan * 0xC + 0x10, 0, 0xC);
            SIGetTypeAsync(ResettingChan, PADTypeAndStatusCallback);
        }
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

#define CHAN_BIT(c) (0x80000000U >> (c))

s32 PADRead(void *status) {
    s32 response;
    s32 saved;
    s32 saved2;
    s32 mask;
    s32 result = 0;
    s32 i = 0;
    u32 bit;
    u8 *out = status;
    u8 *origin = Origin;

    saved = OSDisableInterrupts();
    do {
        bit = 0x80000000U >> i;
        if (PendingBits & bit) {
            saved2 = OSDisableInterrupts();
            mask = PendingBits & ~(WaitingBits | CheckingBits);
            ResettingBits = ResettingBits | mask;
            PendingBits = 0;
            EnabledBits &= ~mask;
            if (Spec == 4) {
                RecalibrateBits |= mask;
            }
            if (ResettingChan == 0x20) {
                ResettingChan = __cntlzw(ResettingBits);
                if (ResettingChan != 0x20) {
                    ResettingBits &= ~(0x80000000U >> ResettingChan);
                    memset(Origin + ResettingChan * 12, 0, 12);
                    SIGetTypeAsync(ResettingChan, (void (*)())PADTypeAndStatusCallback);
                }
            }
            OSRestoreInterrupts(saved2);
            out[10] = -2;
            memset(out, 0, 10);
        } else if ((ResettingBits & bit) || ResettingChan == i) {
            out[10] = -2;
            memset(out, 0, 10);
        } else if (!(EnabledBits & bit)) {
            out[10] = -1;
            memset(out, 0, 10);
        } else if (SIIsChanBusy(i)) {
            out[10] = -3;
            memset(out, 0, 10);
        } else if (SIGetStatus(i) & 8) {
            SIGetResponse(i, &response);
            if (WaitingBits & bit) {
                out[10] = 0;
                memset(out, 0, 10);
                if (!(CheckingBits & bit)) {
                    CheckingBits |= bit;
                    SIGetTypeAsync(i, (void (*)())PADReceiveCheckCallback);
                }
            } else {
                saved2 = OSDisableInterrupts();
                SIDisablePolling(bit);
                EnabledBits &= ~bit;
                WaitingBits &= ~bit;
                CheckingBits &= ~bit;
                PendingBits &= ~bit;
                OSSetWirelessID(i, 0);
                OSRestoreInterrupts(saved2);
                out[10] = -1;
                memset(out, 0, 10);
            }
        } else {
            if (!(SIGetType(i) & 0x20000000)) {
                result |= bit;
            }
            if (!SIGetResponse(i, &response)) {
                out[10] = -3;
                memset(out, 0, 10);
            } else if (response & 0x80000000) {
                out[10] = -3;
                memset(out, 0, 10);
            } else {
                ((void (*)(void))MakeStatus)();
                if (*(u16 *)out & 0x2000) {
                    out[10] = -3;
                    memset(out, 0, 10);
                    SITransfer(i, &CmdReadOrigin, 1, origin, 10, (void *)PADOriginUpdateCallback, (s64)0);
                } else {
                    out[10] = 0;
                    *(u16 *)out &= ~0x80;
                }
            }
        }
        i++;
        origin += 12;
        out += 12;
    } while (i < 4);
    OSRestoreInterrupts(saved);
    return result;
}

/* Sends a rumble motor command (0 stop, 1 rumble, 2 brake) to the controller on a channel. */
void PADControlMotor(s32 chan, u32 command) {
    BOOL enabled;
    u32 motorCmd;
    s32 type;

    motorCmd = command;
    enabled = OSDisableInterrupts();
    if ((EnabledBits & (0x80000000U >> chan)) && !(SIGetType(chan) & 0x20000000)) {
        if (((u32)Spec < 2U) && (motorCmd == 2)) {
            motorCmd = 0;
        }
        SISetCommand(chan, AnalogMode | 0x400000 | (motorCmd & 3));
        SITransferCommands();
    }
    OSRestoreInterrupts(enabled);
}

/* Selects the controller status decoder (SPEC0, default, or SPEC2 variants) for the given PAD spec number. */
void PADSetSpec(s32 spec) {
    __PADSpec = 0;
    switch (spec) {
    case 0:
        MakeStatus = (void (*)(void))SPEC0_MakeStatus;
        break;
    case 1:
        MakeStatus = (void (*)(void))SPEC1_MakeStatus;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        MakeStatus = (void (*)(void))SPEC2_MakeStatus;
        break;
    }
    Spec = spec;
}

/* Converts a raw SPEC0 controller poll response (data[0] = buttons + triggers,
   data[1] = analog sticks) into a PADStatus: button bits, re-centred sticks, triggers. */
static void SPEC0_MakeStatus(s32 chan, PADStatus *status, u32 *data) {
    status->button = 0;
    status->button |= (data[0] >> 16) & 8 ? 0x100 : 0;
    status->button |= (data[0] >> 16) & 0x20 ? 0x200 : 0;
    status->button |= (data[0] >> 16) & 0x100 ? 0x400 : 0;
    status->button |= (data[0] >> 16) & 1 ? 0x800 : 0;
    status->button |= (data[0] >> 16) & 0x10 ? 0x1000 : 0;
    status->stickX = (s8)(data[1] >> 16);
    status->stickY = (s8)(data[1] >> 24);
    status->substickX = (s8)data[1];
    status->substickY = (s8)(data[1] >> 8);
    status->triggerL = (u8)(data[0] >> 8);
    status->triggerR = (u8)data[0];
    status->analogA = 0;
    status->analogB = 0;
    if (status->triggerL >= 0xAA) status->button |= 0x40;
    if (status->triggerR >= 0xAA) status->button |= 0x20;
    status->stickX -= 0x80;
    status->stickY -= 0x80;
    status->substickX -= 0x80;
    status->substickY -= 0x80;
}

/* Converts a raw controller poll response (data[0] = buttons + triggers, data[1] = analog sticks)
   into a PAD status block: button bits, re-centred stick values, trigger values. */
static void SPEC1_MakeStatus(s32 chan, u8 *status, u32 *data) {
    *(u16 *)status = 0;
    *(u16 *)status |= ((data[0] >> 16) & 0x80) ? 0x100 : 0;
    *(u16 *)status |= ((data[0] >> 16) & 0x100) ? 0x200 : 0;
    *(u16 *)status |= ((data[0] >> 16) & 0x20) ? 0x400 : 0;
    *(u16 *)status |= ((data[0] >> 16) & 0x10) ? 0x800 : 0;
    *(u16 *)status |= ((data[0] >> 16) & 0x200) ? 0x1000 : 0;
    status[2] = (s8)(data[1] >> 16);
    status[3] = (s8)(data[1] >> 24);
    status[4] = (s8)(data[1]);
    status[5] = (s8)(data[1] >> 8);
    status[6] = (u8)(data[0] >> 8);
    status[7] = (u8)(data[0]);
    status[8] = 0;
    status[9] = 0;
    if (status[6] >= 0xAA) *(u16 *)status |= 0x40;
    if (status[7] >= 0xAA) *(u16 *)status |= 0x20;
    status[2] -= 0x80;
    status[3] -= 0x80;
    status[4] -= 0x80;
    status[5] -= 0x80;
}

u8 GameChoice_800030E3 : 0x800030E3;
static inline void PADDoResetInline(void) {
    u32 chanBit;

    ResettingChan = __cntlzw(ResettingBits);
    if (ResettingChan != 0x20) {
        chanBit = 0x80000000U >> ResettingChan;
        ResettingBits &= ~chanBit;
        memset((u8 *)&Origin + ResettingChan * 12, 0, 12);
        SIGetTypeAsync(ResettingChan, &PADTypeAndStatusCallback);
    }
}

static inline s32 PADRecalibrateInline(u32 mask) {
    s32 enabled;
    u32 disableBits;
    u32 busy;

    enabled = OSDisableInterrupts();
    mask |= PendingBits;
    PendingBits = 0;
    busy = WaitingBits | CheckingBits;
    mask &= ~busy;
    ResettingBits |= mask;
    disableBits = ResettingBits & EnabledBits;
    EnabledBits &= ~mask;
    if (!(GameChoice_800030E3 & 0x40)) {
        RecalibrateBits |= mask;
    }
    SIDisablePolling(disableBits);
    if (ResettingChan == 0x20) {
        PADDoResetInline();
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

static inline s32 PADSyncInline(void) {
    return (u32)ResettingBits == 0 && ResettingChan == 0x20 && !SIBusy();
}

/* OS reset callback for the pad library: stops sampling, then syncs and
 * recalibrates the pads. Returns nonzero when reset may proceed. */
static s32 OnReset(s32 final) {
    s32 synced;
    if (SamplingCallback != 0) PADSetSamplingCallback(0);
    if (final == 0) {
        synced = PADSyncInline();
        if (g_padRecalibrateStarted == 0 && synced) {
            g_padRecalibrateStarted = PADRecalibrateInline(0xF0000000);
            return 0;
        }
        return synced;
    }
    g_padRecalibrateStarted = 0;
    return 1;
}
/* SI interrupt handler: runs the pad sampling callback in a scratch context, then restores the interrupted one. */
static void SamplingHandler(void *interrupt, void *interruptedContext) {
    u8 scratchContext[0x2c8];

    if (SamplingCallback != 0) {
        OSClearContext(scratchContext);
        OSSetCurrentContext(scratchContext);
        SamplingCallback();
        OSClearContext(scratchContext);
        OSSetCurrentContext(interruptedContext);
    }
}

/* Installs (or clears, if 0) the pad sampling callback, registers/unregisters the SI polling handler, returns the previous callback. */
u32 PADSetSamplingCallback(u32 callback) {
    u32 prevCallback;

    prevCallback = (u32)SamplingCallback;
    SamplingCallback = (void (*)(void))callback;
    if (callback != 0) {
        SIRegisterPollingHandler(&SamplingHandler);
    } else {
        SIUnregisterPollingHandler(&SamplingHandler);
    }
    return prevCallback;
}

#define OS_PAD_FLAGS (*(volatile u8 *)0x800030E3) /* low-memory byte */
#define PAD_RECALIBRATION_DISABLED 0x40
/* Sets whether PAD recalibration is disabled (nonzero = disable) and returns the previous disabled state. */
s32 __PADDisableRecalibration(s32 disable) {
    s32 wasDisabled;
    s32 level;
    level = OSDisableInterrupts();
    if (OS_PAD_FLAGS & PAD_RECALIBRATION_DISABLED) wasDisabled = 1; else wasDisabled = 0;
    OS_PAD_FLAGS &= 0xBF;
    if (disable) OS_PAD_FLAGS |= PAD_RECALIBRATION_DISABLED;
    OSRestoreInterrupts(level);
    return wasDisabled;
}
