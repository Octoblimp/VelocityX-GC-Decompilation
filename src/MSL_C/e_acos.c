/* MSL C (fdlibm): __ieee754_acos (e_acos.c in the original library). */

#include "common.h"

extern f32 __float_nan[];
extern f64 k_zero_f64;
static const double pi = 3.14159265358979311600e+00;
static const double pio2_hi = 1.57079632679489655800e+00;
static const double pio2_lo = 6.12323399573676603587e-17;
static const double pS0 = 1.66666666666666657415e-01;
static const double pS1 = -3.25565818622400915405e-01;
static const double pS2 = 2.01212532134862925881e-01;
static const double pS3 = -4.00555345006794114027e-02;
static const double pS4 = 7.91534994289814532176e-04;
static const double pS5 = 3.47933107596021167570e-05;
static const double one = 1.00000000000000000000e+00;
static const double qS1 = -2.40339491173441421878e+00;
static const double qS2 = 2.02094576023350569471e+00;
static const double qS3 = -6.88283971605453293030e-01;
static const double qS4 = 7.70381505559019352791e-02;
extern f64 k_half_f64;
extern f64 k_two_f64;
extern f64 k_three_f64;
extern f32 __float_huge[];

/* Inline square root: four Newton-Raphson steps on the frsqrte estimate (as MSL's sqrt
   inline), with the NaN / infinity cases taken from __float_nan / __float_huge. */
#define ACOS_SQRT(y, x)     do {         (y) = k_zero_f64;         if ((x) > (y)) {             f64 guess = __frsqrte(x);             f64 h = k_half_f64;             f64 three = k_three_f64;             guess = h * guess * -((x) * (guess * guess) - three);             guess = h * guess * -((x) * (guess * guess) - three);             guess = h * guess * -((x) * (guess * guess) - three);             guess = h * guess * -((x) * (guess * guess) - three);             (y) = (x) * guess;         } else if ((y) == (x)) {             (y) = (y);         } else if ((x) != (y)) {             (y) = *(f32 *)__float_nan;         } else {             (y) = *(f32 *)__float_huge;         }     } while (0)

/* fdlibm arc cosine. */
f64 __ieee754_acos(f64 x) {
    f64 z, p, q, r, w, s, c, df;
    s32 hx, ix;
    hx = *(s32 *)&x;
    ix = hx & 0x7FFFFFFF;
    if (ix >= 0x3FF00000) {
        if (((ix - 0x3FF00000) | *(u32 *)((u8 *)&x + 4)) == 0) {
            if (hx > 0) {
                return k_zero_f64;
            }
            return pi;
        }
        return __float_nan[0];
    }
    if (ix < 0x3FE00000) {
        if (ix <= 0x3C600000) {
            return pio2_hi;
        }
        z = x * x;
        p = z * (z * (z * (z * (z * (pS5 * z + pS4) + pS3) + pS2) + pS1) + pS0);
        q = z * (z * (z * (qS4 * z + qS3) + qS2) + qS1) + one;
        r = p / q;
        return pio2_hi - (x - (pio2_lo - x * r));
    } else if (hx < 0) {
        z = k_half_f64 * (one + x);
        p = z * (z * (z * (z * (z * (pS5 * z + pS4) + pS3) + pS2) + pS1) + pS0);
        q = z * (z * (z * (qS4 * z + qS3) + qS2) + qS1) + one;
        ACOS_SQRT(s, z);
        r = p / q;
        w = r * s - pio2_lo;
        return pi - k_two_f64 * (s + w);
    } else {
        z = k_half_f64 * (one - x);
        ACOS_SQRT(s, z);
        df = s;
        *(u32 *)((u8 *)&df + 4) = 0;
        c = (z - df * df) / (s + df);
        p = z * (z * (z * (z * (z * (pS5 * z + pS4) + pS3) + pS2) + pS1) + pS0);
        q = z * (z * (z * (qS4 * z + qS3) + qS2) + qS1) + one;
        r = p / q;
        w = r * s + c;
        return k_two_f64 * (df + w);
    }
}
