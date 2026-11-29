/* Dolphin SDK DSP library: the task list, task switching and booting. */

#include "common.h"

void __DSP_debug_printf(const char *fmt, ...);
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
void __DSP_exec_task(u8 *curr, u8 *next);
void __DSP_remove_task(ListItem *task);
extern ListItem *__DSP_first_task;
extern ListItem *__DSP_curr_task;
extern ListItem *__DSP_last_task;
s32 DSPCheckMailToDSP(void);
void DSPSendMailToDSP(u32);

typedef struct DSPTaskInfo {
    u32 state;
    u32 priority;
    u32 flags;
    u32 iramMmemAddr;
    u32 iramLength;
    u32 iramAddr;
    u32 dramMmemAddr;
    u32 dramLength;
    u32 dramAddr;
    u16 initVector;
    u16 resumeVector;
} DSPTaskInfo;

/* Sends the DSP mailbox handshake that switches from task `curr` (saved context, or zeros if none) to `next`:
   next's IRAM info, then its init vector (fresh start) or resume vector plus DRAM info (resume). */
void __DSP_exec_task(u8 *curr, u8 *next) {
    DSPTaskInfo *currTask = (DSPTaskInfo *)curr;
    DSPTaskInfo *nextTask = (DSPTaskInfo *)next;
    if (currTask != NULL) {
        DSPSendMailToDSP(currTask->dramMmemAddr);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(currTask->dramLength);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(currTask->dramAddr);
        while ((u32)DSPCheckMailToDSP() != 0) {}
    } else {
        DSPSendMailToDSP(0);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(0);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(0);
        while ((u32)DSPCheckMailToDSP() != 0) {}
    }
    DSPSendMailToDSP(nextTask->iramMmemAddr);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(nextTask->iramLength);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(nextTask->iramAddr);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    if (nextTask->state == 0) {
        DSPSendMailToDSP(nextTask->initVector);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(0);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(0);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(0);
        while ((u32)DSPCheckMailToDSP() != 0) {}
    } else {
        DSPSendMailToDSP(nextTask->resumeVector);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(nextTask->dramMmemAddr);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(nextTask->dramLength);
        while ((u32)DSPCheckMailToDSP() != 0) {}
        DSPSendMailToDSP(nextTask->dramAddr);
        while ((u32)DSPCheckMailToDSP() != 0) {}
    }
}

s32 DSPCheckMailFromDSP(void);
u32 DSPReadMailFromDSP(void);
/* Leading part of the DSP task control block used when booting a DSP task. */
typedef struct DSPBootTask {
    u8 pad00[0xC];
    u32 iramMmemAddr;
    u32 iramLength;
    u32 iramDspAddr;
    u8 pad18[4];
    u32 dramMmemAddr;
    u8 pad20[4];
    u16 startVector;
} DSPBootTask;
/* Boots a DSP task: sends the IRAM/DRAM load parameters and start vector to
 * the DSP over the mailbox handshake, then logs them. */
void __DSP_boot_task(ListItem *arg) {
    DSPBootTask *task = (DSPBootTask *)arg;
    volatile u32 mail;
    while ((u32)DSPCheckMailFromDSP() == 0) {}
    mail = DSPReadMailFromDSP();
    DSPSendMailToDSP(0x80F3A001);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(task->iramMmemAddr);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(0x80F3C002);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP((u16)task->iramDspAddr);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(0x80F3A002);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(task->iramLength);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(0x80F3B002);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(0);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(0x80F3D001);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(task->startVector);
    while ((u32)DSPCheckMailToDSP() != 0) {}
    __DSP_debug_printf("DSP is booting task: 0x%08X\n", task);
    __DSP_debug_printf("__DSP_boot_task()  : IRAM MMEM ADDR: 0x%08X\n", task->iramMmemAddr);
    __DSP_debug_printf("__DSP_boot_task()  : IRAM DSP ADDR : 0x%08X\n", task->iramDspAddr);
    __DSP_debug_printf("__DSP_boot_task()  : IRAM LENGTH   : 0x%08X\n", task->iramLength);
    __DSP_debug_printf("__DSP_boot_task()  : DRAM MMEM ADDR: 0x%08X\n", task->dramMmemAddr);
    __DSP_debug_printf("__DSP_boot_task()  : Start Vector  : 0x%08X\n", task->startVector);
}

/* Inserts a DSP task into the priority-ordered task list (lower priority value first). */
void __DSP_insert_task(ListItem *task) {
    ListItem *prev;
    ListItem *cur;

    if (__DSP_first_task == NULL) {
        __DSP_curr_task = task;
        __DSP_last_task = task;
        __DSP_first_task = task;
        task->prev = NULL;
        task->next = NULL;
        return;
    }
    cur = __DSP_first_task;
    while (cur != NULL) {
        if ((u32)task->priority < (u32)cur->priority) {
            task->prev = cur->prev;
            cur->prev = task;
            task->next = cur;
            prev = task->prev;
            if (prev == NULL) {
                __DSP_first_task = task;
            } else {
                prev->next = task;
            }
            break;
        }
        cur = cur->next;
    }
    if (cur != NULL) {
        return;
    }
    __DSP_last_task->next = task;
    task->next = NULL;
    task->prev = __DSP_last_task;
    __DSP_last_task = task;
}

/* Unlinks a DSP task from the task list and marks it finished, updating the first/last/current task pointers. */
void __DSP_remove_task(ListItem *task) {
    task->flags = 0;
    task->state = 3;
    if (__DSP_first_task == task) {
        if (task->next != NULL) {
            __DSP_first_task = task->next;
            task->next->prev = NULL;
            return;
        }
        __DSP_curr_task = NULL;
        __DSP_last_task = NULL;
        __DSP_first_task = NULL;
        return;
    }
    if (__DSP_last_task == task) {
        __DSP_last_task = task->prev;
        task->prev->next = NULL;
        __DSP_curr_task = __DSP_first_task;
        return;
    }
    __DSP_curr_task = task->next;
    task->prev->next = task->next;
    task->next->prev = task->prev;
}
