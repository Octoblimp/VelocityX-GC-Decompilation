/* Dolphin SDK DVD library: the command state machine, async reads and the drive interrupt handler. */

#include "common.h"

extern volatile u32 __DIRegs[];
volatile u32 __DIRegsInit[2] : 0xCC006000;
static void stateBusy(void *);
static void cbForUnrecoveredError(u32 status);
static void stateCoverClosed(void);
void DVDLowSeek(s32, void *);
typedef struct CmdBlock {
    u8 pad_00[0xC];
    s32 unkC;
    s32 unk10;
    u8 pad_14[0x10];
    void *id;                       /* 0x24: disk ID to compare against */
    void (*unk28)(s32, void *);
} CmdBlock;
extern s32 ResumeFromHere_803C7338;
extern s32 autoInvalidation_803C6DA8;
extern void *executing;
extern s32 PauseFlag_803C731C;
s32 __DVDPushWaitingQueue(s32, struct ListNode *);
static void stateReady(void);
void OSRestoreInterrupts();
void DCInvalidateRange(void *, u32);
extern s64 buffer;
s32 DVDReadAbsAsyncPrio(void *, s32, s32, s32, s32, s32);
void OSWakeupThread(void *);
void OSSleepThread(void *);
typedef struct ListNode {
    struct ListNode *next;
    struct ListNode *prev;
} ListNode;
extern u32 __DVDThreadQueue[2];
extern u8 tmpBuffer_802EF940[128];
extern OSBootInfo *bootInfo_803C7318;
extern void (*LastState)(void);
extern u8 DummyCommandBlock_802EF9C0[48];
extern u32 NumInternalRetry;
extern u32 LastError;
extern s32 FatalErrorFlag_803C7328;
extern volatile u32 Canceling;
extern void (*CancelCallback)(s32, void *);
void DVDReset(void);
void __DVDStoreErrorCode(u32);
void DVDLowRead();
static void stateTimeout(void *);
static void stateGettingError(void);
static void cbForStateReadingFST(u32);
static void stateCoverClosed_CMD();
BOOL OSDisableInterrupts(void);
extern s32 DVDInitialized_803C7350;
extern s32 FirstTimeInBootrom_803C734C;
extern u8 *currID_803C7314;
void __DVDInterruptHandler(void);
void __DVDFSInit(void);
void __DVDInitWA(void);
void __fstLoad(void);
void OSInitAlarm(void);
void OSReport(const char *, ...);
void __DVDClearWaitingQueue(void);
void DVDLowRequestError(void *);
static void cbForStateGettingError(u32);
static void stateGoToRetry(void);
void DVDLowStopMotor(void *);
static void cbForStateGoToRetry(u32);
static void stateMotorStopped(void);
void DVDLowWaitCoverClose(void *);
static void cbForStateMotorStopped(u32);
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(u32);

void DVDInit(void) {
    if (DVDInitialized_803C7350 == 0) {
        OSInitAlarm();
        DVDInitialized_803C7350 = 1;
        __DVDFSInit();
        __DVDClearWaitingQueue();
        __DVDInitWA();
        bootInfo_803C7318 = (OSBootInfo *)0x80000000;
        currID_803C7314 = (u8 *)0x80000000;
        __OSSetInterruptHandler(0x15, __DVDInterruptHandler);
        __OSUnmaskInterrupts(0x400);
        OSInitThreadQueue(__DVDThreadQueue);
        __DIRegsInit[0] = 0x2A;
        __DIRegsInit[1] = 0;
        if (bootInfo_803C7318->magic == 0xE5207C22) {
            OSReport("app booted via JTAG\n");
            OSReport("load fst\n");
            __fstLoad();
        } else if (bootInfo_803C7318->magic == 0x0D15EA5E) {
            OSReport("app booted from bootrom\n");
        } else {
            FirstTimeInBootrom_803C734C = 1;
            OSReport("bootrom\n");
        }
    }
}

/* Reads the file system table (FST) from disc into the address stored in the boot info.
   tmpBuffer_802EF940 holds the disc header: word 1 = FST disc offset, word 2 = FST size. */
static void stateReadingFST(void) {
    LastState = stateReadingFST;
    DVDLowRead((u32)bootInfo_803C7318->FSTLocation, (((DVDBB2 *)tmpBuffer_802EF940)->FSTLength + 0x1F) & 0xFFFFFFE0, ((DVDBB2 *)tmpBuffer_802EF940)->FSTPosition, cbForStateReadingFST, bootInfo_803C7318);
}

/* DVD callback after reading the FST: finishes the current command on success, times out on cancel, otherwise handles the error. */
static void cbForStateReadingFST(u32 result) {
    DVDCommandBlock *block;

    if (result == 0x10) {
        block = executing;
        block->state = -1;
        stateTimeout(block);
        return;
    }
    if (result & 1) {
        block = executing;
        NumInternalRetry = 0;
        executing = DummyCommandBlock_802EF9C0;
        block->state = 0;
        if (((void (**)(s32))block)[10]) {
            ((void (**)(s32))block)[10](0);
        }
        stateReady();
        return;
    }
    stateGettingError();
}

/* DVD error callback: result 0x10 times out the running command; any other error fails it with -1,
 * sets the fatal flag, runs its callback, then runs any pending cancel request and resumes the state machine. */
static void cbForStateError(u32 result)
{
  void *oldBlock;
  void *cur;
  if (result == 0x10)
  {
    cur = executing;
    ((u32 *) cur)[3] = -1;
    stateTimeout(cur);
    return;
  }
  oldBlock = executing;
  executing = DummyCommandBlock_802EF9C0;
  FatalErrorFlag_803C7328 = 1;
  executing = DummyCommandBlock_802EF9C0;
  if (((void (**)(s32, void *)) oldBlock)[10] != NULL)
  {
    ((void (*)(s32, void *)) ((void **) oldBlock)[10])(-1, oldBlock);
  }
  if (Canceling != 0)
  {
    Canceling = 0;
    if (CancelCallback != NULL)
    {
      CancelCallback(0, oldBlock);
    }
  }
  stateReady();
}

static void stateTimeout() {
    DVDCommandBlock *block;

    __DVDStoreErrorCode(0x01234568);
    DVDReset();
    block = executing;
    FatalErrorFlag_803C7328 = 1;
    executing = DummyCommandBlock_802EF9C0;
    if (block->callback != NULL) {
        block->callback(-1, block);
    }
    if (Canceling != 0) {
        Canceling = 0;
        if (CancelCallback != NULL) {
            CancelCallback(0, block);
        }
    }
    stateReady();
}

/* DVD driver state: ask the drive for its error code; the result is handled in cbForStateGettingError. */
static void stateGettingError(void) {
    DVDLowRequestError(cbForStateGettingError);
}

/* Sorts a device error code into what the caller should do: 0 = ignore, 1 = report as done, 2 = retry, 3 = fail. Records the error in LastError. */
static s32 CategorizeError(u32 errorCode) {
    u32 code;

    if (errorCode == 0x20400) {
        LastError = errorCode;
        return 1;
    }
    code = errorCode & 0xFFFFFF;
    if (code == 0x62800 || code == 0x23A00 || code == 0xB5A01) {
        return 0;
    }
    *(volatile s32 *)&NumInternalRetry = NumInternalRetry + 1;
    if (*(volatile s32 *)&NumInternalRetry == 2) {
        if (code == LastError) {
            LastError = code;
            return 1;
        }
        LastError = code;
        return 2;
    }
    LastError = code;
    if (code == 0x31100 || ((u32 *)executing)[2] == 5) {
        return 2;
    }
    return 3;
}

static inline s32 CheckCancel(s32 resume)
{
    CmdBlock *block;

    if (Canceling != 0) {
        ResumeFromHere_803C7338 = resume;
        Canceling = 0;
        block = (CmdBlock *)executing;
        executing = DummyCommandBlock_802EF9C0;
        block->unkC = 0xA;
        if (block->unk28 != NULL) {
            block->unk28(-3, block);
        }
        if (CancelCallback != NULL) {
            CancelCallback(0, block);
        }
        stateReady();
        return 1;
    }
    return 0;
}

static void cbForStateGettingError(u32 intType)
{
  unsigned long statusMask;
  int zero;
  u32 errorCategory;
  u32 error;
  u32 status;
  s32 resume;
  u32 category;
  if (intType == 0x10)
  {
    ((CmdBlock *) executing)->unkC = -1;
    __DVDStoreErrorCode(0x01234568);
    DVDReset();
    zero = 0;
    cbForStateError(zero);
    return;
  }
  if (intType & 2)
  {
    ((CmdBlock *) executing)->unkC = -1;
    __DVDStoreErrorCode(0x01234567);
    DVDLowStopMotor(cbForStateError);
    return;
  }
  error = *((u32 *) 0xCC006020);
  statusMask = error & 0xFF000000;
  status = statusMask;
  errorCategory = (category = CategorizeError(error));
  if (errorCategory == 1)
  {
    ((CmdBlock *) executing)->unkC = -1;
    __DVDStoreErrorCode(error);
    DVDLowStopMotor(cbForStateError);
    return;
  }
  if ((errorCategory - 2) <= 1)
  {
    resume = zero;
  }
  else
    if (status == 0x01000000)
  {
    resume = 4;
  }
  else
    if (status == 0x02000000)
  {
    resume = 6;
  }
  else
    if (status == 0x03000000)
  {
    resume = 3;
  }
  else
  {
    resume = 5;
  }
  if (CheckCancel(resume))
  {
    return;
  }
  if (errorCategory == 2)
  {
    __DVDStoreErrorCode(error);
    stateGoToRetry();
    return;
  }
  if (errorCategory == 3)
  {
    if ((error & 0xFFFFFF) == 0x31100)
    {
      DVDLowSeek(((CmdBlock *) executing)->unk10, cbForUnrecoveredError);
      return;
    }
    ((void (*)(void *)) LastState)(executing);
    return;
  }
  if (status == 0x01000000)
  {
    ((CmdBlock *) executing)->unkC = 5;
    stateMotorStopped();
    return;
  }
  if (status == 0x02000000)
  {
    ((CmdBlock *) executing)->unkC = 3;
    stateCoverClosed();
    return;
  }
  if (status == 0x03000000)
  {
    ((CmdBlock *) executing)->unkC = 4;
    stateMotorStopped();
    return;
  }
  ((CmdBlock *) executing)->unkC = -1;
  __DVDStoreErrorCode(0x01234567);
  DVDLowStopMotor(cbForStateError);
}

static void cbForUnrecoveredErrorRetry(u32);
/* DVD low-level error callback: on a fatal status (0x10) mark the current
   command failed, reset the drive and report the state error; if the retry
   bit is set go to retry, otherwise request the error status again. */
static void cbForUnrecoveredError(u32 status) {
    if (status == 0x10) {
        ((DVDCommandBlock *)executing)->state = -1;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (status & 1) {
        stateGoToRetry();
        return;
    }
    DVDLowRequestError(cbForUnrecoveredErrorRetry);
}

/* DVD callback after a retry of an unrecovered error: marks the current command as failed and stops the motor (or resets the drive on timeout). */
static void cbForUnrecoveredErrorRetry(u32 result) {
    volatile u32 *dvdReg;

    if (result == 0x10) {
        ((DVDCommandBlock *)executing)->state = -1;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    ((DVDCommandBlock *)executing)->state = -1;
    if (result & 2) {
        __DVDStoreErrorCode(0x01234567);
        DVDLowStopMotor(cbForStateError);
        return;
    }
    dvdReg = (volatile u32 *)0xCC006000;
    __DVDStoreErrorCode(dvdReg[8]);
    DVDLowStopMotor(cbForStateError);
}

/* DVD driver state: stop the drive motor before retrying the failed command. */
static void stateGoToRetry(void) {
    DVDLowStopMotor(cbForStateGoToRetry);
}

/* DVD state callback after a retry request: handles drive reset/error statuses, marks
   commands that need a reset, completes a pending cancel, otherwise continues with stateMotorStopped. */
static void cbForStateGoToRetry(u32 result) {
    extern volatile u32 CurrCommand_803C732C;
    extern s32 ResetRequired_803C7348;
    CmdBlock *block;
    s32 canceled;

    if (result == 0x10) {
        ((CmdBlock *)executing)->unkC = -1;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (result & 2) {
        ((CmdBlock *)executing)->unkC = -1;
        __DVDStoreErrorCode(0x01234567);
        DVDLowStopMotor(cbForStateError);
        return;
    }
    *(volatile u32 *)&NumInternalRetry = 0;
    if (CurrCommand_803C732C == 4 || CurrCommand_803C732C == 5 || CurrCommand_803C732C == 13 || CurrCommand_803C732C == 15) {
        ResetRequired_803C7348 = 1;
    }
    if (Canceling != 0) {
        *(volatile s32 *)&ResumeFromHere_803C7338 = 2;
        Canceling = 0;
        block = (CmdBlock *)executing;
        executing = DummyCommandBlock_802EF9C0;
        block->unkC = 0xA;
        if (block->unk28 != NULL) {
            block->unk28(-3, block);
        }
        if (CancelCallback != NULL) {
            CancelCallback(0, block);
        }
        stateReady();
        canceled = 1;
    } else {
        canceled = 0;
    }
    if (!canceled) {
        ((CmdBlock *)executing)->unkC = 0xB;
        stateMotorStopped();
    }
}
static void cbForStateCheckID1(u32);
static void stateCheckID2();
static void stateCheckID3();
static void stateCheckID(void) {
    extern s32 CurrCommand_803C732C;
    extern void (*LastState)();
    extern u8 *currID_803C7314;
    register u8 *buf = tmpBuffer_802EF940;

    switch (CurrCommand_803C732C) {
    case 3:
        if (memcmp(buf, ((CmdBlock *)executing)->id, 0x1C) != 0) {
            DVDLowStopMotor(cbForStateCheckID1);
            return;
        }
        memcpy(currID_803C7314, buf, 0x20);
        ((CmdBlock *)executing)->unkC = 1;
        DCInvalidateRange(buf, 0x20);
        LastState = (void (*)())stateCheckID2;
        stateCheckID2(executing);
        break;
    default:
        if (memcmp(buf, currID_803C7314, 0x20) != 0) {
            DVDLowStopMotor(cbForStateCheckID1);
            return;
        }
        LastState = (void (*)())stateCheckID3;
        stateCheckID3(executing);
        break;
    }
}

static void cbForStateCheckID3(u32);
s32 DVDLowAudioBufferConfig(s32 enable, u32 size, void *callback);
/* DVD disk-ID check, final step: configures the audio buffer from the current disk ID, then continues in the callback. */
static void stateCheckID3(void) {
    DVDLowAudioBufferConfig(currID_803C7314[8], 10, cbForStateCheckID3);
}

static void cbForStateCheckID2(u32);
extern u8 tmpBuffer_802EF940[];
/* DVD state: reads the 0x20-byte boot info (DOL/FST offsets and sizes) at disc offset 0x420 into the temp buffer. */
static void stateCheckID2(void) {
    DVDLowRead(tmpBuffer_802EF940, 0x20, 0x420, cbForStateCheckID2);
}

/* DVD low-level callback after stopping the motor during disc ID check:
 * handles fatal errors, pending cancellation, or transitions to motor-stopped state. */
static void cbForStateCheckID1(u32 intType) {
    void (*callback)(s32, DVDCommandBlock *);
    DVDCommandBlock *finished;
    s32 canceled;

    if (intType == 0x10) {
        ((DVDCommandBlock *)executing)->state = DVD_STATE_FATAL_ERROR;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (intType & 2) {
        ((DVDCommandBlock *)executing)->state = DVD_STATE_FATAL_ERROR;
        __DVDStoreErrorCode(0x01234567);
        DVDLowStopMotor(cbForStateError);
        return;
    }
    canceled = 0;
    *((volatile u32 *)(&NumInternalRetry)) = 0;
    if (Canceling != 0) {
        *((volatile s32 *)(&ResumeFromHere_803C7338)) = 1;
        Canceling = 0;
        finished = (DVDCommandBlock *)executing;
        executing = DummyCommandBlock_802EF9C0;
        *((s32 *)(((u8 *)finished) + (canceled = 0xC))) = DVD_STATE_CANCELED;
        if ((callback = finished->callback) != NULL) {
            callback(DVD_RESULT_CANCELED, finished);
        }
        if (CancelCallback != NULL) {
            CancelCallback(0, finished);
        }
        stateReady();
        canceled = 1;
    }
    if (canceled == 0) {
        ((DVDCommandBlock *)executing)->state = 6;
        stateMotorStopped();
    }
}

/* DVD callback after the disc ID read: on a coverclosed error resets the drive, on success reads the FST, otherwise requests the error code. */
static void cbForStateCheckID2(u32 result) {
    if (result == 0x10) {
        ((CmdBlock *)executing)->unkC = -1;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (result & 1) {
        NumInternalRetry = 0;
        LastState = stateReadingFST;
        DVDLowRead((u32)bootInfo_803C7318->FSTLocation, (((DVDBB2 *)tmpBuffer_802EF940)->FSTLength + 0x1F) & 0xFFFFFFE0, ((DVDBB2 *)tmpBuffer_802EF940)->FSTPosition, cbForStateReadingFST, bootInfo_803C7318);
        return;
    }
    DVDLowRequestError(cbForStateGettingError);
}

/* DVD low-level callback after configuring the audio buffer during disc ID check:
 * handles fatal errors, pending cancellation, or transitions to busy state. */
static void cbForStateCheckID3(u32 intType) {
    void (*callback)(s32, DVDCommandBlock *);
    DVDCommandBlock *finished;
    s32 canceled;

    if (intType == 0x10) {
        ((DVDCommandBlock *)executing)->state = DVD_STATE_FATAL_ERROR;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (intType & 1) {
        canceled = 0;
        *((volatile u32 *)(&NumInternalRetry)) = 0;
        if (Canceling != 0) {
            *((volatile s32 *)(&ResumeFromHere_803C7338)) = 0;
            Canceling = 0;
            finished = (DVDCommandBlock *)executing;
            executing = DummyCommandBlock_802EF9C0;
            *((s32 *)(((u8 *)finished) + (canceled = 0xC))) = DVD_STATE_CANCELED;
            if ((callback = finished->callback) != NULL) {
                callback(DVD_RESULT_CANCELED, finished);
            }
            if (CancelCallback != NULL) {
                CancelCallback(0, finished);
            }
            stateReady();
            canceled = 1;
        }
        if (canceled == 0) {
            ((DVDCommandBlock *)executing)->state = 1;
            stateBusy(executing);
        }
    } else {
        DVDLowRequestError(cbForStateGettingError);
    }
}

/* DVD alarm callback: resets the drive, invalidates the temp buffer and re-enters the cover-closed state. */
static void AlarmHandler(void) {
    DVDReset();
    DCInvalidateRange(tmpBuffer_802EF940, 0x20);
    LastState = stateCoverClosed_CMD;
    stateCoverClosed_CMD(executing);
}

/* DVD driver: handles the disc cover being closed. For read-type commands it fails the current command with -4
   (DVD_STATE_COVER_CLOSED) and returns to the ready state; otherwise it resets the drive and arms a timeout alarm. */
static void stateCoverClosed(void) {
    extern u8 tmpBuffer[];
    extern s32 CurrCommand;
    extern void *executing;
    extern void AlarmHandler(void);
    extern void DVDReset(void);
    extern void __DVDClearWaitingQueue(void);
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, u32, u32, u32, void *);
    u8 *buf = tmpBuffer;

    switch (CurrCommand) {
    case 4:
    case 5:
    case 0xD:
    case 0xF: {
        void *block;
        __DVDClearWaitingQueue();
        block = executing;
        executing = buf + 0x80;
        if (((void (**)(s32, void *))block)[10] != NULL) {
            ((void (**)(s32, void *))block)[10](-4, block);
        }
        stateReady();
        break;
    }
    default: {
        u32 ticks;
        DVDReset();
        OSCreateAlarm(buf + 0xB0);
        ticks = (*(u32 *)0x800000F8) >> 2;
        OSSetAlarm(buf + 0xB0, 0x10624DD3, 0, (ticks / 1000) * 0x47E, AlarmHandler);
        break;
    }
    }
}

static void cbForStateCoverClosed(u32);
void DVDLowReadDiskID(void *, void *);
/* DVD driver state handler for "cover closed": re-reads the disk ID into the temp buffer. */
static void stateCoverClosed_CMD(void) {
    DVDLowReadDiskID(tmpBuffer_802EF940, cbForStateCoverClosed);
}

/* DVD callback after the drive cover was closed: on a reset request, fails the current command and resets the drive; on a normal completion, restarts the state check; otherwise requests the drive's error code. */
static void cbForStateCoverClosed(u32 intType) {
    if (intType == 0x10) {
        ((s32 *)executing)[3] = -1;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (intType & 1) {
        NumInternalRetry = 0;
        stateCheckID();
        return;
    }
    DVDLowRequestError(cbForStateGettingError);
}

/* DVD driver state: motor is stopped; wait for the disc cover to be closed. */
static void stateMotorStopped(void) {
    DVDLowWaitCoverClose(cbForStateMotorStopped);
}

static void cbForStateMotorStopped(u32 result) {
    extern u8 tmpBuffer_802EF940[];
    extern s32 CurrCommand_803C732C;
    extern void *executing;
    extern void AlarmHandler(void);
    extern void stateReady(void);
    extern void DVDReset(void);
    extern void __DVDClearWaitingQueue(void);
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, u32, u32, u32, void *);
    u8 *buffer = tmpBuffer_802EF940;
    void *previousBlock;
    u32 ticks;
    /* Complete the stopped motor state, then reset the drive for commands that require it. */
    *(s32 *)0xCC006004 = 0;
    ((s32 *)executing)[3] = 3;
    switch (CurrCommand_803C732C) {
    case 4:
    case 5:
    case 0xD:
    case 0xF:
        __DVDClearWaitingQueue();
        previousBlock = executing;
        executing = buffer + 0x80;
        if (((void (**)(s32, void *))previousBlock)[10] != NULL)
            ((void (**)(s32, void *))previousBlock)[10](-4, previousBlock);
        stateReady();
        break;
    default:
        DVDReset();
        OSCreateAlarm(buffer + 0xB0);
        ticks = (*(u32 *)0x800000F8) >> 2;
        OSSetAlarm(buffer + 0xB0, 0x10624DD3, 0, (ticks / 1000) * 0x47E, AlarmHandler);
        break;
    }
}

/* DVD state machine: pop the next queued command and start it, handling pause, fatal error and resume-after-error states. */
static void stateReady(void)
{
    extern u8 tmpBuffer_802EF940[];
    extern s32 PauseFlag_803C731C;
    extern s32 PausingFlag_803C7320;
    extern s32 FatalErrorFlag_803C7328;
    extern s32 CurrCommand_803C732C;
    extern u32 CancelLastError_803C733C;
    extern void *__DVDPopWaitingQueue(void);
    extern s32 __DVDCheckWaitingQueue(void);
    extern void __DVDClearWaitingQueue(void);
    extern void DVDReset(void);
    extern void AlarmHandler(void);
    extern void OSCreateAlarm(void *);
    extern void OSSetAlarm(void *, u32, u32, u32, void *);
    u8 *buf = tmpBuffer_802EF940;
    void *finished;
    s32 *block;
    u32 ticks;

    if (!__DVDCheckWaitingQueue()) {
        executing = NULL;
        return;
    }
    if (PauseFlag_803C731C) {
        PausingFlag_803C7320 = 1;
        executing = NULL;
        return;
    }
    executing = __DVDPopWaitingQueue();
    if (FatalErrorFlag_803C7328) {
        ((s32 *)executing)[3] = -1;
        finished = executing;
        executing = buf + 0x80;
        if (((void (**)(s32, void *))finished)[10]) {
            ((void (**)(s32, void *))finished)[10](-1, finished);
        }
        stateReady();
        return;
    }
    block = executing;
    *(volatile s32 *)&CurrCommand_803C732C = block[2];
    if (*(volatile u32 *)&ResumeFromHere_803C7338) {
        switch (*(volatile u32 *)&ResumeFromHere_803C7338) {
        case 1:
            block[3] = 6;
            DVDLowWaitCoverClose(cbForStateMotorStopped);
            break;
        case 2:
            block[3] = 11;
            DVDLowWaitCoverClose(cbForStateMotorStopped);
            break;
        case 3:
            block[3] = 4;
            DVDLowWaitCoverClose(cbForStateMotorStopped);
            break;
        case 7:
            block[3] = 7;
            DVDLowWaitCoverClose(cbForStateMotorStopped);
            break;
        case 4:
            block[3] = 5;
            DVDLowWaitCoverClose(cbForStateMotorStopped);
            break;
        case 6:
            block[3] = 3;
            switch (CurrCommand_803C732C) {
            case 4: case 5: case 0xD: case 0xF:
                __DVDClearWaitingQueue();
                finished = executing;
                executing = buf + 0x80;
                if (((void (**)(s32, void *))finished)[10]) {
                    ((void (**)(s32, void *))finished)[10](-4, finished);
                }
                stateReady();
                break;
            default:
                DVDReset();
                OSCreateAlarm(buf + 0xB0);
                ticks = (*(u32 *)0x800000F8) >> 2;
                OSSetAlarm(buf + 0xB0, 0x10624DD3, 0, (ticks / 1000) * 0x47E, AlarmHandler);
                break;
            }
            break;
        case 5:
            block[3] = -1;
            __DVDStoreErrorCode(CancelLastError_803C733C);
            DVDLowStopMotor(cbForStateError);
            break;
        }
        ResumeFromHere_803C7338 = 0;
    } else {
        block[3] = 1;
        stateBusy(executing);
    }
}

extern s32 AutoFinishing;
static volatile u32 *const DIRegsBusy = (volatile u32 *)0xCC006000;
#define BUSY_CANCEL(b) \
    Canceling = 0; \
    executing = tmpb + 0x80; \
    (b)->unkC = 0xA; \
    if ((b)->unk28 != NULL) { \
        (b)->unk28(-3, (b)); \
    } \
    if (CancelCallback != NULL) { \
        CancelCallback(0, (b)); \
    } \
    stateReady();
#define BUSY_DONE(b, arg) \
    executing = tmpb + 0x80; \
    (b)->unkC = 0; \
    if ((b)->unk28 != NULL) { \
        ((void (*)(s32))(b)->unk28)(arg); \
    } \
    stateReady();
static void cbForStateBusy(u32);
static inline s32 CheckCancelBusy(u32 resume, u8 *tmpb)
{
    CmdBlock *block;

    if (Canceling != 0) {
        *(volatile s32 *)&ResumeFromHere_803C7338 = resume;
        Canceling = 0;
        block = (CmdBlock *)executing;
        executing = tmpb + 0x80;
        block->unkC = 0xA;
        if (block->unk28 != NULL) {
            block->unk28(-3, block);
        }
        if (CancelCallback != NULL) {
            CancelCallback(0, block);
        }
        stateReady();
        return 1;
    }
    return 0;
}
void DVDLowRequestAudioStatus(u32, void *);
void DVDLowAudioStream(u32, u32, u32, void *);
void DVDLowInquiry(void *, void *);
extern volatile u32 __DIRegsA[16] : 0xCC006000;
/* DVD driver "busy" state: issues the low-level DI command for the current block's command. */
static void stateBusy(void *block) {
    struct DVDCommandBlock {
        u32 pad0[2];
        s32 command;
        s32 state;
        u32 offset;
        u32 length;
        void *addr;
        u32 currTransferSize;
        u32 transferredSize;
    } *b = block;

    LastState = (void (*)(void))stateBusy;
    switch (b->command) {
    case 5: /* read disk ID */
        __DIRegsA[1] = __DIRegsA[1];
        b->currTransferSize = 0x20;
        DVDLowReadDiskID(b->addr, cbForStateBusy);
        break;
    case 1:
    case 4: /* read */
        __DIRegsA[1] = __DIRegsA[1];
        b->currTransferSize = (b->length - b->transferredSize > 0x80000) ? 0x80000 : (b->length - b->transferredSize);
        DVDLowRead((u8 *)b->addr + b->transferredSize, b->currTransferSize, b->offset + b->transferredSize, cbForStateBusy);
        break;
    case 2: /* seek */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowSeek(b->offset, cbForStateBusy);
        break;
    case 3: /* stop motor */
        DVDLowStopMotor(cbForStateBusy);
        break;
    case 15: /* stop motor */
        DVDLowStopMotor(cbForStateBusy);
        break;
    case 6: /* start audio stream, or query status when auto-finishing */
        __DIRegsA[1] = __DIRegsA[1];
        if (AutoFinishing != 0) {
            ((s32 *)executing)[7] = 0;
            DVDLowRequestAudioStatus(0, cbForStateBusy);
        } else {
            ((s32 *)executing)[7] = 1;
            DVDLowAudioStream(0, b->length, b->offset, cbForStateBusy);
        }
        break;
    case 7: /* cancel audio stream */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowAudioStream(0x10000, 0, 0, cbForStateBusy);
        break;
    case 8: /* stop audio stream at end of track */
        __DIRegsA[1] = __DIRegsA[1];
        AutoFinishing = 1;
        DVDLowAudioStream(0, 0, 0, cbForStateBusy);
        break;
    case 9: /* request audio status: stream enabled */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowRequestAudioStatus(0, cbForStateBusy);
        break;
    case 10: /* request audio status: current address */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowRequestAudioStatus(0x10000, cbForStateBusy);
        break;
    case 11: /* request audio status: start address */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowRequestAudioStatus(0x20000, cbForStateBusy);
        break;
    case 12: /* request audio status: length */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowRequestAudioStatus(0x30000, cbForStateBusy);
        break;
    case 13: /* configure audio buffer */
        __DIRegsA[1] = __DIRegsA[1];
        DVDLowAudioBufferConfig(b->offset, b->length, cbForStateBusy);
        break;
    case 14: /* drive inquiry */
        __DIRegsA[1] = __DIRegsA[1];
        b->currTransferSize = 0x20;
        DVDLowInquiry(b->addr, cbForStateBusy);
        break;
    }
}

static void cbForStateBusy(u32 intType) {
    extern volatile u32 CurrCommand_803C732C;
    extern s32 ResetRequired_803C7348;
    u8 *tmpb = tmpBuffer_802EF940;
    CmdBlock *blk;
    u32 *p;
    s32 done;

    if (intType == 0x10) {
        ((CmdBlock *)executing)->unkC = -1;
        __DVDStoreErrorCode(0x01234568);
        DVDReset();
        cbForStateError(0);
        return;
    }
    if (CurrCommand_803C732C == 3 || CurrCommand_803C732C == 15) {
        if (intType & 2) {
            ((CmdBlock *)executing)->unkC = -1;
            __DVDStoreErrorCode(0x01234567);
            DVDLowStopMotor(cbForStateError);
            return;
        }
        NumInternalRetry = 0;
        if (CurrCommand_803C732C == 15) {
            ResetRequired_803C7348 = 1;
        }
        if (Canceling != 0) {
            blk = (CmdBlock *)executing;
            ResumeFromHere_803C7338 = 7;
            BUSY_CANCEL(blk)
            done = 1;
        } else {
            done = 0;
        }
        if (done == 0) {
            ((CmdBlock *)executing)->unkC = 7;
            DVDLowWaitCoverClose(cbForStateMotorStopped);
        }
        return;
    }
    if (CurrCommand_803C732C == 1 || CurrCommand_803C732C == 4 || CurrCommand_803C732C == 5 || CurrCommand_803C732C == 14) {
        p = (u32 *)executing;
        p[8] = p[8] + (p[7] - __DIRegsA[6]);
    }
    if (intType & 8) {
        blk = (CmdBlock *)executing;
        BUSY_CANCEL(blk)
        return;
    }
    if (intType & 1) {
        NumInternalRetry = 0;
        if (Canceling != 0) {
            blk = (CmdBlock *)executing;
            ResumeFromHere_803C7338 = 0;
            BUSY_CANCEL(blk)
            done = 1;
        } else {
            done = 0;
        }
        if (done != 0) {
            return;
        }
        if (CurrCommand_803C732C == 1 || CurrCommand_803C732C == 4 || CurrCommand_803C732C == 5 || CurrCommand_803C732C == 14) {
            blk = (CmdBlock *)executing;
            if (((u32 *)blk)[8] != ((u32 *)blk)[5]) {
                stateBusy(blk);
                return;
            }
            BUSY_DONE(blk, ((u32 *)blk)[8])
            return;
        }
        if (CurrCommand_803C732C == 9 || CurrCommand_803C732C == 10 || CurrCommand_803C732C == 11 || CurrCommand_803C732C == 12) {
            u32 val;
            if (CurrCommand_803C732C == 11 || CurrCommand_803C732C == 10) {
                val = __DIRegsA[8] << 2;
            } else {
                val = __DIRegsA[8];
            }
            blk = (CmdBlock *)executing;
            BUSY_DONE(blk, val)
            return;
        }
        if (CurrCommand_803C732C == 6) {
            blk = (CmdBlock *)executing;
            p = &((u32 *)blk)[7];
            if (*p == 0) {
                if (__DIRegsA[8] & 1) {
                    executing = tmpb + 0x80;
                    blk->unkC = 9;
                    if (blk->unk28 != NULL) {
                        ((void (*)(s32))blk->unk28)(-2);
                    }
                    stateReady();
                    return;
                }
                AutoFinishing = 0;
                *p = 1;
                DVDLowAudioStream(0, ((u32 *)executing)[5], ((u32 *)executing)[4], cbForStateBusy);
                return;
            }
            BUSY_DONE(blk, 0)
            return;
        }
        blk = (CmdBlock *)executing;
        BUSY_DONE(blk, 0)
        return;
    }
    if (CurrCommand_803C732C == 14) {
        ((CmdBlock *)executing)->unkC = -1;
        __DVDStoreErrorCode(0x01234567);
        DVDLowStopMotor(cbForStateError);
        return;
    }
    if ((CurrCommand_803C732C == 1 || CurrCommand_803C732C == 4 || CurrCommand_803C732C == 5 || CurrCommand_803C732C == 14)
        && ((u32 *)executing)[8] == ((u32 *)executing)[5]) {
        blk = (CmdBlock *)executing;
        if (Canceling != 0) {
            ResumeFromHere_803C7338 = 0;
            BUSY_CANCEL(blk)
            done = 1;
        } else {
            done = 0;
        }
        if (done == 0) {
            blk = (CmdBlock *)executing;
            BUSY_DONE(blk, ((u32 *)blk)[8])
        }
    } else {
        DVDLowRequestError(cbForStateGettingError);
    }
}

s32 DVDReadAbsAsyncPrio(void *block, s32 addr, s32 length, s32 offset, s32 callback, s32 prio)
{
  u8 *b = block;
  s32 intr;
  u32 state;
  u8 *stateField;
  s32 ret;
  u32 st;
  *((s32 *) (b + 0x8)) = 1;
  *((s32 *) (b + 0x18)) = addr;
  *((s32 *) (b + 0x14)) = length;
  *((s32 *) (b + 0x10)) = offset;
  *((s32 *) (b + 0x20)) = 0;
  stateField = b + 0xC;
  *((s32 *) (b + 0x28)) = callback;
  if (autoInvalidation_803C6DA8 != 0)
  {
    state = *((u32 *) (b + 0x8));
    st = state;
    if (((st == 1) || ((st - 4) <= 1)) || (st == 0xE))
    {
      DCInvalidateRange((void *) (*((s32 *) (b + 0x18))), *((u32 *) (b + 0x14)));
    }
  }
  intr = OSDisableInterrupts();
  *((s32 *) stateField) = 2;
  ret = __DVDPushWaitingQueue(prio, (struct ListNode *) b);
  if ((executing == 0) && (PauseFlag_803C731C == 0))
  {
    stateReady();
    do
    {
    }
    while (0);
  }
  OSRestoreInterrupts(intr);
  return ret;
}

/* Queues a DVD read (command 4) for the command block: sets its address, length and offset, invalidates the cache first if auto-invalidation is on, then pushes it on the waiting queue and kicks the driver if the drive is idle. */
s32 DVDReadAbsAsyncForBS(u8 *block, s32 addr, s32 length, s32 offset, s32 callback) {
    struct ListNode;
    extern s32 __DVDPushWaitingQueue(s32, struct ListNode *);
    extern void stateReady(void);
    extern s32 PauseFlag_803C731C;
    extern s32 autoInvalidation_803C6DA8;
    DVDCommandBlock *cb;
    s32 unused[2];
    s32 ret;
    s32 enabled;
    u32 cmd;

    cb = (DVDCommandBlock *)block;
    cb->command = 4;
    cb->addr = (void *)addr;
    cb->length = length;
    cb->offset = offset;
    cb->transferredSize = 0;
    cb->callback = (void (*)(s32, DVDCommandBlock *))callback;

    if (autoInvalidation_803C6DA8 != 0) {
        cmd = cb->command;
        if (cmd == 1 || cmd == 4 || cmd == 5 || cmd == 14) {
            DCInvalidateRange(cb->addr, cb->length);
        }
    }

    enabled = OSDisableInterrupts();
    cb->state = 2;
    ret = __DVDPushWaitingQueue(2, (struct ListNode *)block);
    if (executing == NULL && PauseFlag_803C731C == 0) {
        stateReady();
    }
    OSRestoreInterrupts(enabled);
    return ret;
}

/* Queues an asynchronous read of the 32-byte disk ID into `id` on a DVD command block and starts the queue if the drive is idle. */
s32 DVDReadDiskID(u8 *block, s32 id, s32 callback) {
    struct ListNode;
    extern s32 __DVDPushWaitingQueue(s32, struct ListNode *);
    extern void stateReady(void);
    extern s32 PauseFlag_803C731C;
    extern s32 autoInvalidation_803C6DA8;
    DVDCommandBlock *cb;
    s32 unused[2];
    s32 ret;
    s32 enabled;
    u32 cmd;

    cb = (DVDCommandBlock *)block;
    cb->command = 5;
    cb->addr = (void *)id;
    cb->length = 0x20;
    cb->offset = 0;
    cb->transferredSize = 0;
    cb->callback = (void (*)(s32, DVDCommandBlock *))callback;

    if (autoInvalidation_803C6DA8 != 0) {
        cmd = cb->command;
        if (cmd == 1 || cmd == 4 || cmd == 5 || cmd == 14) {
            DCInvalidateRange(cb->addr, cb->length);
        }
    }

    enabled = OSDisableInterrupts();
    cb->state = 2;
    ret = __DVDPushWaitingQueue(2, (struct ListNode *)block);
    if (executing == NULL && PauseFlag_803C731C == 0) {
        stateReady();
    }
    OSRestoreInterrupts(enabled);
    return ret;
}

/* Queues an inquiry command on a DVD command block and starts the queue if the drive is idle. */
s32 DVDInquiryAsync(DVDCommandBlock *block, void *info, void *callback)
{
  s32 ret;
  volatile long long pad;
  s32 enabled;
  u32 cmd;
  block->command = 0xE;
  block->addr = info;
  block->length = 0x20;
  block->transferredSize = 0;
  block->callback = (void (*)(s32, DVDCommandBlock *))callback;
  if (autoInvalidation_803C6DA8 != 0)
  {
    cmd = block->command;
    if ((((cmd == 1) || (cmd == 4)) || (cmd == 5)) || (cmd == 0xE))
    {
      DCInvalidateRange(block->addr, block->length);
    }
  }
  enabled = OSDisableInterrupts();
  block->state = 2;
  ret = __DVDPushWaitingQueue(2, (struct ListNode *)block);
  if ((executing == NULL) && (PauseFlag_803C731C == 0))
  {
    stateReady();
  }
  OSRestoreInterrupts(enabled);
  return ret;
}

void DVDLowReset(void);
extern s32 ResetRequired_803C7348;
void DVDReset(void) {
    volatile u32 *regs;
    DVDLowReset();
    regs = (volatile u32 *)0xCC006000;
    regs[0] = 0x2A;
    regs[1] = regs[1];
    ResetRequired_803C7348 = 0;
    ResumeFromHere_803C7338 = 0;
}

/* Returns a DVD command block's state with interrupts disabled; state 3 (retry) is reported as 1 (busy). */
s32 DVDGetCommandBlockStatus(s32 *block) {
    s32 status;

    OSDisableInterrupts();
    status = ((DVDCommandBlock *)block)->state;
    status = (status == 3) ? 1 : status;
    OSRestoreInterrupts();
    return status;
}

extern u8 DummyCommandBlock_802EF9C0[];
extern s32 PausingFlag_803C7320;
/* Returns the drive status of the command currently executing: -1 after a fatal error, 8 while pausing, 1 while the command is being seeked (state 3), otherwise 0. */
s32 DVDGetDriveStatus(void) {
    s32 status;
    BOOL enabled;
    s32 dummy;

    enabled = OSDisableInterrupts();
    if (FatalErrorFlag_803C7328 != 0) {
        status = -1;
    } else if (PausingFlag_803C7320 != 0) {
        status = 8;
    } else {
        CmdBlock *block = (CmdBlock *)executing;
        if (block == NULL) {
            status = 0;
        } else if (block == (CmdBlock *)DummyCommandBlock_802EF9C0) {
            status = 0;
        } else {
            OSDisableInterrupts();
            status = block->unkC;
            if (status == 3) {
                status = 1;
            }
            OSRestoreInterrupts();
        }
    }
    OSRestoreInterrupts(enabled);
    return status;
}

/* Sets the DVD auto-invalidation flag and returns its previous value. */
s32 DVDSetAutoInvalidation(s32 autoInval) {
    s32 prev = autoInvalidation_803C6DA8;
    autoInvalidation_803C6DA8 = autoInval;
    return prev;
}

void *DVDLowClearCallback(void);
s32 __DVDDequeueWaitingQueue(ListNode *block);
typedef struct DVDCmdBlock {
    char pad_00[8];
    s32 command;
    s32 state;
    char pad_10[0x18];
    void (*callback)(s32, struct DVDCmdBlock *);
} DVDCmdBlock;
s32 DVDCancelAsync(DVDCmdBlock *block, void *callback) {
    /* Cancels a DVD command block; returns 1 if handled, 0 if a cancel is already pending or can't be done. */
    s32 enabled;
    void *prevCallback;

    enabled = OSDisableInterrupts();
    switch (block->state) {
    case -1: /* fatal */
    case 0: /* end */
    case 10: /* canceled */
        if (callback) ((void (*)(s32, DVDCmdBlock *))callback)(0, block);
        break;
    case 1: /* busy */
        if (Canceling) {
            OSRestoreInterrupts(enabled);
            return 0;
        }
        Canceling = 1;
        CancelCallback = callback;
        if ((u32)block->command == 4 || (u32)block->command == 1) {
            DVDLowBreak();
        }
        break;
    case 2: /* waiting */
        __DVDDequeueWaitingQueue((ListNode *)block);
        block->state = 10;
        if (block->callback) block->callback(-3, block);
        if (callback) ((void (*)(s32, DVDCmdBlock *))callback)(0, block);
        break;
    case 3: /* cover closed */
        switch (block->command) {
        case 4:
        case 5:
        case 13:
        case 15:
            if (callback) ((void (*)(s32, DVDCmdBlock *))callback)(0, block);
            break;
        default:
            if (Canceling) {
                OSRestoreInterrupts(enabled);
                return 0;
            }
            Canceling = 1;
            CancelCallback = callback;
            break;
        }
        break;
    case 4:
    case 5:
    case 6:
    case 7:
    case 11:
        prevCallback = DVDLowClearCallback();
        if (prevCallback != (void *)cbForStateMotorStopped) {
            OSRestoreInterrupts(enabled);
            return 0;
        }
        if (block->state == 4) ResumeFromHere_803C7338 = 3;
        if (block->state == 5) ResumeFromHere_803C7338 = 4;
        if (block->state == 6) ResumeFromHere_803C7338 = 1;
        if (block->state == 11) ResumeFromHere_803C7338 = 2;
        if (block->state == 7) ResumeFromHere_803C7338 = 7;
        block->state = 10;
        if (block->callback) block->callback(-3, block);
        if (callback) ((void (*)(s32, DVDCmdBlock *))callback)(0, block);
        stateReady();
        break;
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

extern u32 __DVDThreadQueue[];
s32 DVDCancelAsync();
static void cbForCancelSync(void);
// Cancels the DVD command in block and waits until it has actually stopped:
// it returns once the state is end, fatal error or canceled, or the command is
// no longer one of the ones still in progress. Returns -1 if the cancel was refused.
s32 DVDCancel(DVDCommandBlock *block) {
    BOOL enabled;
    s32 state;

    if (DVDCancelAsync(block, cbForCancelSync) == 0) {
        return -1;
    }
    enabled = OSDisableInterrupts();
    for (;;) {
        state = block->state;
        if ((u32)(state + 1) <= 1 || state == DVD_STATE_CANCELED) {
            break;
        }
        if (state == 3) {
            u32 v = block->command;
            if ((u32)(v - 4) <= 1 || v == 13 || v == 15) {
                break;
            }
        }
        OSSleepThread(__DVDThreadQueue);
    }
    OSRestoreInterrupts(enabled);
    return 0;
}

/* DVD cancel-sync completion callback: wakes threads waiting on the DVD thread queue. */
static void cbForCancelSync(void) {
    OSWakeupThread(&__DVDThreadQueue);
}

/* Returns the address of the disk ID block, which the boot ROM leaves at the start of main memory (0x80000000). */
s32 DVDGetCurrentDiskID(void) {
    return 0x80000000;
}

s32 DVDCheckDisk(void) {
    BOOL interruptsEnabled;
    s32 hasDisk;
    s32 driveStatus;
    u32 coverRegister;

    /* Report whether a disk is present from the drive state and cover register. */
    interruptsEnabled = OSDisableInterrupts();
    if (FatalErrorFlag_803C7328 != 0) {
        driveStatus = -1;
    } else if (PausingFlag_803C7320 != 0) {
        driveStatus = 8;
    } else {
        if (executing == NULL) {
            driveStatus = 0;
        } else if (executing == (void *)DummyCommandBlock_802EF9C0) {
            driveStatus = 0;
        } else {
            driveStatus = ((CmdBlock *)executing)->unkC;
        }
    }
    switch (driveStatus) {
    case 1:
    case 9:
    case 10:
    case 2:
        hasDisk = 1;
        break;
    case -1:
    case 11:
    case 7:
    case 3:
    case 4:
    case 5:
    case 6:
        hasDisk = 0;
        break;
    case 0:
    case 8:
        coverRegister = __DIRegs[1];
        if (((coverRegister >> 2) & 1) || (coverRegister & 1)) {
            hasDisk = 0;
        } else {
            hasDisk = 1;
        }
        break;
    }
    OSRestoreInterrupts(interruptsEnabled);
    return hasDisk;
}

void *__DVDPopWaitingQueue(void);
void __DVDPrepareResetAsync(void (*cb)(s32, void *))
{
  int cancelEnabled;
  int resumeLevel;
  int enabled;
  int level;
  void *blk;
  enabled = OSDisableInterrupts();
  __DVDClearWaitingQueue();
  if (Canceling != 0)
  {
    CancelCallback = cb;
  }
  else
  {
    if (executing != NULL)
    {
      ((CmdBlock *) executing)->unk28 = 0;
    }
    cancelEnabled = OSDisableInterrupts();
    {
      int pauseEnabled = OSDisableInterrupts();
      PauseFlag_803C731C = 1;
      if (executing == NULL)
      {
        PausingFlag_803C7320 = 1;
      }
      OSRestoreInterrupts(pauseEnabled);
    }
    while ((blk = __DVDPopWaitingQueue()) != 0)
    {
      DVDCancelAsync(blk, 0);
    }

    if (executing != NULL)
    {
      DVDCancelAsync(executing, cb);
    }
    else
      if (cb != NULL)
    {
      cb(0, 0);
    }
    level = OSDisableInterrupts();
    resumeLevel = level;
    PauseFlag_803C731C = 0;
    if (PausingFlag_803C7320 != 0)
    {
      PausingFlag_803C7320 = 0;
      stateReady();
    }
    OSRestoreInterrupts(resumeLevel);
    OSRestoreInterrupts(cancelEnabled);
  }
  OSRestoreInterrupts(enabled);
}
