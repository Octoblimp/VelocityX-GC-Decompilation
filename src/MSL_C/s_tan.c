/* MSL C (fdlibm): tan (s_tan.c in the original library). */

#include "common.h"

s32 __ieee754_rem_pio2(f64 x, f64 *y);
f64 __kernel_tan(f64 x, f64 y, s32 iy);

/* fdlibm tangent: small arguments go straight to the kernel, others are
   reduced modulo pi/2 first. */
f64 tan(f64 x) {
    f64 y[2], z = 0.0;
    s32 quadrant;
    s32 highWord;

    highWord = *(s32 *)&x;
    highWord &= 0x7FFFFFFF;
    if (highWord <= 0x3FE921FB) {
        return __kernel_tan(x, z, 1);
    } else if (highWord >= 0x7FF00000) {
        return x - x;
    } else {
        quadrant = __ieee754_rem_pio2(x, y);
        return __kernel_tan(y[0], y[1], 1 - ((quadrant & 1) << 1));
    }
}
