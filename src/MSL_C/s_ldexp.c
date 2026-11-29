/* MSL C (fdlibm): ldexp (s_ldexp.c in the original library). */

#include "common.h"

static const double
    two54 = 1.80143985094819840000e+16,  /* 0x43500000 00000000 */
    twom54 = 5.55111512312578270212e-17, /* 0x3C900000 00000000 */
    huge = 1.0e+300,
    tiny = 1.0e-300;
f64 copysign(f64, f64);

/* Computes x * 2^n by adjusting the IEEE-754 exponent directly (fdlibm scalbn). */
f64 ldexp(f64 x, s32 n) {
    s32 fpclass; /* 1 = NaN, 2 = Inf, 3 = zero, 4 = normal, 5 = subnormal */
    s32 exp;
    s32 hi;
    s32 lo;
    s32 expBits;
    f64 y;

    y = x;
    hi = *(s32 *)&y;
    lo = *(s32 *)((u8 *)&y + 4);
    expBits = hi & 0x7ff00000;
    switch (expBits) {
    case 0x7ff00000:
        if ((hi & 0xfffff) != 0 || *(s32 *)((u8 *)&y + 4) != 0) fpclass = 1; else fpclass = 2;
        break;
    case 0:
        if ((hi & 0xfffff) != 0 || *(s32 *)((u8 *)&y + 4) != 0) fpclass = 5; else fpclass = 3;
        break;
    default:
        fpclass = 4;
        break;
    }
    if (fpclass > 2) {
    if (0.0 == x) return x;
    hi = *(s32 *)&x;
    lo = *(s32 *)((u8 *)&x + 4);
    exp = (hi >> 20) & 0x7ff;
    if (exp == 0) {
        if ((lo | (hi & 0x7fffffff)) == 0) return x;
        x *= two54;
        hi = *(s32 *)&x;
        exp = ((hi & 0x7ff00000) >> 20) - 54;
        if (n < -50000) {
            return tiny * x;
        }
    }
    if (exp == 0x7ff) {
        return x + x;
    }
    exp = exp + n;
    if (exp > 0x7fe) {
        return huge * copysign(huge, x);
    }
    if (exp > 0) {
        hi = (hi & 0x800fffff) | (exp << 20);
        *(s32 *)&x = hi;
        return x;
    }
    if (exp <= -54) {
        if (n > 50000) {
            return huge * copysign(huge, x);
        }
        return tiny * copysign(tiny, x);
    }
    exp += 54;
    hi = (hi & 0x800fffff) | (exp << 20);
    *(s32 *)&x = hi;
    return twom54 * x;
    }
    return x;
}
