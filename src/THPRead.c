#include "common.h"
#include "thp/THPPlayer.h"

/* Read thread, its stack, and three message queues each followed by its 10-entry message array. */
static u8 ReadThread[0x310];
static u8 ReadThreadStack[0x1000];
static u8 FreeReadBufferQueue[0x20];
static void *FreeReadBufferMessage[10];
static u8 ReadedBufferQueue[0x20];
static void *ReadedBufferMessage[10];
static u8 ReadedBufferQueue2[0x20];
static void *ReadedBufferMessage2[10];
void ReadThreadStart(void);
s32 CreateReadThread(s32);
void PushFreeReadBuffer(s32);
static s32 ReadThreadCreated;
void OSResumeThread(void *);
void OSCancelThread(void *);
void OSInitMessageQueue(void *, void *, s32);
void OSSendMessage(void *, s32, s32);
s32 OSReceiveMessage(void *, s32 *, s32);
static void Reader(void);
s32 PopReadedBuffer(void);
void PushReadedBuffer2(s32);
void OSSuspendThread(void *);
s32 OSCreateThread(void *, void *, void *, void *, u32, s32, u16);
s32 PopReadedBuffer2(void);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data on /* the queues are addressed off one .bss base */
#pragma use_lmw_stmw on

s32 CreateReadThread(s32 priority) {
    if (OSCreateThread(ReadThread, Reader, 0, ReadThreadStack + 0x1000, 0x1000, priority, 1) == 0) {
        return 0;
    }
    OSInitMessageQueue(FreeReadBufferQueue, FreeReadBufferMessage, 10);
    OSInitMessageQueue(ReadedBufferQueue, ReadedBufferMessage, 10);
    OSInitMessageQueue(ReadedBufferQueue2, ReadedBufferMessage2, 10);
    ReadThreadCreated = 1;
    return 1;
}

/* Resumes the read thread if it has been created. */
void ReadThreadStart(void) {
    if (ReadThreadCreated != 0) {
        OSResumeThread(&ReadThread);
    }
}

/* Cancels the DVD read thread if it has been created. */
void ReadThreadCancel(void) {
    if (ReadThreadCreated != 0) {
        OSCancelThread(&ReadThread);
        ReadThreadCreated = 0;
    }
}


s32 PopFreeReadBuffer(void);
s32 DVDReadPrio(void *, void *, s32, s32, s32);
void PrepareReady(s32);
void PushReadedBuffer(s32);
/* THP read thread: repeatedly reads the next video frame chunk from disc into a free read buffer and queues it, looping or suspending at the end of the file. */
static void Reader(void) {
    s32 offset = THP_PLAYER->initOffset;
    s32 size = THP_PLAYER->initReadSize;
    s32 frame = 0;
    u32 *buf;
    s32 bytesRead;
    u32 frameCount;
    u32 frameInLoop;

    while (1) {
        buf = (u32 *)PopFreeReadBuffer();
        bytesRead = DVDReadPrio(ActivePlayer, (void *)buf[0], size, offset, 2);
        if (bytesRead != size) {
            if (bytesRead == -1) {
                THP_PLAYER->dvdError = -1;
            }
            if (frame == 0) {
                PrepareReady(0);
            }
            OSSuspendThread(ReadThread);
        }
        buf[1] = frame;
        PushReadedBuffer((s32)buf);
        offset += size;
        frameCount = THP_PLAYER->header.numFrames;
        size = *(s32 *)buf[0];
        frameInLoop = (frame + THP_PLAYER->initReadFrame) % frameCount;
        if (frameInLoop == frameCount - 1) {
            if (THP_PLAYER->playFlag & 1) {
                offset = THP_PLAYER->header.movieDataOffsets;
            } else {
                OSSuspendThread(ReadThread);
            }
        }
        frame++;
    }
}

/* Blocks until a read buffer is available and returns it. */
s32 PopReadedBuffer(void) {
    s32 message;

    OSReceiveMessage(ReadedBufferQueue, &message, 1 /* block */);
    return message;
}

/* Posts a finished read buffer to the read-buffer message queue, blocking if full. */
void PushReadedBuffer(s32 buffer) {
    OSSendMessage(ReadedBufferQueue, buffer, 1);
}

/* Blocks until a free read buffer is available and returns it. */
s32 PopFreeReadBuffer(void) {
    s32 message;

    OSReceiveMessage(FreeReadBufferQueue, &message, 1 /* block */);
    return message;
}

/* Returns a read buffer to the free-read-buffer message queue, blocking if the queue is full. */
void PushFreeReadBuffer(s32 readBuffer) {
    OSSendMessage(FreeReadBufferQueue, readBuffer, 1);
}

/* Blocks until a buffer is available on the second read queue and returns it. */
s32 PopReadedBuffer2(void) {
    s32 message;

    OSReceiveMessage(ReadedBufferQueue2, &message, 1 /* block */);
    return message;
}

/* Posts a finished read buffer to the second read-buffer message queue, blocking if full. */
void PushReadedBuffer2(s32 buffer) {
    OSSendMessage(ReadedBufferQueue2, buffer, 1);
}

