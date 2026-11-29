/* MSL C (fdlibm): sin (s_sin.c in the original library). */

#include "common.h"

s32 __ieee754_rem_pio2(f64 x, f64 *y);
f64 __kernel_cos(f64 x, f64 y);
f64 __kernel_sin(f64 x, f64 y, s32 iy);

/* fdlibm sine: reduces the angle modulo pi/2 and selects the sine or cosine kernel by quadrant. */
f64 sin(f64 angle) {
    f64 reducedAngle[2], z = 0.0;
    s32 quadrant;
    s32 absoluteHighWord;

    absoluteHighWord = *(s32 *)&angle;
    absoluteHighWord &= 0x7FFFFFFF;
    if (absoluteHighWord <= 0x3FE921FB) {
        return __kernel_sin(angle, z, 0);
    } else if (absoluteHighWord >= 0x7FF00000) {
        return angle - angle;
    } else {
        quadrant = __ieee754_rem_pio2(angle, reducedAngle);
        switch (quadrant & 3) {
        case 0:
            return __kernel_sin(reducedAngle[0], reducedAngle[1], 1);
        case 1:
            return __kernel_cos(reducedAngle[0], reducedAngle[1]);
        case 2:
            return -__kernel_sin(reducedAngle[0], reducedAngle[1], 1);
        default:
            return -__kernel_cos(reducedAngle[0], reducedAngle[1]);
        }
    }
}
