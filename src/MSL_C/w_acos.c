/* MSL C (fdlibm): the acos wrapper (w_acos.c in the original library). */

#include "common.h"

f64 __ieee754_acos(f64);
/* C library acos(): arc cosine of x, via the IEEE 754 implementation. */
f64 acos(f64 x) {
    return __ieee754_acos(x);
}
