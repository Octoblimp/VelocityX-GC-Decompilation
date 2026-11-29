#include "common.h"

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma readonly_strings on
#pragma dont_inline on
#pragma pool_data off
#pragma use_lmw_stmw on

/* Reads a big-endian 4-byte chunk ID. */
asm s32 GetID_(u8 *bytes) {
    fralloc
    lbz r5, 0(r3)
    lbz r6, 1(r3)
    slwi r5, r5, 8
    or r5, r5, r6
    lbz r6, 2(r3)
    slwi r5, r5, 8
    or r5, r5, r6
    lbz r6, 3(r3)
    slwi r5, r5, 8
    or r3, r5, r6
    frfree
    blr
}
/* Reads the big-endian 4-byte form type at offset 8 of a chunk header. */
asm s32 GetType_(u8 *chunk) {
    fralloc
    lbz r4, 8(r3)
    lbz r5, 9(r3)
    slwi r4, r4, 8
    or r4, r4, r5
    lbz r5, 10(r3)
    slwi r4, r4, 8
    or r4, r4, r5
    lbz r5, 11(r3)
    slwi r4, r4, 8
    or r3, r4, r5
    frfree
    blr
}
/* Returns nonzero if the big-endian 4-byte ID stored at `idPtr` equals `expectedID`. */
s8 CmpID_(u8 *idPtr, s32 expectedID) {
    s8 result = GetID_(idPtr) == expectedID;
    return result;
}

/* Returns nonzero if the 4-byte big-endian type tag at offset 8 of the header equals `type`. */
s8 CmpType_(u8 *header, s32 type) {
    s8 result = GetType_(header) == type;
    return result;
}
