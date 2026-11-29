/* Dolphin SDK base library: Gekko special-purpose register accessors. */

#include <dolphin/base/PPCArch.h>

asm u32 PPCMfmsr(void) {
    nofralloc
    mfmsr r3
    blr
}

asm void PPCMtmsr(register u32 newMSR) {
    nofralloc
    mtmsr newMSR
    blr
}

asm u32 PPCMfhid0(void) {
    nofralloc
    mfspr r3, HID0
    blr
}

asm void PPCMthid0(register u32 newHID0) {
    nofralloc
    mtspr HID0, newHID0
    blr
}

asm u32 PPCMfl2cr(void) {
    nofralloc
    mfspr r3, L2CR
    blr
}

asm void PPCMtl2cr(register u32 newL2cr) {
    nofralloc
    mtspr L2CR, newL2cr
    blr
}

asm void PPCMtdec(register u32 newDec) {
    nofralloc
    mtdec newDec
    blr
}

/* The SDK's PPCSync is a system call: the OS's syscall vector executes the sync. */
asm void PPCSync(void) {
    nofralloc
    sc
    blr
}

asm void PPCHalt(void) {
    nofralloc
    sync
@loop:
    nop
    li r3, 0
    nop
    b @loop
}

asm u32 PPCMfhid2(void) {
    nofralloc
    mfspr r3, 920 /* HID2 */
    blr
}

asm void PPCMthid2(register u32 newhid2) {
    nofralloc
    mtspr 920, newhid2 /* HID2 */
    blr
}

asm void PPCMtwpar(register u32 newwpar) {
    nofralloc
    mtspr WPAR, newwpar
    blr
}

void PPCDisableSpeculation(void) {
    PPCMthid0(PPCMfhid0() | HID0_SPD);
}

/* Sets FPSCR[NI]: denormalized results flush to zero instead of trapping to software. */
asm void PPCSetFpNonIEEEMode(void) {
    nofralloc
    mtfsb1 29
    blr
}
