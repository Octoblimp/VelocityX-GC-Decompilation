/* MSL C: tanf, sinf and cosf. */

#include "common.h"

f64 tan(f64);

/* Single-precision tangent, computed via the double-precision tan(). */
f32 tanf(f64 x) {
    return (f32) tan(x);
}

f64 sin(f64);
/* Single-precision sine, computed through the double-precision sin. */
f32 sinf(f32 angle) {
    return sin(angle);
}

f64 cos(f64);
/* Single-precision cosine: computes the double cos and narrows it. */
f32 cosf(f64 angle) {
    return (f32) cos(angle);
}
