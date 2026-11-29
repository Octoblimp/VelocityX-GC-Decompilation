#include "common.h"
#include "thp/THPPlayer.h"

typedef struct AudioDecodeArg {
    void *buf;
    s32 blockIndex;
} AudioDecodeArg;
/* Decode thread, its stack, and two message queues each followed by its 3-entry message array. */
static u8 AudioDecodeThread[0x310];
static u8 AudioDecodeThreadStack[0x1000];
static u8 FreeAudioBufferQueue[0x20];
static void *FreeAudioBufferMessage[3];
static u8 DecodedAudioBufferQueue[0x20];
static void *DecodedAudioBufferMessage[3];
/* Unreferenced, and absent from the original symbol table, but the original object
   had this space after the queues; without it the later small data moves (force_active
   in config.yml keeps them). */
u8 AudioDecodeUnused[0x10];
s32 AudioDecodeUnused1;
s32 AudioDecodeUnused2;
s32 AudioDecodeUnused3;
void PushFreeAudioBuffer(s32);
void AudioDecodeThreadStart(void);
s32 CreateAudioDecodeThread(s32, u32);
void OSResumeThread(void *);
void OSCancelThread(void *);
void OSInitMessageQueue(void *, void *, s32);
void OSSendMessage(void *, s32, s32);
s32 OSReceiveMessage(void *, s32 *, s32);
static s32 AudioDecodeThreadCreated;
s32 PopReadedBuffer(void);
void PushReadedBuffer2(s32);
static void AudioDecode(AudioDecodeArg *readBuffer);
void OSSuspendThread(void *);
s32 PopFreeAudioBuffer(void);
void PushDecodedAudioBuffer(void *);
s32 THPAudioDecode(u32, void *, s32);

s32 OSCreateThread(void *, void *, void *, void *, u32, s32, u16);
s32 PopDecodedAudioBuffer(s32);
static void AudioDecoder(void);
static void AudioDecoderForOnMemory(void *buffer);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data on /* the queues are addressed off one .bss base */

s32 CreateAudioDecodeThread(s32 priority, u32 ptr) {
    if (ptr != 0) {
        if (OSCreateThread(AudioDecodeThread, AudioDecoderForOnMemory, (void *)ptr, AudioDecodeThreadStack + 0x1000, 0x1000, priority, 1) == 0) {
            return 0;
        }
    } else {
        if (OSCreateThread(AudioDecodeThread, AudioDecoder, NULL, AudioDecodeThreadStack + 0x1000, 0x1000, priority, 1) == 0) {
            return 0;
        }
    }
    OSInitMessageQueue(FreeAudioBufferQueue, FreeAudioBufferMessage, 3);
    OSInitMessageQueue(DecodedAudioBufferQueue, DecodedAudioBufferMessage, 3);
    AudioDecodeThreadCreated = 1;
    return 1;
}
/* Resumes the audio decode thread if it has been created. */
void AudioDecodeThreadStart(void) {
    if (AudioDecodeThreadCreated != 0) {
        OSResumeThread(&AudioDecodeThread);
    }
}

/* Cancels the audio decode thread if it was created, and marks it as not created. */
void AudioDecodeThreadCancel(void) {
    if (AudioDecodeThreadCreated != 0) {
        OSCancelThread(&AudioDecodeThread);
        AudioDecodeThreadCreated = 0;
    }
}

/* Audio decoder thread loop: takes each read buffer, decodes it, then hands it back. */
static void AudioDecoder(void) {
    s32 readBuffer;

    for (;;) {
        readBuffer = PopReadedBuffer();
        AudioDecode((AudioDecodeArg *)readBuffer);
        PushReadedBuffer2(readBuffer);
    }
}


/* Thread entry: decodes an in-memory audio stream block by block, walking the buffer by each block's
   size; at the end of the stream it loops back to the loop start or suspends the decode thread. */
static void AudioDecoderForOnMemory(void *buffer) {
    AudioDecodeArg arg;
    s32 nextSize;
    u32 block;
    u32 rem;

    block = 0;
    arg.buf = buffer;
    nextSize = THP_PLAYER->initReadSize;
    for (;;) {
        arg.blockIndex = block;
        AudioDecode(&arg);
        rem = (block + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
        if (rem == THP_PLAYER->header.numFrames - 1) {
            if (THP_PLAYER->playFlag & 1) {
                nextSize = *(s32 *)arg.buf;
                arg.buf = THP_PLAYER->movieData;
            } else {
                OSSuspendThread(AudioDecodeThread);
            }
        } else {
            s32 temp = *(s32 *)arg.buf;
            arg.buf = (u8 *)arg.buf + nextSize;
            nextSize = temp;
        }
        block++;
    }
}

#pragma use_lmw_stmw on
static void AudioDecode(AudioDecodeArg *readBuffer) {
    u32 *buf;
    u32 i;
    u8 *src_lens;
    u8 *dst;

    u32 shift = THP_PLAYER->compInfo.numComponents * 4;
    u8 *data = *(u8 **)readBuffer;
    dst = data + shift + 8;
    src_lens = data + 8;

    for (buf = (u32 *)PopFreeAudioBuffer(), i = 0; i < THP_PLAYER->compInfo.numComponents; i++) {
        switch ((s8)THP_PLAYER->compInfo.frameComp[i]) {
        case THP_AUDIO_COMP:
            buf[2] = THPAudioDecode(buf[0], dst, 0);
            buf[1] = buf[0];
            buf[3] = *(u32 *)((u8 *)readBuffer + 4);
            PushDecodedAudioBuffer(buf);
            break;
        default:
            break;
        }
        dst += *(u32 *)src_lens;
        src_lens += 4;
    }
}
/* Blocks until a free audio buffer is available and returns it. */
s32 PopFreeAudioBuffer(void) {
    s32 message;

    OSReceiveMessage(FreeAudioBufferQueue, &message, 1 /* block */);
    return message;
}

/* Returns an audio buffer to the free-audio-buffer message queue (non-blocking). */
void PushFreeAudioBuffer(s32 audioBuffer) {
    OSSendMessage(FreeAudioBufferQueue, audioBuffer, 0);
}

/* Takes the next decoded audio buffer off the queue (flag = OS message block mode); returns 0 if none. */
s32 PopDecodedAudioBuffer(s32 flag) {
    s32 audioBuffer;

    if (OSReceiveMessage(DecodedAudioBufferQueue, &audioBuffer, flag) == 1) {
        return audioBuffer;
    }
    return 0;
}

/* Posts a decoded audio buffer to the decoded-audio-buffer message queue, blocking if full. */
void PushDecodedAudioBuffer(void *audioBuffer) {
    OSSendMessage(DecodedAudioBufferQueue, (s32)audioBuffer, 1);
}
