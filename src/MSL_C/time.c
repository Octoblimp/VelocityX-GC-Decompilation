/* MSL C: time (time.c in the original library). */

#include "common.h"

s32 __get_time(void);

/* C library time(): returns the current time, also storing it through out_time if non-null. */
s32 time(s32 *out_time) {
    s32 now = __get_time();
    if (out_time) {
        *out_time = now;
    }
    return now;
}
