#include "common.h"

#include "thp/THPPlayer.h"
s32 OSDisableInterrupts(void);
void PushFreeTextureSet(s32);
void VideoDecodeThreadStart(void);
s32 CreateVideoDecodeThread(s32, void *);
static s32 First; /* PrepareReady is still owed for the first decoded frame */
static s32 VideoDecodeThreadCreated;
/* Decode thread, its stack, and two message queues each followed by its 3-entry message array. */
static u8 VideoDecodeThread[0x310];
static u8 VideoDecodeThreadStack[0x1000];
static u8 FreeTextureSetQueue[0x20];
static void *FreeTextureSetMessage[3];
static u8 DecodedTextureSetQueue[0x20];
static void *DecodedTextureSetMessage[3];
void OSResumeThread(void *);
void OSCancelThread(void *);
void OSInitMessageQueue(void *, void *, s32);

void OSSendMessage(void *, s32, s32);
s32 OSReceiveMessage(void *, s32 *, s32);
void OSRestoreInterrupts(s32);
s32 PopReadedBuffer(void);
void OSSuspendThread(void *);
static void VideoDecoderForOnMemory(void *);
static void VideoDecoder(void);
s32 OSCreateThread(void *, void *, void *, void *, u32, s32, u16);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data on /* the queues are addressed off one .bss base */

s32 CreateVideoDecodeThread(s32 priority, void *ptr) {
    if (ptr != NULL) {
        if (OSCreateThread(VideoDecodeThread, VideoDecoderForOnMemory, ptr, VideoDecodeThreadStack + 0x1000, 0x1000, priority, 1) == 0) {
            return 0;
        }
    } else {
        if (OSCreateThread(VideoDecodeThread, VideoDecoder, NULL, VideoDecodeThreadStack + 0x1000, 0x1000, priority, 1) == 0) {
            return 0;
        }
    }
    OSInitMessageQueue(FreeTextureSetQueue, FreeTextureSetMessage, 3);
    OSInitMessageQueue(DecodedTextureSetQueue, DecodedTextureSetMessage, 3);
    VideoDecodeThreadCreated = 1;
    First = 1;
    return 1;
}
/* Resumes the video decode thread if it has been created. */
void VideoDecodeThreadStart(void) {
    if (VideoDecodeThreadCreated != 0) {
        OSResumeThread(&VideoDecodeThread);
    }
}

/* Cancels the video decode thread if it was created. */
void VideoDecodeThreadCancel(void) {
    if (VideoDecodeThreadCreated != 0) {
        OSCancelThread(&VideoDecodeThread);
        VideoDecodeThreadCreated = 0;
    }
}

void PushFreeReadBuffer(s32);
s32 PopReadedBuffer2(void);
s32 PopFreeTextureSet(void);
void PushDecodedTextureSet(s32);
void PrepareReady(s32);
static void VideoDecode(u32 *);
/* Video decode thread: drains the read-buffer queue, decoding frames into texture sets.
 * While audio is running, frames are paced by THP_PLAYER->videoDecodeCount (decoded-but-unconsumed count). */
static void VideoDecoder(void) {
    u32 *readBuf;
    s32 oldInterrupts;
    u32 frameIndex;

    while (1) {
        if (THP_PLAYER->audioExist != 0) {
            while (THP_PLAYER->videoDecodeCount < 0) {
                readBuf = (u32 *)PopReadedBuffer2();
                frameIndex = (readBuf[1] + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
                if (frameIndex == THP_PLAYER->header.numFrames - 1 && !(THP_PLAYER->playFlag & 1)) {
                    VideoDecode(readBuf);
                }
                PushFreeReadBuffer((s32)readBuf);
                oldInterrupts = OSDisableInterrupts();
                THP_PLAYER->videoDecodeCount += 1;
                OSRestoreInterrupts(oldInterrupts);
            }
        }
        if (THP_PLAYER->audioExist != 0) {
            readBuf = (u32 *)PopReadedBuffer2();
        } else {
            readBuf = (u32 *)PopReadedBuffer();
        }
        VideoDecode(readBuf);
        PushFreeReadBuffer((s32)readBuf);
    }
}

/* Thread entry point that decodes THP video frames directly from an in-memory buffer. */
static void VideoDecoderForOnMemory(void *movieData)
{
    s32 oldInterrupts;
    u32 readBuffer[2];
    u32 nextFrameSize;
    u32 frameSize;
    u32 decodedFrames;
    u32 frameIndex;

    decodedFrames = 0;
    readBuffer[0] = (u32)movieData;
    frameSize = THP_PLAYER->initReadSize;
    for (;;) {
        if (THP_PLAYER->audioExist != 0) {
            while (THP_PLAYER->videoDecodeCount < 0) {
                oldInterrupts = OSDisableInterrupts();
                THP_PLAYER->videoDecodeCount += 1;
                OSRestoreInterrupts(oldInterrupts);
                frameIndex = (decodedFrames + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
                if (frameIndex == THP_PLAYER->header.numFrames - 1) {
                    if (!(THP_PLAYER->playFlag & 1)) {
                        break;
                    }
                    frameSize = *(u32 *)readBuffer[0];
                    readBuffer[0] = (u32)THP_PLAYER->movieData;
                } else {
                    nextFrameSize = *(u32 *)readBuffer[0];
                    readBuffer[0] = (u32)((u8 *)readBuffer[0] + frameSize);
                    frameSize = nextFrameSize;
                }
                decodedFrames++;
            }
        }
        readBuffer[1] = decodedFrames;
        VideoDecode(readBuffer);
        frameIndex = (decodedFrames + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
        if (frameIndex == THP_PLAYER->header.numFrames - 1) {
            if (THP_PLAYER->playFlag & 1) {
                frameSize = *(u32 *)readBuffer[0];
                readBuffer[0] = (u32)THP_PLAYER->movieData;
            } else {
                OSSuspendThread(VideoDecodeThread);
            }
        } else {
            nextFrameSize = *(u32 *)readBuffer[0];
            readBuffer[0] = (u32)((u8 *)readBuffer[0] + frameSize);
            frameSize = nextFrameSize;
        }
        decodedFrames++;
    }
}

s32 THPVideoDecode(void *, void *, void *, void *, void *);
#pragma use_lmw_stmw on
static void VideoDecode(u32 *readBuffer) {
    s32 i;
    u32 *src_lens;
    u8 *dst;
    s32 set;
    u32 **texSetRef;
    u32 *texSet;

    src_lens = (u32 *)(*(u8 **)readBuffer + 8);
    dst = *(u8 **)readBuffer + THP_PLAYER->compInfo.numComponents * 4 + 8;
    set = PopFreeTextureSet();
    texSet = (u32 *)set;

    for (i = 0; i < THP_PLAYER->compInfo.numComponents; i++) {
        switch (THP_PLAYER->compInfo.frameComp[i]) {
        case THP_VIDEO_COMP:
            /* Taking &texSet (permuter-found) gives the original register assignment. */
            THP_PLAYER->videoError = THPVideoDecode(dst, (void *)(*(texSetRef = &texSet))[0], (void *)texSet[1], (void *)texSet[2], THP_PLAYER->thpWork);
            if (THP_PLAYER->videoError != 0) {
                if (First != 0) {
                    PrepareReady(0);
                    First = 0;
                }
                OSSuspendThread(VideoDecodeThread);
            }
            texSet[3] = readBuffer[1];
            PushDecodedTextureSet((s32)texSet);
            {
                BOOL enabled = OSDisableInterrupts();
                THP_PLAYER->videoDecodeCount += 1;
                OSRestoreInterrupts(enabled);
            }
            break;
        }
        dst += *src_lens;
        src_lens++;
    }

    if (First != 0) {
        PrepareReady(1);
        First = 0;
    }
}
/* Blocks until a free texture set is available and returns it from the free-set queue. */
s32 PopFreeTextureSet(void) {
    s32 textureSet;
    OSReceiveMessage(FreeTextureSetQueue, &textureSet, 1);
    return textureSet;
}

/* Returns a texture set to the free-texture-set message queue (non-blocking). */
void PushFreeTextureSet(s32 textureSet) {
    OSSendMessage(FreeTextureSetQueue, textureSet, 0);
}

/* Takes the next decoded texture set off the queue (flag = OS message block mode); returns 0 if none. */
s32 PopDecodedTextureSet(s32 flag) {
    s32 textureSet;

    if (OSReceiveMessage(DecodedTextureSetQueue, &textureSet, flag) == 1) {
        return textureSet;
    }
    return 0;
}

/* Posts a decoded texture set to the decoded-texture-set message queue, blocking if full. */
void PushDecodedTextureSet(s32 textureSet) {
    OSSendMessage(DecodedTextureSetQueue, textureSet, 1);
}
