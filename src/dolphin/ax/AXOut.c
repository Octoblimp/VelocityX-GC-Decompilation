/* Dolphin SDK AX library: audio output, DSP boot and the per-frame AI DMA callback. */

#include "common.h"
#include <dolphin/ax.h>
#include <dolphin/dsp.h>

/* The file's .bss statics in link order; the code reaches all of them through __AXOutBuffer. */
typedef struct AXOutStatics {
    /* 0x000 */ s16 outBuffer[2][0x140];  /* AI DMA double buffer */
    /* 0x500 */ u32 sBuffer[0xA0];        /* surround buffer */
    /* 0x780 */ AXPROFILE localProfile;
    /* 0x7B8 */ DSPTaskInfo task;
    /* 0x808 */ u8 dramImage[0x2000];
} AXOutStatics;

extern s32 __AXOutDspReady;
extern u8 axDspSlave[7968];
extern u16 axDspSlaveLength;
extern u8 __AXOutBuffer[1976];
extern s32 __AXDSPInitFlag;
extern s32 __AXDSPDoneFlag;
void *DSPAssertTask(void *);
static void __AXDSPResumeCallback(void);
void DSPInit(void);
s32 DSPCheckInit(void);
extern s32 __AXOsTime;
extern u32 g_axFrameStartTick;
extern u8 task[16488];
void __AXOutNewFrame();
typedef s64 OSTime;
OSTime OSGetTime(void);
BOOL OSDisableInterrupts(void);
void __AXOutInit(void);
void DCFlushRange(void *, u32);
extern s32 __AXUserFrameCallback;
void *__AXGetCommandListAddress(void);
void __AXNextFrame(u32 sbuffer, u32 buffer);

void __AXSyncPBs(u32);
void __AXPrintStudio(void);
void __AXServiceCallbackStack(void);
void __AXProcessAux(void);
void AIInitDMA(void *, u32);
s32 __AXGetNumVoices(void);
s32 __AXGetCurrentProfile(void);
void DSPSendMailToDSP(u32);
extern u32 __AXOutFrame;
/* AX per-frame update: syncs parameter blocks, kicks the DSP with a new command list,
 * runs callbacks and aux processing, starts the next audio DMA and records profile timings. */
void __AXOutNewFrame(lag)
u32 lag;
{
    AXOutStatics *buf = (AXOutStatics *)__AXOutBuffer;
    void *cmdList;
    u8 *profile;
    u8 *timings;
    s32 n;

    buf->localProfile.axFrameStart = OSGetTime();
    __AXSyncPBs(lag);
    __AXPrintStudio();
    cmdList = __AXGetCommandListAddress();
    DSPSendMailToDSP(0xBABE0180);
    while ((u32)DSPCheckMailToDSP() != 0) {
    }
    DSPSendMailToDSP((u32)cmdList);
    while ((u32)DSPCheckMailToDSP() != 0) {
    }
    __AXServiceCallbackStack();
    buf->localProfile.auxProcessingStart = OSGetTime();
    __AXProcessAux();
    buf->localProfile.auxProcessingEnd = OSGetTime();
    buf->localProfile.userCallbackStart = OSGetTime();
    if ((u32)__AXUserFrameCallback != 0) {
        ((void (*)(void))__AXUserFrameCallback)();
    }
    buf->localProfile.userCallbackEnd = OSGetTime();
    __AXNextFrame((u32)buf->sBuffer, (u32)buf->outBuffer[__AXOutFrame]);
    __AXOutFrame += 1;
    __AXOutFrame &= 1;
    AIInitDMA(buf->outBuffer[__AXOutFrame], 0x280);
    buf->localProfile.axFrameEnd = OSGetTime();
    buf->localProfile.axNumVoices = __AXGetNumVoices();
    profile = (u8 *)__AXGetCurrentProfile();
    if (profile != 0) {
        timings = (u8 *)&buf->localProfile;
        for (n = 7; n != 0; n--) {
            profile[0] = timings[0];
            profile[1] = timings[1];
            profile[2] = timings[2];
            profile[3] = timings[3];
            profile[4] = timings[4];
            profile[5] = timings[5];
            profile[6] = timings[6];
            profile[7] = timings[7];
            timings += 8;
            profile += 8;
        }
    }
}

/* AI stream DMA callback: timestamp the start of a frame; if the DSP is
   already ready start the next frame, otherwise mark it pending and kick
   the DSP task. */
void __AXOutAiCallback(void) {
    if ((u32)__AXOutDspReady == 0) {
        *(OSTime *)&__AXOsTime = OSGetTime();
    }
    if ((u32)__AXOutDspReady == 1) {
        __AXOutDspReady = 0;
        __AXOutNewFrame(0);
        return;
    }
    __AXOutDspReady = 2;
    DSPAssertTask(&task);
}

/* DSP init-done callback: flags that the AX DSP has finished initializing. */
static void __AXDSPInitCallback(void) {
    __AXDSPInitFlag = 1;
}

static void __AXDSPResumeCallback(void) {
    OSTime now;
    if ((u32)__AXOutDspReady == 2U) {
        __AXOutDspReady = 0U;
        now = OSGetTime();
        __AXOutNewFrame((u32)now - g_axFrameStartTick >> 2U, (u32)now, __AXOsTime);
        return;
    }
    __AXOutDspReady = 1U;
}

/* DSP done callback: signals that the AX DSP finished its task. */
static void __AXDSPDoneCallback(void) {
    __AXDSPDoneFlag = 1;
}

void __AXOutInitDSP(void) {
    AXOutStatics *buffer = (AXOutStatics *)__AXOutBuffer;
    buffer->task.iram_mmem_addr = (u16 *)axDspSlave;
    buffer->task.iram_length = axDspSlaveLength;
    buffer->task.iram_addr = 0;
    buffer->task.dram_mmem_addr = (u16 *)buffer->dramImage;
    buffer->task.dram_length = 0x2000;
    buffer->task.dram_addr = 0;
    buffer->task.dsp_init_vector = 0x10;
    buffer->task.dsp_resume_vector = 0x30;
    buffer->task.init_cb = (DSPCallback)__AXDSPInitCallback;
    buffer->task.res_cb = (DSPCallback)__AXDSPResumeCallback;
    buffer->task.done_cb = (DSPCallback)__AXDSPDoneCallback;
    buffer->task.req_cb = 0;
    buffer->task.priority = 0;
    __AXDSPInitFlag = 0;
    __AXDSPDoneFlag = 0;
    if (DSPCheckInit() == 0) DSPInit();
    DSPAddTask(&buffer->task);
    while (__AXDSPInitFlag == 0) {
    }
}

extern s32 __AXDebugSteppingMode;
void __AXOutInit(void) {
    AXOutStatics *buf = (AXOutStatics *)__AXOutBuffer;
    u32 *p;
    u32 i;
    __AXOutFrame = 0;
    __AXDebugSteppingMode = 0;
    p = (u32 *)buf->outBuffer;
    for (i = 0; i < sizeof(buf->outBuffer) / 4; i++) {
        p[i] = 0;
    }
    DCFlushRange(buf->outBuffer, sizeof(buf->outBuffer));
    p = buf->sBuffer;
    for (i = 0; i < sizeof(buf->sBuffer) / 4; i++) {
        p[i] = 0;
    }
    DCFlushRange(buf->sBuffer, sizeof(buf->sBuffer));
    __AXOutInitDSP();
    AIRegisterDMACallback(__AXOutAiCallback);
    __AXNextFrame((u32)buf->sBuffer, (u32)buf->outBuffer[1]);
    __AXOutDspReady = 1;
    __AXUserFrameCallback = 0;
    AIInitDMA(buf->outBuffer[__AXOutFrame], 0x280);
    AIStartDMA();
}

void AIStopDMA();
void DSPHalt();
s32 DSPGetDMAStatus(void);
void DSPReset();

/* Shuts down AX audio output: stops the audio DMA, halts and resets the DSP. */
void __AXOutQuit(void) {
    BOOL interruptsWereEnabled;
    interruptsWereEnabled = OSDisableInterrupts();
    __AXUserFrameCallback = 0;
    AIStopDMA();
    DSPHalt();
    while ((u32)DSPGetDMAStatus() != 0U) {
    }
    DSPReset();
    OSRestoreInterrupts(interruptsWereEnabled);
}

/* Registers the callback the audio library calls once per audio frame. */
void AXRegisterCallback(s32 callback) {
    __AXUserFrameCallback = callback;
}
