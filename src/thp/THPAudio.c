#include "common.h"

typedef struct ADPCMBits { u8 *ptr; u32 count; s8 hi; s8 lo; } ADPCMBits;
s32 THPAudioDecode(u32, void *, s32);
static void __THPAudioInitialize(void *info, u8 *ptr);
static s32 __THPAudioGetNewSample(void *info);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off
#pragma use_lmw_stmw on

s32 THPAudioDecode(u32 audioBuffer, void *audioFrame, s32 flag) {
    u8 info[12];
    s16 *dst0;
    s16 *dst1;
    s32 stride;
    s32 i;
    s32 idx;
    s32 s;
    s16 p1;
    s16 p2;
    s64 acc;
    s16 *coef;
    u8 *frame;

    if (audioBuffer == 0 || audioFrame == NULL) {
        return 0;
    }
    frame = (u8 *) audioFrame;
    if (flag == 1) {
        dst0 = (s16 *) audioBuffer;
        dst1 = (s16 *) (audioBuffer + *(s32 *) (frame + 4) * 2);
        stride = 2;
    } else {
        dst0 = (s16 *) audioBuffer;
        dst1 = (s16 *) (audioBuffer + 2);
        stride = 4;
    }
    if (*(s32 *) frame == 0) {
        __THPAudioInitialize(info, frame);
        p1 = *(s16 *) (frame + 0x48);
        p2 = *(s16 *) (frame + 0x4A);
        for (i = 0; i < *(u32 *) (frame + 4); i++) {
            idx = info[8];
            coef = (s16 *) (frame + 8 + idx * 4);
            s = __THPAudioGetNewSample(info) << info[9];
            acc = (s64) coef[1] * p2 + (s64) coef[0] * p1 + ((s64) (s << 11));
            acc = acc << 5;
            acc = acc >> 16;
            if (acc > 0x7FFF) {
                acc = 0x7FFF;
            } else if (acc < -0x8000) {
                acc = -0x8000;
            }
            *dst0 = (s16) acc;
            p2 = p1;
            p1 = (s16) acc;
            dst0 += stride;
        }
    } else {
        __THPAudioInitialize(info, frame);
        p1 = *(s16 *) (frame + 0x48);
        p2 = *(s16 *) (frame + 0x4A);
        for (i = 0; i < *(u32 *) (frame + 4); i++) {
            idx = info[8];
            coef = (s16 *) (frame + 8 + idx * 4);
            s = __THPAudioGetNewSample(info) << info[9];
            acc = (s64) coef[1] * p2 + (s64) coef[0] * p1 + ((s64) (s << 11));
            acc = acc << 5;
            acc = acc >> 16;
            if (acc > 0x7FFF) {
                acc = 0x7FFF;
            } else if (acc < -0x8000) {
                acc = -0x8000;
            }
            *dst1 = (s16) acc;
            p2 = p1;
            p1 = (s16) acc;
            dst1 += stride;
        }
    }
    return *(u32 *) (frame + 4);
}

static s32 __THPAudioGetNewSample(void *arg) {
    ADPCMBits *p = arg;
    unsigned long v;
    u8 *q;
    if (!(p->count & 0xF)) {
        p->hi = (*p->ptr >> 4) & 7;
        p->lo = *p->ptr & 0xF;
        p->ptr++;
        p->count += 2;
    }
    if (p->count & 1) {
        q = p->ptr;
        p->ptr = q + 1;
        v = (s32)(*q << 28) >> 28;
    } else {
        v = (s32)((*p->ptr & 0xF0) << 24) >> 28;
    }
    p->count++;
    return v;
}

/* Starts reading an ADPCM block at `data`: reads the header byte's predictor nibbles (hi/lo) and advances past it. */
static void __THPAudioInitialize(void *bitsArg, u8 *data) {
    ADPCMBits *bits = bitsArg;
    bits->ptr = data;
    bits->count = 2;
    bits->hi = (*bits->ptr >> 4) & 7;
    bits->lo = *bits->ptr & 0xF;
    bits->ptr = bits->ptr + 1;
}
