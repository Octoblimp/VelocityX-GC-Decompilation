/* Dolphin SDK OS library: OS start-up, arena clearing and the low-level exception vectors. */

#include <dolphin/os.h>
#include <dolphin/os/OSException.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/base/PPCArch.h>

#define OS_CONSOLE_RETAIL1 0x10000002

/* Low-memory globals the boot ROM and the IPL leave behind. */
#define OS_DVD_DEVICE_CODE      (*(u16 *)0x800030E6)
#define OS_DBINTERFACE          ((u32 *)0x80000040)
#define OS_SAVED_REGION_START   (*(u32 *)0x812FDFF0)
#define OS_SAVED_REGION_END     (*(u32 *)0x812FDFEC)
#define OS_EXCEPTION_TABLE_ADDR 0x80003000

typedef struct DVDDriveInfo {
    u16 revisionLevel; /* 0x00 */
    u16 deviceCode;    /* 0x02 */
    u32 releaseDate;   /* 0x04 */
    u8 padding[24];
} DVDDriveInfo;

/* Statics of OS.c that the linker placed with another unit's data. */
/* .data: the banner string, then the exception vector locations at +0xE8 and the debug strings. */
u8 lbl_800D3FE8[30] = {
    0x0a, 0x44, 0x6f, 0x6c, 0x70, 0x68, 0x69, 0x6e, 0x20, 0x4f, 0x53, 0x20, 0x24, 0x52, 0x65, 0x76, 0x69, 0x73, 0x69, 0x6f, 0x6e, 0x3a, 0x20, 0x35, 0x34, 0x20, 0x24, 0x2e, 0x0a, 0x00
};
u8 lbl_800D4006[418] = {
    0x00, 0x00, 0x4b, 0x65, 0x72, 0x6e, 0x65, 0x6c, 0x20, 0x62, 0x75, 0x69, 0x6c, 0x74, 0x20, 0x3a,
    0x20, 0x25, 0x73, 0x20, 0x25, 0x73, 0x0a, 0x00, 0x00, 0x00, 0x4a, 0x75, 0x6e, 0x20, 0x20, 0x35,
    0x20, 0x32, 0x30, 0x30, 0x32, 0x00, 0x30, 0x32, 0x3a, 0x30, 0x39, 0x3a, 0x31, 0x32, 0x00, 0x00,
    0x00, 0x00, 0x43, 0x6f, 0x6e, 0x73, 0x6f, 0x6c, 0x65, 0x20, 0x54, 0x79, 0x70, 0x65, 0x20, 0x3a,
    0x20, 0x00, 0x52, 0x65, 0x74, 0x61, 0x69, 0x6c, 0x20, 0x25, 0x64, 0x0a, 0x00, 0x00, 0x4d, 0x61,
    0x63, 0x20, 0x45, 0x6d, 0x75, 0x6c, 0x61, 0x74, 0x6f, 0x72, 0x0a, 0x00, 0x00, 0x00, 0x50, 0x43,
    0x20, 0x45, 0x6d, 0x75, 0x6c, 0x61, 0x74, 0x6f, 0x72, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x45, 0x50,
    0x50, 0x43, 0x20, 0x41, 0x72, 0x74, 0x68, 0x75, 0x72, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x45, 0x50,
    0x50, 0x43, 0x20, 0x4d, 0x69, 0x6e, 0x6e, 0x6f, 0x77, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x44, 0x65,
    0x76, 0x65, 0x6c, 0x6f, 0x70, 0x6d, 0x65, 0x6e, 0x74, 0x20, 0x48, 0x57, 0x25, 0x64, 0x0a, 0x00,
    0x00, 0x00, 0x4d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x20, 0x25, 0x64, 0x20, 0x4d, 0x42, 0x0a, 0x00,
    0x00, 0x00, 0x41, 0x72, 0x65, 0x6e, 0x61, 0x20, 0x3a, 0x20, 0x30, 0x78, 0x25, 0x78, 0x20, 0x2d,
    0x20, 0x30, 0x78, 0x25, 0x78, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
    0x06, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00,
    0x0c, 0x00, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x13, 0x00, 0x00, 0x00,
    0x14, 0x00, 0x00, 0x00, 0x17, 0x00, 0x49, 0x6e, 0x73, 0x74, 0x61, 0x6c, 0x6c, 0x69, 0x6e, 0x67,
    0x20, 0x4f, 0x53, 0x44, 0x42, 0x49, 0x6e, 0x74, 0x65, 0x67, 0x72, 0x61, 0x74, 0x6f, 0x72, 0x0a,
    0x00, 0x00, 0x3e, 0x3e, 0x3e, 0x20, 0x4f, 0x53, 0x49, 0x4e, 0x49, 0x54, 0x3a, 0x20, 0x65, 0x78,
    0x63, 0x65, 0x70, 0x74, 0x69, 0x6f, 0x6e, 0x20, 0x25, 0x64, 0x20, 0x63, 0x6f, 0x6d, 0x6d, 0x61,
    0x6e, 0x64, 0x65, 0x65, 0x72, 0x65, 0x64, 0x20, 0x62, 0x79, 0x20, 0x54, 0x52, 0x4b, 0x0a, 0x00,
    0x00, 0x00, 0x3e, 0x3e, 0x3e, 0x20, 0x4f, 0x53, 0x49, 0x4e, 0x49, 0x54, 0x3a, 0x20, 0x65, 0x78,
    0x63, 0x65, 0x70, 0x74, 0x69, 0x6f, 0x6e, 0x20, 0x25, 0x64, 0x20, 0x76, 0x65, 0x63, 0x74, 0x6f,
    0x72, 0x65, 0x64, 0x20, 0x74, 0x6f, 0x20, 0x64, 0x65, 0x62, 0x75, 0x67, 0x67, 0x65, 0x72, 0x0a,
    0x00, 0x00, 0x45, 0x78, 0x63, 0x65, 0x70, 0x74, 0x69, 0x6f, 0x6e, 0x73, 0x20, 0x69, 0x6e, 0x69,
    0x74, 0x69, 0x61, 0x6c, 0x69, 0x7a, 0x65, 0x64, 0x2e, 0x2e, 0x2e, 0x0a, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00
};

/* This compiler puts the statics first, in declaration order, then the globals in reverse
   declaration order; the original build interleaved them (BI2DebugFlagHolder, __OSIsGcam, ...). */
static OSBootInfo *BootInfo;
static u32 *BI2DebugFlag;
static u32 BI2DebugFlagHolder;
static BOOL AreWeInitialized;
/* Filled by OSInit's DVDInquiryAsync(&DriveBlock, &DriveInfo, InquiryCallback). */
static DVDDriveInfo DriveInfo __attribute__((aligned(32)));
static DVDCommandBlock DriveBlock;
static __OSExceptionHandler *OSExceptionTable;
OSTime __OSStartTime;
BOOL __OSInIPL;
u32 __OSSavedRegionStart;
u32 __OSSavedRegionEnd;
BOOL __OSIsGcam;

u32 OSGetResetCode(void);
void *memset(void *dst, int c, unsigned long n);
void *memcpy();
s32 __DBIsExceptionMarked(__OSException exception);
extern volatile u32 __DIRegs[];
void __OSUnhandledException(__OSException exception, OSContext *context, u32 dsisr, u32 dar);

/* The exception handler template and the debugger hooks, all in asm below. */
void __OSDBINTSTART(void);
void __OSDBINTEND(void);
void __OSDBJUMPEND(void);
void __OSEVStart(void);
void __OSEVEnd(void);
void __DBVECTOR(void);
void __OSEVSetNumber(void);
void OSDefaultExceptionHandler(__OSException exception, OSContext *context);

u32 OSGetConsoleType(void) {
    u32 type;

    if (BootInfo == NULL || (type = BootInfo->consoleType) == 0) {
        type = OS_CONSOLE_RETAIL1;
    }
    return type;
}

/* Zeroes the arena, but keeps the region a hot reset asked to preserve. */
#pragma peephole off
static void ClearArena(void) {
    u32 end;
    u32 start;

    if ((u32)(OSGetResetCode() + 0x80000000) != 0) {
        __OSSavedRegionStart = 0;
        __OSSavedRegionEnd = 0;
        memset(OSGetArenaLo(), 0, (int)((u32)OSGetArenaHi() - (u32)OSGetArenaLo()));
        return;
    }
    start = OS_SAVED_REGION_START;
    end = OS_SAVED_REGION_END;
    __OSSavedRegionStart = start;
    __OSSavedRegionEnd = end;
    if (start == 0) {
        memset(OSGetArenaLo(), 0, (int)((u32)OSGetArenaHi() - (u32)OSGetArenaLo()));
        return;
    }
    if ((u32)OSGetArenaLo() < __OSSavedRegionStart) {
        if ((u32)OSGetArenaHi() <= __OSSavedRegionStart) {
            memset(OSGetArenaLo(), 0, (int)((u32)OSGetArenaHi() - (u32)OSGetArenaLo()));
            return;
        }
        memset(OSGetArenaLo(), 0, (int)(__OSSavedRegionStart - (u32)OSGetArenaLo()));
        if ((u32)OSGetArenaHi() > __OSSavedRegionEnd) {
            end = __OSSavedRegionEnd;
            memset((void *)end, 0, (int)((u32)OSGetArenaHi() - end));
        }
    }
}
#pragma peephole reset

/* DVDInquiryAsync callback: publishes the drive's device code for the IPL. */
static void InquiryCallback(s32 result, DVDCommandBlock *block) {
    switch (block->state) {
    case 0:
        OS_DVD_DEVICE_CODE = (u16)(DriveInfo.deviceCode | 0x8000);
        break;
    default:
        OS_DVD_DEVICE_CODE = 1;
        break;
    }
}

/* Installs the handler template at every exception vector, patched with that exception's number,
   and points the debugger vector at the debugger or at nops. Every handler starts out as the default. */
#pragma peephole off
static void OSExceptionInit(void) {
    __OSException exception;
    void *destAddr;
    u32 *opCodeAddr;
    u32 oldOpCode;
    u8 *handlerStart;
    u32 handlerSize;
    u8 *osData;
    u32 *ops;
    int cb;

    osData = lbl_800D3FE8;
    opCodeAddr = (u32 *)__OSEVSetNumber;
    oldOpCode = *opCodeAddr;
    handlerStart = (u8 *)__OSEVStart;
    handlerSize = (u32)__OSEVEnd - (u32)__OSEVStart;
    destAddr = (void *)0x80000060;
    if (*(u32 *)destAddr == 0) {
        DBPrintf((const char *)(osData + 0x124));
        memcpy(destAddr, __OSDBINTSTART, (u32)__OSDBINTEND - (u32)__OSDBINTSTART);
        DCFlushRangeNoSync(destAddr, (u32)__OSDBINTEND - (u32)__OSDBINTSTART);
        __sync();
        ICInvalidateRange(destAddr, (u32)__OSDBINTEND - (u32)__OSDBINTSTART);
    }
    for (exception = 0; exception < __OS_EXCEPTION_MAX; exception++) {
        if (BI2DebugFlag && *BI2DebugFlag >= 2 && __DBIsExceptionMarked(exception)) {
            DBPrintf((const char *)(osData + 0x140), exception);
            continue;
        }
        *opCodeAddr = oldOpCode | exception;
        if (__DBIsExceptionMarked(exception)) {
            DBPrintf((const char *)(osData + 0x170), exception);
            memcpy(__DBVECTOR, __OSDBINTEND, (u32)__OSDBJUMPEND - (u32)__OSDBINTEND);
        } else {
            ops = (u32 *)__DBVECTOR;
            for (cb = 0; cb < (u32)__OSDBJUMPEND - (u32)__OSDBINTEND; cb += 4) {
                *ops++ = 0x60000000; /* nop */
            }
        }
        destAddr = (void *)(((u32 *)(osData + 0xE8))[exception] + 0x80000000);
        memcpy(destAddr, handlerStart, handlerSize);
        DCFlushRangeNoSync(destAddr, handlerSize);
        __sync();
        ICInvalidateRange(destAddr, handlerSize);
    }
    OSExceptionTable = (__OSExceptionHandler *)OS_EXCEPTION_TABLE_ADDR;
    for (exception = 0; exception < __OS_EXCEPTION_MAX; exception++) {
        __OSSetExceptionHandler(exception, OSDefaultExceptionHandler);
    }
    *opCodeAddr = oldOpCode;
    DBPrintf((const char *)(osData + 0x1A0));
}

/* Copied to 0x80000060: hands an exception to the debugger whose entry point is at 0x80000048. */
static asm void __OSDBIntegrator(void) {
    nofralloc
entry __OSDBINTSTART
    li r5, 0x40
    mflr r3
    stw r3, 0xC(r5)
    lwz r3, 0x8(r5)
    oris r3, r3, 0x8000
    mtlr r3
    li r3, 0x30
    mtmsr r3
    blr
entry __OSDBINTEND
}

/* Copied into a handler's debugger slot when the debugger wants that exception. */
static asm void __OSDBJump(void) {
    nofralloc
    bla 0x60
entry __OSDBJUMPEND
}

__OSExceptionHandler __OSSetExceptionHandler(__OSException exception, __OSExceptionHandler handler) {
    __OSExceptionHandler oldHandler;
    __OSExceptionHandler *table = OSExceptionTable;

    oldHandler = table[exception];
    table[exception] = handler;
    return oldHandler;
}

__OSExceptionHandler __OSGetExceptionHandler(__OSException exception) {
    return OSExceptionTable[exception];
}

/* The handler template OSExceptionInit copies to every vector: saves the volatile state into the
   current context, then jumps to the registered handler (or the default one when address
   translation was off). __OSEVSetNumber's "li r3, 0" gets the exception number patched in. */
static asm void OSExceptionVector(void) {
    nofralloc
entry __OSEVStart
    mtsprg 0, r4
    lwz r4, 0xC0 /* OS_CURRENTCONTEXT_PADDR */
    stw r3, 12(r4) /* gpr[3] */
    mfsprg r3, 0
    stw r3, 16(r4)
    stw r5, 20(r4)
    lhz r3, 418(r4) /* state */
    ori r3, r3, 2 /* OS_CONTEXT_STATE_EXC */
    sth r3, 418(r4) /* state */
    mfcr r3
    stw r3, 128(r4)
    mflr r3
    stw r3, 132(r4)
    mfctr r3
    stw r3, 136(r4)
    mfxer r3
    stw r3, 140(r4)
    mfsrr0 r3
    stw r3, 408(r4)
    mfsrr1 r3
    stw r3, 412(r4)
    mr r5, r3
entry __DBVECTOR
    nop
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
entry __OSEVSetNumber
    li r3, 0
    lwz r4, 0xD4 /* __OSCurrentContext */
    rlwinm. r5, r5, 0, 30, 30
    bne @1
    lis r5, OSDefaultExceptionHandler@ha
    addi r5, r5, OSDefaultExceptionHandler@l
    mtsrr0 r5
    rfi
@1:
    rlwinm r5, r3, 2, 22, 29
    lwz r5, 0x3000(r5) /* OSExceptionTable[exception] */
    mtsrr0 r5
    rfi
entry __OSEVEnd
    nop
}

/* Saves the rest of the context and reports the unhandled exception. */
asm void OSDefaultExceptionHandler(register __OSException exception, register OSContext *context) {
    nofralloc
    stw r0, 0(context)
    stw r1, 4(context)
    stw r2, 8(context)
    stmw r6, 24(context)
    mfspr r0, GQR1
    stw r0, 424(context)
    mfspr r0, GQR2
    stw r0, 428(context)
    mfspr r0, GQR3
    stw r0, 432(context)
    mfspr r0, GQR4
    stw r0, 436(context)
    mfspr r0, GQR5
    stw r0, 440(context)
    mfspr r0, GQR6
    stw r0, 444(context)
    mfspr r0, GQR7
    stw r0, 448(context)
    mfdsisr r5
    mfdar r6
    stwu r1, -8(r1)
    b __OSUnhandledException
}

/* Turns on paired singles and their quantized loads/stores, and clears GQR0 for plain floats. */
void __OSPSInit(void) {
    PPCMthid2(PPCMfhid2() | HID2_LSQE | HID2_PSE);
    ICFlashInvalidate();
    __sync();
    asm {
        li r3, 0
        mtspr GQR0, r3
    }
}

/* The DVD interface's config register (DICFG). */
u8 __OSGetDIConfig(void) {
    return (u8)__DIRegs[9];
}
