/* Dolphin SDK OS library: boots and halts the audio DSP. */

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>

/* The DSP interface registers: mailboxes, control/status and the ARAM DMA registers. */
volatile u16 __DSPRegs[32] : 0xCC005000;

#define DSP_MAILBOX_IN_HI   0
#define DSP_MAILBOX_OUT_HI  2
#define DSP_MAILBOX_OUT_LO  3
#define DSP_CONTROL_STATUS  5
#define DSP_AR_SIZE         9
#define DSP_AR_DMA_MMADDR   16 /* u32 */
#define DSP_AR_DMA_ARADDR   18 /* u32 */
#define DSP_AR_DMA_CNT      20 /* u32 */
#define DSP_AI_DMA_CONTROL  27 /* bit 15 runs the audio interface DMA */

#define DSPCR_RES       0x0001 /* reset */
#define DSPCR_HALT      0x0004
#define DSPCR_ARINTMSK  0x0020 /* ARAM DMA done */
#define DSPCR_DSPDMA    0x0200
#define DSPCR_DSPINIT   0x0400
#define DSPCR_DSPINTMSK 0x0800

/* 128 bytes of DSP code that the boot ROM's IPL runs from ARAM: it zeroes the DSP's memory. */
static u8 DSPInitCode[128] = {
    0x02, 0x9f, 0x00, 0x10, 0x02, 0x9f, 0x00, 0x33, 0x02, 0x9f, 0x00, 0x34, 0x02, 0x9f, 0x00, 0x35,
    0x02, 0x9f, 0x00, 0x36, 0x02, 0x9f, 0x00, 0x37, 0x02, 0x9f, 0x00, 0x38, 0x02, 0x9f, 0x00, 0x39,
    0x12, 0x06, 0x12, 0x03, 0x12, 0x04, 0x12, 0x05, 0x00, 0x80, 0x80, 0x00, 0x00, 0x88, 0xff, 0xff,
    0x00, 0x84, 0x10, 0x00, 0x00, 0x64, 0x00, 0x1d, 0x02, 0x18, 0x00, 0x00, 0x81, 0x00, 0x1c, 0x1e,
    0x00, 0x44, 0x1b, 0x1e, 0x00, 0x84, 0x08, 0x00, 0x00, 0x64, 0x00, 0x27, 0x19, 0x1e, 0x00, 0x00,
    0x00, 0xde, 0xff, 0xfc, 0x02, 0xa0, 0x80, 0x00, 0x02, 0x9c, 0x00, 0x28, 0x16, 0xfc, 0x00, 0x54,
    0x16, 0xfd, 0x43, 0x48, 0x00, 0x21, 0x02, 0xff, 0x02, 0xff, 0x02, 0xff, 0x02, 0xff, 0x02, 0xff,
    0x02, 0xff, 0x02, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

void *memcpy(void *dst, const void *src, unsigned long n);

/* Saves the start of main memory, DMAs DSPInitCode to ARAM, lets the DSP run it, then restores. */
void __OSInitAudioSystem(void) {
    u8 errFlag;
    u16 reg16;
    u32 start_tick;

    memcpy((u8 *)OSGetArenaHi() - 128, (void *)0x81000000, 128);
    memcpy((void *)0x81000000, DSPInitCode, 128);
    DCFlushRange((void *)0x81000000, 128);

    __DSPRegs[DSP_AR_SIZE] = 0x43;
    __DSPRegs[DSP_CONTROL_STATUS] = 0x8AC;
    __DSPRegs[DSP_CONTROL_STATUS] |= DSPCR_RES;
    while (__DSPRegs[DSP_CONTROL_STATUS] & DSPCR_RES) {
    }
    __DSPRegs[DSP_MAILBOX_IN_HI] = 0;
    while (((__DSPRegs[DSP_MAILBOX_OUT_HI] << 16) | __DSPRegs[DSP_MAILBOX_OUT_LO]) & 0x80000000) {
    }
    *(u32 *)&__DSPRegs[DSP_AR_DMA_MMADDR] = 0x01000000;
    *(u32 *)&__DSPRegs[DSP_AR_DMA_ARADDR] = 0;
    *(u32 *)&__DSPRegs[DSP_AR_DMA_CNT] = 0x20;
    reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    while (!(reg16 & DSPCR_ARINTMSK)) {
        reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    }
    __DSPRegs[DSP_CONTROL_STATUS] = reg16;

    start_tick = OSGetTick();
    while ((s32)(OSGetTick() - start_tick) < 2194) {
    }

    *(u32 *)&__DSPRegs[DSP_AR_DMA_MMADDR] = 0x01000000;
    *(u32 *)&__DSPRegs[DSP_AR_DMA_ARADDR] = 0;
    *(u32 *)&__DSPRegs[DSP_AR_DMA_CNT] = 0x20;
    reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    while (!(reg16 & DSPCR_ARINTMSK)) {
        reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    }
    __DSPRegs[DSP_CONTROL_STATUS] = reg16;

    __DSPRegs[DSP_CONTROL_STATUS] &= ~DSPCR_DSPINTMSK;
    while (__DSPRegs[DSP_CONTROL_STATUS] & DSPCR_DSPINIT) {
    }
    __DSPRegs[DSP_CONTROL_STATUS] &= ~DSPCR_HALT;

    reg16 = __DSPRegs[DSP_MAILBOX_OUT_HI];
    while (!(reg16 & 0x8000)) {
        reg16 = __DSPRegs[DSP_MAILBOX_OUT_HI];
    }
    /* The init code's reply mail; errFlag is set but never read (the value compared against is
       folded away, so 0x8000 is a stand-in). */
    if (((reg16 << 16) | __DSPRegs[DSP_MAILBOX_OUT_LO]) != 0x8000) {
        errFlag = 1;
    }

    __DSPRegs[DSP_CONTROL_STATUS] |= DSPCR_HALT;
    __DSPRegs[DSP_CONTROL_STATUS] = 0x8AC;
    __DSPRegs[DSP_CONTROL_STATUS] |= DSPCR_RES;
    while (__DSPRegs[DSP_CONTROL_STATUS] & DSPCR_RES) {
    }

    memcpy((void *)0x81000000, (u8 *)OSGetArenaHi() - 128, 128);
}

/* Halts the DSP: waits out any ARAM DMA and mailbox traffic, then resets it. */
void __OSStopAudioSystem(void) {
    u16 reg16;
    u32 start_tick;

    __DSPRegs[DSP_CONTROL_STATUS] = 0x804;
    reg16 = __DSPRegs[DSP_AI_DMA_CONTROL];
    __DSPRegs[DSP_AI_DMA_CONTROL] = reg16 & ~0x8000;
    reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    while (reg16 & DSPCR_DSPINIT) {
        reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    }
    reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    while (reg16 & DSPCR_DSPDMA) {
        reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    }
    __DSPRegs[DSP_CONTROL_STATUS] = 0x8AC;
    __DSPRegs[DSP_MAILBOX_IN_HI] = 0;
    while (((__DSPRegs[DSP_MAILBOX_OUT_HI] << 16) | __DSPRegs[DSP_MAILBOX_OUT_LO]) & 0x80000000) {
    }
    start_tick = OSGetTick();
    while ((s32)(OSGetTick() - start_tick) < 44) {
    }
    reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    __DSPRegs[DSP_CONTROL_STATUS] = reg16 | DSPCR_RES;
    reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    while (reg16 & DSPCR_RES) {
        reg16 = __DSPRegs[DSP_CONTROL_STATUS];
    }
}
