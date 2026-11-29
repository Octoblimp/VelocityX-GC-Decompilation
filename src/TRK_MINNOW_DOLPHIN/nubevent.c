/* MetroTRK: the nub's event queue (two slots, guarded by a stub mutex). */

#include <dolphin/trk.h>

#define TRK_EVENT_QUEUE_SIZE 2
#define TRK_EVENT_FIRST_ID 0x100

TRKEventQueue gTRKEventQueue;

/* Releases the message buffer owned by a TRK event. */
void TRKDestructEvent(TRKEvent *event) {
    TRKReleaseBuffer((s32)event->data);
}

/* Initializes a TRK event: sets its type, clears the event id and marks its buffer (data) as none (-1). */
void TRKConstructEvent(void *eventPtr, s32 type) {
    TRKEvent *event = (TRKEvent *)eventPtr;
    event->type = type;
    event->eventId = 0;
    event->data = (void *)-1;
}

#pragma push
#pragma opt_propagation off
/* Queues a copy of an event, giving it the next event id. Returns 0x100 when both slots are taken. */
s32 TRKPostEvent(void *eventData)
{
  s32 sign;
  s32 *eventCount;
  s32 indexSum;
  s32 eventOffset;
  TRKEventQueue *queue;
  s32 result;

  result = 0;
  TRKAcquireMutex(&gTRKEventQueue);
  queue = &gTRKEventQueue;
      eventCount = &queue->count;
      if ((&gTRKEventQueue)->count == TRK_EVENT_QUEUE_SIZE)
  {
    result = TRK_ERR_QUEUE_FULL;
  }
  else
  {
          indexSum = queue->head + (*eventCount);
    sign = ((u32) indexSum) >> 31;
    eventOffset = (((indexSum & 1) ^ sign) - sign) * sizeof(TRKEvent);
    TRK_memcpy((((u8 *) (&gTRKEventQueue)) + eventOffset) + 0xC, eventData, sizeof(TRKEvent));
    sign = eventOffset;
          *((s32 *) ((((u8 *) (&gTRKEventQueue)) + sign) + 0x10)) = gTRKEventQueue.nextId;
          gTRKEventQueue.nextId = gTRKEventQueue.nextId + 1;
      if (((u32) gTRKEventQueue.nextId) < TRK_EVENT_FIRST_ID)
      {
        gTRKEventQueue.nextId = TRK_EVENT_FIRST_ID;
    }
          queue->count = (&gTRKEventQueue)->count + 1;
  }
  TRKReleaseMutex(&gTRKEventQueue);
  return result;
}
#pragma pop

/* Takes the oldest queued event off gTRKEventQueue into *event. Returns 1 if an event was taken, 0 if the queue is empty. */
s32 TRKGetNextEvent(TRKEvent *event) {
    s32 ret = 0;
    TRKAcquireMutex(&gTRKEventQueue);
    if (gTRKEventQueue.count > 0) {
        TRK_memcpy(event, (u8 *)&gTRKEventQueue + gTRKEventQueue.head * sizeof(TRKEvent) + 0xC, sizeof(TRKEvent));
        gTRKEventQueue.count--;
        gTRKEventQueue.head++;
        if (gTRKEventQueue.head == TRK_EVENT_QUEUE_SIZE) {
            gTRKEventQueue.head = 0;
        }
        ret = 1;
    }
    TRKReleaseMutex(&gTRKEventQueue);
    return ret;
}

/* Resets the event queue to empty; event ids start at 0x100. */
s32 TRKInitializeEventQueue(void) {
    TRKInitializeMutex(&gTRKEventQueue);
    TRKAcquireMutex(&gTRKEventQueue);
    gTRKEventQueue.count = 0;
    gTRKEventQueue.head = 0;
    gTRKEventQueue.nextId = TRK_EVENT_FIRST_ID;
    TRKReleaseMutex(&gTRKEventQueue);
    return 0;
}
