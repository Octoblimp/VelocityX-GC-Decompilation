/* Dolphin SDK OS library: reset callbacks, hot reset and OSResetSystem. */

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSReset.h>
#include <dolphin/os/OSRtc.h>
#include <dolphin/os/OSThread.h>
#include <dolphin/pad.h>

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma dont_inline on

void *memset(void *dst, int c, unsigned long n);
void __OSStopAudioSystem(void);

typedef struct OSResetQueue {
    OSResetFunctionInfo *head;
    OSResetFunctionInfo *tail;
} OSResetQueue;

/* The SDK's static ResetFunctionQueue; dtk links it inside OSReboot's .sbss range, hence the address suffix. */
extern OSResetQueue ResetFunctionQueue_803C7268;

/* Low-memory globals. */
#define OS_ACTIVE_THREAD_HEAD (*(OSThread **)0x800000DC) /* first thread of the active-thread list */
#define OS_REBOOT_FLAG        (*(u8 *)0x800030E2)

#define OS_THREAD_STATE_READY    1
#define OS_THREAD_STATE_SLEEPING 4

#define OS_RESET_SHUTDOWN 2 /* the SDK's OS_RESET_SHUTDOWN: also stops pad recalibration */

/* Hardware registers: PI reset control lives at PI register 9, the AI control register is AI register 1. */
volatile u32 __PIRegs[12] : 0xCC003000;
#define PI_RESET_CODE_REG 9
#define AI_CONTROL_REG    1

/* SRAM flags bit that makes the IPL show its menu after a hot reset. */
#define SRAM_FLAG_FORCE_MENU 0x40

/* Inserts a reset callback into the reset-function list, kept sorted by ascending priority
   (after existing entries of equal priority). */
void OSRegisterResetFunction(OSResetFunctionInfo *info) {
    OSResetFunctionInfo *insertBefore;
    OSResetFunctionInfo *prev;
    OSResetFunctionInfo **tailp;

    insertBefore = ResetFunctionQueue_803C7268.head;
    while (insertBefore != NULL && insertBefore->priority <= info->priority) {
        insertBefore = insertBefore->next;
    }
    if (insertBefore == NULL) {
        tailp = &ResetFunctionQueue_803C7268.head;
        prev = *++tailp;
        if (prev == NULL) {
            ResetFunctionQueue_803C7268.head = info;
        } else {
            prev->next = info;
        }
        info->prev = prev;
        info->next = NULL;
        *tailp = info;
        return;
    }
    info->next = insertBefore;
    prev = insertBefore->prev;
    insertBefore->prev = info;
    info->prev = prev;
    if (prev == NULL) {
        ResetFunctionQueue_803C7268.head = info;
        return;
    }
    prev->next = info;
}

/* Writes the reset code to the PI reset register and waits for the hardware to reset. */
static void Reset(u32 resetCode) {
    volatile u32 *pi = (volatile u32 *)0xCC003000;
    pi[PI_RESET_CODE_REG] = 3;
    pi[PI_RESET_CODE_REG] = resetCode;
    while (1) {}
}

/* Disables interrupts, stops the AI DMA, flushes the instruction cache and triggers a hot reset. */
void __OSDoHotReset(u32 resetCode) {
    extern volatile u16 __AIRegs[];
    OSDisableInterrupts();
    __AIRegs[AI_CONTROL_REG] = 0;
    ICFlashInvalidate();
    Reset(resetCode << 3);
}

#pragma peephole off
/* Resets or restarts the console: runs the registered reset callbacks (pre and final phase),
   optionally forces the IPL menu, then either hot-resets, reboots into a new executable,
   or cancels all threads and clears the OS globals. */
void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu) {
    extern volatile u16 __AIRegs[];
    int failed;
    OSResetFunctionInfo *info;
    BOOL savedRecalibration;
    OSSram *sram;
    OSThread *thread;
    OSThread *nextThread;
    int padding[2];

    OSDisableScheduler();
    __OSStopAudioSystem();
    if (reset == OS_RESET_SHUTDOWN) {
        savedRecalibration = __PADDisableRecalibration(TRUE);
    }
    /* Ask every reset callback until all agree and SRAM is synced. */
    while (1) {
        failed = 0;
        for (info = ResetFunctionQueue_803C7268.head; info; info = info->next) {
            failed |= !info->func(FALSE);
        }
        failed |= !__OSSyncSram();
        if (failed ? 0 : 1) {
            break;
        }
    }
    if (reset == OS_RESET_HOTRESET && forceMenu) {
        sram = __OSLockSram();
        sram->flags |= SRAM_FLAG_FORCE_MENU;
        __OSUnlockSram(TRUE);
        while (1) {
            if (__OSSyncSram())
                break;
        }
    }
    OSDisableInterrupts();
    {
        int finalFailed = 0;
        OSResetFunctionInfo *finalInfo;
        for (finalInfo = ResetFunctionQueue_803C7268.head; finalInfo; finalInfo = finalInfo->next) {
            finalFailed |= !finalInfo->func(TRUE);
        }
    }
    __OSSyncSram();
    LCDisable();
    if (reset == OS_RESET_HOTRESET) {
        /* __OSDoHotReset, written out */
        OSDisableInterrupts();
        __AIRegs[AI_CONTROL_REG] = 0;
        ICFlashInvalidate();
        Reset(resetCode << 3);
    } else if (reset == OS_RESET_RESTART) {
        for (thread = OS_ACTIVE_THREAD_HEAD; thread; thread = nextThread) {
            int state = thread->state;
            nextThread = thread->linkActive.next;
            switch (state) {
            case OS_THREAD_STATE_SLEEPING:
            case OS_THREAD_STATE_READY:
                OSCancelThread(thread);
                break;
            }
        }
        OSEnableScheduler();
        __OSReboot(resetCode, forceMenu);
    }
    {
        OSThread *otherThread;
        OSThread *otherNext;
        for (otherThread = OS_ACTIVE_THREAD_HEAD; otherThread; otherThread = otherNext) {
            int state = otherThread->state;
            otherNext = otherThread->linkActive.next;
            switch (state) {
            case OS_THREAD_STATE_SLEEPING:
            case OS_THREAD_STATE_READY:
                OSCancelThread(otherThread);
                break;
            }
        }
    }
    /* Clear the OS globals in low memory. */
    memset((void *)0x80000040, 0, 0x8c);
    memset((void *)0x800000D4, 0, 0x14);
    memset((void *)0x800000F4, 0, 4);
    memset((void *)0x80003000, 0, 0xc0);
    memset((void *)0x800030C8, 0, 0xc);
    memset((void *)0x800030E2, 0, 1);
    __PADDisableRecalibration(savedRecalibration);
}

/* Returns the reset code from the PI reset register, or 0x80000000 after a reboot. */
u32 OSGetResetCode(void) {
    if (OS_REBOOT_FLAG != 0) {
        return 0x80000000;
    }
    return (__PIRegs[PI_RESET_CODE_REG] & ~7) >> 3;
}
