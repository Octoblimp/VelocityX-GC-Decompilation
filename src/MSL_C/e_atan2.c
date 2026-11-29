/* MSL C (fdlibm): __ieee754_atan2 (e_atan2.c in the original library). */

#include "common.h"

f64 atan(f64);
static const double
    tiny = 1.0e-300,
    zero = 0.0,
    pi_o_4 = 7.8539816339744827900E-01,  /* 0x3FE921FB, 0x54442D18 */
    pi_o_2 = 1.5707963267948965580E+00,  /* 0x3FF921FB, 0x54442D18 */
    pi = 3.1415926535897931160E+00,      /* 0x400921FB, 0x54442D18 */
    pi_lo = 1.2246467991473531772E-16;   /* 0x3CA1A626, 0x33145C07 */

/* Arc tangent of y/x using the signs of both to pick the quadrant (fdlibm e_atan2). */
f64 __ieee754_atan2(f64 y, f64 x) {
    s32 hx, hy, ix, iy, k, m;
    u32 lx, ly;
    f64 z;
    f64 q;

    hx = *(s32 *)&x;
    lx = *(u32 *)((u8 *)&x + 4);
    hy = *(s32 *)&y;
    ly = *(u32 *)((u8 *)&y + 4);
    ix = hx & 0x7FFFFFFF;
    iy = hy & 0x7FFFFFFF;

    /* x or y is NaN */
    if (((u32)(ix | ((lx | -lx) >> 31)) > 0x7FF00000) || ((u32)(iy | ((ly | -ly) >> 31)) > 0x7FF00000)) {
        return x + y;
    }
    /* x == 1.0 */
    if (((hx - 0x3FF00000) | lx) == 0) {
        return atan(y);
    }
    /* quadrant: bit 0 = sign of y, bit 1 = sign of x */
    m = ((hy >> 31) & 1) | ((hx >> 30) & 2);
    /* y == 0 */
    if ((iy | ly) == 0) {
        switch (m) {
        case 0:
        case 1:
            return y;
        case 2:
            return pi + tiny;
        case 3:
            return -pi - tiny;
        }
    }
    /* x == 0 */
    if ((ix | lx) == 0) {
        return (hy < 0) ? -pi_o_2 - tiny : pi_o_2 + tiny;
    }
    /* x is infinite */
    if (ix == 0x7FF00000) {
        if (iy == 0x7FF00000) {
            switch (m) {
            case 0: return pi_o_4 + tiny;
            case 1: return -pi_o_4 - tiny;
            case 2: return 3.0 * pi_o_4 + tiny;
            case 3: return -3.0 * pi_o_4 - tiny;
            }
        } else {
            switch (m) {
            case 0: return zero;
            case 1: return -zero;
            case 2: return pi + tiny;
            case 3: return -pi - tiny;
            }
        }
    }
    /* y is infinite */
    if (iy == 0x7FF00000) {
        return (hy < 0) ? -pi_o_2 - tiny : pi_o_2 + tiny;
    }
    /* k = rough exponent difference of y and x */
    k = (iy - ix) >> 20;
    if (k > 60) {
        z = pi_o_2 + 0.5 * pi_lo;
    } else if ((hx < 0) && (k < -60)) {
        z = 0.0;
    } else {
        q = y / x;
        z = atan(__fabs(q));
    }
    switch (m) {
    case 0:
        return z;
    case 1:
        *(s32 *)&z ^= 0x80000000;
        return z;
    case 2:
        return pi - (z - pi_lo);
    default:
        return (z - pi_lo) - pi;
    }
}
