/* MSL C (fdlibm): frexp (s_frexp.c in the original library). */

#include "common.h"

/* Splits x into a mantissa in [0.5, 1) (returned) and a power-of-two exponent stored in *exp. */
f64 frexp(f64 x, s32 *exp) {
    s32 hi, absHi, lo;
    hi = *(s32 *)&x;
    absHi = 0x7FFFFFFF & hi;
    lo = *((s32 *)&x + 1);
    *exp = 0;
    /* zero, infinity and NaN are returned unchanged */
    if (absHi >= 0x7FF00000 || (absHi | lo) == 0) {
        return x;
    }
    /* subnormal: scale by 2^54 and compensate in the exponent */
    if (absHi < 0x100000) {
        *exp = -54;
        x *= 18014398509481984.0;
        hi = *(s32 *)&x;
        absHi = hi & 0x7FFFFFFF;
    }
    *exp += (absHi >> 20) - 1022;
    hi = (hi & 0x800FFFFF) | 0x3FE00000;
    *(s32 *)&x = hi;
    return x;
}
