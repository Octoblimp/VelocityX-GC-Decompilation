/* Dolphin SDK OS library: threads, run queues and the scheduler. */

#include <dolphin/os.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSMutex.h>
#include <dolphin/os/OSThread.h>

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma dont_inline on

#define OS_PRIORITY_MIN  0
#define OS_PRIORITY_MAX  31
#define OS_PRIORITY_IDLE 32 /* a suspended waiter sorts behind every real priority */

#define OS_THREAD_STATE_EXITED   0
#define OS_THREAD_STATE_READY    1
#define OS_THREAD_STATE_RUNNING  2
#define OS_THREAD_STATE_SLEEPING 4
#define OS_THREAD_STATE_MORIBUND 8

#define OS_THREAD_STACK_MAGIC 0xDEADBABE

/* Low-memory globals: the active-thread list and the current thread. */
#define OS_ACTIVE_THREAD_QUEUE ((OSThread **)0x800000DC) /* head, then tail at +4 */
#define __OSActiveThreadHead   (*(OSThread **)0x800000DC)
#define __OSActiveThreadTail   (*(OSThread **)0x800000E0)
OSThread *__OSCurrentThreadVar : 0x800000E4;

/* The run queues (one OSThreadQueue per priority) followed by the idle context at +0x720.
   dtk links the SDK's statics RunQueue/IdleContext inside OSReboot's .bss range, hence the suffix. */
extern u8 RunQueue_802EEE78[];
#define IDLE_CONTEXT_OFFSET 0x720

/* Low memory at 0x80000000, the part the thread code reaches through one base register. */
typedef struct OSLowMem {
    /* 0x00 */ u8 pad_00[0xDC];
    /* 0xDC */ OSThreadQueue activeThreadQueue; /* linked through OSThread.linkActive */
    /* 0xE4 */ OSThread *currentThread;
} OSLowMem;

/* .sbss is laid out in reverse declaration order. */
static s32 Reschedule;   /* OSDisableScheduler nesting count */
static s32 RunQueueHint; /* set when a reschedule may be needed */
static s32 RunQueueBits; /* bit (31 - priority) set while that run queue is not empty */

static void *SelectThread(s32 yield);


void OSInitThreadQueue(OSThreadQueue *queue) {
    queue->tail = 0;
    queue->head = 0;
}

OSThread *OSGetCurrentThread(void) {
    return *(OSThread **)0x800000E4;
}

/* Returns the previous nesting count. */
s32 OSDisableScheduler(void) {
    BOOL enabled;
    s32 previousCount;

    enabled = OSDisableInterrupts();
    previousCount = Reschedule++;
    OSRestoreInterrupts(enabled);
    return previousCount;
}

s32 OSEnableScheduler(void) {
    BOOL enabled;
    s32 previousCount;

    enabled = OSDisableInterrupts();
    previousCount = Reschedule--;
    OSRestoreInterrupts(enabled);
    return previousCount;
}

/* Removes a ready thread from its run queue, clearing the queue's bit once it is empty. */
static void UnsetRun(OSThread *thread) {
    OSThread *next;
    OSThreadQueue *queue;
    OSThread *prev;

    next = thread->link.next;
    queue = thread->queue;
    prev = thread->link.prev;
    if (next == NULL) {
        queue->tail = prev;
    } else {
        next->link.prev = prev;
    }
    if (prev == NULL) {
        queue->head = next;
    } else {
        prev->link.next = next;
    }
    if (queue->head == NULL) {
        RunQueueBits &= ~(1 << (0x1F - thread->priority));
    }
    thread->queue = NULL;
}

/* The base priority, raised to that of the highest-priority thread waiting on a mutex it owns. */
s32 __OSGetEffectivePriority(OSThread *thread) {
    s32 priority;
    OSMutex *mutex;

    priority = thread->base;
    mutex = thread->queueMutex.head;
    while (mutex != NULL) {
        OSThread *waiter = mutex->queue.head;
        if (waiter != NULL) {
            s32 p = waiter->priority;
            if (p < priority) {
                priority = p;
            }
        }
        mutex = mutex->link.next;
    }
    return priority;
}

/* Changes a thread's priority and re-sorts it in the queue it is in. Returns the owner of the
   mutex it waits on (whose priority the caller must update in turn), or NULL. */
static void *SetEffectivePriority(void *thread, s32 priority) {
    OSThread *t;
    OSThread *next;
    OSThreadQueue *queue;
    OSThread *cur;

    t = (OSThread *)thread;
    switch (t->state) {
    case OS_THREAD_STATE_READY:
        UnsetRun(thread);
        t->priority = priority;
        t->queue = (OSThreadQueue *)RunQueue_802EEE78 + t->priority;
        cur = t->queue->tail;
        if (cur == 0) t->queue->head = t; else cur->link.next = t;
        t->link.prev = cur; t->link.next = 0; t->queue->tail = t;
        *(volatile s32 *)&RunQueueBits |= 1u << (31 - t->priority);
        *(volatile s32 *)&RunQueueHint = 1;
        break;
    case OS_THREAD_STATE_SLEEPING:
        cur = t->link.next; next = t->link.prev;
        if (!cur) t->queue->tail = next; else cur->link.prev = next;
        if (!next) t->queue->head = cur; else next->link.next = cur;
        t->priority = priority; queue = t->queue; cur = queue->head;
        while (cur && cur->priority <= t->priority) cur = cur->link.next;
        if (!cur) { next = queue->tail; if (!next) queue->head = t; else next->link.next = t; t->link.prev = next; t->link.next = 0; t->queue->tail = t; }
        else { t->link.next = cur; next = cur->link.prev; cur->link.prev = t; t->link.prev = next; if (!next) t->queue->head = t; else next->link.next = t; }
        if (t->mutex) return t->mutex->thread;
        break;
    case OS_THREAD_STATE_RUNNING:
        RunQueueHint = 1;
        t->priority = priority;
        break;
    }
    return 0;
}

/* The scheduler: requeues the current thread if it is still running, then switches to the
   highest-priority ready thread (idling until one exists). Returns the new thread, or NULL if
   no switch happened. */
static void *SelectThread(s32 yield) {
    u8 *runQueueBase = RunQueue_802EEE78;
    OSThreadQueue *runQueues = (OSThreadQueue *)runQueueBase;
    OSContext *curCtx;
    OSThread *thread;
    OSContext *threadCtx;
    OSThread *tail, *next, *head;
    s32 prio;

    if (*(volatile s32 *)&Reschedule > 0) return 0;
    curCtx = OSGetCurrentContext();
    thread = __OSCurrentThreadVar;
    threadCtx = &thread->context;
    if (curCtx != threadCtx) return 0;
    if (thread) {
        if (thread->state == OS_THREAD_STATE_RUNNING) {
            if (!yield) {
                prio = __cntlzw(*(volatile u32 *)&RunQueueBits);
                if (thread->priority <= prio) return 0;
            }
            thread->state = OS_THREAD_STATE_READY;
            thread->queue = runQueues + thread->priority;
            tail = thread->queue->tail;
            if (!tail) thread->queue->head = thread;
            else tail->link.next = thread;
            thread->link.prev = tail;
            thread->link.next = 0;
            thread->queue->tail = thread;
            *(volatile u32 *)&RunQueueBits |= 1u << (31 - thread->priority);
            *(volatile s32 *)&RunQueueHint = 1;
        }
        /* an exception context (OS_CONTEXT_STATE_EXC) is not saved again */
        if (!(thread->context.state & 2) && OSSaveContext(threadCtx)) return 0;
    }
    __OSCurrentThreadVar = 0;
    if (*(volatile u32 *)&RunQueueBits == 0) {
        OSSetCurrentContext((OSContext *)(runQueueBase + IDLE_CONTEXT_OFFSET));
        do {
            OSEnableInterrupts();
            while (*(volatile u32 *)&RunQueueBits == 0) {}
            OSDisableInterrupts();
        } while (*(volatile u32 *)&RunQueueBits == 0);
        OSClearContext((OSContext *)(runQueueBase + IDLE_CONTEXT_OFFSET));
    }
    *(volatile s32 *)&RunQueueHint = 0;
    prio = __cntlzw(*(volatile u32 *)&RunQueueBits);
    {
        OSThreadQueue *queue = runQueues + prio;
        head = queue->head;
        next = head->link.next;
        if (!next) queue->tail = 0;
        else next->link.prev = 0;
        queue->head = next;
        if (!queue->head) *(volatile u32 *)&RunQueueBits &= ~(1u << (31 - prio));
    }
    thread = head;
    thread->queue = 0;
    thread->state = OS_THREAD_STATE_RUNNING;
    __OSCurrentThreadVar = thread;
    OSSetCurrentContext(&head->context);
    OSLoadContext(&thread->context);
    return thread;
}

/* Not pushed in the original: level 1 stays in effect for the rest of this file (and OSTime.c). */
#pragma optimization_level 1
void __OSReschedule(void) {
    if (RunQueueHint != 0) {
        SelectThread(0);
    }
}

#pragma push
#pragma optimization_level 4
/* Sets up a suspended thread with its stack and context and adds it to the active-thread list. */
BOOL OSCreateThread(OSThread *thread, void *(*func)(void *), void *param, void *stack, u32 stackSize,
                    OSPriority priority, u16 attr) {
    BOOL enabled;
    u32 sp;
    OSThread **tailPtr;
    OSThread *tail;
    OSContext *context;

    if (priority < OS_PRIORITY_MIN || priority > OS_PRIORITY_MAX) {
        return FALSE;
    }
    thread->state = OS_THREAD_STATE_READY;
    thread->attr = attr & 1; /* OS_THREAD_ATTR_DETACH; the header's 1u changes register allocation */
    thread->base = priority;
    thread->priority = priority;
    thread->suspend = 1;
    thread->val = (void *)-1;
    context = &thread->context;
    thread->mutex = 0;
    thread->queueJoin.tail = 0;
    thread->queueJoin.head = 0;
    thread->queueMutex.tail = 0;
    thread->queueMutex.head = 0;
    /* An 8-byte zeroed frame terminates stack walks. */
    sp = (u32)stack;
    sp &= ~7;
    sp -= 8;
    ((u32 *)sp)[0] = 0;
    ((u32 *)sp)[1] = 0;
    OSInitContext(context, (u32)func, sp);
    thread->context.lr = (u32)OSExitThread; /* returning from func exits the thread */
    thread->context.gpr[3] = (u32)param;
    thread->stackBase = stack;
    thread->stackEnd = (u32 *)((u8 *)stack - stackSize);
    *thread->stackEnd = OS_THREAD_STACK_MAGIC;
    enabled = OSDisableInterrupts();
    tailPtr = OS_ACTIVE_THREAD_QUEUE;
    tail = *++tailPtr;
    if (tail == NULL) {
        *OS_ACTIVE_THREAD_QUEUE = thread;
    } else {
        tail->linkActive.next = thread;
    }
    thread->linkActive.prev = tail;
    thread->linkActive.next = NULL;
    *tailPtr = thread;
    OSRestoreInterrupts(enabled);
    return TRUE;
}
#pragma pop

void OSExitThread(void *val) {
    OSLowMem *os;
    OSThread *thread;
    s32 enabled;
    OSThread *next;
    OSThread *prev;

    enabled = OSDisableInterrupts();
    os = (OSLowMem *)0x80000000;
    thread = os->currentThread;
    OSClearContext(&thread->context);
    if (thread->attr & OS_THREAD_ATTR_DETACH) {
        /* A detached thread leaves the active-thread list right away. */
        next = thread->linkActive.next;
        prev = thread->linkActive.prev;
        if (next == NULL) {
            os->activeThreadQueue.tail = prev;
        } else {
            next->linkActive.prev = prev;
        }
        if (prev == NULL) {
            __OSActiveThreadHead = next;
        } else {
            prev->linkActive.next = next;
        }
        thread->state = OS_THREAD_STATE_EXITED;
    } else {
        thread->state = OS_THREAD_STATE_MORIBUND;
    }
    thread->val = val;
    __OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->queueJoin);
    RunQueueHint = 1;
    if (RunQueueHint != 0) { /* __OSReschedule, inlined */
        SelectThread(0);
    }
    OSRestoreInterrupts(enabled);
}

/* Takes a thread out of whatever queue it is in, releases its mutexes, wakes its joiners and marks
   it exited (detached) or moribund. */
void OSCancelThread(OSThread *thread) {
    s32 enabled;
    s32 priority;
    OSThread *next;
    OSThread *prev;
    OSThread *owner;
    OSMutex *mutex;

    enabled = OSDisableInterrupts();
    switch (thread->state) {
    case OS_THREAD_STATE_READY:
        if (thread->suspend <= 0) {
            UnsetRun(thread);
        }
        goto finish;
    case OS_THREAD_STATE_RUNNING:
        RunQueueHint = 1;
        goto finish;
    case OS_THREAD_STATE_SLEEPING:
        next = thread->link.next;
        prev = thread->link.prev;
        if (next == NULL) {
            thread->queue->tail = prev;
        } else {
            next->link.prev = prev;
        }
        if (prev == NULL) {
            thread->queue->head = next;
        } else {
            prev->link.next = next;
        }
        thread->queue = NULL;
        if (thread->suspend <= 0) {
            mutex = thread->mutex;
            if (mutex != NULL) {
                /* The owner of the mutex it waited on may now drop back to a lower priority. */
                owner = mutex->thread;
            updateOwner:
                if (owner->suspend <= 0) {
                    priority = __OSGetEffectivePriority(owner);
                    if (owner->priority != priority) {
                        owner = (OSThread *)SetEffectivePriority(owner, priority);
                        if (owner != NULL) {
                            goto updateOwner;
                        }
                    }
                }
            }
        }
        goto finish;
    default:
    case 3:
        OSRestoreInterrupts(enabled);
        return;
    }
finish:
    OSClearContext(&thread->context);
    if (thread->attr & OS_THREAD_ATTR_DETACH) {
        next = thread->linkActive.next;
        prev = thread->linkActive.prev;
        if (next == NULL) {
            __OSActiveThreadTail = prev;
        } else {
            next->linkActive.prev = prev;
        }
        if (prev == NULL) {
            __OSActiveThreadHead = next;
        } else {
            prev->linkActive.next = next;
        }
        thread->state = OS_THREAD_STATE_EXITED;
    } else {
        thread->state = OS_THREAD_STATE_MORIBUND;
    }
    __OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->queueJoin);
    if (RunQueueHint != 0) {
        SelectThread(0);
    }
    OSRestoreInterrupts(enabled);
}

/* Decrements the suspend count; at zero the thread goes back into its run or wait queue with its
   effective priority. Returns the previous count. */
s32 OSResumeThread(OSThread *thread) {
    OSThread *t = thread;
    OSThreadQueue *runq;
    s32 priority, previous, level;
    /* p also walks the mutex lists (cast at those uses): a separate OSMutex cursor changes register allocation */
    OSThread *p, *node;

    level = OSDisableInterrupts();
    previous = t->suspend;
    t->suspend = previous - 1;
    if (t->suspend < 0) {
        t->suspend = 0;
    } else if (t->suspend == 0) {
        switch (t->state) {
        case OS_THREAD_STATE_READY:
            /* __OSGetEffectivePriority, inlined */
            priority = t->base;
            p = (OSThread *)t->queueMutex.head;
            while (p) { node = ((OSMutex *)p)->queue.head; if (node && node->priority < priority) priority = node->priority; p = (OSThread *)((OSMutex *)p)->link.next; }
            t->priority = priority;
            t->queue = (OSThreadQueue *)RunQueue_802EEE78 + t->priority;
            runq = t->queue;
            p = runq->tail;
            if (!p) runq->head = t; else p->link.next = t;
            t->link.prev = p; t->link.next = 0; t->queue->tail = t;
            RunQueueBits |= 1 << (31 - t->priority); RunQueueHint = 1;
            break;
        case OS_THREAD_STATE_SLEEPING:
            p = t->link.next; node = t->link.prev;
            if (!p) t->queue->tail = node; else p->link.prev = node;
            if (!node) t->queue->head = p; else node->link.next = p;
            priority = t->base;
            p = (OSThread *)t->queueMutex.head;
            while (p) { node = ((OSMutex *)p)->queue.head; if (node && node->priority < priority) priority = node->priority; p = (OSThread *)((OSMutex *)p)->link.next; }
            t->priority = priority; runq = t->queue; p = runq->head;
            while (p && p->priority <= t->priority) p = p->link.next;
            if (!p) { node = runq->tail; if (!node) runq->head = t; else node->link.next = t; t->link.prev = node; t->link.next = 0; t->queue->tail = t; }
            else { t->link.next = p; node = p->link.prev; p->link.prev = t; t->link.prev = node; if (!node) t->queue->head = t; else node->link.next = t; }
            p = (OSThread *)t->mutex;
            if (p) { p = ((OSMutex *)p)->thread; while (p && p->suspend <= 0 && p->priority != __OSGetEffectivePriority(p)) p = (OSThread *)SetEffectivePriority(p, __OSGetEffectivePriority(p)); }
            break;
        }
        if (RunQueueHint) SelectThread(0);
    }
    OSRestoreInterrupts(level);
    return previous;
}

/* Increments the suspend count; on the first suspend, takes the thread out of its run queue (or
   moves it to the back of its wait queue) and reschedules. Returns the previous count. */
s32 OSSuspendThread(OSThread *thread) {
    OSMutex *mutex;
    OSThread *last;
    OSThread *next;
    OSThread *prev;
    OSThreadQueue *queue;
    s32 enabled;
    s32 count;
    s32 priority;

    enabled = OSDisableInterrupts();
    if ((count = thread->suspend++) == 0) {
        switch (thread->state) {
        case 3:
            break;
        case OS_THREAD_STATE_RUNNING:
            thread->state = RunQueueHint = OS_THREAD_STATE_READY;
            break;
        case OS_THREAD_STATE_READY:
            UnsetRun(thread);
            break;
        case OS_THREAD_STATE_SLEEPING:
            next = thread->link.next;
            prev = thread->link.prev;
            if (next == NULL) {
                thread->queue->tail = prev;
            } else {
                next->link.prev = prev;
            }
            if (prev == NULL) {
                thread->queue->head = next;
            } else {
                prev->link.next = next;
            }
            thread->priority = OS_PRIORITY_IDLE;
            queue = thread->queue;
            last = queue->tail;
            if (last == NULL) {
                queue->head = thread;
            } else {
                last->link.next = thread;
            }
            thread->link.prev = last;
            thread->link.next = NULL;
            thread->queue->tail = thread;
            mutex = thread->mutex;
            if (mutex != NULL) {
                thread = mutex->thread;
                do {
                    if (thread->suspend > 0) {
                        break;
                    }
                    priority = __OSGetEffectivePriority(thread);
                    if (thread->priority == priority) {
                        break;
                    }
                    thread = (OSThread *)SetEffectivePriority(thread, priority);
                } while (thread != NULL);
            }
            break;
        }
        if (RunQueueHint != 0) {
            SelectThread(0);
        }
    }
    OSRestoreInterrupts(enabled);
    return count;
}

/* Puts the running thread to sleep on a wait queue, in priority order. */
void OSSleepThread(OSThreadQueue *queue) {
    s32 enabled;
    OSThread *current;
    OSThread *next;
    OSThread *prev;

    enabled = OSDisableInterrupts();
    current = __OSCurrentThreadVar;
    current->state = OS_THREAD_STATE_SLEEPING;
    current->queue = queue;
    for (next = queue->head; next != NULL && next->priority <= current->priority; next = next->link.next) {
    }
    if (next == NULL) {
        prev = queue->tail;
        if (prev == NULL) {
            queue->head = current;
        } else {
            prev->link.next = current;
        }
        current->link.prev = prev;
        current->link.next = NULL;
        queue->tail = current;
    } else {
        current->link.next = next;
        prev = next->link.prev;
        next->link.prev = current;
        current->link.prev = prev;
        if (prev == NULL) {
            queue->head = current;
        } else {
            prev->link.next = current;
        }
    }
    RunQueueHint = 1;
    if (RunQueueHint != 0) {
        SelectThread(0);
    }
    OSRestoreInterrupts(enabled);
}

/* Makes every thread waiting on the queue ready again. */
void OSWakeupThread(OSThreadQueue *queue) {
    s32 enabled;
    OSThread *t;
    OSThread *next;
    OSThreadQueue *runq;
    OSThread *prev;

    enabled = OSDisableInterrupts();
    for (; (t = queue->head) != NULL;) {
        next = t->link.next;
        if (next == NULL) {
            queue->tail = NULL;
        } else {
            next->link.prev = NULL;
        }
        queue->head = next;
        t->state = OS_THREAD_STATE_READY;
        if (t->suspend <= 0) {
            runq = (OSThreadQueue *)RunQueue_802EEE78 + t->priority;
            t->queue = runq;
            runq = t->queue;
            prev = runq->tail;
            if (prev == NULL) {
                runq->head = t;
            } else {
                prev->link.next = t;
            }
            t->link.prev = prev;
            t->link.next = NULL;
            t->queue->tail = t;
            RunQueueBits |= 1 << (31 - t->priority);
            RunQueueHint = 1;
        }
    }
    if (RunQueueHint != 0) {
        SelectThread(0);
    }
    OSRestoreInterrupts(enabled);
}
