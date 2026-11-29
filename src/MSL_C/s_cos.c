/* MSL C (fdlibm): cos (s_cos.c in the original library). */

#include "common.h"

s32 __ieee754_rem_pio2(f64 x, f64 *y);
f64 __kernel_cos(f64 x, f64 y);
f64 __kernel_sin(f64 x, f64 y, s32 iy);

/* fdlibm cosine: reduces x to [-pi/4, pi/4] with __ieee754_rem_pio2, then
   picks the cos or sin kernel by quadrant. */
f64 cos(f64 x) {
    f64 y[2], z = 0.0;
    s32 quadrant;
    s32 highWord;

    highWord = *(s32 *)&x;
    highWord &= 0x7FFFFFFF;
    if (highWord <= 0x3FE921FB) {
        return __kernel_cos(x, z);
    } else if (highWord >= 0x7FF00000) {
        return x - x;
    } else {
        quadrant = __ieee754_rem_pio2(x, y);
        switch (quadrant & 3) {
        case 0:
            return __kernel_cos(y[0], y[1]);
        case 1:
            return -__kernel_sin(y[0], y[1], 1);
        case 2:
            return -__kernel_cos(y[0], y[1]);
        default:
            return __kernel_sin(y[0], y[1], 1);
        }
    }
}
