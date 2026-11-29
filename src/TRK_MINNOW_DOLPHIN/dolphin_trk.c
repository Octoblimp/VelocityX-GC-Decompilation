/* MetroTRK: Dolphin (GameCube) target setup. */

#include <dolphin/trk.h>

#define TRK_LOCKED_CACHE_BASE 0xE0000000
#define TRK_LOCKED_CACHE_SIZE 0x4000

/* Saved registers in gTRKCPUState, as far as this file uses them. */
typedef struct TRKCPUStateTranslateView {
    u8 pad_00[0x238];
    s32 translateFlags; /* 0x238: address translation (IR/DR) of the stopped program */
} TRKCPUStateTranslateView;

/* Marks the target as stopped, records the MSR and sets the locked-cache base address. */
s32 TRKInitializeTarget(void) {
    gTRKState.isStopped = 1;
    gTRKState.msr = __TRK_get_MSR(&gTRKState);
    lc_base[0] = TRK_LOCKED_CACHE_BASE;
    return 0;
}

/* Turns an address into its cached physical (0x8xxxxxxx) form, unless it lies in the locked
   cache and the program runs with translation on. */
u32 TRKTargetTranslate(u32 addr) {
    if ((addr < lc_base[0]) || (addr >= lc_base[0] + TRK_LOCKED_CACHE_SIZE) ||
        !(((TRKCPUStateTranslateView *)gTRKCPUState)->translateFlags & 3)) {
        return (addr & 0x3FFFFFFF) | 0x80000000;
    }
    return addr;
}

/* Re-enables the debugger's interrupts (the EXI2 port's). */
void EnableMetroTRKInterrupts(void) {
    EnableEXI2Interrupts();
}
