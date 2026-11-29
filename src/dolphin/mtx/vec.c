/* Dolphin SDK MTX library: 3D vectors (the paired-single asm versions are partly stubbed). */

/* This build's PSVECCrossProduct stub returns a float (M2C_ERROR's 0) instead of writing axb, so
   it is defined under its own prototype, not <dolphin/mtx.h>'s. */
#define PSVECCrossProduct PSVECCrossProduct_mtx_h
#include <dolphin/mtx.h>
#undef PSVECCrossProduct

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma optimization_level 1

void PSVECAdd(const Vec *a, const Vec *b, Vec *ab) {
    ab->x = a->x + b->x;
    ab->y = a->y + b->y;
    ab->z = a->z + b->z;
}

void PSVECSubtract(const Vec *a, const Vec *b, Vec *a_b) {
    a_b->x = a->x - b->x;
    a_b->y = a->y - b->y;
    a_b->z = a->z - b->z;
}

/* Partly decompiled: y is missing. */
void PSVECScale(const Vec *src, Vec *dst, f32 scale) {
    dst->x = src->x * scale;
    dst->z = src->z * scale;
}

void PSVECNormalize(const Vec *src, Vec *unit) {
    f32 invLength = 1.0f / (f32)__builtin_sqrt(src->x * src->x + src->y * src->y + src->z * src->z);
    unit->x = src->x * invLength;
    unit->y = src->y * invLength;
    unit->z = src->z * invLength;
}

f32 PSVECSquareMag(const Vec *v) {
    return v->x * v->x + v->y * v->y + v->z * v->z;
}

/* Paired-single asm in the SDK: the ps_ instructions are not decompiled (M2C_ERROR is 0). */
f32 PSVECMag(const Vec *v) {
    extern f32 lbl_803C87F8; /* 0.5f: pooled before 3.0f in the DOL, but first used after it here */
    f32 refined;
    f32 rsqrt;
    f32 sqmag;

    M2C_ERROR(/* unknown instruction: ps_mul $f0, $f0, $f0 */);
    M2C_ERROR(/* unknown instruction: ps_madd $f1, $f1, $f1, $f0 */);
    sqmag = M2C_ERROR(/* unknown instruction: ps_sum0 $f1, $f1, $f0, $f0 */);
    /* One Newton-Raphson step on the reciprocal square root estimate. */
    rsqrt = __frsqrte(sqmag);
    refined = -((rsqrt * rsqrt * sqmag) - 3.0f) * (rsqrt * lbl_803C87F8);
    return sqmag * ((refined >= 0.0f) ? refined : sqmag);
}

f32 PSVECDotProduct(const Vec *a, const Vec *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

/* Paired-single asm in the SDK; not decompiled yet. */
f32 PSVECCrossProduct(const Vec *a, const Vec *b) {
    return M2C_ERROR(/* psq_l unimplemented */);
}

f32 PSVECSquareDistance(const Vec *a, const Vec *b) {
    f32 dy = a->y - b->y;
    f32 dx = a->x - b->x;
    f32 dz = a->z - b->z;
    return dx * dx + dy * dy + dz * dz;
}
