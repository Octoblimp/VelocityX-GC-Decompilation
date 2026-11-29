/* Dolphin SDK AR library: the ARAM request queue (ARQ). */

#include "common.h"

void OSRestoreInterrupts();
BOOL OSDisableInterrupts(void);
/* Request queues (head and tail), the request being transferred and its callback, per priority. */
static s32 __ARQRequestQueueHi;
static s32 __ARQRequestTailHi;
static s32 __ARQRequestQueueLo;
static s32 __ARQRequestTailLo;
static s32 __ARQRequestPendingHi;
static s32 __ARQRequestPendingLo;
static s32 __ARQCallbackHi;
static u32 __ARQCallbackLo;
static s32 __ARQChunkSize;  /* bytes per DMA transfer */
static u32 __ARQ_init_flag;
s32 ARRegisterDMACallback(void (*)(void));
void __ARQInterruptServiceRoutine(void);
s32 ARRegisterDMACallback(void (*callback)(void));

typedef struct ARQRequest {
    struct ARQRequest *next;
    u32 owner;
    u32 type; /* 0 = main->ARAM, else ARAM->main */
    u8 pad_0C[4];
    u32 source;
    u32 dest;
    u32 length;
    void *callback;
} ARQRequest;

/* Starts the next DMA chunk (at most __ARQChunkSize bytes) of the low-priority ARQ request, promoting one from the queue if none is pending. */
void __ARQServiceQueueLo(void) {
    if ((u32)__ARQRequestPendingLo == 0 && (u32)__ARQRequestQueueLo != 0) {
        __ARQRequestPendingLo = __ARQRequestQueueLo;
        __ARQRequestQueueLo = (s32)((ARQRequest *)__ARQRequestQueueLo)->next;
    }
    if ((u32)__ARQRequestPendingLo != 0) {
        if ((u32)((ARQRequest *)__ARQRequestPendingLo)->length <= (u32)__ARQChunkSize) {
            if (((ARQRequest *)__ARQRequestPendingLo)->type == 0)
                ARStartDMA(((ARQRequest *)__ARQRequestPendingLo)->type, ((ARQRequest *)__ARQRequestPendingLo)->source, ((ARQRequest *)__ARQRequestPendingLo)->dest, ((ARQRequest *)__ARQRequestPendingLo)->length);
            else
                ARStartDMA(((ARQRequest *)__ARQRequestPendingLo)->type, ((ARQRequest *)__ARQRequestPendingLo)->dest, ((ARQRequest *)__ARQRequestPendingLo)->source, ((ARQRequest *)__ARQRequestPendingLo)->length);
            __ARQCallbackLo = (s32)((ARQRequest *)__ARQRequestPendingLo)->callback;
        } else {
            if (((ARQRequest *)__ARQRequestPendingLo)->type == 0)
                ARStartDMA(((ARQRequest *)__ARQRequestPendingLo)->type, ((ARQRequest *)__ARQRequestPendingLo)->source, ((ARQRequest *)__ARQRequestPendingLo)->dest, __ARQChunkSize);
            else
                ARStartDMA(((ARQRequest *)__ARQRequestPendingLo)->type, ((ARQRequest *)__ARQRequestPendingLo)->dest, ((ARQRequest *)__ARQRequestPendingLo)->source, __ARQChunkSize);
        }
        ((ARQRequest *)__ARQRequestPendingLo)->length -= __ARQChunkSize;
        ((ARQRequest *)__ARQRequestPendingLo)->source += __ARQChunkSize;
        ((ARQRequest *)__ARQRequestPendingLo)->dest += __ARQChunkSize;
    }
}

/* SDK ARQ callback placeholder (empty in the original library). */
void __ARQCallbackHack(void) {
}

/* AR DMA completion handler: runs the finished request's callback (high priority first), then starts the next high-priority request, or services the low-priority queue if none is pending. */
void __ARQInterruptServiceRoutine(void)
{
  if (((u32) __ARQCallbackHi) != 0)
  {
    ((void (*)(void *)) __ARQCallbackHi)((void *) __ARQRequestPendingHi);
    __ARQRequestPendingHi = 0;
    __ARQCallbackHi = 0;
  }
  else
    if (((u32) __ARQCallbackLo) != 0)
  {
    ((void (*)(s32)) __ARQCallbackLo)(__ARQRequestPendingLo);
    __ARQRequestPendingLo = 0;
    __ARQCallbackLo = 0;
  }
  if (((u32) __ARQRequestQueueHi) != 0)
  {
    ARQRequest *hi = (ARQRequest *) __ARQRequestQueueHi;
    if (hi->type == 0)
    {
      ARStartDMA(hi->type, hi->source, hi->dest, hi->length);
    }
    else
    {
      ARStartDMA(hi->type, hi->dest, hi->source, hi->length);
    }
    __ARQCallbackHi = *((s32 *) (((u8 *) __ARQRequestQueueHi) + 0x1C));
    __ARQRequestPendingHi = __ARQRequestQueueHi;
    __ARQRequestQueueHi = *((s32 *) ((u8 *) __ARQRequestQueueHi));
  }
  if (((u32) __ARQRequestPendingHi) == 0)
  {
    __ARQServiceQueueLo();
  }
}

/* Initialize the ARAM DMA request queue (once): clear both priority queues,
   set the 4 KiB chunk size and install the DMA completion callback. */
void ARQInit(void) {
    if ((s32)__ARQ_init_flag != 1) {
        __ARQRequestQueueLo = 0;
        __ARQRequestQueueHi = 0;
        __ARQChunkSize = 0x1000;
        ARRegisterDMACallback(__ARQInterruptServiceRoutine);
        __ARQRequestPendingHi = 0;
        __ARQRequestPendingLo = 0;
        __ARQCallbackHi = 0;
        __ARQCallbackLo = 0;
        __ARQ_init_flag = 1;
    }
}

/* Marks the ARAM request queue as uninitialised. */
void ARQReset(void) {
    __ARQ_init_flag = 0;
}

/* Queues an ARAM DMA request at low or high priority and starts it if the queue is idle. */
void ARQPostRequest(void *request, u32 owner, u32 type, u32 priority, u32 source, u32 dest, u32 length, void *callback) {
    s32 enabled;
    ARQRequest *req = (ARQRequest *)request;

    req->next = NULL;
    req->owner = owner;
    req->type = type;
    req->source = source;
    req->dest = dest;
    req->length = length;

    if (callback != NULL) {
        req->callback = callback;
    } else {
        req->callback = (void *)&__ARQCallbackHack;
    }

    enabled = OSDisableInterrupts();

    switch (priority) {
    case 0:
        if ((u32)__ARQRequestQueueLo != 0) {
            ((ARQRequest *)__ARQRequestTailLo)->next = req;
        } else {
            __ARQRequestQueueLo = (s32)req;
        }
        __ARQRequestTailLo = (s32)req;
        break;
    case 1:
        if ((u32)__ARQRequestQueueHi != 0) {
            ((ARQRequest *)__ARQRequestTailHi)->next = req;
        } else {
            __ARQRequestQueueHi = (s32)req;
        }
        __ARQRequestTailHi = (s32)req;
        break;
    }

    if ((u32)__ARQRequestPendingHi == 0 && (u32)__ARQRequestPendingLo == 0) {
        if ((u32)__ARQRequestQueueHi != 0) {
            ARQRequest *hi = (ARQRequest *)__ARQRequestQueueHi;
            if (hi->type == 0) {
                ARStartDMA(hi->type, hi->source, hi->dest, hi->length);
            } else {
                ARStartDMA(hi->type, hi->dest, hi->source, hi->length);
            }
            __ARQCallbackHi = (s32)((ARQRequest *)__ARQRequestQueueHi)->callback;
            __ARQRequestPendingHi = __ARQRequestQueueHi;
            __ARQRequestQueueHi = (s32)((ARQRequest *)__ARQRequestQueueHi)->next;
        }
        if ((u32)__ARQRequestPendingHi == 0) {
            __ARQServiceQueueLo();
        }
    }

    OSRestoreInterrupts(enabled);
}

/* SDK: drops all queued ARAM DMA requests (high and low priority). */
void ARQFlushQueue(void) {
    s32 interruptState;

    interruptState = OSDisableInterrupts();
    __ARQRequestQueueHi = 0;
    __ARQRequestTailHi = 0;
    __ARQRequestQueueLo = 0;
    __ARQRequestTailLo = 0;
    if (__ARQCallbackLo == 0) {
        __ARQRequestPendingLo = 0;
    }
    OSRestoreInterrupts(interruptState);
}
