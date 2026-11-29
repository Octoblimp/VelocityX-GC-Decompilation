/* MetroTRK: console I/O for the MSL C library, routed to the debugger. */

#include <dolphin/trk.h>

#define TRK_CONSOLE_WRITE 0xD0
#define TRK_CONSOLE_READ 0xD1
#define TRK_CONSOLE_CLOSE 0xD3

/* MSL console results */
#define CONSOLE_OK 0
#define CONSOLE_ERROR 1
#define CONSOLE_EOF 2

#pragma optimization_level 2

/* Asks the debugger to close a console handle. */
int __close_console(int handle)
{
    u8 status;
    if (GetTRKConnected() == 0) {
        return CONSOLE_ERROR;
    }
    status = TRKCloseFile(TRK_CONSOLE_CLOSE, handle);
    switch (status) {
    case 0:
        return CONSOLE_OK;
    case 2:
        return CONSOLE_EOF;
    }
    return CONSOLE_ERROR;
}

/* Writes *count bytes from buf to the debugger console; *count gets the number written. */
s32 __TRK_write_console(s32 handle, s32 buf, s32 *count)
{
    unsigned long reply;
    u8 status;
    s32 length;

    if (GetUseSerialIO() == 0) {
        return CONSOLE_ERROR;
    }
    if (GetTRKConnected() == 0) {
        return CONSOLE_ERROR;
    }
    length = *count;
    reply = TRKConsoleRequest(TRK_CONSOLE_WRITE, 1, &length, buf);
    status = reply;
    *count = length;
    switch (status) {
    case 0:
        return CONSOLE_OK;
    case 2:
        return CONSOLE_EOF;
    default:
        return CONSOLE_ERROR;
    }
}

/* Reads up to *count bytes from the debugger console into buf; *count gets the number read. */
s32 __read_console(s32 handle, s32 buf, s32 *count) {
    unsigned long reply;
    u8 status;
    s32 length;

    if (GetUseSerialIO() == 0) {
        return CONSOLE_ERROR;
    }
    if (GetTRKConnected() == 0) {
        return CONSOLE_ERROR;
    }
    length = *count;
    reply = TRKConsoleRequest(TRK_CONSOLE_READ, 0, &length, buf);
    status = reply;
    *count = length;
    switch (status) {
    case 0:
        return CONSOLE_OK;
    case 2:
        return CONSOLE_EOF;
    default:
        return CONSOLE_ERROR;
    }
}
