/* Dolphin SDK OS library: the in-memory SRAM copy, its EXI write-back, and the IPL ROM reader. */

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSRtc.h>
#include <dolphin/exi.h>

#define RTC_CHAN 0
#define RTC_DEV  1

#define SRAM_SIZE      0x40
#define SRAM_EX_OFFSET sizeof(OSSram) /* OSSramEx follows OSSram */
#define SRAM_FLAGS     0x13           /* byte offset of OSSram.flags */

/* The SDK's static SRAMControl block (Scb). dtk links it inside OSReboot's .bss range, hence the suffix. */
typedef struct SramControl {
    u8 sram[SRAM_SIZE]; /* 0x00: OSSram + OSSramEx */
    u32 offset;         /* 0x40: first dirty byte still to be written back */
    BOOL enabled;       /* 0x44: interrupt state saved by the lock */
    BOOL locked;        /* 0x48 */
    BOOL sync;          /* 0x4C: TRUE once the in-memory copy has been written back */
} SramControl;

extern u8 Scb_802EEE20[];
#define Scb (*(SramControl *)Scb_802EEE20)

static int WriteSram(void *buffer, u32 offset, u32 size);
static int UnlockSram(BOOL commit, u32 offset);

/* EXI unlock callback: writes the part of the SRAM copy that is still dirty. */
static void WriteSramCallback(void) {
    SramControl *scb = &Scb;
    u32 *offset = &scb->offset;
    u32 start = *offset;
    s32 pad[2];

    scb->sync = WriteSram(Scb_802EEE20 + start, start, SRAM_SIZE - start);
    if (scb->sync != 0) {
        *offset = SRAM_SIZE;
    }
}

/* Writes `size` bytes from `buffer` to SRAM at `offset`. Returns FALSE if the EXI channel is busy
   (WriteSramCallback then retries once it is unlocked) or a transfer failed. */
static int WriteSram(void *buffer, u32 offset, u32 size) {
    s32 err;
    u32 cmd;

    if (!EXILock(RTC_CHAN, RTC_DEV, (EXICallback)WriteSramCallback)) {
        return FALSE;
    }
    if (!EXISelect(RTC_CHAN, RTC_DEV, EXI_FREQ_8M)) {
        EXIUnlock(RTC_CHAN);
        return FALSE;
    }
    offset <<= 6;
    cmd = (offset + 0x100) | 0xA0000000; /* RTC write command; SRAM starts at RTC address 0x100 << 6 */
    err = !EXIImm(RTC_CHAN, &cmd, 4, EXI_WRITE, NULL);
    err |= !EXISync(RTC_CHAN);
    err |= !EXIImmEx(RTC_CHAN, buffer, size, EXI_WRITE);
    err |= !EXIDeselect(RTC_CHAN);
    EXIUnlock(RTC_CHAN);
    return !err;
}

/* The SDK's LockSram: disables interrupts and returns the SRAM copy at `offset`, or NULL if it is
   already locked. Only OSSetSoundMode inlines it; the other functions write the lock out. */
static inline u8 *LockSram(u32 offset) {
    SramControl *scb = &Scb;
    BOOL enabled;
    BOOL *locked;

    enabled = OSDisableInterrupts();
    locked = &scb->locked;
    if (*locked != 0) {
        OSRestoreInterrupts(enabled);
        return NULL;
    }
    scb->enabled = enabled;
    *locked = TRUE;
    return scb->sram + offset;
}

OSSram *__OSLockSram(void) {
    SramControl *scb = &Scb;
    BOOL enabled;
    BOOL *locked;

    enabled = OSDisableInterrupts();
    locked = &scb->locked;
    if (*locked != 0) {
        OSRestoreInterrupts(enabled);
        scb = NULL;
    } else {
        scb->enabled = enabled;
        *locked = TRUE;
    }
    return (OSSram *)scb;
}

OSSramEx *__OSLockSramEx(void) {
    u8 *scb = Scb_802EEE20;
    BOOL enabled = OSDisableInterrupts();
    BOOL *locked = &((SramControl *)scb)->locked;

    if (((SramControl *)scb)->locked != 0) {
        OSRestoreInterrupts(enabled);
        return NULL;
    }
    ((SramControl *)scb)->enabled = enabled;
    *locked = TRUE;
    return (OSSramEx *)(scb + SRAM_EX_OFFSET);
}

/* The SDK's UnlockSram: if commit is set, recomputes the checksums (when OSSram itself changed)
   and writes the dirty range back to SRAM, then restores interrupts. Returns the sync state. */
static int UnlockSram(BOOL commit, u32 offset) {
    u8 *offsetField;
    u8 *scb = Scb_802EEE20;
    u16 *p;

    if (commit) {
        if (offset == 0) {
            OSSram *sram = (OSSram *)scb;

            /* An invalid video mode falls back to NTSC. */
            if (2u < (u32)(scb[SRAM_FLAGS] & OS_SRAM_FLAG_VIDEO_MODE)) {
                scb[SRAM_FLAGS] &= ~OS_SRAM_FLAG_VIDEO_MODE;
            }
            /* Checksum and inverted checksum over counterBias..flags. */
            sram->checkSum = (sram->checkSumInv = 0);
            for (p = (u16 *)(scb + 0xC); p < (u16 *)(scb + SRAM_EX_OFFSET); p++) {
                sram->checkSum += *p;
                sram->checkSumInv += ~(*p);
            }
        }
        {
            /* WriteSram, written out */
            u32 *dirtyStart = (u32 *)(offsetField = scb + 0x40);
            s32 err;
            void *buffer;
            u32 size;
            u32 start;
            u32 cmd;
            s32 ok;

            if (offset < *dirtyStart) {
                *dirtyStart = offset;
            }
            start = *dirtyStart;
            size = SRAM_SIZE - start;
            buffer = scb + start;
            if (!EXILock(RTC_CHAN, RTC_DEV, (EXICallback)WriteSramCallback)) {
                ok = FALSE;
            } else if (!EXISelect(RTC_CHAN, RTC_DEV, EXI_FREQ_8M)) {
                EXIUnlock(RTC_CHAN);
                ok = FALSE;
            } else {
                cmd = ((start << 6) + 0x100) | 0xA0000000;
                err = !EXIImm(RTC_CHAN, &cmd, 4, EXI_WRITE, NULL);
                err |= !EXISync(RTC_CHAN);
                err |= !EXIImmEx(RTC_CHAN, buffer, size, EXI_WRITE);
                ok = !EXIDeselect(RTC_CHAN);
                err |= ok;
                EXIUnlock(RTC_CHAN);
                ok = !err;
            }
            ((SramControl *)scb)->sync = ok;
            if (((SramControl *)scb)->sync != 0) {
                *dirtyStart = SRAM_SIZE;
            }
        }
    }
    ((SramControl *)scb)->locked = FALSE;
    OSRestoreInterrupts(((SramControl *)scb)->enabled);
    return ((SramControl *)scb)->sync;
}

/* Returns with UnlockSram's result still in r3 (no return statement in the original). */
BOOL __OSUnlockSram(BOOL commit) {
    UnlockSram(commit, 0);
}

BOOL __OSUnlockSramEx(BOOL commit) {
    return UnlockSram(commit, SRAM_EX_OFFSET);
}

BOOL __OSSyncSram(void) {
    return Scb.sync;
}

/* Reads `length` bytes from the IPL ROM at `offset` into `buffer`. */
BOOL __OSReadROM(void *buffer, s32 length, s32 offset) {
    s32 err;
    s32 cmd;

    DCInvalidateRange(buffer, length);
    if (EXILock(RTC_CHAN, RTC_DEV, NULL) == 0) {
        return FALSE;
    }
    if (EXISelect(RTC_CHAN, RTC_DEV, EXI_FREQ_8M) == 0) {
        EXIUnlock(RTC_CHAN);
        return FALSE;
    }
    cmd = offset << 6;
    err = 0;
    err |= !EXIImm(RTC_CHAN, &cmd, 4, EXI_WRITE, NULL);
    err |= !EXISync(RTC_CHAN);
    err |= !EXIDma(RTC_CHAN, buffer, length, EXI_READ, NULL);
    err |= !EXISync(RTC_CHAN);
    err |= !EXIDeselect(RTC_CHAN);
    EXIUnlock(RTC_CHAN);
    return !err;
}

/* Reads the sound mode from the SRAM flags (the lock is __OSLockSram, written out). */
u32 OSGetSoundMode(void) {
    u8 *sram;
    u8 *scb = Scb_802EEE20;
    BOOL enabled;
    BOOL *locked;
    u32 mode;
    s32 pad[2];

    enabled = OSDisableInterrupts();
    locked = &((SramControl *)scb)->locked;
    if (*locked != 0) {
        OSRestoreInterrupts(enabled);
        scb = NULL;
    } else {
        ((SramControl *)scb)->enabled = enabled;
        *locked = TRUE;
    }

    if (((OSSram *)scb)->flags & OS_SRAM_FLAG_STEREO) {
        mode = OS_SOUND_MODE_STEREO;
    } else {
        mode = OS_SOUND_MODE_MONO;
    }

    UnlockSram(FALSE, 0);
    return mode;
}

/* Sets the stereo flag, writing SRAM back only if it changed. */
void OSSetSoundMode(u8 mode) {
    u8 *sram;
    u32 newBit = mode;
    u32 flags;

    newBit <<= 2;
    newBit &= OS_SRAM_FLAG_STEREO;
    sram = LockSram(0);
    flags = sram[SRAM_FLAGS];
    if (newBit == (flags & OS_SRAM_FLAG_STEREO)) {
        UnlockSram(FALSE, 0);
    } else {
        sram[SRAM_FLAGS] &= ~OS_SRAM_FLAG_STEREO;
        sram[SRAM_FLAGS] |= newBit;
        UnlockSram(TRUE, 0);
    }
}

u16 OSGetWirelessID(s32 chan) {
    u8 *scb = Scb_802EEE20;
    s32 enabled;
    BOOL *locked;
    u8 *sramEx;
    u16 *slot;
    u16 id;

    enabled = OSDisableInterrupts();
    locked = &((SramControl *)scb)->locked;
    if (*locked != 0) {
        OSRestoreInterrupts(enabled);
        sramEx = NULL;
    } else {
        ((SramControl *)scb)->enabled = enabled;
        sramEx = scb + SRAM_EX_OFFSET;
        *locked = TRUE;
    }
    slot = (u16 *)sramEx + chan;
    id = slot[0xE]; /* wirelessPadID[chan] */
    UnlockSram(FALSE, SRAM_EX_OFFSET);
    return id;
}

/* Declared int to keep the original register use; it returns nothing. */
int OSSetWirelessID(s32 chan, u16 id) {
    u8 *scb = Scb_802EEE20;
    s32 enabled;
    BOOL *locked;
    u8 *sramEx;
    u16 *slot;

    enabled = OSDisableInterrupts();
    locked = &((SramControl *)scb)->locked;
    if (*locked != 0) {
        OSRestoreInterrupts(enabled);
        sramEx = NULL;
    } else {
        ((SramControl *)scb)->enabled = enabled;
        sramEx = scb + SRAM_EX_OFFSET;
        *locked = TRUE;
    }
    slot = (u16 *)sramEx + chan;
    slot += 0xE; /* wirelessPadID[chan] */
    if (*slot != id) {
        *slot = id;
        UnlockSram(TRUE, SRAM_EX_OFFSET);
    } else {
        UnlockSram(FALSE, SRAM_EX_OFFSET);
    }
}
