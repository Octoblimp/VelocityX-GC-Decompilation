#include "common.h"

#include "thp/THPPlayer.h"

/* .sbss is laid out in reverse definition order. */
static s32 PrepareReadyMessage;
static s32 OldVIPostCallback;
static s32 Initialized;
extern s32 m_reset;
extern s64 g_resetTicks;

void DCFlushRange(void *, u32);
extern s32 m_cd_drive_status;
void GXDrawDone(void);
static void PlayControl(void);
void PushFreeAudioBuffer(s32);
void VideoDecodeThreadStart(void);
void AudioDecodeThreadStart(void);
void ReadThreadStart(void);
s32 CreateReadThread(s32);
s32 CreateAudioDecodeThread(s32, u32);
void PushFreeReadBuffer(s32);
s32 DVDReadPrio(void *, void *, s32, s32, s32);
void OSPanic(const char *, s32, const char *, ...);
void *memset(void *, s32, u32);
void *memcpy();
void Render_FlipBuffers(void);
s32 DVDOpen(void *, void *);
extern s32 __OSCurrHeap;
void OSFreeToHeap(s32, s32);
void GXSetDispCopyGamma();
void GXSetCopyFilter(s32, s32, s32, s32);
void GXSetCopyClear(void *, s32);
void GXSetCullMode(s32);
s32 THPPlayerInit(void);
void LCEnable(void);
void LCDisable(void);
s32 THPInit(void);
void OSInitMessageQueue(void *, void *, s32);
void DVDClose();
void AudioInit(void);
extern s32 rmode;
extern s32 m_rendermode;
void Render_EndScene(void);
void OSSendMessage(void *, s32, s32);
s32 OSReceiveMessage(void *, s32 *, s32);
void OSRestoreInterrupts(s32);
extern s64 OSGetTime(void);
void GXSetNumTexGens();
void GXSetTevOp();
void GXSetTevOrder();
void VISetBlack(u8);
extern u8 badMojo;
extern s32 m_movie_buffer;
extern s32 m_movieVolume;
extern f32 k_floatZero;
extern f32 k_floatOne;
extern f32 k_movieVolumeScale;
extern s32 m_videoInfo[2];
extern s32 m_movie_x;
extern s32 m_movie_y;
extern s32 SoundBufferNumber;
extern u8 SoundBuffer[1920];
void Mpeg_Init(void);
void GXInvalidateVtxCache(void);
s32 THPPlayerClose(void);
void THPPlayerQuit(void);
void THPPlayerStop(void);
s32 THPPlayerDrawCurrentFrame(s32, s32, s32, s32, s32);
void THPPlayerDrawDone(void);
s32 THPPlayerGetState(void);
s32 THPPlayerAudioOutput(u8 *, s32, s32);
s32 AIRegisterDMACallback(void *);
void AIInitDMA(u8 *, s32, s32);
void AIStartDMA(void);
s32 OSEnableInterrupts(void);
void AudioCallback(void);
extern s32 audio_restore_cb;

u32 VIGetNextField(void);
s32 DVDReadAsyncPrio(void *, void *, s32, s32, void *, s32);
s32 CreateVideoDecodeThread(s32 priority, void *ptr);
void VideoDecodeThreadCancel(void);
void PrepareReady(s32);
void PushFreeTextureSet(s32 textureSet);
s32 PopDecodedTextureSet(s32 flag);
void THPGXRestore(void);
void THPGXYuv2RgbSetup(void *rmode);
void THPGXYuv2RgbDraw(void *y_data, void *u_data, void *v_data, s16 x, s16 y, s16 tex_w, s16 tex_h, s16 width, s16 height);

/* The SDK THP player (THPPlayer.c); the game's movie glue is in THPPlay.c. */
/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data on
#pragma use_lmw_stmw on
#pragma readonly_strings on

#pragma push
#pragma pool_data on
u8 ActivePlayer[0x198];
static u8 UsedTextureSetQueue[0x20];
static void *UsedTextureSetMessage[3];
static u8 WorkBuffer[0x40] __attribute__((aligned(32)));
static u8 PrepareReadyQueue[0x20];
/* Initializes the THP movie player: clears the active-player state, enables the locked cache and sets up the init message queue. Returns 1 on success, 0 on failure. */
s32 THPPlayerInit(void) {
    memset(ActivePlayer, 0, 0x198);
    LCEnable();
    OSInitMessageQueue(UsedTextureSetQueue, UsedTextureSetMessage, 3);
    if (THPInit() != 0) {
        Initialized = 1;
        return 1;
    }
    return 0;
}
#pragma pop
/* Shuts down the THP movie player: disables the locked cache and clears the initialized flag. */
void THPPlayerQuit(void) {
    LCDisable();
    Initialized = 0;
}

void Render_BeginScene();
/* Opens a THP movie file from disc, validates its header, reads the component
   info (video/audio), and marks the active player as open. Returns 1 on success. */
s32 THPPlayerOpen(char *path, void *callback) {
    s32 readOffset;
    s32 i;
    s32 driveStatus;
    s64 sinceReset;
    if (Initialized == 0) {
        return 0;
    }
    if (THP_PLAYER->open != 0) {
        return 0;
    }
    memset(&THP_PLAYER->videoInfo, 0, 8);
    memset(&THP_PLAYER->audioInfo, 0, 12);
    if (!DVDOpen(path, (void *)ActivePlayer)) {
        return 0;
    }
    DVDReadAsyncPrio((void *)ActivePlayer, WorkBuffer, 0x40, 0, 0, 2);
    do {
        driveStatus = DVDGetDriveStatus();
        m_cd_drive_status = driveStatus;
        switch (driveStatus) {
        case -1:
        case 4:
        case 5:
        case 6:
        case 0xB:
            Render_BeginScene();
            Render_EndScene();
            Render_FlipBuffers();
            break;
        }
        if (OSGetResetButtonState() != 0) {
            m_reset = 1;
        }
        if (m_reset != 0 && OSGetResetButtonState() == 0) {
            VISetBlack(1);
            VIWaitForRetrace();
            VIFlush();
            VIWaitForRetrace();
            VIFlush();
            VIWaitForRetrace();
            VISetBlack(1);
            VIWaitForRetrace();
            VIFlush();
            VIWaitForRetrace();
            VIFlush();
            VIWaitForRetrace();
            sinceReset = OSGetTime() - g_resetTicks;
            if (sinceReset / (*(u32 *)0x800000F8 / 4) < 8) {
                OSResetSystem(1, 0, 0);
            } else {
                OSResetSystem(0, 0, 0);
            }
        }
    } while (m_cd_drive_status != 0);
    memcpy(&THP_PLAYER->header, WorkBuffer, 0x30);
    if (strcmp(THP_PLAYER->header.magic, "THP") != 0) {
        DVDClose((void *)ActivePlayer);
        return 0;
    }
    if (THP_PLAYER->header.version != 0x10000) {
        DVDClose((void *)ActivePlayer);
        return 0;
    }
    readOffset = THP_PLAYER->header.compInfoDataOffsets;
    if (DVDReadPrio((void *)ActivePlayer, WorkBuffer, 0x20, readOffset, 2) < 0) {
        DVDClose((void *)ActivePlayer);
        return 0;
    }
    memcpy(&THP_PLAYER->compInfo.numComponents, WorkBuffer, 0x14);
    readOffset += 0x14;
    THP_PLAYER->audioExist = 0;
    for (i = 0; i < THP_PLAYER->compInfo.numComponents; i++) {
        switch (THP_PLAYER->compInfo.frameComp[i]) {
        case 0:
            if (DVDReadPrio((void *)ActivePlayer, WorkBuffer, 0x20, readOffset, 2) < 0) {
                DVDClose((void *)ActivePlayer);
                return 0;
            }
            memcpy(&THP_PLAYER->videoInfo, WorkBuffer, 8);
            readOffset += 8;
            break;
        case 1:
            if (DVDReadPrio((void *)ActivePlayer, WorkBuffer, 0x20, readOffset, 2) < 0) {
                DVDClose((void *)ActivePlayer);
                return 0;
            }
            memcpy(&THP_PLAYER->audioInfo, WorkBuffer, 12);
            THP_PLAYER->audioExist = 1;
            readOffset += 12;
            break;
        default:
            return 0;
        }
    }
    THP_PLAYER->internalState = THP_PLAYER_STOP;
    THP_PLAYER->state = THP_PLAYER_STOP;
    THP_PLAYER->playFlag = 0;
    THP_PLAYER->onMemory = (s32)callback;
    THP_PLAYER->open = 1;
    return 1;
}

/* Closes the THP movie file of the active player; returns 1 if it was open and closed. */
s32 THPPlayerClose(void) {
    if (THP_PLAYER->open != 0 && THP_PLAYER->state == THP_PLAYER_STOP) {
        THP_PLAYER->open = 0;
        DVDClose();
        return 1;
    }
    return 0;
}

#define ROUND_UP_32(x) (((x) + 0x1F) & ~0x1F)

/* Returns the bytes of memory the opened THP movie needs: read buffers, YUV texture sets, optional audio buffers and fixed overhead (0 if no movie is open). */
s32 THPPlayerCalcNeedMemory(void) {
    s32 total;
    u32 chromaSize;
    u32 lumaSize;

    if (THP_PLAYER->open != 0) {
        if (THP_PLAYER->onMemory != 0) {
            total = ROUND_UP_32(THP_PLAYER->header.movieDataSize);
        } else {
            total = ROUND_UP_32(THP_PLAYER->header.bufSize) * 10;
        }
        lumaSize = THP_PLAYER->videoInfo.xSize * THP_PLAYER->videoInfo.ySize;
        total += ROUND_UP_32(lumaSize) * 3;
        chromaSize = ROUND_UP_32(lumaSize >> 2) * 3;
        total += chromaSize;
        total += chromaSize;
        if (THP_PLAYER->audioExist != 0) {
            total += ROUND_UP_32(THP_PLAYER->header.audioMaxSamples * 4) * 3;
        }
        return total + 0x1000;
    }
    return 0;
}

/* Lays out the THP player's work buffer starting at `buffer`: read buffers,
   3 sets of cache-invalidated YUV planes and optional audio buffers.
   Stores the end address in the player and returns 1, or 0 if not ready. */
s32 THPPlayerSetBuffer(s32 buffer) {
    THPPlayer *p = THP_PLAYER;
    s32 cursor;
    u32 ysize;
    u32 uvsize;
    u32 i;
    u32 pixels;
    if (p->open != 0 && p->state == THP_PLAYER_STOP) {
        if (p->onMemory != 0) {
            p->movieData = (u8 *)buffer;
            cursor = buffer + p->header.movieDataSize;
        } else {
            cursor = buffer;
            for (i = 0; i < 10; i++) {
                p->readBuffer[i].ptr = (u8 *)cursor;
                cursor += ROUND_UP_32(p->header.bufSize);
            }
        }
        pixels = THP_PLAYER->videoInfo.xSize * THP_PLAYER->videoInfo.ySize;
        ysize = ROUND_UP_32(pixels);
        uvsize = ((pixels >> 2) + 0x1F) & ~0x1F;
        for (i = 0; i < 3; i++) {
            THP_PLAYER->textureSet[i].ytexture = (u8 *)cursor; DCInvalidateRange((void *)cursor, ysize); cursor += ysize;
            THP_PLAYER->textureSet[i].utexture = (u8 *)cursor; DCInvalidateRange((void *)cursor, uvsize); cursor += uvsize;
            THP_PLAYER->textureSet[i].vtexture = (u8 *)cursor; DCInvalidateRange((void *)cursor, uvsize); cursor += uvsize;
        }
        if (THP_PLAYER->audioExist != 0) {
            u32 audioSize = THP_PLAYER->header.audioMaxSamples;
            THP_PLAYER->audioBuffer[0].buffer = (s16 *)cursor; THP_PLAYER->audioBuffer[0].curPtr = (s16 *)cursor;
            THP_PLAYER->audioBuffer[0].validSample = 0;
            audioSize = ROUND_UP_32(audioSize * 4);
            cursor += audioSize;
            THP_PLAYER->audioBuffer[1].buffer = (s16 *)cursor; THP_PLAYER->audioBuffer[1].curPtr = (s16 *)cursor;
            THP_PLAYER->audioBuffer[1].validSample = 0; cursor += audioSize;
            THP_PLAYER->audioBuffer[2].buffer = (s16 *)cursor; THP_PLAYER->audioBuffer[2].curPtr = (s16 *)cursor;
            THP_PLAYER->audioBuffer[2].validSample = 0; cursor += audioSize;
        }
        THP_PLAYER->thpWork = (void *)cursor;
        return 1;
    }
    return 0;
}

/* Posts a prepared item to the prepare-ready message queue, blocking if the queue is full. */
void PrepareReady(s32 item) {
    OSSendMessage(PrepareReadyQueue, item, 1);
}

s32 VISetPostRetraceCallback(void *);
s32 THPPlayerPrepare(s32 frameNum, s8 playFlag)
{
    s32 readResult;
    s32 i;
    u8 *ptr;

    if (THP_PLAYER->open && THP_PLAYER->state == THP_PLAYER_STOP) {
        if (frameNum > 0) {
            if (THP_PLAYER->header.offsetDataOffsets == 0) {
                return 0;
            }
            if (THP_PLAYER->header.numFrames > frameNum) {
                if (DVDReadPrio(ActivePlayer, WorkBuffer, 0x20, THP_PLAYER->header.offsetDataOffsets + (frameNum - 1) * 4, 2) < 0) {
                    return 0;
                }
                THP_PLAYER->initReadFrame = frameNum;
                THP_PLAYER->initOffset = THP_PLAYER->header.movieDataOffsets + ((s32 *)WorkBuffer)[0];
                THP_PLAYER->initReadSize = ((s32 *)WorkBuffer)[1] - ((s32 *)WorkBuffer)[0];
            } else {
                return 0;
            }
        } else {
            THP_PLAYER->initOffset = THP_PLAYER->header.movieDataOffsets;
            THP_PLAYER->initReadSize = THP_PLAYER->header.firstFrameSize;
            THP_PLAYER->initReadFrame = frameNum;
        }
        THP_PLAYER->playFlag = playFlag;
        THP_PLAYER->videoDecodeCount = 0;
        if (THP_PLAYER->onMemory) {
            if (DVDReadPrio(ActivePlayer, THP_PLAYER->movieData, THP_PLAYER->header.movieDataSize, THP_PLAYER->header.movieDataOffsets, 2) < 0) {
                return 0;
            }
            ptr = (u8 *)THP_PLAYER->movieData + THP_PLAYER->initOffset - THP_PLAYER->header.movieDataOffsets;
            CreateVideoDecodeThread(0x14, ptr);
            if (THP_PLAYER->audioExist) {
                CreateAudioDecodeThread(0xC, (u32)ptr);
            }
        } else {
            CreateVideoDecodeThread(0x14, 0);
            if (THP_PLAYER->audioExist) {
                CreateAudioDecodeThread(0xC, 0);
            }
            CreateReadThread(8);
        }
        if (!THP_PLAYER->onMemory) {
            for (i = 0; i < READ_BUFFER_NUM; i++) {
                PushFreeReadBuffer((s32)&THP_PLAYER->readBuffer[i]);
            }
        }
        for (i = 0; i < DECODE_VIDEO_BUFFER_NUM; i++) {
            PushFreeTextureSet((s32)&THP_PLAYER->textureSet[i]);
        }
        if (THP_PLAYER->audioExist) {
            for (i = 0; i < DECODE_AUDIO_BUFFER_NUM; i++) {
                PushFreeAudioBuffer((s32)&THP_PLAYER->audioBuffer[i]);
            }
        }
        OSInitMessageQueue(PrepareReadyQueue, &PrepareReadyMessage, 1);
        VideoDecodeThreadStart();
        if (THP_PLAYER->audioExist) {
            AudioDecodeThreadStart();
        }
        if (!THP_PLAYER->onMemory) {
            ReadThreadStart();
        }
        OSReceiveMessage(PrepareReadyQueue, &readResult, 1);
        if (readResult == 0) {
            return 0;
        }
        THP_PLAYER->state = THP_PLAYER_PREPARE;
        THP_PLAYER->internalState = THP_PLAYER_STOP;
        THP_PLAYER->dispTextureSet = 0;
        THP_PLAYER->playAudioBuffer = 0;
        THP_PLAYER->curVideoNumber = 0;
        THP_PLAYER->curAudioNumber = 0;
        OldVIPostCallback = VISetPostRetraceCallback(PlayControl);
        return 1;
    }
    return 0;
}

/* Starts playback if a movie is open and idle (state 1) or paused (state 4); resets the timing counters. Returns 1 if started. */
s32 THPPlayerPlay(void) {
    if (THP_PLAYER->open != 0 && (THP_PLAYER->state == THP_PLAYER_PREPARE || THP_PLAYER->state == THP_PLAYER_PAUSE)) {
        THP_PLAYER->state = THP_PLAYER_PLAY;
        THP_PLAYER->prevCount = 0;
        THP_PLAYER->curCount = 0;
        THP_PLAYER->retraceCount = -1;
        return 1;
    }
    return 0;
}

/* Stops THP movie playback: restores the VI callback, cancels the read/decode threads and clears the decode state. */
void THPPlayerStop(void) {
    extern s32 OldVIPostCallback;
    extern void DVDCancel();
    extern void ReadThreadCancel(void);
    extern void VideoDecodeThreadCancel(void);
    extern void AudioDecodeThreadCancel(void);
    extern u32 PopUsedTextureSet(void);
    if (THP_PLAYER->open != 0 && THP_PLAYER->state != THP_PLAYER_STOP) {
        THP_PLAYER->internalState = THP_PLAYER_STOP;
        THP_PLAYER->state = THP_PLAYER_STOP;
        VISetPostRetraceCallback((void *)OldVIPostCallback);
        if (THP_PLAYER->onMemory == 0) {
            DVDCancel();
            ReadThreadCancel();
        }
        VideoDecodeThreadCancel();
        if (THP_PLAYER->audioExist != 0) {
            AudioDecodeThreadCancel();
        }
        while (PopUsedTextureSet() != 0) {
        }
        THP_PLAYER->dvdError = 0;
        THP_PLAYER->videoError = 0;
    }
}

static s32 ProperTimingForStart(void);
static s32 ProperTimingForGettingNextFrame(void);
static void PushUsedTextureSet(s32 textureSet);
/* VI post-retrace callback: advances THP movie playback, popping the next decoded texture set when it's time to show a frame. */
static void PlayControl(void)
{
    extern s32 OldVIPostCallback;
    s32 diff;
    u8 *texSet;

    if ((u32)OldVIPostCallback != 0) {
        ((void (*)(void))OldVIPostCallback)();
    }
    texSet = (u8 *)-1;
    if (THP_PLAYER->open != 0 && THP_PLAYER->state == THP_PLAYER_PLAY) {
        if (THP_PLAYER->dvdError != 0 || THP_PLAYER->videoError != 0) {
            THP_PLAYER->state = THP_PLAYER->internalState = THP_PLAYER_ERROR;
            return;
        }
        if (THP_PLAYER->retraceCount == 0 && THP_PLAYER->internalState == THP_PLAYER_STOP) {
            THP_PLAYER->internalState = THP_PLAYER_PLAY;
        }
        THP_PLAYER->retraceCount += 1;
        if (THP_PLAYER->internalState == THP_PLAYER_STOP || THP_PLAYER->internalState == THP_PLAYER_PAUSE) {
            if (ProperTimingForStart()) {
                if (THP_PLAYER->audioExist != 0) {
                    diff = THP_PLAYER->curVideoNumber - THP_PLAYER->curAudioNumber;
                    if (diff <= 1) {
                        texSet = (u8 *)PopDecodedTextureSet(0);
                        if (THP_PLAYER->videoDecodeCount > diff) {
                            THP_PLAYER->videoDecodeCount -= 1;
                        }
                    } else {
                        THP_PLAYER->internalState = THP_PLAYER_PLAY;
                    }
                } else {
                    texSet = (u8 *)PopDecodedTextureSet(0);
                    THP_PLAYER->internalState = THP_PLAYER_PLAY;
                }
            } else {
                THP_PLAYER->retraceCount = -1;
            }
        } else if ((ProperTimingForGettingNextFrame)()) {
            if (THP_PLAYER->audioExist != 0) {
                diff = THP_PLAYER->curVideoNumber - THP_PLAYER->curAudioNumber;
                if (diff <= 1) {
                    texSet = (u8 *)PopDecodedTextureSet(0);
                    if (THP_PLAYER->videoDecodeCount > diff) {
                        THP_PLAYER->videoDecodeCount -= 1;
                    }
                }
            } else {
                texSet = (u8 *)PopDecodedTextureSet(0);
            }
        }
        if (texSet != NULL && texSet != (u8 *)-1) {
            THP_PLAYER->curVideoNumber = ((THPTextureSet *)texSet)->frameNumber;
            if (THP_PLAYER->dispTextureSet != 0) {
                PushUsedTextureSet((s32)THP_PLAYER->dispTextureSet);
            }
            THP_PLAYER->dispTextureSet = (THPTextureSet *)texSet;
        }
        if (!(THP_PLAYER->playFlag & 1)) {
            if (THP_PLAYER->audioExist != 0) {
                diff = (THP_PLAYER->curAudioNumber + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
                if (diff == THP_PLAYER->header.numFrames - 1 && THP_PLAYER->playAudioBuffer == 0) {
                    diff = (THP_PLAYER->curVideoNumber + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
                    if (diff == THP_PLAYER->header.numFrames - 1 && texSet == NULL) {
                        THP_PLAYER->state = THP_PLAYER->internalState = THP_PLAYER_PLAYED;
                    }
                }
            } else {
                diff = (THP_PLAYER->curVideoNumber + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
                if (diff == THP_PLAYER->header.numFrames - 1 && texSet == NULL) {
                    THP_PLAYER->state = THP_PLAYER->internalState = THP_PLAYER_PLAYED;
                }
            }
        }
    }
}

/* Returns 1 if it's the right video field to start on: when the state asks for the even field
   (flag 2) or the odd field (flag 4) only that field qualifies; with neither flag any field does. */
static s32 ProperTimingForStart(void) {
    u32 VIGetNextField(void);
    if (THP_PLAYER->playFlag & 2) {
        if (!VIGetNextField()) {
            return 1;
        }
    } else if (THP_PLAYER->playFlag & 4) {
        if (VIGetNextField() == 1) {
            return 1;
        }
    } else {
        return 1;
    }
    return 0;
}

/* Returns 1 when it is time to present the next THP frame (field-synchronised or by retrace-count pacing), else 0. */
static s32 ProperTimingForGettingNextFrame(void) {
    s32 framesDue;
    s32 pacedFrame;
    THPPlayer *player;
    u8 flags;

    player = THP_PLAYER;
    flags = player->playFlag;
    if (flags & 2) {
        if (VIGetNextField() == 0) {
            return 1;
        }
        goto no;
    }
    if (flags & 4) {
        if (VIGetNextField() == 1) {
            return 1;
        }
        goto no;
    }
    framesDue = (s32)(100.0f * player->header.frameRate);
    pacedFrame = (s32)((player->retraceCount * framesDue) / 5994);
    THP_PLAYER->curCount = pacedFrame;
    if (THP_PLAYER->prevCount != pacedFrame) {
        THP_PLAYER->prevCount = pacedFrame;
        return 1;
    }
no:
    return 0;
}

/* Draws the movie's current decoded frame (YUV to RGB) into the rectangle at x, y of size w x h; returns the frame's index, or -1 when nothing is playing. */
s32 THPPlayerDrawCurrentFrame(s32 renderMode, s32 x, s32 y, s32 w, s32 h) {
    THPTextureSet *frame;

    if (THP_PLAYER->open != 0 && THP_PLAYER->state != THP_PLAYER_STOP && THP_PLAYER->dispTextureSet != NULL) {
        THPGXYuv2RgbSetup((void *)renderMode);
        frame = THP_PLAYER->dispTextureSet;
        THPGXYuv2RgbDraw(frame->ytexture, frame->utexture, frame->vtexture, (s16)x, (s16)y,
                         (s16)THP_PLAYER->videoInfo.xSize, (s16)THP_PLAYER->videoInfo.ySize, (s16)w, (s16)h);
        THPGXRestore();
        return (THP_PLAYER->dispTextureSet->frameNumber + THP_PLAYER->initReadFrame) % THP_PLAYER->header.numFrames;
    }
    return -1;
}

/* Output gain (Q15) for each movie volume step, 0..127: a squared curve. */
static u16 VolumeTable[128] = {
    0, 2, 8, 18, 32, 50, 73, 99, 130, 164, 203, 245, 292, 343, 398, 457,
    520, 587, 658, 733, 812, 895, 983, 1074, 1170, 1269, 1373, 1481, 1592, 1708, 1828, 1952,
    2080, 2212, 2348, 2488, 2632, 2781, 2933, 3090, 3250, 3415, 3583, 3756, 3933, 4114, 4298, 4487,
    4680, 4877, 5079, 5284, 5493, 5706, 5924, 6145, 6371, 6600, 6834, 7072, 7313, 7559, 7809, 8063,
    8321, 8583, 8849, 9119, 9394, 9672, 9954, 10241, 10531, 10826, 11125, 11427, 11734, 12045, 12360, 12679,
    13002, 13329, 13660, 13995, 14335, 14678, 15025, 15377, 15732, 16092, 16456, 16823, 17195, 17571, 17951, 18335,
    18723, 19115, 19511, 19911, 20316, 20724, 21136, 21553, 21974, 22398, 22827, 23260, 23696, 24137, 24582, 25031,
    25484, 25941, 26402, 26868, 27337, 27810, 28288, 28769, 29255, 29744, 30238, 30736, 31238, 31744, 32254, 32768,
};

s32 PopDecodedAudioBuffer(s32);
/* Mixes decoded THP movie audio into the output buffer `out` (stereo s16 samples),
 * scaled by a volume looked up from `volume`. Returns the number of sample frames written. */
s32 THPPlayerAudioOutput(u8 *out, s32 frameCount, s32 volume) {
    u32 nextBuf;
    u32 firstBuf;
    s32 vol;
    u32 chunk;
    s32 written;
    u32 remaining;
    s16 *src;
    s16 *dst;
    u16 gain;
    s32 mixed;
    u32 i;
    THPAudioBuffer *buf;

    vol = volume;
    if (vol < 0) {
        vol = 0;
    }
    if (vol > 0x7F) {
        vol = 0x7F;
    }
    gain = VolumeTable[vol];
    if (THP_PLAYER->open != 0 && THP_PLAYER->internalState == THP_PLAYER_PLAY && THP_PLAYER->audioExist != 0) {
        remaining = frameCount;
        dst = (s16 *)out;
        written = 0;
        for (;;) {
            if ((u32)THP_PLAYER->playAudioBuffer == 0) {
                firstBuf = PopDecodedAudioBuffer(0);
                THP_PLAYER->playAudioBuffer = (THPAudioBuffer *)firstBuf;
                if (firstBuf != 0) {
                    THP_PLAYER->curAudioNumber = ((THPAudioBuffer *)firstBuf)->frameNumber;
                    goto have_buf;
                }
            } else {
have_buf:
                buf = THP_PLAYER->playAudioBuffer;
                chunk = buf->validSample;
                if (chunk != 0) {
                    if (chunk >= remaining) {
                        chunk = remaining;
                    }
                    src = buf->curPtr;
                    for (i = 0; i < chunk * 2; i++) {
                        mixed = *dst + ((s32)(gain * *src) >> 0xF);
                        if (mixed < -0x7FFF) {
                            mixed = -0x7FFF;
                        }
                        if (mixed > 0x8000) {
                            mixed = 0x8000;
                        }
                        *dst = mixed;
                        dst += 1;
                        src += 1;
                    }
                    written += chunk;
                    remaining -= chunk;
                    THP_PLAYER->playAudioBuffer->validSample -= chunk;
                    THP_PLAYER->playAudioBuffer->curPtr = src;
                    if (THP_PLAYER->playAudioBuffer->validSample == 0) {
                        PushFreeAudioBuffer((s32)THP_PLAYER->playAudioBuffer);
                        nextBuf = PopDecodedAudioBuffer(0);
                        THP_PLAYER->playAudioBuffer = (THPAudioBuffer *)nextBuf;
                        if (nextBuf != 0) {
                            THP_PLAYER->curAudioNumber = ((THPAudioBuffer *)nextBuf)->frameNumber;
                        }
                    }
                    if (remaining != 0) {
                        continue;
                    }
                } else {
                    continue;
                }
            }
            break;
        }
        return written;
    }
    return 0;
}

/* THP player: copies the active movie's 8-byte video info (width/height) to `videoInfo`; returns 1 if a movie is open, else 0. */
s32 THPPlayerGetVideoInfo(void *videoInfo) {
    if (THP_PLAYER->open != 0) {
        memcpy(videoInfo, &THP_PLAYER->videoInfo, 8);
        return 1;
    }
    return 0;
}

/* Returns the playback state (THP_PLAYER_*) of the active THP player. */
s32 THPPlayerGetState(void) {
    return THP_PLAYER->state;
}

/* Posts a used texture set to the used-texture-set message queue without blocking. */
static void PushUsedTextureSet(s32 textureSet) {
    OSSendMessage(UsedTextureSetQueue, textureSet, 0);
}

/* Non-blocking pop from the used-texture-set message queue; returns the message, or 0 if the queue is empty. */
static s32 PopUsedTextureSet(void) {
    s32 message;

    if (OSReceiveMessage(&UsedTextureSetQueue, &message, 0) == 1) {
        return message;
    }
    return 0;
}

/* Waits for the GPU to finish drawing, then returns every texture set the draw queue has finished with to the free list. */
void THPPlayerDrawDone(void) {
    s32 message;
    u32 textureSet;

    GXDrawDone();
    if (Initialized != 0) {
        for (;;) {
            if (OSReceiveMessage(&UsedTextureSetQueue, &message, 0) == 1) {
                textureSet = message;
            } else {
                textureSet = 0;
            }
            if (textureSet == 0) {
                break;
            }
            PushFreeTextureSet(textureSet);
        }
    }
}
