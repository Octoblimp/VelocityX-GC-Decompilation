/* MSL C (fdlibm): the kernel sine (k_sin.c in the original library). */

#include "common.h"

static const double
    half = 5.00000000000000000000e-01,
    S1 = -1.66666666666666324348e-01,
    S2 = 8.33333333332248946124e-03,
    S3 = -1.98412698298579493134e-04,
    S4 = 2.75573137070700676789e-06,
    S5 = -2.50507602534068634195e-08,
    S6 = 1.58969099521155010221e-10;

/* fdlibm kernel sine on [-pi/4, pi/4]; y is the tail of x, iy == 0 means y is zero. */
f64 __kernel_sin(f64 x, f64 y, s32 iy) {
    f64 z, r, v;
    s32 ix = *(s32 *)&x & 0x7FFFFFFF;
    if (ix < 0x3E400000) {
        if ((s32)x == 0) return x;
    }
    z = x * x;
    v = z * x;
    r = S2 + z * (S3 + z * (S4 + (S6 * z + S5) * z));
    if (iy == 0) {
        return x + v * (S1 + z * r);
    }
    return x - ((z * (half * y - v * r) - y) - S1 * v);
}
