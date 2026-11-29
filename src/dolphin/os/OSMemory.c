/* Dolphin SDK OS library: memory size set-up (BATs) and the memory interface's protection interrupts. */

#include <dolphin/os.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSException.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSReset.h>

#define OS_ERROR_PROTECTION 15

/* Low-memory globals: the memory size the game is told it has, and the real one. */
#define OS_SIMULATED_MEMSIZE (*(u32 *)0x800000F0)
#define OS_PHYSICAL_MEMSIZE  (*(u32 *)0x80000028)

/* Memory interface registers. */
volatile u16 __MEMRegs[64] : 0xCC004000;
#define MEM_MARR_CONTROL 0x08 /* protected region enables */
#define MEM_INT_STATUS   0x0F /* which region was violated */
#define MEM_INT_CLEAR    0x10
#define MEM_INT_ADDR_LO  0x11
#define MEM_INT_ADDR_HI  0x12
#define MEM_UNKNOWN_FLAG 0x14

extern OSErrorHandler __OSErrorTable[];
void __OSUnhandledException(__OSException exception, OSContext *context, u32 dsisr, u32 dar);

static BOOL OnReset(BOOL final);

static OSResetFunctionInfo ResetFunctionInfo = {
    OnReset,
    127,
};

/* Turns the protected regions off and masks their interrupts before a reset. */
static BOOL OnReset(BOOL final) {
    if (final) {
        __MEMRegs[MEM_MARR_CONTROL] = 0xFF;
        __OSMaskInterrupts(OS_INTERRUPTMASK_MEM_RESET);
    }
    return TRUE;
}

/* A write hit a protected region (or an invalid address): reports it as OS_ERROR_PROTECTION, with
   the cause and the physical address in place of DSISR and DAR. */
static void MEMIntrruptHandler(__OSInterrupt interrupt, OSContext *context) {
    u32 addr;
    u32 cause;

    cause = __MEMRegs[MEM_INT_STATUS];
    addr = (((u32)__MEMRegs[MEM_INT_ADDR_HI] & 0x3FF) << 16) | __MEMRegs[MEM_INT_ADDR_LO];
    __MEMRegs[MEM_INT_CLEAR] = 0;

    if (__OSErrorTable[OS_ERROR_PROTECTION]) {
        __OSErrorTable[OS_ERROR_PROTECTION](OS_ERROR_PROTECTION, context, cause, addr);
        return;
    }
    __OSUnhandledException(OS_ERROR_PROTECTION, context, cause, addr);
}

/* BAT set-ups for 24 MB and 48 MB: DBAT0/IBAT0 map the first 16 (or 32) MB, DBAT2/IBAT2 the rest.
   They run in real mode (see RealMode) and go back with rfi. */
static asm void Config24MB(void) {
    nofralloc

    li r7, 0

    lis r4, 0x00000002@ha
    addi r4, r4, 0x00000002@l
    lis r3, 0x800001FF@ha
    addi r3, r3, 0x800001FF@l

    lis r6, 0x01000002@ha
    addi r6, r6, 0x01000002@l
    lis r5, 0x810000FF@ha
    addi r5, r5, 0x810000FF@l

    isync

    mtdbatu 0, r7
    mtdbatl 0, r4
    mtdbatu 0, r3
    isync
    mtibatu 0, r7
    mtibatl 0, r4
    mtibatu 0, r3
    isync

    mtdbatu 2, r7
    mtdbatl 2, r6
    mtdbatu 2, r5
    isync
    mtibatu 2, r7
    mtibatl 2, r6
    mtibatu 2, r5
    isync

    mfmsr r3
    ori r3, r3, 0x30 /* MSR[IR] | MSR[DR] */
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void Config48MB(void) {
    nofralloc

    li r7, 0

    lis r4, 0x00000002@ha
    addi r4, r4, 0x00000002@l
    lis r3, 0x800003FF@ha
    addi r3, r3, 0x800003FF@l

    lis r6, 0x02000002@ha
    addi r6, r6, 0x02000002@l
    lis r5, 0x820001FF@ha
    addi r5, r5, 0x820001FF@l

    isync

    mtdbatu 0, r7
    mtdbatl 0, r4
    mtdbatu 0, r3
    isync
    mtibatu 0, r7
    mtibatl 0, r4
    mtibatu 0, r3
    isync

    mtdbatu 2, r7
    mtdbatl 2, r6
    mtdbatu 2, r5
    isync
    mtibatu 2, r7
    mtibatl 2, r6
    mtibatu 2, r5
    isync

    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

/* Calls config (by its physical address) with address translation off. */
static asm void RealMode(register u32 config) {
    nofralloc
    clrlwi config, config, 2
    mtsrr0 config
    mfmsr config
    rlwinm config, config, 0, 28, 25 /* clear MSR[IR] and MSR[DR] */
    mtsrr1 config
    rfi
}

/* Sets up the BATs for the simulated memory size, then enables the protection interrupts. */
void __OSInitMemoryProtection(void) {
    u32 padding[12];
    u32 simulatedSize;
    BOOL enabled;

    simulatedSize = OS_SIMULATED_MEMSIZE;
    enabled = OSDisableInterrupts();

    if (simulatedSize <= 0x01800000) {
        RealMode((u32)Config24MB);
    } else if (simulatedSize <= 0x03000000) {
        RealMode((u32)Config48MB);
    }

    __MEMRegs[MEM_INT_CLEAR] = 0;
    __MEMRegs[MEM_MARR_CONTROL] = 0xFF;

    __OSMaskInterrupts(OS_INTERRUPTMASK_MEM_RESET);
    __OSSetInterruptHandler(__OS_INTERRUPT_MEM_0, MEMIntrruptHandler);
    __OSSetInterruptHandler(__OS_INTERRUPT_MEM_1, MEMIntrruptHandler);
    __OSSetInterruptHandler(__OS_INTERRUPT_MEM_2, MEMIntrruptHandler);
    __OSSetInterruptHandler(__OS_INTERRUPT_MEM_3, MEMIntrruptHandler);
    __OSSetInterruptHandler(__OS_INTERRUPT_MEM_ADDRESS, MEMIntrruptHandler);
    OSRegisterResetFunction(&ResetFunctionInfo);

    if (OS_SIMULATED_MEMSIZE < OS_PHYSICAL_MEMSIZE && OS_SIMULATED_MEMSIZE == 0x01800000) {
        __MEMRegs[MEM_UNKNOWN_FLAG] = 2;
    }

    __OSUnmaskInterrupts(OS_INTERRUPTMASK_MEM_ADDRESS);
    OSRestoreInterrupts(enabled);
}
