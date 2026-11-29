#include "common.h"

s8 AudioVoice_Create(void);
s32 AudioVoice_Init(void);
void AudioVoice_Destroy(void);
s8 Audio_Create_(void);
s32 Audio_Init_(void);
void Audio_Destroy_(void);
s8 AudioIT_Create(void);
s32 AudioIT_Init(void);
void AudioIT_Destroy(void);
void (*VoiceUpdate)(void);
void (*SongUpdate)(void);
#pragma optimization_level 1
static s8 g_init;
s8 AudioMIDI_Create(void);
s32 AudioMIDI_Init(void);
void AudioMIDI_Destroy(void);
s8 AudioMusic_Create(void);
s32 AudioMusic_Init(void);

/* Sets up the audio subsystems once; returns nonzero when audio is ready. */
s8 Audio_Create(void) {
    if (g_init == 0) {
        VoiceUpdate = NULL;
        SongUpdate = NULL;
        if (AudioMusic_Create() && AudioIT_Create() && AudioMIDI_Create() && AudioVoice_Create() && Audio_Create_()) {
            g_init = 1;
        }
    }
    return g_init;
}

s32 Audio_Init(void) {
    VoiceUpdate = NULL;
    SongUpdate = NULL;
    if ((s8)AudioMusic_Init() && (s8)AudioIT_Init() && (s8)AudioMIDI_Init() && (s8)AudioVoice_Init() && (s8)Audio_Init_()) {
        return 1;
    }
    return 0;
}

void Audio_Destroy(void) {
    VoiceUpdate = NULL;
    SongUpdate = NULL;
    AudioIT_Destroy();
    AudioMIDI_Destroy();
    AudioVoice_Destroy();
    Audio_Destroy_();
    g_init = 0;
}

void Audio_Update(s32 unused) {
    if (SongUpdate != NULL) {
        SongUpdate();
    }
    if (VoiceUpdate != NULL) {
        VoiceUpdate();
    }
}


#define LG_STATUS_ERROR  -1
