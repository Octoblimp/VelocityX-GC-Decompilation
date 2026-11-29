/* MSL C (fdlibm): the pow wrapper (w_pow.c in the original library). */

#include "common.h"

f64 __ieee754_pow(f64, f64);
/* C library pow(): thin wrapper over the fdlibm __ieee754_pow implementation. */
f64 pow(f64 x, f64 y) {
    return __ieee754_pow(x, y);
}
