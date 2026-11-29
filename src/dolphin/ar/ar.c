/* Dolphin SDK AR library: ARAM allocation and DMA. */

#include "common.h"

extern volatile u16 __DSPRegs[];
extern s32 __AR_InternalSize, __AR_ExpansionSize, __AR_Size;
void DCFlushRange(void *, u32);
void PPCSync(void);
void OSRestoreInterrupts();
void DCInvalidateRange(void *, u32);
void *memset(void *, int, unsigned long);
void OSClearContext(void *);
void OSSetCurrentContext(void *);
BOOL OSDisableInterrupts(void);
extern u32 __AR_init_flag;
extern s32 __AR_Callback;
extern s32 __AR_StackPointer;
extern s32 __AR_FreeBlocks;
extern s32 __AR_BlockLength;
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(u32);
static void __ARHandler();
static void __ARChecksize(u16, void *);

/* Installs a new AR DMA callback and returns the previous one. */
s32 ARRegisterDMACallback(void (*callback)(void)) {
    BOOL enable;
    s32 oldCallback;

    oldCallback = __AR_Callback;
    enable = OSDisableInterrupts();
    __AR_Callback = (s32)callback;
    OSRestoreInterrupts(enable);
    return oldCallback;
}

#pragma opt_propagation off
/* Sets up the ARAM manager: installs the DSP interrupt handler, sizes the
 * audio RAM through __ARChecksize, and returns the initial stack pointer. */
s32 ARInit(s32 blockLength, s32 freeBlocks) {
    s32 oldInterrupts;
    volatile u16 *dspRegs;
    u16 arConfig;

    if ((s32)__AR_init_flag == 1) {
        return 0x4000;
    }

    oldInterrupts = OSDisableInterrupts();

    __AR_Callback = 0;
    __OSSetInterruptHandler(6, __ARHandler);
    __OSUnmaskInterrupts(0x02000000);

    __AR_FreeBlocks = freeBlocks;
    __AR_StackPointer = 0x4000;
    dspRegs = (volatile u16 *)0xCC005000;
    __AR_BlockLength = blockLength;

    arConfig = *(volatile u16 *)0xCC00501A;
    dspRegs[13] = (dspRegs[13] & ~0xFF) | (arConfig & 0xFF);

    __ARChecksize(arConfig, (void *)dspRegs);

    __AR_init_flag = 1;

    OSRestoreInterrupts(oldInterrupts);

    return __AR_StackPointer;
}
#pragma opt_propagation reset
/* Resets the ARAM driver by clearing its init flag. */
void ARReset(void) {
    __AR_init_flag = 0;
}

/* Returns the base address of ARAM available to the application (after the OS-reserved 16 KB). */
s32 ARGetBaseAddress(void) {
    return 0x4000;
}

/* Returns the size in bytes of the ARAM (auxiliary memory) as detected by ARInit. */
s32 ARGetSize(void) {
    return __AR_Size;
}

static void __ARHandler(s32 interrupt, void *context) {
    u8 ctx[0x2c0];

    __DSPRegs[5] = (__DSPRegs[5] & ~0x88) | 0x20;
    OSClearContext(ctx);
    OSSetCurrentContext(ctx);
    if ((u32) __AR_Callback != 0) {
        ((void (*)(void))__AR_Callback)();
    }
    OSClearContext(ctx);
    OSSetCurrentContext(context);
}

static void __ARChecksize(u16 unused, void *unused2) {
    s32 addr0x1000200Lo;
    s32 addr0x2000000Lo;
    s32 addr0x1200000Lo;
    s32 addr0x1200000Hi;
    s32 addr0x2000000Hi;
    s32 addr0x1000200Hi;
    u8 test_data_pad[63];
    u8 dummy_data_pad[63];
    u8 buffer_pad[63];
    s32 ARAM_mode;
    s32 ARAM_size;
    u32 test_data;
    u32 buffer;
    u32 dummy_data;
    u16 csr;
    u16 csr2;
    u32 bufferHi;
    u32 dummyHi;
    volatile u8 *arSizeReg;
    volatile u8 *mmaddrHiReg;
    volatile u8 *mmaddrLoReg;
    volatile u8 *araddrHiReg;
    volatile u8 *araddrLoReg;
    volatile u8 *cntLoReg;
    volatile u8 *cntHiReg;
    volatile u8 *csrReg;

    do {

    } while (!(*(volatile u16 *)0xCC005016 & 1));
    __AR_InternalSize = 0x01000000;
    test_data = (s32) &test_data_pad[3] & 0xFFFFFFE0;
    arSizeReg = (volatile u8 *)0xCC005000;
    (*(volatile u16 *)(arSizeReg += 0x12)) = (u16) ((*(volatile u16 *)0xCC005012 & 0xFFFFFFC0) | 0x23);
    ((u32 *)test_data)[0] = 0xDEADBEEFU;
    dummy_data = (s32) &dummy_data_pad[3] & 0xFFFFFFE0;
    ((u32 *)dummy_data)[0] = 0xBAD0BAD0;
    ARAM_size = 0x01000000;
    ((u32 *)test_data)[1] = 0xDEADBEEF;
    buffer = (s32) &buffer_pad[3] & 0xFFFFFFE0;
    ((u32 *)dummy_data)[1] = 0xBAD0BAD0;
    ARAM_mode = 3;
    ((u32 *)test_data)[2] = 0xDEADBEEF;
    ((u32 *)dummy_data)[2] = 0xBAD0BAD0;
    ((u32 *)test_data)[3] = 0xDEADBEEF;
    ((u32 *)dummy_data)[3] = 0xBAD0BAD0;
    ((u32 *)test_data)[4] = 0xDEADBEEF;
    ((u32 *)dummy_data)[4] = 0xBAD0BAD0;
    ((u32 *)test_data)[5] = 0xDEADBEEF;
    ((u32 *)dummy_data)[5] = 0xBAD0BAD0;
    ((u32 *)test_data)[6] = 0xDEADBEEF;
    ((u32 *)dummy_data)[6] = 0xBAD0BAD0;
    ((u32 *)test_data)[7] = 0xDEADBEEF;
    ((u32 *)dummy_data)[7] = 0xBAD0BAD0;
    DCFlushRange((void *)test_data, 0x20);
    DCFlushRange((void *)dummy_data, 0x20);
    __AR_ExpansionSize = 0;
    dummyHi = dummy_data >> 0x10U;
    mmaddrHiReg = (volatile u8 *)0xCC005000;
    mmaddrLoReg = (volatile u8 *)0xCC005000;
    (*(volatile u16 *)(mmaddrHiReg += 0x20)) = (u16) ((*(volatile u16 *)0xCC005020 & 0xFFFFFC00) | dummyHi);
    araddrHiReg = (volatile u8 *)0xCC005000;
    araddrLoReg = (volatile u8 *)0xCC005000;
    (*(volatile u16 *)(mmaddrLoReg += 0x22)) = (u16) ((*(volatile u16 *)0xCC005022 & 0xFFFF001F) | dummy_data);
    cntHiReg = (volatile u8 *)0xCC005000;
    cntLoReg = (volatile u8 *)0xCC005000;
    (*(volatile u16 *)(araddrHiReg += 0x24)) = (u16) ((*(volatile u16 *)0xCC005024 & 0xFFFFFC00) | 0x100);
    (*(volatile u16 *)(araddrLoReg += 0x26)) = (u16) (*(volatile u16 *)0xCC005026 & 0xFFFF001F);
    *(volatile u16 *)0xCC005028 &= 0xFFFF7FFF;
    (*(volatile u16 *)(cntHiReg += 0x28)) = (u16) (*(volatile u16 *)0xCC005028 & 0xFFFFFC00);
    (*(volatile u16 *)(cntLoReg += 0x2A)) = (u16) ((*(volatile u16 *)0xCC00502A & 0xFFFF001F) | 0x20);
    do {
        csrReg = (volatile u8 *)0xCC005000;
    } while ((*(volatile u16 *)(csrReg += 0xA)) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    addr0x1200000Hi = 0x120;
    addr0x1200000Lo = 0;
    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | dummyHi);
    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | dummy_data);
    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x120);
    (*(volatile u16 *)araddrLoReg) = (u16) ((*(volatile u16 *)araddrLoReg) & 0xFFFF001F);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFF7FFF);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
    do {

    } while ((*(volatile u16 *)csrReg) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    addr0x2000000Hi = 0x200;
    addr0x2000000Lo = 0;
    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | dummyHi);
    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | dummy_data);
    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x200);
    (*(volatile u16 *)araddrLoReg) = (u16) ((*(volatile u16 *)araddrLoReg) & 0xFFFF001F);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFF7FFF);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
    do {

    } while ((*(volatile u16 *)csrReg) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    addr0x1000200Hi = 0x100;
    addr0x1000200Lo = 0x200;
    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | dummyHi);
    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | dummy_data);
    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x100);
    (*(volatile u16 *)araddrLoReg) = (u16) (((*(volatile u16 *)araddrLoReg) & 0xFFFF001F) | 0x200);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFF7FFF);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
    do {

    } while ((*(volatile u16 *)csrReg) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | dummyHi);
    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | dummy_data);
    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x140);
    (*(volatile u16 *)araddrLoReg) = (u16) ((*(volatile u16 *)araddrLoReg) & 0xFFFF001F);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFF7FFF);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
    do {

    } while ((*(volatile u16 *)csrReg) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    memset((void *)buffer, 0, 0x20);
    DCFlushRange((void *)buffer, 0x20);
    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | (test_data >> 0x10U));
    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | test_data);
    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x100);
    (*(volatile u16 *)araddrLoReg) = (u16) ((*(volatile u16 *)araddrLoReg) & 0xFFFF001F);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFF7FFF);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
    do {

    } while ((*(volatile u16 *)csrReg) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    DCInvalidateRange((void *)buffer, 0x20);
    bufferHi = buffer >> 0x10U;
    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | bufferHi);
    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | buffer);
    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x100);
    (*(volatile u16 *)araddrLoReg) = (u16) ((*(volatile u16 *)araddrLoReg) & 0xFFFF001F);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) | 0x8000);
    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
    do {

    } while ((*(volatile u16 *)csrReg) & 0x200);
    (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
    PPCSync();
    if (*(u32 *)buffer == (u32) ((u32 *)test_data)[0]) {
        memset((void *)buffer, 0, 0x20);
        DCFlushRange((void *)buffer, 0x20);
        (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | bufferHi);
        (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | buffer);
        (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | addr0x1200000Hi);
        (*(volatile u16 *)araddrLoReg) = (u16) (((*(volatile u16 *)araddrLoReg) & 0xFFFF001F) | addr0x1200000Lo);
        (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) | 0x8000);
        (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
        (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
        do {

        } while ((*(volatile u16 *)csrReg) & 0x200);
        (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
        PPCSync();
        if (*(u32 *)buffer == (u32) ((u32 *)test_data)[0]) {
            __AR_ExpansionSize = 0x200000;
            ARAM_size = 0x01200000;
        } else {
            memset((void *)buffer, 0, 0x20);
            DCFlushRange((void *)buffer, 0x20);
            (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | bufferHi);
            (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | buffer);
            (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | addr0x2000000Hi);
            (*(volatile u16 *)araddrLoReg) = (u16) (((*(volatile u16 *)araddrLoReg) & 0xFFFF001F) | addr0x2000000Lo);
            (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) | 0x8000);
            (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
            (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
            do {

            } while ((*(volatile u16 *)csrReg) & 0x200);
            (*(volatile u16 *)csrReg) = (u16) (((*(volatile u16 *)csrReg) & ~0x88) | 0x20);
            PPCSync();
            if (*(u32 *)buffer == (u32) ((u32 *)test_data)[0]) {
                __AR_ExpansionSize = 0x400000;
                ARAM_mode = 3 | 8;
                ARAM_size = 0x01400000;
            } else {
                memset((void *)buffer, 0, 0x20);
                DCFlushRange((void *)buffer, 0x20);
                (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | bufferHi);
                (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | buffer);
                (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | addr0x1000200Hi);
                (*(volatile u16 *)araddrLoReg) = (u16) (((*(volatile u16 *)araddrLoReg) & 0xFFFF001F) | addr0x1000200Lo);
                (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) | 0x8000);
                (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
                (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
                do {

                } while ((*(volatile u16 *)csrReg) & 0x200);
                csr = (*(volatile u16 *)csrReg);
                (*(volatile u16 *)csrReg) = (u16) ((csr & ~0x88) | 0x20);
                PPCSync();
                if (*(u32 *)buffer == (u32) ((u32 *)test_data)[0]) {
                    __AR_ExpansionSize = 0x800000;
                    ARAM_mode = 3 | 0x10;
                    ARAM_size = 0x01800000;
                } else {
                    memset((void *)buffer, 0, 0x20);
                    DCFlushRange((void *)buffer, 0x20);
                    (*(volatile u16 *)mmaddrHiReg) = (u16) (((*(volatile u16 *)mmaddrHiReg) & 0xFFFFFC00) | bufferHi);
                    (*(volatile u16 *)mmaddrLoReg) = (u16) (((*(volatile u16 *)mmaddrLoReg) & 0xFFFF001F) | buffer);
                    (*(volatile u16 *)araddrHiReg) = (u16) (((*(volatile u16 *)araddrHiReg) & 0xFFFFFC00) | 0x140);
                    (*(volatile u16 *)araddrLoReg) = (u16) ((*(volatile u16 *)araddrLoReg) & 0xFFFF001F);
                    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) | 0x8000);
                    (*(volatile u16 *)cntHiReg) = (u16) ((*(volatile u16 *)cntHiReg) & 0xFFFFFC00);
                    (*(volatile u16 *)cntLoReg) = (u16) (((*(volatile u16 *)cntLoReg) & 0xFFFF001F) | 0x20);
                    do {

                    } while ((*(volatile u16 *)csrReg) & 0x200);
                    csr2 = (*(volatile u16 *)csrReg);
                    (*(volatile u16 *)csrReg) = (u16) ((csr2 & ~0x88) | 0x20);
                    PPCSync();
                    if (*(u32 *)buffer == (u32) ((u32 *)test_data)[0]) {
                        __AR_ExpansionSize = 0x01000000;
                        ARAM_mode = 3 | 0x18;
                        ARAM_size = 0x02000000;
                    } else {
                        __AR_ExpansionSize = 0x02000000;
                        ARAM_mode = 3 | 0x20;
                        ARAM_size = 0x03000000;
                    }
                }
            }
        }
        (*(volatile u16 *)arSizeReg) = (u16) (((*(volatile u16 *)arSizeReg) & 0xFFFFFFC0) | ARAM_mode);
    }
    *(s32 *)0xC00000D0 = ARAM_size;
    __AR_Size = ARAM_size;
}
