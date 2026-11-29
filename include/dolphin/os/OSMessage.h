#ifndef DOLPHIN_OS_OSMESSAGE_H
#define DOLPHIN_OS_OSMESSAGE_H

/* Fixed-size message queues between threads (the SDK's OSMessage.h). */

#include <dolphin/os.h>

typedef void *OSMessage;

typedef struct OSMessageQueue {
    OSThreadQueue queueSend;    /* 0x00: threads waiting for room */
    OSThreadQueue queueReceive; /* 0x08: threads waiting for a message */
    OSMessage *msgArray;        /* 0x10 */
    s32 msgCount;               /* 0x14: capacity */
    s32 firstIndex;             /* 0x18: the oldest message */
    s32 usedCount;              /* 0x1C */
} OSMessageQueue;

#define OS_MESSAGE_NOBLOCK 0
#define OS_MESSAGE_BLOCK   1

void OSInitMessageQueue(OSMessageQueue *mq, OSMessage *msgArray, s32 msgCount);
BOOL OSSendMessage(OSMessageQueue *mq, OSMessage msg, s32 flags);
BOOL OSReceiveMessage(OSMessageQueue *mq, OSMessage *msg, s32 flags);

#endif
