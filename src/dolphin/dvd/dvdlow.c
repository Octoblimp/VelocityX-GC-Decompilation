/* Dolphin SDK DVD library: low-level drive commands (DI registers) and the read/seek workaround. */

#include "common.h"

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma optimization_level 1

volatile u32 __DIRegs[64] : 0xCC006000;
extern s64 LastResetEnd_803C72B8;
extern u32 ResetOccurred_803C72C0;
u32 __OSMaskInterrupts(u32 global);
void OSClearContext(void *);
void OSSetCurrentContext(void *);
void OSRestoreInterrupts(s32);
typedef s64 OSTime;
OSTime __OSGetSystemTime(void);
s32 DVDLowRead(s32, s32, u32, s32);
BOOL OSDisableInterrupts(void);
void OSCreateAlarm(s32 *alarm);
void OSSetAlarm(void *alarm, s32 pad, OSTime tick, void *handler);
void __DVDLowSetWAType(s32, s32);
void OSInitAlarm(void);
extern s32 CommandList_802EF860[15];

/* One queued low-level command (the SDK's DVDCommand). */
typedef struct DVDCommand {
    /* 0x00 */ s32 cmd;
    /* 0x04 */ s32 addr;
    /* 0x08 */ s32 length;
    /* 0x0C */ u32 offset;
    /* 0x10 */ s32 callback;
} DVDCommand;

/* A read request: memory address, byte length and disc offset (the SDK's DVDBuffer). */
typedef struct DVDBuffer {
    /* 0x00 */ s32 addr;
    /* 0x04 */ u32 length;
    /* 0x08 */ u32 offset;
} DVDBuffer;

/* The file's .bss statics in link order; DVDLowRead reaches all of them through CommandList. */
typedef struct DVDLowStatics {
    /* 0x00 */ DVDCommand CommandList[3];
    /* 0x3C */ u8 pad_3C[4];
    /* 0x40 */ u8 AlarmForWA[0x28];       /* OSAlarm */
    /* 0x68 */ u8 AlarmForTimeout[0x28];  /* OSAlarm */
    /* 0x90 */ u8 AlarmForBreak[0x28];    /* OSAlarm */
    /* 0xB8 */ DVDBuffer Prev;
    /* 0xC4 */ DVDBuffer Curr;
} DVDLowStatics;
extern s32 NextCommandNumber_803C72EC;

/* DVD workaround init: resets the command counter, marks the first command slot empty (-1), then sets up the low-level WA type and alarm. */
void __DVDInitWA(void) {
    NextCommandNumber_803C72EC = 0;
    CommandList_802EF860[0] = -1;
    __DVDLowSetWAType(0, 0);
    OSInitAlarm();
}

void Read(s32, s32, s32, s32);
s32 DVDLowSeek(s32, s32);
static void AlarmHandler(void) {
    s32 (*list)[5] = (s32 (*)[5])CommandList_802EF860;
    s32 i = NextCommandNumber_803C72EC;
    s32 cmd = list[i][0];
    if (cmd == 1) {
        NextCommandNumber_803C72EC++;
        Read(list[i][1], list[i][2], list[i][3], list[i][4]);
    } else if (cmd == 2) {
        NextCommandNumber_803C72EC++;
        DVDLowSeek(list[i][3], list[i][4]);
    }
}

/* DVD timeout alarm: runs the pending timeout callback (error code 0x10) in a scratch OS context, then restores the interrupted context. */
static void AlarmHandlerForTimeout(void *alarm, void *interruptedContext) {
    extern void (*Callback_803C72B0)(s32);
    u8 scratchContext[0x2c8];
    void (*timeoutCallback)(s32);

    __OSMaskInterrupts(0x400);
    OSClearContext(scratchContext);
    OSSetCurrentContext(scratchContext);
    timeoutCallback = Callback_803C72B0;
    Callback_803C72B0 = 0;
    if (timeoutCallback) {
        timeoutCallback(0x10);
    }
    OSClearContext(scratchContext);
    OSSetCurrentContext(interruptedContext);
}

static void SeekTwiceBeforeRead(s32 addr, s32 length, u32 offset, u32 callback) {
    extern s32 CommandList_802EF860[15];

/* One queued low-level command (the SDK's DVDCommand). */
typedef struct DVDCommand {
    /* 0x00 */ s32 cmd;
    /* 0x04 */ s32 addr;
    /* 0x08 */ s32 length;
    /* 0x0C */ u32 offset;
    /* 0x10 */ s32 callback;
} DVDCommand;

/* A read request: memory address, byte length and disc offset (the SDK's DVDBuffer). */
typedef struct DVDBuffer {
    /* 0x00 */ s32 addr;
    /* 0x04 */ u32 length;
    /* 0x08 */ u32 offset;
} DVDBuffer;

/* The file's .bss statics in link order; DVDLowRead reaches all of them through CommandList. */
typedef struct DVDLowStatics {
    /* 0x00 */ DVDCommand CommandList[3];
    /* 0x3C */ u8 pad_3C[4];
    /* 0x40 */ u8 AlarmForWA[0x28];       /* OSAlarm */
    /* 0x68 */ u8 AlarmForTimeout[0x28];  /* OSAlarm */
    /* 0x90 */ u8 AlarmForBreak[0x28];    /* OSAlarm */
    /* 0xB8 */ DVDBuffer Prev;
    /* 0xC4 */ DVDBuffer Curr;
} DVDLowStatics;
    extern s32 WorkAroundSeekLocation_803C72D0;
    extern s32 NextCommandNumber_803C72EC;
    void DVDLowSeek(s32, s32);
    s32 *c;
    s32 newOffset;
    u32 alignedOffset;

    alignedOffset = offset & 0xFFFF8000;
    c = CommandList_802EF860;
    newOffset = (alignedOffset == 0) ? 0 : alignedOffset + WorkAroundSeekLocation_803C72D0;
    c[0] = 2;
    c[3] = newOffset;
    c[4] = callback;
    c[5] = 1;
    c[6] = addr;
    addr = newOffset;
    c[7] = length;
    length = callback;
    c[8] = offset;
    c[9] = callback;
    c[10] = -1;
    NextCommandNumber_803C72EC = 0;
    DVDLowSeek(addr, length);
}

volatile u32 __DIRegs_DVDLowRead[16] : 0xCC006000;
extern u32 WorkAroundType_803C72CC;
extern s32 FirstRead;
extern s32 LastReadFinished;
extern s32 lbl_803C72DC; /* low word of LastReadFinished (an OSTime) */
s32 DVDLowRead(s32 addr, s32 length, u32 offset, s32 callback) {
    DVDLowStatics *cl;
    s32 distance;
    u32 limit;
    u32 start;
    u32 end;
    u64 now;
    u64 last;
    u64 diff;
    u64 delay;

    cl = (DVDLowStatics *)CommandList_802EF860;
    *(volatile u32 *)0xCC006018 = length;
    cl->Curr.addr = addr;
    cl->Curr.length = length;
    cl->Curr.offset = offset;
    if (WorkAroundType_803C72CC == 0) {
        cl->CommandList[0].cmd = -1;
        NextCommandNumber_803C72EC = 0;
        Read(addr, length, offset, callback);
        return 1;
    }
    if (WorkAroundType_803C72CC == 1) {
        if (FirstRead != 0) {
            SeekTwiceBeforeRead(addr, length, offset, callback);
            return 1;
        }
        start = offset >> 15;
        end = (cl->Prev.offset + (cl->Prev.length - 1)) >> 15;
        if (*(u8 *)DVDGetCurrentDiskID() != 0) {
            distance = 5;
        } else {
            distance = 0xF;
        }
        if (start <= end - 2 && start < end + distance + 3) {
            if ((end == start) || (end + 1 == start)) {
                now = __OSGetSystemTime();
                last = ((u64)LastReadFinished << 32) | (u32)lbl_803C72DC;
                diff = now - last;
                limit = (*(u32 *)0x800000F8 / 4000) * 5;
                if (diff >= limit) {
                    cl->CommandList[0].cmd = -1;
                    NextCommandNumber_803C72EC = 0;
                    Read(addr, length, offset, callback);
                } else {
                    cl->CommandList[0].cmd = 1;
                    cl->CommandList[0].addr = addr;
                    cl->CommandList[0].length = length;
                    cl->CommandList[0].offset = offset;
                    cl->CommandList[0].callback = callback;
                    cl->CommandList[1].cmd = -1;
                    delay = limit - diff;
                    NextCommandNumber_803C72EC = 0;
                    OSCreateAlarm((s32 *)cl->AlarmForWA);
                    OSSetAlarm((s32 *)cl->AlarmForWA, 0, 0, AlarmHandler);
                }
            } else {
                SeekTwiceBeforeRead(addr, length, offset, callback);
            }
        } else {
            cl->CommandList[0].cmd = -1;
            NextCommandNumber_803C72EC = 0;
            Read(addr, length, offset, callback);
        }
    }
    return 1;
}

s32 DVDLowSeek(s32 offset, s32 callback) {
    extern s32 Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    extern u8 AlarmForTimeout_802EF8C8[40];
    extern void AlarmHandlerForTimeout();
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, s64, void *);
    u32 *di;
    u8 *alarm;
    u32 tick;
    Callback_803C72B0 = callback;
    di = (u32 *)0xCC006000;
    StopAtNextInt_803C72A8 = 0;
    di[2] = 0xAB000000;
    di[3] = (u32)offset >> 2;
    alarm = AlarmForTimeout_802EF8C8;
    di[7] = 1;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm(alarm);
    OSSetAlarm(alarm, tick, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowWaitCoverClose(void *callback) {
    extern void *Callback_803C72B0;
    extern volatile s32 StopAtNextInt_803C72A8;
    extern volatile s32 WaitingCoverClose_803C72C4;
    Callback_803C72B0 = callback;
    WaitingCoverClose_803C72C4 = 1;
    StopAtNextInt_803C72A8 = 0;
    __DIRegs[1] = 2;
    return 1;
}

s32 DVDLowReadDiskID(void *diskID, void *callback) {
    extern void *Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    extern u8 AlarmForTimeout_802EF8C8[40];
    extern void AlarmHandlerForTimeout();
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, s64, void *);
    u8 *alarm;
    u32 tick;
    volatile u32 *di = (volatile u32 *)0xCC006000;
    Callback_803C72B0 = callback;
    StopAtNextInt_803C72A8 = 0;
    di[2] = 0xA8000040;
    di[3] = 0;
    di[4] = 0x20;
    di[5] = (u32)diskID;
    di[6] = 0x20;
    di[7] = 3;
    alarm = AlarmForTimeout_802EF8C8;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm(alarm);
    OSSetAlarm(alarm, tick, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowStopMotor(void *callback) {
    extern u8 AlarmForTimeout_802EF8C8[];
    extern void *Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    u32 *di;
    u8 *alarm;
    u32 tick;
    Callback_803C72B0 = callback;
    di = (u32 *)0xCC006000;
    StopAtNextInt_803C72A8 = 0;
    *(u32 *)0xCC006008 = 0xE3000000;
    di[7] = 1;
    alarm = AlarmForTimeout_802EF8C8;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm((s32 *)alarm);
    OSSetAlarm(alarm, 0x80000000, tick, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowRequestError(s32 cb) {
    extern void (*Callback_803C72B0)(s32);
    extern s32 StopAtNextInt_803C72A8;
    extern s32 AlarmForTimeout_802EF8C8[10];
    extern void OSSetAlarm(void *, s64, void *);
    s32 *alarm = AlarmForTimeout_802EF8C8;
    u32 timeout;
    volatile u32 *base = (volatile u32 *)0xCC000000;
    volatile u32 *hw = base + 0x1800;
    Callback_803C72B0 = (void (*)(s32))cb;
    StopAtNextInt_803C72A8 = 0;
    base[0x1802] = 0xE0000000;
    hw[7] = 1;
    timeout = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm(alarm);
    OSSetAlarm(alarm, timeout, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowInquiry(u32 addr, void *callback) {
    extern void *Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    extern u8 AlarmForTimeout_802EF8C8[40];
    extern void AlarmHandlerForTimeout();
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, s64, void *);
    u8 *alarm;
    u32 tick;
    u32 *hw = (u32 *)0xCC000000;
    u32 *di;
    u32 len = 0x20;
    s32 zero = 0;
    Callback_803C72B0 = callback;
    di = hw + 0x6000 / 4;
    StopAtNextInt_803C72A8 = zero;
    hw[0x6008 / 4] = 0x12000000;
    alarm = AlarmForTimeout_802EF8C8;
    di[4] = len;
    di[5] = addr;
    di[6] = len;
    di[7] = 3;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm(alarm);
    OSSetAlarm(alarm, tick, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowAudioStream(u32 subcmd, u32 addr, u32 length, void *callback) {
    extern void *Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    extern u8 AlarmForTimeout_802EF8C8[40];
    extern void AlarmHandlerForTimeout();
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, s64, void *);
    u8 *alarm;
    u32 tick;
    u32 *hw = (u32 *)0xCC000000;
    u32 *di;
    s32 zero = 0;
    Callback_803C72B0 = callback;
    di = hw + 0x6000 / 4;
    StopAtNextInt_803C72A8 = zero;
    alarm = AlarmForTimeout_802EF8C8;
    di[2] = subcmd | 0xE1000000;
    di[3] = length >> 2;
    di[4] = addr;
    di[7] = 1;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm(alarm);
    OSSetAlarm(alarm, tick, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowRequestAudioStatus(u32 subcmd, void *callback) {
    extern void *Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    extern u8 AlarmForTimeout_802EF8C8[40];
    extern void AlarmHandlerForTimeout();
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, s64, void *);
    u8 *alarm;
    u32 tick;
    u32 *hw = (u32 *)0xCC000000;
    u32 *di;
    s32 zero = 0;
    Callback_803C72B0 = callback;
    di = hw + 0x6000 / 4;
    StopAtNextInt_803C72A8 = zero;
    alarm = AlarmForTimeout_802EF8C8;
    di[2] = subcmd | 0xE2000000;
    di[7] = 1;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm(alarm);
    OSSetAlarm(alarm, tick, AlarmHandlerForTimeout);
    return 1;
}

s32 DVDLowAudioBufferConfig(s32 enable, u32 size, void *callback) {
    extern u8 AlarmForTimeout_802EF8C8[];
    extern void *Callback_803C72B0;
    extern s32 StopAtNextInt_803C72A8;
    u8 *alarm;
    u32 tick;
    u32 flag = 0;
    volatile u32 *di = (volatile u32 *)0xCC006000;
    Callback_803C72B0 = callback;
    StopAtNextInt_803C72A8 = 0;
    if (enable != 0) {
        flag = 0x10000;
    }
    di = (volatile u32 *)0xCC006000;
    di[2] = size | (flag | 0xE4000000);
    di[7] = 1;
    alarm = AlarmForTimeout_802EF8C8;
    tick = (*(u32 *)0x800000F8 >> 2) * 10;
    OSCreateAlarm((s32 *)alarm);
    OSSetAlarm(alarm, 0, tick, AlarmHandlerForTimeout);
    return 1;
}

void DVDLowReset(void) {
    volatile u32 *hw = (volatile u32 *)0xCC000000;
    volatile u32 *pi = hw + 0x3000/4;
    u32 reg;
    s64 delay;
    s64 resetStart;
    u32 clk;
    hw[0x6004/4] = 2;
    reg = hw[0x3024/4];
    pi += 9;
    *pi = (reg & ~4) | 1;
    resetStart = __OSGetSystemTime();
    clk = *(u32*)0x800000F8;
    delay = ((clk / 4 / 125000) * 12) / 8;
    while (__OSGetSystemTime() - resetStart < delay) {
    }
    *pi = reg | 5;
    ResetOccurred_803C72C0 = 1;
    LastResetEnd_803C72B8 = __OSGetSystemTime();
}

extern s32 StopAtNextInt_803C72A8;
extern s32 Breaking;
#pragma push
#pragma scheduling off
BOOL DVDLowBreak(void) {
    StopAtNextInt_803C72A8 = 1;
    return Breaking = 1;
}
#pragma pop
/* Clears the DI interrupt status register's callback slot and returns the previous callback. */
s32 DVDLowClearCallback(void) {
    extern s32 Callback_803C72B0;
    s32 prevCallback;
    u32 *diRegs = (u32 *)0xCC006000;
    s32 zero = 0;

    diRegs[1] = zero;
    prevCallback = Callback_803C72B0;
    Callback_803C72B0 = zero;
    return prevCallback;
}

extern u32 WorkAroundSeekLocation_803C72D0;
/* Sets the DVD workaround type and seek location, with interrupts disabled. */
void __DVDLowSetWAType(s32 type, s32 location) {
    int enabled;
    u32 loc = location;
    u32 t = type;
    enabled = OSDisableInterrupts();
    WorkAroundType_803C72CC = t;
    WorkAroundSeekLocation_803C72D0 = loc;
    OSRestoreInterrupts(enabled);
}
