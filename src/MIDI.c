#include "common.h"

#define MIDI_NUM_CHANNELS    16
#define MIDI_DRUM_CHANNEL    9
#define MIDI_NUM_MARKERS     64
#define MIDI_TITLE_LEN       0x20
#define FIX_ONE              0x10000
#define LEVEL_MAX            0x7FFF
#define MUSIC_QUERY          0
#define MUSIC_PLAY           1
#define MUSIC_PAUSE          2
#define MUSIC_STOP           3
#define MUSIC_RESTART        4
#define ENV_ATTACK           1
#define ENV_DECAY            2
#define ENV_SUSTAIN          3
#define ENV_RELEASE          4
#define VOICE_FREE           0
#define VOICE_PLAY           1
#define VOICE_PAUSE          2
#define VOICE_STOP           3
#define NOTE_ON_PRIORITY     15
#define MIDI_DEFAULT_TEMPO   500000
#define MIDI_NOTE_OFF        8
#define MIDI_NOTE_ON         9
#define MIDI_AFTERTOUCH      10
#define MIDI_CONTROL         11
#define MIDI_PROGRAM         12
#define MIDI_CHAN_PRESSURE   13
#define MIDI_PITCH_BEND      14
#define CC_MODULATION        1
#define CC_DATA_ENTRY        6
#define CC_VOLUME            7
#define CC_PAN               10
#define CC_EXPRESSION        11
#define CC_SUSTAIN           64
#define CC_REVERB            91
#define CC_RPN_LSB           100
#define CC_RPN_MSB           101
#define CC_MARKER            110
#define CC_LOOP_A            111
#define CC_LOOP_TO           112
#define CC_RESET_ALL         121
#define CC_ALL_NOTES_OFF     123
#define META_SEQUENCE_NUM    0x00
#define META_TRACK_NAME      0x03
#define META_END_OF_TRACK    0x2F
#define META_TEMPO           0x51
#define META_SMPTE_OFFSET    0x54
#define META_TIME_SIG        0x58
#define META_KEY_SIG         0x59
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
#define DRUM_PROGRAM         0x80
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
typedef struct MidiVoice {
    /* 0x00 */ u8 pad00;
    /* 0x01 */ u8 channel;
    /* 0x02 */ u8 note;
    /* 0x03 */ u8 pad03;
    /* 0x04 */ struct MidiVoice *next;
    /* 0x08 */ u8 pad08[8];
    /* 0x10 */ SoundZone *zone;
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 state;            /* VOICE_* */
    /* 0x16 */ u8 envStage;         /* ENV_* */
    /* 0x17 */ s8 held;             /* note is off but held by the sustain pedal */
    /* 0x18 */ u32 envRate;
    /* 0x1C */ u32 envTime;         /* Q16 progress through the current stage */
    /* 0x20 */ u32 sampleData;
    /* 0x24 */ u32 sampleLoop;
    /* 0x28 */ u32 sampleEnd;
    /* 0x2C */ u8 sampleFormat;
    /* 0x2D */ u8 pad2D[3];
    /* 0x30 */ u32 noteRate;
    /* 0x34 */ s32 pitch;
    /* 0x38 */ s32 envLevel;
    /* 0x3C */ s32 velocity;
    /* 0x40 */ s32 pan;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 reverb;
} MidiVoice;
typedef struct MidiChannel {
    /* 0x00 */ MidiVoice *voices;
    /* 0x04 */ s8 enabled;
    /* 0x05 */ u8 pad05;
    /* 0x06 */ u8 program;
    /* 0x07 */ u8 unk07;
    /* 0x08 */ u16 rpn;
    /* 0x0A */ u8 expression;
    /* 0x0B */ u8 volume;
    /* 0x0C */ s32 pan;
    /* 0x10 */ s32 reverb;
    /* 0x14 */ s32 gain;
    /* 0x18 */ s32 pitch;
    /* 0x1C */ u8 bendRange;
    /* 0x1D */ u8 pitchWheel;
    /* 0x1E */ u8 modulation;
    /* 0x1F */ s8 sustain;
} MidiChannel;
typedef struct MidiSong {
    /* 0x00 */ u32 tick;
    /* 0x04 */ u32 tickLength;      /* time units per tick */
    /* 0x08 */ u32 time;            /* time not yet turned into ticks */
    /* 0x0C */ s32 tempo;           /* us per quarter note */
    /* 0x10 */ u32 speed;           /* Q16 inverse of the speed set by SetMIDITempo */
    /* 0x14 */ u8 *pos;
    /* 0x18 */ u32 nextTick;
    /* 0x1C */ u8 status;           /* running status type */
    /* 0x1D */ u8 channel;          /* running status channel */
    /* 0x1E */ u8 marker;           /* marker to jump to, 0 for none */
    /* 0x1F */ s8 jumpNow;
    /* 0x20 */ s32 pitch;
} MidiSong;
typedef struct MidiMarker {
    /* 0x00 */ u8 *pos;
    /* 0x04 */ u8 status;
    /* 0x05 */ u8 channel;
    /* 0x06 */ u8 pad06[2];
} MidiMarker;
typedef struct MidiMarkerTable {
    /* 0x000 */ MidiMarker marker[MIDI_NUM_MARKERS];
    /* 0x200 */ u32 unused;
} MidiMarkerTable;
void *memset(void *dst, s32 c, u32 n);
void *memcpy(void *dst, const void *src, u32 n);
extern s32 __OSCurrHeap;
void *OSAllocFromHeap(s32 heap, u32 size);
void SetVoiceState_(void *voice, s32 state);
void SetVoiceVol_(void *voice, s32 gain);
void StartVoice_(void *voice);
s8 SetVoiceRate_(void *voice);
void SetVoicePriority_(void *voice);
MidiVoice *GetVoice_(s32 type, s32 priority);
extern void (*DestroySongVoice)(void *voice);
s32 Mul16_(s32 a, s32 b);
u32 GetPitchWheel_(s32 wheel, s32 range);
u32 GetNoteRate_(u32 baseRate, s32 note);
s32 ReadVar_(u8 **p);
s32 CreateMIDI_(void *bank);
void DestroyMIDI_(MidiFile *file);
s32 SetMIDIState(s32 newState);
static void ProcessMIDI(s32 dt);
void DestroyMIDI(void);
static void DestroyMIDIVoice(MidiVoice *voice);
static MidiVoice *DestroyVoice(MidiVoice *voice);
static void FindMarkers(u8 *track);
static void JumpToMarker(void);
static u32 GetEnvRate(u32 time);
static void SetGVol(MidiChannel *channel);
static void ReleaseMIDIVoice(MidiVoice *voice);
static void ChannelOff(MidiChannel *channel);
extern char g_musicTitle[MIDI_TITLE_LEN];
extern void (*SongUpdate)(void);
extern s32 g_musicVol;
extern u32 g_trkOn;
extern u32 g_trkOff;
extern s32 g_musicState;
#pragma use_lmw_stmw on
#pragma optimization_level 1
static MidiFile *g_pHdr;
static SoundBank *g_pSnd;
const u16 g_envelope[256] = {
    0x7fff, 0x7a92, 0x7560, 0x7066, 0x6ba2, 0x6712, 0x62b3, 0x5e84,
    0x5a82, 0x56ac, 0x52ff, 0x4f7a, 0x4c1b, 0x48e1, 0x45ca, 0x42d5,
    0x4000, 0x3d49, 0x3ab0, 0x3833, 0x35d1, 0x3389, 0x3159, 0x2f42,
    0x2d41, 0x2b56, 0x297f, 0x27bd, 0x260d, 0x2470, 0x22e5, 0x216a,
    0x2000, 0x1ea4, 0x1d58, 0x1c19, 0x1ae8, 0x19c4, 0x18ac, 0x17a1,
    0x16a0, 0x15ab, 0x14bf, 0x13de, 0x1306, 0x1238, 0x1172, 0x10b5,
    0x1000, 0x0f52, 0x0eac, 0x0e0c, 0x0d74, 0x0ce2, 0x0c56, 0x0bd0,
    0x0b50, 0x0ad5, 0x0a5f, 0x09ef, 0x0983, 0x091c, 0x08b9, 0x085a,
    0x0800, 0x07a9, 0x0756, 0x0706, 0x06ba, 0x0671, 0x062b, 0x05e8,
    0x05a8, 0x056a, 0x052f, 0x04f7, 0x04c1, 0x048e, 0x045c, 0x042d,
    0x0400, 0x03d4, 0x03ab, 0x0383, 0x035d, 0x0338, 0x0315, 0x02f4,
    0x02d4, 0x02b5, 0x0297, 0x027b, 0x0260, 0x0247, 0x022e, 0x0216,
    0x0200, 0x01ea, 0x01d5, 0x01c1, 0x01ae, 0x019c, 0x018a, 0x017a,
    0x016a, 0x015a, 0x014b, 0x013d, 0x0130, 0x0123, 0x0117, 0x010b,
    0x0100, 0x00f5, 0x00ea, 0x00e0, 0x00d7, 0x00ce, 0x00c5, 0x00bd,
    0x00b5, 0x00ad, 0x00a5, 0x009e, 0x0098, 0x0091, 0x008b, 0x0085,
    0x0080, 0x007a, 0x0075, 0x0070, 0x006b, 0x0067, 0x0062, 0x005e,
    0x005a, 0x0056, 0x0052, 0x004f, 0x004c, 0x0048, 0x0045, 0x0042,
    0x0040, 0x003d, 0x003a, 0x0038, 0x0035, 0x0033, 0x0031, 0x002f,
    0x002d, 0x002b, 0x0029, 0x0027, 0x0026, 0x0024, 0x0022, 0x0021,
    0x0020, 0x001e, 0x001d, 0x001c, 0x001a, 0x0019, 0x0018, 0x0017,
    0x0016, 0x0015, 0x0014, 0x0013, 0x0013, 0x0012, 0x0011, 0x0010,
    0x0010, 0x000f, 0x000e, 0x000e, 0x000d, 0x000c, 0x000c, 0x000b,
    0x000b, 0x000a, 0x000a, 0x0009, 0x0009, 0x0009, 0x0008, 0x0008,
    0x0008, 0x0007, 0x0007, 0x0007, 0x0006, 0x0006, 0x0006, 0x0005,
    0x0005, 0x0005, 0x0005, 0x0004, 0x0004, 0x0004, 0x0004, 0x0004,
    0x0004, 0x0003, 0x0003, 0x0003, 0x0003, 0x0003, 0x0003, 0x0002,
    0x0002, 0x0002, 0x0002, 0x0002, 0x0002, 0x0002, 0x0002, 0x0002,
    0x0002, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000
};
const u32 g_pitchTab[128] = {
    0x3c686fce, 0x3c766676, 0x3c846058, 0x3c925d75,
    0x3ca05dcf, 0x3cae6164, 0x3cbc6837, 0x3cca7248,
    0x3cd87f98, 0x3ce69027, 0x3cf4a3f7, 0x3d02bb08,
    0x3d10d55a, 0x3d1ef2ef, 0x3d2d13c7, 0x3d3b37e4,
    0x3d495f45, 0x3d5789eb, 0x3d65b7d8, 0x3d73e90c,
    0x3d821d88, 0x3d90554d, 0x3d9e905b, 0x3dacceb3,
    0x3dbb1055, 0x3dc95544, 0x3dd79d7e, 0x3de5e906,
    0x3df437dc, 0x3e028a01, 0x3e10df75, 0x3e1f3839,
    0x3e2d944e, 0x3e3bf3b5, 0x3e4a566e, 0x3e58bc7b,
    0x3e6725dc, 0x3e759291, 0x3e84029c, 0x3e9275fe,
    0x3ea0ecb6, 0x3eaf66c7, 0x3ebde430, 0x3ecc64f3,
    0x3edae90f, 0x3ee97087, 0x3ef7fb5b, 0x3f06898b,
    0x3f151b18, 0x3f23b004, 0x3f32484e, 0x3f40e3f8,
    0x3f4f8303, 0x3f5e256e, 0x3f6ccb3c, 0x3f7b746d,
    0x3f8a2101, 0x3f98d0f9, 0x3fa78457, 0x3fb63b1a,
    0x3fc4f544, 0x3fd3b2d6, 0x3fe273d0, 0x3ff13833,
    0x40000000, 0x400ecb37, 0x401d99da, 0x402c6be9,
    0x403b4165, 0x404a1a4f, 0x4058f6a7, 0x4067d66f,
    0x4076b9a7, 0x4085a050, 0x40948a6b, 0x40a377f9,
    0x40b268f9, 0x40c15d6e, 0x40d05558, 0x40df50b8,
    0x40ee4f8e, 0x40fd51dc, 0x410c57a1, 0x411b60e0,
    0x412a6d98, 0x41397dcb, 0x4148917a, 0x4157a8a4,
    0x4166c34c, 0x4175e171, 0x41850315, 0x41942838,
    0x41a350dc, 0x41b27d01, 0x41c1aca7, 0x41d0dfd0,
    0x41e0167d, 0x41ef50ad, 0x41fe8e63, 0x420dcf9f,
    0x421d1461, 0x422c5cab, 0x423ba87e, 0x424af7d9,
    0x425a4abf, 0x4269a12f, 0x4278fb2b, 0x428858b3,
    0x4297b9c8, 0x42a71e6c, 0x42b6869e, 0x42c5f261,
    0x42d561b3, 0x42e4d497, 0x42f44b0e, 0x4303c517,
    0x431342b4, 0x4322c3e6, 0x433248ad, 0x4341d10b,
    0x43515d00, 0x4360ec8c, 0x43707fb2, 0x43801671,
    0x438fb0cb, 0x439f4ec0, 0x43aef051, 0x43be957f
};
static const u8 g_priority[MIDI_NUM_CHANNELS] = {
    0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x09, 0x08,
    0x07, 0x10, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01
};
static MidiSong g_song;
static MidiChannel g_chn[MIDI_NUM_CHANNELS];
static SoundZone *g_pProg[0x80];
static SoundZone *g_pDrum[0x80];
static MidiMarkerTable g_mrk;

s8 AudioMIDI_Create(void) {
    memset(&g_song, 0, sizeof(g_song));
    memset(g_chn, 0, sizeof(g_chn));
    g_pHdr = 0;
    return 1;
}

s32 AudioMIDI_Init(void) {
    if (g_pHdr != 0) {
        DestroyMIDI();
    }
    return 1;
}

void AudioMIDI_Destroy(void) {
}

/* Copies the MIDI file and the sound bank header into one heap block, indexes the bank's zones by
   program and drum key, and loads the song stopped. */
void CreateMIDI(MidiFile *file, SoundBank *bank) {
    u32 i;
    s32 prog;

    if (file == 0 || bank == 0) {
        return;
    }
    i = file->formSize + 8;
    g_pHdr = OSAllocFromHeap(__OSCurrHeap, i + bank->headerSize);
    g_pSnd = (SoundBank *)((u8 *)g_pHdr + i);
    memcpy(g_pHdr, file, i);
    memcpy(g_pSnd, bank, bank->headerSize);
    /* The sample data stays where it was loaded, right after the original header. */
    g_pSnd->headerSize += (s32)bank;
    FindMarkers(g_pHdr->track);
    memset(g_pProg, 0, sizeof(g_pProg));
    memset(g_pDrum, 0, sizeof(g_pDrum));
    prog = DRUM_PROGRAM;
    for (i = 0; i < g_pSnd->numZones; i++) {
        if (g_pSnd->zones[i].program != DRUM_PROGRAM) {
            /* A program's zones are contiguous: remember the first one. */
            if (prog != g_pSnd->zones[i].program) {
                prog = g_pSnd->zones[i].program;
                g_pProg[prog] = &g_pSnd->zones[i];
            }
        } else {
            for (prog = g_pSnd->zones[i].keyLo; prog <= g_pSnd->zones[i].keyHi; prog++) {
                g_pDrum[prog] = &g_pSnd->zones[i];
            }
            prog = DRUM_PROGRAM;
        }
    }
    CreateMIDI_(g_pSnd);
    g_musicState = 0;
    DestroySongVoice = (void (*)(void *))DestroyMIDIVoice;
}

void DestroyMIDI(void) {
    if (g_pHdr != 0) {
        SetMIDIState(MUSIC_STOP);
        DestroyMIDI_(g_pHdr);
        g_pHdr = 0;
        memset(g_musicTitle, 0, sizeof(g_musicTitle));
    }
}

/* Switches the song to a MUSIC_* state and returns the previous one. MUSIC_QUERY only returns the
   current state, and -1 means no song is loaded. Playing from stopped rewinds the song. */
s32 SetMIDIState(s32 newState) {
    s32 prevState;
    MidiChannel *chn;
    u32 chnLeft;
    MidiVoice *voice;
    MidiVoice *next;

    if (g_pHdr == 0) {
        return -1;
    }
    if (newState == MUSIC_QUERY || g_pHdr == 0) {
        return g_musicState;
    }
    if (newState != MUSIC_PLAY) {
        SongUpdate = NULL;
    }
    switch (newState) {
    case MUSIC_PAUSE:
        chnLeft = MIDI_NUM_CHANNELS;
        chn = g_chn;
        while (chnLeft != 0) {
            voice = chn->voices;
            chn++;
            while (voice != NULL) {
                SetVoiceState_(voice, VOICE_PAUSE);
                voice = voice->next;
            }
            chnLeft -= 1;
        }
        break;
    case MUSIC_STOP:
    case MUSIC_RESTART:
        chnLeft = MIDI_NUM_CHANNELS;
        chn = g_chn;
        while (chnLeft != 0) {
            voice = chn->voices;
            chn->voices = NULL;
            chn++;
            while (voice != NULL) {
                next = voice->next;
                SetVoiceState_(voice, VOICE_STOP);
                voice = next;
            }
            chnLeft -= 1;
        }
        if (newState == MUSIC_STOP) {
            break;
        }
        /* fallthrough: restart plays from the top */
    case MUSIC_PLAY:
        switch (g_musicState) {
        case 0: /* never played */
        case MUSIC_STOP:
        case MUSIC_RESTART:
            g_song.pos = g_pHdr->track;
            g_song.nextTick = ReadVar_(&g_song.pos);
            g_song.status = MIDI_NOTE_OFF;
            g_song.channel = 0;
            g_song.tickLength = MIDI_DEFAULT_TEMPO / g_pHdr->division;
            g_song.speed = FIX_ONE;
            g_song.pitch = FIX_ONE;
            g_song.marker = 0;
            g_song.jumpNow = 0;
            chn = g_chn;
            chnLeft = MIDI_NUM_CHANNELS;
            while (chnLeft != 0) {
                chn->enabled = 1;
                chn->voices = NULL;
                chn->program = 0;
                chn->unk07 = 0;
                chn->rpn = 0;
                chnLeft -= 1;
                chn->expression = 127;
                chn->volume = 100;
                chn->pan = 0;
                chn->gain = 0x4F5C;
                chn->pitchWheel = 0x40;
                chn->bendRange = 2;
                chn->pitch = FIX_ONE;
                chn->modulation = 0;
                chn->sustain = 0;
                chn++;
            }
            g_trkOn = 0;
            g_trkOff = 0;
            break;
        case MUSIC_PAUSE:
            chnLeft = MIDI_NUM_CHANNELS;
            chn = g_chn;
            while (chnLeft != 0) {
                voice = chn->voices;
                chn++;
                while (voice != NULL) {
                    SetVoiceState_(voice, VOICE_PLAY);
                    voice = voice->next;
                }
                chnLeft -= 1;
            }
            break;
        }
        newState = MUSIC_PLAY;
        SongUpdate = (void (*)(void))ProcessMIDI;
        break;
    }
    prevState = g_musicState;
    g_musicState = newState;
    return prevState;
}

/* Recomputes every channel's gain after the music volume changed. */
void SetMIDIVol(void) {
    MidiChannel *channel;
    MidiVoice *voice;
    s32 remaining;

    channel = g_chn;
    remaining = MIDI_NUM_CHANNELS;
    for (; remaining != 0; remaining--) {
        SetGVol(channel);
        voice = channel->voices;
        while (voice != 0) {
            SetVoiceVol_(voice, channel->gain);
            voice = voice->next;
        }
        channel++;
    }
}

void SetMIDIPitch(s32 pitch) {
    u32 i;
    MidiChannel *channel;
    MidiVoice *voice;

    g_song.pitch = pitch;
    channel = g_chn;
    i = MIDI_NUM_CHANNELS;
    for (; i != 0; i--) {
        channel->pitch = Mul16_(GetPitchWheel_(channel->pitchWheel, channel->bendRange), pitch);
        voice = channel->voices;
        while (voice != 0) {
            voice->pitch = channel->pitch;
            SetVoiceRate_(voice);
            voice = voice->next;
        }
        channel++;
    }
}

/* speed is Q16, FIX_ONE playing at the song's own tempo. */
void SetMIDITempo(u32 speed) {
    g_song.speed = 0xFFFFFFFF / speed;
    g_song.tickLength = (u32)Mul16_(g_song.tempo, g_song.speed) / g_pHdr->division;
}

/* Queues a jump to a marker, taken on the next update. Without keepPlaying the jump happens at once,
   otherwise it waits for the song's next marker controller. */
void SetMIDIMarker(u8 marker, s8 keepPlaying) {
    if (g_pHdr != 0 && marker < MIDI_NUM_MARKERS && g_mrk.marker[marker].pos != 0) {
        g_song.marker = marker;
        g_song.jumpNow = (keepPlaying == 0);
        return;
    }
    g_song.marker = 0;
    g_song.jumpNow = 0;
}

/* Not supported by the MIDI player. */
void SetMIDITrackPriority(void) {
}

/* Turns on the channels in trackMask, or with deferred, at the next marker jump. */
void SetMIDITrackOn(u32 trackMask, s8 deferred) {
    u32 mask;
    MidiChannel *channel;

    mask = trackMask;
    if (deferred != 0) {
        g_trkOff &= ~mask;
        g_trkOn |= mask;
        return;
    }
    channel = g_chn;
    while (mask != 0) {
        channel->enabled |= mask & 1;
        mask >>= 1;
        channel++;
    }
}

/* Turns off and silences the channels in trackMask, or with deferred, at the next marker jump. */
void SetMIDITrackOff(u32 trackMask, s8 deferred) {
    MidiChannel *channel;
    u32 mask;

    mask = trackMask;
    if (deferred != 0) {
        g_trkOn &= ~mask;
        g_trkOff |= mask;
        return;
    }
    channel = g_chn;
    while (mask != 0) {
        if (mask & 1) {
            channel->enabled = 0;
            ChannelOff(channel);
        }
        mask >>= 1;
        channel++;
    }
}

/* Not supported by the MIDI player. */
void SetMIDITrackVol(void) {
}

/* The song's update hook: runs the voice envelopes for dt time units, then plays the song's events
   up to the current tick. */
static void ProcessMIDI(s32 dt) {
    MidiChannel *ch;
    s32 n;
    MidiVoice *v;
    u32 rate;
    u8 *p;
    SoundZone *zone;
    u32 dirty;

    if (g_song.jumpNow != 0) {
        JumpToMarker();
        g_song.jumpNow = 0;
    }

    ch = g_chn;
    for (n = MIDI_NUM_CHANNELS; (u32)n != 0; ch++, n--) {
        v = ch->voices;
        while (v != NULL) {
            if (v->envStage == ENV_SUSTAIN) {
                v = v->next;
                continue;
            }
            v->envTime += Mul16_(v->envRate, dt);
            switch (v->envStage) {
            case ENV_ATTACK:
                if (v->envTime < FIX_ONE) {
                    v->envLevel = v->envTime >> 1;
                    break;
                }
                rate = GetEnvRate(v->zone->decayMs);
                if (rate != 0xFFFFFFFF) {
                    v->envRate = rate;
                    v->envTime = 0;
                    v->envLevel = LEVEL_MAX;
                    v->envStage = ENV_DECAY;
                    break;
                }
                goto sustain;
            case ENV_DECAY:
                if (v->envTime < FIX_ONE) {
                    v->envLevel = g_envelope[v->envTime >> 8];
                    if (v->envLevel > (s32)v->zone->sustainLevel) {
                        break;
                    }
                }
            sustain:
                v->envLevel = v->zone->sustainLevel;
                if (v->envLevel > 0) {
                    v->envStage = ENV_SUSTAIN;
                    break;
                }
                v = DestroyVoice(v);
                continue;
            case ENV_SUSTAIN:
                break;
            case ENV_RELEASE:
                if (v->envTime < FIX_ONE) {
                    v->envLevel = g_envelope[v->envTime >> 8];
                    if (v->envLevel > 0) {
                        break;
                    }
                }
                v = DestroyVoice(v);
                continue;
            }
            SetVoiceVol_(v, ch->gain);
            v = v->next;
        }
    }

tick:
    g_song.time += dt;
    if (g_song.tickLength != 0) {
        g_song.tick += g_song.time / g_song.tickLength;
        g_song.time %= g_song.tickLength;
    }
    p = g_song.pos;
    ch = &g_chn[g_song.channel];
    dirty = 0;
    while (g_song.nextTick <= g_song.tick) {
    event:
        if (*p < 0xF0) {
            if ((s8)*p < 0) {
                g_song.status = (*p >> 4) & 15;
                g_song.channel = *p & 15;
                p++;
                ch = &g_chn[g_song.channel];
            }
            switch (g_song.status) {
            case MIDI_NOTE_OFF:
            note_off:
                v = ch->voices;
                while (v && v->note != (s8)*p) v = v->next;
                if (v) {
                    if (ch->sustain != 0) v->held = 1;
                    else ReleaseMIDIVoice(v);
                }
                p += 2;
                break;
            case MIDI_NOTE_ON:
                if ((s8)p[1] == 0) goto note_off;
                if (ch->enabled == 0) { p += 2; break; }
                if (g_song.channel != MIDI_DRUM_CHANNEL) {
                    zone = g_pProg[ch->program];
                    if (zone) {
                        while (zone->program == ch->program) {
                            if ((s8)*p >= zone->keyLo && (s8)*p <= zone->keyHi) break;
                            zone++;
                        }
                        if (zone->program != ch->program) zone = NULL;
                    }
                } else {
                    zone = g_pDrum[(s8)*p];
                }
                if (zone) {
                    v = ch->voices;
                    while (v && v->note != (s8)*p) v = v->next;
                    if (!v) {
                        v = GetVoice_(0, g_priority[g_song.channel] + NOTE_ON_PRIORITY);
                        if (!v) { p += 2; break; }
                        v->next = ch->voices;
                        ch->voices = v;
                        v->pitch = ch->pitch;
                        goto setup_voice;
                    }
                    /* Retriggering a released note. */
                    if (v->envStage == ENV_RELEASE) { v->priority += NOTE_ON_PRIORITY; SetVoicePriority_(v); }
                    if (v->zone != zone) {
                    setup_voice:
                        v->channel = g_song.channel;
                        v->note = *p;
                        v->sampleFormat = zone->sampleFormat;
                        v->sampleData = zone->sampleData;
                        v->sampleLoop = zone->sampleLoop;
                        v->sampleEnd = zone->sampleEnd;
                        v->zone = zone;
                    }
                    v->noteRate = GetNoteRate_(zone->baseRate, *p);
                    rate = GetEnvRate(zone->attackMs);
                    if (rate != -1) { v->envStage = ENV_ATTACK; v->envLevel = 0; }
                    else {
                        rate = GetEnvRate(zone->decayMs);
                        if (rate != -1) { v->envStage = ENV_DECAY; v->envLevel = LEVEL_MAX; }
                        else { v->envStage = ENV_SUSTAIN; rate = 0; v->envLevel = zone->sustainLevel; }
                    }
                    v->envTime = 0;
                    v->envRate = rate;
                    v->velocity = (s8)p[1] << 8;
                    v->pan = ch->pan;
                    v->unk44 = -LEVEL_MAX;
                    v->reverb = ch->reverb;
                    StartVoice_(v);
                    SetVoiceVol_(v, ch->gain);
                }
                p += 2;
                break;
            case MIDI_AFTERTOUCH: p += 2; break;
            case MIDI_CONTROL:
                switch ((s8)*p++) {
                case CC_MODULATION: ch->modulation = *p; break;
                case CC_DATA_ENTRY:
                    switch (ch->rpn) {
                    case 1: ch->bendRange = *p; break;
                    }
                    break;
                case CC_VOLUME:
                    ch->volume = *p;
                    SetGVol(ch);
                    dirty |= 1 << g_song.channel;
                    break;
                case CC_PAN:
                    ch->pan = (s16)(((s8)*p ^ 0x40) << 9);
                    dirty |= 1 << g_song.channel;
                    break;
                case CC_EXPRESSION:
                    ch->expression = *p;
                    SetGVol(ch);
                    dirty |= 1 << g_song.channel;
                    break;
                case CC_SUSTAIN:
                    if (ch->sustain != 0 && (s8)*p < 64) {
                        for (v = ch->voices; v; v = v->next)
                            if (v->held != 0) ReleaseMIDIVoice(v);
                    }
                    ch->sustain = (s8)*p >> 6;
                    break;
                case CC_REVERB:
                    ch->reverb = (s8)*p << 8;
                    for (v = ch->voices; v; v = v->next)
                        v->reverb = ch->reverb;
                    dirty |= 1 << g_song.channel;
                    break;
                case CC_RPN_LSB: ch->rpn = (ch->rpn & ~127) | (s8)*p; break;
                case CC_RPN_MSB: ch->rpn = (ch->rpn & 127) | ((u16)(s8)*p << 7); break;
                case CC_MARKER:
                case CC_LOOP_A:
                case CC_LOOP_TO:
                    if (g_song.marker) { JumpToMarker(); goto tick; }
                    if ((s32)p[-1] == CC_LOOP_TO) {
                        n = *(s8 *)p;
                        if ((u32)n < MIDI_NUM_MARKERS && g_mrk.marker[n].pos) {
                            g_song.marker = n;
                            JumpToMarker();
                            goto tick;
                        }
                    }
                    break;
                case CC_RESET_ALL:
                    ch->expression = 127; ch->volume = 100; ch->pan = 0;
                    ch->reverb = 0; ch->bendRange = 2; ch->pitch = FIX_ONE;
                    if (ch->sustain != 0) {
                        for (v = ch->voices; v; v = v->next)
                            if (v->held != 0) ReleaseMIDIVoice(v);
                        ch->sustain = 0;
                    }
                    break;
                case CC_ALL_NOTES_OFF:
                    v = ch->voices;
                    if (ch->sustain != 0) {
                        while (v) { v->held = 1; v = v->next; }
                    } else ChannelOff(ch);
                    break;
                }
                p++;
                break;
            case MIDI_PROGRAM: ch->program = *p++; break;
            case MIDI_CHAN_PRESSURE: p++; break;
            case MIDI_PITCH_BEND:
                ch->pitchWheel = p[1];
                ch->pitch = GetPitchWheel_(ch->pitchWheel, ch->bendRange);
                p += 2;
                for (v = ch->voices; v; v = v->next) {
                    v->pitch = ch->pitch;
                    SetVoiceRate_(v);
                }
                break;
            }
        } else if ((*p & 15) == 15) {
            /* Meta event. */
            p++;
            switch (*(s8 *)p++) {
            case META_SEQUENCE_NUM: break;
            case META_TRACK_NAME:
                rate = ReadVar_(&p);
                memcpy(g_musicTitle, p, rate < MIDI_TITLE_LEN ? rate : MIDI_TITLE_LEN - 1);
                p += rate;
                break;
            case META_END_OF_TRACK: p++; g_song.nextTick = -1; continue;
            case META_TEMPO:
                p++;
                g_song.tempo = (p[0] << 16) | (p[1] << 8) | p[2];
                p += 3;
                g_song.tickLength = (u32)Mul16_(g_song.tempo, g_song.speed) / g_pHdr->division;
                break;
            case META_SMPTE_OFFSET:
            case META_TIME_SIG:
            case META_KEY_SIG:
                p += *p + 1;
                break;
            default: p += ReadVar_(&p); break;
            }
        } else {
            /* System exclusive and common messages. */
            switch (*p++ & 15) {
            case 0: case 4: case 5:
                while (*(s8 *)p++ >= -8) {}
                if ((s8)p[-1] != 0xF7) { p--; goto event; }
                break;
            case 1: case 3: p++; break;
            case 2: p += 2; break;
            }
        }
        g_song.nextTick += ReadVar_(&p);
    }

    /* Channels whose pan, reverb or volume changed pass it on to their voices. */
    ch = g_chn;
    while (dirty) {
        if (dirty & 1) {
            for (v = ch->voices; v; v = v->next) SetVoiceVol_(v, ch->gain);
        }
        dirty >>= 1;
        ch++;
    }
    g_song.pos = p;
}

/* Envelope rate for a stage lasting time ms; 0 ms gives 0xFFFFFFFF, which callers take as "skip the stage". */
static u32 GetEnvRate(u32 time) {
    u32 rate;
    if ((u16)time != 0) {
        rate = (u32)-1 / ((u16)time * 1000);
    } else {
        rate = (u32)-1;
    }
    return rate;
}

/* Channel gain from its volume and expression, squared for a loudness curve and scaled by the music volume. */
static void SetGVol(MidiChannel *channel) {
    u32 gain = channel->volume;
    gain *= channel->expression;
    gain = (gain * gain) / 3970;
    channel->gain = Mul16_(gain, g_musicVol);
}

static void ReleaseMIDIVoice(MidiVoice *voice) {
    u32 releaseTime;
    u32 envRate;

    if (voice->envStage != ENV_RELEASE) {
        voice->envStage = ENV_RELEASE;
        voice->held = 0;
        releaseTime = voice->zone->releaseMs;
        if ((u16)releaseTime) {
            envRate = (u32)-1 / ((u16)releaseTime * 1000);
        } else {
            envRate = (u32)-1;
        }
        /* No release time: end at once. */
        if (envRate + FIX_ONE == 0xFFFF) {
            voice->envTime = FIX_ONE;
            envRate = 0;
        }
        voice->envRate = envRate;
        voice->priority -= NOTE_ON_PRIORITY;
        SetVoicePriority_(voice);
    }
}

/* Releases every voice on a channel. */
static void ChannelOff(MidiChannel *channel) {
    MidiVoice *voice = channel->voices;
    u32 rate;
    u32 envRate;

    while (voice != 0) {
        if (voice->envStage != ENV_RELEASE) {
            voice->envStage = ENV_RELEASE;
            voice->held = 0;
            rate = voice->zone->releaseMs;
            if ((u16)rate) {
                envRate = (u32)-1 / ((u16)rate * 1000);
            } else {
                envRate = (u32)-1;
            }
            if (envRate + FIX_ONE == 0xFFFF) {
                voice->envTime = FIX_ONE;
                envRate = 0;
            }
            voice->envRate = envRate;
            voice->priority -= NOTE_ON_PRIORITY;
            SetVoicePriority_(voice);
        }
        voice = voice->next;
    }
}

/* DestroySongVoice hook: the voice pool takes a voice back from the song. */
static void DestroyMIDIVoice(MidiVoice *voice) {
    MidiVoice *prev;

    if ((prev = g_chn[voice->channel].voices) == voice) {
        g_chn[voice->channel].voices = voice->next;
    } else {
        while (prev->next != voice) {
            prev = prev->next;
        }
        prev->next = voice->next;
    }
    voice->state = VOICE_FREE;
    voice->channel = 0xFF;
}

/* Stops a finished voice and returns the one after it. */
static MidiVoice *DestroyVoice(MidiVoice *voice) {
    MidiVoice *next;
    MidiVoice *prev;

    next = voice->next;
    prev = g_chn[voice->channel].voices;
    if (prev == voice) {
        g_chn[voice->channel].voices = next;
    } else {
        while (prev->next != voice) {
            prev = prev->next;
        }
        prev->next = next;
    }
    SetVoiceState_(voice, VOICE_STOP);
    return next;
}

/* Records where the track's marker controllers are, with the running status there. Marker 0 is
   the start of the track. */
static void FindMarkers(u8 *track) {
    u8 *p;
    u32 count;
    u8 type;
    u8 channel;

    p = track;
    count = 1;
    type = MIDI_NOTE_OFF;
    channel = 0;
    g_mrk.marker[0].pos = p;
    g_mrk.marker[0].status = type;
    g_mrk.marker[0].channel = channel;
    while (1) {
        if (*p < 0xF0) {
            if ((s8)*p < 0) {
                type = (*p & 0xF0) >> 4;
                channel = *p & 0xF;
                p++;
            }
            if (type == MIDI_CONTROL) {
                p += 2;
                if ((s32)p[-2] == CC_MARKER) {
                    g_mrk.marker[count].pos = p;
                    g_mrk.marker[count].status = type;
                    g_mrk.marker[count].channel = channel;
                    count++;
                    if (count >= MIDI_NUM_MARKERS) {
                        return;
                    }
                }
            } else {
                p++;
                if (type < MIDI_CONTROL || type == MIDI_PITCH_BEND) {
                    p++;
                }
            }
        } else if ((*p & 0xF) == 0xF) {
            p++;
            switch ((s8)*p++) {
            case META_END_OF_TRACK:
                return;
            case META_TEMPO:
                p += 4;
                break;
            case META_SMPTE_OFFSET:
            case META_TIME_SIG:
            case META_KEY_SIG:
                p += *p;
                p++;
                break;
            default:
                p += ReadVar_(&p);
                break;
            }
        } else {
            switch (*p++ & 0xF) {
            case 0:
            case 4:
            case 5:
                do {
                } while ((s8)*p++ >= -8);
                if ((s8)p[-1] == 0xF7) {
                    break;
                }
                p--;
                continue;
            case 2:
                p += 2;
                break;
            case 1:
            case 3:
                p++;
                break;
            }
        }
        ReadVar_(&p);
    }
}

/* Takes the pending marker jump: applies the deferred track switches, moves the song to the marker
   and releases every voice. */
static void JumpToMarker(void) {
    MidiChannel *chan;
    u32 i;
    MidiVoice *voice;
    u32 rate;
    u16 releaseMs;
    MidiChannel *onChan;
    u32 onMask;

    onMask = g_trkOn;
    onChan = g_chn;
    while (onMask != 0) {
        onChan->enabled |= (onMask & 1);
        onMask >>= 1;
        onChan++;
    }
    /* Original bug: the off mask is never shifted, so a nonzero mask never ends this loop. */
    chan = g_chn;
    while (g_trkOff != 0) {
        chan->enabled &= ~(g_trkOff & 1);
        chan++;
    }
    g_trkOn = 0;
    g_trkOff = 0;
    g_song.pos = g_mrk.marker[g_song.marker].pos;
    g_song.tick = 0;
    g_song.time = 0;
    g_song.nextTick = ReadVar_(&g_song.pos);
    g_song.status = g_mrk.marker[g_song.marker].status;
    g_song.channel = g_mrk.marker[g_song.marker].channel;
    chan = g_chn;
    for (i = MIDI_NUM_CHANNELS; i != 0; i--) {
        voice = chan->voices;
        while (voice != 0) {
            if (voice->envStage != ENV_RELEASE) {
                voice->envStage = ENV_RELEASE;
                voice->held = 0;
                releaseMs = voice->zone->releaseMs;
                if ((u16)releaseMs) {
                    rate = (u32)-1 / ((u16)releaseMs * 1000);
                } else {
                    rate = (u32)-1;
                }
                if (rate + FIX_ONE == 0xFFFF) {
                    voice->envTime = FIX_ONE;
                    rate = 0;
                }
                voice->envRate = rate;
                voice->priority -= NOTE_ON_PRIORITY;
                SetVoicePriority_(voice);
            }
            voice = voice->next;
        }
        chan->sustain = 0;
        chan->pitchWheel = 0x40;
        chan->pitch = FIX_ONE;
        chan++;
    }
    g_song.marker = 0;
}
