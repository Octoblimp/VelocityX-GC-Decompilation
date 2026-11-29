/* odenotstub.c from the SDK's odenotstub library: tells the debugger glue that the real
 * (non-stub) debugger driver is linked. */

#include "common.h"

/* Returns 0: the Hudson debugger driver is not a stub in this build. */
s32 Hu_IsStub(void) {
    return 0;
}
