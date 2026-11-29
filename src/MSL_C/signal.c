/* MSL C: raise (signal.c in the original library). */

#include "common.h"

#define SIG_IGN_VALUE 1 /* SIG_IGN as stored in the handler table */

/* Handler table (raise() accepts signals 1..6). */
static void (*signal_funcs[8])(s32);
void exit();

/* raise: deliver signal `sig` (1-6) to its installed handler. SIG_IGN and an unset
   SIG_DFL handler for SIGINT-like sig 1 return 0; other unset handlers exit. Each handler
   is cleared (reset to default) after it is taken, unless it is SIG_IGN. */
int raise(long sig) {
    void (*handler)(s32);

    if (sig < 1 || sig > 6) {
        return -1;
    }
    handler = signal_funcs[sig - 1];
    if ((u32)handler != SIG_IGN_VALUE) {
        signal_funcs[sig - 1] = 0;
    }
    if ((u32)handler == SIG_IGN_VALUE || (handler == 0 && sig == 1)) {
        return 0;
    }
    if (handler == 0) {
        exit(0);
    }
    handler(sig);
    return 0;
}
