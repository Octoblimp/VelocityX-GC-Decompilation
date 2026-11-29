#ifndef ANIM_H
#define ANIM_H

#include "common.h"

/* AnimTrack.format */
#define ANIM_FORMAT_COMPOUND 0x2
#define ANIM_FORMAT_HYBRID   0x8

/* Per-bone channel flags (AnimTrack.boneFlags) */
#define ANIM_CHANNEL_TX 0x01
#define ANIM_CHANNEL_TY 0x02
#define ANIM_CHANNEL_TZ 0x04
#define ANIM_CHANNEL_RW 0x08
#define ANIM_CHANNEL_RX 0x10
#define ANIM_CHANNEL_RY 0x20
#define ANIM_CHANNEL_RZ 0x40
#define ANIM_CHANNELS_POS (ANIM_CHANNEL_TX | ANIM_CHANNEL_TY | ANIM_CHANNEL_TZ)
#define ANIM_CHANNELS_ROT (ANIM_CHANNEL_RW | ANIM_CHANNEL_RX | ANIM_CHANNEL_RY | ANIM_CHANNEL_RZ)

/* Hybrid key: either a constant value or (type ANIM_KEY_SPLINE) a list of cubic segments. */
#define ANIM_KEY_SPLINE 3

typedef struct AnimSplineKey {
    u8 type;                    /* 0x0 ANIM_KEY_SPLINE */
    u8 pad1;
    u16 numTimes;               /* 0x2 */
    f32 *times;                 /* 0x4 segment start times */
    f32 (*coeffs)[4][4];        /* 0x8 per segment: one cubic (t^3, t^2, t, 1) per component */
    struct AnimSplineKey *next; /* 0xC the key after this one */
} AnimSplineKey;

typedef struct AnimConstKey {
    u8 type;        /* 0x00 */
    u8 pad1[0xF];
    f32 value[4];   /* 0x10 */
} AnimConstKey;     /* 0x20 */

typedef struct AnimTrack {
    u8 pad0[4];
    u32 format;           /* 0x00 ANIM_FORMAT_* */
    f32 tMin;             /* 0x08 */
    f32 tMax;             /* 0x0C */
    u32 numBones;         /* 0x10 */
    s32 keysPerSegment;   /* 0x14 compound hybrid: keys per segment, spline and constant */
    u32 *splineMask;      /* 0x18 one bit per animated channel: set if it is splined */
    u16 *boneFlags;       /* 0x1C ANIM_CHANNEL_* per bone */
    f32 *segmentTimes;    /* 0x20 */
    void *keys;           /* 0x24 */
    u32 numSegmentTimes;  /* 0x28 */
    f32 *constants;       /* 0x2C compound: values of the unsplined channels */
    s32 numSplines;       /* 0x30 splined channels (compound) or spline keys per segment (hybrid) */
} AnimTrack;

/* One bone's pose. */
typedef struct AnimKeyOut {
    f32 rot[4];   /* 0x00 quaternion x, y, z, w */
    f32 pos[3];   /* 0x10 */
    s32 unk1C;    /* 0x1C left alone */
} AnimKeyOut;

void AnimExtractKeyFrame(AnimTrack *track, AnimKeyOut *out, f32 time);
void AnimExtractKeyFrame_NonCompound(void);
void AnimExtractKeyFrame_Compound(AnimTrack *track, AnimKeyOut *out, f32 time);
void AnimExtractKeyFrame_CompoundHybrid(AnimTrack *track, AnimKeyOut *out, f32 time);
void AnimExtractKeyFrame_Hybrid(AnimTrack *track, AnimKeyOut *out, f32 time);

#endif
