#include "common.h"
#include "audio_voice.h"

/* This file was built with read-only string literals. */
#pragma readonly_strings on

s32 MAllocA_(s32);
static inline u32 VoiceEndAddress(u32 offset, u32 start) { return start + offset; }
static inline u32 VoiceSampleRate(f32 scale, u32 rate, u32 pitch) { return (u32)(scale * ((f32)rate * (f32)pitch)); }
extern void (*DestroySongVoice)(void *);
void DCFlushRange(void *, u32);
void SetVoiceState_(void *, s32);
void StartVoice_(void *);
void SetVoiceVol_(void *, s32);
/* AX resamples to the 48 kHz DSP rate: pitch ratio = source rate / 48000. */
#define VOICE_RATE_SCALE (1.0f / 48000.0f)
s32 AudioVoice_Create_(void *, s32);
static void DestroyVoice_(void *);
u32 AXAcquireVoice(s32, void *, void *);
s32 OSDisableInterrupts(void);
s32 AudioVoice_Init_(void);
void AudioVoice_Destroy_(void);
void AXFXDelayCallback(void);
void OSReport(const char *, ...);
u32 MemCpyA_(u32, u32, u32);
void SetVoicePriority_(void *);
s8 SetVoiceRate_(void *);
void OSRestoreInterrupts(s32);
extern int AXFXDelayShutdown();
void ProcessVoice_(void);
u32 CreateSFX_(void *);
extern s32 g_silence;

/* Speaker level for each pan position (0 = hard left ... 127 = hard right), Q15:
   a constant-power (sine) curve. */
const u16 g_panTab[128] = {
    0x0000, 0x0B5B, 0x100F, 0x13AC, 0x16B7, 0x1965, 0x1BD2, 0x1E0C,
    0x201F, 0x2212, 0x23EA, 0x25AB, 0x2758, 0x28F3, 0x2A7F, 0x2BFD,
    0x2D6E, 0x2ED4, 0x302F, 0x3181, 0x32CB, 0x340C, 0x3545, 0x3678,
    0x37A4, 0x38CA, 0x39E9, 0x3B04, 0x3C19, 0x3D29, 0x3E35, 0x3F3C,
    0x403F, 0x413E, 0x423A, 0x4331, 0x4425, 0x4516, 0x4603, 0x46EE,
    0x47D5, 0x48B9, 0x499B, 0x4A7A, 0x4B56, 0x4C30, 0x4D08, 0x4DDD,
    0x4EB0, 0x4F81, 0x504F, 0x511C, 0x51E7, 0x52AF, 0x5376, 0x543B,
    0x54FE, 0x55BF, 0x567F, 0x573D, 0x57FA, 0x58B5, 0x596E, 0x5A26,
    0x5ADC, 0x5B91, 0x5C45, 0x5CF7, 0x5DA8, 0x5E58, 0x5F06, 0x5FB3,
    0x605F, 0x610A, 0x61B4, 0x625C, 0x6303, 0x63AA, 0x644F, 0x64F3,
    0x6596, 0x6638, 0x66D9, 0x6779, 0x6818, 0x68B6, 0x6954, 0x69F0,
    0x6A8B, 0x6B26, 0x6BBF, 0x6C58, 0x6CF0, 0x6D87, 0x6E1E, 0x6EB3,
    0x6F48, 0x6FDC, 0x706F, 0x7102, 0x7194, 0x7225, 0x72B5, 0x7344,
    0x73D3, 0x7462, 0x74EF, 0x757C, 0x7608, 0x7694, 0x771F, 0x77A9,
    0x7833, 0x78BC, 0x7944, 0x79CC, 0x7A53, 0x7ADA, 0x7B60, 0x7BE6,
    0x7C6B, 0x7CEF, 0x7D73, 0x7DF6, 0x7E79, 0x7EFC, 0x7F7D, 0x7FFF,
};

/* Voice volume scale (Q15) by the number of voices playing, so that the mix
   doesn't clip as more voices start. */
const u16 g_volTab[64] = {
    0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x727C, 0x6882, 0x60C2, 0x5A82,
    0x5555, 0x50F4, 0x4D2F, 0x49E6, 0x4700, 0x446B, 0x4219, 0x4000,
    0x3E16, 0x3C56, 0x3ABA, 0x393E, 0x37DD, 0x3694, 0x3561, 0x3441,
    0x3333, 0x3234, 0x3144, 0x3061, 0x2F89, 0x2EBD, 0x2DFA, 0x2D41,
    0x2C90, 0x2BE7, 0x2B45, 0x2AAA, 0x2A16, 0x2987, 0x28FE, 0x287A,
    0x27FB, 0x2780, 0x270A, 0x2697, 0x2629, 0x25BE, 0x2557, 0x24F3,
    0x2492, 0x2434, 0x23D8, 0x2380, 0x232A, 0x22D6, 0x2284, 0x2235,
    0x21E8, 0x219D, 0x2154, 0x210C, 0x20C7, 0x2083, 0x2040, 0x2000,
};

/* .sbss comes out in reverse definition order. */
static u8 *g_pFree;            /* singly linked through AudioVoice.next */
static s32 g_active;
static s32 g_speakers;
static s32 m_InitOnce;
static u8 g_reverb[192];               /* the two AXFX delays, one per aux bus */

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off
#pragma push

#pragma optimization_level 1
/* Reset all 32 audio voice slots (0x70 bytes each): store the slot id, mark
   the next-voice link as 0xFF (none) and clear the active field; then flag
   the voice system as initialized. */
s32 AudioVoice_Create_(void *unused0, s32 unused1) {
    u32 slot;
    for (slot = 0; slot < 32; slot++) {
        AUDIO_VOICE_FIELD(AXVoicePB *, pb, slot) = NULL;
        /* handle = slot, id = none; byte-indexed as in the original */
        *(u32 *)&g_voice[slot * sizeof(AudioVoice)] = slot;
        g_voice[slot * sizeof(AudioVoice) + AUDIO_VOICE_OFS(id)] = 0xFF;
    }
    m_InitOnce = 1;
    return 1;
}
void AXRegisterAuxACallback(void (*callback)(void), void *context);
void AXRegisterAuxBCallback(void (*callback)(void), void *context);
/* Resets the 32-voice pool into a free list, clears both reverb (AXFX delay) buses and registers their aux callbacks. */
s32 AudioVoice_Init_(void) {
    u32 i;
    for (i = 0; i < 32; i++) {
        SetVoiceState_(&g_voice[i * sizeof(AudioVoice)], 3);
        AUDIO_VOICE_FIELD(AudioVoice *, next, i) = (AudioVoice *)&g_voice[(i + 1) * sizeof(AudioVoice)];
    }
    AUDIO_VOICES[AUDIO_VOICE_COUNT - 1].next = NULL;
    g_pFree = g_voice;
    g_active = -1;
    if ((u32)m_InitOnce == 0) AudioVoice_Destroy_();
    m_InitOnce = 0;
    for (i = 0; i < 2; i++) {
        AXFX_DELAY_FIELD(delay[0], i) = 10;
        AXFX_DELAY_FIELD(delay[1], i) = 10;
        AXFX_DELAY_FIELD(delay[2], i) = 10;
        AXFX_DELAY_FIELD(feedback[0], i) = 0;
        AXFX_DELAY_FIELD(feedback[1], i) = 0;
        AXFX_DELAY_FIELD(feedback[2], i) = 0;
        AXFX_DELAY_FIELD(output[0], i) = 0;
        AXFX_DELAY_FIELD(output[1], i) = 0;
        AXFX_DELAY_FIELD(output[2], i) = 0;
        AXFXDelayInit(&AXFX_DELAYS[i]);
    }
    AXRegisterAuxACallback(AXFXDelayCallback, &AXFX_DELAYS[0]);
    AXRegisterAuxBCallback(AXFXDelayCallback, &AXFX_DELAYS[1]);
    return 1;
}
#pragma optimization_level 4
/* Unregisters the AX aux callbacks and shuts down both reverb delay effects. */
void AudioVoice_Destroy_(void) {
    AXRegisterAuxBCallback(0, 0);
    AXRegisterAuxACallback(0, 0);
    AXFXDelayShutdown(&AXFX_DELAYS[1]);
    AXFXDelayShutdown(&AXFX_DELAYS[0]);
}

/* Moves an SFX's sample data into a 32-byte-aligned heap block from the end of the heap
 * and points the SFX at it. 0x10-type (16-bit) sounds have their size and f8 halved. */
u32 CreateSFX_(void *arg) {
    SoundRecord *sfx = arg;
    volatile u32 sp8;
    u32 size = (sfx->size + 0x1F) & ~0x1F;

    sp8 = MAllocA_(size);
    if (sp8 == 0) {
        return 0;
    }
    DCFlushRange((void *)sfx->data, size);
    MemCpyA_(sp8, sfx->data, size);
    if (sfx->sampleBits == 0x10) {
        sp8 >>= 1;
        sfx->size >>= 1;
        sfx->loopOffset >>= 1;
    }
    sfx->data = sp8;
    return sp8;
}

#pragma push
#pragma optimization_level 1
/* Takes a voice slot off the free list, binds it to a freshly acquired AX voice and resets its state. */
u8 *GetVoice_(s32 owner, s32 priority) {
    AudioVoice *voice;
    u32 axVoice;
    s32 irq;

    if (g_pFree == NULL) {
        OSReport("g_pFree NULL\n");
        return NULL;
    }
    irq = OSDisableInterrupts();
    axVoice = AXAcquireVoice(priority, DestroyVoice_, g_pFree);
    if (axVoice == 0) {
        return NULL;
    }
    voice = (AudioVoice *)g_pFree;
    g_pFree = (u8 *)((AudioVoice *)g_pFree)->next;
    voice->next = NULL;
    *(u32 *)&voice->pb = axVoice;
    voice->owner = owner;
    voice->state = 3;
    voice->priority = priority;
    voice->freshStart = 1;
    voice->curVolume = -1;
    voice->curPan = -1;
    voice->curAux = -1;
    voice->playing = 0;
    voice->panDirty = 0;
    voice->auxDirty = 0;
    voice->auxSend = 0x7FFF;
    OSRestoreInterrupts(irq);
    return (u8 *)voice;
}
#pragma pop

/* AX voice parameter block fields written when a voice starts (unaligned, as in the AX PB). */
#pragma pack(push, 1)
typedef struct AXVoiceStartPB {
    u8 pad_00[0x1C];
    u32 updateFlags;   /* 0x1C: which PB sections the DSP should reload */
    u8 pad_20[0x120];
    u16 dspCtrlA;
    u16 dspCtrlB;
    u16 mixMode;       /* 0x144: 0x203 when the voice owner is set, else 0x13 */
    u16 dspCtrlC;
    u8 pad_148[0xA];
    u16 rampA;
    u8 pad_154[2];
    u16 rampB;
    u8 pad_158[2];
    u16 rampC;
    u8 pad_15C[2];
    u16 rampD;
    u8 pad_160[0x46];
    u16 loopFlag;      /* 0x1A6 */
    u16 format;        /* 0x1A8: 0x19 = 8-bit PCM, 0xA = 16-bit PCM */
    u32 loopAddr;      /* 0x1AA */
    u32 endAddr;       /* 0x1AE */
    u32 currentAddr;   /* 0x1B2 */
    u8 pad_1B6[0x20];
    u16 gain;
    u8 pad_1D8[6];
    u32 srcRatio;      /* 0x1DE */
    u16 srcPhase;
    u16 srcCoefA;
    u16 srcCoefB;
    u16 srcCoefC;
    u16 srcCoefD;
} AXVoiceStartPB;

#pragma optimization_level 1
/* Programs the AX voice of a sound voice (sample format, addresses, loop, pitch ratio, volume
   ramps) with interrupts disabled and flags it as playing. */
void StartVoice_(register void *voiceArg) {
    register AXVoiceStartPB *pb;
    register s32 intr;
    AudioVoice *voice = voiceArg;
    intr = OSDisableInterrupts();
    pb = (AXVoiceStartPB *)voice->pb;
    switch (voice->sampleBits) {
    case 8: pb->gain = 0x100; pb->format = 0x19; break;
    case 16: pb->gain = 0x800; pb->format = 0xA; break;
    default: pb->gain = 0; pb->format = 0; break;
    }
    pb->updateFlags |= 0x20000;
    pb->currentAddr = voice->sampleAddr;
    pb->endAddr = VoiceEndAddress(voice->sampleLength - 1, voice->sampleAddr);
    if (voice->loopOffset != -1) {
        pb->loopFlag = 1;
        pb->loopAddr = voice->sampleAddr + voice->loopOffset;
    } else {
        pb->loopFlag = 0;
        pb->loopAddr = g_silence;
        if (voice->sampleBits == 0x10) pb->loopAddr >>= 1;
    }
    pb->updateFlags |= 0x1000;
    pb->dspCtrlA = 0;
    pb->dspCtrlB = 2;
    pb->srcRatio = (u32)(VOICE_RATE_SCALE * ((f32)voice->sampleRate * (f32)voice->pitch));
    pb->srcPhase = 0;
    if (voice->freshStart != 0) {
        pb->srcCoefA = 0; pb->srcCoefB = 0;
        pb->srcCoefC = 0; pb->srcCoefD = 0;
        pb->updateFlags |= 0x40001;
    } else pb->updateFlags |= 0x80001;
    if (voice->owner != 0) pb->mixMode = 0x203;
    else pb->mixMode = 0x13;
    pb->rampA = 0; pb->rampB = 0;
    pb->rampC = 0; pb->rampD = 0;
    pb->updateFlags |= 2;
    pb->dspCtrlC = 1;
    pb->updateFlags |= 4;
    voice->freshStart = 0; voice->state = 1;
    OSRestoreInterrupts(intr);
}
extern void AXFreeVoice(void *);
/* Switches a voice slot between playing (1), paused (2) and released (3); releasing frees its AX voice and returns the slot to the free list. */
void SetVoiceState_(void *voiceArg, s32 state)
{
    AudioVoice *voice = voiceArg;
    s32 intr;
    s32 intrFree;
    AXVoicePB *pb;

    switch (state) {
    case 3:
        intr = OSDisableInterrupts();
        voice->state = 0;
        voice->id = 0xfe;
        if (voice->pb != NULL) {
            intrFree = OSDisableInterrupts();
            if (voice->pb->hwVoice) {
                AXFreeVoice(voice->pb);
            }
            voice->pb = NULL;
            OSRestoreInterrupts(intrFree);
        }
        voice->next = (AudioVoice *)g_pFree;
        g_pFree = (u8 *)voice;
        OSRestoreInterrupts(intr);
        break;
    case 2:
        voice->state = 2;
        voice->pb->running = 0;
        pb = voice->pb;
        pb->syncFlags = pb->syncFlags | 4;
        break;
    case 1:
        voice->state = 1;
        voice->pb->running = 1;
        pb = voice->pb;
        pb->syncFlags = pb->syncFlags | 4;
        break;
    }
}
/* Applies the voice's priority to its hardware voice, with interrupts disabled. */
void SetVoicePriority_(void *voiceArg) {
    AudioVoice *voice = voiceArg;
    s32 status = OSDisableInterrupts();
    AXSetVoicePriority((s32)voice->pb, voice->priority);
    OSRestoreInterrupts(status);
}

typedef struct VoiceHandle {
    u8 pad_00[0x14];
    AudioVoice *voice; /* 0x14 */
} VoiceHandle;

/* AX drop callback: returns the voice behind a handle to the free list (stopping its song voice if it has one). */
static void DestroyVoice_(void *handle) {
    AudioVoice *voice;
    unsigned int status;
    status = OSDisableInterrupts();
    voice = ((VoiceHandle *)handle)->voice;
    if (voice->owner == 0) DestroySongVoice(voice);
    voice->state = 0;
    voice->id = (u32)0xFD;
    voice->pb = NULL;
    voice->next = (AudioVoice *)g_pFree;
    g_pFree = (u8 *)voice;
    OSRestoreInterrupts(status);
}
/* Per-frame voice update: counts active voices, frees voices whose hardware voice has stopped,
   and ramps volume/pan/aux levels of the running ones toward their targets. */
void ProcessVoice_(void) {
    AudioVoice *v;
    s32 n;
    s32 f2;
    s32 flags;
    u8 c;

    g_active = -1;
    v = (AudioVoice *)g_voice;
    n = 0x20;
    while (n != 0) {
        c = v->state;
        v++;
        if (c == 1) {
            g_active += 1;
        }
        n -= 1;
    }
    v = (AudioVoice *)g_voice;
    n = 0x20;
    while (n != 0) {
        if (v->state == 1) {
            AXVoicePB *pb = v->pb;
            if (pb->running == 0) {
                if (v->owner == 0) {
                    ((void (*)(void *)) DestroySongVoice)(v);
                }
                flags = OSDisableInterrupts();
                v->state = 0;
                v->id = 0xFE;
                if (v->pb != NULL) {
                    f2 = OSDisableInterrupts();
                    if (v->pb->hwVoice != 0) {
                        AXFreeVoice(v->pb);
                    }
                    v->pb = NULL;
                    OSRestoreInterrupts(f2);
                }
                v->next = (AudioVoice *)g_pFree;
                g_pFree = (u8 *)v;
                OSRestoreInterrupts(flags);
            } else {
                pb->syncFlags |= 0x200;
                if (v->curVolume < 0) {
                    v->curVolume = (s16) ((v->volume * g_volTab[g_active]) >> 15);
                    pb->masterVol = v->curVolume;
                    pb->masterVolDelta = 0;
                } else {
                    s32 q = (((v->volume * g_volTab[g_active]) >> 15) - v->curVolume) / 160;
                    if (q != 0) {
                        u32 qq = q & 0xFFFF;
                        pb->masterVol = v->curVolume;
                        pb->masterVolDelta = qq;
                        v->curVolume = (s16) (v->curVolume + q * 0xA0);
                    } else {
                        v->curVolume = (s16) ((v->volume * g_volTab[g_active]) >> 15);
                        pb->masterVol = v->curVolume;
                        pb->masterVolDelta = 0;
                    }
                }
                if (v->panDirty != 0) {
                    v->panDirty = 0;
                    v->curPan = v->pan;
                    v->curSpan = v->span;
                    pb->volL = v->pan;
                    pb->volR = v->span;
                    pb->volLDelta = 0;
                    pb->volRDelta = 0;
                    pb->stateFlags &= ~0x8;
                    pb->syncFlags |= 0x12;
                }
                if (v->auxDirty != 0) {
                    v->auxDirty = 0;
                    v->curAux = v->aux;
                    v->curAuxSpan = v->auxSpan;
                    if (v->owner != 0) {
                        pb->aux1L = v->aux;
                        pb->aux1R = v->auxSpan;
                        pb->aux1LDelta = 0;
                        pb->aux1RDelta = 0;
                        pb->stateFlags &= ~0x800;
                    } else {
                        pb->aux0L = v->aux;
                        pb->aux0R = v->auxSpan;
                        pb->aux0LDelta = 0;
                        pb->aux0RDelta = 0;
                        pb->stateFlags &= ~0x40;
                    }
                    pb->syncFlags |= 0x12;
                }
            }
        }
        v++;
        n -= 1;
    }
}
/* Recomputes a voice's left/right pan levels and aux send levels from its volume and
   pan, and when they changed programs the hardware voice to ramp (in 160-step deltas)
   or jump to the new values. */
void SetVoiceVol_(void *voiceArg, s32 volume) {
    AudioVoice *voice = voiceArg;
    s32 inv;
    s16 deltaL;
    s16 deltaR;
    s32 levelL;
    s32 levelR;
    s32 pan;
    AXVoicePB *pb;
    u32 scaled;

    pb = voice->pb;
    if ((u32)pb == 0xFFFFFFFF) {
        return;
    }
    pan = 0x40;
    pb->syncFlags = pb->syncFlags & 0xFFFFFFEF;
    voice->panDirty = 0;
    voice->auxDirty = 0;
    if (g_speakers >= 1) {
        pan = ((voice->panRaw >> 9) & 0x7F) ^ 0x40;
    }
    inv = 0x7F - pan;
    volume = voice->baseVolume * volume;
    scaled = (u32)volume >> 15;
    levelL = g_panTab[inv];
    levelR = g_panTab[pan];
    levelL = (s32)(levelL * scaled) >> 17;
    levelR = (s32)(levelR * scaled) >> 17;
    if (levelL != voice->curPan || levelR != voice->curSpan) {
        pb->syncFlags = pb->syncFlags | 0x12;
        if (voice->curPan < 0) {
            deltaL = 0;
            voice->panDirty = 1;
            deltaR = 0;
        } else {
            deltaL = (s16)((levelL - voice->curPan) / 160);
            deltaR = (s16)((levelR - voice->curSpan) / 160);
        }
        voice->pan = (s16)levelL;
        voice->span = (s16)levelR;
        if ((deltaL | deltaR) != 0) {
            voice->panDirty = 1;
            pb->volLDelta = deltaL;
            pb->volRDelta = deltaR;
            pb->stateFlags = pb->stateFlags | 8;
        } else {
            pb->volL = (s16)levelL;
            pb->volR = (s16)levelR;
            pb->stateFlags = pb->stateFlags & 0xFFFFFFF7;
        }
    }
    if (voice->owner == 1) {
        return;
    }
    levelL = (u32)(levelL * voice->auxSend) >> 15;
    levelR = (u32)(levelR * voice->auxSend) >> 15;
    if (levelL != voice->curAux || levelR != voice->curAuxSpan) {
        pb->syncFlags = pb->syncFlags | 0x12;
        if (voice->curAux < 0) {
            deltaL = 0;
            voice->auxDirty = 1;
            deltaR = 0;
        } else {
            deltaL = (s16)((levelL - voice->curAux) / 160);
            deltaR = (s16)((levelR - voice->curAuxSpan) / 160);
        }
        voice->aux = (s16)levelL;
        voice->auxSpan = (s16)levelR;
        if ((deltaL | deltaR) != 0) {
            voice->auxDirty = 1;
            if (voice->owner != 0) {
                pb->aux1LDelta = deltaL;
                pb->aux1RDelta = deltaR;
                pb->stateFlags = pb->stateFlags | 0x800;
            } else {
                pb->aux0LDelta = deltaL;
                pb->aux0RDelta = deltaR;
                pb->stateFlags = pb->stateFlags | 0x40;
            }
        } else {
            if (voice->owner != 0) {
                pb->aux1L = (s16)levelL;
                pb->aux1R = (s16)levelR;
                pb->stateFlags = pb->stateFlags & 0xFFFFF7FF;
            } else {
                pb->aux0L = (s16)levelL;
                pb->aux0R = (s16)levelR;
                pb->stateFlags = pb->stateFlags & 0xFFFFFFBF;
            }
        }
    }
}
/* Derives the voice's playback rate from its source sample rate and pitch. If the rate is within
   the hardware range (96..192000 Hz) it is stored in the AX voice's parameter block and the
   block is flagged for update; returns 1 when accepted, 0 otherwise. */
s8 SetVoiceRate_(void *voiceArg)
{
  u32 sampleRate;
  AudioVoice *voice = (AudioVoice *) voiceArg;
  u32 rate;
  sampleRate = voice->sampleRate;
  rate = VoiceSampleRate(VOICE_RATE_SCALE, sampleRate, voice->pitch);
  if ((rate <= 0x2EE00) && (rate >= 0x60))
  {
    voice->pb->hwRate = rate;
    voice->pb->syncFlags |= 0x80000;
    return 1;
  }
  return 0;
}

/* Moves a voice's playback position to `offset` bytes into its sample data.
   Returns 1 on success, 0 if the offset is past the sample's length. */
s8 SetVoiceOffset_(AudioVoice *sample, u32 offset) {
    if (offset < sample->sampleLength) {
        AXVoicePB *voice = sample->pb;
        voice->currentAddr = sample->sampleAddr + offset;
        voice->syncFlags |= 0x1000; /* position changed */
        return 1;
    }
    return 0;
}
#pragma pop
void AXFXDelaySettings();
#pragma push
#pragma optimization_level 1
/* Sets one aux bus of the AX reverb (busIndex 0 or 1): its delay (at least 10) and level,
   the mix of the other bus, then recomputes the bus's delay settings. */
void SetReverb_(busIndex, mix, level, delay)
u32 busIndex;
u32 mix;
u32 level;
u32 delay;
{
    if (delay < 10) {
        delay = 10;
    }
    AXFX_DELAY_FIELD(delay[0], busIndex) = delay;
    AXFX_DELAY_FIELD(delay[1], busIndex) = delay;
    level = (level * 100) >> 15;
    AXFX_DELAY_FIELD(feedback[0], busIndex) = level;
    AXFX_DELAY_FIELD(feedback[1], busIndex) = level;
    if (busIndex == 1) {
        mix = (mix * 100) >> 15;
        AXFX_DELAYS[0].output[0] = mix;
        AXFX_DELAYS[0].output[1] = mix;
        AXFXDelaySettings(&AXFX_DELAYS[1]);
    } else {
        AXFX_DELAYS[1].output[0] = 100;
        AXFX_DELAYS[1].output[1] = 100;
        AXFXDelaySettings(&AXFX_DELAYS[0]);
    }
}
#pragma pop
typedef struct ITEntry { u8 pad0[0x12]; u8 flags; u8 pad13[0x30 - 0x13]; s32 unk30; u8 pad34[0x48 - 0x34]; u32 unk48; } ITEntry;
enum { IT_SAMPLE_FLAG_16BIT = 2 };
typedef struct ITModuleHeader {
    u8 pad_00[0x24];
    u16 sampleCount;
} ITModuleHeader;
typedef struct ITSampleHeader {
    u8 pad_00[0x12];
    u8 flags;
    u8 pad_13[0x30 - 0x13];
    s32 length;
    u8 pad_34[0x48 - 0x34];
    u32 sampleAddr;
} ITSampleHeader;
