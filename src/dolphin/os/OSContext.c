/* Dolphin SDK OS library: saving, loading and dumping processor contexts, and lazy FPU switching. */

#include <dolphin/os.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSException.h>

/* OSContext field offsets for the asm below. */
#define OS_CONTEXT_R0     0x000
#define OS_CONTEXT_R1     0x004
#define OS_CONTEXT_R2     0x008
#define OS_CONTEXT_R3     0x00C
#define OS_CONTEXT_R4     0x010
#define OS_CONTEXT_R5     0x014
#define OS_CONTEXT_R13    0x034
#define OS_CONTEXT_CR     0x080
#define OS_CONTEXT_LR     0x084
#define OS_CONTEXT_CTR    0x088
#define OS_CONTEXT_XER    0x08C
#define OS_CONTEXT_FPR(n) (0x090 + (n) * 8)
#define OS_CONTEXT_FPSCR  0x190 /* the low word of fpscr_pad/fpscr as a double */
#define OS_CONTEXT_SRR0   0x198
#define OS_CONTEXT_SRR1   0x19C
#define OS_CONTEXT_STATE  0x1A2
#define OS_CONTEXT_GQR(n) (0x1A4 + (n) * 4)
#define OS_CONTEXT_PSF(n) (0x1C8 + (n) * 8)

/* Low-memory OS globals, as offsets from 0x80000000. */
#define OS_CURRENT_CONTEXT_PHYS 0x00C0
#define OS_CURRENT_CONTEXT      0x00D4
#define OS_CURRENT_FPU_CONTEXT  0x00D8

#define MSR_FP 0x2000

/* Loads the FPRs (and the paired-single halves when HID2[PSE] is set) if the context saved them. */
static asm void __OSLoadFPUContext(register u32 dummy, register OSContext *fpuContext) {
    nofralloc
    lhz r5, OS_CONTEXT_STATE(fpuContext)
    clrlwi. r5, r5, 31 /* OS_CONTEXT_STATE_FPSAVED */
    beq @return

    lfd f0, OS_CONTEXT_FPSCR(fpuContext)
    mtfsf 0xFF, f0
    mfspr r5, 920 /* HID2 */
    rlwinm. r5, r5, 3, 31, 31 /* HID2_PSE */
    beq @loadFprs
    psq_l f0, OS_CONTEXT_PSF(0)(fpuContext), 0, 0
    psq_l f1, OS_CONTEXT_PSF(1)(fpuContext), 0, 0
    psq_l f2, OS_CONTEXT_PSF(2)(fpuContext), 0, 0
    psq_l f3, OS_CONTEXT_PSF(3)(fpuContext), 0, 0
    psq_l f4, OS_CONTEXT_PSF(4)(fpuContext), 0, 0
    psq_l f5, OS_CONTEXT_PSF(5)(fpuContext), 0, 0
    psq_l f6, OS_CONTEXT_PSF(6)(fpuContext), 0, 0
    psq_l f7, OS_CONTEXT_PSF(7)(fpuContext), 0, 0
    psq_l f8, OS_CONTEXT_PSF(8)(fpuContext), 0, 0
    psq_l f9, OS_CONTEXT_PSF(9)(fpuContext), 0, 0
    psq_l f10, OS_CONTEXT_PSF(10)(fpuContext), 0, 0
    psq_l f11, OS_CONTEXT_PSF(11)(fpuContext), 0, 0
    psq_l f12, OS_CONTEXT_PSF(12)(fpuContext), 0, 0
    psq_l f13, OS_CONTEXT_PSF(13)(fpuContext), 0, 0
    psq_l f14, OS_CONTEXT_PSF(14)(fpuContext), 0, 0
    psq_l f15, OS_CONTEXT_PSF(15)(fpuContext), 0, 0
    psq_l f16, OS_CONTEXT_PSF(16)(fpuContext), 0, 0
    psq_l f17, OS_CONTEXT_PSF(17)(fpuContext), 0, 0
    psq_l f18, OS_CONTEXT_PSF(18)(fpuContext), 0, 0
    psq_l f19, OS_CONTEXT_PSF(19)(fpuContext), 0, 0
    psq_l f20, OS_CONTEXT_PSF(20)(fpuContext), 0, 0
    psq_l f21, OS_CONTEXT_PSF(21)(fpuContext), 0, 0
    psq_l f22, OS_CONTEXT_PSF(22)(fpuContext), 0, 0
    psq_l f23, OS_CONTEXT_PSF(23)(fpuContext), 0, 0
    psq_l f24, OS_CONTEXT_PSF(24)(fpuContext), 0, 0
    psq_l f25, OS_CONTEXT_PSF(25)(fpuContext), 0, 0
    psq_l f26, OS_CONTEXT_PSF(26)(fpuContext), 0, 0
    psq_l f27, OS_CONTEXT_PSF(27)(fpuContext), 0, 0
    psq_l f28, OS_CONTEXT_PSF(28)(fpuContext), 0, 0
    psq_l f29, OS_CONTEXT_PSF(29)(fpuContext), 0, 0
    psq_l f30, OS_CONTEXT_PSF(30)(fpuContext), 0, 0
    psq_l f31, OS_CONTEXT_PSF(31)(fpuContext), 0, 0

@loadFprs:
    lfd f0, OS_CONTEXT_FPR(0)(fpuContext)
    lfd f1, OS_CONTEXT_FPR(1)(fpuContext)
    lfd f2, OS_CONTEXT_FPR(2)(fpuContext)
    lfd f3, OS_CONTEXT_FPR(3)(fpuContext)
    lfd f4, OS_CONTEXT_FPR(4)(fpuContext)
    lfd f5, OS_CONTEXT_FPR(5)(fpuContext)
    lfd f6, OS_CONTEXT_FPR(6)(fpuContext)
    lfd f7, OS_CONTEXT_FPR(7)(fpuContext)
    lfd f8, OS_CONTEXT_FPR(8)(fpuContext)
    lfd f9, OS_CONTEXT_FPR(9)(fpuContext)
    lfd f10, OS_CONTEXT_FPR(10)(fpuContext)
    lfd f11, OS_CONTEXT_FPR(11)(fpuContext)
    lfd f12, OS_CONTEXT_FPR(12)(fpuContext)
    lfd f13, OS_CONTEXT_FPR(13)(fpuContext)
    lfd f14, OS_CONTEXT_FPR(14)(fpuContext)
    lfd f15, OS_CONTEXT_FPR(15)(fpuContext)
    lfd f16, OS_CONTEXT_FPR(16)(fpuContext)
    lfd f17, OS_CONTEXT_FPR(17)(fpuContext)
    lfd f18, OS_CONTEXT_FPR(18)(fpuContext)
    lfd f19, OS_CONTEXT_FPR(19)(fpuContext)
    lfd f20, OS_CONTEXT_FPR(20)(fpuContext)
    lfd f21, OS_CONTEXT_FPR(21)(fpuContext)
    lfd f22, OS_CONTEXT_FPR(22)(fpuContext)
    lfd f23, OS_CONTEXT_FPR(23)(fpuContext)
    lfd f24, OS_CONTEXT_FPR(24)(fpuContext)
    lfd f25, OS_CONTEXT_FPR(25)(fpuContext)
    lfd f26, OS_CONTEXT_FPR(26)(fpuContext)
    lfd f27, OS_CONTEXT_FPR(27)(fpuContext)
    lfd f28, OS_CONTEXT_FPR(28)(fpuContext)
    lfd f29, OS_CONTEXT_FPR(29)(fpuContext)
    lfd f30, OS_CONTEXT_FPR(30)(fpuContext)
    lfd f31, OS_CONTEXT_FPR(31)(fpuContext)
@return:
    blr
}

/* Saves the FPRs, FPSCR and (with HID2[PSE]) the paired-single halves, and marks them saved. */
static asm void __OSSaveFPUContext(register u32 dummy1, register u32 dummy2, register OSContext *fpuContext) {
    nofralloc
    lhz r3, OS_CONTEXT_STATE(fpuContext)
    ori r3, r3, 1 /* OS_CONTEXT_STATE_FPSAVED */
    sth r3, OS_CONTEXT_STATE(fpuContext)

    stfd f0, OS_CONTEXT_FPR(0)(fpuContext)
    stfd f1, OS_CONTEXT_FPR(1)(fpuContext)
    stfd f2, OS_CONTEXT_FPR(2)(fpuContext)
    stfd f3, OS_CONTEXT_FPR(3)(fpuContext)
    stfd f4, OS_CONTEXT_FPR(4)(fpuContext)
    stfd f5, OS_CONTEXT_FPR(5)(fpuContext)
    stfd f6, OS_CONTEXT_FPR(6)(fpuContext)
    stfd f7, OS_CONTEXT_FPR(7)(fpuContext)
    stfd f8, OS_CONTEXT_FPR(8)(fpuContext)
    stfd f9, OS_CONTEXT_FPR(9)(fpuContext)
    stfd f10, OS_CONTEXT_FPR(10)(fpuContext)
    stfd f11, OS_CONTEXT_FPR(11)(fpuContext)
    stfd f12, OS_CONTEXT_FPR(12)(fpuContext)
    stfd f13, OS_CONTEXT_FPR(13)(fpuContext)
    stfd f14, OS_CONTEXT_FPR(14)(fpuContext)
    stfd f15, OS_CONTEXT_FPR(15)(fpuContext)
    stfd f16, OS_CONTEXT_FPR(16)(fpuContext)
    stfd f17, OS_CONTEXT_FPR(17)(fpuContext)
    stfd f18, OS_CONTEXT_FPR(18)(fpuContext)
    stfd f19, OS_CONTEXT_FPR(19)(fpuContext)
    stfd f20, OS_CONTEXT_FPR(20)(fpuContext)
    stfd f21, OS_CONTEXT_FPR(21)(fpuContext)
    stfd f22, OS_CONTEXT_FPR(22)(fpuContext)
    stfd f23, OS_CONTEXT_FPR(23)(fpuContext)
    stfd f24, OS_CONTEXT_FPR(24)(fpuContext)
    stfd f25, OS_CONTEXT_FPR(25)(fpuContext)
    stfd f26, OS_CONTEXT_FPR(26)(fpuContext)
    stfd f27, OS_CONTEXT_FPR(27)(fpuContext)
    stfd f28, OS_CONTEXT_FPR(28)(fpuContext)
    stfd f29, OS_CONTEXT_FPR(29)(fpuContext)
    stfd f30, OS_CONTEXT_FPR(30)(fpuContext)
    stfd f31, OS_CONTEXT_FPR(31)(fpuContext)

    mffs f0
    stfd f0, OS_CONTEXT_FPSCR(fpuContext)
    lfd f0, OS_CONTEXT_FPR(0)(fpuContext)

    mfspr r3, 920 /* HID2 */
    rlwinm. r3, r3, 3, 31, 31 /* HID2_PSE */
    bc 12, 2, @return
    psq_st f0, OS_CONTEXT_PSF(0)(fpuContext), 0, 0
    psq_st f1, OS_CONTEXT_PSF(1)(fpuContext), 0, 0
    psq_st f2, OS_CONTEXT_PSF(2)(fpuContext), 0, 0
    psq_st f3, OS_CONTEXT_PSF(3)(fpuContext), 0, 0
    psq_st f4, OS_CONTEXT_PSF(4)(fpuContext), 0, 0
    psq_st f5, OS_CONTEXT_PSF(5)(fpuContext), 0, 0
    psq_st f6, OS_CONTEXT_PSF(6)(fpuContext), 0, 0
    psq_st f7, OS_CONTEXT_PSF(7)(fpuContext), 0, 0
    psq_st f8, OS_CONTEXT_PSF(8)(fpuContext), 0, 0
    psq_st f9, OS_CONTEXT_PSF(9)(fpuContext), 0, 0
    psq_st f10, OS_CONTEXT_PSF(10)(fpuContext), 0, 0
    psq_st f11, OS_CONTEXT_PSF(11)(fpuContext), 0, 0
    psq_st f12, OS_CONTEXT_PSF(12)(fpuContext), 0, 0
    psq_st f13, OS_CONTEXT_PSF(13)(fpuContext), 0, 0
    psq_st f14, OS_CONTEXT_PSF(14)(fpuContext), 0, 0
    psq_st f15, OS_CONTEXT_PSF(15)(fpuContext), 0, 0
    psq_st f16, OS_CONTEXT_PSF(16)(fpuContext), 0, 0
    psq_st f17, OS_CONTEXT_PSF(17)(fpuContext), 0, 0
    psq_st f18, OS_CONTEXT_PSF(18)(fpuContext), 0, 0
    psq_st f19, OS_CONTEXT_PSF(19)(fpuContext), 0, 0
    psq_st f20, OS_CONTEXT_PSF(20)(fpuContext), 0, 0
    psq_st f21, OS_CONTEXT_PSF(21)(fpuContext), 0, 0
    psq_st f22, OS_CONTEXT_PSF(22)(fpuContext), 0, 0
    psq_st f23, OS_CONTEXT_PSF(23)(fpuContext), 0, 0
    psq_st f24, OS_CONTEXT_PSF(24)(fpuContext), 0, 0
    psq_st f25, OS_CONTEXT_PSF(25)(fpuContext), 0, 0
    psq_st f26, OS_CONTEXT_PSF(26)(fpuContext), 0, 0
    psq_st f27, OS_CONTEXT_PSF(27)(fpuContext), 0, 0
    psq_st f28, OS_CONTEXT_PSF(28)(fpuContext), 0, 0
    psq_st f29, OS_CONTEXT_PSF(29)(fpuContext), 0, 0
    psq_st f30, OS_CONTEXT_PSF(30)(fpuContext), 0, 0
    psq_st f31, OS_CONTEXT_PSF(31)(fpuContext), 0, 0
@return:
    blr
}

/* Makes the context current; the FPU stays enabled only for the context that owns it. */
asm void OSSetCurrentContext(register OSContext *context) {
    nofralloc
    lis r4, OS_CACHED_REGION_PREFIX
    stw context, OS_CURRENT_CONTEXT(r4)
    clrlwi r5, context, 2
    stw r5, OS_CURRENT_CONTEXT_PHYS(r4)
    lwz r5, OS_CURRENT_FPU_CONTEXT(r4)
    cmpw r5, context
    bne @notOwner
    lwz r6, OS_CONTEXT_SRR1(context)
    ori r6, r6, MSR_FP
    stw r6, OS_CONTEXT_SRR1(context)
    mfmsr r6
    ori r6, r6, 2 /* MSR_RI */
    mtmsr r6
    blr

@notOwner:
    lwz r6, OS_CONTEXT_SRR1(context)
    rlwinm r6, r6, 0, 19, 17 /* clear MSR_FP */
    stw r6, OS_CONTEXT_SRR1(context)
    mfmsr r6
    rlwinm r6, r6, 0, 19, 17
    ori r6, r6, 2
    mtmsr r6
    isync
    blr
}

OSContext *OSGetCurrentContext(void) {
    return __OSCurrentContext;
}

/* Like setjmp: returns 0 now and 1 when the context is loaded again. */
asm u32 OSSaveContext(register OSContext *context) {
    nofralloc
    stmw r13, OS_CONTEXT_R13(context)
    mfspr r0, GQR1
    stw r0, OS_CONTEXT_GQR(1)(context)
    mfspr r0, GQR2
    stw r0, OS_CONTEXT_GQR(2)(context)
    mfspr r0, GQR3
    stw r0, OS_CONTEXT_GQR(3)(context)
    mfspr r0, GQR4
    stw r0, OS_CONTEXT_GQR(4)(context)
    mfspr r0, GQR5
    stw r0, OS_CONTEXT_GQR(5)(context)
    mfspr r0, GQR6
    stw r0, OS_CONTEXT_GQR(6)(context)
    mfspr r0, GQR7
    stw r0, OS_CONTEXT_GQR(7)(context)
    mfcr r0
    stw r0, OS_CONTEXT_CR(context)
    mflr r0
    stw r0, OS_CONTEXT_LR(context)
    stw r0, OS_CONTEXT_SRR0(context)
    mfmsr r0
    stw r0, OS_CONTEXT_SRR1(context)
    mfctr r0
    stw r0, OS_CONTEXT_CTR(context)
    mfxer r0
    stw r0, OS_CONTEXT_XER(context)
    stw r1, OS_CONTEXT_R1(context)
    stw r2, OS_CONTEXT_R2(context)
    li r0, 1
    stw r0, OS_CONTEXT_R3(context)
    li r3, 0
    blr
}

/* Resumes the context with rfi. A thread interrupted inside OSDisableInterrupts restarts it, so
   it cannot resume with a stale MSR. */
asm void OSLoadContext(register OSContext *context) {
    nofralloc
    lis r4, OSDisableInterrupts@ha
    lwz r6, OS_CONTEXT_SRR0(context)
    addi r5, r4, OSDisableInterrupts@l
    cmplw r6, r5
    blt @notInDisable
    lis r4, (OSDisableInterrupts + 0x10)@ha
    addi r0, r4, (OSDisableInterrupts + 0x10)@l
    cmplw r6, r0
    bgt @notInDisable
    stw r5, OS_CONTEXT_SRR0(context)

@notInDisable:
    lwz r0, OS_CONTEXT_R0(context)
    lwz r1, OS_CONTEXT_R1(context)
    lwz r2, OS_CONTEXT_R2(context)

    /* An exception left r5-r12 in the context too. */
    lhz r4, OS_CONTEXT_STATE(context)
    rlwinm. r5, r4, 0, 30, 30 /* OS_CONTEXT_STATE_EXC */
    beq @notExc
    rlwinm r4, r4, 0, 31, 29
    sth r4, OS_CONTEXT_STATE(context)
    lmw r5, OS_CONTEXT_R5(context)
    b @misc
@notExc:
    lmw r13, OS_CONTEXT_R13(context)
@misc:
    lwz r4, OS_CONTEXT_GQR(1)(context)
    mtspr GQR1, r4
    lwz r4, OS_CONTEXT_GQR(2)(context)
    mtspr GQR2, r4
    lwz r4, OS_CONTEXT_GQR(3)(context)
    mtspr GQR3, r4
    lwz r4, OS_CONTEXT_GQR(4)(context)
    mtspr GQR4, r4
    lwz r4, OS_CONTEXT_GQR(5)(context)
    mtspr GQR5, r4
    lwz r4, OS_CONTEXT_GQR(6)(context)
    mtspr GQR6, r4
    lwz r4, OS_CONTEXT_GQR(7)(context)
    mtspr GQR7, r4

    lwz r4, OS_CONTEXT_CR(context)
    mtcr r4
    lwz r4, OS_CONTEXT_LR(context)
    mtlr r4
    lwz r4, OS_CONTEXT_CTR(context)
    mtctr r4
    lwz r4, OS_CONTEXT_XER(context)
    mtxer r4

    /* Interrupts and the recoverable bit go off while SRR0/SRR1 are live. */
    mfmsr r4
    rlwinm r4, r4, 0, 17, 15
    rlwinm r4, r4, 0, 31, 29
    mtmsr r4

    lwz r4, OS_CONTEXT_SRR0(context)
    mtsrr0 r4
    lwz r4, OS_CONTEXT_SRR1(context)
    mtsrr1 r4

    lwz r4, OS_CONTEXT_R4(context)
    lwz r3, OS_CONTEXT_R3(context)
    rfi
}

asm u32 OSGetStackPointer(void) {
    nofralloc
    mr r3, r1
    blr
}

void OSClearContext(OSContext *context) {
    context->mode = 0;
    context->state = 0;
    if (context == __OSFPUContext) {
        __OSFPUContext = NULL;
    }
}

/* Sets a context up to start at pc on the stack sp, with the small data bases of this program. */
asm void OSInitContext(register OSContext *context, register u32 pc, register u32 newsp) {
    nofralloc
    stw pc, OS_CONTEXT_SRR0(context)
    stw newsp, OS_CONTEXT_R1(context)
    li r11, 0
    ori r11, r11, 0x9032 /* MSR_EE | MSR_ME | MSR_IR | MSR_DR | MSR_RI */
    stw r11, OS_CONTEXT_SRR1(context)
    li r0, 0
    stw r0, OS_CONTEXT_CR(context)
    stw r0, OS_CONTEXT_XER(context)

    stw r2, OS_CONTEXT_R2(context)
    stw r13, OS_CONTEXT_R13(context)

    stw r0, 0x0C(context)
    stw r0, 0x10(context)
    stw r0, 0x14(context)
    stw r0, 0x18(context)
    stw r0, 0x1C(context)
    stw r0, 0x20(context)
    stw r0, 0x24(context)
    stw r0, 0x28(context)
    stw r0, 0x2C(context)
    stw r0, 0x30(context)
    stw r0, 0x38(context)
    stw r0, 0x3C(context)
    stw r0, 0x40(context)
    stw r0, 0x44(context)
    stw r0, 0x48(context)
    stw r0, 0x4C(context)
    stw r0, 0x50(context)
    stw r0, 0x54(context)
    stw r0, 0x58(context)
    stw r0, 0x5C(context)
    stw r0, 0x60(context)
    stw r0, 0x64(context)
    stw r0, 0x68(context)
    stw r0, 0x6C(context)
    stw r0, 0x70(context)
    stw r0, 0x74(context)
    stw r0, 0x78(context)
    stw r0, 0x7C(context)

    stw r0, OS_CONTEXT_GQR(0)(context)
    stw r0, OS_CONTEXT_GQR(1)(context)
    stw r0, OS_CONTEXT_GQR(2)(context)
    stw r0, OS_CONTEXT_GQR(3)(context)
    stw r0, OS_CONTEXT_GQR(4)(context)
    stw r0, OS_CONTEXT_GQR(5)(context)
    stw r0, OS_CONTEXT_GQR(6)(context)
    stw r0, OS_CONTEXT_GQR(7)(context)

    b OSClearContext
}

void OSDumpContext(OSContext *context) {
    u32 i;
    u32 *p;

    OSReport("------------------------- Context 0x%08x -------------------------\n", context);
    for (i = 0; i < 16; i++) {
        OSReport("r%-2d  = 0x%08x (%14d)  r%-2d  = 0x%08x (%14d)\n", i, context->gpr[i], context->gpr[i], i + 16,
                 context->gpr[i + 16], context->gpr[i + 16]);
    }
    OSReport("LR   = 0x%08x                   CR   = 0x%08x\n", context->lr, context->cr);
    OSReport("SRR0 = 0x%08x                   SRR1 = 0x%08x\n", context->srr0, context->srr1);

    OSReport("\nGQRs----------\n");
    for (i = 0; i < 4; i++) {
        OSReport("gqr%d = 0x%08x \t gqr%d = 0x%08x\n", i, context->gqr[i], i + 4, context->gqr[i + 4]);
    }

    if (context->state & (u32)OS_CONTEXT_STATE_FPSAVED) {
        OSContext *currentContext;
        OSContext fpuContext;
        BOOL enabled;

        /* Printing doubles uses the FPU, which must not clobber the dumped context. */
        enabled = OSDisableInterrupts();
        currentContext = OSGetCurrentContext();
        OSClearContext(&fpuContext);
        OSSetCurrentContext(&fpuContext);

        OSReport("\n\nFPRs----------\n");
        for (i = 0; i < 32; i += 2) {
            OSReport("fr%d \t= %d \t fr%d \t= %d\n", i, (u32)context->fpr[i], i + 1, (u32)context->fpr[i + 1]);
        }
        OSReport("\n\nPSFs----------\n");
        for (i = 0; i < 32; i += 2) {
            OSReport("ps%d \t= 0x%x \t ps%d \t= 0x%x\n", i, (u32)context->psf[i], i + 1, (u32)context->psf[i + 1]);
        }

        OSClearContext(&fpuContext);
        OSSetCurrentContext(currentContext);
        OSRestoreInterrupts(enabled);
    }

    /* Walk at most 16 frames of the back chain. */
    OSReport("\nAddress:      Back Chain    LR Save\n");
    for (i = 0, p = (u32 *)context->gpr[1]; p && (u32)p != 0xFFFFFFFF && i++ < 16; p = (u32 *)*p) {
        OSReport("0x%08x:   0x%08x    0x%08x\n", p, p[0], p[1]);
    }
}

/* Floating-point unavailable exception: the first FPU use since a switch saves the owner's FPU
   state, loads the current context's and hands it the FPU. */
static asm void OSSwitchFPUContext(register __OSException exception, register OSContext *context) {
    nofralloc
    mfmsr r5
    ori r5, r5, MSR_FP
    mtmsr r5
    isync
    lwz r5, OS_CONTEXT_SRR1(context)
    ori r5, r5, MSR_FP
    mtsrr1 r5
    lis r3, OS_CACHED_REGION_PREFIX
    lwz r5, OS_CURRENT_FPU_CONTEXT(r3)
    stw context, OS_CURRENT_FPU_CONTEXT(r3)
    cmpw r5, r4
    beq @restoreAndExit
    cmpwi r5, 0
    beq @loadNewFPUContext
    bl __OSSaveFPUContext
@loadNewFPUContext:
    bl __OSLoadFPUContext
@restoreAndExit:
    lwz r3, OS_CONTEXT_CR(context)
    mtcr r3
    lwz r3, OS_CONTEXT_LR(context)
    mtlr r3
    lwz r3, OS_CONTEXT_SRR0(context)
    mtsrr0 r3
    lwz r3, OS_CONTEXT_CTR(context)
    mtctr r3
    lwz r3, OS_CONTEXT_XER(context)
    mtxer r3
    lhz r3, OS_CONTEXT_STATE(context)
    rlwinm r3, r3, 0, 31, 29 /* clear OS_CONTEXT_STATE_EXC */
    sth r3, OS_CONTEXT_STATE(context)
    lwz r5, OS_CONTEXT_R5(context)
    lwz r3, OS_CONTEXT_R3(context)
    lwz r4, OS_CONTEXT_R4(context)
    rfi
}

void __OSContextInit(void) {
    __OSSetExceptionHandler(__OS_EXCEPTION_FLOATING_POINT, OSSwitchFPUContext);
    __OSFPUContext = NULL;
    DBPrintf("FPU-unavailable handler installed\n");
}
