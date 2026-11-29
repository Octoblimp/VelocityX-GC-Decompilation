/* Dolphin SDK DSP library: debug output (empty in release builds). */

#include "common.h"

void __DSP_debug_printf(const char *fmt, ...);

/* Debug printf from the DSP SDK; stripped in release builds, so it does nothing. */
void __DSP_debug_printf(const char *fmt, ...) {
}
