/* MSL C (fdlibm): the kernel tangent (k_tan.c in the original library). */

#include "common.h"

/* The odd tan polynomial T[0..12] */
extern f64 T[];
static const double one = 1.00000000000000000000e+00;
static const double pio4 = 7.85398163397448278999e-01;
static const double pio4lo = 3.06161699786838301793e-17;

/* fdlibm kernel tangent on [-pi/4, pi/4]; iy == 1 gives tan, iy == -1 gives -1/tan. */
f64 __kernel_tan(f64 x, f64 y, s32 iy) {
    f64 z, r, v, w, s;
    s32 ix, hx;

    hx = *(s32 *)&x;
    ix = hx & 0x7fffffff;
    if (ix < 0x3e300000) {
        if ((s32)x == 0) {
            if (((iy + 1) | (ix | *((s32 *)&x + 1))) == 0) {
                return one / __fabs(x);
            }
            if (iy == 1) return x;
            return -1.0 / x;
        }
    }
    if (ix >= 0x3fe59428) {
        if (hx < 0) {
            x = -x;
            y = -y;
        }
        z = pio4 - x;
        w = pio4lo - y;
        x = z + w;
        y = 0.0;
    }
    z = x * x;
    w = z * z;
    r = T[1] + w * (T[3] + w * (T[5] + w * (T[7] + w * (T[9] + w * T[11]))));
    v = z * (T[2] + w * (T[4] + w * (T[6] + w * (T[8] + w * (T[10] + w * T[12])))));
    s = z * x;
    r = y + z * (s * (r + v) + y);
    r += T[0] * s;
    w = x + r;
    if (ix >= 0x3fe59428) {
        v = (f64)iy;
        return (f64)(1 - ((hx >> 30) & 2)) * (v - 2.0 * (x - (w * w / (w + v) - r)));
    }
    if (iy == 1) return w;
    {
        f64 a, t;
        z = w;
        *(s32 *)&z = 0;
        v = -1.0 / w;
        a = v;
        *(s32 *)&a = 0;
        t = one;
        return v * (a * (r - (z - x)) + (a * z + t)) + a;
    }
}
