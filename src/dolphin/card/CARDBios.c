/* Dolphin SDK CARD library: EXI command layer, interrupts and the control blocks. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

#define CARD_CMD_PAGE_PROGRAM 0xF2
#define CARD_PAGE_SIZE 0x80
#define EXI_WRITE 1

void OSSleepThread(void *);
void OSInitThreadQueue(void *);
void DSPInit(void);
extern s32 EXIDeselect();
extern s32 EXIUnlock(s32);
extern s32 EXIProbe(s32);
typedef void (*CARDCallback)(s32 chan, s32 result);
void __CARDSetDiskID(void *);
s32 __CARDEraseSector(s32, s32, void (*)(s32, s32));
s32 __CARDWritePage();
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
void OSWakeupThread(void *);
s32 __CARDSync(s32);
void __CARDSyncCallback(s32);
void EXISetExiCallback(s32, s32);
void OSCancelAlarm(void *);
s32 __CARDGetControlBlock();
typedef struct OSContext {
    u8 dummy[0x2c8];
} OSContext;

/* Default CARD API completion callback: intentionally does nothing. */
void __CARDDefaultApiCallback(void) {
}

/* Card API callback: wakes the thread waiting on this channel's card control block. */
void __CARDSyncCallback(s32 channel) {
    OSWakeupThread(__CARDBlock[channel].threadQueue);
}

/* Aborts an in-progress memory card operation on channel chan: marks the channel
   idle, drops the EXI callback and timeout alarm, and calls the pending exi and
   ext callbacks with the canceled result (-3). */
void __CARDExtHandler(s32 chan) {
    CARDControl *card = (CARDControl *)&__CARDBlock[chan];
    CARDCallback callback;

    if (card->attached != 0) {
        card->attached = 0;
        EXISetExiCallback(chan, 0);
        OSCancelAlarm(card->alarm);
        callback = (CARDCallback)card->exiCallback;
        if (callback != NULL) {
            card->exiCallback = 0;
            callback(chan, -3);
        }
        if (card->result != -1) {
            card->result = -3;
        }
        callback = (CARDCallback)card->extCallback;
        if (callback != NULL && card->mountStep >= 7) {
            card->extCallback = 0;
            callback(chan, -3);
        }
    }
}

static s32 Retry(s32 chan);
s32 __CARDReadStatus(s32 chan, s32 *status);
s32 __CARDClearStatus(s32 chan);
s32 EXILock(s32 chan, u32 dev, u32 unlockedCallback);
/* EXI interrupt handler for memory card command completion; checks status, retries on IO error, and invokes exiCallback. */
void __CARDExiHandler(s32 chan, OSContext *context) {
    CARDControl *card = (CARDControl *)&__CARDBlock[chan];
    u8 status;
    s32 result;
    void (*callback)(s32, s32);

    OSCancelAlarm(card->alarm);
    if (!card->attached) {
        return;
    }
    if (!EXILock(chan, 0, 0)) {
        result = -128;
        goto fatal;
    }
    if ((result = __CARDReadStatus(chan, (s32 *)&status)) < 0 || (result = __CARDClearStatus(chan)) < 0) {
        goto error;
    }
    if ((result = (status & 0x18) ? -5 : 0) == -5 && --card->retry > 0) {
        result = Retry(chan);
        if (result >= 0) {
            return;
        }
        goto fatal;
    }
error:
    EXIUnlock(chan);
fatal:
    callback = (void (*)(s32, s32))card->exiCallback;
    if (callback != NULL) {
        card->exiCallback = NULL;
        callback(chan, result);
    }
}

void __CARDTxHandler(s32 chan) {
    void (*callback)(s32, s32);
    s32 result;
    s32 err;
    s32 ready;
    CARDControl *card;

    card = &__CARDBlock[chan];
    err = EXIDeselect(chan) == 0;
    EXIUnlock(chan);
    callback = card->txCallback;
    if (callback != NULL) {
        ready = 0;
        card->txCallback = NULL;
        if (err == 0 && EXIProbe(chan) != 0) {
            ready = 1;
        }
        if (ready != 0) {
            result = 0;
        } else {
            result = -3;
        }
        callback(chan, result);
    }
}

/* Called when the EXI channel is unlocked: fires the pending unlock callback once, passing 1 if a card is still present or -3 (CARD_RESULT_NOCARD) if not. */
void __CARDUnlockedHandler(s32 chan) {
    CARDControl *card = &__CARDBlock[chan];
    void (*unlockCallback)(s32, s32) = card->unlockCallback;
    if (unlockCallback != 0) {
        card->unlockCallback = 0;
        unlockCallback(chan, EXIProbe(chan) != 0 ? 1 : -3);
    }
}

/* Sends the memory card's interrupt enable/disable command (0x81 0x01 or 0x81 0x00) over EXI channel chan. Returns -3 if the channel can't be selected or the transfer fails, else 0. */
s32 __CARDEnableInterrupt(s32 chan, s32 enable) {
    u32 cmd;
    s32 err;

    if (!EXISelect(chan, 0, 4)) {
        return -3;
    }
    cmd = enable != 0 ? 0x81010000 : 0x81000000;
    err = !EXIImm(chan, &cmd, 2, 1, 0);
    err |= !EXISync(chan);
    err |= !EXIDeselect(chan);
    if (err != 0) {
        return -3;
    }
    return 0;
}

s32 __CARDReadStatus(s32 chan, s32 *status)
{
    s32 command;
    s32 failed;

    /* Reads the card status byte over EXI: selects the slot, sends the 0x83 status command,
       reads one byte into *status and deselects. Returns -3 (CARD_RESULT_IOERROR) on failure. */
    if (!EXISelect(chan, 0, 4)) {
        return -3;
    }
    command = 0x83000000;
    failed = !EXIImm(chan, &command, 2, 1, 0);
    failed |= !EXISync(chan);
    failed |= !EXIImm(chan, status, 1, 0, 0);
    failed |= !EXISync(chan);
    failed |= !EXIDeselect(chan);
    if (failed != 0) {
        return -3;
    }
    return 0;
}

/* Clears the status of the memory card in EXI channel chan by sending the CARD clear-status command (0x89) over the EXI bus. Returns 0 on success, -3 if the card couldn't be selected or the transfer failed. */
s32 __CARDClearStatus(s32 chan) {
    u32 cmd;
    s32 err;

    if (!EXISelect(chan, 0, 4)) {
        return -3;
    }
    cmd = 0x89000000;
    err = !EXIImm(chan, &cmd, 1, 1, 0);
    err |= !EXISync(chan);
    err |= !EXIDeselect(chan);
    if (err != 0) {
        return -3;
    }
    return 0;
}

static void TimeoutHandler(u32 alarm) {
    s32 chan;
    CARDControl *blk;
    void (*cb)(s32, s32);
    CARDControl *base;

    chan = 0;
    /* the round trip through u8 * is in the codegen (an extra register copy) */
    base = (CARDControl *)(u8 *)__CARDBlock;
    blk = base;
    if (alarm != (u32)blk->alarm) {
        base = base + 1;
        blk = base;
        chan = 1;
        if (alarm != (u32)blk->alarm) {
            chan = 2;
        }
    }
    if (blk->attached) {
        EXISetExiCallback(chan, 0);
        cb = blk->exiCallback;
        if (cb != NULL) {
            blk->exiCallback = NULL;
            cb(chan, -5);
        }
    }
}

/* Re-issues the pending memory card command on a channel: arms the timeout alarm, sends the
   command bytes and starts the DMA transfer. Returns 0 on success, -3 (no card) on EXI failure. */
static s32 Retry(s32 chan)
{
    s32 EXIImmEx(s32, void *, s32, s32);
    s32 EXIDma(s32, void *, s32, s32, void *);
    s32 EXIDeselect(s32);
    CARDControl *card;

    card = &__CARDBlock[chan];
    if (!EXISelect(chan, 0, 4)) {
        EXIUnlock(chan);
        return -3;
    }
    OSCancelAlarm((void *)card->alarm);
    switch (card->cmd[0]) {
    case 0xF3:
        break;
    case 0xF2:
        OSSetAlarm((void *)card->alarm, (s64)((*(u32 *)0x800000F8 / 4) / 1000 * 100), TimeoutHandler);
        break;
    case 0xF4:
    case 0xF1:
        OSSetAlarm((void *)card->alarm, (s64)((*(u32 *)0x800000F8 / 4)) * 2 * (card->sectorSize / 0x2000), TimeoutHandler);
        break;
    }
    if (!EXIImmEx(chan, card->cmd, card->cmdlen, 1)) {
        EXIDeselect(chan);
        EXIUnlock(chan);
        return -3;
    }
    if (card->cmd[0] == 0x52 && !EXIImmEx(chan, (u8 *)card->workArea + 0x200, card->latency, 1)) {
        EXIDeselect(chan);
        EXIUnlock(chan);
        return -3;
    }
    if (card->mode == 0xFFFFFFFF) {
        EXIDeselect(chan);
        EXIUnlock(chan);
        return 0;
    }
    if (!EXIDma(chan, (void *)card->buffer, card->cmd[0] == 0x52 ? 0x200 : 0x80, card->mode, __CARDTxHandler)) {
        EXIDeselect(chan);
        EXIUnlock(chan);
        return -3;
    }
    return 0;
}

/* Callback invoked when the EXI bus is unlocked for a memory card channel:
   re-locks EXI and retries the pending command, or invokes the active
   tx/exi callback on failure. */
static void UnlockedCallback(s32 chan, s32 result) {
    CARDControl *card;
    void (*callback)(s32, s32);

    card = (CARDControl *)&__CARDBlock[chan];
    if (result >= 0) {
        card->unlockCallback = (void *)UnlockedCallback;
        if (!EXILock(chan, 0, (u32)__CARDUnlockedHandler)) {
            result = 0;
        } else {
            card->unlockCallback = NULL;
            result = Retry(chan);
        }
    }
    if (result < 0) {
        switch (card->cmd[0]) {
        case 0x52: /* read */
            callback = (void (*)(s32, s32))card->txCallback;
            if (callback != NULL) {
                card->txCallback = NULL;
                callback(chan, result);
            }
            break;
        case 0xF1: /* sector erase */
        case 0xF4: /* chip erase */
        case 0xF2: /* page program */
            callback = (void (*)(s32, s32))card->exiCallback;
            if (callback != NULL) {
                card->exiCallback = NULL;
                callback(chan, result);
            }
            break;
        }
    }
}

/* Starts a memory card command on a channel: locks and selects the EXI
   device, then arms the timeout alarm according to the command byte. */
static s32 __CARDStart(s32 chan, void *txCallback, void *exiCallback)
{
    CARDControl *card;
    BOOL enabled;
    s32 result;

    enabled = OSDisableInterrupts();
    card = &__CARDBlock[chan];
    if (card->attached == 0) {
        result = -3; /* CARD_RESULT_NOCARD */
    } else {
        if (txCallback) {
            card->txCallback = txCallback;
        }
        if (exiCallback) {
            card->exiCallback = exiCallback;
        }
        card->unlockCallback = UnlockedCallback;
        if (!EXILock(chan, 0, (u32)__CARDUnlockedHandler)) {
            result = -1; /* CARD_RESULT_BUSY */
        } else {
            card->unlockCallback = 0;
            if (!EXISelect(chan, 0, 4)) {
                EXIUnlock(chan);
                result = -3; /* CARD_RESULT_NOCARD */
            } else {
                OSCancelAlarm((void *)card->alarm);
                switch (card->cmd[0]) { /* current command */
                case 0xF3:
                    break;
                case 0xF2: /* 100 ms timeout */
                    OSSetAlarm((void *)card->alarm, (s64)((*(u32 *)0x800000F8 / 4) / 1000 * 100), TimeoutHandler);
                    break;
                case 0xF4:
                case 0xF1: /* timeout scales with the number of 8 KB sectors */
                    OSSetAlarm((void *)card->alarm, (s64)((*(u32 *)0x800000F8 / 4)) * 2 * (card->sectorSize / 0x2000), TimeoutHandler);
                    break;
                }
                result = 0;
            }
        }
    }
    OSRestoreInterrupts(enabled);
    return result;
}

/* Issues an EXI read-array command and DMA transfer for a 512-byte memory card segment. */
s32 __CARDReadSegment(s32 chan, void *callback) {
    s32 EXIImmEx(s32, void *, s32, s32);
    s32 __CARDStart(s32, void *, void *);
    s32 EXIDma(s32, void *, s32, s32, void *);
    s32 EXIDeselect(s32);
    CARDControl *card;
    s32 result;

    card = (CARDControl *)&__CARDBlock[chan];
    card->cmd[0] = 0x52;
    card->cmd[1] = (card->addr >> 17) & 0x7F;
    card->cmd[2] = card->addr >> 9;
    card->cmd[3] = (card->addr >> 7) & 3;
    card->cmd[4] = card->addr & 0x7F;
    card->cmdlen = 5;
    card->mode = EXI_READ;
    card->retry = 0;

    result = __CARDStart(chan, callback, NULL);
    if (result == CARD_RESULT_BUSY) {
        return CARD_RESULT_READY;
    }
    if (result >= 0) {
        if (!EXIImmEx(chan, card->cmd, card->cmdlen, EXI_WRITE) ||
            !EXIImmEx(chan, card->workArea + CARD_SEG_SIZE, card->latency, EXI_WRITE) ||
            !EXIDma(chan, card->buffer, CARD_SEG_SIZE, card->mode, __CARDTxHandler)) {
            card->txCallback = NULL;
            EXIDeselect(chan);
            EXIUnlock(chan);
            return CARD_RESULT_NOCARD;
        }
        return CARD_RESULT_READY;
    }
    return result;
}

/* Issues a 128-byte page-program command (0xF2) over EXI DMA to write one
 * page from the card's current buffer to its current flash address. */
s32 __CARDWritePage(s32 chan, s32 callback) {
    s32 EXIImmEx(s32, void *, s32, s32);
    s32 __CARDStart(s32, void *, void *);
    s32 EXIDma(s32, void *, s32, s32, void *);
    s32 EXIDeselect(s32);
    CARDControl *card;
    s32 result;

    card = &__CARDBlock[chan];
    card->cmd[0] = CARD_CMD_PAGE_PROGRAM;
    card->cmd[1] = ((u32)card->addr >> 17) & 0x7F;
    card->cmd[2] = (u32)card->addr >> 9;
    card->cmd[3] = ((u32)card->addr >> 7) & 3;
    card->cmd[4] = (u32)card->addr & 0x7F;
    card->cmdlen = 5;
    card->mode = EXI_WRITE;
    card->retry = 3;
    result = __CARDStart(chan, 0, (void *)callback);
    if (result == CARD_RESULT_BUSY) {
        return CARD_RESULT_READY;
    }
    if (result >= 0) {
        if (!EXIImmEx(chan, card->cmd, card->cmdlen, EXI_WRITE) ||
            !EXIDma(chan, (void *)card->buffer, CARD_PAGE_SIZE, card->mode, __CARDTxHandler)) {
            card->exiCallback = NULL;
            EXIDeselect(chan);
            EXIUnlock(chan);
            return CARD_RESULT_NOCARD;
        }
        return CARD_RESULT_READY;
    }
    return result;
}

s32 EXIImmEx(s32, void *, s32, s32);
s32 __CARDEraseSector(s32 chan, s32 addr, void (*callback)(s32, s32)) {
    CARDControl *card;
    s32 result;

    /* Sends a sector-erase command (0xF1) for the sector containing addr on the channel, then runs the start/EXI steps. */
    card = (CARDControl *)&__CARDBlock[chan];
    card->cmd[0] = CARD_CMD_SECTOR_ERASE;
    card->cmd[1] = (u8)((addr >> 17) & 0x7F);
    card->cmd[2] = (u8)((addr >> 9) & 0xFF);
    card->cmdlen = 3;
    card->mode = -1;
    card->retry = 3;
    result = __CARDStart(chan, 0, callback);
    if (result == -1) {
        result = 0;
    } else if (result >= 0) {
        if (!EXIImmEx(chan, card->cmd, card->cmdlen, EXI_WRITE)) {
            card->exiCallback = 0;
            result = -3;
        } else {
            result = 0;
        }
        EXIDeselect(chan);
        EXIUnlock(chan);
    }
    return result;
}

void CARDInit(void)
{
  extern u8 ResetFunctionInfo[];
  CARDControl *c = __CARDBlock;
  s32 i;
  CARDControl *card;
  if (c[0].diskID == 0 || c[1].diskID == 0)
  {
    DSPInit();
    card = c;
    OSInitAlarm();
    for (i = 0; i < 2; i++)
    {
      card->result = -3;
      OSInitThreadQueue(card->threadQueue);
      OSCreateAlarm(card->alarm);
      c++;
    }

    __CARDSetDiskID((void *) 0x80000000);
    OSRegisterResetFunction(ResetFunctionInfo);
  }
}
/* Sets the disk ID used by both memory card channels, falling back to the default (no-disk) ID when none is given. */
void __CARDSetDiskID(void *diskID) {
    /* __CARDDiskNone follows __CARDBlock in .bss; the code addresses all three through __CARDBlock */
    struct CARDBlocks {
        u8 pad_000[0x10C];
        void *diskID0;
        u8 pad_110[0x10C];
        void *diskID1;
        u8 diskNone[1];
    } *base = (struct CARDBlocks *)__CARDBlock;
    base->diskID0 = diskID ? diskID : (void *)base->diskNone;
    base->diskID1 = diskID ? diskID : (void *)base->diskNone;
}

/* Claims memory card channel `chan` for an operation: if the card is attached
 * and not already busy, marks it busy, clears its API callback and stores its
 * control block in *out. Returns CARD_RESULT_READY (0) on success, CARD_RESULT_BUSY
 * if another operation holds the channel, CARD_RESULT_NOCARD if no card is
 * attached, or CARD_RESULT_FATAL_ERROR if the channel is not initialised. */
s32 __CARDGetControlBlock(s32 chan, void *out) {
    s32 result;
    CARDControl *card;
    BOOL enabled;

    card = (CARDControl *)&__CARDBlock[chan];
    if (chan < 0 || chan >= 2 || card->diskID == 0) {
        return -0x80;
    }
    enabled = OSDisableInterrupts();
    if (card->attached == 0) {
        result = -3;
    } else if (card->result == -1) {
        result = -1;
    } else {
        card->result = -1;
        card->apiCallback = 0;
        *(void **)out = card;
        result = 0;
    }
    OSRestoreInterrupts(enabled);
    return result;
}
/* Releases a CARD control block: stores the result in it if the card is still attached or has no result yet. */
s32 __CARDPutControlBlock(CARDControl *card, s32 result) {
    BOOL enabled = OSDisableInterrupts();
    if (card->attached != 0) {
        card->result = result;
    } else if (card->result == -1) {
        card->result = result;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

s32 __CARDGetFatBlock(void *card);
s32 __CARDGetDirBlock(void *card);
/* Reports free bytes and free directory entries on the memory card in channel `chan`. */
s32 CARDFreeBlocks(s32 chan, s32 *byteNotUsed, s32 *filesNotUsed)
{
  CARDControl *card;
  u16 *fat;
  u8 *dir;
  u8 *entry;
  s32 result;
  u16 *fatCopy;
  u16 fileNo;
  result = __CARDGetControlBlock(chan, &card);
  if (result < 0)
  {
    return result;
  }
  fat = (u16 *) __CARDGetFatBlock(card);
  fatCopy = fat;
  dir = (u8 *) __CARDGetDirBlock(card);
  if ((fatCopy == NULL) || (dir == NULL))
  {
    return __CARDPutControlBlock(card, -6);
  }
  if (byteNotUsed != NULL)
  {
    /* fat[3] is the free block count; sectorSize is the block size */
    *byteNotUsed = card->sectorSize * fatCopy[3];
  }
  if (filesNotUsed != NULL)
  {
    *filesNotUsed = 0;
    for (fileNo = 0, entry = dir; fileNo < 0x7F; entry += 0x40, fileNo++)
    {
      /* an unused directory entry has 0xFF in its first game-code byte */
      if (entry[8] == 0xFF)
      {
        (*filesNotUsed)++;
      }
    }

  }
  return __CARDPutControlBlock(card, 0);
}

s32 CARDGetEncoding(s32 chan, u16 *encode) {
    CARDControl *card;
    CARDID *id;
    s32 result;

    /* Reads the memory card's character encoding (Latin/Japanese) from its header block. */
    result = __CARDGetControlBlock(chan, &card);
    if (result < 0) {
        return result;
    }
    id = (CARDID *)card->workArea;
    *encode = id->encode;
    return __CARDPutControlBlock(card, 0);
}

/* Returns the memory card sector size of channel `chan` in *sectorSize. */
s32 CARDGetSectorSize(s32 chan, u32 *sectorSize) {
    CARDControl *card;
    s32 result = __CARDGetControlBlock(chan, &card);
    if (result < 0) {
        return result;
    }
    *sectorSize = card->sectorSize;
    __CARDPutControlBlock(card, 0);
    return 0;
}

static inline s32 CARDGetResultCode(s32 chan) {
    if (chan < 0 || chan >= 2) return -0x80;
    return __CARDBlock[chan].result;
}

/* Blocks the calling thread until the CARD operation on `chan` finishes; returns its result code. */
s32 __CARDSync(s32 chan) {
    CARDControl *card;
    s32 result;
    BOOL enabled;
    card = &__CARDBlock[chan];
    enabled = OSDisableInterrupts();
    while ((result = CARDGetResultCode(chan)) == -1) {
        OSSleepThread(&card->threadQueue);
    }
    OSRestoreInterrupts(enabled);
    return result;
}

s32 CARDUnmount(s32);
/* OSReset callback: unmounts both memory card slots before reset; returns 0 to delay the reset if an unmount fails with -1 (CARD_RESULT_BUSY), else 1. */
static s32 OnReset(s32 final) {
    if (!final) {
        if (CARDUnmount(0) == -1 || CARDUnmount(1) == -1) {
            return 0;
        }
    }
    return 1;
}
