/* Dolphin SDK CARD library: the memory card unlock handshake. */

#include "common.h"
#include <dolphin/card/CARDPriv.h>

extern u32 next;
extern s32 EXIDeselect();
void *memset(void *, int, unsigned long);
s32 DSPCheckMailToDSP(void);
void DSPSendMailToDSP(u32);
s32 EXIImmEx(s32, void *, s32, s32);

/* Reverses the order of the 32 bits of `data`. */
static u32 bitrev(u32 data) {
    u32 reversed;
    u32 bit;
    u32 lowCount;
    u32 highShift;
    u32 shift;

    lowCount = 0;
    highShift = 1;
    reversed = 0;
    for (bit = 0; bit < 32; bit++) {
        if (bit > 15) {
            if (bit == 31) {
                reversed |= ((data & (1 << 31)) >> 31);
            } else {
                reversed |= ((data & (1 << bit)) >> highShift);
                highShift += 2;
            }
        } else {
            shift = 31 - bit - lowCount;
            reversed |= ((data & (1 << bit)) << shift);
            lowCount++;
        }
    }
    return reversed;
}

static s32 ReadArrayUnlock(s32 chan, u32 data, void *rbuf, s32 rlen, s32 mode) {
    CARDControl *card;
    BOOL err;
    u8 cmd[5];

    card = &__CARDBlock[chan];
    if (!EXISelect(chan, 0, 4)) {
        return -3;
    }
    data &= 0xFFFFF000;
    memset(cmd, 0, 5);
    cmd[0] = 0x52;
    if (mode == 0) {
        cmd[1] = (u8)((data & 0x60000000) >> 29);
        cmd[2] = (u8)((data & 0x1FE00000) >> 21);
        cmd[3] = (u8)((data & 0x00180000) >> 19);
        cmd[4] = (u8)((data & 0x0007F000) >> 12);
    } else {
        cmd[1] = (u8)(data >> 24);
        cmd[2] = (u8)((data & 0x00FF0000) >> 16);
    }
    err = FALSE;
    err |= !EXIImmEx(chan, cmd, 5, TRUE);
    err |= !EXIImmEx(chan, card->workArea + 0x200, card->latency, TRUE);
    err |= !EXIImmEx(chan, rbuf, rlen, FALSE);
    err |= !EXIDeselect(chan);
    if (err) {
        return -3;
    }
    return 0;
}
static inline s32 rand(void) {
    next = next * 0x41C64E6D + 0x3039;
    return (next >> 16) & 0x7FFF;
}

static inline void srand(u32 seed) {
    next = seed;
}

static s32 DummyLen(void) {
    s32 len;
    u32 shift;
    u32 count;

    shift = 1;
    count = 0;
    next = OSGetTick();
    next = (next * 0x41C64E6D) + 0x3039;
    len = (((next) >> 16) & 0x1F) + 1;
    while (len < 4 && count < 10) {
        next = OSGetTick() << shift;
        shift++;
        if (shift > 0x10) {
            next = next;
            shift = 1;
        }
        count++;
        next = (next * 0x41C64E6D) + 0x3039;
        len = (((next) >> 16) & 0x1F) + 1;
    }
    if (len < 4) {
        len = 4;
    }
    return len;
}

static void InitCallback(u32 task)
{
  CARDControl *base = __CARDBlock;
  u32 mail;
  if ((u32)base[0].task != task && (u32)base[1].task != task)
  {
    mail = (u32)base->workArea;
  }
  DSPSendMailToDSP(0xFF000000);
  base++;
  while (((u32) DSPCheckMailToDSP()) != 0)
  {
  }

  DSPSendMailToDSP(mail);
  while (((u32) DSPCheckMailToDSP()) != 0)
  {
  }

}
