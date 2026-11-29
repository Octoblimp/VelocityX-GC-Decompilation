/* MSL C: __write_console (uart_console_io.c in the original library). The other console
 * hooks, __read_console and __close_console, are in TRK_MINNOW_DOLPHIN/mslsupp.c. */

#include "common.h"

#define UART_BAUD_57600 0xE100

s32 InitializeUART(u32 baudRate);
s32 WriteUARTN(s32 buf, s32 count);
s32 __TRK_write_console(s32 handle, s32 buf, s32 *count, s32 mode);

/* Console write hook for the MSL runtime: initialises the EXI UART on first use, sends the
   buffer out through WriteUARTN, then forwards it to the TRK console. Returns 0 on success,
   1 on failure. */
s32 __write_console(s32 handle, s32 buf, s32 *count, s32 mode) {
    static s32 initialized;
    s32 err = 0;
    if (initialized == 0) {
        err = InitializeUART(UART_BAUD_57600);
        if (err == 0) {
            initialized = 1;
        }
    }
    if (err != 0) {
        return 1;
    }
    if (WriteUARTN(buf, *count) != 0) {
        *count = 0;
        return 1;
    }
    __TRK_write_console(handle, buf, count, mode);
    return 0;
}
