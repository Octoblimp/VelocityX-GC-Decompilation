/* Dolphin SDK MTX library: 3x4 matrix helpers (the paired-single versions are partly stubbed). */

#include <dolphin/mtx.h>

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma opt_common_subs off

typedef f32 Mtx[3][4];

/* 1.0f and 0.0f in .sdata2: the SDK code is paired-single asm; with literals this C stand-in schedules differently. */
extern f32 lbl_803C87D8;
extern f32 lbl_803C87DC;

void PSMTXIdentity(f32 *m) {
    f32 zero = lbl_803C87DC;
    f32 one = lbl_803C87D8;

    m[0] = one;  m[1] = zero; m[2] = zero;  m[3] = zero;
    m[4] = zero; m[5] = one;  m[6] = zero;  m[7] = zero;
    m[8] = zero; m[9] = zero; m[10] = one;  m[11] = zero;
}

/* Paired-single asm in the SDK; not decompiled yet. */
void PSMTXConcat(Mtx a, Mtx b, Mtx ab) {
    ab[0][0] = a[0][0] * b[0][0];
}

void PSMTXScale(f32 *m, f32 x, f32 y, f32 z) {
    f32 zero = lbl_803C87DC;

    m[0] = x;
    m[1] = zero; m[2] = zero; m[3] = zero; m[4] = zero;
    m[5] = y;
    m[6] = zero; m[7] = zero; m[8] = zero; m[9] = zero;
    m[10] = z;
    m[11] = zero;
}
