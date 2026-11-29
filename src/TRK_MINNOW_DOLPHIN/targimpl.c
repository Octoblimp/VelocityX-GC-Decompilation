/* MetroTRK: the PowerPC target: registers, memory access, stepping and exceptions. */

#include <dolphin/trk.h>

#define TRK_MSR_FP 0x2000
#define TRK_MSR_SE 0x400 /* single-step trace */
#define TRK_MSR_DR 0x10  /* data address translation */

#define TRK_EXCEPTION_PROGRAM 0x700
#define TRK_EXCEPTION_TRACE 0xD00
#define TRK_SUPPORT_TRAP 0x0FE00000 /* "twui r0,0", which raises a support request */

/* DSFileSupport requests a program raises through the support trap. */
#define TRK_SUPPORT_WRITE 0xD0
#define TRK_SUPPORT_READ 0xD1
#define TRK_SUPPORT_OPEN 0xD2
#define TRK_SUPPORT_CLOSE 0xD3
#define TRK_SUPPORT_POSITION 0xD4

#define TRK_NOTIFY_STOPPED 0x90

/* Layout of the saved registers in gTRKCPUState, as far as this file uses them. */
typedef struct TRKCPUState {
    u32 gpr[32];          /* 0x000: GPR3-GPR6 carry a support request's code and arguments */
    s32 pc;               /* 0x080: SRR0 */
    u8 pad_84[0x1A8 - 0x84];
    u32 extended1[0x14];  /* 0x1A8: special registers; MSR is at 0x1F8 */
    u32 msr;              /* 0x1F8 */
    u8 pad_1FC[0x2F8 - 0x1FC];
    u32 exceptionVector;  /* 0x2F8 */
} TRKCPUState;

#define TRK_CPU_STATE ((TRKCPUState *)gTRKCPUState)

/* The exception status block the debugger keeps for the stopped program. */
typedef struct TRKExceptionStatus {
    s32 pc;            /* 0x0: address of the instruction that raised the exception */
    u8 pad_04[4];
    u16 vector;        /* 0x8: exception vector number */
    u8 pad_0A[3];
    u8 memoryFault;    /* 0xD: set when a memory access inside the debugger faults */
    u8 pad_0E[2];
} TRKExceptionStatus;

#define TRK_EXCEPTION_STATUS ((TRKExceptionStatus *)gTRKExceptionStatus_800DA0A4)

/* Single-step / step-out-of-range state. */
typedef struct TRKStepStatus {
    s32 active;     /* 0x00 */
    u8 type;        /* 0x04: 0 = count, 1 = out of range, 0x10 = count over calls */
    u8 pad_05[3];
    u32 count;      /* 0x08 */
    s32 rangeStart; /* 0x0C */
    s32 rangeEnd;   /* 0x10 */
} TRKStepStatus;

/* One entry of gTRKMemMap: an address range and whether it may be read and written. */
typedef struct TRKMemRange {
    u32 start;
    u32 end;
    s32 readable;
    s32 writable;
} TRKMemRange;

extern u8 gTRKExceptionStatus_800DA0A4[16];
extern TRKStepStatus gTRKStepStatus;
extern u8 gTRKRestoreFlags[9];
extern const u32 gTRKMemMap[4];

s32 TRKPPCAccessFPRegister(void *value, u32 reg, s32 read);

#pragma use_lmw_stmw on
#pragma optimization_level 2

/* Returns the MSR; this build always reports 0. */
s32 __TRK_get_MSR(void *unused) {
    return 0;
}

/* Writes the MSR. */
void __TRK_set_MSR(u32 msr) {
    __mtmsr(msr);
}

#pragma dont_inline on

/* Copies n bytes, reading under fromMSR's address translation and writing under toMSR's. */
static void TRK_ppc_memcpy(void *dst, const void *src, s32 n, u32 fromMSR, u32 toMSR) {
    u32 msr;
    s32 i;

    msr = __mfmsr();
    for (i = 0; i != n; i++) {
        __mtmsr(toMSR);
        ((u8 *)dst)[i] = ((const u8 *)src)[i];
        __mtmsr(fromMSR);
    }
    __mtmsr(msr);
}

/* Records the vector of an exception raised while the debugger itself was running. */
void TRKExceptionHandler(u16 vector) {
    TRK_EXCEPTION_STATUS->vector = vector;
}

/* Posts the event for the interrupt just taken. */
void TRKInterruptHandlerEnableInterrupts(void) {
    TRKPostInterruptEvent();
}

/* Records where the serial driver flags pending input. */
void TRKTargetSetInputPendingPtr(void *ptr) {
    gTRKState.inputPendingPtr = ptr;
}

/* Marks the target as stopped. */
s32 TRKTargetStop(void) {
    gTRKState.isStopped = 1;
    return 0;
}

/* Sets whether the target is stopped. */
void TRKTargetSetStopped(s32 isStopped) {
    gTRKState.isStopped = isStopped;
}

/* Returns whether the target is stopped. */
s32 TRKTargetStopped(void) {
    return gTRKState.isStopped;
}

/* Flushes the caches over [start, end); TRK_ERR_INVALID_MEMORY if the range is empty. */
s32 TRKTargetFlushCache(s32 options, u32 start, u32 end) {
    if (start < end) {
        TRK_flush_cache(start, end - start);
        return 0;
    }
    return TRK_ERR_INVALID_MEMORY;
}

/* Handles a file-support request the program raised (code in r3, arguments in r4-r6): passes it
   to the host, stores the I/O result in r3 and steps past the trap. Any other code is posted as
   an exception event. */
s32 TRKTargetSupportRequest(void) {
    u8 event[16];
    s32 filePos;
    u8 ioResult;
    s32 err;
    u32 request = (u8)TRK_CPU_STATE->gpr[3];

    if (request != TRK_SUPPORT_READ && request != TRK_SUPPORT_WRITE && request != TRK_SUPPORT_OPEN &&
        request != TRK_SUPPORT_CLOSE && request != TRK_SUPPORT_POSITION) {
        TRKConstructEvent(event, TRK_EVENT_EXCEPTION);
        TRKPostEvent(event);
        return 0;
    }
    if (request == TRK_SUPPORT_OPEN) {
        err = HandleOpenFileSupportRequest((const char *)TRK_CPU_STATE->gpr[4], TRK_CPU_STATE->gpr[5],
                                           (s32 *)TRK_CPU_STATE->gpr[6], &ioResult);
        if (ioResult == 0 && err != 0) ioResult = 1;
        TRK_CPU_STATE->gpr[3] = ioResult;
    } else if (request == TRK_SUPPORT_CLOSE) {
        err = HandleCloseFileSupportRequest(TRK_CPU_STATE->gpr[4], &ioResult);
        if (ioResult == 0 && err != 0) ioResult = 1;
        TRK_CPU_STATE->gpr[3] = ioResult;
    } else if (request == TRK_SUPPORT_POSITION) {
        filePos = *(s32 *)TRK_CPU_STATE->gpr[5];
        err = HandlePositionFileSupportRequest(TRK_CPU_STATE->gpr[4], &filePos, TRK_CPU_STATE->gpr[6], &ioResult);
        if (ioResult == 0 && err != 0) ioResult = 1;
        TRK_CPU_STATE->gpr[3] = ioResult;
        *(s32 *)TRK_CPU_STATE->gpr[5] = filePos;
    } else {
        u32 *sizePtr = (u32 *)TRK_CPU_STATE->gpr[5];
        err = TRKSuppAccessFile((u8)TRK_CPU_STATE->gpr[4], (u8 *)TRK_CPU_STATE->gpr[6], sizePtr, &ioResult, 1,
                                !(TRK_SUPPORT_READ - request));
        if (ioResult == 0 && err != 0) ioResult = 1;
        TRK_CPU_STATE->gpr[3] = ioResult;
        if (request == TRK_SUPPORT_READ) {
            TRK_flush_cache(TRK_CPU_STATE->gpr[6], *sizePtr);
        }
    }
    TRK_CPU_STATE->pc += 4;
    return err;
}

/* Returns the program counter of the stopped program. */
s32 TRKTargetGetPC(void) {
    return TRK_CPU_STATE->pc;
}

/* Starts stepping until the pc leaves [start, end]. Stepping over calls is not supported. */
s32 TRKTargetStepOutOfRange(s32 start, s32 end, s32 stepOver) {
    u32 msr;
    if (stepOver != 0) {
        return TRK_ERR_UNSUPPORTED;
    }
    gTRKStepStatus.type = 1;
    gTRKStepStatus.rangeStart = start;
    gTRKStepStatus.rangeEnd = end;
    gTRKStepStatus.active = 1;
    msr = TRK_CPU_STATE->msr;
    TRK_CPU_STATE->msr = msr | TRK_MSR_SE;
    if ((u32)gTRKStepStatus.type == 0 || (u32)gTRKStepStatus.type == 0x10) {
        gTRKStepStatus.count--;
    }
    gTRKState.isStopped = 0;
    return 0;
}

/* Starts stepping count instructions. Stepping over calls is not supported. */
s32 TRKTargetSingleStep(s32 count, s32 stepOver) {
    if (stepOver != 0)
        return TRK_ERR_UNSUPPORTED;

    gTRKStepStatus.type = stepOver;
    TRK_CPU_STATE->msr = TRK_CPU_STATE->msr | TRK_MSR_SE;
    gTRKStepStatus.count = count;
    gTRKStepStatus.active = 1;
    if (stepOver == 0 || stepOver == 0x10)
        gTRKStepStatus.count--;
    gTRKState.isStopped = 0;
    return 0;
}

/* Appends the exception's pc, the instruction word there and the vector to buf. */
void TRKTargetAddExceptionInfo(TRKBuffer *buf) {
    s32 insn;
    u32 len;
    s32 ret;

    ret = TRKAppendBuffer1_ui32(buf, TRK_EXCEPTION_STATUS->pc);
    if (ret == 0) {
        len = 4;
        ret = TRKTargetAccessMemory(&insn, TRK_EXCEPTION_STATUS->pc, &len, 0, 1);
        if (ret == 0 && len != 4)
            ret = TRK_ERR_INVALID_MEMORY;
    }
    if (ret == 0)
        ret = TRKAppendBuffer1_ui32(buf, insn);
    if (ret == 0)
        TRKAppendBuffer1_ui16(buf, TRK_EXCEPTION_STATUS->vector);
}

/* Appends the stop pc, the instruction word there, the exception vector and the register
   contents to buf. */
void TRKTargetAddStopInfo(TRKBuffer *buf) {
    s32 err;
    s32 insn;
    u32 len;
    s32 j;
    u8 *q;
    u8 *p;
    s32 i;

    err = TRKAppendBuffer1_ui32(buf, TRK_CPU_STATE->pc);
    if (err == 0) {
        len = 4;
        err = TRKTargetAccessMemory(&insn, TRK_CPU_STATE->pc, &len, 0, 1);
        if (err == 0 && len != 4) {
            err = TRK_ERR_INVALID_MEMORY;
        }
    }
    if (err == 0) {
        err = TRKAppendBuffer1_ui32(buf, insn);
    }
    if (err == 0) {
        err = TRKAppendBuffer1_ui16(buf, (u16)TRK_CPU_STATE->exceptionVector);
    }
    if (err == 0) {
        p = gTRKCPUState;
        i = 0;
        q = p;
        do {
            TRKAppendBuffer1_ui32(buf, (u16)*(u32 *)q);
            i++;
            q += 4;
        } while (i < 0x20);
        j = 0;
        do {
            TRKAppendBuffer1_ui64(buf, (u16)*(u32 *)(p + 0x9C));
            j++;
            p += 8;
        } while (j < 0x20);
    }
}

/* Handles a breakpoint or exception event: decides whether a step in progress is finished,
   re-arms single-stepping if not, and tells the host once the target has stopped. */
s32 TRKTargetInterrupt(TRKEvent *event)
{
    s32 result = 0;
    s32 shouldStop;
    u32 pc;

    switch (event->type) {
    case TRK_EVENT_BREAKPOINT:
    case TRK_EVENT_EXCEPTION:
        if (gTRKStepStatus.active != 0) {
            union { u32 w; struct { u32 a : 21; u32 se : 1; u32 b : 10; } f; } *msr = (void *)&TRK_CPU_STATE->msr;
            u32 stepType;
            shouldStop = 1;
            msr->w = msr->w & ~TRK_MSR_SE;
            if (gTRKStepStatus.active != 0 && (u16)TRK_CPU_STATE->exceptionVector == TRK_EXCEPTION_TRACE) {
                switch (gTRKStepStatus.type) {
                case 0:
                    if (gTRKStepStatus.count != 0)
                        shouldStop = 0;
                    break;
                case 1:
                    pc = TRK_CPU_STATE->pc;
                    if (pc >= gTRKStepStatus.rangeStart && pc <= gTRKStepStatus.rangeEnd)
                        shouldStop = 0;
                    break;
                }
            }
            if (shouldStop) {
                gTRKStepStatus.active = 0;
            } else {
                gTRKStepStatus.active = 1;
                msr->w = msr->w | TRK_MSR_SE;
                stepType = gTRKStepStatus.type;
                if (stepType == 0 || stepType == 0x10)
                    gTRKStepStatus.count--;
                gTRKState.isStopped = 0;
            }
        }
        if (gTRKStepStatus.active == 0) {
            gTRKState.isStopped = 1;
            result = TRKDoNotifyStopped(TRK_NOTIFY_STOPPED);
        }
        break;
    }
    return result;
}

/* After an interrupt, posts an event for it: a support request (the support trap at the pc),
   a breakpoint, or a plain exception. Nothing is posted for serial input. */
void TRKPostInterruptEvent(void) {
    s32 instr;
    s32 instrSize;
    s32 event[4];
    s32 eventType;
    s32 vector;

    if (gTRKState.inputActivated != 0) {
        gTRKState.inputActivated = 0;
    } else {
        vector = (u16)TRK_CPU_STATE->exceptionVector;
        switch (vector) {
        case TRK_EXCEPTION_TRACE:
        case TRK_EXCEPTION_PROGRAM:
            instrSize = 4;
            TRKTargetAccessMemory(&instr, TRK_CPU_STATE->pc, &instrSize, 0, 1);
            if ((u32)(instr - TRK_SUPPORT_TRAP) == 0)
                eventType = TRK_EVENT_SUPPORT;
            else
                eventType = TRK_EVENT_BREAKPOINT;
            break;
        default:
            eventType = TRK_EVENT_EXCEPTION;
            break;
        }
        TRKConstructEvent(event, eventType);
        TRKPostEvent(event);
    }
}

/* At level 2 the load of gTRKBigEndian is not folded into one lis/lwz pair; the game has the pair. */
#pragma push
#pragma optimization_level 4
/* Fills the CPU type reply: major/minor type, byte order and register sizes. */
s32 TRKTargetCPUType(u8 *info) {
    info[0] = 0;
    info[1] = TRKTargetCPUMinorType();
    info[2] = gTRKBigEndian;
    info[3] = 4;
    info[4] = 8;
    info[5] = 4;
    info[6] = 8;
    return 0;
}
#pragma pop

/* Fills the 32-byte mask of commands this nub supports. */
s32 TRKTargetSupportMask(u8 *mask) {
    u32 zero = 0;
    mask[0] = 0x7A;
    mask[1] = zero;
    mask[2] = 0x4F;
    mask[3] = 7;
    mask[4] = zero; mask[5] = zero; mask[6] = zero; mask[7] = zero;
    mask[8] = zero; mask[9] = zero; mask[10] = zero; mask[11] = zero;
    mask[12] = zero; mask[13] = zero; mask[14] = zero; mask[15] = zero;
    mask[16] = 1;
    mask[17] = zero;
    mask[18] = 3;
    mask[19] = zero; mask[20] = zero; mask[21] = zero; mask[22] = zero;
    mask[23] = zero; mask[24] = zero; mask[25] = zero; mask[26] = 3;
    mask[27] = zero; mask[28] = zero; mask[29] = zero; mask[30] = zero;
    mask[31] = 0x80;
    return 0;
}

/* Reports the kernel and protocol versions (major, minor pairs). */
s32 TRKTargetVersions(u8 *versions) {
    u8 zero = 0;
    versions[0] = zero;
    versions[1] = 0xA;
    versions[2] = 1;
    versions[3] = 0xA;
    return 0;
}

/* Reads (read != 0) or writes the special registers first..last of the saved state through
   buf, flagging registers that must be restored. A fault during the access gives
   TRK_ERR_MEMORY_FAULT and *length = 0. */
s32 TRKTargetAccessExtended1(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read)
{
    TRKExceptionStatus savedStatus;
    s32 error;
    u32 *regs;
    u32 count;

    if (last > 0x60) {
        return TRK_ERR_INVALID_REGISTER;
    }
    savedStatus = *TRK_EXCEPTION_STATUS;
    TRK_EXCEPTION_STATUS->memoryFault = 0;
    *length = 0;
    if (first <= last) {
        count = last - first + 1;
        regs = (u32 *)(gTRKCPUState + 0x1A8) + first; /* TRK_CPU_STATE->extended1 */
        *length += count << 2;
        if (read) {
            error = TRKAppendBuffer_ui32(buf, (s32 *)regs, count);
        } else {
            if ((u8 *)regs <= gTRKCPUState + 0x1EC && (u8 *)regs + count * 4 - 4 >= gTRKCPUState + 0x1E8) {
                gTRKRestoreFlags[0] = 1;
            }
            if ((u8 *)regs <= gTRKCPUState + 0x278 && (u8 *)regs + count * 4 - 4 >= gTRKCPUState + 0x278) {
                gTRKRestoreFlags[1] = 1;
            }
            error = TRKReadBuffer_ui32(buf, regs, count);
        }
    }
    if (TRK_EXCEPTION_STATUS->memoryFault != 0) {
        error = TRK_ERR_MEMORY_FAULT;
        *length = 0;
    }
    *TRK_EXCEPTION_STATUS = savedStatus;
    return error;
}

/* Reads or writes the floating-point registers first..last through buf. */
s32 TRKTargetAccessFP(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read) {
    s64 fpr;
    s32 err;
    TRKExceptionStatus saved;
    u32 reg;

    if (last > 0x21U) {
        return TRK_ERR_INVALID_REGISTER;
    }
    saved = *TRK_EXCEPTION_STATUS;
    TRK_EXCEPTION_STATUS->memoryFault = 0;
    /* The (unused) argument is the last word of the saved status. */
    __TRK_set_MSR(__TRK_get_MSR(*(void **)&saved.pad_0A[2]) | TRK_MSR_FP);
    err = 0;
    *length = 0;
    for (reg = first; reg <= last && err == 0; reg++) {
        if (read != 0) {
            TRKPPCAccessFPRegister(&fpr, reg, read);
            err = TRKAppendBuffer1_ui64(buf, fpr);
        } else {
            TRKReadBuffer1_ui64(buf, (u8 *)&fpr);
            err = TRKPPCAccessFPRegister(&fpr, reg, read);
        }
        *length += 8;
    }
    if (TRK_EXCEPTION_STATUS->memoryFault != 0) {
        err = TRK_ERR_MEMORY_FAULT;
        *length = 0;
    }
    *TRK_EXCEPTION_STATUS = saved;
    return err;
}

/* Reads or writes the general registers first..last of the saved state through buf. */
s32 TRKTargetAccessDefault(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read)
{
    s32 count;
    s32 result;
    u32 *regs;
    TRKExceptionStatus saved;

    if (last > 0x24U) {
        return TRK_ERR_INVALID_REGISTER;
    }
    saved = *TRK_EXCEPTION_STATUS;
    TRK_EXCEPTION_STATUS->memoryFault = 0;
    regs = TRK_CPU_STATE->gpr + first;
    count = (last - first) + 1;
    *length = count * 4;
    if (read != 0) {
        result = TRKAppendBuffer_ui32(buf, (s32 *)regs, count);
    } else {
        result = TRKReadBuffer_ui32(buf, regs, count);
    }
    if (TRK_EXCEPTION_STATUS->memoryFault != 0) {
        result = TRK_ERR_MEMORY_FAULT;
        *length = 0;
    }
    *TRK_EXCEPTION_STATUS = saved;
    return result;
}

/* Reads (read != 0) or writes program memory at start, with the program's data translation,
   flushing the caches after a write. A fault gives TRK_ERR_MEMORY_FAULT and *length = 0. */
s32 TRKTargetAccessMemory(void *data, u32 start, void *lengthp, s32 memorySpace, s32 read) {
    TRKExceptionStatus saved;
    u32 *length = (u32 *)lengthp;
    s32 error;
    u32 trans;
    u32 msr;
    u32 msr2;

    saved = *TRK_EXCEPTION_STATUS;
    TRK_EXCEPTION_STATUS->memoryFault = 0;
    trans = TRKTargetTranslate(start);
    error = TRKValidMemory32(trans, *length, read == 0);
    if (error != 0) {
        *length = 0;
    } else {
        msr = __TRK_get_MSR((void *)error);
        msr2 = msr | (TRK_CPU_STATE->msr & TRK_MSR_DR);
        if (read) {
            TRK_ppc_memcpy(data, (void *)trans, *length, msr, msr2);
        } else {
            TRK_ppc_memcpy((void *)trans, data, *length, msr2, msr);
            TRK_flush_cache(trans, *length);
            if (start != trans) {
                TRK_flush_cache(start, *length);
            }
        }
    }
    if (TRK_EXCEPTION_STATUS->memoryFault != 0) {
        error = TRK_ERR_MEMORY_FAULT;
        *length = 0;
    }
    *TRK_EXCEPTION_STATUS = saved;
    return error;
}

/* Checks that [addr, addr + length) lies in readable (readWrite == 0) or writable
   (readWrite == 1) ranges of gTRKMemMap. */
s32 TRKValidMemory32(u32 addr, u32 length, u32 readWrite) {
    s32 err = TRK_ERR_INVALID_MEMORY;
    u32 end = addr + length - 1;
    s32 i;

    if (end < addr) {
        return TRK_ERR_INVALID_MEMORY;
    }
    i = 0;
    do {
        const TRKMemRange *m = &((const TRKMemRange *)gTRKMemMap)[i];
        if (addr > m->end || end < m->start) {
            break;
        }
        if ((readWrite == 0 && ((const TRKMemRange *)gTRKMemMap)[i].readable == 0) ||
            (readWrite == 1 && ((const TRKMemRange *)gTRKMemMap)[i].writable == 0)) {
            err = TRK_ERR_INVALID_MEMORY;
            break;
        }
        err = 0;
        if (addr < ((const TRKMemRange *)gTRKMemMap)[i].start) {
            err = TRKValidMemory32(addr, ((const TRKMemRange *)gTRKMemMap)[i].start - addr, readWrite);
        }
        if (err == 0 && end > ((const TRKMemRange *)gTRKMemMap)[i].end) {
            err = TRKValidMemory32(((const TRKMemRange *)gTRKMemMap)[i].end,
                                   end - ((const TRKMemRange *)gTRKMemMap)[i].end, readWrite);
        }
    } while (0);
    return err;
}
