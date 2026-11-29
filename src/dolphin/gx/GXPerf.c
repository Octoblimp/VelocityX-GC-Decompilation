/* Dolphin SDK GX library: GPU performance metrics. */

#include "common.h"

/* Clears the GP performance metric counters by writing to the CP register block (offset 4). */
void GXClearGPMetric(void) {
    extern void *__cpReg;
    M2C_FIELD(__cpReg, s16 *, 4) = 4;
}
