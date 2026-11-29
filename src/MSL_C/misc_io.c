/* MSL C: __stdio_atexit (misc_io.c in the original library). */

#include "common.h"

extern void (*__stdio_exit)(void);
void __close_all(void);

/* Registers __close_all as the stdio exit handler, run at program exit to close open files. */
void __stdio_atexit(void) {
    __stdio_exit = __close_all;
}
