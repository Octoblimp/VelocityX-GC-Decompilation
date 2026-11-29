/* SoundManager: 3D sound sources and listeners, SFX, songs and music, and the
   music actions. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */

#include "common.h"
#include "world.h"

#pragma use_lmw_stmw on

typedef struct SoundListenerData {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
} SoundListenerData;
typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Struct16 {
    u32 d[4];
} Struct16;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

extern f32 g_fDeltaTimeMS;
extern Struct64 g_identity;
extern u8 g_zeroVector[32];

u8 FloatsEqual(f32, f32, f32);
void XformVecOrientation(void *, void *, void *);
void *memcpy();
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECSquareMag(f32 *a);
void Dprintf(void *, ...);
f32 DistanceXYZ(f32 *, f32 *, f32 *);
void *memset(void *, int, unsigned long);

typedef enum SoundListenerComponent {
    SOUND_LISTENER_POSITION = 5,
    SOUND_LISTENER_SECONDARY_POSITION = 6,
    SOUND_LISTENER_ORIENTATION = 7
} SoundListenerComponent;

/* One of the 100 positional sound sources (0x50 bytes, g_sources). */
typedef struct SoundSource {
    Vec4Words position;     /* 0x00 */
    Vec4Words velocity;     /* 0x10 */
    f32 pitch;              /* 0x20: pitch scale, 1.0 = normal */
    f32 volume;             /* 0x24: 0 = silent (the source is not updated) */
    s32 soundId;            /* 0x28 */
    s32 voice;              /* 0x2C: -1 = none */
    u32 looping;            /* 0x30: also "slot in use" */
    f32 minDistance;        /* 0x34: full volume inside */
    f32 maxDistance;        /* 0x38: silent beyond */
    f32 curPitch;           /* 0x3C: as last sent to the voice */
    f32 curVolume;          /* 0x40 */
    u32 curPan;             /* 0x44 */
    s8 paused;              /* 0x48: copy of the pause flag */
    s8 play;                /* 0x49: set by SoundSource_Play */
    u8 pad4A[6];
} SoundSource;
#define SOUND_SOURCE_MAX 100
/* One of the 32 music tracks (0x28 bytes, g_tracks). */
typedef struct SoundTrack {
    s32 active;             /* 0x00 */
    f32 volume;             /* 0x04 */
    f32 targetVolume;       /* 0x08 */
    f32 fadeTime;           /* 0x0C: ms left to reach targetVolume */
    u8 pad10[0x28 - 0x10];
} SoundTrack;
#define TRACK(off) ((SoundTrack *)(g_tracks + (off)))

/* A track entry of a music change action (0x28 bytes). */
typedef struct MusicTrackChange {
    s32 track;              /* 0x00 */
    u32 active;             /* 0x04 */
    f32 fadeTime;           /* 0x08: > 0: fade the track over this many ms */
    u8 pad0C[0x28 - 0xC];
} MusicTrackChange;

/* The data of a music change action. A fade time of 0 applies the value at once. */
typedef struct MusicChangeAction {
    f32 volume;             /* 0x00 */
    f32 volumeFade;         /* 0x04 */
    f32 pitch;              /* 0x08 */
    f32 pitchFade;          /* 0x0C */
    f32 tempo;              /* 0x10 */
    f32 tempoFade;          /* 0x14 */
    u32 setOrder;           /* 0x18: MUSIC_SET_ORDER sets the order */
    u32 order;              /* 0x1C */
    u32 orderMode;          /* 0x20: MUSIC_ORDER_LOOP or not */
    u32 trackCount;         /* 0x24 */
    u8 pad28[4];
    MusicTrackChange tracks[1]; /* 0x2C */
} MusicChangeAction;
#define MUSIC_SET_ORDER 0x29
#define MUSIC_ORDER_LOOP 0x27
/* A listener (one per camera, 0x90 bytes, g_listener). */
typedef struct SoundListenerEntry {
    Struct16 pos;           /* 0x00 */
    Struct16 prevPos;       /* 0x10 */
    Struct16 a;             /* 0x20: default orientation rows */
    Struct16 b;             /* 0x30 */
    Struct16 c;             /* 0x40 */
    Struct64 m;             /* 0x50: the camera's orientation */
} SoundListenerEntry;
#define LISTENERS ((SoundListenerEntry *)g_listener)

extern void (*SetMusicPitch)(u32);
extern void (*SetMusicTempo)(u32);
extern void (*SetMusicTrackVol)(u32, u32);
extern void (*SetMusicOrder)(u8, s8);
extern void (*SetMusicState)(s32);

/* .sbss comes out in reverse definition order. */
s32 g_numListeners;
static u8 *g_sources;
static s32 g_nextSource;
static s32 g_tracks;
static u8 g_paused;
static s8 g_songLoaded;
s32 g_sscount;

/* .bss comes out in reverse definition order. */
u8 g_listener[4 * sizeof(SoundListenerEntry)];
/* Three music fade slots of {volume, target, time left}; [0] is the global music volume. */
static f32 g_globalMusic[12];

s8 SetVoiceVol(void *, s32);
s8 SetVoicePitch(void *, s32);
s8 SetVoicePos(void *, s32, s32);
void SetVoiceState(s32, s32);
s32 GetVoice(s32, u8);
s32 Audio_Init();
u32 Allocate(s32, s32, void *);
void ReleaseVoice(s32);
void SetMusicVol();
void CreateMusic(void);
void OSRestoreInterrupts(s32);
BOOL OSDisableInterrupts(void);
void Deallocate(void *);
void Audio_Destroy(void);
void SFX_Heartbeat(void);
void MusicHearbeat(void);
s32 rand(void);

#pragma readonly_strings on
/* Initialises the audio system and allocates the sound-source and track tables. */
void SoundManager_Create(void) {
    extern s8 Audio_Create(void);
    extern s32 printf(const char *, ...);
    extern s32 g_tracks;
    Dprintf("SoundManager_Create()");
    if (Audio_Create() == 0) {
        printf("AudioManager :: Audio_Create Failed\n");
    }
    Dprintf("SoundManager_Create() 1");
    g_songLoaded = 0;
    g_sources = (u8 *)Allocate(0x1F40, 0, "");
    g_tracks = Allocate(0x500, 0, "");
}

/* Initializes the audio system and resets the sound manager state: the global
   music slot, the listener (zeroed position, default orientation), all 100
   sound sources and all 32 sound tracks. */
void SoundManager_Init(void)
{
    /* identity orientation rows, copied as words (0x3F800000 = 1.0f) */
    Struct16 orientRow0 __attribute__((aligned(16))) = {0x3F800000, 0, 0, 0};
    Struct16 orientRow1 = {0, 0x3F800000, 0, 0};
    Struct16 orientRow2 = {0, 0, 0x3F800000, 0};
    SoundListenerEntry *listener;
    f32 zero;
    f32 defaultVolume;
    u32 i;
    Audio_Init();
    memset(g_globalMusic, 0, 0x24);
    g_globalMusic[0] = 1.0f;
    listener = (SoundListenerEntry *)g_listener;
    listener->prevPos = *(Struct16 *)g_zeroVector;
    listener->pos = *(Struct16 *)g_zeroVector;
    listener->a = orientRow0;
    listener->b = orientRow1;
    listener->c = orientRow2;
    listener->m = g_identity;
    g_numListeners = 0;
    memset(g_sources, 0, 0x1F40);
    zero = 0.0f;
    for (i = 0; i < 100; i++) {
        ((SoundSource *)g_sources)[i].voice = -1;
        ((SoundSource *)g_sources)[i].volume = zero;
    }
    g_nextSource = 0;
    memset((void *)g_tracks, 0, 0x500);
    defaultVolume = 1.0f;
    for (i = 0; i < 32; i++) {
        ((SoundTrack *)g_tracks)[i].volume = defaultVolume;
        ((SoundTrack *)g_tracks)[i].active = 1;
    }
    g_paused = 0;
}

/* Shuts down audio and frees the sound source and music track tables. */
void SoundManager_Destroy(void) {
    extern u8 *g_sources;
    extern s32 g_tracks;
    Audio_Destroy();
    Deallocate(g_sources);
    Deallocate((void *)g_tracks);
}

typedef enum SoundSourceProp {
    SOUND_SOURCE_VOLUME = 0,
    SOUND_SOURCE_PITCH = 1,
    SOUND_SOURCE_MIN_DISTANCE = 2,
    SOUND_SOURCE_MAX_DISTANCE = 3,
    SOUND_SOURCE_POSITION = 5,
    SOUND_SOURCE_VELOCITY = 6,
    SOUND_SOURCE_SOUND_ID = 8
} SoundSourceProp;


/* Copies a property value (position, velocity, volume, pitch, sound ID, or
 * attenuation distances) into the specified sound source slot. */
void SoundSource_Set(s32 sourceIndex, s32 prop, void *value) {
    switch (prop) {
    case SOUND_SOURCE_POSITION:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].position, value, sizeof(Vec4Words));
        break;
    case SOUND_SOURCE_VELOCITY:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].velocity, value, sizeof(Vec4Words));
        break;
    case SOUND_SOURCE_VOLUME:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].volume, value, sizeof(f32));
        break;
    case SOUND_SOURCE_PITCH:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].pitch, value, sizeof(f32));
        break;
    case SOUND_SOURCE_SOUND_ID:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].soundId, value, sizeof(s32));
        break;
    case SOUND_SOURCE_MIN_DISTANCE:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].minDistance, value, sizeof(f32));
        break;
    case SOUND_SOURCE_MAX_DISTANCE:
        memcpy(&((SoundSource *)g_sources)[sourceIndex].maxDistance, value, sizeof(f32));
        break;
    }
}

#pragma opt_dead_assignments off
/* Finds a free slot in the 100-entry sound source pool (round-robin from the
 * last allocation), initialises it with defaults and returns its index, or -1 if full. */
s32 SoundManager_CreateSource(s32 keyed) {
    u32 start = g_nextSource;
    SoundSource *sources = (SoundSource *)g_sources;
    SoundSource *p;
    SoundSource *position;
    s32 index;

    while (!(g_nextSource < 100u && sources[g_nextSource].looping == 0)) {
        g_nextSource = g_nextSource + 1;
        if (g_nextSource >= 100u) {
            g_nextSource = 0;
        }
        if (g_nextSource == start) {
            return -1;
        }
    }
    {
    s32 neg = -1;
    f32 maxDistance;
    f32 minDistance;
    f32 volume = 0.0f;
    f32 pitch = 1.0f;
    u8 z = 0;
    SoundSource *q;

    minDistance = 100.0f;
    maxDistance = 500.0f;
    p = &((SoundSource *)g_sources)[g_nextSource];
    p->looping = keyed;
    p = &((SoundSource *)g_sources)[g_nextSource];
    position = p;
    p->velocity = *(Vec4Words *)g_zeroVector;
    p = &((SoundSource *)g_sources)[g_nextSource];
    p->position = position->velocity;
    p = &((SoundSource *)g_sources)[g_nextSource];
    p->voice = neg;
    p = &((SoundSource *)g_sources)[g_nextSource];
    p->soundId = neg;
    p = &((SoundSource *)g_sources)[g_nextSource];
    p->pitch = pitch;
    p = &((SoundSource *)g_sources)[g_nextSource];
    p->volume = volume;
    p = &((SoundSource *)g_sources)[g_nextSource];
    q = p;
    q->minDistance = minDistance;
    p = &((SoundSource *)g_sources)[g_nextSource];
    q = p;
    q->maxDistance = maxDistance;
    /* the flags are stored through byte offsets (paused, play); the field form changes register allocation */
    (g_sources + g_nextSource * 0x50)[0x48] = z;
    (g_sources + g_nextSource * 0x50)[0x49] = z;
    index = g_nextSource + 1;
    g_nextSource = index;
    return index - 1;
    }
}
static inline void MusicFade_Step(f32 *v, s32 type) {
    f32 zero = 0.0f;
    if (v[2] > zero && v[0] != v[1]) {
        v[0] = (v[1] - v[0]) * (g_fDeltaTimeMS / v[2]) + v[0];
        v[2] -= g_fDeltaTimeMS;
        if (v[0] < zero) v[0] = zero;
        switch (type) {
        case 0:
            SetMusicVol((u32)(32767.0f * v[0]));
            break;
        case 1:
            SetMusicPitch((u32)(65536.0f * v[0]));
            break;
        case 2:
            SetMusicTempo((u32)(65536.0f * v[0]));
            break;
        }
    }
}

/* Per-tick sound update: runs SFX and music heartbeats with interrupts disabled. */
void SoundManager_Heartbeat(void) {
    s32 interruptState = OSDisableInterrupts();
    SFX_Heartbeat();
    MusicHearbeat();
    OSRestoreInterrupts(interruptState);
}

/* Updates one positional sound source: finds the nearest listener, sets voice
 * volume (distance falloff), pitch (doppler-like) and pan, and acquires or
 * releases the voice as the source enters or leaves audible range. */
void SFX_ProcessSource(u32 idx) {
    SoundSource *src;
    f32 *lis;
    f32 minDist;
    f32 vol;
    f32 pitch;
    f32 dir[4] __attribute__((aligned(16)));
    f32 sub[4] __attribute__((aligned(16)));
    f32 d[4] __attribute__((aligned(16)));
    u32 i;
    s32 pan;
    s32 raw;
    s8 paused;

    src = &((SoundSource *)g_sources)[idx];
    paused = g_paused;
    if (paused && src->paused && src->volume > 0.0f) {
        if (src->voice > 0) {
            SetVoiceVol((void *)src->voice, 0);
        }
        src->curVolume = 0.0f;
        return;
    }
    if (src->volume > 0.0f) {
        minDist = 99999.9f;
        for (i = 0; i <= g_numListeners; i++) {
            DistanceXYZ((f32 *)&LISTENERS[i].pos, (f32 *)&src->position, d);
            if (minDist > d[0]) {
                minDist = d[0];
            }
        }
        if (minDist < src->maxDistance) {
            if (src->voice == -1) {
                if (src->looping != 0 || src->play != 0) {
                    src->play = 0;
                    src->voice = GetVoice(src->soundId, 5);
                    if (src->voice != 0) {
                        SetVoiceState(src->voice, 1);
                        src->curPan = 0;
                        src->curVolume = src->curPitch = 1.0f;
                    } else {
                        src->voice = -1;
                        return;
                    }
                } else {
                    return;
                }
            }
            if (minDist < src->minDistance) {
                vol = 32767.0f * src->volume;
            } else {
                f32 range = src->maxDistance - src->minDistance;
                vol = (32767.0f * src->volume * (range - (minDist - src->minDistance))) / range;
            }
            if (!FloatsEqual(src->curVolume, vol, 0.0002f)) {
                if (!SetVoiceVol((void *)src->voice, (u32)vol)) {
                    goto release;
                }
                src->curVolume = vol;
            }
            if (g_numListeners != 0) {
                g_sscount++;
                if (SetVoicePitch((void *)src->voice, (s32)(65536.0f * src->pitch)) &&
                    SetVoicePos((void *)src->voice, 0, -0x7FFF)) {
                    return;
                }
                goto release;
            }
            if (0.0f != src->pitch) {
                f32 dot;
                PSVECSubtract((s32)g_listener, (s32)src, sub);
                XformVecOrientation(&LISTENERS[0].m, sub, dir);
                dot = PSVECDotProduct(g_zeroVector, dir);
                if (minDist) {
                    pitch = (343.0f * src->pitch) / (0.1f * (dot / minDist) + 343.0f);
                } else {
                    pitch = (343.0f * src->pitch) / (0.1f * dot + 343.0f);
                }
                if (pitch < 0.0f) {
                    pitch = 1.0e-7f;
                }
                if (!FloatsEqual(pitch, src->curPitch, 0.0001f)) {
                    if (!SetVoicePitch((void *)src->voice, (u32)(65536.0f * pitch))) {
                        goto release;
                    }
                    src->curPitch = pitch;
                }
            } else {
                if (!SetVoicePitch((void *)src->voice, 0x10000)) {
                    goto release;
                }
                src->curPitch = 1.0f;
            }
            if (dir[0] && dir[1] && dir[2] &&
                PSVECSquareMag(dir)) {
                PSVECNormalize(dir, dir);
            }
            raw = (s32)(26213.6f * dir[0]);
            pan = (s16)raw;
            if (src->curPan != pan) {
                if (!SetVoicePos((void *)src->voice, raw, -0x7FFF)) {
                    goto release;
                }
                src->curPan = pan;
            }
            return;
        }
    }
    if (src->voice != -1) {
        ReleaseVoice(src->voice);
release:
        src->voice = -1;
        src->volume = 0.0f;
    }
}

void SFX_ProcessSource(u32);
/* Per-frame update: reset the active sound-source count and refresh all 100 3D sources. */
void SFX_Heartbeat(void) {
    extern s32 g_sscount;
    u32 sourceIndex;
    g_sscount = 0;
    sourceIndex = 0;
    do {
        SFX_ProcessSource(sourceIndex);
        sourceIndex++;
    } while (sourceIndex < 100);
}

/* Per-frame music update: steps the three global music fades, then ramps each
   active track's volume toward its target over the remaining fade time. */
void MusicHearbeat(void) {
    s32 off;
    u32 trackIdx;

    if ((s8)g_paused != 0) return;

    MusicFade_Step(&g_globalMusic[0], 0);
    MusicFade_Step(&g_globalMusic[3], 1);
    MusicFade_Step(&g_globalMusic[6], 2);
    for (trackIdx = 0, off = 0; trackIdx < 32; trackIdx++, off += 0x28) {
        f32 *track = (f32 *)(g_tracks + off);
        if (*(u32 *)track != 0) {
            f32 fadeTimeLeft;
            fadeTimeLeft = track[3];
            if (fadeTimeLeft > 0.0f && track[1] != track[2]) {
                track[1] += (g_fDeltaTimeMS / fadeTimeLeft) * (track[2] - track[1]);
                TRACK(off)->fadeTime -= g_fDeltaTimeMS;
                if (TRACK(off)->volume < 0.0f) TRACK(off)->volume = 0.0f;
                SetMusicTrackVol(trackIdx, (u32)(32767.0f * TRACK(off)->volume));
            }
        }
    }
}
/* Stores a camera position or orientation matrix in a listener slot. */
void SoundListener_Set(s32 listenerIndex, SoundListenerComponent component, SoundListenerData *data) {
    SoundListenerData *destination;
    switch (component) {
    case SOUND_LISTENER_POSITION:
        destination = (SoundListenerData *)&LISTENERS[listenerIndex].pos;
        *destination = *data;
        return;
    case SOUND_LISTENER_SECONDARY_POSITION:
        /* the offset is added to the table before the index (the register order depends on it) */
        destination = (SoundListenerData *)((unsigned)g_listener + 0x10 + listenerIndex * sizeof(SoundListenerEntry));
        *destination = *data;
        return;
    case SOUND_LISTENER_ORIENTATION:
        memcpy(&LISTENERS[listenerIndex].m, data, sizeof(Struct64));
        return;
    }
}

/* Sets the highest listener index from the listener count (ignored when 0); second argument unused. */
void SoundListener_SetTotalListeners(s32 listenerCount, void *unused) {
    if ((u32)listenerCount != 0) {
        g_numListeners = (u32)listenerCount - 1;
    }
}

/* Flags sound source `sourceIndex` to start playing. */
void SoundSource_Play(s32 sourceIndex) {
    SoundSource *sources = (SoundSource *)g_sources;
    sources[sourceIndex].play = 1;
}

#pragma push
#pragma opt_propagation off
/* Releases the voice playing a sound source (if any) and resets the slot's voice id, pitch bend and sound key. */
void SoundSource_Stop(s32 sourceIndex) {
    SoundSource *source;
    source = &((SoundSource *)g_sources)[sourceIndex];
    if (source->voice > 0) {
        ReleaseVoice(source->voice);
    }
    {
    u32 soundKey;
    f32 volume;
    s32 noVoice;
    noVoice = -1;
    volume = 0.0f;
    soundKey = 0;
    source = &((SoundSource *)g_sources)[sourceIndex];
    source->voice = noVoice;
    source = &((SoundSource *)g_sources)[sourceIndex];
    source->volume = volume;
    source = &((SoundSource *)g_sources)[sourceIndex];
    source->looping = soundKey;
    }
}
#pragma pop
/* Returns 1 if the sound source slot is in use (it has a voice), else 0. */
s8 SoundSource_IsActive(s32 sourceIndex) {
    SoundSource *source = (SoundSource *)g_sources;
    s32 v;
    source += sourceIndex;
    v = source->voice;
    return (s8)((u32)((-1 - v) | (v + 1)) >> 31);
}

/* Returns the loop flag of the sound source at sourceIndex. */
s8 SoundSource_IsLooping(s32 sourceIndex) {
    SoundSource *source = (SoundSource *)g_sources;
    source += sourceIndex;
    return source->looping;
}

/* Starts playing a sample on a voice with a random priority of 5-14; returns the voice handle, or 0 if no sample or no voice was available. */
s32 SoundAudioSample_Play(s32 sample) {
    s32 voice;

    if (sample == 0) {
        return 0;
    }
    voice = GetVoice(sample, (u8) ((rand() % 10) + 5));
    if (voice != 0) {
        SetVoiceState(voice, 1);
        return voice;
    }
    return 0;
}

/* Sets a property of a playing sample's voice: 0 = volume, 1 = pitch, 4 = pan (centered position); 9 is ignored. */
void SoundAudioSample_Set(void *voice, s32 property, s32 value) {
    switch (property) {
    case 0:
        SetVoiceVol(voice, (s16) value);
        return;
    case 1:
        SetVoicePitch(voice, value);
        return;
    case 4:
        SetVoicePos(voice, (s16) value, -0x7FFF);
        return;
    case 9:
        return;
    }
}

/* Stops the background song; stubbed out in this build (no-op). */
void SongManager_StopBKSong(void) {

}

/* Pauses or resumes all audio: sets the paused flag, switches SFX and music state, and
   copies the flag into each of the 100 sound source slots. */
void SoundManager_Pause(s32 pause) {
    SoundSource *sources;
    u32 i;
    g_paused = pause;
    if (pause != 0) {
        SetSFXState(2);
        SetMusicState(2);
    } else {
        SetSFXState(1);
        SetMusicState(1);
    }
    SetSFXState(1);
    for (i = 0; i < 100; i++) {
        ((SoundSource *)g_sources)[i].paused = pause;
    }
}

/* Creates the music object and marks the song as loaded. */
void SongManager_LoadSong(void) {
    CreateMusic();
    g_songLoaded = 1;
}

/* Starts music playback if a song is loaded, setting the volume from the global music volume. */
void SongManager_PlaySong(void) {
    if ((s8)g_songLoaded != 0) {
        SetMusicState(1);
        SetMusicVol((u32)(32767.0 * g_globalMusic[0]));
    }
}

#pragma opt_strength_reduction off
/* Applies a music-change action: sets volume/pitch/tempo (immediately when the
 * fade time is 0, otherwise stores the target), optionally sets the music order,
 * and updates the per-track entries listed in the action. */
/* The action viewed as its data; trackSrcA/B walk the track entries from
   the start of the action (so ->tracks[0] is the current entry). */
#define ACT ((MusicChangeAction *)action)
#define TRACK_CHANGE(p) (((MusicChangeAction *)(p))->tracks)
s32 ActionMusicChange(u8 *action) {
    u8 *trackSrcA;
    u8 *trackSrcB;
    u32 i;
    s32 floatIdx;
    f32 zero;
    f32 value;

    if ((s8)g_paused != 0) {
        return 0;
    }
    if (g_songLoaded == 0) {
        return 0;
    }
    if (*(u32 *)&ACT->volumeFade == 0) {
        g_globalMusic[0] = ACT->volume;
        if (g_worldData[0] != NULL) {
            g_globalMusic[0] = g_globalMusic[0] * g_worldData[0]->info->musicVolume;
        }
        SetMusicVol((u32)(32767.0f * g_globalMusic[0]));
    } else {
        g_globalMusic[1] = ACT->volume;
    }
    g_globalMusic[2] = ACT->volumeFade;
    if (*(u32 *)&ACT->pitchFade == 0) {
        g_globalMusic[3] = ACT->pitch;
        if (g_worldData[0] != NULL) {
            g_globalMusic[3] = g_globalMusic[3] * g_worldData[0]->info->musicPitch;
        }
        SetMusicPitch((u32)(65536.0f * g_globalMusic[3]));
    } else {
        g_globalMusic[4] = ACT->pitch;
    }
    g_globalMusic[5] = ACT->pitchFade;
    if (*(u32 *)&ACT->tempoFade == 0) {
        g_globalMusic[6] = ACT->tempo;
        if (g_worldData[0] != NULL) {
            g_globalMusic[6] = g_globalMusic[6] * g_worldData[0]->info->musicTempo;
        }
        SetMusicTempo((u32)(65536.0f * g_globalMusic[6]));
    } else {
        g_globalMusic[7] = ACT->tempo;
    }
    g_globalMusic[8] = ACT->tempoFade;
    if (ACT->setOrder == MUSIC_SET_ORDER) {
        SetMusicOrder(ACT->order, ACT->orderMode == MUSIC_ORDER_LOOP);
        ((SoundTrack *)g_tracks)[0].active = 0;
        ((SoundTrack *)g_tracks)[1].active = 0;
        ((SoundTrack *)g_tracks)[2].active = 0;
        ((SoundTrack *)g_tracks)[3].active = 0;
        ((SoundTrack *)g_tracks)[4].active = 0;
        ((SoundTrack *)g_tracks)[5].active = 0;
        ((SoundTrack *)g_tracks)[6].active = 0;
        ((SoundTrack *)g_tracks)[7].active = 0;
        ((SoundTrack *)g_tracks)[8].active = 0;
        ((SoundTrack *)g_tracks)[9].active = 0;
        ((SoundTrack *)g_tracks)[10].active = 0;
        ((SoundTrack *)g_tracks)[11].active = 0;
        ((SoundTrack *)g_tracks)[12].active = 0;
        ((SoundTrack *)g_tracks)[13].active = 0;
        ((SoundTrack *)g_tracks)[14].active = 0;
    }
    zero = 0.0f;
    trackSrcA = action;
    trackSrcB = action;
    for (i = 0, floatIdx = 13; i < ACT->trackCount; i++) {
        ((SoundTrack *)g_tracks)[TRACK_CHANGE(trackSrcA)->track].active = TRACK_CHANGE(trackSrcA)->active;
        ((SoundTrack *)g_tracks)[TRACK_CHANGE(trackSrcB)->track].active = TRACK_CHANGE(trackSrcB)->active;
        value = ((f32 *)action)[floatIdx];
        if (value > zero) {
            ((SoundTrack *)g_tracks)[TRACK_CHANGE(trackSrcB)->track].targetVolume = value;
            ((SoundTrack *)g_tracks)[TRACK_CHANGE(trackSrcB)->track].fadeTime = value;
        }
        trackSrcA += 0x24;
        trackSrcB += 0x28;
        floatIdx += 10;
    }
    return 1;
}
/* Action handler stub: does nothing and reports success (1). */
s32 ActionMusicSetSong(void) {
    return 1;
}
