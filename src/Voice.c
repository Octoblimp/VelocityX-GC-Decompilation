#include "common.h"
#include "audio_voice.h"

void SetVoiceState_(void *, s32);
void StartVoice_(void *);
s32 AudioVoice_Create_(void *, s32);
s32 AudioVoice_Init_(void);
void AudioVoice_Destroy_(void);
static void ProcessVoice(void);
extern void (*VoiceUpdate)(void);
void *memset(void *, s32, u32);
void *memcpy();
s32 FreeA_(s32);
void ProcessVoice_(void);
u32 CreateSFX_(void *);
u8 *GetVoice_(s32 isSong, s32 priority);
void SetVoiceVol_(void *voice, s32 volume);
void SetReverb_();

s8 SetVoiceRate_(void *);

/* .bss/.sbss are laid out in reverse definition order. */
static s32 g_freeSound;        /* head of the free g_sound record list (0xFFFFFFFF: none) */
static s32 g_sfxvol;
static s32 g_sfxState;
static u8 g_sound[0xFE * sizeof(SoundRecord)];  /* SOUND_RECORDS */
static u8 g_soundLst[0x100];   /* free-list links between g_sound records */
u8 g_voice[0xE00];      /* AUDIO_VOICES */
/* Speaker/audio-enabled flag (set by AudioVoice_Create and SetSpeakerMode). */
u8 g_speakers;
/* The song player's voice-release hook (set by the IT / MIDI players). */
void (*DestroySongVoice)(void *);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma push
#pragma dont_inline on
#pragma optimization_level 1

/* Clears the voice table, resets SFX volume to maximum and initialises the voices. */
void AudioVoice_Create(void) {
    s32 maxVolume;
    memset(&g_voice, 0, 0xE00);
    maxVolume = 0x7FFF;
    g_sfxvol = maxVolume;
    g_speakers = 1;
    AudioVoice_Create_(&g_voice, maxVolume);
}

/* Builds the free list of 0xFE sound slots (each links to the next, last ends with 0xFF), clears each slot's first word, and installs the voice update callback. */
s32 AudioVoice_Init(void)
{
    u32 slot;

    for (slot = 0; slot < 0xFE; slot++) {
        g_soundLst[slot] = slot + 1;
        SOUND_RECORDS[slot].data = 0;
    }
    g_soundLst[0xFD] = 0xFF;
    g_freeSound = 0;
    AudioVoice_Init_();
    VoiceUpdate = ProcessVoice;
    return 1;
}
/* Unhooks the per-frame voice update callback, then tears down the voice system. */
void AudioVoice_Destroy(void) {
    VoiceUpdate = 0;
    AudioVoice_Destroy_();
}

/* Stores the speaker/audio setting into the global audio-enabled flag. */
void SetSpeakerMode(u8 enabled) {
    g_speakers = enabled;
}

/* Configures the reverb bus with fixed default parameters (0x666, 0x28). */
void SetReverb(u32 bus, u32 mode) {
    u32 param2 = 0x28;
    u32 param1 = 0x666;
    SetReverb_(bus, mode, param1, param2);
}

/* Audio-thread entry point: updates every active audio voice. */
static void ProcessVoice(void) {
    ProcessVoice_();
}
/* Takes the first free sound slot, copies the 0x20-byte sound description desc into it, initialises it with CreateSFX_, and returns the slot's index + 1 (0 on failure). */
s32 CreateSFX(void *desc) {
    void *sound;
    u32 freeIdx;
    u8 next;

    if ((u32)g_freeSound == 0xFFFFFFFF) {
        return 0;
    }
    sound = &SOUND_RECORDS[g_freeSound];
    memcpy(sound, desc, sizeof(SoundRecord));
    if (!CreateSFX_(sound)) {
        return 0;
    }
    next = g_soundLst[g_freeSound];
    freeIdx = g_freeSound;
    g_freeSound = next;
    g_soundLst[freeIdx++] = 0xFF;
    return freeIdx;
}

/* Releases sound slot (handle-1): pushes it on the free list, clears its entry and frees the buffer. */
s8 DestroySFX(u32 handle)
{
  u32 oldFree;
  u32 *slot;
  u32 idx;
  int offset;
  idx = handle;
  idx--;
  if ((idx < 0xFE) && (SOUND_RECORDS[idx].data != 0))
  {
    oldFree = g_freeSound;
    offset = idx * 32;
    slot = (u32 *) (g_sound + offset);
    g_freeSound = idx;
    g_soundLst[idx] = oldFree;
    handle = *slot;
    *slot = 0;
    return FreeA_(handle);
  }
  return 0;
}

/* Sets the global SFX volume and applies it to every active voice (32 slots of 0x70 bytes) that is flagged as an SFX voice. */
void SetSFXVol(s32 vol) {
    AudioVoice *voice = AUDIO_VOICES;
    u32 remaining;
    g_sfxvol = vol;
    for (remaining = AUDIO_VOICE_COUNT; remaining != 0; remaining--, voice += 1) {
        if (voice->owner == 1 && voice->state == 1) {
            SetVoiceVol_(voice, g_sfxvol);
        }
    }
}
/* Switches the SFX system state (1 = playing, 2/3 = pause variants, 4 = restart all voices) and returns the previous state; 0 or the current state is a no-op query. */
s32 SetSFXState(s32 state) {
    u32 i;
    AudioVoice *voice;
    s32 oldState;

    if (state == 0 || state == g_sfxState) {
        return g_sfxState;
    }
    if (state != 1) {
        VoiceUpdate = 0;
    }
    voice = AUDIO_VOICES;
    switch (state) {
    case 2:
        for (i = 0x20; i != 0; voice++, i--) {
            if (voice->owner == 1 && voice->state == 1) {
                SetVoiceState_(voice, 2);
            }
        }
        break;
    case 3:
        for (i = 0x20; i != 0; voice++, i--) {
            if (voice->owner == 1 && voice->state != 0) {
                SetVoiceState_(voice, 2);
                voice->state = 3;
            }
        }
        break;
    case 4:
        for (i = 0x20; i != 0; voice++, i--) {
            if (voice->owner == 1) {
                voice->state = 3;
            }
        }
        voice = AUDIO_VOICES;
        /* fallthrough */
    case 1:
        for (i = 0x20; i != 0; voice++, i--) {
            if (voice->owner == 1) {
                if (voice->state == 2) {
                    SetVoiceState_(voice, 1);
                } else if (voice->state == 3) {
                    StartVoice_(voice);
                    SetVoiceVol_(voice, g_sfxvol);
                }
            }
        }
        state = 1;
        VoiceUpdate = ProcessVoice;
        break;
    }
    oldState = g_sfxState;
    g_sfxState = state;
    return oldState;
}
u32 GetVoice(u32 soundId, u8 voiceIndex) {
    SoundRecord *soundRecord;
    AudioVoice *voice;
    soundId--;
    if (soundId < 0xFE && SOUND_RECORDS[soundId].data != 0) {
        soundRecord = &SOUND_RECORDS[soundId];
        voice = (AudioVoice *)GetVoice_(1, voiceIndex * 2);
        if (voice != NULL) {
            voice->sound = soundRecord;
            voice->sampleAddr = soundRecord->data;
            voice->sampleLength = soundRecord->size;
            voice->loopOffset = soundRecord->loopOffset;
            voice->sampleRate = soundRecord->sampleRate;
            voice->pitch = 0x10000;
            voice->sampleBits = soundRecord->sampleBits;
            voice->volume = 0x7FFF;
            voice->baseVolume = soundRecord->volume;
            voice->auxSend = 0x7FFF;
            voice->panRaw = 0;
            voice->spanRaw = -0x7FFF;
            voice->id = soundId;
            voice->serial += 1;
            return voice->handle;
        }
    }
    return 0;
}
static inline u8 *GetVoicePtr(u32 id) {
    return (u8 *)&AUDIO_VOICES[(u8)id];
}


/* Releases the voice whose handle is voiceHandle (low byte = slot index) if the slot still holds that handle. */
void ReleaseVoice(u32 voiceHandle) {
    if (voiceHandle == AUDIO_VOICES[(u8)voiceHandle].handle) {
        SetVoiceState_(&AUDIO_VOICES[(u8)voiceHandle], 3);
    }
}
/* Sets the state of sound voice `voiceId` (its slot in g_voice, checked against the slot's id) and returns the state it is in afterwards. 1 = play, 2/3 = pause, 4 = restart. Returns 0 if the slot does not hold this voice. */
s32 SetVoiceState(u32 voiceId, s32 newState) {
    AudioVoice *voice;

    voice = &AUDIO_VOICES[(u8)voiceId];
    if (voice->handle == voiceId) {
        if (voice->state == newState) {
            return newState;
        }
        switch (newState) {
        case 1:
            if (*(volatile u8 *)&voice->state == 2) {
                SetVoiceState_(voice, 1);
                g_sfxState = 1;
            } else {
            case 4:
                StartVoice_(voice);
                SetVoiceVol_(voice, g_sfxvol);
                g_sfxState = 1;
            }
            break;
        case 2:
        case 3:
            SetVoiceState_(voice, 2);
            break;
        }
        return voice->state;
    }
    return 0;
}

/* Back to the file-start compiler settings. */
#pragma pop

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off

/* Sets the volume of the voice with the given handle and re-applies the SFX volume for type-1 voices; returns 1 if the handle is still valid, else 0. */
s32 SetVoiceVol(u32 voiceId, s32 volume) {
    u8 index = voiceId;
    AudioVoice *voice = &AUDIO_VOICES[index];
    if (voice->handle == voiceId) {
        voice->volume = volume;
        if (voice->state == 1) {
            SetVoiceVol_(voice, g_sfxvol);
        }
        return 1;
    }
    return 0;
}


/* Sets the (x, y) position of the voice identified by voiceId, if that voice is still live; re-applies the SFX volume for type-1 voices. Returns 1 if set, 0 if the id is stale. */
s32 SetVoicePos(u32 voiceId, s16 posX, s16 posY) {
    u8 index = voiceId;
    AudioVoice *voice = &AUDIO_VOICES[index];
    if (voice->handle == voiceId) {
        voice->panRaw = posX;
        voice->spanRaw = posY;
        if (voice->state == 1) {
            SetVoiceVol_(voice, g_sfxvol);
        }
        return 1;
    }
    return 0;
}


/* Sets the pitch (sample-rate value) of the voice identified by voiceId and refreshes its sample rate. Returns 1 on success, 0 if the id is stale or the update failed. */
s32 SetVoicePitch(u32 voiceId, s32 pitch) {
    u8 index = voiceId;
    AudioVoice *voice = &AUDIO_VOICES[index];
    if (voice->handle == voiceId) {
        voice->pitch = pitch;
        if (SetVoiceRate_(voice) != 0) {
            return 1;
        }
        SetVoiceState_(voice, 3);
    }
    return 0;
}
