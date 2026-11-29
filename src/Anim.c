#include "anim.h"
#include "math3d.h"
#include <dolphin/types.h>

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

/* Not supported in this build. */
void AnimExtractKeyFrame_NonCompound(void) {
}

/* Compound: every splined channel is a cubic over the current segment; the rest
   come from the constants list, in order. */
void AnimExtractKeyFrame_Compound(AnimTrack *track, AnimKeyOut *out, f32 time) {
    f32 basis[4] ATTRIBUTE_ALIGN(16);
    f32 splineValues[0x1C0];
    f32 tSquared, tCubed;
    u16 flags;
    int numSegmentTimes;
    u32 i;
    u32 segment;
    f32 t;
    u16 *boneFlags;
    f32 *dst;
    u32 numBones;
    u32 *maskPtr;
    u32 maskBits;
    u32 maskBit;
    f32 *constPtr;
    f32 *splinePtr;
    f32 *coeffs;
    u32 j;

    dst = (f32 *)out;
    maskBits = 0;
    maskBit = 1;
    t = time;

    boneFlags = track->boneFlags;
    numBones = track->numBones;
    maskPtr = track->splineMask;

    if (t < track->tMin) {
        t = track->tMin;
    }
    if (t > track->tMax) {
        t = track->tMax;
    }

    if (maskPtr) {
        maskBits = *maskPtr;
    }

    tSquared = t * t;
    constPtr = track->constants;
    splinePtr = splineValues;
    segment = 0;
    tCubed = tSquared * t;
    basis[2] = t;
    basis[1] = tSquared;
    basis[0] = tCubed;
    basis[3] = 1.0f;

    numSegmentTimes = track->numSegmentTimes;
    for (i = 1; i < numSegmentTimes; i++) {
        if (t <= track->segmentTimes[i]) {
            segment = i - 1;
            break;
        }
    }
    coeffs = (f32 *)track->keys + ((segment * track->numSplines) << 2);
    for (i = 0; i < track->numSplines; ++i) {
        splineValues[i] = Distance_Plane(&coeffs[i * 4], basis);
    }

/* Fills one channel, if the bone has it, from the next spline value or constant. */
#define EXTRACT_CHANNEL(index, channel)         \
    if (flags & (channel)) {                    \
        if (maskBits & maskBit) {               \
            dst[index] = *splinePtr++;          \
        } else {                                \
            dst[index] = *constPtr++;           \
        }                                       \
        maskBit <<= 1;                          \
        if (maskBit == 0) {                     \
            maskBits = *++maskPtr;              \
            maskBit = 1;                        \
        }                                       \
    }

    for (j = 0; j < numBones; j++) {
        flags = *boneFlags;
        EXTRACT_CHANNEL(4, ANIM_CHANNEL_TX)
        EXTRACT_CHANNEL(5, ANIM_CHANNEL_TY)
        EXTRACT_CHANNEL(6, ANIM_CHANNEL_TZ)
        EXTRACT_CHANNEL(3, ANIM_CHANNEL_RW)
        EXTRACT_CHANNEL(0, ANIM_CHANNEL_RX)
        EXTRACT_CHANNEL(1, ANIM_CHANNEL_RY)
        EXTRACT_CHANNEL(2, ANIM_CHANNEL_RZ)
        boneFlags++;
        dst += sizeof(AnimKeyOut) / sizeof(f32);
    }
#undef EXTRACT_CHANNEL
}

/* Compound hybrid: each segment holds, per bone, a position key and a rotation key,
   each either four cubics (mask bit set) or a constant. */
void AnimExtractKeyFrame_CompoundHybrid(AnimTrack *track, AnimKeyOut *out, f32 time) {
    f32 basis[4] ATTRIBUTE_ALIGN(16);
    u32 i;
    u32 *mask = track->splineMask;
    AnimKeyOut *cur = out;
    u8 *key;
    u32 bit;
    u32 segment = 0;
    s32 saved;
    s32 numSplines;
    s32 numConsts;
    f32 tSquared;

    if (time < track->tMin) time = track->tMin;
    if (time > track->tMax) time = track->tMax;
    for (i = 1; i < track->numSegmentTimes; i++) {
        if (time <= track->segmentTimes[i]) {
            segment = i - 1;
            break;
        }
    }
    numSplines = track->numSplines;
    tSquared = time * time;
    numConsts = track->keysPerSegment - numSplines;
    key = (u8 *)track->keys + segment * ((numConsts << 5) + (numSplines << 6));
    basis[0] = time * tSquared;
    basis[1] = tSquared;
    basis[2] = time;
    basis[3] = 1.0f;
    bit = 0;
    for (i = 0; i < track->numBones; i++) {
        if (track->boneFlags[i] & ANIM_CHANNELS_POS) {
            if (*mask & (1 << bit++)) {
                /* this writes four values: keep the word after pos */
                saved = cur->unk1C;
                Distance_Plane_4((f32 *)key, basis, cur->pos);
                cur->unk1C = saved;
                key += 0x40;
            } else {
                cur->pos[0] = ((AnimConstKey *)key)->value[0];
                cur->pos[1] = ((AnimConstKey *)key)->value[1];
                cur->pos[2] = ((AnimConstKey *)key)->value[2];
                key += sizeof(AnimConstKey);
            }
            if (bit == 32) {
                bit = 0;
                mask++;
            }
        }
        if (track->boneFlags[i] & ANIM_CHANNELS_ROT) {
            if (*mask & (1 << bit++)) {
                Distance_Plane_4((f32 *)key, basis, cur->rot);
                key += 0x40;
            } else {
                CopyVector((u32 *)cur->rot, (u32 *)((AnimConstKey *)key)->value);
                key += sizeof(AnimConstKey);
            }
            if (bit == 32) {
                bit = 0;
                mask++;
            }
        }
        cur++;
    }
}

/* Index of the spline segment containing t (binary search). */
static inline s32 AnimFindSegment(AnimSplineKey *key, f32 t) {
    f32 *keyTime;
    s32 numTimes = key->numTimes;
    f32 *times = key->times;
    u32 step = numTimes;
    s32 i = 1;

    do {
        step++;
        step /= 2;
        keyTime = &times[i];
        if (t > *keyTime) {
            i += step;
            if (i >= numTimes) {
                return numTimes - 1;
            }
        } else if (t <= keyTime[-1]) {
            i -= step;
        } else {
            return i;
        }
    } while (i > 0);
    return 0;
}

#define CUBIC(c, t) ((t) * ((t) * ((t) * (c)[0] + (c)[1]) + (c)[2]) + (c)[3])

/* Hybrid: a chain of keys, a position then a rotation per bone, each a constant or a
   spline whose segment is found by binary search.

   Both channel tests are always true. They were written as (flags & A | B | C), and
   & binds tighter than |, so every bone reads both keys. The original code had this. */
#pragma push
#pragma opt_propagation off /* needed to match */
void AnimExtractKeyFrame_Hybrid(AnimTrack *track, AnimKeyOut *out, f32 time) {
    u32 i;
    u16 *flags;
    AnimKeyOut *cur;
    u32 bit;
    u8 *key;
    f32 t;
    u16 boneFlags;
    u32 segment;
    AnimSplineKey *spline;

    flags = track->boneFlags;
    key = track->keys;
    cur = out;
    t = time;
    bit = 1;
    if (t < track->tMin) {
        t = track->tMin;
    }
    if (t > track->tMax) {
        t = track->tMax;
    }
    for (i = 0; i < track->numBones; i++) {
        if (*flags & ANIM_CHANNEL_TX | ANIM_CHANNEL_TY | ANIM_CHANNEL_TZ) {
            if (key[0] == ANIM_KEY_SPLINE) {
                spline = (AnimSplineKey *)key;
                segment = AnimFindSegment(spline, t);
                cur->pos[0] = CUBIC(spline->coeffs[segment][0], t);
                cur->pos[1] = CUBIC(spline->coeffs[segment][1], t);
                cur->pos[2] = CUBIC(spline->coeffs[segment][2], t);
                key = (u8 *)spline->next;
            } else {
                cur->pos[0] = ((AnimConstKey *)key)->value[0];
                cur->pos[1] = ((AnimConstKey *)key)->value[1];
                cur->pos[2] = ((AnimConstKey *)key)->value[2];
                key += sizeof(AnimConstKey);
            }
            bit++;
            if (bit >= 32) {
                bit &= 31;
            }
        }
        boneFlags = *flags;
        flags++;
        if (boneFlags & ANIM_CHANNEL_RX | ANIM_CHANNEL_RY | ANIM_CHANNEL_RZ | ANIM_CHANNEL_RW) {
            if (key[0] == ANIM_KEY_SPLINE) {
                spline = (AnimSplineKey *)key;
                segment = AnimFindSegment(spline, t);
                cur->rot[0] = CUBIC(spline->coeffs[segment][0], t);
                cur->rot[1] = CUBIC(spline->coeffs[segment][1], t);
                cur->rot[2] = CUBIC(spline->coeffs[segment][2], t);
                cur->rot[3] = CUBIC(spline->coeffs[segment][3], t);
                key = (u8 *)spline->next;
            } else {
                CopyVector((u32 *)cur->rot, (u32 *)((AnimConstKey *)key)->value);
                key += sizeof(AnimConstKey);
            }
            bit++;
            if (bit >= 32) {
                bit &= 31;
            }
        }
        cur++;
    }
}
#pragma pop

typedef struct AQ4 { s32 v[4]; } AQ4;
typedef struct AQ4A { s32 v[4]; } __attribute__((aligned(16))) AQ4A;
typedef struct AnimMatrix { f32 rot[12]; f32 pos[3]; f32 pad; } AnimMatrix;
void *memcpy();

/* The rest of the file is built with auto-inlining off. */
#pragma inline_depth(0)

/* Extracts the interpolated key frame at `time` from a track, dispatching on its compound/hybrid format flags. */
void AnimExtractKeyFrame(AnimTrack *track, AnimKeyOut *out, f32 time) {
    u32 flags = track->format;

    if (flags & ANIM_FORMAT_COMPOUND) {
        if (flags & ANIM_FORMAT_HYBRID) {
            AnimExtractKeyFrame_CompoundHybrid(track, out, time);
        } else {
            AnimExtractKeyFrame_Compound(track, out, time);
        }
    } else {
        if (flags & ANIM_FORMAT_HYBRID) {
            AnimExtractKeyFrame_Hybrid(track, out, time);
        } else {
            AnimExtractKeyFrame_NonCompound();
        }
    }
}

#pragma push
#pragma inline_depth(4)
static inline void AnimTransformSiblings(u8 *out, AQ4 **vspRef, u32 m, u8 *child, AQ4 **qspRef, AQ4 *q) {
    AQ4 *p;
    u32 k;
    child += child[0x1e] << 5;
    *vspRef += m;
    p = *vspRef;
    **qspRef = *q;
    ++*qspRef;
    for (k = 0; k < m; ++k) {
        --p;
        XformVec((f32 *)out, (f32 *)(child + 0x10), (f32 *)p);
        child += child[0x1e] << 5;
    }
}

/* Walks a flattened animation node hierarchy (0x20-byte nodes: quaternion at 0x0,
   local offset at 0x10, child count at 0x1c, pop depth at 0x1d), accumulating
   rotations/translations and writing one matrix per node. */
void AnimTraverseHeirarchyToMatrices(u8 *nodes, u32 nodeCount, u8 *matrices) {
    AQ4 accumRot;
    AQ4 worldRot;
    AQ4 accumPos;
    AQ4A posStackBuf[64];
    AQ4A rotStackBuf[64];
    u8 *out = matrices;
    u32 i;
    AQ4 *posStack = (AQ4 *)posStackBuf;
    AQ4 *rotStack = (AQ4 *)rotStackBuf;
    u8 *node = nodes;
    u8 *child;
    AQ4 *p;
    u32 k;
    u32 remaining;
    u32 cnt = nodeCount;
    ((f32 *)&accumRot)[3] = 1.0f;
    ((f32 *)&accumRot)[2] = 0.0f;
    ((f32 *)&accumRot)[1] = 0.0f;
    ((f32 *)&accumRot)[0] = 0.0f;
    memcpy(&accumPos, node + 0x10, 0xc);
    for (i = 0; i < cnt; i++) {
        u32 childCount;
        QuaternionMult((f32 *)&accumRot, (f32 *)node, (f32 *)&worldRot);
        accumRot = worldRot;
        QuaternionToSubMatrix((f32 *)&worldRot, (f32 *)out);
        ((AnimMatrix *)out)->pos[0] = ((f32 *)&accumPos)[0];
        ((AnimMatrix *)out)->pos[1] = ((f32 *)&accumPos)[1];
        ((AnimMatrix *)out)->pos[2] = ((f32 *)&accumPos)[2];
        childCount = node[0x1c];
        if (childCount != 0) {
            child = node + 0x20;
            remaining = childCount - 1;
            XformVec((f32 *)out, (f32 *)(child + 0x10), (f32 *)&accumPos);
            if (remaining != 0) {
                AnimTransformSiblings(out, &posStack, remaining, child, &rotStack, &worldRot);
            }
        } else {
            posStack--;
            accumPos = *posStack;
            rotStack -= node[0x1d] + 1;
            accumRot = *rotStack;
            rotStack++;
        }
        node += 0x20;
        out += 0x40;
    }
}
#pragma pop
