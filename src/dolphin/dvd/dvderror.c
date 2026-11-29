/* Dolphin SDK DVD library: storing the last drive error code in SRAM. */

#include "common.h"

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma dont_inline on

static u8 ErrorCode2Num(s32);
void *__OSLockSramEx(void);
BOOL __OSUnlockSramEx(s32);
void __DVDStoreErrorCode(u32);

/* The drive error codes that have a log index; the index is the position in this table. */
static u32 ErrorTable[18] = {
    0x00000000, 0x00023A00, 0x00062800, 0x00030200, 0x00031100, 0x00052000,
    0x00052001, 0x00052100, 0x00052400, 0x00052401, 0x00052402, 0x000B5A01,
    0x00056300, 0x00020401, 0x00020400, 0x00040800, 0x00100007, 0x00000000,
};

/* Maps a 24-bit Dolphin DVD hardware error code to its compact log index. */
static u8 ErrorCode2Num(s32 errorCode) {
    s32 i;

    for (i = 0; i < 18; i++) {
        if ((u32)errorCode == ErrorTable[i]) {
            return i;
        }
    }
    if ((u32)errorCode >= 0x100000 && (u32)errorCode <= 0x100008) {
        return 0x11;
    }
    return 0x1D;
}

/* Stores a compact byte for the DVD error code in the SRAM flash-ID area (offset 0x24). */
void __DVDStoreErrorCode(u32 error) {
    u8 code;
    u32 diff;
    u32 category;
    u8 num;

    diff = error + 0xFEDD0000; /* error - 0x01230000 */
    if (diff == 0x4567U) {
        code = 0xFF;
    } else if (diff == 0x4568U) {
        code = 0xFE;
    } else {
        category = error >> 0x18U;
        num = ErrorCode2Num(error & 0xFFFFFF);
        if (category >= 6U) {
            category = 6;
        }
        code = num + (category * 0x1E);
    }
    ((u8 *)__OSLockSramEx())[0x24] = code;
    __OSUnlockSramEx(1);
}
