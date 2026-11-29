/* Dolphin SDK SI library: serial interface (controller port) transfers, polling and device type detection. */

#include "common.h"

/* SI hardware registers (0xCC006400): per-channel out/in buffers, poll, COMCSR (13), status (14), I/O buffer (32+). */
u32 __SIRegsN[64] : 0xCC006400;
volatile u32 __SIRegsAddr[64] : 0xCC006400;

/* The SI communication control/status register (COMCSR). */
typedef struct {
    u32 tcint : 1;
    u32 tcintmsk : 1;
    u32 comerr : 1;
    u32 rdstint : 1;
    u32 rdstintmsk : 1;
    u32 pad0 : 4;
    u32 outlngth : 7;
    u32 pad1 : 1;
    u32 inlngth : 7;
    u32 pad2 : 5;
    u32 channel : 2;
    u32 tstart : 1;
} SIComm_s;
typedef union { u32 val; SIComm_s f; } SIComm_u;

/* A queued transfer: one per channel. */
typedef struct SIPacket {
    s32 chan; /* -1 when the slot is unused */
    u8 pad_04[0x20 - 0x04];
} SIPacket;

/* Packet[4], then Alarm[4] and the transfer times, as laid out in .bss. */
typedef struct SIState {
    SIPacket packet[4];                     /* 0x000 */
    struct SIAlarm { u8 data[0x28]; } alarm[4]; /* 0x080 */
    s64 typeTime[4];                        /* 0x120 */
    s64 xferTime[4];                        /* 0x140 */
    void *typeCallback[4][4];               /* 0x160 */
    void *rdstHandler[4];                   /* 0x1A0 */
    u32 inputBufferValid[4];                /* 0x1B0 */
    u32 inputBuffer[4][2];                  /* 0x1C0: last response words per channel */
    u32 inputBufferVcount[4];               /* 0x1E0 */
    u32 unk1F0[4];
} SIState;

/* Module data (.data/.bss/.sbss). Si: the transfer in flight (chan, poll, inputBytes, input, callback). */
extern u32 Si_800D9E70[5];
extern s32 Type_800D9E84[4];
extern SIPacket Packet_803096E0[16];
extern long long XferTime[4];
extern long long TypeTime_80309800[4];
extern u32 RDSTHandler[24];
extern u32 cmdTypeAndStatus; /* the "get type" command byte */

s64 __OSGetSystemTime(void);
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(s32);
BOOL OSDisableInterrupts(void);
void OSRestoreInterrupts(s32);
void OSCancelAlarm(void *);
void OSSetAlarm(void *alarm, s64 tick, void *handler);
s32 VIGetCurrentLine(void);

static u32 CompleteTransfer(void);
static void SIInterruptHandler();
s32 SIRegisterPollingHandler(void *);
s32 SIUnregisterPollingHandler(void *);
static s32 __SITransfer(s32, s32, s32, s32, s32, s32);
s32 SITransfer(s32, void *, u32, void *, u32, void *, s64);
static s32 SIGetResponseRaw(s32);
void GetTypeCallback(s32, u32, void *);
s32 SIGetType();
void SISetSamplingRate(u32);

/* Compiler settings this code was built with. */
#pragma dont_inline on
#pragma optimization_level 2

/* Returns 1 if an SI transfer is in progress (packet channel != -1), else 0. */
s32 SIBusy(void) {
    if ((s32)Si_800D9E70[0] != -1) {
        return 1;
    } else {
        return 0;
    }
}

/* Returns nonzero if the SI channel has a pending packet or is the one currently transferring. */
s32 SIIsChanBusy(s32 chan) {
    SIPacket *packet = &Packet_803096E0[chan];
    s32 busy = 1;
    if (packet->chan == -1) {
        if ((s32)Si_800D9E70[0] != chan) busy = 0;
    }
    return busy;
}

/* CompleteTransfer through SIUnregisterPollingHandler, and __SITransfer, are built at level 4. */
#pragma optimization_level 4
/* Dolphin SDK SI: finishes the in-flight SI transfer. Copies the received bytes out of the SI
   buffer, derives the channel's error status, and marks the transfer slot free (-1). */
static u32 CompleteTransfer(void)
{
  u32 *dst;
  u32 sr;
  u32 i;
  u32 rLen;
  u8 *input;
  u32 data;
  u32 *p = Si_800D9E70;
  sr = __SIRegsN[14];
  __SIRegsN[13] = (__SIRegsN[13] | 0x80000000) & (~1);
  if (((s32) p[0]) != (-1))
  {
    u32 *q;
    XferTime[p[0]] = __OSGetSystemTime();
    input = (u8 *) p[3];
    q = &p[2];
    rLen = p[2] / 4;
    for (i = 0; i < rLen; i++)
    {
      *(dst = (u32 *) input) = __SIRegsN[32 + i];
      input += 4;
    }

    rLen = (*q) & 3;
    if (rLen)
    {
      data = __SIRegsN[32 + i];
      for (i = 0; i < rLen; i++)
      {
        *(input++) = data >> ((3 - i) * 8);
      }

    }
    if (__SIRegsN[13] & 0x20000000)
    {
      sr >>= (3 - p[0]) * 8;
      sr &= 0xF;
      if (sr & 8)
      {
        if (!(p[5 + p[0]] & 0x80))
        {
          p[5 + p[0]] = 8;
        }
      }
      if (sr == 0)
      {
        sr = 4;
      }
    }
    else
    {
      TypeTime_80309800[p[0]] = __OSGetSystemTime();
      sr = 0;
    }
    p[0] = -1;
  }
  return sr;
}

static void SIInterruptHandler(s32 interrupt, void *context)
{
    u8 *pkt = (u8 *)Packet_803096E0;
    u32 *si = Si_800D9E70;
    u32 reg;

    reg = ((volatile u32 *)0xCC006400)[13];
    if ((reg & 0xC0000000) == 0xC0000000) {
        s32 i;
        s32 n;
        s32 *packet;
        s32 chan;
        u32 sr;
        void (*callback)(s32, u32, void *);
        u32 *type;

        chan = si[0];
        sr = CompleteTransfer();
        callback = (void (*)(s32, u32, void *))si[4];
        si[4] = 0;
        n = chan;
        for (i = 0; i < 4; ++i) {
            ++n;
            n %= 4;
            packet = (s32 *)(pkt + n * 0x20);
            if (packet[0] != -1 && *(s64 *)&packet[6] <= __OSGetSystemTime()) {
                if (__SITransfer(packet[0], packet[1], packet[2], packet[3], packet[4], packet[5])) {
                    OSCancelAlarm(pkt + n * 0x28 + 0x80);
                    packet[0] = -1;
                }
                break;
            }
        }
        if (callback) {
            callback(chan, sr, context);
        }
        {
            volatile u32 *regs = (volatile u32 *)0xCC006400;
            sr = regs[14];
            sr &= 0x0F000000 >> (8 * chan);
            regs[14] = sr;
        }
        type = &si[5 + chan];
        if (*type == 0x80) {
            s32 busy = 1;
            if (*(s32 *)(pkt + chan * 0x20) == -1 && (s32)si[0] != chan) {
                busy = 0;
            }
            if (!busy) {
                SITransfer(chan, &cmdTypeAndStatus, 1, type, 3, GetTypeCallback,
                           (65 * ((*(u32 *)0x800000F8 / 4) / 125000)) / 8);
            }
        }
    }
    if ((reg & 0x18000000) == 0x18000000) {
        s32 i;
        u32 vcount;
        u32 x;
        u32 *buf = (u32 *)(pkt + 0x1E0);
        void (**handler)(s32, void *);

        vcount = VIGetCurrentLine() + 1;
        x = (si[1] & 0x03FF0000) >> 16;
        for (i = 0; i < 4; ++i) {
            if (SIGetResponseRaw(i)) {
                buf[i] = vcount;
            }
        }
        for (i = 0; i < 4; ++i) {
            if (!(si[1] & (0x80000000 >> (24 + i)))) {
                continue;
            }
            if (buf[i] == 0 || buf[i] + x / 2 < vcount) {
                return;
            }
        }
        for (i = 0; i < 4; ++i) {
            buf[i] = 0;
        }
        handler = (void (**)(s32, void *))(pkt + 0x1A0);
        for (i = 0; i < 4; ++i) {
            if (handler[i]) {
                handler[i](interrupt, context);
            }
        }
    }
}
/* Enables or disables the SI polling interrupt (bit 27 of the SI comm control register); returns the previous state. */
static s32 SIEnablePollingInterrupt(s32 enable) {
    u32 *reg;
    s32 comCsr;
    s32 wasEnabled;
    s32 newCsr;
    SIPacket *pkt;
    BOOL enabled;
    s32 pad[4];

    pkt = Packet_803096E0;
    enabled = OSDisableInterrupts();
    reg = (u32 *)0xCC000000;
    comCsr = *(reg += 0x190D);
    if (comCsr & 0x08000000) {
        wasEnabled = 1;
    } else {
        wasEnabled = 0;
    }
    if (enable != 0) {
        ((SIState *)pkt)->inputBufferVcount[0] = 0;
        newCsr = comCsr | 0x08000000;
        ((SIState *)pkt)->inputBufferVcount[1] = 0;
        ((SIState *)pkt)->inputBufferVcount[2] = 0;
        ((SIState *)pkt)->inputBufferVcount[3] = 0;
    } else {
        newCsr = comCsr & 0xF7FFFFFF;
    }
    newCsr &= 0x7FFFFFFE;
    *reg = newCsr;
    OSRestoreInterrupts(enabled);
    return wasEnabled;
}

/* Adds a handler to the 4-slot SI polling handler table (if not already present) and enables the SI polling interrupt. Returns 1 on success, 0 if the table is full. */
s32 SIRegisterPollingHandler(void *handler) {
 u32 i; s32 intrEnabled;
 intrEnabled=OSDisableInterrupts();
 for(i=0;i<4;i++) if((void *)RDSTHandler[i] == handler) { OSRestoreInterrupts(intrEnabled); return 1; }
 for(i=0;i<4;i++) if(RDSTHandler[i] == 0) { RDSTHandler[i]=(u32)handler; SIEnablePollingInterrupt(1); OSRestoreInterrupts(intrEnabled); return 1; }
 OSRestoreInterrupts(intrEnabled); return 0;
}

/* Removes a handler from the RDST polling table; disables the polling interrupt when the table empties. Returns 1 if found. */
s32 SIUnregisterPollingHandler(void *handler) {
    s32 i;
    s32 enable;
    enable = OSDisableInterrupts();
    for (i = 0; i < 4; i++) {
        if ((void *)RDSTHandler[i] == handler) {
            RDSTHandler[i] = 0;
            for (i = 0; i < 4; i++) {
                if (RDSTHandler[i] != 0) break;
            }
            if (i == 4) SIEnablePollingInterrupt(0);
            OSRestoreInterrupts(enable);
            return 1;
        }
    }
    OSRestoreInterrupts(enable);
    return 0;
}
#pragma optimization_level reset

void SIInit(void) {
    u32 *reg;
    SIPacket *pkt = Packet_803096E0;

    pkt[3].chan = -1;
    pkt[2].chan = -1;
    pkt[1].chan = -1;
    pkt[0].chan = -1;
    Si_800D9E70[1] = 0;
    SISetSamplingRate(0);
    reg = (u32 *)0xCC006400;
    if (!(*(reg += 13) & 1)) {
        *reg = 0x80000000;
    }
    __OSSetInterruptHandler(0x14, SIInterruptHandler);
    __OSUnmaskInterrupts(0x800);
    SIGetType(0);
    SIGetType(1);
    SIGetType(2);
    SIGetType(3);
}

#pragma optimization_level 4
/* Starts an SI (serial interface) transfer on a channel: copies the output
 * buffer into the SI I/O registers and kicks off the transfer via COMCSR.
 * Returns FALSE if another transfer is in progress. */
static s32 __SITransfer(s32 chan, s32 output, s32 outputBytes, s32 input, s32 inputBytes, s32 callback) {
    BOOL enabled;
    u32 outWords;
    u32 i;
    u32 statusReg;
    SIComm_u comcsr;
    u32 *packet = Si_800D9E70; /* [0]=chan (-1 idle), [2]=inLen, [3]=input, [4]=callback */

    enabled = OSDisableInterrupts();
    if ((s32)packet[0] != -1) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    statusReg = __SIRegsN[14];
    statusReg &= 0x0F000000 >> (8 * chan);
    __SIRegsN[14] = statusReg;
    packet[0] = chan;
    packet[4] = callback;
    packet[2] = inputBytes;
    packet[3] = input;
    outWords = ((u32)outputBytes + 3) / 4;
    for (i = 0; i < outWords; i++) {
        __SIRegsN[32 + i] = ((u32 *)output)[i];
    }
    comcsr.val = __SIRegsN[13];
    comcsr.f.tcint = 1;
    comcsr.f.tcintmsk = (u32)callback ? 1 : 0;
    comcsr.f.outlngth = ((u32)outputBytes == 0x80) ? 0 : outputBytes;
    comcsr.f.inlngth = ((u32)inputBytes == 0x80) ? 0 : inputBytes;
    comcsr.f.channel = chan;
    comcsr.f.tstart = 1;
    __SIRegsN[13] = comcsr.val;
    OSRestoreInterrupts(enabled);
    return TRUE;
}
#pragma optimization_level reset

/* Returns the SI status register bits for a controller channel; if the channel's error bit is set and no type is latched, marks its type as 8 (no response). */
u32 SIGetStatus(s32 chan) {
    BOOL enabled;
    u32 status;
    s32 shift;

    enabled = OSDisableInterrupts();
    status = *(volatile u32 *)0xCC006438; /* SI_COMM status register */
    shift = (3 - chan) * 8;
    status >>= shift;
    if (status & 8) {
        if (!(Type_800D9E84[chan] & 0x80)) {
            Type_800D9E84[chan] = 8;
        }
    }
    OSRestoreInterrupts(enabled);
    return status;
}

/* Writes the command word for a SI channel (each channel has 3 registers: out buf, in buf hi, in buf lo). */
void SISetCommand(s32 chan, s32 command) {
    __SIRegsAddr[chan * 3] = command;
}

/* Starts the SI command transfer by setting bit 31 of the SI communication status register (0xCC006438). */
void SITransferCommands(void) {
    volatile u32 *siRegs = (volatile u32 *)0xCC006400;
    siRegs[14] = 1u << 31;
}

s32 SISetXY(s32 x, s32 y) {
    s32 val;
    BOOL enable;

    val = x << 16;
    val = val | (y << 8);
    enable = OSDisableInterrupts();
    Si_800D9E70[1] &= 0xFC0000FF;
    Si_800D9E70[1] |= val;
    val = Si_800D9E70[1];
    *(volatile s32 *)0xCC006430 = val;
    OSRestoreInterrupts(enable);
    return val;
}

u32 SIEnablePolling(u32 poll)
{
    BOOL enabled;
    u32 en;
    u32 *p;
    volatile u32 *sireg;

    if (poll == 0) {
        return Si_800D9E70[1];
    }
    enabled = OSDisableInterrupts();
    p = &Si_800D9E70[1];
    poll >>= 24;
    en = poll & 0xF0;
    en >>= 4;
    poll &= (en | 0x03FFFFF0);
    poll &= 0xFC0000FF;
    *p &= ~en;
    *p |= poll;
    poll = *p;
    sireg = (volatile u32 *)0xCC006400;
    sireg[0xE] = 0x80000000;
    sireg[0xC] = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

u32 SIDisablePolling(u32 poll)
{
    BOOL enabled;
    u32 *p;
    u32 mask;

    if (poll == 0) {
        return Si_800D9E70[1];
    }
    enabled = OSDisableInterrupts();
    p = &Si_800D9E70[1];
    mask = (poll >> 24) & 0xF0;
    poll = Si_800D9E70[1] & ~mask;
    *(volatile u32 *)0xCC006430 = poll;
    *p = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

static s32 SIGetResponseRaw(s32 chan)
{
    s32 level;
    u32 flags;
    s32 *type;
    u8 *pkt;
    u8 *dst;
    u32 *src;
    u32 *valid;
    u32 unused1;
    u32 unused2;

    pkt = (u8 *)Packet_803096E0;
    level = OSDisableInterrupts();
    flags = *(u32 *)0xCC006438;
    flags = flags >> ((3 - chan) * 8);
    if (flags & 8) {
        type = &Type_800D9E84[chan];
        if (!(*type & 0x80)) {
            *type = 8;
        }
    }
    OSRestoreInterrupts(level);
    if (flags & 0x20) {
        src = (u32 *)0xCC006400;
        src += chan * 3;
        dst = pkt + chan * 8;
        valid = (u32 *)(pkt + chan * 4);
        ((SIState *)pkt)->inputBuffer[chan][0] = src[1];
        ((SIState *)pkt)->inputBuffer[chan][1] = src[2];
        valid[0x6C] = 1;
        return 1;
    }
    return 0;
}

s32 SIGetResponse(s32 chan, void *response) {
    u8 *packet;
    volatile u32 *si;
    s32 enabled;
    s32 result;
    packet = (u8 *)Packet_803096E0;
    enabled = OSDisableInterrupts();
    if (SIGetStatus(chan) & 0x20) {
        si = (volatile u32 *)0xCC006400;
        si += chan * 3;
        ((SIState *)packet)->inputBuffer[chan][0] = si[1];
        ((SIState *)packet)->inputBuffer[chan][1] = si[2];
        ((s32 *)(packet + 0x1B0))[chan] = 1;
    }
    /* inputBufferValid by byte offset: the typed field swaps r0/r3 here */
    result = ((s32 *)(packet + 0x1B0))[chan];
    ((s32 *)(packet + 0x1B0))[chan] = 0;
    if (result != 0) {
        ((u32 *)response)[0] = ((SIState *)packet)->inputBuffer[chan][0];
        ((u32 *)response)[1] = ((SIState *)packet)->inputBuffer[chan][1];
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static void AlarmHandler(s32 alarm) {
    extern u8 Alarm[];
    u32 pad[2];
    /* SI packet for the channel whose alarm fired (alarms are 40 bytes each) */
    s32 *packet = (s32 *)(Packet_803096E0 + (((alarm - (s32)Alarm) / 40)));
    s32 result;
    /* Fire the queued transfer; mark the packet free (chan = -1) once it started. */
    if (packet[0] != -1) {
        result = __SITransfer(packet[0], packet[1], packet[2], packet[3], packet[4], packet[5]);
        if (result != 0) {
            packet[0] = -1;
        }
    }
}

/* Starts an SI transfer on `chan`, or queues it (with an alarm) if a delay is requested.
   Returns 0 if the channel is already busy, 1 otherwise. */
s32 SITransfer(s32 chan, void *output, u32 outputBytes, void *input, u32 inputBytes, void *callback, s64 delay)
{
  s32 enabled;
  SIState *si = (SIState *) Packet_803096E0;
  s32 *packet = (s32 *) (&si->packet[chan]);
  u8 *alarm;
  s64 now;
  s64 fire;
  enabled = OSDisableInterrupts();
  if ((((s32 *) (&si->packet[chan]))[0] != (-1)) || (((s32) Si_800D9E70[0]) == chan))
  {
    OSRestoreInterrupts(enabled);
    return 0;
  }
  now = __OSGetSystemTime();
  if (delay == 0)
  {
    fire = now;
  }
  else
  {
    fire = delay + si->xferTime[chan];
  }
  if (now < fire)
  {
    delay = fire - now;
    alarm = ((u8 *) si) + (chan * 0x28);
    OSSetAlarm(alarm + 0x80, delay, AlarmHandler);
  }
  else
    if (__SITransfer(chan, (s32) output, outputBytes, (s32) input, inputBytes, (s32) callback))
  {
    OSRestoreInterrupts(enabled);
    return 1;
  }
  packet[0] = chan;
  packet[1] = (s32) output;
  packet[2] = outputBytes;
  packet[3] = (s32) input;
  packet[4] = inputBytes;
  packet[5] = (s32) callback;
  *((s64 *) (&packet[6])) = fire;
  OSRestoreInterrupts(enabled);
  return 1;
}

s32 SIGetTypeAsync(s32 chan, void *callback) {
    extern void *TypeCallback[4][4];
    s32 enabled;
    s32 type;
    void **cb;

    enabled = OSDisableInterrupts();
    type = SIGetType(chan);
    if (Type_800D9E84[chan] & 0x80) {
        cb = TypeCallback[chan];
        if (cb[0] != callback) {
            if (cb[0] == 0) {
                cb[0] = callback;
            } else if (cb[1] != callback) {
                if (cb[1] == 0) {
                    cb[1] = callback;
                } else if (cb[2] != callback) {
                    if (cb[2] == 0) {
                        cb[2] = callback;
                    } else if (cb[3] != callback) {
                        if (cb[3] == 0) {
                            cb[3] = callback;
                        }
                    }
                }
            }
        }
    } else {
        ((void (*)(s32, s32))callback)(chan, type);
    }
    OSRestoreInterrupts(enabled);
    return type;
}

/* Dolphin SDK SI: decodes a raw SI device ID word into an SI_* device type
   (SI_ERROR_* bits 0x08/0x40/0x80 when the low byte reports an error). */
u32 SIDecodeType(type)
u32 type;
{
    u32 error = type & 0xFF;
    type &= ~0xFF;
    if (error & 8) {
        return 8;
    }
    if (error & 0x47) {
        return 0x40;
    }
    if (error != 0) {
        return 0x80;
    }
    if ((type & 0x18000000) == 0) {
        switch (type & 0xFFFF0000) {
        case 0x00010000:
        case 0x00020000:
        case 0x00040000:
        case 0x02000000:
        case 0x05000000:
            return type & 0xFFFF0000;
        }
        return 0x40;
    }
    if ((type & 0x18000000) != 0x08000000) {
        return 0x40;
    }
    switch (type & 0xFFFF0000) {
    case 0x08000000:
    case 0x09000000:
        return type & 0xFFFF0000;
    }
    if ((type & 0xFFE00000) == 0x08200000) {
        return 0x08200000;
    }
    if ((type & 0x80000000) && !(type & 0x04000000)) {
        if ((type & 0x8B100000) == 0x8B100000) {
            return 0x8B100000;
        }
        if (!(type & 0x02000000)) {
            return 0x88000000;
        }
    }
    if ((type & 0x09000000) == 0x09000000) {
        return 0x09000000;
    }
    return 0x40;
}

/* Probes the serial interface: reads the device type, then decodes it. */
void SIProbe(void) {
    SIGetType();
    SIDecodeType();
}
