/* Dolphin SDK OS library: L1/L2 cache maintenance, the locked cache and its DMA error handler. */

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSException.h>
#include <dolphin/base/PPCArch.h>

asm void DCEnable(void) {
    nofralloc
    sync
    mfspr r3, HID0
    ori r3, r3, 0x4000 /* HID0_DCE */
    mtspr HID0, r3
    blr
}

/* The range functions round the range out to whole 32-byte cache blocks. */
asm void DCInvalidateRange(register void *addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq @1
    addi nBytes, nBytes, 0x20
@1:
    addi nBytes, nBytes, 0x1F
    srwi nBytes, nBytes, 5
    mtctr nBytes
@2:
    dcbi r0, addr
    addi addr, addr, 0x20
    bdnz @2
    blr
}

asm void DCFlushRange(register void *addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq @1
    addi nBytes, nBytes, 0x20
@1:
    addi nBytes, nBytes, 0x1F
    srwi nBytes, nBytes, 5
    mtctr nBytes
@2:
    dcbf r0, addr
    addi addr, addr, 0x20
    bdnz @2
    sc /* the syscall handler runs the sync */
    blr
}

asm void DCStoreRange(register void *addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq @1
    addi nBytes, nBytes, 0x20
@1:
    addi nBytes, nBytes, 0x1F
    srwi nBytes, nBytes, 5
    mtctr nBytes
@2:
    dcbst r0, addr
    addi addr, addr, 0x20
    bdnz @2
    sc
    blr
}

asm void DCFlushRangeNoSync(register void *addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq @1
    addi nBytes, nBytes, 0x20
@1:
    addi nBytes, nBytes, 0x1F
    srwi nBytes, nBytes, 5
    mtctr nBytes
@2:
    dcbf r0, addr
    addi addr, addr, 0x20
    bdnz @2
    blr
}

asm void DCZeroRange(register void *addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq @1
    addi nBytes, nBytes, 0x20
@1:
    addi nBytes, nBytes, 0x1F
    srwi nBytes, nBytes, 5
    mtctr nBytes
@2:
    dcbz r0, addr
    addi addr, addr, 0x20
    bdnz @2
    blr
}

asm void ICInvalidateRange(register void *addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq @1
    addi nBytes, nBytes, 0x20
@1:
    addi nBytes, nBytes, 0x1F
    srwi nBytes, nBytes, 5
    mtctr nBytes
@2:
    icbi r0, addr
    addi addr, addr, 0x20
    bdnz @2
    sync
    isync
    blr
}

asm void ICFlashInvalidate(void) {
    nofralloc
    mfspr r3, HID0
    ori r3, r3, 0x0800 /* HID0_ICFI */
    mtspr HID0, r3
    blr
}

asm void ICEnable(void) {
    nofralloc
    isync
    mfspr r3, HID0
    ori r3, r3, 0x8000 /* HID0_ICE */
    mtspr HID0, r3
    blr
}

/* Turns the second half of the data cache into 16 KB of locked cache mapped at LC_BASE (DBAT3).
   Everything cached first gets stored out, as the locked cache takes those lines over. */
static asm void __LCEnable(void) {
    nofralloc
    mfmsr r5
    ori r5, r5, 0x1000 /* MSR_FP */
    mtmsr r5

    lis r3, 0x8000
    li r4, 1024
    mtctr r4
@1:
    dcbt r0, r3
    dcbst r0, r3
    addi r3, r3, 32
    bdnz @1

    mfspr r4, 920 /* HID2 */
    oris r4, r4, 0x100F /* HID2_LCE | HID2_DMAQL */
    mtspr 920, r4

    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop

    lis r3, LC_BASE_PREFIX
    ori r3, r3, 0x0002
    mtspr DBAT3L, r3
    ori r3, r3, 0x01FE
    mtspr DBAT3U, r3
    isync

    lis r3, LC_BASE_PREFIX
    li r6, 512
    mtctr r6
    li r6, 0
@2:
    dcbz_l r6, r3
    addi r3, r3, 32
    bdnz+ @2

    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    blr
}

void LCEnable(void) {
    BOOL enabled = OSDisableInterrupts();
    __LCEnable();
    OSRestoreInterrupts(enabled);
}

asm void LCDisable(void) {
    nofralloc
    lis r3, LC_BASE_PREFIX
    li r4, 512
    mtctr r4
@1:
    dcbi r0, r3
    addi r3, r3, 32
    bdnz @1
    mfspr r4, 920 /* HID2 */
    rlwinm r4, r4, 0, 4, 2 /* clear HID2_LCE */
    mtspr 920, r4
    blr
}

/* Queues one locked-cache DMA of numBlocks 32-byte blocks (0 means 128) from main memory. */
asm void LCStoreBlocks(register void *destAddr, register void *srcAddr, register u32 numBlocks) {
    nofralloc
    rlwinm r6, numBlocks, 30, 27, 31
    clrlwi destAddr, destAddr, 4
    or r6, r6, destAddr
    mtspr DMA_U, r6
    rlwinm r6, numBlocks, 2, 28, 29
    or r6, r6, srcAddr
    ori r6, r6, 0x2 /* store to main memory */
    mtspr DMA_L, r6
    blr
}

/* Splits the transfer into DMAs of at most 128 blocks; returns how many it queued. */
u32 LCStoreData(void *destAddr, void *srcAddr, u32 nBytes) {
    u32 blocks = (nBytes + 31) / 32;
    u32 count = (blocks + LC_MAX_DMA_BLOCKS - 1) / LC_MAX_DMA_BLOCKS;

    while (blocks) {
        if (blocks < LC_MAX_DMA_BLOCKS) {
            LCStoreBlocks(destAddr, srcAddr, blocks);
            blocks = 0;
        } else {
            LCStoreBlocks(destAddr, srcAddr, 0);
            blocks -= LC_MAX_DMA_BLOCKS;
            destAddr = (void *)((u32)destAddr + LC_MAX_DMA_BYTES);
            srcAddr = (void *)((u32)srcAddr + LC_MAX_DMA_BYTES);
        }
    }

    return count;
}

/* Waits until at most len DMAs are still queued. */
asm void LCQueueWait(register u32 len) {
    nofralloc
    addi len, len, 1
@1:
    mfspr r4, 920 /* HID2 */
    rlwinm r4, r4, 8, 28, 31 /* HID2_DMAQL */
    cmpw cr2, r4, len
    bge cr2, @1
    blr
}

void L2GlobalInvalidate(void) {
    u32 reg;

    __sync();
    reg = PPCMfl2cr();
    PPCMtl2cr(reg & ~L2CR_L2E);
    __sync();
    PPCMtl2cr(PPCMfl2cr() | L2CR_L2I);
    while ((PPCMfl2cr() & L2CR_L2IP) != 0) {
    }
    PPCMtl2cr(PPCMfl2cr() & ~L2CR_L2I);
    while ((PPCMfl2cr() & L2CR_L2IP) != 0) {
        DBPrintf(">>> L2 INVALIDATE : SHOULD NEVER HAPPEN\n");
    }
}

/* Machine check handler: reports and clears the DMA / locked-cache errors flagged in HID2, and
   halts on any other machine check. */
void DMAErrorHandler(OSError error, OSContext *context, ...) {
    u32 hid2;

    hid2 = PPCMfhid2();
    OSReport("Machine check received\n");
    OSReport("HID2 = 0x%x   SRR1 = 0x%x\n", hid2, context->srr1);
    if (!(hid2 & (HID2_DCHERR | HID2_DNCERR | HID2_DCMERR | HID2_DQOERR)) || !(context->srr1 & SRR1_DMA_BIT)) {
        OSReport("Machine check was not DMA/locked cache related\n");
        OSDumpContext(context);
        PPCHalt();
    }
    OSReport("DMAErrorHandler(): An error occurred while processing DMA.\n");
    OSReport("The following errors have been detected and cleared :\n");
    if (hid2 & HID2_DCHERR) {
        OSReport("\t- Requested a locked cache tag that was already in the cache\n");
    }
    if (hid2 & HID2_DNCERR) {
        OSReport("\t- DMA attempted to access normal cache\n");
    }
    if (hid2 & HID2_DCMERR) {
        OSReport("\t- DMA missed in data cache\n");
    }
    if (hid2 & HID2_DQOERR) {
        OSReport("\t- DMA queue overflowed\n");
    }
    /* The error bits are write-one-to-clear. */
    PPCMthid2(hid2);
}

/* Enables whichever caches the boot ROM left off and installs the DMA error handler.
   L2GlobalInvalidate stays a call. */
#pragma push
#pragma dont_inline on
void __OSCacheInit(void) {
    u32 oldMSR;

    if (!(PPCMfhid0() & HID0_ICE)) {
        ICEnable();
        DBPrintf("L1 i-caches initialized\n");
    }
    if (!(PPCMfhid0() & HID0_DCE)) {
        DCEnable();
        DBPrintf("L1 d-caches initialized\n");
    }
    if (!(PPCMfl2cr() & L2CR_L2E)) {
        /* The L2 is invalidated with address translation and interrupts off. */
        oldMSR = PPCMfmsr();
        __sync();
        PPCMtmsr(0x30);
        __sync();
        __sync();
        PPCMtl2cr(PPCMfl2cr() & ~L2CR_L2E);
        __sync();
        L2GlobalInvalidate();
        PPCMtmsr(oldMSR);
        PPCMtl2cr((PPCMfl2cr() | L2CR_L2E) & ~L2CR_L2I);
        DBPrintf("L2 cache initialized\n");
    }
    OSSetErrorHandler(OS_ERROR_MACHINE_CHECK, DMAErrorHandler);
    DBPrintf("Locked cache machine check handler installed\n");
}
#pragma pop
