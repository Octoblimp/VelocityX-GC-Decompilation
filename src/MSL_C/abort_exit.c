/* MSL C: exit and abort (abort_exit.c in the original library). */

#include "common.h"

extern void (*_dtors[])(void);
void __destroy_global_chain(void);
int raise(s32);
void _ExitProcess(void);

/* Declared in reverse: the compiler lays out .sbss last-declared first. */
/* Cleanup hooks installed by the console driver and stdio. */
void (*__console_exit)(void);
void (*__stdio_exit)(void);
static s32 __atexit_curr_func;
/* Nonzero once abort() has started; exit() then skips the destructors and stdio cleanup. */
s32 __aborting;
/* Functions registered with atexit, run last-in first-out. */
static void (*__atexit_funcs[64])(void);

/* Runs the atexit and static destructors, flushes stdio and the console, then ends the process. */
void exit(int status) {
    void (**fp)(void);

    if (__aborting == 0) {
        __destroy_global_chain();
        for (fp = _dtors; *fp != NULL; fp++) {
            (*fp)();
        }
        if (__stdio_exit != NULL) {
            __stdio_exit();
            __stdio_exit = NULL;
        }
    }
    while (__atexit_curr_func > 0) {
        __atexit_funcs[--__atexit_curr_func]();
    }
    if (__console_exit != NULL) {
        __console_exit();
        __console_exit = NULL;
    }
    _ExitProcess();
}

/* Raises SIGABRT, runs registered atexit handlers in reverse order, then exits the process. */
void abort(void) {
    raise(1);
    __aborting = 1;
    while (__atexit_curr_func > 0) {
        __atexit_funcs[--__atexit_curr_func]();
    }
    if (__console_exit != 0) {
        __console_exit();
        __console_exit = 0;
    }
    _ExitProcess();
}
