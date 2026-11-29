#include <dolphin/types.h>

/* This file was built with read-only string literals and with register save/restore
   done by lmw/stmw. */
#pragma readonly_strings on
#pragma use_lmw_stmw on

/* Debug output, compiled out of this build. */
void Dprintf(const char *fmt, ...) {
}
