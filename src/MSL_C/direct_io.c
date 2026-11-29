/* MSL C: fwrite (direct_io.c in the original library). __fwrite, the real implementation, is
 * not decompiled. */

#include "common.h"

u32 __fwrite();

/* C library fwrite: tail-calls the internal __fwrite implementation with the same arguments. */
void fwrite(void) {
    __fwrite();
}
