/* Dolphin SDK DVD library: the prioritized waiting queue of command blocks. */

#include "common.h"

typedef struct ListNode {
    struct ListNode *next;
    struct ListNode *prev;
} ListNode;

void OSRestoreInterrupts();
BOOL OSDisableInterrupts(void);
void __DVDClearWaitingQueue(void);
s32 __DVDDequeueWaitingQueue(ListNode *block);
void *__DVDPopWaitingQueue(void);

/* One circular list per priority; an empty list's head points back at itself. */
static ListNode WaitingQueue[4];

/* Resets the four per-priority DVD waiting queues to empty (each node points to itself). */
void __DVDClearWaitingQueue(void) {
    ListNode *queue0 = WaitingQueue;
    ListNode *queue2 = queue0 + 2;
    ListNode *queue1 = queue0 + 1;
    ListNode *queue3 = queue0 + 3;

    queue0->next = queue0;
    queue0->prev = queue0;
    queue1->next = queue1;
    queue1->prev = queue1;
    queue2->next = queue2;
    queue2->prev = queue2;
    queue3->next = queue3;
    queue3->prev = queue3;
}

/* Appends a command block to the tail of the waiting queue for the given priority. */
s32 __DVDPushWaitingQueue(s32 priority, ListNode *block) {
    BOOL enable;
    ListNode *queue;

    enable = OSDisableInterrupts();
    queue = &WaitingQueue[priority];
    queue->prev->next = block;
    block->prev = queue->prev;
    block->next = queue;
    queue->prev = block;
    OSRestoreInterrupts(enable);
    return 1;
}

/* Removes and returns the first command block from the highest-priority non-empty waiting queue (4 priorities), or NULL if all are empty. */
void *__DVDPopWaitingQueue(void) {
    s32 prio;
    ListNode *block;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    for (prio = 0; prio < 4; prio++) {
        if (WaitingQueue[prio].next != &WaitingQueue[prio]) {
            OSRestoreInterrupts(enabled);
            enabled = OSDisableInterrupts();
            block = WaitingQueue[prio].next;
            WaitingQueue[prio].next = block->next;
            block->next->prev = &WaitingQueue[prio];
            OSRestoreInterrupts(enabled);
            block->next = NULL;
            block->prev = NULL;
            return block;
        }
    }
    OSRestoreInterrupts(enabled);
    return NULL;
}

/* Returns 1 if any of the four DVD priority queues has a waiting command, else 0. */
s32 __DVDCheckWaitingQueue(void)
{
  s32 priority;
  u32 *queueBase;
  u32 *queue;
  BOOL enable;
  enable = OSDisableInterrupts();
  queue = (queueBase = (u32 *)WaitingQueue);
  for (priority = 0; priority < 4; priority++, queue += 2)
  {
    /* An empty queue's head points back at itself. */
    if ((*queue) != ((u32) queue))
    {
      OSRestoreInterrupts(enable);
      return 1;
    }
  }

  OSRestoreInterrupts(enable);
  return 0;
}

/* Unlinks a node from the DVD waiting queue; returns 0 if it isn't linked. */
s32 __DVDDequeueWaitingQueue(ListNode *node) {
    ListNode *prev;
    ListNode *next;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    prev = node->prev;
    next = node->next;
    if ((prev == NULL) || (next == NULL)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    prev->next = next;
    next->prev = prev;
    OSRestoreInterrupts(enabled);
    return 1;
}
