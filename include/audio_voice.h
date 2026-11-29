#ifndef AUDIO_VOICE_H
#define AUDIO_VOICE_H

/* Sound voice slots (g_voice) and the AX state they drive. */

#include "dolphin/types.h"

#define AUDIO_VOICE_COUNT 32

/* A loaded sound effect (g_sound, 0x20 bytes each; CreateSFX copies the caller's description in). */
typedef struct SoundRecord {
    u32 data;         /* 0x00: sample data; ARAM address once CreateSFX_ has copied it */
    u32 size;         /* 0x04: bytes (samples after CreateSFX_ for 16-bit) */
    s32 loopOffset;   /* 0x08: -1 = no loop */
    u32 sampleRate;   /* 0x0C */
    u8 pad_10;
    u8 sampleBits;    /* 0x11: 8 or 16 */
    u16 volume;       /* 0x12 */
    u8 pad_14[0xC];
} SoundRecord; /* 0x20 */

/* Hardware voice parameter block (AX voice), only the fields the voice mixer touches.
   Packed: the AX PB has unaligned words (hwRate). */
#pragma pack(push, 1)
typedef struct AXVoicePB {
    u8 pad_00[0x0C];
    u32 hwVoice;
    u8 pad_10[0x0C];
    u32 syncFlags;
    u8 pad_20[0x124];
    u16 stateFlags;
    u16 running;
    u8 pad_148[2];
    s16 volL;
    s16 volLDelta;
    s16 volR;
    s16 volRDelta;
    s16 aux0L;
    s16 aux0LDelta;
    s16 aux0R;
    s16 aux0RDelta;
    s16 aux1L;
    s16 aux1LDelta;
    s16 aux1R;
    s16 aux1RDelta;
    u8 pad_162[0x3A];
    s16 masterVol;
    u16 masterVolDelta;
    u8 pad_1A0[0x12];
    u32 currentAddr;  /* 0x1B2: play position */
    u8 pad_1B6[0x28];
    u32 hwRate;       /* 0x1DE: unaligned sample-rate ratio */
} AXVoicePB;
#pragma pack(pop)

/* Sound voice slot (0x70 bytes); free slots are chained through `next`. */
typedef struct AudioVoice {
    union {
        u32 handle;       /* 0x00: the four bytes below; low byte = slot index */
        struct {
            u8 owner;     /* 0x00: 1 = sound effect (SetSFXVol/SetSFXState), 0 = song voice */
            u8 id;        /* 0x01: sound id, 0xFF/0xFE/0xFD = none */
            u8 serial;    /* 0x02: bumped each time the slot is reused */
            u8 slot;      /* 0x03: index in g_voice */
        };
    };
    struct AudioVoice *next; /* 0x04 */
    u8 pad_08[0x08];
    SoundRecord *sound; /* 0x10: g_sound record it plays */
    u8 priority;      /* 0x14 */
    u8 state;         /* 0x15: 0 free, 1 playing, 2 paused, 3 stopped */
    u8 pad_16[0xA];
    u32 sampleAddr;   /* 0x20: ARAM address of the sample data */
    u32 loopOffset;   /* 0x24: loop start offset, -1 = no loop */
    u32 sampleLength; /* 0x28 */
    u8 sampleBits;    /* 0x2C: 8 or 16 */
    u8 pad_2D[3];
    u32 sampleRate;   /* 0x30 */
    u32 pitch;        /* 0x34: 0x10000 = 1.0 */
    s32 volume;       /* 0x38 */
    s32 baseVolume;   /* 0x3C */
    u32 panRaw;       /* 0x40 */
    s32 spanRaw;      /* 0x44 */
    u32 auxSend;      /* 0x48 */
    u8 pad_4C[4];
    AXVoicePB *pb;    /* 0x50 */
    u8 freshStart;    /* 0x54: voice not started yet, so its envelope is reset on start */
    u8 playing;       /* 0x55: cleared when the voice is acquired */
    u8 panDirty;
    u8 auxDirty;
    u8 pad_58[2];
    s16 curVolume;    /* 0x5A */
    u8 pad_5C[4];
    s16 pan;          /* 0x60 */
    s16 span;
    s16 curPan;
    s16 curSpan;
    s16 aux;
    s16 auxSpan;
    s16 curAux;
    s16 curAuxSpan;
} AudioVoice; /* 0x70 */

/* One AX delay effect (the SDK's AXFX_DELAY); g_reverb holds two, one per aux bus. */
typedef struct AXFXDelay {
    u32 currentSize[3];     /* 0x00 */
    u32 currentPos[3];      /* 0x0C */
    u32 currentFeedback[3]; /* 0x18 */
    u32 currentOutput[3];   /* 0x24 */
    s32 *left;              /* 0x30 */
    s32 *right;             /* 0x34 */
    s32 *sur;               /* 0x38 */
    s32 delay[3];           /* 0x3C: ms, at least 10 */
    s32 feedback[3];        /* 0x48: percent */
    s32 output[3];          /* 0x54: percent */
} AXFXDelay; /* 0x60 */

/* Both kept as raw bytes (other units declare them that way). */
extern u8 g_voice[0xE00];
#define AUDIO_VOICES ((AudioVoice *)g_voice)
#define SOUND_RECORDS ((SoundRecord *)g_sound)
#define AXFX_DELAYS ((AXFXDelay *)g_reverb)

/* Field of slot i as ((type *)(base + field offset))[i * stride]: the form the original code
   used (indexing the slot first gives a different add order). */
#define AUDIO_VOICE_OFS(field) ((u32)&((AudioVoice *)0)->field)
#define AUDIO_VOICE_FIELD(type, field, i)     (((type *)(g_voice + AUDIO_VOICE_OFS(field)))[(i) * (sizeof(AudioVoice) / sizeof(type))])
#define AXFX_DELAY_OFS(field) ((u32)&((AXFXDelay *)0)->field)
#define AXFX_DELAY_FIELD(field, i)     (((s32 *)(g_reverb + AXFX_DELAY_OFS(field)))[(i) * (sizeof(AXFXDelay) / sizeof(s32))])

#endif
