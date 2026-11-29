/* MSL C (fdlibm): copysign (s_copysign.c in the original library). */

#include "common.h"

/* Returns x with the sign of y (high-word bit manipulation, as in MSL math). */
f64 copysign(f64 x, f64 y) {
    s32 xHigh = *(s32 *)&x;
    s32 yHigh = *(s32 *)&y;
    *(s32 *)&x = (xHigh & 0x7FFFFFFF) | (yHigh & 0x80000000);
    return x;
}
