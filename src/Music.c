#include "common.h"

#define MIDI_TITLE_LEN       0x20
#define LEVEL_MAX            0x7FFF
typedef struct SoundZone {
    /* 0x00 */ u32 sampleData;
    /* 0x04 */ u32 sampleEnd;
    /* 0x08 */ u32 sampleLoop;
    /* 0x0C */ u32 baseRate;
    /* 0x10 */ u8 pad10;
    /* 0x11 */ u8 sampleFormat;
    /* 0x12 */ u8 pad12[2];
    /* 0x14 */ u8 program;          /* 0x80 marks a drum zone */
    /* 0x15 */ u8 pad15;
    /* 0x16 */ u8 keyLo;
    /* 0x17 */ u8 keyHi;
    /* 0x18 */ u16 attackMs;
    /* 0x1A */ u16 decayMs;
    /* 0x1C */ u16 sustainLevel;
    /* 0x1E */ u16 releaseMs;
} SoundZone;
typedef struct SoundBank {
    /* 0x00 */ u8 pad00[0x10];
    /* 0x10 */ u32 numZones;
    /* 0x14 */ s32 headerSize;      /* becomes a pointer to the sample data once loaded */
    /* 0x18 */ u8 pad18[8];
    /* 0x20 */ SoundZone zones[1];
} SoundBank;
typedef struct MidiFile {
    /* 0x00 */ u32 formId;
    /* 0x04 */ s32 formSize;
    /* 0x08 */ u32 formType;        /* 'MIDI' */
    /* 0x0C */ u32 headerId;        /* 'MThd' */
    /* 0x10 */ u32 headerSize;
    /* 0x14 */ u16 format;
    /* 0x16 */ u16 numTracks;
    /* 0x18 */ u16 division;        /* ticks per quarter note */
    /* 0x1A */ u8 trackChunk[8];    /* 'MTrk' and its size, unaligned */
    /* 0x22 */ u8 track[1];
} MidiFile;
#define FORM_MIDI            0x4D494449 /* 'MIDI' */
#define FORM_IMPM            0x494D504D /* 'IMPM' */
void *memset(void *dst, s32 c, u32 n);
s8 CmpType_(u8 *data, s32 type);
s8 CmpID_(u8 *data, s32 id);
void CreateIT(u8 *data, u32 size);
void DestroyIT(void);
s32 SetITState(s32 state);
void SetITVol(void);
void SetITPitch(s32 pitch);
void SetITTempo(u32 speed);
void SetITOrder(u8 order, s8 keepPlaying);
void SetITTrackPriority(s32 track, s32 priority);
void SetITTrackOn(u32 mask, s8 deferred);
void SetITTrackOff(u32 mask, s8 deferred);
void SetITTrackVol(s32 track, s32 vol);
s32 SetMIDIState(s32 newState);
void DestroyMIDI(void);
s32 AudioVoid(void);
char g_musicTitle[MIDI_TITLE_LEN]; /* title of the loaded song */
#pragma optimization_level 1
static s32 g_musicVol1;
static s32 g_musicVol2;
s32 g_musicVol;
u32 g_trkOn;
u32 g_trkOff;
s32 g_musicState;
void (*DestroyMusic)(void);
void (*SetMusicState)(s32);
void (*SetMusicVolume)(s32);
void (*SetMusicPitch)(s32);
void (*SetMusicTempo)(s32);
void (*SetMusicOrder)(s32);
void (*SetMusicTrackPriority)(s32);
void (*SetMusicTrackOn)(s32);
void (*SetMusicTrackOff)(s32);
void (*SetMusicTrackVol)(s32);
void CreateMIDI(MidiFile *file, SoundBank *bank);
void SetMIDIVol(void);
void SetMIDIPitch(s32 pitch);
void SetMIDITempo(u32 speed);
void SetMIDIMarker(u8 marker, s8 keepPlaying);
void SetMIDITrackPriority(void);
void SetMIDITrackOn(u32 trackMask, s8 deferred);
void SetMIDITrackOff(u32 trackMask, s8 deferred);
void SetMIDITrackVol(void);

s8 AudioMusic_Create(void) {
    g_musicVol = LEVEL_MAX;
    g_musicVol1 = LEVEL_MAX;
    g_musicVol2 = LEVEL_MAX;
    g_musicState = 0;
    g_musicTitle[MIDI_TITLE_LEN - 1] = 0;
    return 1;
}

/* No music loaded yet: every music hook does nothing. */
s32 AudioMusic_Init(void) {
    DestroyMusic = (void (*)(void))AudioVoid;
    SetMusicState = (void (*)(s32))AudioVoid;
    SetMusicVolume = (void (*)(s32))AudioVoid;
    SetMusicPitch = (void (*)(s32))AudioVoid;
    SetMusicTempo = (void (*)(s32))AudioVoid;
    SetMusicOrder = (void (*)(s32))AudioVoid;
    SetMusicTrackPriority = (void (*)(s32))AudioVoid;
    SetMusicTrackOn = (void (*)(s32))AudioVoid;
    SetMusicTrackOff = (void (*)(s32))AudioVoid;
    SetMusicTrackVol = (void (*)(s32))AudioVoid;
    memset(g_musicTitle, 0, sizeof(g_musicTitle));
    return 1;
}

/* Volumes are Q15. */
void SetMusicVol(s32 volume) {
    s32 requested;

    g_musicVol1 = volume;
    requested = g_musicVol1;
    g_musicVol = (u32)(requested * g_musicVol2) >> 15;
    SetMusicVolume(requested);
}

void SetMusicGVol(s32 volume) {
    g_musicVol2 = volume;
    g_musicVol = (u32)(g_musicVol1 * g_musicVol2) >> 15;
    SetMusicVolume(volume);
}

s32 AudioVoid(void) {
    return 0;
}

/* Starts the song in data with the player its form type calls for. For MIDI, bank is the sound
   bank; for an IT module it is the module's size. */
void CreateMusic(u8 *data, u32 bank) {
    if (!(data && bank)) {
        return;
    }
    if (CmpType_(data, FORM_MIDI) != 0) {
        DestroyMusic = DestroyMIDI;
        SetMusicState = (void (*)(s32))SetMIDIState;
        SetMusicVolume = (void (*)(s32))SetMIDIVol;
        SetMusicPitch = SetMIDIPitch;
        SetMusicTempo = (void (*)(s32))SetMIDITempo;
        SetMusicOrder = (void (*)(s32))SetMIDIMarker;
        SetMusicTrackPriority = (void (*)(s32))SetMIDITrackPriority;
        SetMusicTrackOn = (void (*)(s32))SetMIDITrackOn;
        SetMusicTrackOff = (void (*)(s32))SetMIDITrackOff;
        SetMusicTrackVol = (void (*)(s32))SetMIDITrackVol;
        CreateMIDI((MidiFile *)data, (SoundBank *)bank);
        return;
    }
    if (CmpID_(data, FORM_IMPM) != 0) {
        DestroyMusic = DestroyIT;
        SetMusicState = (void (*)(s32))SetITState;
        SetMusicVolume = (void (*)(s32))SetITVol;
        SetMusicPitch = SetITPitch;
        SetMusicTempo = (void (*)(s32))SetITTempo;
        SetMusicOrder = (void (*)(s32))SetITOrder;
        SetMusicTrackPriority = (void (*)(s32))SetITTrackPriority;
        SetMusicTrackOn = (void (*)(s32))SetITTrackOn;
        SetMusicTrackOff = (void (*)(s32))SetITTrackOff;
        SetMusicTrackVol = (void (*)(s32))SetITTrackVol;
        CreateIT(data, bank);
    }
}
