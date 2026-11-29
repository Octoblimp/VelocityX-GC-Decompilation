/* Dolphin SDK DSP library: mailbox access, init/reset and task queueing. */

#include "common.h"

void __DSP_debug_printf(const char *fmt, ...);
extern u8 s_DSPInitBuildDateFmt[];
extern s32 __DSP_tmp_task;
extern void __DSPHandler(s16, void *);
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(s32);
void *DSPAddTask(void *);
void DSPInit(void);
s32 DSPCheckInit(void);
extern u8 task[16488];
typedef struct ListItem {
    s32 state;
    s32 priority;
    s32 flags;
    u8 unkC[0x28 - 0x0C];
    void (*unk28)();
    void (*unk2C)();
    void (*unk30)();
    void (*unk34)();
    struct ListItem *next;
    struct ListItem *prev;
} ListItem;
void __DSP_boot_task(ListItem *);
void __DSP_insert_task(ListItem *);
extern ListItem *__DSP_first_task;
extern ListItem *__DSP_curr_task;
extern ListItem *__DSP_last_task;
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
extern s32 __DSP_init_flag;
s32 DSPCheckMailToDSP(void);
void DSPSendMailToDSP(u32);
void DSPHalt();
s32 DSPGetDMAStatus(void);
void DSPReset();
s32 DSPCheckMailFromDSP(void);
u32 DSPReadMailFromDSP(void);

/* Returns nonzero while the CPU->DSP mailbox still holds unread mail (bit 15 of the DSP mailbox register). */
s32 DSPCheckMailToDSP(void) {
    return ((u16) *(u16 *)0xCC005000 >> 0xFU) & 1;
}

/* Returns 1 if the DSP has mail for the CPU (bit 15 of the DSP-to-CPU mailbox high register at 0xCC005004). */
s32 DSPCheckMailFromDSP(void) {
    return ((u16) *(u16 *)0xCC005004 >> 0xFU) & 1;
}

extern volatile u16 __DSPRegs[];
/* Reads the 32-bit mailbox from the DSP (high half in register 2, low half in register 3). */
u32 DSPReadMailFromDSP(void) {
    return ((u32)__DSPRegs[2] << 16) | __DSPRegs[3];
}

void DSPSendMailToDSP(u32 mail) {
    volatile u16 *hw = (volatile u16 *)0xCC005000;
    u16 lo = mail;
    hw[0] = mail >> 16;
    hw[1] = lo;
}
void DSPInit(void) {
    s32 level;
    __DSP_debug_printf((const char *)s_DSPInitBuildDateFmt, s_DSPInitBuildDateFmt + 0x20, s_DSPInitBuildDateFmt + 0x2C);
    if (__DSP_init_flag != 1) {
        level = OSDisableInterrupts();
        __OSSetInterruptHandler(7, (void *)__DSPHandler);
        __OSUnmaskInterrupts(0x1000000);
        *(volatile u16 *)0xCC00500A = (*(volatile u16 *)0xCC00500A & ~0xA8) | 0x800;
        *(volatile u16 *)0xCC00500A &= ~0xAC;
        __DSP_tmp_task = 0;
        __DSP_curr_task = 0;
        __DSP_last_task = 0;
        __DSP_first_task = 0;
        __DSP_init_flag = 1;
        OSRestoreInterrupts(level);
    }
}

/* Returns nonzero once the DSP library has been initialised. */
s32 DSPCheckInit(void) {
    return __DSP_init_flag;
}

void DSPReset(void) {
    s32 level = OSDisableInterrupts();
    volatile u16 *regs = (volatile u16 *)0xCC005000;
    regs[5] = (regs[5] & ~0xA8) | 0x801;
    __DSP_init_flag = 0;
    OSRestoreInterrupts(level);
}

void DSPHalt(void) {
    s32 level;
    volatile u16 *hw;
    u16 v;
    level = OSDisableInterrupts();
    hw = (volatile u16 *)0xCC005000;
    v = hw[5];
    v = (v & ~0xA8) | 4;
    hw[5] = v;
    OSRestoreInterrupts(level);
}

/* Returns nonzero while a DSP DMA transfer is in progress (DSP control/status register, bit 9). */
s32 DSPGetDMAStatus(void) {
    return *(u16 *)0xCC00500A & 0x200;
}

/* Inserts a DSP task into the priority list, marks it pending and boots it if it became the first task. */
void *DSPAddTask(void *taskPtr) {
    BOOL level;
    ListItem *task = (ListItem *)taskPtr;

    level = OSDisableInterrupts();
    __DSP_insert_task(task);
    task->state = 0;
    task->flags = 1;
    OSRestoreInterrupts(level);
    if (task == __DSP_first_task) {
        __DSP_boot_task(task);
    }
    return taskPtr;
}
