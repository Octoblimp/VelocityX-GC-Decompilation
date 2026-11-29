/* MSL C (fdlibm): floor (s_floor.c in the original library). */

#include "common.h"

static const double huge = 1.0e300;

/* fdlibm floor: clears the fraction bits of x, rounding toward minus infinity. */
f64 floor(f64 x)
{
    s32 i1, j0;
    u32 j, i;
    s32 i0;
    union {
        f64 d;
        s32 w[2];
    } u;
    u.d = x;
    i0 = u.w[0];
    i1 = u.w[1];
    j0 = ((i0 >> 20) & 0x7ff) - 0x3ff;
    if (j0 < 20) {
        if (j0 < 0) {
            if (huge + x > 0.0) {
                if (i0 >= 0) {
                    i0 = i1 = 0;
                } else if (((i0 & 0x7fffffff) | i1) != 0) {
                    i0 = 0xbff00000;
                    i1 = 0;
                }
            }
        } else {
            i = (0x000fffff) >> j0;
            if (((i0 & i) | i1) == 0)
                return x;
            if (huge + x > 0.0) {
                if (i0 < 0)
                    i0 += (0x00100000) >> j0;
                i0 &= (~i);
                i1 = 0;
            }
        }
    } else if (j0 > 51) {
        if (j0 == 0x400)
            x = x + x;
        return x;
    } else {
        i = ((u32)(0xffffffff)) >> (j0 - 20);
        if ((i1 & i) == 0)
            return x;
        if (huge + x > 0.0) {
            if (i0 < 0) {
                if (j0 == 20)
                    i0 += 1;
                else {
                    j = i1 + (1 << (52 - j0));
                    if (j < i1)
                        i0 += 1;
                    i1 = j;
                }
            }
            i1 &= (~i);
        }
    }
    u.w[0] = i0;
    u.w[1] = i1;
    return u.d;
}
