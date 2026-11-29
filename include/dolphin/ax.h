#ifndef DOLPHIN_AX_H
#define DOLPHIN_AX_H

/* Layouts of the AX voice parameter blocks as this build (SDK 1.2.5) uses them:
   AXPB is the 0xEC-byte block the DSP reads, AXVPB the 0x224-byte voice that wraps it. */

#include <dolphin/types.h>

typedef struct AXPBMIX {
    u16 vL, vDeltaL, vR, vDeltaR;
    u16 vAuxAL, vDeltaAuxAL, vAuxAR, vDeltaAuxAR;
    u16 vAuxBL, vDeltaAuxBL, vAuxBR, vDeltaAuxBR;
    u16 vAuxBS, vDeltaAuxBS, vS, vDeltaS;
    u16 vAuxAS, vDeltaAuxAS;
} AXPBMIX; /* 0x24 */

typedef struct AXPBITD {
    u16 flag;
    u16 bufferHi, bufferLo;
    u16 shiftL, shiftR;
    u16 targetShiftL, targetShiftR;
} AXPBITD; /* 0xE */

typedef struct AXPBUPDATE {
    u16 updNum[5];
    u16 dataHi, dataLo;
} AXPBUPDATE; /* 0xE */

typedef struct AXPBDPOP { /* unsigned here: the copies in __AXServiceVPB load with lhz */
    u16 aL, aAuxAL, aAuxBL;
    u16 aR, aAuxAR, aAuxBR;
    u16 aS, aAuxAS, aAuxBS;
} AXPBDPOP; /* 0x12 */

typedef struct AXPBVE {
    u16 currentVolume;
    s16 currentDelta;
} AXPBVE;

typedef struct AXPBFIR {
    u16 numCoefs, coefsHi, coefsLo;
} AXPBFIR;

typedef struct AXPBADDR {
    u16 loopFlag;
    u16 format;
    u16 loopAddressHi, loopAddressLo;
    u16 endAddressHi, endAddressLo;
    u16 currentAddressHi, currentAddressLo;
} AXPBADDR; /* 0x10 */

typedef struct AXPBADPCM {
    u16 a[8][2];
    u16 gain;
    u16 pred_scale;
    u16 yn1, yn2;
} AXPBADPCM; /* 0x28 */

typedef struct AXPBSRC {
    u16 ratioHi, ratioLo;
    u16 currentAddressFrac;
    u16 last_samples[4];
} AXPBSRC; /* 0xE */

typedef struct AXPBADPCMLOOP {
    u16 loop_pred_scale, loop_yn1, loop_yn2;
} AXPBADPCMLOOP;

typedef struct AXPB {
    u16 nextHi, nextLo;    /* 0x00: next block in the DSP's list */
    u16 currHi, currLo;    /* 0x04: this block */
    u16 srcSelect;         /* 0x08 */
    u16 coefSelect;        /* 0x0A */
    u16 mixerCtrl;         /* 0x0C */
    u16 state;             /* 0x0E */
    u16 type;              /* 0x10 */
    AXPBMIX mix;           /* 0x12 */
    AXPBITD itd;           /* 0x36 */
    AXPBUPDATE update;     /* 0x44 */
    AXPBDPOP dpop;         /* 0x52 */
    AXPBVE ve;             /* 0x64 */
    AXPBFIR fir;           /* 0x68 */
    AXPBADDR addr;         /* 0x6E */
    AXPBADPCM adpcm;       /* 0x7E */
    AXPBSRC src;           /* 0xA6 */
    AXPBADPCMLOOP adpcmLoop; /* 0xB4 */
    u16 pad[25];           /* 0xBA: 32-byte alignment */
} AXPB; /* 0xEC */

typedef struct AXVPB {
    void *next;            /* 0x000: priority stack links */
    void *prev;
    void *next1;           /* 0x008: callback stack link */
    u32 priority;          /* 0x00C */
    void (*callback)(void *); /* 0x010 */
    u32 userContext;       /* 0x014 */
    u32 index;             /* 0x018: position in __AXPB */
    u32 sync;              /* 0x01C: AX_SYNC_* bits to push to the DSP block */
    u32 depop;             /* 0x020 */
    u32 updateMS;          /* 0x024 */
    u32 updateCounter;     /* 0x028 */
    u32 updateTotal;       /* 0x02C */
    u16 *updateWrite;      /* 0x030 */
    u16 updateData[128];   /* 0x034 */
    void *itdBuffer;       /* 0x134 */
    AXPB pb;               /* 0x138: the caller's copy of the block */
} AXVPB; /* 0x224 */

/* One audio frame's timings (OSTime = s64), filled by __AXOutNewFrame and kept by AXProf.c. */
typedef struct AXPROFILE {
    /* 0x00 */ s64 axFrameStart;
    /* 0x08 */ s64 auxProcessingStart;
    /* 0x10 */ s64 auxProcessingEnd;
    /* 0x18 */ s64 userCallbackStart;
    /* 0x20 */ s64 userCallbackEnd;
    /* 0x28 */ s64 axFrameEnd;
    /* 0x30 */ u32 axNumVoices;
    /* 0x34 */ u32 __padding;
} AXPROFILE;

#endif
