/* MetroTRK: user-visible debug output. */

#include <dolphin/trk.h>

/* Declared non-variadic: the original call sets up no CR6 for varargs. */
void OSReport(const char *msg);

/* Debug-print (usr_put) setup hook; intentionally empty in this build. */
void usr_put_initialize(void) {
}

/* Prints a string one character at a time through OSReport with the TRK connection temporarily
   marked as down (so the output is not routed back to the debugger); always returns 0. */
int usr_puts_serial(const char *msg)
{
    int result = 0;
    char ch;
    char buf[2];
    int wasConnected;

    while (result == 0 && (ch = *msg++) != 0) {
        wasConnected = GetTRKConnected();
        buf[0] = ch;
        buf[1] = '\0';
        SetTRKConnected(0);
        OSReport(buf);
        SetTRKConnected(wasConnected);
        result = 0;
    }
    return result;
}
