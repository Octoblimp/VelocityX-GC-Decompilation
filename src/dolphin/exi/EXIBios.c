/* Dolphin SDK EXI library: external interface bus transfers, device attach/detach and locking. */

#include "common.h"

typedef struct EXIItem {
    u32 dev;
    u32 callback;   /* EXICallback, called when the channel is unlocked */
} EXIItem;
typedef struct EXIControl {
    void *exiCallback;
    void (*tcCallback)(s32, void *);
    void *extCallback;
    volatile u32 state;
    s32 immLen;
    u8 *immBuf;
    u32 dev;
    u32 id;
    s32 idTime;
    s32 items;
    EXIItem queue[3];
} EXIControl;
#define OS_BUS_CLOCK (*(u32 *)0x800000F8)
extern u8 Ecb_80309980[];
volatile u32 EXIRegs[16] : 0xCC006800;
s32 OSExiProbeTable[4] : 0x800030C0;
static void TCIntrruptHandler(s16 interrupt, void *context);
void OSClearContext(void *);
void OSSetCurrentContext(void *);
void __OSMaskInterrupts();
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(s32);
s32 EXIClearInterrupts(s32 chan, s32 exi, s32 tc, s32 ext);
volatile u32 __EXIRegs[16] : 0xCC006800;
extern s32 EXIDeselect();
extern s32 EXIUnlock(s32);
extern s32 EXIProbe(s32);
void OSRestoreInterrupts(s32);
typedef s64 OSTime;
OSTime OSGetTime(void);
BOOL OSDisableInterrupts(void);
s32 EXIDetach(s32);
typedef struct OSContext {
    u8 dummy[0x2c0];
} OSContext;
s32 EXILock(s32 chan, u32 dev, u32 unlockedCallback);
s32 EXIImmEx(s32, void *, s32, s32);
s32 EXIProbeEx(s32 chan);
s32 EXIGetState(s32 chan);
s32 EXIAttach(s32 chan, void *cb);
s32 EXIGetID(s32 chan, u32 dev, u32 *id);
void *memmove(void *, const void *, u32);

#pragma dont_inline on
#pragma optimization_level 2

/* Masks or unmasks EXI interrupts for a channel based on its callback and lock state. */
static void SetExiInterruptMask(s32 chan, void *exiPtr) {
    EXIControl *exi = (EXIControl *)exiPtr;
    EXIControl *exi2 = &((EXIControl *)Ecb_80309980)[2];

    switch (chan) {
    case 0:
        if ((exi->exiCallback == 0 && exi2->exiCallback == 0) || (exi->state & 0x10)) {
            __OSMaskInterrupts(0x410000);
            return;
        }
        __OSUnmaskInterrupts(0x410000);
        return;
    case 1:
        if (exi->exiCallback == 0 || (exi->state & 0x10)) {
            __OSMaskInterrupts(0x80000);
            return;
        }
        __OSUnmaskInterrupts(0x80000);
        return;
    case 2:
        if ((u32)__OSGetInterruptHandler(0x19) == 0 || (exi->state & 0x10)) {
            __OSMaskInterrupts(0x40);
            return;
        }
        __OSUnmaskInterrupts(0x40);
        return;
    }
}

#pragma push
#pragma optimization_level 4
#pragma opt_propagation off
/* Starts an immediate (non-DMA) EXI transfer of up to 4 bytes on a channel; returns 1 if started, 0 if the channel is busy or not attached. */
s32 EXIImm(s32 chan, void *buf, s32 len, u32 type, void *callback)
{
    extern void EXIClearInterrupts(s32, s32, s32, s32);
    extern void __OSUnmaskInterrupts(u32);
    EXIControl *exi = (EXIControl *)(Ecb_80309980 + (chan << 6));
    s32 enabled;
    u32 data;
    s32 i;

    enabled = OSDisableInterrupts();
    /* state flags at +0xC: bit0/1 = busy, bit2 = attached */
    if ((exi->state & 3) || !(exi->state & 4)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }

    *(void **)&exi->tcCallback = callback;
    if (exi->tcCallback) {
        EXIClearInterrupts(chan, 0, 1, 0);
        __OSUnmaskInterrupts(0x200000U >> (3 * chan));
    }

    exi->state |= 2;

    /* writes: pack the bytes big-endian into the data register */
    if (type != 0) {
        data = 0;
        for (i = 0; i < len; i++) {
            data |= ((u8 *)buf)[i] << ((3 - i) * 8);
        }
        __EXIRegs[chan * 5 + 4] = data;
    }

    exi->immBuf = buf;
    exi->immLen = (type != 1) ? len : 0;

    __EXIRegs[chan * 5 + 3] = 1 | (type << 2) | ((len - 1) << 4);

    OSRestoreInterrupts(enabled);
    return 1;
}
#pragma pop

/* Transfers `len` bytes over the EXI channel in chunks of up to 4 bytes, waiting
   for each chunk to finish. Returns 1 on success, 0 on failure. */
s32 EXIImmEx(s32 chan, void *buf, s32 len, s32 mode) {
    s32 chunkLen;
    while (len) {
        chunkLen = (len < 4) ? len : 4;
        if (!EXIImm(chan, buf, chunkLen, mode, 0)) {
            return 0;
        }
        if (!EXISync(chan)) {
            return 0;
        }
        buf = (u8 *)buf + chunkLen;
        len -= chunkLen;
    }
    return 1;
}

#pragma push
#pragma optimization_level 4
/* Starts a DMA transfer of `len` bytes between main memory at `addr` and the device on channel `chan`; `type` selects read or write. `cb` is the transfer-complete callback. Returns 0 if the channel is busy or not selected, 1 when the transfer started. */
s32 EXIDma(s32 chan, u32 addr, s32 len, s32 type, void *cb) {
    EXIControl *ecb = (EXIControl *)(Ecb_80309980 + (chan << 6));
    int enabled = OSDisableInterrupts();
    if ((ecb->state & 3) || !(ecb->state & 4)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    *(void **)&ecb->tcCallback = cb;
    if (*(u32 *)&ecb->tcCallback != 0) {
        EXIClearInterrupts(chan, 0, 1, 0);
        __OSUnmaskInterrupts(0x200000U >> (chan * 3));
    }
    ecb->state |= 1;
    __EXIRegs[chan * 5 + 1] = addr & 0x03FFFFE0;
    __EXIRegs[chan * 5 + 2] = len;
    __EXIRegs[chan * 5 + 3] = (type << 2) | 3;
    OSRestoreInterrupts(enabled);
    return 1;
}
#pragma pop
s32 EXIClearInterrupts(s32 chan, s32 exi, s32 tc, s32 ext) {
    u32 *reg;
    u32 val;
    u32 tmp;
    reg = (u32 *)((u8 *)0xCC006800 + chan * 0x14);
    val = *reg;
    tmp = val & 0x7F5;
    if (exi) {
        tmp |= 2;
    }
    if (tc) {
        tmp |= 8;
    }
    if (ext) {
        tmp |= 0x800;
    }
    *reg = tmp;
    return val;
}

/* Installs the EXI interrupt callback for a channel (returns the previous one) and updates the interrupt mask. */
s32 EXISetExiCallback(s32 chan, s32 callback) {
    EXIControl *ecb = (EXIControl *)(Ecb_80309980 + (chan << 6));
    s32 old;
    s32 enabled;
    enabled = OSDisableInterrupts();
    old = (s32)ecb->exiCallback;
    ecb->exiCallback = (void *)callback;
    if (chan != 2) {
        SetExiInterruptMask(chan, (s32 *)ecb);
    } else {
        SetExiInterruptMask(0, (s32 *)Ecb_80309980);
    }
    OSRestoreInterrupts(enabled);
    return old;
}

s32 __EXIProbeStartTime[2] : 0x800030C0;

#pragma push
#pragma optimization_level 3
/* Checks whether a device is present in the EXI channel's slot: debounces the
 * insertion (waits ~300ms after the external-insert bit) and returns 1 if present, 0 if not. */
static s32 __EXIProbe(s32 chan)
{
    EXIControl *exi;
    BOOL enabled;
    s32 present;
    u32 cpr;
    s32 now;

    exi = (EXIControl *)(Ecb_80309980 + (chan << 6));
    if (chan == 2) {
        return 1;
    }
    present = 1;
    enabled = OSDisableInterrupts();
    cpr = __EXIRegs[chan * 5];
    if (!(exi->state & 8)) {
        if (cpr & 0x800) {
            u32 v = __EXIRegs[chan * 5];
            v &= 0x7F5;
            __EXIRegs[chan * 5] = v | 0x800;
            exi->idTime = 0;
            __EXIProbeStartTime[chan] = 0;
        }
        if (cpr & 0x1000) {
            s64 ms = OSGetTime() / (s64)(OS_BUS_CLOCK / 4 / 1000);
            now = (s32)(ms / 100) + 1;
            if (__EXIProbeStartTime[chan] == 0) {
                __EXIProbeStartTime[chan] = now;
            }
            if (now - __EXIProbeStartTime[chan] < 3) {
                present = 0;
            }
        } else {
            exi->idTime = 0;
            __EXIProbeStartTime[chan] = 0;
            present = 0;
        }
    } else if (!(cpr & 0x1000) || (cpr & 0x800)) {
        exi->idTime = 0;
        __EXIProbeStartTime[chan] = 0;
        present = 0;
    }
    OSRestoreInterrupts(enabled);
    return present;
}
#pragma pop
/* Returns nonzero if a device is present on the EXI channel; if the probe succeeded but no ID time was recorded yet, confirms by reading the device ID. */
s32 EXIProbe(s32 chan) {
    EXIControl *ecb = (EXIControl *)(Ecb_80309980 + (chan << 6));
    s32 present = __EXIProbe(chan);
    if (present != 0 && ecb->idTime == 0) {
        u32 id;
        if (EXIGetID(chan, 0, &id) != 0) {
            present = 1;
        } else {
            present = 0;
        }
    }
    return present;
}

/* Returns 1 if a device is present on the channel, 0 if an insert is still being
 * debounced (OSExiProbeTable set), and -1 if nothing is present. */
s32 EXIProbeEx(s32 chan)
{
    EXIControl *ecb = (EXIControl *)(Ecb_80309980 + (chan << 6));
    s32 ret;
    u32 id;

    ret = __EXIProbe(chan);
    if ((ret != 0) && (ecb->idTime == 0)) {
        if (EXIGetID(chan, 0, &id) != 0) {
            ret = 1;
        } else {
            ret = 0;
        }
    }
    if (ret) {
        return 1;
    }
    if (OSExiProbeTable[chan] != 0) {
        return 0;
    }
    return -1;
}

/* Attaches an external device callback to an EXI channel after probing and reading its ID. */
s32 EXIAttach(s32 chan, void *extCallback) {
    s32 attached;
    int enabledInner;
    EXIControl *ecb = &((EXIControl *)Ecb_80309980)[chan];
    int enabled;
    u32 pad[2];
    u32 id;
    u32 pad2[3];

    if (__EXIProbe(chan) != 0 && ecb->idTime == 0) {
        EXIGetID(chan, 0, &id);
    }
    enabled = OSDisableInterrupts();
    if (ecb->idTime == 0) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    enabledInner = OSDisableInterrupts();
    if ((ecb->state & 0x08) || __EXIProbe(chan) == 0) {
        OSRestoreInterrupts(enabledInner);
        attached = 0;
    } else {
        EXIClearInterrupts(chan, 1, 0, 0);
        ecb->extCallback = extCallback;
        __OSUnmaskInterrupts(0x100000U >> (chan * 3));
        ecb->state |= 0x08;
        OSRestoreInterrupts(enabledInner);
        attached = 1;
    }
    OSRestoreInterrupts(enabled);
    return attached;
}

/* Detaches the EXI channel: returns 1 if it was not attached, 0 if it is busy
 * with no device id yet, and otherwise clears the attach flag, masks the
 * channel's EXI interrupt and returns 1. */
s32 EXIDetach(s32 chan) {
    EXIChannel *ecb = &((EXIChannel *)Ecb_80309980)[chan];
    int enabled;

    enabled = OSDisableInterrupts();
    if (!(ecb->state & 8)) {
        OSRestoreInterrupts(enabled);
        return 1;
    }
    if ((ecb->state & 0x10) && ecb->dev == 0) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    ecb->state &= ~8;
    __OSMaskInterrupts(0x500000U >> (chan * 3));
    OSRestoreInterrupts(enabled);
    return 1;
}

/* Selects an EXI device, programs its channel, and masks its interrupt. */
s32 EXISelect(s32 channel, u32 device, u32 frequency)
{
  volatile u32 *control = (volatile u32 *) (Ecb_80309980 + (channel << 6));
  s32 interruptsEnabled;
  u32 registerValue;
  u32 registerAddress;

  interruptsEnabled = OSDisableInterrupts();
  control = &control[6];
  if ((control[-3] & 4) || ((channel != 2) && (((((device == 0) && (!(control[-3] & 8))) && (__EXIProbe(channel) == 0)) || (!(control[-3] & 0x10))) || ((*control) != device))))
  {
    OSRestoreInterrupts(interruptsEnabled);
    return 0;
  }
  control[-3] |= 4;
  registerAddress = 0xCC006800;
  registerAddress += channel * 0x14;
  registerValue = *((u32 *) registerAddress);
  registerValue &= 0x405;
  registerValue |= ((1 << device) << 7) | (frequency << 4);
  *((u32 *) registerAddress) = registerValue;
  if (control[-3] & 8)
  {
    switch (channel)
    {
      case 0:
        __OSMaskInterrupts(0x100000);
        break;

      case 1:
        __OSMaskInterrupts(0x20000);
        break;

    }

  }
  OSRestoreInterrupts(interruptsEnabled);
  return 1;
}

/* Deselects the currently selected EXI device on the channel, clears its chip-select
   bits in the EXI parameter register, re-enables external-insert interrupts if attached,
   and re-probes if CS0B was asserted on channel 0 or 1. */
s32 EXIDeselect(s32 chan) {
    volatile EXIControl *exi = (volatile EXIControl *)(Ecb_80309980 + (chan << 6));
    u32 cpr;
    s32 enabled;

    enabled = OSDisableInterrupts();
    if (!(exi->state & 4)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->state &= ~4;
    cpr = EXIRegs[chan * 5];
    EXIRegs[chan * 5] = cpr & 0x405;
    if (exi->state & 8) {
        switch (chan) {
        case 0:
            __OSUnmaskInterrupts(0x100000);
            break;
        case 1:
            __OSUnmaskInterrupts(0x20000);
            break;
        }
    }
    OSRestoreInterrupts(enabled);
    if (chan != 2 && (cpr & 0x80)) {
        if (__EXIProbe(chan) != 0) {
            return 1;
        }
        return 0;
    }
    return 1;
}

/* EXI interrupt handler: acknowledges the channel's interrupt in its control
   register, then runs the channel's EXI callback in a temporary context. */
static void EXIIntrruptHandler(s16 interrupt, OSContext *context)
{
  s32 pad[4];
  OSContext exceptionContext;
  s32 pad2[2];
  s16 interruptCopy;
  s32 chan;
  u32 cpr;
  u32 *regs;
  u8 *ecb;
  void (*exiCallback)(s32, OSContext *);

  chan = ((interruptCopy = interrupt) - 9) / 3;
  regs = (u32 *) 0xCC006800;
  regs = regs + (chan * 5);
  cpr = *regs;
  cpr &= 0x7F5;
  cpr |= 2;
  *regs = cpr;
  ecb = Ecb_80309980 + (chan << 6);
  exiCallback = *((void (**)(s32, OSContext *)) ecb);
  if (exiCallback != NULL)
  {
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(&exceptionContext);
    exiCallback(chan, context);
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(context);
    regs++;
    regs--;
    chan = (interrupt - 9) / 3;
  }
}

static inline void EXI_CompleteTransfer(s32 chan) {
    EXIControl *exi = &((EXIControl *)Ecb_80309980)[chan];
    u8 *buf;
    u32 data;
    int i;
    int len;

    if (exi->state & 3) {
        if ((exi->state & 2) && (len = exi->immLen)) {
            buf = exi->immBuf;
            data = EXIRegs[chan * 5 + 4];
            for (i = 0; i < len; i++) {
                *buf++ = (u8)((data >> ((3 - i) * 8)) & 0xFF);
            }
        }
        exi->state &= ~3;
    }
}

#pragma optimization_level 4
#pragma push
#pragma dont_inline off
/* EXI transfer-complete interrupt: masks the interrupt, acknowledges TC,
   then runs the channel's pending callback in a temporary OS context. */
static void TCIntrruptHandler(s16 interrupt, void *context) {
    s32 pad2[2];
    OSContext exceptionContext;
    s32 pad[2];
    s32 chan;
    EXIControl *exi;
    void (*callback)(s32, void *);

    chan = (interrupt - 10) / 3;
    exi = &((EXIControl *)Ecb_80309980)[chan];
    __OSMaskInterrupts(0x80000000U >> interrupt);
    EXIRegs[chan * 5] = (EXIRegs[chan * 5] & 0x7F5) | 8;
    callback = exi->tcCallback;
    if (callback != NULL) {
        exi->tcCallback = 0;
        EXI_CompleteTransfer(chan);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        callback(chan, context);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
    }
}
#pragma pop
#pragma optimization_level 2

/* EXI external (EXT) interrupt handler for the channel behind interrupt chan: masks the interrupt, runs the channel's extCallback once with its context saved, then clears the EXT state bit. */
static void EXTIntrruptHandler(s16 chan, OSContext *context) {
    s32 pad;
    OSContext tempContext;
    s32 idx;
    EXIControl *ecb;
    void (*handler)(s32, OSContext *);
    OSContext *savedContext;

    savedContext = context;
    idx = (chan - 0xB) / 3;
    __OSMaskInterrupts(0x500000U >> (idx * 3));
    ecb = (EXIControl *)(Ecb_80309980 + (idx << 6));
    handler = (void (*)(s32, OSContext *))ecb->extCallback;
    ecb->state &= ~8;
    if (handler != NULL) {
        OSClearContext(&tempContext);
        OSSetCurrentContext(&tempContext);
        ecb->extCallback = NULL;
        handler(idx, savedContext);
        OSClearContext(&tempContext);
        OSSetCurrentContext(savedContext);
    }
}

/* Initializes EXI hardware registers, interrupt handlers, and devkit probe state. */
void EXIInit(void) {
    __OSMaskInterrupts(0x7F8000);
    EXIRegs[0] = 0;
    EXIRegs[5] = 0;
    EXIRegs[10] = 0;
    EXIRegs[0] = 0x2000;
    __OSSetInterruptHandler(9, EXIIntrruptHandler);
    __OSSetInterruptHandler(10, TCIntrruptHandler);
    __OSSetInterruptHandler(11, EXTIntrruptHandler);
    __OSSetInterruptHandler(12, EXIIntrruptHandler);
    __OSSetInterruptHandler(13, TCIntrruptHandler);
    __OSSetInterruptHandler(14, EXTIntrruptHandler);
    __OSSetInterruptHandler(15, EXIIntrruptHandler);
    __OSSetInterruptHandler(16, TCIntrruptHandler);
    if (OSGetConsoleType() & 0x10000000) {
        __EXIProbeStartTime[1] = 0;
        __EXIProbeStartTime[0] = 0;
        ((EXIControl *)Ecb_80309980)[1].idTime = 0;
        ((EXIControl *)Ecb_80309980)[0].idTime = 0;
        __EXIProbe(0);
        __EXIProbe(1);
    }
}

#pragma push
#pragma optimization_level 4
/* Takes channel `chan` for device `dev`. If the channel is free it is locked and its interrupt mask is updated; if it is busy, `cb` is queued to be called when it frees up. Returns 1 when the lock was taken now, 0 otherwise. */
s32 EXILock(s32 chan, u32 dev, u32 cb) {
    EXIControl *ecb = (EXIControl *)(Ecb_80309980 + (chan << 6));
    s32 enabled;
    s32 i;

    enabled = OSDisableInterrupts();
    if (ecb->state & 0x10) {
        if (cb != 0) {
            for (i = 0; i < ecb->items; i++) {
                if (ecb->queue[i].dev == dev) {
                    OSRestoreInterrupts(enabled);
                    return 0;
                }
            }
            ecb->queue[ecb->items].callback = cb;
            ecb->queue[ecb->items].dev = dev;
            ecb->items++;
        }
        OSRestoreInterrupts(enabled);
        return 0;
    }
    ecb->state |= 0x10;
    ecb->dev = dev;
    SetExiInterruptMask(chan, ecb);
    OSRestoreInterrupts(enabled);
    return 1;
}
#pragma pop
s32 EXIUnlock(s32 chan) {
    u8 *ecb = Ecb_80309980 + (chan << 6);
    int enabled;
    EXIChannel *channel = (EXIChannel *)ecb;
    /* Release an EXI channel lock and run the next queued callback, if present. */
    enabled = OSDisableInterrupts();
    if (!(channel->state & 0x10)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    channel->state &= ~0x10;
    SetExiInterruptMask(chan, ecb);
    if (channel->queuedCallbacks > 0) {
        void (*callback)(s32, void *) = *(void (**)(s32, void *))(ecb + 0x2C);
        if (--channel->queuedCallbacks > 0) {
            memmove(ecb + 0x28, ecb + 0x30, channel->queuedCallbacks * 8);
        }
        callback(chan, NULL);
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

/* Returns the EXI state flags of the given channel's control block. */
s32 EXIGetState(s32 chan) {
    extern u8 Ecb_80309980[];
    return ((EXIControl *)(Ecb_80309980 + (chan << 6)))->state;
}

/* EXI unlock callback: re-queries the device ID on the channel that was just unlocked. */
static void UnlockedHandler(s32 chan, s32 dev) {
    u32 id;
    EXIGetID(chan, 0, &id);
}

s32 EXIGetID(s32 chan, u32 dev, u32 *id)
{
  EXIControl *exi = (EXIControl *)(Ecb_80309980 + (chan << 6));
  s32 err;
  u32 cmd;
  u32 pad[2];
  s32 startTime;
  s32 enabled;
  s32 enabled2;
  s32 rc;
  if ((chan < 2) && (dev == 0))
  {
    if (!__EXIProbe(chan))
    {
      return 0;
    }
    if (((EXIControl *)(Ecb_80309980 + (chan << 6)))->idTime == __EXIProbeStartTime[chan])
    {
      *id = ((EXIControl *)(Ecb_80309980 + (chan << 6)))->id;
      return exi->idTime;
    }
    startTime = OSDisableInterrupts();
    if ((exi->state & 8) || (__EXIProbe(chan) == 0))
    {
      OSRestoreInterrupts(startTime);
      rc = 0;
    }
    else
    {
      EXIClearInterrupts(chan, 1, 0, 0);
      exi->extCallback = 0;
      __OSUnmaskInterrupts(0x100000U >> (chan * 3));
      exi->state |= 8;
      OSRestoreInterrupts(startTime);
      rc = 1;
    }
    if (!rc)
    {
      return 0;
    }
    startTime = __EXIProbeStartTime[chan];
  }
  err = !EXILock(chan, dev, ((chan < 2) && (dev == 0)) ? ((u32) UnlockedHandler) : (0));
  if (!err)
  {
    err = !EXISelect(chan, dev, 0);
    if (!err)
    {
      cmd = 0;
      err |= !EXIImm(chan, &cmd, 2, 1, 0);
      err |= !EXISync(chan);
      err |= !EXIImm(chan, id, 4, 0, 0);
      err |= !EXISync(chan);
      err |= !EXIDeselect(chan);
    }
    enabled2 = OSDisableInterrupts();
    if (!(exi->state & 0x10))
    {
      OSRestoreInterrupts(enabled2);
    }
    else
    {
      exi->state &= ~0x10;
      SetExiInterruptMask(chan, exi);
      if (exi->items > 0)
      {
        void (*callback)(s32, void *) = (void (*)(s32, void *))exi->queue[0].callback;
        if (--exi->items > 0)
        {
          memmove(&exi->queue[0], &exi->queue[1], exi->items * sizeof(EXIItem));
        }
        callback(chan, NULL);
      }
      OSRestoreInterrupts(enabled2);
    }
  }
  if ((chan < 2) && (dev == 0))
  {
    enabled2 = OSDisableInterrupts();
    if (!(exi->state & 8))
    {
      OSRestoreInterrupts(enabled2);
    }
    else
      if ((exi->state & 0x10) && (exi->dev == 0))
    {
      OSRestoreInterrupts(enabled2);
    }
    else
    {
      exi->state &= ~8;
      __OSMaskInterrupts(0x500000U >> (chan * 3));
      OSRestoreInterrupts(enabled2);
    }
    enabled = OSDisableInterrupts();
    err |= startTime != __EXIProbeStartTime[chan];
    if (!err)
    {
      exi->id = *id;
      ((EXIControl *)(Ecb_80309980 + (chan << 6)))->idTime = startTime;
    }
    OSRestoreInterrupts(enabled);
    if (err)
    {
      return 0;
    }
    return ((EXIControl *)(Ecb_80309980 + (chan << 6)))->idTime;
  }
  if (err)
  {
    return 0;
  }
  return 1;
}
