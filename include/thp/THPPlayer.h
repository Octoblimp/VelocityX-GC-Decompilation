#ifndef THP_THPPLAYER_H
#define THP_THPPLAYER_H

/* The game's copy of the THP SDK THPPlayer sample: movie file header and player state. */

#include "dolphin/types.h"

#define THP_COMP_MAX 16
#define THP_VIDEO_COMP 0
#define THP_AUDIO_COMP 1

#define READ_BUFFER_NUM 10
#define DECODE_VIDEO_BUFFER_NUM 3
#define DECODE_AUDIO_BUFFER_NUM 3

/* THP_PLAYER_* states (THPPlayer.state) */
#define THP_PLAYER_STOP 0
#define THP_PLAYER_PREPARE 1
#define THP_PLAYER_PLAY 2
#define THP_PLAYER_PLAYED 3
#define THP_PLAYER_PAUSE 4
#define THP_PLAYER_ERROR 5

typedef struct THPHeader {
    char magic[4];             /* 0x00: "THP\0" */
    u32 version;               /* 0x04 */
    u32 bufSize;               /* 0x08: largest frame */
    u32 audioMaxSamples;       /* 0x0C */
    f32 frameRate;             /* 0x10 */
    u32 numFrames;             /* 0x14 */
    u32 firstFrameSize;        /* 0x18 */
    u32 movieDataSize;         /* 0x1C */
    u32 compInfoDataOffsets;   /* 0x20 */
    u32 offsetDataOffsets;     /* 0x24: frame offset table, 0 if none */
    u32 movieDataOffsets;      /* 0x28: first frame */
    u32 finalFrameDataOffsets; /* 0x2C */
} THPHeader;                   /* 0x30 */

typedef struct THPFrameCompInfo {
    u32 numComponents;            /* 0x00 */
    u8 frameComp[THP_COMP_MAX];   /* 0x04: THP_*_COMP per component */
} THPFrameCompInfo;               /* 0x14 */

typedef struct THPVideoInfo {
    u32 xSize; /* 0x00 */
    u32 ySize; /* 0x04 */
} THPVideoInfo;

typedef struct THPAudioInfo {
    u32 sndChannels;   /* 0x00 */
    u32 sndFrequency;  /* 0x04 */
    u32 sndNumSamples; /* 0x08 */
} THPAudioInfo;

typedef struct THPReadBuffer {
    u8 *ptr;         /* 0x00 */
    s32 frameNumber; /* 0x04 */
} THPReadBuffer;

typedef struct THPTextureSet {
    u8 *ytexture;    /* 0x00 */
    u8 *utexture;    /* 0x04 */
    u8 *vtexture;    /* 0x08 */
    s32 frameNumber; /* 0x0C */
} THPTextureSet;

typedef struct THPAudioBuffer {
    s16 *buffer;     /* 0x00 */
    s16 *curPtr;     /* 0x04 */
    u32 validSample; /* 0x08 */
    s32 frameNumber; /* 0x0C */
} THPAudioBuffer;

typedef struct THPPlayer {
    u8 fileInfo[0x3C];                 /* 0x000: DVDFileInfo */
    THPHeader header;                  /* 0x03C */
    THPFrameCompInfo compInfo;         /* 0x06C */
    THPVideoInfo videoInfo;            /* 0x080 */
    THPAudioInfo audioInfo;            /* 0x088 */
    void *thpWork;                     /* 0x094: decoder work area */
    s32 open;                          /* 0x098 */
    u8 state;                          /* 0x09C: THP_PLAYER_* */
    u8 internalState;                  /* 0x09D */
    u8 playFlag;                       /* 0x09E: bit 0 = loop */
    u8 audioExist;                     /* 0x09F */
    s32 dvdError;                      /* 0x0A0 */
    s32 videoError;                    /* 0x0A4 */
    s32 onMemory;                      /* 0x0A8: whole movie loaded into memory */
    u8 *movieData;                     /* 0x0AC */
    s32 initOffset;                    /* 0x0B0 */
    s32 initReadSize;                  /* 0x0B4 */
    u32 initReadFrame;                 /* 0x0B8: unsigned (frame % numFrames uses divwu) */
    u8 pad_BC[4];
    s64 retraceCount;                  /* 0x0C0 */
    s32 prevCount;                     /* 0x0C8 */
    s32 curCount;                      /* 0x0CC */
    s32 videoDecodeCount;              /* 0x0D0 */
    s32 curVideoNumber;                /* 0x0D4 */
    s32 curAudioNumber;                /* 0x0D8 */
    THPTextureSet *dispTextureSet;     /* 0x0DC */
    THPAudioBuffer *playAudioBuffer;   /* 0x0E0 */
    THPReadBuffer readBuffer[READ_BUFFER_NUM];             /* 0x0E4 */
    THPTextureSet textureSet[DECODE_VIDEO_BUFFER_NUM];     /* 0x134 */
    THPAudioBuffer audioBuffer[DECODE_AUDIO_BUFFER_NUM];   /* 0x164 */
    u8 pad_194[4];
} THPPlayer; /* 0x198 */

/* The player instance; kept as raw bytes (typing the global changes codegen). */
extern u8 ActivePlayer[];
#define THP_PLAYER ((THPPlayer *)ActivePlayer)

#endif
