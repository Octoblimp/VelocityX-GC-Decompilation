/* MSL C (fdlibm): modf (s_modf.c in the original library). */

#include "common.h"

/* Splits x into integer and fractional parts (fdlibm-style): stores the integer part in *iptr and returns the fractional part, with the sign of x. */
f64 modf(f64 x, f64 *iptr) {
    f64 int_part = x;
    s32 hi_word, lo_word, exponent;
    u32 mask;
    hi_word = *(s32 *)&x;
    lo_word = *(1 + (s32 *)&x);
    exponent = ((hi_word >> 20) & 0x7ff) - 0x3ff;
    if (exponent < 20) {
        if (exponent < 0) {
            *(s32 *)iptr = hi_word & 0x80000000;
            *(1 + (s32 *)iptr) = 0;
            return int_part;
        } else {
            mask = 0x000fffff >> exponent;
            if (((hi_word & mask) | lo_word) == 0) {
                *iptr = int_part;
                *(s32 *)&x = hi_word & 0x80000000;
                *(1 + (s32 *)&x) = 0;
                return x;
            } else {
                *(s32 *)iptr = hi_word & ~mask;
                *(1 + (s32 *)iptr) = 0;
                return int_part - *iptr;
            }
        }
    } else if (exponent > 51) {
        *iptr = int_part;
        *(s32 *)&x = hi_word & 0x80000000;
        *(1 + (s32 *)&x) = 0;
        return x;
    } else {
        mask = 0xffffffff >> (exponent - 20);
        if ((lo_word & mask) == 0) {
            *iptr = int_part;
            *(s32 *)&x = hi_word & 0x80000000;
            *(1 + (s32 *)&x) = 0;
            return x;
        } else {
            *(s32 *)iptr = hi_word;
            *(1 + (s32 *)iptr) = lo_word & ~mask;
            return int_part - *iptr;
        }
    }
}
