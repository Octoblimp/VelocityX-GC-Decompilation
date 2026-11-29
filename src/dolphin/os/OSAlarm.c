/* Dolphin SDK OS library: alarms, a time-sorted queue serviced by the decrementer exception. */

#include <dolphin/os.h>
#include <dolphin/os/OSAlarm.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSException.h>
#include <dolphin/base/PPCArch.h>

typedef struct OSAlarmQueue {
    OSAlarm *head;
    OSAlarm *tail;
} OSAlarmQueue;

static OSAlarmQueue AlarmQueue;

s32 OSDisableScheduler(void);
s32 OSEnableScheduler(void);
void __OSReschedule(void);

static void DecrementerExceptionHandler(__OSException exception, OSContext *context);

/* Programs the decrementer to go off when the alarm is due (clamped to the decrementer's range). */
static inline void SetTimer(OSAlarm *alarm) {
    OSTime delta;

    delta = alarm->fire - __OSGetSystemTime();
    if (delta < 0) {
        PPCMtdec(0);
    } else if (delta < 0x80000000) {
        PPCMtdec((u32)delta);
    } else {
        PPCMtdec(0x7fffffff);
    }
}

void OSInitAlarm(void) {
    if (__OSGetExceptionHandler(__OS_EXCEPTION_DECREMENTER) != DecrementerExceptionHandler) {
        AlarmQueue.head = AlarmQueue.tail = NULL;
        __OSSetExceptionHandler(__OS_EXCEPTION_DECREMENTER, DecrementerExceptionHandler);
    }
}

void OSCreateAlarm(OSAlarm *alarm) {
    alarm->handler = NULL;
}

/* Links the alarm into the queue, sorted by fire time. A periodic alarm (fire == 0) is moved to its
   next period boundary after now. A new head reprograms the decrementer. */
static void InsertAlarm(OSAlarm *alarm, OSTime fire, OSAlarmHandler handler) {
    OSAlarm *next;
    OSAlarm *prev;
    OSTime delta;

    if (0 < alarm->period) {
        OSTime time = __OSGetSystemTime();
        fire = alarm->start;
        if (alarm->start < time) {
            fire += alarm->period * ((time - alarm->start) / alarm->period + 1);
        }
    }
    alarm->handler = handler;
    alarm->fire = fire;
    for (next = AlarmQueue.head; next; next = next->next) {
        if (next->fire <= fire) {
            continue;
        }
        alarm->prev = next->prev;
        next->prev = alarm;
        alarm->next = next;
        prev = alarm->prev;
        if (prev) {
            prev->next = alarm;
        } else {
            AlarmQueue.head = alarm;
            delta = alarm->fire - __OSGetSystemTime();
            if (delta < 0) {
                PPCMtdec(0);
            } else if (delta < 0x80000000) {
                PPCMtdec((u32)delta);
            } else {
                PPCMtdec(0x7FFFFFFF);
            }
        }
        return;
    }
    alarm->next = NULL;
    prev = AlarmQueue.tail;
    AlarmQueue.tail = alarm;
    alarm->prev = prev;
    if (prev) {
        prev->next = alarm;
    } else {
        AlarmQueue.head = AlarmQueue.tail = alarm;
        delta = alarm->fire - __OSGetSystemTime();
        if (delta < 0) {
            PPCMtdec(0);
        } else if (delta < 0x80000000) {
            PPCMtdec((u32)delta);
        } else {
            PPCMtdec(0x7FFFFFFF);
        }
    }
}

/* Arms a one-shot alarm that calls `handler` `tick` time-base ticks from now. */
void OSSetAlarm(OSAlarm *alarm, OSTime tick, OSAlarmHandler handler) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    alarm->period = 0;
    InsertAlarm(alarm, tick + __OSGetSystemTime(), handler);
    OSRestoreInterrupts(enabled);
}

/* Unlinks a queued alarm; if it was the head, the decrementer is reprogrammed for the next one. */
void OSCancelAlarm(OSAlarm *alarm) {
    BOOL enabled;
    OSAlarm *next;
    OSAlarm *prev;
    OSTime delta;

    enabled = OSDisableInterrupts();
    if (alarm->handler == NULL) {
        OSRestoreInterrupts(enabled);
        return;
    }
    next = alarm->next;
    if (next == NULL) {
        AlarmQueue.tail = alarm->prev;
    } else {
        next->prev = alarm->prev;
    }
    prev = alarm->prev;
    if (prev != NULL) {
        prev->next = next;
    } else {
        AlarmQueue.head = next;
        if (next != NULL) {
            delta = (u64)next->fire - __OSGetSystemTime(); /* unsigned subtract: sets the register allocation */
            if (delta < 0) {
                PPCMtdec(0);
            } else if (delta < 0x80000000) {
                PPCMtdec((u32)delta);
            } else {
                PPCMtdec(0x7FFFFFFF);
            }
        }
    }
    alarm->handler = NULL;
    OSRestoreInterrupts(enabled);
}

/* Fires the head alarm if it is due (re-queueing periodic ones), running its handler on a scratch
   context, then reschedules and resumes the interrupted context. Never returns. */
static void DecrementerExceptionCallback(__OSException exception, OSContext *context) {
    OSAlarm *alarm;
    OSAlarm *next;
    OSAlarmHandler handler;
    OSTime time;
    OSContext exceptionContext;

    time = __OSGetSystemTime();
    alarm = AlarmQueue.head;
    if (alarm == NULL) {
        OSLoadContext(context);
    }
    if (time < alarm->fire) {
        SetTimer(alarm);
        OSLoadContext(context);
    }
    next = alarm->next;
    AlarmQueue.head = next;
    if (next == NULL) {
        AlarmQueue.tail = NULL;
    } else {
        next->prev = NULL;
    }
    handler = alarm->handler;
    alarm->handler = NULL;
    if (0 < alarm->period) {
        InsertAlarm(alarm, 0, handler);
    }
    if (AlarmQueue.head != NULL) {
        SetTimer(AlarmQueue.head);
    }
    OSDisableScheduler();
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(&exceptionContext);
    handler(alarm, context);
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(context);
    OSEnableScheduler();
    __OSReschedule();
    OSLoadContext(context);
}

/* Saves the registers the exception vector left alone, then runs the callback on this stack. */
static asm void DecrementerExceptionHandler(register __OSException exception, register OSContext *context) {
    nofralloc
    stw r0, 0(context)
    stw r1, 4(context)
    stw r2, 8(context)
    stmw r6, 24(context)
    mfspr r0, GQR1
    stw r0, 0x1A8(context)
    mfspr r0, GQR2
    stw r0, 0x1AC(context)
    mfspr r0, GQR3
    stw r0, 0x1B0(context)
    mfspr r0, GQR4
    stw r0, 0x1B4(context)
    mfspr r0, GQR5
    stw r0, 0x1B8(context)
    mfspr r0, GQR6
    stw r0, 0x1BC(context)
    mfspr r0, GQR7
    stw r0, 0x1C0(context)
    stwu r1, -8(r1)
    b DecrementerExceptionCallback
}
