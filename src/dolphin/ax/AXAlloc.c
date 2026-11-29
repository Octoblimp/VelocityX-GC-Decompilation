/* Dolphin SDK AX library: voice allocation and the priority stacks. */

#include "common.h"
#include <dolphin/ax.h>

void OSRestoreInterrupts();
BOOL OSDisableInterrupts(void);
extern s32 __AXStackHead[32];
void __AXAllocInit(void);
void *__AXPopCallbackStack(void);
void __AXRemoveFromStack(void *);
void __AXPushFreeStack(void *);
s32 ARRegisterDMACallback(void (*)(void));
s32 ARRegisterDMACallback(void (*callback)(void));
void __AXAllocQuit(void);

/* Returns the head of the AX voice stack for priority level `priority`. */
s32 __AXGetStackHead(s32 priority) {
    return __AXStackHead[priority];
}

/* Runs the callback of every active voice on the callback stack, then removes each from its stack and returns it to the free stack. */
void __AXServiceCallbackStack(void) {
    AXVPB *voice = __AXPopCallbackStack();
    while (voice != 0) {
        if (voice->priority != 0) {
            if (voice->callback != 0) {
                voice->callback(voice);
            }
            __AXRemoveFromStack(voice);
            __AXPushFreeStack((s32 *)voice);
        }
        voice = __AXPopCallbackStack();
    }
}

void __AXAllocInit(void) {
    extern void *__AXCallbackStack;
    extern u32 __AXStackTail[];
    s32 i;
    u32 *pB;
    u32 *pA;

    __AXCallbackStack = (void *)0;
    pA = __AXStackTail;
    pB = (u32 *)&__AXStackHead[0];
    for (i = 0; i < 2; i++) {
        pA[0] = 0; pB[0] = 0;
        pA[1] = 0; pB[1] = 0;
        pA[2] = 0; pB[2] = 0;
        pA[3] = 0; pB[3] = 0;
        pA[4] = 0; pB[4] = 0;
        pA[5] = 0; pB[5] = 0;
        pA[6] = 0; pB[6] = 0;
        pA[7] = 0; pB[7] = 0;
        pA[8] = 0; pB[8] = 0;
        pA[9] = 0; pB[9] = 0;
        pA[10] = 0; pB[10] = 0;
        pA[11] = 0; pB[11] = 0;
        pA[12] = 0; pB[12] = 0;
        pA[13] = 0; pB[13] = 0;
        pA[14] = 0; pB[14] = 0;
        pA[15] = 0; pB[15] = 0;
        pA += 16;
        pB += 16;
    }
}

void __AXAllocQuit(void) {
    extern void *__AXCallbackStack;
    extern s32 __AXStackTail[32];
    s32 i;
    register s32 *pB;
    register s32 *pA;

    __AXCallbackStack = 0;
    pA = __AXStackTail;
    pB = __AXStackHead;
    for (i = 0; i < 2; i++) {
        pA[0] = 0; pB[0] = 0;
        pA[1] = 0; pB[1] = 0;
        pA[2] = 0; pB[2] = 0;
        pA[3] = 0; pB[3] = 0;
        pA[4] = 0; pB[4] = 0;
        pA[5] = 0; pB[5] = 0;
        pA[6] = 0; pB[6] = 0;
        pA[7] = 0; pB[7] = 0;
        pA[8] = 0; pB[8] = 0;
        pA[9] = 0; pB[9] = 0;
        pA[10] = 0; pB[10] = 0;
        pA[11] = 0; pB[11] = 0;
        pA[12] = 0; pB[12] = 0;
        pA[13] = 0; pB[13] = 0;
        pA[14] = 0; pB[14] = 0;
        pA[15] = 0; pB[15] = 0;
        pA += 16;
        pB += 16;
    }
}

/* Pushes a freed AX voice onto the free stack (priority 0): links it to the old head, makes it the new head, and clears its priority. */
void __AXPushFreeStack(void *voice) {
    AXVPB *freeVoice = voice;
    s32 *stackHead = &__AXStackHead[0];
    s32 oldHead = *stackHead;
    *(s32 *)freeVoice = oldHead;
    *stackHead = (s32)freeVoice;
    freeVoice->priority = 0;
}


/* Pushes a node onto the head of the AX callback stack. */
void __AXPushCallbackStack(AXVPB *node) {
    extern AXVPB *__AXCallbackStack;
    node->next1 = __AXCallbackStack;
    __AXCallbackStack = node;
}

/* Pops the top entry off the AX callback stack and returns it, or NULL if empty. */
void *__AXPopCallbackStack(void) {
    extern AXVPB *__AXCallbackStack;
    AXVPB *top;
    top = __AXCallbackStack;
    if (top != 0) {
        __AXCallbackStack = top->next1;
    }
    return top;
}

/* Unlinks a voice from its priority stack's doubly linked list, fixing up the stack's head/tail. */
void __AXRemoveFromStack(void *voice) {
    extern s32 __AXStackTail[32];
    AXVPB *v = voice;
    AXVPB **head = (AXVPB **)&__AXStackHead[v->priority];
    AXVPB **tail = (AXVPB **)&__AXStackTail[v->priority];
    AXVPB *next;
    AXVPB *prev;
    if (*head == *tail) {
        *tail = 0;
        *head = 0;
        return;
    }
    if (v == *head) {
        *head = v->next;
        (*head)->prev = 0;
        return;
    }
    if (v == *tail) {
        *tail = v->prev;
        (*tail)->next = 0;
        return;
    }
    prev = v->prev;
    next = v->next;
    prev->next = next;
    next->prev = prev;
}

/* Returns an AX voice to the free list (stack 0): removes it from its priority stack and resets its parameter block. */
void AXFreeVoice(void *voice) {
    BOOL enable;
    AXVPB **freeHead;

    enable = OSDisableInterrupts();
    __AXRemoveFromStack(voice);
    if (((AXVPB *)voice)->pb.state == 1) {
        ((AXVPB *)voice)->depop = 1;
    }
    __AXSetPBDefault(voice);
    freeHead = (AXVPB **)__AXStackHead;
    ((AXVPB *)voice)->next = *freeHead;
    *freeHead = (AXVPB *)voice;
    ((AXVPB *)voice)->priority = 0;
    OSRestoreInterrupts(enable);
}

static inline s32 *__AXPopFreeStack(void) {
    s32 *p = (s32 *)__AXStackHead[0];
    if (p != NULL) {
        __AXStackHead[0] = *p;
    }
    return p;
}

static inline s32 *__AXPopFreeStackFrom(s32 **stack) {
    s32 *p = stack[0];
    if (p != NULL) {
        stack[0] = (s32 *)*p;
    }
    return p;
}

static inline s32 *__AXPopStackBottom(s32 **tail, s32 **head) {
    s32 *p = NULL;
    if (*head != NULL) {
        if (*head == *tail) {
            p = *head;
            *tail = NULL;
            *head = NULL;
        } else if (*tail != NULL) {
            p = *tail;
            *tail = (s32 *)p[1];
            **tail = 0;
        }
    }
    return p;
}

static inline s32 *__AXPopStackFromBottom(u32 priority) {
    extern s32 *__AXStackTail[32];
    s32 **head = (s32 **)__AXStackHead;
    s32 *p = NULL;
    if (head[priority] != NULL) {
        if (head[priority] == __AXStackTail[priority]) {
            p = head[priority];
            __AXStackTail[priority] = NULL;
            head[priority] = NULL;
        } else if (__AXStackTail[priority] != NULL) {
            p = __AXStackTail[priority];
            __AXStackTail[priority] = (s32 *)p[1];
            *__AXStackTail[priority] = 0;
        }
    }
    return p;
}

void *AXAcquireVoice(u32 priority, s32 callback, s32 userContext) {
    s32 *stack;
    BOOL enabled;
    void *voice;
    s32 **head;
    s32 **tail;
    s32 *candidate;
    u32 i;
    s32 *popped;

    stack = __AXStackHead;
    enabled = OSDisableInterrupts();
    popped = (s32 *)stack[0];
    if (popped != NULL) stack[0] = *popped;
    voice = popped;
    if (popped == NULL) {
        head = (s32 **)(stack + 1);
        tail = (s32 **)(stack + 33);
        for (i = 1; i < priority; i++, head++, tail++) {
            candidate = *head;
            voice = NULL;
            if (candidate != NULL) {
                if (candidate == *tail) { *tail = NULL; voice = candidate; *head = NULL; }
                else if (*tail != NULL) { voice = *tail; *tail = (s32 *)*((s32 *)voice + 1); *((s32 *)*tail) = 0; }
            }
            if (voice != NULL) {
                if (((AXVPB *)voice)->pb.state == 1) ((AXVPB *)voice)->depop = 1;
                if (((AXVPB *)voice)->callback != NULL) ((AXVPB *)voice)->callback(voice);
                break;
            }
        }
    }
    if (voice != NULL) {
        head = (s32 **)(stack + priority);
        *(s32 *)voice = (s32)*head;
        *((s32 *)voice + 1) = 0;
        if (*(s32 *)voice != 0) { **head = (s32)voice; *head = (s32 *)voice; }
        else { ((s32 **)(stack + 32))[priority] = (s32 *)voice; *head = (s32 *)voice; }
        ((AXVPB *)voice)->priority = priority;
        ((AXVPB *)voice)->callback = (void (*)(void *))callback;
        ((AXVPB *)voice)->userContext = userContext;
        __AXSetPBDefault(voice);
    }
    OSRestoreInterrupts(enabled);
    return voice;
}

/* Moves a voice to the top of the priority stack `priority` (links it as the new head). */
void AXSetVoicePriority(void *voice, s32 priority) {
    extern u32 __AXStackTail[];
    BOOL enabled;
    s32 *head;

    enabled = OSDisableInterrupts();
    __AXRemoveFromStack(voice);
    head = &__AXStackHead[priority];
    /* voice layout: [0]=next, [1]=prev, [3]=priority */
    ((s32 *)voice)[0] = *head;
    ((s32 *)voice)[1] = 0;
    if ((u32)((s32 *)voice)[0] != 0) {
        ((s32 *)*head)[1] = (s32)voice;
        *head = (s32)voice;
    } else {
        __AXStackTail[priority] = (u32)voice;
        *head = (s32)voice;
    }
    ((s32 *)voice)[3] = priority;
    OSRestoreInterrupts(enabled);
}
