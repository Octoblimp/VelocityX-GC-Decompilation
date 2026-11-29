/* Dolphin SDK CARD library: probing, mounting and unmounting cards. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

extern u32 SectorSizeTable[];
extern u32 LatencyTable[];
static s32 DoMount(s32 chan);
static void DoUnmount(s32 chan, s32 result);
void __CARDMountCallback(s32 chan, s32 result);
extern s32 EXIUnlock(s32);
extern s32 EXIProbe(s32);
typedef void (*CARDCallback)(s32 chan, s32 result);
typedef struct SramFlash {
    u8 flashID[2][12];
    u8 pad[14];
    u8 flashIDCheckSum[2];
} SramFlash;
void OSRestoreInterrupts(s32);
void *__OSLockSramEx(void);
BOOL __OSUnlockSramEx(s32);
BOOL OSDisableInterrupts(void);
void DCInvalidateRange(void *, u32);
s32 CARDMountAsync(s32, void *, CARDCallback, void *);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
void EXISetExiCallback(s32, s32);
s32 EXIDetach(s32);
void OSCancelAlarm(void *);
s32 __CARDGetControlBlock();
typedef struct OSContext {
    u8 dummy[0x2c8];
} OSContext;
s32 __CARDReadStatus(s32 chan, s32 *status);
s32 __CARDClearStatus(s32 chan);
s32 EXILock(s32 chan, u32 dev, u32 unlockedCallback);
s32 CARDUnmount(s32);
s32 __CARDPutControlBlock(CARDControl *card, s32 result);
void __CARDDefaultApiCallback(void);
void __CARDExtHandler(s32 chan);
void __CARDExiHandler(s32 chan, OSContext *context);
void __CARDUnlockedHandler(s32 chan);
s32 __CARDEnableInterrupt(s32 chan, s32 enable);
s32 __CARDVerify(void *card);

extern u32 SectorSizeTable[8];
extern u16 __CARDVendorID;
/* Dolphin SDK CARD: checks that a memory card ID word (device type, size and
   sector size fields) describes a valid memory card. */
static s32 IsCard(u32 id) {
    s32 sectorSize;
    u32 sizeBits;
    u32 sectors;

    if ((id & 0xFFFF0000) && (((id + 0x80000000) != 4) || (__CARDVendorID == 0xFFFF))) {
        return 0;
    }
    if (id & 3) {
        return 0;
    }
    sizeBits = id & 0xFC;
    switch (sizeBits) {
    case 0x20:
    case 0x8:
    case 0x4:
    case 0x10:
    case 0x80:
    case 0x40:
        break;
    default:
        return 0;
    }
    sectorSize = SectorSizeTable[(id >> 11) & 7];
    if (sectorSize == 0) {
        return 0;
    }
    sectors = ((sizeBits << 17) & 0x1FFE0000) / (u32)sectorSize;
    if (sectors < 8) {
        return 0;
    }
    return 1;
}

s32 EXIProbeEx(s32 chan);
s32 EXIGetState(s32 chan);
/* Probes a memory card slot: returns 0 and fills memSize/sectorSize if a card is present,
 * -1 if busy/not ready, -2 if a non-card device is attached, -3 if no device, -128 for a bad channel. */
s32 CARDProbeEx(s32 chan, s32 *memSize, s32 *sectorSize) {
    u32 id;
    CARDControl *card;
    BOOL enabled;
    s32 result;
    s32 probe;

    if (chan < 0 || chan >= 2) {
        return -128;
    }
    if (*(u8 *)0x800030E3 & 0x80) {
        return -3;
    }
    card = &__CARDBlock[chan];
    enabled = OSDisableInterrupts();
    probe = EXIProbeEx(chan);
    if (probe == -1) {
        result = -3;
    } else if (probe == 0) {
        result = -1;
    } else if (card->attached != 0) {
        if (card->mountStep < 1) {
            result = -1;
        } else {
            if (memSize) {
                *memSize = card->size;
            }
            if (sectorSize) {
                *sectorSize = card->sectorSize;
            }
            result = 0;
        }
    } else if (EXIGetState(chan) & 8) {
        result = -2;
    } else if (EXIGetID(chan, 0, &id) == 0) {
        result = -1;
    } else if (IsCard(id)) {
        if (memSize) {
            *memSize = id & 0xFC;
        }
        if (sectorSize) {
            *sectorSize = SectorSizeTable[(id >> 11) & 7];
        }
        result = 0;
    } else {
        result = -2;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

/* Memory card mount state machine step (Dolphin SDK CARD): identifies the card,
 * unlocks it, verifies the flash ID against SRAM, then starts reading the first sectors. */
static s32 DoMount(s32 chan) {
    CARDControl *card;
    u32 id;
    u16 vid;
    u8 status;
    s32 result;
    SramFlash *sram;
    int i;
    u32 checkSum;

    card = &__CARDBlock[chan];
    if (card->mountStep == 0) {
        if (EXIGetID(chan, 0, &id) == 0) {
            result = -3;
        } else if (IsCard(id)) {
            result = 0;
        } else {
            result = -2;
        }
        if (result < 0) {
            goto error;
        }
        card->cid = id;
        card->size = (u16)(id & 0xFC);
        card->sectorSize = SectorSizeTable[(id & 0x3800) >> 11];
        card->cBlock = (u16)(((card->size << 20) / 8) / card->sectorSize);
        card->latency = LatencyTable[(id & 0x700) >> 8];
        result = __CARDClearStatus(chan);
        if (result < 0) {
            goto error;
        }
        result = __CARDReadStatus(chan, (s32 *)&status);
        if (result < 0) {
            goto error;
        }
        if (!EXIProbe(chan)) {
            result = -3;
            goto error;
        }
        if (!(status & 0x40)) {
            result = __CARDUnlock(chan, card->id);
            if (result < 0) {
                goto error;
            }
            sram = (SramFlash *)__OSLockSramEx();
            checkSum = 0;
            for (i = 0; i < 12; i++) {
                sram->flashID[chan][i] = card->id[i];
                checkSum += card->id[i];
            }
            sram->flashIDCheckSum[chan] = ~(u32)checkSum;
            __OSUnlockSramEx(1);
            return result;
        } else {
            card->mountStep = 1;
            sram = (SramFlash *)__OSLockSramEx();
            checkSum = 0;
            for (i = 0; i < 12; i++) {
                checkSum += sram->flashID[chan][i];
            }
            __OSUnlockSramEx(0);
            if (sram->flashIDCheckSum[chan] != (u8)~checkSum) {
                result = -5;
                goto error;
            }
        }
    }
    if (card->mountStep == 1) {
        if (card->cid == 0x80000004) {
            sram = (SramFlash *)__OSLockSramEx();
            vid = *(u16 *)sram->flashID[chan];
            __OSUnlockSramEx(0);
            if (__CARDVendorID == 0xFFFF || vid != __CARDVendorID) {
                result = -2;
                goto error;
            }
        }
        card->mountStep = 2;
        result = __CARDEnableInterrupt(chan, 1);
        if (result < 0) {
            goto error;
        }
        EXISetExiCallback(chan, (s32)__CARDExiHandler);
        EXIUnlock(chan);
        DCInvalidateRange(card->workArea, 0xA000);
    }
    result = __CARDRead(chan, card->sectorSize * (card->mountStep - 2), 0x2000, card->workArea + ((card->mountStep - 2) << 13), __CARDMountCallback);
    if (result < 0) {
        __CARDPutControlBlock(card, result);
    }
    return result;
error:
    EXIUnlock(chan);
    DoUnmount(chan, result);
    return result;
}

/* Advances the asynchronous memory card mount state machine after each
 * EXI lock or system-block read, verifying the card once all 5 system
 * blocks (steps 2..6) are loaded and invoking the caller's mount callback. */
void __CARDMountCallback(s32 chan, s32 result) {
    CARDControl *card = &__CARDBlock[chan];
    CARDCallback callback;

    switch (result) {
    case CARD_RESULT_READY:
        if (++card->mountStep < 7) {
            result = DoMount(chan);
            if (result >= 0) {
                return;
            }
        } else {
            result = __CARDVerify(card);
        }
        break;
    case CARD_RESULT_UNLOCKED:
        card->unlockCallback = __CARDMountCallback;
        if (EXILock(chan, 0, (u32)__CARDUnlockedHandler) == 0) {
            return;
        }
        card->unlockCallback = NULL;
        result = DoMount(chan);
        if (result >= 0) {
            return;
        }
        break;
    case CARD_RESULT_NOCARD:
    case CARD_RESULT_IOERROR:
        DoUnmount(chan, result);
        break;
    }
    callback = card->apiCallback;
    card->apiCallback = NULL;
    __CARDPutControlBlock(card, result);
    callback(chan, result);
}

s32 EXIAttach(s32 chan, void *cb);
/* Starts mounting the memory card in slot `chan`: validates the channel, marks the
 * block as mounting, attaches the EXI device and begins DoMount (async via callbacks). */
s32 CARDMountAsync(s32 chan, void *workArea, CARDCallback detachCallback, void *attachCallback) {
    CARDControl *card;
    BOOL interruptsWereEnabled;

    if (chan < 0 || chan >= 2) {
        return -128;
    }
    if (*(u8 *)0x800030E3 & 0x80) {
        return -3;
    }
    card = &__CARDBlock[chan];
    interruptsWereEnabled = OSDisableInterrupts();
    if (card->result == -1) {
        OSRestoreInterrupts(interruptsWereEnabled);
        return -1;
    }
    if (card->attached == 0 && (EXIGetState(chan) & 8)) {
        OSRestoreInterrupts(interruptsWereEnabled);
        return -2;
    }
    card->result = -1;
    card->workArea = workArea;
    card->extCallback = detachCallback;
    card->apiCallback = attachCallback ? (void (*)(s32, s32))attachCallback : (void (*)(s32, s32))__CARDDefaultApiCallback;
    card->exiCallback = 0;
    if (card->attached == 0 && !EXIAttach(chan, __CARDExtHandler)) {
        card->result = -3;
        OSRestoreInterrupts(interruptsWereEnabled);
        return -3;
    }
    card->mountStep = 0;
    card->attached = 1;
    EXISetExiCallback(chan, 0);
    OSCancelAlarm(card->alarm);
    card->currentDir = 0;
    card->currentFat = 0;
    OSRestoreInterrupts(interruptsWereEnabled);
    card->unlockCallback = (void (*)(s32, s32))__CARDMountCallback;
    if (!EXILock(chan, 0, (u32)__CARDUnlockedHandler)) {
        return 0;
    }
    card->unlockCallback = NULL;
    return DoMount(chan);
}

/* SDK: mounts the memory card in `chan` and blocks until the mount finishes. */
s32 CARDMount(s32 chan, void *workArea, CARDCallback detachCallback) {
    s32 result = CARDMountAsync(chan, workArea, detachCallback, __CARDSyncCallback);
    if (result < 0) {
        return result;
    }
    return __CARDSync(chan);
}

/* Detaches the memory card in the given channel: clears the EXI callback, cancels the timeout alarm and records the result. */
static void DoUnmount(s32 chan, s32 result) {
    CARDControl *card;
    BOOL interruptsEnabled;

    card = &__CARDBlock[chan];
    interruptsEnabled = OSDisableInterrupts();
    if (card->attached != 0) {
        EXISetExiCallback(chan, 0);
        EXIDetach(chan);
        OSCancelAlarm(card->alarm);
        card->attached = 0;
        card->result = result;
        card->mountStep = 0;
    }
    OSRestoreInterrupts(interruptsEnabled);
}

s32 CARDUnmount(s32 chan) {
    s32 temp;
    s32 r;
    BOOL enabled;

    r = __CARDGetControlBlock(chan, &temp);
    if (r < 0) {
        return r;
    }
    enabled = OSDisableInterrupts();
    if (__CARDBlock[chan].attached != 0) {
        EXISetExiCallback(chan, 0);
        EXIDetach(chan);
        OSCancelAlarm(__CARDBlock[chan].alarm);
        __CARDBlock[chan].attached = 0;
        __CARDBlock[chan].result = -3;
        __CARDBlock[chan].mountStep = 0;
    }
    OSRestoreInterrupts(enabled);
    return 0;
}
