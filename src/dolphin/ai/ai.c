/* Dolphin SDK AI library: the audio interface (DMA, streaming and sample rates). */

#include "common.h"

typedef struct AIRegisterBlock { u32 control; u32 volume; } AIRegisterBlock;
void OSRestoreInterrupts();
/* lbl_803C73FC..741C: low words of the s64 timing values below (AIInit, still NonMatching, writes them separately) */
extern s32 lbl_803C73FC;
extern s32 lbl_803C741C;
extern s64 bound_32KHz;
extern s64 buffer;
extern s64 min_wait;
extern s32 lbl_803C740C;
extern s32 lbl_803C7404;
extern s64 bound_48KHz;
extern s64 max_wait;
extern s32 lbl_803C7414;
void OSClearContext(void *);
void OSSetCurrentContext(void *);
typedef s64 OSTime;
OSTime OSGetTime(void);
BOOL OSDisableInterrupts(void);
extern u32 __AI_init_flag;
extern s32 __AIS_Callback;
extern u32 __CallbackStack;
static void __AICallbackStackSwitch(void (*)(void));
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(u32);
typedef struct OSContext {
    u8 dummy[0x2c0];
} OSContext;
extern u8 regs[120];

extern s32 __AID_Callback;
/* Installs a new AI DMA callback and returns the previous one. */
s32 AIRegisterDMACallback(s32 callback) {
    BOOL enable;
    s32 oldCallback;

    oldCallback = __AID_Callback;
    enable = OSDisableInterrupts();
    __AID_Callback = callback;
    OSRestoreInterrupts(enable);
    return oldCallback;
}

void AIInitDMA(u32 addr, u32 length) {
    s32 old = OSDisableInterrupts();
    volatile u16 *a = (volatile u16 *)0xCC005000;
    volatile u16 *b = (volatile u16 *)0xCC005000;
    volatile u16 *c = (volatile u16 *)0xCC005000;
    a[0x18] = (u16)((a[0x18] & ~0x3FF) | (addr >> 16));
    b[0x19] = (u16)((b[0x19] & ~0xFFE0) | (addr & 0xFFFF));
    c[0x1B] = (u16)((c[0x1B] & ~0x7FFF) | (u16)(length >> 5));
    OSRestoreInterrupts(old);
}

extern volatile u16 __AIRegs[];
/* Starts the audio interface DMA by setting the enable bit (0x8000) in the AI DMA length register. */
void AIStartDMA(void) {
    __AIRegs[27] |= 0x8000;
}

/* Stops the audio interface DMA by clearing the DMA-enable bit (0x8000) in the AI length register. */
void AIStopDMA(void) {
    __AIRegs[27] &= ~0x8000;
}

// Changes the AI stream play bit, initializing the sample-rate converter when starting playback.
void AISetStreamPlayState(u32 playState) {
    extern u32 AIGetStreamPlayState(void);
    extern u32 AIGetStreamSampleRate(void);
    extern s32 AIGetStreamVolLeft(void);
    extern s32 AIGetStreamVolRight(void);
    extern void AISetStreamVolLeft(s32);
    extern void AISetStreamVolRight(s32);
    extern s32 OSDisableInterrupts(void);
    extern void OSRestoreInterrupts(s32);
    extern void __AI_SRC_INIT(void);
    s32 interruptState;
    s32 savedRightVolume;
    s32 savedLeftVolume;

    if (playState != AIGetStreamPlayState()) {
        if (AIGetStreamSampleRate() == 0 && playState == 1) {
            savedRightVolume = AIGetStreamVolRight();
            savedLeftVolume = AIGetStreamVolLeft();
            AISetStreamVolRight(0);
            AISetStreamVolLeft(0);
            interruptState = OSDisableInterrupts();
            __AI_SRC_INIT();
            *(volatile u32 *)0xCC006C00 = (*(volatile u32 *)0xCC006C00 & 0xFFFFFFDF) | 0x20;
            *(volatile u32 *)0xCC006C00 = (*(volatile u32 *)0xCC006C00 & 0xFFFFFFFE) | 1;
            OSRestoreInterrupts(interruptState);
            AISetStreamVolLeft(savedRightVolume);
            AISetStreamVolRight(savedLeftVolume);
            return;
        }
        *(volatile u32 *)0xCC006C00 = (*(volatile u32 *)0xCC006C00 & 0xFFFFFFFE) | playState;
    }
}

/* Returns the AI streaming play state: bit 0 of the AI control register (0xCC006C00). */
s32 AIGetStreamPlayState(void) {
    volatile u32 *aiControl = (volatile u32 *)0xCC006C00;
    return *aiControl & 1;
}

#define AI_CR (*(volatile u32 *)0xCC006C00)

/* Sets the DSP sample rate: 0 = 32 kHz, 1 = 48 kHz. Switching to 32 kHz saves the stream volumes and
   play state, resets the sample-rate converter, restores the control bits and then the volumes. */
void AISetDSPSampleRate(u32 sampleRate) {
    extern u32 AIGetDSPSampleRate(void);
    extern u32 AIGetStreamSampleRate(void);
    extern s32 AIGetStreamVolLeft(void);
    extern s32 AIGetStreamVolRight(void);
    extern void AISetStreamVolLeft(s32);
    extern void AISetStreamVolRight(s32);
    extern s32 OSDisableInterrupts(void);
    extern void OSRestoreInterrupts(s32);
    extern void __AI_SRC_INIT(void);
    register s32 playState;
    s32 irqState;
    s32 streamRate;
    s32 volLeft;
    unsigned int volRight;

    if (sampleRate != AIGetDSPSampleRate()) {
        AI_CR &= 0xFFFFFFBF;
        if (sampleRate == 0) {
            volLeft = AIGetStreamVolLeft();
            volRight = AIGetStreamVolRight();
            playState = AI_CR & 1;
            streamRate = AIGetStreamSampleRate();
            AISetStreamVolLeft(0);
            AISetStreamVolRight(0);
            irqState = OSDisableInterrupts();
            __AI_SRC_INIT();
            AI_CR = (AI_CR & 0xFFFFFFDF) | 0x20;
            AI_CR = (AI_CR & 0xFFFFFFFD) | (streamRate * 2);
            AI_CR = (AI_CR & 0xFFFFFFFE) | playState;
            AI_CR |= 0x40;
            OSRestoreInterrupts(irqState);
            AISetStreamVolLeft(volLeft);
            AISetStreamVolRight(volRight);
        }
    }
}

/* Returns the DSP sample rate: 0 = 32 kHz, 1 = 48 kHz (inverse of AI control bit 6). */
s32 AIGetDSPSampleRate(void) {
    volatile u32 *aiControl = (volatile u32 *)0xCC006C00;
    return ((*aiControl >> 6) & 1) ^ 1;
}

static void __AI_set_stream_sample_rate(u32 rate) {
    extern u32 AIGetStreamSampleRate(void);
    extern s32 AIGetStreamVolLeft(void);
    extern s32 AIGetStreamVolRight(void);
    extern void AISetStreamPlayState(s32);
    extern void AISetStreamVolLeft(s32);
    extern void AISetStreamVolRight(s32);
    extern s32 OSDisableInterrupts(void);
    extern void OSRestoreInterrupts(s32);
    extern void __AI_SRC_INIT(void);
    s32 old;
    s32 state;
    s32 left_vol;
    s32 right_vol;
    s32 use_32KHz;
    s32 tmp;

    if (rate != AIGetStreamSampleRate()) {
        tmp = *(volatile u32 *)0xCC006C00 & 1;
        state = tmp;
        left_vol = AIGetStreamVolLeft();
        right_vol = AIGetStreamVolRight();
        AISetStreamVolRight(0);
        AISetStreamVolLeft(0);
        use_32KHz = *(volatile u32 *)0xCC006C00 & 0x40;
        *(volatile u32 *)0xCC006C00 = *(volatile u32 *)0xCC006C00 & 0xFFFFFFBF;
        old = OSDisableInterrupts();
        __AI_SRC_INIT();
        *(volatile u32 *)0xCC006C00 |= use_32KHz;
        *(volatile u32 *)0xCC006C00 = (*(volatile u32 *)0xCC006C00 & 0xFFFFFFDF) | 0x20;
        *(volatile u32 *)0xCC006C00 = (*(volatile u32 *)0xCC006C00 & 0xFFFFFFFD) | (rate * 2);
        OSRestoreInterrupts(old);
        AISetStreamPlayState(state);
        AISetStreamVolLeft(left_vol);
        AISetStreamVolRight(right_vol);
    }
}

/* Returns the AI streaming sample rate: bit 1 of the AI control register (0xCC006C00). */
s32 AIGetStreamSampleRate(void) {
    return ((*(volatile u32 *) 0xCC006C00) >> 1U) & 1;
}

extern volatile u32 __AISRegs[];
/* Sets the left-channel stream volume (low 8 bits of the AI volume register). */
void AISetStreamVolLeft(s32 volume) {
 volatile AIRegisterBlock *regs=(volatile AIRegisterBlock *)__AISRegs;
 regs->volume=(regs->volume&~0xffU)|(volume&0xff);
}

/* Returns the left channel volume of the AI stream (low byte of the AI volume register at 0xCC006C04). */
u8 AIGetStreamVolLeft(void) {
    return (u8) *(s32 *) 0xCC006C04;
}

/* Sets the right-channel stream volume (bits 8-15 of the AI volume register). */
void AISetStreamVolRight(s32 volume) {
    volatile AIRegisterBlock *regs = (volatile AIRegisterBlock *)__AISRegs;
    regs->volume = (regs->volume & ~0xff00U) | ((volume & 0xff) << 8);
}

/* Returns the right-channel streaming volume: bits 8-15 of the AI volume register (0xCC006C04). */
u8 AIGetStreamVolRight(void) {
    return (*(volatile u32 *)0xCC006C04) >> 8;
}

static void __AIDHandler();
static void __AISHandler();

void AIInit(s32 stack) {
    u32 rate;

    if ((s32)__AI_init_flag == 1) {
        return;
    }
    rate = (*(u32 *)0x800000F8 / 4) / 125000;
    lbl_803C73FC = (rate * 0x7B24) / 8000;
    lbl_803C7404 = (rate * 0xA428) / 8000;
    lbl_803C740C = (rate * 0xA410) / 8000;
    lbl_803C741C = (rate * 0xBB8) / 8000;
    lbl_803C7414 = (rate * 0xF618) / 8000;
    *(volatile u32 *)0xCC006C00 = (*(volatile u32 *)0xCC006C00 & 0xFFFFFFDF) | 0x20;
    bound_32KHz = 0;
    bound_48KHz = 0;
    min_wait = 0;
    max_wait = 0;
    buffer = 0;
    *(volatile u32 *)0xCC006C04 = *(volatile u32 *)0xCC006C04 & 0xFFFF00FF;
    *(volatile u32 *)0xCC006C04 = *(volatile u32 *)0xCC006C04 & 0xFFFFFF00;
    *(volatile u32 *)0xCC006C0C = 0;
    __AI_set_stream_sample_rate(1);
    AISetDSPSampleRate(0);
    __AIS_Callback = 0;
    __AID_Callback = 0;
    __CallbackStack = stack;
    __OSSetInterruptHandler(5, __AIDHandler);
    __OSUnmaskInterrupts(0x04000000);
    __OSSetInterruptHandler(8, __AISHandler);
    __OSUnmaskInterrupts(0x800000);
    __AI_init_flag = 1;
}

/* Marks the AI (audio interface) subsystem as uninitialized so AIInit can run again. */
void AIReset(void) {
    __AI_init_flag = 0;
}

static void __AISHandler(s32 interrupt, void *interruptedContext) {
    u32 *hw = (u32 *)0xCC000000;
    u8 ctx[0x2c0];
    void *context;

    hw[0x1b00] |= 8;
    context = interruptedContext;
    OSClearContext(ctx);
    OSSetCurrentContext(ctx);
    if ((u32)__AIS_Callback != 0) {
        u32 *ai = hw + 0x1b00;
        ((void (*)(u32))__AIS_Callback)(ai[2]);
    }
    OSClearContext(ctx);
    OSSetCurrentContext(context);
}

static void __AIDHandler(s32 interrupt, void *context) {
    OSContext ctx;
    volatile u16 *p = (volatile u16 *)0xCC005000;
    u16 temp = p[5];
    p[5] = (temp & ~0xA0) | 0x8;
    OSClearContext(&ctx);
    OSSetCurrentContext(&ctx);
    if ((u32)__AID_Callback != 0) {
        if (__CallbackStack != 0) {
            __AICallbackStackSwitch((void (*)(void))__AID_Callback);
        } else {
            ((void (*)(void))__AID_Callback)();
        }
    }
    OSClearContext(&ctx);
    OSSetCurrentContext(context);
}

static void __AICallbackStackSwitch(void (*cb)(void)) {
    cb();
}

static void __AI_SRC_INIT(void) {
    OSTime t1;
    OSTime t2;
    OSTime d;
    s32 wait;
    s32 n;

    n = 0;
    while (n == 0) {
        *(u32 *)0xCC006C00 = (*(u32 *)0xCC006C00 & ~0x20) | 0x20;
        *(u32 *)0xCC006C00 &= ~0x2;
        *(u32 *)0xCC006C00 = (*(u32 *)0xCC006C00 & ~0x1) | 0x1;
        while (*(u32 *)0xCC006C08 == *(u32 *)0xCC006C08) {}
        t1 = OSGetTime();
        *(u32 *)0xCC006C00 = (*(u32 *)0xCC006C00 & ~0x2) | 0x2;
        *(u32 *)0xCC006C00 = (*(u32 *)0xCC006C00 & ~0x1) | 0x1;
        while (*(u32 *)0xCC006C08 == *(u32 *)0xCC006C08) {}
        t2 = OSGetTime();
        d = t2 - t1;
        *(u32 *)0xCC006C00 &= ~0x2;
        *(u32 *)0xCC006C00 &= ~0x1;
        n = (d >= bound_32KHz && d <= bound_48KHz) ? 1 : 0;
    }
    wait = 0;
    while (OSGetTime() < d) {}
}
