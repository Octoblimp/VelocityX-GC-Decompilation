#include "common.h"

#include "thp/THPPlayer.h"

/* .sbss is laid out in reverse definition order. */
static s32 m_rendermode;
s32 audio_restore_cb;
static s32 m_movie_buffer;
static s32 m_videoInfo[2];
static s32 m_movie_x;
static s32 m_movie_y;
static s32 m_movieVolume;
static u8 badMojo;
static s32 SoundBufferNumber;
static u8 SoundBuffer[0x780] __attribute__((aligned(32))); /* two 0x3C0-byte DMA halves */
extern s32 m_reset;
extern s64 g_resetTicks;

extern char s_thpTag[4];
void DCFlushRange(void *, u32);
extern s32 m_cd_drive_status;
void GXDrawDone(void);
extern s32 PrepareReadyMessage;
extern s32 OldVIPostCallback;
void PlayControl(void);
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
static void AudioInit(void);
extern s32 rmode;
void Render_EndScene(void);
void OSSendMessage(void *, s32, s32);
s32 OSReceiveMessage(void *, s32 *, s32);
void OSRestoreInterrupts(s32);
extern s64 OSGetTime(void);
void GXSetNumTexGens();
void GXSetTevOp();
void GXSetTevOrder();
void VISetBlack(u8);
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
static void AudioCallback(void);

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

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data on
#pragma use_lmw_stmw on

/* Creates the MPEG player by running its initialization. */
void Mpeg_Create(void) {
    Mpeg_Init();
}

/* Prepares GX copy/clear state for movie playback, initializes the THP player and audio, and records the render mode. */
void Mpeg_Init(void) {
    u8 clearColor[4];
    u32 clearColorWord;
    u32 zero = 0;

    clearColor[0] = zero;
    clearColor[1] = zero;
    clearColor[2] = zero;
    clearColor[3] = 0xFF;
    GXSetDispCopyGamma(0);
    GXSetCopyFilter(0, 0, 0, 0);
    clearColorWord = *(u32 *)clearColor;
    GXSetCopyClear(&clearColorWord, 0xFFFFFF);
    GXSetCullMode(0);
    THPPlayerInit();
    AudioInit();
    m_rendermode = rmode;
}

/* Render mode description (the SDK's GXRenderModeObj); m_rendermode points at one. */
typedef struct GXRenderModeObj {
    u32 viTVmode;
    u16 fbWidth;
    u16 efbHeight;
    u16 xfbHeight;
    u16 viXOrigin;
    u16 viYOrigin;
    u16 viWidth;
    u16 viHeight;
    u32 xfbMode;
    u8 field_rendering;
    u8 aa;
    u8 sample_pattern[12][2];
    u8 vfilter[7];
    u8 pad_39[3];
} GXRenderModeObj;
#define RENDER_MODE ((GXRenderModeObj *)m_rendermode)

int tolower(int);
void GXSetViewport(f32 left, f32 top, f32 wd, f32 ht, f32 nearz, f32 farz);
s32 THPPlayerOpen(char *, void *);
s32 THPPlayerGetVideoInfo(void *);
s32 THPPlayerCalcNeedMemory(void);
s32 THPPlayerSetBuffer(s32);
s32 THPPlayerPrepare(s32, s8);
s32 THPPlayerPlay(void);
#pragma push
#pragma pool_data on
#pragma readonly_strings on
/* Opens the THP movie at `path` (normalising it to lowercase/forward slashes), centres it on screen, allocates its buffer and starts playback at the given volume. */
u32 Mpeg_StartMovie(char *path, f32 volume) {
    char *p = path;
    u16 screenW;
    u16 screenH;
    u32 memSize;
    u32 buffer;

    if (badMojo != 0) {
        return 0;
    }
    for (; *p != 0; p++) {
        *p = tolower(*p);
        if (*p == '\\') {
            *p = '/';
        }
    }
    if (THPPlayerOpen(path, 0) == 0) {
        OSPanic("THPPlay.c", 0x5D, "Fail to open the thp file\n");
    }
    screenW = RENDER_MODE->fbWidth;
    screenH = RENDER_MODE->efbHeight;
    GXSetViewport(0.0f, 0.0f, (f32)(u32)screenW, (f32)(u32)screenH, 0.0f, 1.0f);
    THPPlayerGetVideoInfo(m_videoInfo);
    m_movie_x = (u32)(RENDER_MODE->fbWidth - m_videoInfo[0]) >> 1; /* centre the movie */
    m_movie_y = (u32)(RENDER_MODE->efbHeight - m_videoInfo[1]) >> 1;
    memSize = THPPlayerCalcNeedMemory();
    buffer = OSAllocFromHeap(__OSCurrHeap, memSize);
    m_movie_buffer = buffer;
    if (buffer == 0) {
        OSPanic("THPPlay.c", 0x71, "Can't allocate the memory");
    }
    THPPlayerSetBuffer(m_movie_buffer);
    if (THPPlayerPrepare(0, 0) == 0) {
        OSPanic("THPPlay.c", 0x7A, "Fail to prepare\n");
    }
    THPPlayerPlay();
    m_movieVolume = (u32)(46.0f * volume);
}
#pragma pop

/* Tears down the movie player, restores the GX/AI state the game uses and waits out a few frames. */
void Mpeg_StopMovie(void) {
    extern u8 badMojo;
    extern s32 m_rendermode;
    extern s32 audio_restore_cb;
    extern s32 m_movie_buffer;
    GXRenderModeObj *mode;

    if (badMojo == 0) {
        THPPlayerStop();
        THPPlayerClose();
        GXSetNumChans(1);
        GXSetNumTexGens(1);
        GXSetNumTevStages(1);
        GXSetTevOrder(0, 0, 0, 4);
        GXSetTevOp(0, 0);
        GXSetDispCopyGamma(1);
        mode = (GXRenderModeObj *)m_rendermode;
        GXSetCopyFilter(mode->aa, (s32)mode->sample_pattern, 1, (s32)mode->vfilter);
        AIRegisterDMACallback((void *)audio_restore_cb);
        THPPlayerQuit();
        VIWaitForRetrace();
        Render_FlipBuffers();
        GXSetPixelFmt(1, 0);
        OSFreeToHeap(__OSCurrHeap, m_movie_buffer);
        VIWaitForRetrace();
        VIWaitForRetrace();
        VIWaitForRetrace();
        VIWaitForRetrace();
        Gfx_BeginScene();
        Gfx_EndScene();
        Render_FlipBuffers();
        VIWaitForRetrace();
        VIWaitForRetrace();
        VIWaitForRetrace();
        VIWaitForRetrace();
    }
}

/* Per-frame THP movie update: draws the current frame; returns 1 while playing, 0 when finished or on error. */
u32 Mpeg_Heartbeat(void) {
    s32 state;

    if (badMojo != 0) {
        return 0;
    }
    GXInvalidateVtxCache();
    THPPlayerDrawCurrentFrame(m_rendermode, m_movie_x, m_movie_y, m_videoInfo[0], m_videoInfo[1]);
    THPPlayerDrawDone();
    if (THPPlayerGetState() == THP_PLAYER_ERROR) {
        THPPlayerStop();
        THPPlayerClose();
        badMojo = 1;
        return 0;
    }
    state = THPPlayerGetState();
    return (u32) ((3 - state) | (state - 3)) >> 31;
}

/* Renders an MPEG frame by flipping the display buffers. */
void Mpeg_Render(void) {
    Render_FlipBuffers();
}

/* Intentionally empty: MPEG playback has nothing to tear down. */
void Mpeg_Destroy(void) {
}

/* Hooks the AI DMA callback, clears the current 0x3C0-byte sound buffer and starts audio DMA on it. */
static void AudioInit(void) {
    audio_restore_cb = AIRegisterDMACallback(AudioCallback);
    memset(SoundBuffer + SoundBufferNumber * 0x3C0, 0, 0x3C0);
    DCFlushRange(SoundBuffer + SoundBufferNumber * 0x3C0, 0x3C0);
    AIInitDMA(SoundBuffer + SoundBufferNumber * 0x3C0, 0x3C0, SoundBufferNumber);
    AIStartDMA();
}

/* Audio DMA callback: flips to the other 0x3C0-byte sound buffer, clears it, fills it
 * with the movie's audio output and starts the DMA of that buffer. */
static void AudioCallback(void) {
    s32 enabled = OSEnableInterrupts();
    s32 idx = SoundBufferNumber ^ 1;
    SoundBufferNumber = idx;
    memset(SoundBuffer + idx * 0x3C0, 0, 0x3C0);
    THPPlayerAudioOutput(SoundBuffer + SoundBufferNumber * 0x3C0, 0xF0, m_movieVolume);
    DCFlushRange(SoundBuffer + SoundBufferNumber * 0x3C0, 0x3C0);
    AIInitDMA(SoundBuffer + SoundBufferNumber * 0x3C0, 0x3C0, SoundBufferNumber);
    OSRestoreInterrupts(enabled);
}

