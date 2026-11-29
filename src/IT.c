/* AudioIT: the Impulse Tracker (.it) music player: module loading, the per-tick row/effect player and its tracks. */

#include "common.h"

/* An .it module file header ("IMPM"); the order list follows it. */
typedef struct ITModuleHeader {
    u32 magic;              /* 0x00 "IMPM" */
    char songName[26];      /* 0x04 */
    u16 patternHighlight;   /* 0x1E */
    u16 orderCount;         /* 0x20 */
    u16 instrumentCount;    /* 0x22 */
    u16 sampleCount;        /* 0x24 */
    u16 patternCount;       /* 0x26 */
    u16 createdWith;        /* 0x28 */
    u16 compatibleWith;     /* 0x2A */
    u16 flags;              /* 0x2C IT_FLAG_* */
    u16 special;            /* 0x2E */
    u8 globalVolume;        /* 0x30 */
    u8 mixVolume;           /* 0x31 */
    u8 initialSpeed;        /* 0x32 ticks per row */
    u8 initialTempo;        /* 0x33 */
    u8 separation;          /* 0x34 */
    u8 pitchWheelDepth;     /* 0x35 */
    u16 messageLength;      /* 0x36 */
    s32 totalSize;          /* 0x38 the game stores the module size here (message offset in the format) */
    s32 loaded;             /* 0x3C (reserved in the format) */
    s8 channelPan[64];      /* 0x40 0-64, 100 = surround, bit 7 = channel off */
    u8 channelVolume[64];   /* 0x80 0-64 */
} ITModuleHeader;           /* 0xC0, then orderCount orders and the instrument/sample/pattern offsets */

#define IT_FLAG_INSTRUMENTS 4   /* ITModuleHeader.flags: notes go through instruments */
#define IT_PAN_SURROUND 100
#define IT_ORDER_END    255
#define IT_ORDER_SKIP   254
#define IT_NUM_TRACKS   32

/* An .it sample header ("IMPS"). */
typedef struct ITSample {
    u32 magic;              /* 0x00 "IMPS" */
    char fileName[12];      /* 0x04 */
    u8 zero;                /* 0x10 */
    u8 globalVolume;        /* 0x11 */
    u8 flags;               /* 0x12 IT_SAMPLE_* */
    u8 defaultVolume;       /* 0x13 */
    char name[26];          /* 0x14 */
    u8 convert;             /* 0x2E */
    u8 defaultPan;          /* 0x2F */
    s32 length;             /* 0x30 */
    s32 loopStart;          /* 0x34 */
    s32 loopEnd;            /* 0x38 */
    u32 c5Speed;            /* 0x3C */
    s32 sustainLoopStart;   /* 0x40 */
    s32 sustainLoopEnd;     /* 0x44 */
    u32 data;               /* 0x48 the sample data (sample 0's is set to the song's sample block) */
} ITSample;

#define IT_SAMPLE_16BIT 0x02
#define IT_SAMPLE_LOOP  0x10

/* An .it instrument header ("IMPI"): only the note/sample keyboard is used. */
typedef struct ITInstrument {
    u8 pad00[0x40];
    u8 keyboard[240];       /* 0x40 120 (note, sample) pairs */
} ITInstrument;

/* A sound voice (g_voice, 0x70 bytes each); the IT player keeps its own on its tracks. */
typedef struct ITVoice {
    u8 type;                /* 0x00 0 for a regular voice */
    u8 trackIndex;          /* 0x01 */
    u8 note;                /* 0x02 */
    u8 pad03;
    struct ITVoice *next;   /* 0x04 next voice on the track */
    struct ITVoice *linked; /* 0x08 next voice after the track's playing one */
    u8 pad0C[4];
    ITSample *sample;       /* 0x10 */
    s8 priority;            /* 0x14 */
    u8 active;              /* 0x15 */
    u8 pad16[0xA];
    u32 data;               /* 0x20 */
    s32 loopStart;          /* 0x24 -1 = no loop */
    s32 loopEnd;            /* 0x28 */
    u8 bitDepth;            /* 0x2C */
    u8 pad2D[3];
    u32 rate;               /* 0x30 */
    u32 pitch;              /* 0x34 0x10000 = 1.0 */
    u32 volume;             /* 0x38 */
    u32 sampleVolume;       /* 0x3C */
    u32 pan;                /* 0x40 */
    s32 envelope;           /* 0x44 */
    u8 pad48[0x28];
} ITVoice;                  /* 0x70 */

/* ITTrack.effects: the effects running on a track between rows. */
#define IT_FX_VOLUME_SLIDE  0x10
#define IT_FX_PORTA_UP      0x20    /* period goes up (pitch down) */
#define IT_FX_PORTA_DOWN    0x40
#define IT_FX_TONE_PORTA    0x80    /* slide to portaTarget */
#define IT_FX_VIBRATO       0x100

/* One of the 32 IT tracks (g_trk, 0x70 bytes each): an .it channel. */
typedef struct ITTrack {
    ITVoice *voices;        /* 0x00 voices still playing on it (the newest first) */
    ITVoice *voice;         /* 0x04 the voice of the current note */
    ITSample *sample;       /* 0x08 */
    ITInstrument *instrument; /* 0x0C */
    u8 index;               /* 0x10 */
    u8 enabled;             /* 0x11 */
    u8 priority;            /* 0x12 doubled voice priority */
    u8 mask;                /* 0x13 last pattern mask byte */
    u8 note;                /* 0x14 */
    u8 instrumentIndex;     /* 0x15 */
    u8 volumeColumn;        /* 0x16 */
    u8 command;             /* 0x17 effect: 1 = A .. 26 = Z */
    u8 commandParam;        /* 0x18 */
    u8 sampleNote;          /* 0x19 note after the instrument keyboard */
    s16 groupVolume;        /* 0x1A GetITGVol_ */
    u32 channelVolume;      /* 0x1C 0-64 */
    u8 pad20[8];
    s32 trackVolume;        /* 0x28 SetITTrackVol, 0x8000 = full */
    s32 pan;                /* 0x2C */
    u8 pad30[8];
    s32 surround;           /* 0x38 */
    u8 pad3C[8];
    s32 volume;             /* 0x44 note volume, 0-0x7FFF */
    s32 slideStartVolume;   /* 0x48 */
    s32 volumeSlide;        /* 0x4C per row, scaled by the tick */
    s32 period;             /* 0x50 Amiga period */
    s32 portaSpeed;         /* 0x54 */
    s32 portaTarget;        /* 0x58 */
    u8 lastVolumeSlide;     /* 0x5C D */
    u8 lastChannelVolume;   /* 0x5D M */
    u8 param5E;
    u8 lastPorta;           /* 0x5F E / F / G */
    u8 lastArpeggio;        /* 0x60 J */
    u8 lastVibrato;         /* 0x61 H / U */
    u8 pad62;
    u8 lastTremor;          /* 0x63 I */
    u8 lastOffset;          /* 0x64 O */
    u8 lastTempo;           /* 0x65 T */
    u8 lastSpecial;         /* 0x66 S */
    u8 pad67;
    u32 effects;            /* 0x68 IT_FX_* */
    u32 prevEffects;        /* 0x6C */
} ITTrack;                  /* 0x70 */

/* The player state (g_song). */
typedef struct ITPlayer {
    u32 tickStep;           /* 0x00 tick clock advance per ms, 16.16 */
    u32 tickFrac;           /* 0x04 tick clock */
    u32 tick;               /* 0x08 ticks into the row */
    u8 pad0C;
    u8 breakRow;            /* 0x0D C: row to start the next pattern at */
    u8 globalVolumeSlide;   /* 0x0E W */
    u8 flags;               /* 0x0F 8 = pattern break (the 0x10000 the player ORs in does not fit) */
    u32 rowsLeft;           /* 0x10 rows left in the pattern; 1 = go to the next order */
    u8 order;               /* 0x14 next entry of the order list */
    u8 nextOrder;           /* 0x15 order to jump to, 0xFF = none */
    u8 pad16[2];
    u32 globalVolume;       /* 0x18 */
    s32 pitch;              /* 0x1C 0x10000 = 1.0 */
    u32 speed;              /* 0x20 ticks per row */
    u32 tempo;              /* 0x24 */
    u32 tempoScale;         /* 0x28 0x10000 = 1.0, SetITTempo */
    s32 tempoSlide;         /* 0x2C T0x / T1x */
} ITPlayer;                 /* 0x30 */

#define IT_PLAYER ((ITPlayer *)g_song)
#define IT_TRACKS ((ITTrack *)g_trk)
#define IT_MODULE ((ITModuleHeader *)g_pHdr)
#define IT_TICK_STEP(p) (((p)->tempoScale << 15) / (0x1C9C380 / ((p)->tempo * 24)))

extern u8 *g_itPatternReadPtr;
extern u32 g_amigaNote[];
extern void (*DestroySongVoice)(void *);
extern s32 __OSCurrHeap;
extern s32 g_pHdr;              /* the loaded module (ITModuleHeader *), 0 = none */
extern s32 g_trkOn;
extern s32 g_trkOff;
extern s32 g_musicState;
extern void (*SongUpdate)(void);
extern u8 g_voice[3584];
extern u8 *g_pOrder;
extern u8 g_musicTitle[32];
void *memset(void *, s32, u32);
void *memcpy(void *, const void *, u32);
static void StopActive(void *trackArg);
void StartVoice_(register void *voiceArg);
void SetVoiceState_(void *voiceArg, s32 state);
void SetVoicePriority_(void *voiceArg);
void SetVoiceVol_(void *voiceArg, s32 volume);
s8 SetVoiceRate_(void *voiceArg);
s8 SetVoiceOffset_(void *sample, u32 offset);
s32 CreateIT_(u8 *module, u8 **p);
void DestroyIT_(s32 buffer);
s32 SetITState(s32);
void DestroyIT(void);
u32 GetITGVol_(void *it, void *voice);
u32 GetNoteRate_(u32 baseRate, s32 note);
u8 *GetVoice_(s32 owner, s32 priority);
static void DestroyITVoice();
static void ProcessIT();

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma dont_inline on
#pragma use_lmw_stmw on

static u8 g_song[sizeof(ITPlayer)];
static u8 g_trk[IT_NUM_TRACKS * sizeof(ITTrack)];
static u8 *s_itIns[100];
static u8 *s_itSmp[100];
static u8 *s_itPat[100];
#pragma optimization_level 1
/* Clears the player state and the tracks, numbering the tracks, and forgets the module. */
s8 AudioIT_Create(void) {
    u8 track;

    memset(g_song, 0, sizeof(ITPlayer));
    memset(g_trk, 0, IT_NUM_TRACKS * sizeof(ITTrack));
    for (track = 0; track < IT_NUM_TRACKS; track++) {
        g_trk[track * sizeof(ITTrack) + 0x10] = track; /* ITTrack.index */
    }
    g_pHdr = 0;
    return 1;
}

/* Resets the player: frees any loaded module, restores the default pitch and clears
   the voice lists (of the first track only: the cursor never advances). */
s32 AudioIT_Init(void) {
    u32 count;
    ITTrack *track;

    if ((u32)g_pHdr != 0) {
        DestroyIT();
    }
    IT_PLAYER->pitch = 0x10000;
    track = IT_TRACKS;
    count = IT_NUM_TRACKS;
    while (count != 0) {
        track->voices = 0;
        count--;
        track->voice = 0;
    }
    return 1;
}

/* Nothing to tear down. */
void AudioIT_Destroy(void) {
}

/* Copies an .it module into a heap block, builds the instrument/sample/pattern
   pointer tables from its offset tables, and starts it with the given sample data. */
void CreateIT(u8 *module, u32 sampleData) {
    s32 i;
    u8 *insOffsets;
    u8 *smpOffsets;
    u8 *patOffsets;

    if (module == NULL || sampleData == 0) {
        return;
    }

    i = ((ITModuleHeader *)module)->totalSize;
    g_pHdr = OSAllocFromHeap(__OSCurrHeap, i);
    memcpy((void *)g_pHdr, module, i);
    module = (u8 *)g_pHdr;

    IT_MODULE->loaded = 1;
    g_pOrder = module + sizeof(ITModuleHeader);

    insOffsets = module + IT_MODULE->orderCount;
    insOffsets += sizeof(ITModuleHeader);
    smpOffsets = insOffsets + (IT_MODULE->instrumentCount << 2);
    patOffsets = smpOffsets + (IT_MODULE->sampleCount << 2);

    for (i = 0; i < (s32)IT_MODULE->instrumentCount; i++) {
        s_itIns[i] = module + ((s32 *)insOffsets)[i];
    }

    for (i = 0; i < (s32)IT_MODULE->sampleCount; i++) {
        s_itSmp[i] = module + ((s32 *)smpOffsets)[i];
    }

    for (i = 0; i < (s32)IT_MODULE->patternCount; i++) {
        s_itPat[i] = module + ((s32 *)patOffsets)[i];
    }
    ((ITSample *)s_itSmp[0])->data = sampleData;
    CreateIT_((u8 *)g_pHdr, s_itSmp);
    memcpy(g_musicTitle, IT_MODULE->songName, sizeof(IT_MODULE->songName));
    g_musicTitle[sizeof(IT_MODULE->songName)] = 0;
    DestroySongVoice = (void (*)(void *))DestroyITVoice;
}
/* Stops and frees the loaded module, if any, and clears the music title. */
void DestroyIT(void) {
    if ((u32)g_pHdr != 0) {
        SetITState(3);
        DestroyIT_(g_pHdr);
        g_pHdr = 0;
        memset(g_musicTitle, 0, 0x20);
    }
}

/* Music state change: 0 = query, 1 = play (from the start when stopped), 2 = pause
   the voices, 3 = stop, 4 = restart. Returns the previous state, -1 without a module. */
s32 SetITState(s32 state)
{
  s32 prevState;
  u32 i;
  ITVoice *voice;
  ITVoice *next;
  ITTrack *trk;
  if (((u32) g_pHdr) == 0)
  {
    return -1;
  }
  if ((state == 0) || (((u32) g_pHdr) == 0))
  {
    return g_musicState;
  }
  if (state != 1)
  {
    SongUpdate = NULL;
  }
  if (state == 2)
  {
    for (i = 0; i < IT_NUM_TRACKS; i++)
    {
      voice = IT_TRACKS[i].voices;
      while (voice != NULL)
      {
        SetVoiceState_(voice, 2);
        voice = voice->next;
      }
    }
  }
  if ((state == 3) || (state == 4))
  {
    IT_PLAYER->tickStep = 0;
    IT_PLAYER->tickFrac = 0;
    for (i = 0; i < IT_NUM_TRACKS; i++)
    {
      ITTrack *track;
      voice = IT_TRACKS[i].voices;
      IT_TRACKS[i].voices = NULL;
      track = IT_TRACKS;
      (track + i)->voice = NULL;
      while (voice != NULL)
      {
        next = voice->next;
        SetVoiceState_(voice, 3);
        voice = next;
      }
    }
  }
  if ((state == 1) || (state == 4))
  {
    if (((g_musicState == 3) || (state == 4)) || (g_musicState == 0))
    {
      IT_PLAYER->speed = IT_MODULE->initialSpeed;
      IT_PLAYER->tempo = IT_MODULE->initialTempo;
      IT_PLAYER->tempoScale = 0x10000;
      IT_PLAYER->tick = 0;
      IT_PLAYER->rowsLeft = 1;
      IT_PLAYER->order = 0;
      IT_PLAYER->nextOrder = 0xFF;
      IT_PLAYER->globalVolume = IT_MODULE->globalVolume;
      IT_PLAYER->tickStep = IT_TICK_STEP(IT_PLAYER);
      trk = IT_TRACKS;
      for (i = 0; i < IT_NUM_TRACKS; i++)
      {
        memset(trk, 0, sizeof(ITTrack));
        trk->index = i;
        trk->instrument = (ITInstrument *)s_itIns[0];
        trk->sample = (ITSample *)s_itSmp[0];
        trk->note = 0x3C;
        trk->channelVolume = (*(ITModuleHeader **)&g_pHdr)->channelVolume[i];
        trk->trackVolume = 0x8000;
        trk->surround = -0x8000;
        trk->priority = 0x10;
        if ((*(ITModuleHeader **)&g_pHdr)->channelPan[i] >= 0)
        {
          trk->enabled = 1;
          if ((*(ITModuleHeader **)&g_pHdr)->channelPan[i] == IT_PAN_SURROUND)
          {
            trk->surround = 0x7FFF;
          }
          else
          {
            trk->pan = ((*(ITModuleHeader **)&g_pHdr)->channelPan[i] << 10) - 0x8000;
            trk->pan -= (trk->pan >> 1) >> 14;
          }
        }
        trk++;
      }
      g_trkOn = 0;
      g_trkOff = 0;
    }
    if (g_musicState == 2)
    {
      for (i = 0; i < IT_NUM_TRACKS; i++)
      {
        voice = IT_TRACKS[i].voices;
        while (voice != NULL)
        {
          SetVoiceState_(voice, 1);
          voice = voice->next;
        }
      }
    }
    state = 1;
    SongUpdate = ProcessIT;
  }
  prevState = g_musicState;
  g_musicState = state;
  return prevState;
}
/* Recomputes the group volume of each track and applies it to every voice on the track. */
void SetITVol(void) {
    ITTrack *track;
    ITVoice *voice;
    s32 trackCount;
    u32 volume;

    track = IT_TRACKS;
    for (trackCount = IT_NUM_TRACKS; trackCount != 0; trackCount--) {
        voice = track->voices;
        volume = GetITGVol_(g_song, track) & 0xFFFF;
        track->groupVolume = volume;
        for (; voice != NULL; voice = voice->next) {
            SetVoiceVol_(voice, volume);
        }
        track++;
    }
}

/* Sets the music pitch and updates the sample rate of every active regular voice. */
void SetITPitch(s32 pitch) {
    u8 *voice;
    s32 i;

    IT_PLAYER->pitch = pitch;
    voice = g_voice;
    for (i = 0x20; i != 0; i--, voice += sizeof(ITVoice)) {
        if (((ITVoice *)voice)->active != 0 && ((ITVoice *)voice)->type == 0) {
            ((ITVoice *)voice)->pitch = pitch;
            SetVoiceRate_(voice);
        }
    }
}

/* Sets the tempo scale (clamped to 0x1FFFF) and recomputes the tick step. */
void SetITTempo(u32 tempo) {
    if (tempo > 0x1FFFF) {
        tempo = 0x1FFFF;
    }
    IT_PLAYER->tempoScale = tempo;
    IT_PLAYER->tickStep = IT_TICK_STEP(IT_PLAYER);
}
/* Queues a jump to an entry of the order list; unless deferred, at the next row. */
void SetITOrder(u8 orderIndex, s8 deferred) {
    if ((u32)g_pHdr == 0) {
        return;
    }
    if (orderIndex >= IT_MODULE->orderCount) {
        return;
    }
    IT_PLAYER->nextOrder = orderIndex;
    if (deferred == 0) {
        IT_PLAYER->rowsLeft = 1;
    }
}
/* Sets a track's priority (stored doubled) and the priority of every voice on it:
   the playing voice gets the doubled value, the others one less. */
void SetITTrackPriority(s32 trackIndex, s32 priority) {
    ITVoice *voice;
    ITVoice *nextVoice;

    /* track fields addressed as columns (ITTrack.priority / .voice): the struct
       form schedules the multiply differently */
    priority <<= 1;
    g_trk[trackIndex * sizeof(ITTrack) + 0x12] = priority;
    voice = ((ITVoice **)(g_trk + 4))[trackIndex * 0x1C];
    if (voice != NULL) {
        voice->priority = priority;
        SetVoicePriority_(voice);
        voice = voice->linked;
    } else {
        voice = *(ITVoice **)&g_trk[trackIndex * sizeof(ITTrack)];
    }
    priority--;
    while (voice != NULL) {
        nextVoice = voice->next;
        voice->priority = priority;
        SetVoicePriority_(voice);
        voice = nextVoice;
    }
}

/* Turns on the tracks in the bitmask; with defer set, only records them for later. */
void SetITTrackOn(u32 trackMask, s8 defer) {
    ITTrack *track;

    if (defer != 0) {
        g_trkOn |= trackMask;
        return;
    }
    track = IT_TRACKS;
    while (trackMask != 0) {
        track->enabled |= trackMask & 1;
        trackMask >>= 1;
        track++;
    }
}

/* Turns off the tracks in the bitmask and stops their voices; with deferred set,
   only records them for later. */
void SetITTrackOff(u32 trackMask, s8 deferred) {
    ITTrack *track;
    ITVoice *voice;
    ITVoice *next;

    if (deferred != 0) {
        g_trkOff |= trackMask;
        return;
    }
    track = IT_TRACKS;
    while (trackMask != 0) {
        if (trackMask & 1) {
            track->enabled = 0;
            voice = track->voices;
            track->voices = NULL;
            track->voice = NULL;
            while (voice != NULL) {
                next = voice->next;
                SetVoiceState_(voice, 3);
                voice = next;
            }
        }
        trackMask >>= 1;
        track++;
    }
}

/* Sets a track's volume and applies the resulting group volume to all of its voices. */
void SetITTrackVol(s32 track, s32 trackVol) {
    ITVoice *voice = *(ITVoice **)&g_trk[track * sizeof(ITTrack)];
    u32 vol;

    /* ITTrack.trackVolume / .groupVolume addressed as columns (as in SetITTrackPriority) */
    ((s32 *)(g_trk + 0x28))[track * 0x1C] = trackVol;
    vol = GetITGVol_(g_song, &g_trk[track * sizeof(ITTrack)]) & 0xFFFF;
    ((s16 *)(g_trk + 0x1A))[track * 0x38] = vol;
    for (; voice != NULL; voice = voice->next) {
        SetVoiceVol_(voice, vol);
    }
}
static s32 PlayNote(void *);
static void SetTrackVol(void *);
static void SetTrackPan(void *);
/* Impulse Tracker module player tick: advances the song clock, runs per-tick volume/pitch slides, and on a new row decodes pattern data and effect commands for each track. */
#define TRK ((ITTrack *)t) /* t is a byte cursor over g_trk */
static void ProcessIT(u32 delta) {
s32 i;
u8 *t;
ITVoice *v;
ITVoice *next;
u8 bits;
s32 order;
s32 frac;
IT_PLAYER->tickFrac += (IT_PLAYER->tickStep * delta) >> 16;
if (IT_PLAYER->tickFrac >> 16) {
 IT_PLAYER->tickFrac &= 0xffff;
 if (++IT_PLAYER->tick < IT_PLAYER->speed) {
  for(i=0;i<32;i++) {
   u8 *p = g_trk + i * 0x70;
   if(((ITTrack *)p)->voice) {
    t = g_trk + i * 0x70;
    if(TRK->effects&IT_FX_PORTA_DOWN) {
     TRK->period -= TRK->portaSpeed;
     if(TRK->effects&IT_FX_TONE_PORTA) {
      if(TRK->period<TRK->portaTarget) { TRK->period=TRK->portaTarget; TRK->effects&=~0xc0; }
     } else if(TRK->period<1) {StopActive(t);continue;}
     TRK->voice->rate=TRK->sample->c5Speed*1712/(u32)TRK->period;
     if(!SetVoiceRate_(TRK->voice)) TRK->voice=0;
    } else if(TRK->effects&IT_FX_PORTA_UP) {
     TRK->period+=TRK->portaSpeed;
     if((TRK->effects&IT_FX_TONE_PORTA) && TRK->period>TRK->portaTarget) {TRK->period=TRK->portaTarget;TRK->effects&=~0xa0;}
     TRK->voice->rate=TRK->sample->c5Speed*1712/(u32)TRK->period;
     if(!SetVoiceRate_(TRK->voice))TRK->voice=0;
    }
   }
  }
 } else {
  t = g_trk;
  for(i=0;i<32;i++,t+=0x70) {
   if(TRK->voice && (TRK->effects&IT_FX_VOLUME_SLIDE)) {
    TRK->volume=TRK->slideStartVolume+TRK->volumeSlide;
    if(TRK->volume<0) TRK->volume=0;
    else if(TRK->volume>0x7fff) TRK->volume=0x7fff;
    TRK->voice->volume=(u32)TRK->volume;
   }
   TRK->prevEffects=TRK->effects;TRK->effects=0;
  }
  IT_PLAYER->tick=0;
  if(--IT_PLAYER->rowsLeft==0) {
   if((s8)IT_PLAYER->nextOrder!=-1) {IT_PLAYER->order=IT_PLAYER->nextOrder;IT_PLAYER->nextOrder=0xff;}
   do {
    order=g_pOrder[IT_PLAYER->order++];
    if(order==255)IT_PLAYER->order=0;
   }while(order>199);
   g_itPatternReadPtr=s_itPat[order];
   IT_PLAYER->rowsLeft=*(u16*)(g_itPatternReadPtr+2);
   g_itPatternReadPtr+=8;
   g_trkOff &= ~g_trkOn;
   if((u32)g_trkOff != 0U) {
    u8 *tp = g_trk;
    u32 mask = g_trkOff;
    while(mask) {
     if(mask&1) {
      ((ITTrack *)tp)->enabled=0;v=((ITTrack *)tp)->voices;((ITTrack *)tp)->voices=0;((ITTrack *)tp)->voice=0;
      while(v) {next=v->next;SetVoiceState_(v,3);v=next;}
     }
     mask>>=1;tp+=0x70;
    }
   }
   if((u32)g_trkOn != 0U) {
    u8 *tp = g_trk;
    u32 mask = g_trkOn;
    while(mask) {((ITTrack *)tp)->enabled|=mask&1;mask>>=1;tp+=0x70;}
   }
   g_trkOff=0;g_trkOn=0;
  }
  while((order=*g_itPatternReadPtr++)!=0) {
   i=(order-1)&63;t=g_trk+i*0x70;
   if(order&0x80)TRK->mask=*g_itPatternReadPtr++;
   bits=TRK->mask;
   if(bits&1)TRK->note=*g_itPatternReadPtr++;
   if(bits&2) {
    TRK->instrumentIndex=*g_itPatternReadPtr++-1;
    if(IT_MODULE->flags&4) {
     TRK->instrument=(ITInstrument *)s_itIns[TRK->instrumentIndex];
     TRK->sample=(ITSample *)s_itSmp[TRK->instrument->keyboard[TRK->note*2+1]];
    }else TRK->sample=(ITSample *)s_itSmp[TRK->instrumentIndex];
   }
   if(bits&4)TRK->volumeColumn=*g_itPatternReadPtr++;
   if(bits&8) {TRK->command=*g_itPatternReadPtr++;TRK->commandParam=*g_itPatternReadPtr++;}
   if(TRK->enabled) {
    if(bits&0x13) {
     if(TRK->note<120) {
      if(IT_MODULE->flags&4)TRK->sampleNote=TRK->instrument->keyboard[TRK->note*2];
      else TRK->sampleNote=TRK->note;
      if((bits&0x88)&&TRK->command==7) goto vol_handle;
      TRK->volume=((bits&0x44)?TRK->volumeColumn:TRK->sample->defaultVolume)<<9;
      if(TRK->volume>=0x8000)TRK->volume=0x7fff;
      TRK->period=g_amigaNote[TRK->sampleNote];
      PlayNote(t);
     }else if(TRK->voice)StopActive(t);
    }else {
vol_handle:
     if(bits&0x44) {
      TRK->volume=TRK->volumeColumn<<9;
      if(TRK->volume>0x8000)TRK->volume=0x7fff;
      if(TRK->voice) {TRK->voice->volume=(u32)TRK->volume;SetVoiceVol_(TRK->voice,TRK->groupVolume);}
     }else if(bits&0x20) {
      TRK->volume=TRK->sample->defaultVolume<<9;
      if(TRK->voice) {TRK->voice->volume=(u32)TRK->volume;SetVoiceVol_(TRK->voice,TRK->groupVolume);}
     }
    }
   }
   if(bits&0x88) {
    switch(TRK->command) {
case 0: case 14: case 16: case 17: case 18: case 25: case 26: break;
    case 11: case 12:
     if(TRK->command==12) TRK->effects|=((TRK->portaTarget>TRK->period)?0x20:0x40)|0x80;
     else TRK->effects|=IT_FX_VIBRATO;
    case 4:
     if(TRK->commandParam)TRK->lastVolumeSlide=TRK->commandParam;
     TRK->effects|=IT_FX_VOLUME_SLIDE;TRK->slideStartVolume=(u32)TRK->volume;
     if(!(TRK->lastVolumeSlide&15)) {
      TRK->volumeSlide=(TRK->lastVolumeSlide<<5)*(IT_PLAYER->speed-1);
      if(TRK->lastVolumeSlide==0xf0)TRK->volumeSlide+=TRK->lastVolumeSlide<<5;
     }else if(!(TRK->lastVolumeSlide&0xf0)) {
      TRK->volumeSlide=-((TRK->lastVolumeSlide<<9)*(IT_PLAYER->speed-1));
      if(TRK->lastVolumeSlide==15)TRK->volumeSlide-=TRK->lastVolumeSlide<<9;
     }else if((TRK->lastVolumeSlide&15)==15)TRK->volumeSlide=(TRK->lastVolumeSlide&0xf0)<<5;
     else if((TRK->lastVolumeSlide&0xf0)==0xf0)TRK->volumeSlide=-(TRK->lastVolumeSlide&15)<<9;
     else TRK->effects&=~IT_FX_VOLUME_SLIDE;
     break;
    case 6:
     if(TRK->commandParam)TRK->lastPorta=TRK->commandParam;
     if(TRK->lastPorta<0xe0) {TRK->effects|=IT_FX_PORTA_DOWN;TRK->portaSpeed=TRK->lastPorta<<2;}
     else {
      if(TRK->lastPorta>0xf0) TRK->period+=(TRK->lastPorta&15)<<2;
else TRK->period+=TRK->lastPorta&15;
      TRK->voice->rate=TRK->sample->c5Speed*1712/(u32)TRK->period;
      if(TRK->voice&&!SetVoiceRate_(TRK->voice))TRK->voice=0;
     }break;
    case 5:
     if(TRK->commandParam)TRK->lastPorta=TRK->commandParam;
     if(TRK->lastPorta<0xe0) {TRK->effects|=IT_FX_PORTA_UP;TRK->portaSpeed=TRK->lastPorta<<2;}
     else if(TRK->lastPorta&15) {
      if(TRK->lastPorta>0xf0) TRK->period+=(TRK->lastPorta&15)<<2;
else TRK->period+=TRK->lastPorta&15;
      TRK->voice->rate=TRK->sample->c5Speed*1712/(u32)TRK->period;
      if(TRK->voice&&!SetVoiceRate_(TRK->voice))TRK->voice=0;
     }break;
    case 7:
     if(TRK->commandParam)TRK->lastPorta=TRK->commandParam;
     TRK->portaSpeed=TRK->lastPorta<<2;
     if(bits&0x11)TRK->portaTarget=g_amigaNote[TRK->sampleNote];
     TRK->effects|=((TRK->portaTarget>TRK->period)?0x20:0x40)|0x80;break;
    case 10: if(TRK->commandParam)TRK->lastArpeggio=TRK->commandParam;break;
    case 8: if(TRK->commandParam)TRK->lastVibrato=TRK->commandParam;break;
    case 21: if(TRK->commandParam)TRK->lastVibrato=TRK->commandParam;break;
    case 15:
     if(TRK->commandParam)TRK->lastOffset=TRK->commandParam;
     if(TRK->voice)SetVoiceOffset_(TRK->voice,TRK->lastOffset<<8);break;
    case 9: if(TRK->commandParam)TRK->lastTremor=TRK->commandParam;break;
    case 13:
     if(TRK->commandParam)TRK->lastChannelVolume=TRK->commandParam;
     if(TRK->commandParam<=64)TRK->channelVolume=TRK->commandParam;
     TRK->groupVolume=GetITGVol_(g_song,t);
     SetTrackVol(t);break;
    case 24:
     TRK->pan=(TRK->commandParam<<8)-0x8000;
     TRK->pan-=TRK->pan>>15;SetTrackPan(t);break;
    case 19:
     if(TRK->commandParam)TRK->lastSpecial=TRK->commandParam;
     switch(TRK->lastSpecial&0xf0) {
case 0x10: case 0x30: case 0x40: case 0x50: case 0x60: case 0x70: case 0x80: case 0xa0: case 0xb0: case 0xc0: case 0xd0: case 0xe0: case 0xf0: break;
case 0x90: {
      switch(TRK->lastSpecial) {
case 0x92:case 0x93:case 0x94:case 0x95:case 0x96:case 0x97:case 0x98:case 0x99:
       i = 0;
       break;
case 0x90: TRK->surround=-0x8000;break;
case 0x91: TRK->surround=0x8000;break;
      }
     }break;
     }break;
    case 1: IT_PLAYER->speed=TRK->commandParam;break;
    case 20:
     if(TRK->commandParam)TRK->lastTempo=TRK->commandParam;
     if(TRK->lastTempo>31) {IT_PLAYER->tempo=TRK->lastTempo;IT_PLAYER->tickStep=(IT_PLAYER->tempoScale<<15)/(0x1c9c380/(IT_PLAYER->tempo*24));}
     else if(TRK->lastTempo&0xf0){IT_PLAYER->tempoSlide=TRK->lastTempo&15;IT_PLAYER->flags|=0x10000;}
     else {IT_PLAYER->tempoSlide=-(s8)TRK->lastTempo;IT_PLAYER->flags|=0x10000;}break;
    case 2:
     if(TRK->commandParam<IT_MODULE->orderCount){IT_PLAYER->order=TRK->commandParam;IT_PLAYER->rowsLeft=1;}break;
    case 3: IT_PLAYER->rowsLeft=1;IT_PLAYER->breakRow=TRK->commandParam;IT_PLAYER->flags|=8;break;
    case 22: if(TRK->commandParam<=128)IT_PLAYER->globalVolume=TRK->commandParam;break;
    case 23: if(TRK->commandParam)TRK->param5E=TRK->commandParam;IT_PLAYER->globalVolumeSlide=TRK->param5E;IT_PLAYER->flags|=0x10000;break;
    }
   }
  }
  return;
 }
}
frac=((s32)(((IT_PLAYER->tick<<16)+IT_PLAYER->tickFrac)/IT_PLAYER->speed))>>1;
for(i=0,t=g_trk;i<32;i++,t+=0x70) {
 if(TRK->voice&&(TRK->effects&IT_FX_VOLUME_SLIDE)) {
  TRK->volume=TRK->slideStartVolume+((TRK->volumeSlide*frac)>>15);
  if(TRK->volume<0) {TRK->volume=0;TRK->effects&=~IT_FX_VOLUME_SLIDE;}
  else if(TRK->volume>0x7fff){TRK->volume=0x7fff;TRK->effects&=~IT_FX_VOLUME_SLIDE;}
  TRK->voice->volume=(u32)TRK->volume;
  SetVoiceVol_(TRK->voice,TRK->groupVolume);
 }
}
}
#undef TRK

/* Starts (or retunes) the voice of a track's note: gets a voice if the track has
   none, copies the sample, loop, pitch and volume settings into it and starts it.
   Returns 1 on success, 0 if the rate is out of range or no voice is free. */
static s32 PlayNote(void *trackArg) {
    u32 rate;
    ITVoice *voice;
    ITSample *sample;
    ITTrack *track = trackArg;
    u8 keep;

    keep = 0;
    rate = GetNoteRate_(track->sample->c5Speed, track->sampleNote);
    if (rate > 0x2ee00 || rate < 0x60) {
        if (!keep && track->voice != 0) StopActive(track);
        return 0;
    }
    if (track->voice == 0) {
        track->voice = (ITVoice *)GetVoice_(0, track->priority);
        if (track->voice == 0) return 0;
        track->voice->trackIndex = track->index;
        track->voice->note = track->note;
        track->voice->next = track->voices;
        track->voices = track->voice;
    }
    voice = track->voice;
    voice->sample = track->sample;
    sample = track->sample;
    voice->data = sample->data;
    voice->loopStart = (sample->flags & IT_SAMPLE_LOOP) ? sample->loopStart : -1;
    voice->loopEnd = (sample->flags & IT_SAMPLE_LOOP) ? sample->loopEnd : sample->length;
    voice->bitDepth = (sample->flags & IT_SAMPLE_16BIT) ? 0x10 : 8;
    voice->rate = rate;
    voice->pitch = IT_PLAYER->pitch;
    voice->volume = track->volume;
    voice->sampleVolume = sample->globalVolume << 9;
    voice->pan = track->pan;
    voice->envelope = -0x7fff;
    StartVoice_(voice);
    SetVoiceVol_(voice, track->groupVolume);
    return 1;
}

/* Applies the track's group volume to every voice playing on it. */
static void SetTrackVol(void *track) {
    ITVoice *voice;

    for (voice = ((ITTrack *)track)->voices; voice != NULL; voice = voice->next) {
        SetVoiceVol_(voice, ((ITTrack *)track)->groupVolume);
    }
}

/* Applies the track's pan to every voice playing on it and refreshes its volume. */
static void SetTrackPan(void *track_) {
    u32 voiceAddr;

    for (voiceAddr = (u32)((ITTrack *)track_)->voices; voiceAddr != 0; voiceAddr = (u32)((ITVoice *)voiceAddr)->next) {
        ((ITVoice *)voiceAddr)->pan = ((ITTrack *)track_)->pan;
        SetVoiceVol_((void *)voiceAddr, ((ITTrack *)track_)->groupVolume);
    }
}

/* Stops the track's current voice (advancing its voice list past the head). */
static void StopActive(void *trackArg) {
    ITTrack *track = trackArg;
    track->voices = track->voices->next;
    SetVoiceState_(track->voice, 3);
    track->voice = 0;
}

/* DestroySongVoice: unlinks a finished voice from its track's voice list. */
static void DestroyITVoice(ITVoice *voice) {
    ITTrack *track;
    ITVoice *prev;

    if (voice->trackIndex <= IT_NUM_TRACKS) {
        track = (ITTrack *)(g_trk + voice->trackIndex * sizeof(ITTrack));
        if (track->voice == voice) {
            track->voice = NULL;
            track->voices = voice->next;
            return;
        }
        for (prev = track->voices; prev->next != voice; prev = prev->next) {
        }
        prev->next = voice->next;
    }
}
