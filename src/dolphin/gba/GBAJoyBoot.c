/* Dolphin SDK GBA library: JOY bus boot, which sends a multiboot program to a GBA.
   The boot runs as a chain of transfer callbacks (F23 -> F25 -> ... -> F39). Its constants are
   read from the obfuscated table D54 instead of being written out, as the SDK shipped it. */

#include "GBAPriv.h"

static void F23(s32 chan, s32 ret);
static void F25(s32 chan, s32 ret);
static void F27(s32 chan, s32 ret);
static void F29(s32 chan, s32 ret);
static void F31(s32 chan, s32 ret);
static void F33(s32 chan, s32 ret);
static void F35(s32 chan, s32 ret);
static void F37(s32 chan, s32 ret);
static void F39(s32 chan, s32 ret);

/* D54[0x0C..0x1C] spell "Coded by Kawasedo"; the bytes around it are the boot protocol's
   constants (status values, shifts, the CRC polynomial and the key multiplier). volatile, so
   every use is a separate load. */
static volatile u8 D54[] = {
    0x18, 0xFC, 0xC0, 0x80, 0x7F, 0x40, 0x3F, 0x01, 0x00, 0x2F, 0x2F, 0x20, 'C',  'o',  'd',  'e',
    'd',  ' ',  'b',  'y',  ' ',  'K',  'a',  'w',  'a',  's',  'e',  'd',  'o',  0x00, 0x00, 0x02,
    0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0xAC, 0xC4, 0xF8, 0x08, 0x10, 0xBF, 0x18,
};

s32 GBAJoyBootAsync(s32 chan, s32 paletteColor, s32 paletteSpeed, u8 *programp, s32 length, u8 *status,
                    GBACallback callback) {
    GBABootInfo *bootInfo = &__GBA[chan].bootInfo;
    s32 ret;
    u8 percent;

    if (chan & ~3) {
        return GBA_JOYBOOT_ERR_INVALID;
    } else if (length == 0 || GBA_JOYBOOT_PROGRAM_SIZE_MAX < length) {
        return GBA_JOYBOOT_ERR_INVALID;
    } else if (paletteSpeed < -4 || 4 < paletteSpeed) {
        return GBA_JOYBOOT_ERR_INVALID;
    } else if (paletteColor < 0 || 6 < paletteColor) {
        return GBA_JOYBOOT_ERR_INVALID;
    } else if (programp[0xAC] * programp[0xAD] * programp[0xAE] * programp[0xAF] == 0) {
        return GBA_JOYBOOT_ERR_INVALID;
    }

    ret = GBAGetProcessStatus(chan, &percent);
    if (ret != GBA_READY) {
        return ret;
    }

    bootInfo->paletteColor = paletteColor;
    bootInfo->paletteSpeed = paletteSpeed;
    bootInfo->programp = programp;
    bootInfo->length = length;
    bootInfo->status = status;
    bootInfo->callback = callback;
    bootInfo->curOffset = D54[8];

    ret = GBAGetStatusAsync(chan, bootInfo->status, F23);
    if (ret != GBA_READY) {
        bootInfo->callback = NULL;
    }
    return ret;
}

/* Status read: reset the GBA. */
static void F23(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret != GBA_READY || (ret = GBAResetAsync(chan, bootInfo->status, F25)) != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* Reset done: check the status and read it again. */
static void F25(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY && *bootInfo->status != D54[0x25]) {
        ret = GBA_JOYBOOT_UNKNOWN_STATE;
    }
    if (ret != GBA_READY || (ret = GBAGetStatusAsync(chan, bootInfo->status, F27)) != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* The GBA is waiting: read the 4 bytes it sends to start the key exchange. */
static void F27(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY && *bootInfo->status != D54[0]) {
        ret = GBA_JOYBOOT_UNKNOWN_STATE;
    }
    if (ret != GBA_READY || (ret = GBAReadAsync(chan, bootInfo->readbuf, bootInfo->status, F29)) != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* Hand the GBA's bytes to the DSP key task (GBAKey.c); it calls __GBAX01 when done. */
static void F29(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY) {
        __GBAX02(chan, bootInfo->readbuf);
    } else {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* The keys are ready: size the transfer, send keyB and start the program upload (F31). */
void __GBAX01(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;
    s32 minLength;

    if (ret == GBA_READY) {
        bootInfo->keyA = gba->param->keyA;
        bootInfo->keyB = gba->param->keyB;
        if (bootInfo->readbuf[3] == 0 || bootInfo->readbuf[2] == 0 || (bootInfo->keyA & (D54[5] << 9)) == 0 ||
            bootInfo->readbuf[1] == 0 || (bootInfo->keyA >> 15) == 0 || bootInfo->readbuf[0] == 0) {
            ret = GBA_JOYBOOT_UNKNOWN_STATE;
        } else {
            /* round the length up to 8 bytes, with a minimum of 0x200 (the header) */
            bootInfo->i = ~D54[0x24] & (bootInfo->length + D54[0x24]);
            minLength = D54[0x14] << D54[0x21];
            if (bootInfo->i < minLength) {
                bootInfo->i = minLength;
            }
            bootInfo->realLength = bootInfo->i;
            bootInfo->i -= minLength;
            bootInfo->i >>= D54[0x20];
            bootInfo->writebuf[0] = bootInfo->keyB;
            bootInfo->writebuf[1] = bootInfo->keyB >> 8;
            bootInfo->writebuf[3] = bootInfo->keyB >> 24;
            bootInfo->writebuf[2] = bootInfo->keyB >> 16;
            bootInfo->crc = (D54[0x26] + 1) << D54[0x22];
            bootInfo->curOffset = D54[8];
            bootInfo->begin = OSGetTime();
            bootInfo->firstXfer = TRUE;
            ret = GBAWriteAsync(chan, bootInfo->writebuf, bootInfo->status, F31);
        }
    }
    if (ret != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* Upload loop: each call sends the next encrypted word of the program; after the last one
   (the CRC) it starts polling the GBA's answer (F33). */
static void F31(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;
    u32 word;
    u32 poly;
    s32 bit;
    u32 crc;
    u32 x;
    u32 pad[4]; /* unused, but it sizes the stack frame */

    if (ret != GBA_READY) {
        goto exit;
    }

    if (bootInfo->firstXfer != FALSE) {
        bootInfo->firstXfer = FALSE;
    } else if (!(*bootInfo->status & D54[0x14]) ||
               (*bootInfo->status & D54[0x2A]) >> D54[0x21] != (bootInfo->curOffset & D54[0x21]) >> D54[0x1F]) {
        ret = GBA_JOYBOOT_UNKNOWN_STATE;
        goto exit;
    } else {
        bootInfo->curOffset -= D54[0x19] - D54[0x17];
    }

    if (bootInfo->curOffset <= bootInfo->realLength) {
        if (bootInfo->curOffset < bootInfo->realLength) {
            word = D54[0x1D];
            for (bootInfo->i = D54[0x1D]; bootInfo->i < D54[0x21]; bootInfo->i++) {
                if (bootInfo->length != 0) {
                    word |= *bootInfo->programp++ << (bootInfo->i * D54[0x25]);
                    bootInfo->length--;
                }
            }

            if (bootInfo->curOffset == D54[0x26]) {
                bootInfo->initialCode = word;
            } else if (bootInfo->curOffset == D54[0x27]) {
                word = chan << D54[0x25];
            }

            if (bootInfo->curOffset >= D54[2]) {
                poly = (D54[0x26] << 8) + (D54[0x28] + (D54[0x2B] - (D54[0x2B] << 4)) - D54[0x23]);
                x = word;
                crc = bootInfo->crc;
                for (bit = D54[0x14]; bit > D54[0x1E]; bit--) {
                    if ((x ^ crc) & 1) {
                        crc >>= 1;
                        crc ^= poly;
                    } else {
                        crc >>= 1;
                    }
                    x >>= 1;
                }
                bootInfo->crc = crc;
            }

            if (bootInfo->curOffset == D54[0x28] + 0x100) {
                bootInfo->dummyWord[0] = word;
            } else if (bootInfo->curOffset == D54[1] + 0x100) {
                bootInfo->i = D54[7];
                bootInfo->dummyWord[bootInfo->i] = word;
            }
        } else {
            word = bootInfo->crc | (bootInfo->curOffset << 16);
        }

        /* encrypt; the key update still gets two registers swapped against the original */
        if (bootInfo->curOffset > D54[0x2B]) {
            bootInfo->keyA = bootInfo->keyA * (D54[0x15] | D54[0x18] << D54[0x25] | D54[0x18] << D54[0x2C] |
                                               D54[0x17] << D54[0x2A]) -
                             (D54[0x1B] - D54[0x1A]);
            word ^= bootInfo->keyA;
            word ^= -(bootInfo->curOffset + (D54[0x0B] << 20));
            word ^= D54[0x0B] | D54[0x0B] << 24 | D54[0x13] << 16 | D54[0x12] << 8;
        }

        bootInfo->writebuf[3] = word >> D54[0];
        bootInfo->writebuf[0] = word >> D54[0x1E];
        bootInfo->writebuf[1] = word >> D54[0x29];
        bootInfo->writebuf[2] = word >> D54[0x2A];
        if (bootInfo->curOffset == D54[1] + D54[1]) {
            bootInfo->dummyWord[2] = word;
        }
        if (bootInfo->i < D54[0x21]) {
            bootInfo->dummyWord[3 - (1 - bootInfo->i)] = word;
            bootInfo->dummyWord[5 - bootInfo->i] =
                bootInfo->dummyWord[2 - (1 - bootInfo->i)] * bootInfo->dummyWord[4 - bootInfo->i];
            bootInfo->dummyWord[5 - (1 - bootInfo->i)] =
                bootInfo->dummyWord[1 - bootInfo->i] * bootInfo->dummyWord[bootInfo->i];
            bootInfo->dummyWord[7 - bootInfo->i] =
                bootInfo->dummyWord[-(1 - bootInfo->i)] * bootInfo->dummyWord[4 - bootInfo->i];
        }
        ret = GBAWriteAsync(chan, bootInfo->writebuf, bootInfo->status, F31);
    } else {
        bootInfo->start = OSGetTick();
        ret = GBAReadAsync(chan, bootInfo->readbuf, bootInfo->status, F33);
    }

exit:
    if (ret != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* Upload done: the GBA must echo one of the three check words. */
static void F33(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY) {
        for (bootInfo->i = 33; bootInfo->i < 36; bootInfo->i++) {
            ret = ((bootInfo->readbuf[3] ^ (bootInfo->dummyWord[D54[bootInfo->i]] >> 24)) |
                   (bootInfo->readbuf[2] ^ (bootInfo->dummyWord[D54[bootInfo->i]] >> 16)) |
                   (bootInfo->readbuf[1] ^ (bootInfo->dummyWord[D54[bootInfo->i]] >> 8)) |
                   (bootInfo->readbuf[0] ^ bootInfo->dummyWord[D54[bootInfo->i]]))
                  << 24;
            if (ret == 0) {
                break;
            }
        }
        if (ret != 0) {
            ret = GBA_JOYBOOT_UNKNOWN_STATE;
        } else {
            bootInfo->start = OSGetTick();
            ret = GBAGetStatusAsync(chan, bootInfo->status, F35);
        }
    }
    if (ret != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* Poll the status (for up to 10 s) until the GBA has a word to send, then read it. */
static void F35(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY) {
        if (OS_TIMER_CLOCK * 10 <= (OSTick)(OSGetTick() - bootInfo->start)) {
            ret = GBA_JOYBOOT_UNKNOWN_STATE;
        } else if (*bootInfo->status & (GBA_JSTAT_FLAGS_MASK | GBA_JSTAT_RECV)) {
            ret = GBA_JOYBOOT_UNKNOWN_STATE;
        } else if (*bootInfo->status != GBA_JSTAT_SEND) {
            ret = GBAGetStatusAsync(chan, bootInfo->status, F35);
        } else {
            __GBASetDelay(chan, OSMillisecondsToTicks(8));
            ret = GBAReadAsync(chan, bootInfo->readbuf, bootInfo->status, F37);
            __GBASetDelay(chan, OSMicrosecondsToTicks(60));
        }
    }
    if (ret != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* F37 in the SDK: the GBA's last word must be the program's initial code; echo it back. */
static void F37(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY) {
        if (((bootInfo->readbuf[3] ^ (bootInfo->initialCode >> 24)) |
             (bootInfo->readbuf[2] ^ (bootInfo->initialCode >> 16)) |
             (bootInfo->readbuf[1] ^ (bootInfo->initialCode >> 8)) | (bootInfo->readbuf[0] ^ bootInfo->initialCode))
                << 24 !=
            0) {
            ret = GBA_JOYBOOT_UNKNOWN_STATE;
        } else {
            ret = GBAWriteAsync(chan, bootInfo->readbuf, bootInfo->status, F39);
        }
    }
    if (ret != GBA_READY) {
        bootInfo->begin = 0;
        if (bootInfo->callback != NULL) {
            callback = bootInfo->callback;
            bootInfo->callback = NULL;
            callback(chan, ret);
        }
    }
    gba->ret = ret;
}

/* F39 in the SDK: the boot finished; report it to the caller. */
static void F39(s32 chan, s32 ret) {
    GBAControl *gba = &__GBA[chan];
    GBABootInfo *bootInfo = &gba->bootInfo;
    GBACallback callback;

    if (ret == GBA_READY) {
        *bootInfo->status = 0;
    }
    bootInfo->begin = 0;
    if (bootInfo->callback != NULL) {
        callback = bootInfo->callback;
        bootInfo->callback = NULL;
        callback(chan, ret);
    }
    gba->ret = ret;
}
