/* MSL C (fdlibm): the atan2 wrapper (w_atan2.c in the original library). */

#include "common.h"

f64 __ieee754_atan2(f64, f64);
/* C library atan2: arc tangent of y/x, using the signs to pick the quadrant. */
f64 atan2(f64 y, f64 x) {
    return __ieee754_atan2(y, x);
}
