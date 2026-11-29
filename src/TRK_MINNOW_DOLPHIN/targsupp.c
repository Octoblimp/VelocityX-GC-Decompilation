/* MetroTRK: file-support traps the program calls (the original was targsupp.s; names as in the MetroTRK
   library's targsupp.o). Each raises a support request (twui r0,0, written as twi 31) for the debugger
   to handle and returns with the result in r3. */

#include <dolphin/trk.h>

/* TRKAccessFile */
asm u8 TRKConsoleRequest(s32 command, s32 read, s32 *length, s32 buf) {
    nofralloc
    twi 31, r0, 0 /* twui r0,0 */
    blr
}

asm void TRKOpenFile(void) {
    nofralloc
    twi 31, r0, 0 /* twui r0,0 */
    blr
}

asm s32 TRKCloseFile(s32 command, s32 handle) {
    nofralloc
    twi 31, r0, 0 /* twui r0,0 */
    blr
}

asm void TRKPositionFile(void) {
    nofralloc
    twi 31, r0, 0 /* twui r0,0 */
    blr
}
