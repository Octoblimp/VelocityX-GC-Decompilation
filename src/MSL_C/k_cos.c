/* MSL C (fdlibm): the kernel cosine (k_cos.c in the original library; the symbol is named
 * __kernel_cos in this project's symbol map). */

#include "common.h"

static const double
    one = 1.00000000000000000000e+00,
    C1 = 4.16666666666666019037e-02,
    C2 = -1.38888888888741095749e-03,
    C3 = 2.48015872894767294178e-05,
    C4 = -2.75573143513906633035e-07,
    C5 = 2.08757232129817482790e-09,
    C6 = -1.13596475577881948265e-11;

/* fdlibm kernel cosine on [-pi/4, pi/4]; y is the tail of x. */
f64 __kernel_cos(f64 x, f64 y) {
    f64 z, r, qx;
    s32 ix = *(s32 *)&x & 0x7fffffff;
    if (ix < 0x3e400000) {
        if ((s32)x == 0) return one;
    }
    z = x * x;
    r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C6 * z + C5)))));
    if (ix < 0x3fd33333) return one - (0.5 * z - (z * r - x * y));
    if (ix > 0x3fe90000) qx = 0.28125;
    else {
        ((s32 *)&qx)[0] = ix - 0x200000;
        ((s32 *)&qx)[1] = 0;
    }
    return (one - qx) - ((0.5 * z - qx) - (z * r - x * y));
}
