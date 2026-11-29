/* PowerPC EABI runtime: compiler helpers for 64-bit integer arithmetic and float conversions.
 * __save_fpr/__restore_fpr (the _savefpr_N/_restfpr_N register save stubs) are not written here yet.
 * NONMATCHING: most helpers are hand-written assembly in the original and only approximated here. */

#include "common.h"

/* { 0.0, 2^32, 2^31 } */
extern f64 __constants[3];

u32 __cvt_fp2unsigned(f64 d) {
    u32 r3 = 0;
    if (d < __constants[0]) {
        return 0;
    }
    r3 = -1;
    if (d >= __constants[1]) {
        return r3;
    }
    if (!(d < __constants[2])) {
        d -= __constants[2];
        r3 = 0x80000000;
    }
    return (u32)(s32)d + r3;
}

u64 __div2u(u64 dividend, u64 divisor) {
    if (divisor > dividend) {
        return 0;
    }
    return dividend / divisor;
}

s64 __div2i(s64 dividend, s64 divisor) {
    s32 neg = (dividend < 0) != (divisor < 0);
    u64 a = dividend < 0 ? -dividend : dividend;
    u64 b = divisor < 0 ? -divisor : divisor;
    if (b > a) return 0;
    a /= b;
    return neg ? -(s64)a : (s64)a;
}

u64 __mod2u(u64 dividend, u64 divisor) {
    if (divisor > dividend) {
        return dividend;
    }
    return dividend % divisor;
}

s64 __mod2i(s64 num, s64 den) {
    return num % den;
}

u64 __shl2i(u32 hi, u32 lo, u32 n) {
    u32 r8 = 32 - n;
    u32 r9 = n - 32;
    u32 t1 = lo >> r8;
    u32 t2 = lo << r9;
    u32 r = hi << n;
    r |= t1;
    r |= t2;
    return ((u64)r << 32) | (lo << n);
}

u64 __shr2u(u32 hi, u32 lo, s32 n) {
    u32 r8 = 32 - n;
    u32 r9 = n - 32;
    u32 r10;
    lo = lo >> n;
    r10 = hi << r8;
    lo |= r10;
    r10 = hi >> r9;
    lo |= r10;
    hi = hi >> n;
    return ((u64)hi << 32) | lo;
}

s64 __shr2i(s32 hi, u32 lo, s32 n) {
    s32 r8 = 32 - n;
    s32 r9 = n - 32;
    lo = (lo >> n) | (hi << r8);
    if (r9 > 0) {
        lo |= hi >> r9;
    }
    hi = hi >> n;
    return ((s64)hi << 32) | lo;
}

s64 __cvt_dbl_usll(f64 farg0) {
    union {
        f64 d;
        u64 ll;
    } u;
    u32 hi;
    u32 lo;
    u32 mant;
    s32 exp;
    s32 n;
    u32 r3;
    u32 r4;
    s64 x;

    u.d = farg0;
    hi = (u32)(u.ll >> 32);
    lo = (u32) u.ll;
    exp = (hi >> 20) & 0x7FF;
    if ((u32) exp < 0x3FF) {
        return 0;
    }
    mant = (hi & 0xFFFFF) | 0x100000;
    n = exp - 0x433;
    if (n < 0) {
        n = -n;
        r4 = (lo >> n) | (mant << (32 - n)) | (mant >> (n - 32));
        r3 = mant >> n;
    } else {
        if (n > 10) {
            if (hi & 0x80000000) {
                r3 = 0x80000000;
                r4 = 0;
            } else {
                r3 = 0x7FFFFFFF;
                r4 = 0xFFFFFFFF;
            }
            return ((s64)r3 << 32) | r4;
        }
        r3 = (mant << n) | (lo >> (32 - n)) | (lo << (n - 32));
        r4 = lo << n;
    }
    x = ((u64) r3 << 32) | r4;
    if (hi & 0x80000000) {
        x = -x;
    }
    return x;
}
