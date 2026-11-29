/* PowerPC EABI runtime: fetching the next variadic argument. */

#include "common.h"

/* Argument kinds the compiler passes to __va_arg. */
#define ARG_TYPE_ANY 0     /* any word-sized argument: the value itself is returned */
#define ARG_TYPE_LONGLONG 2
#define ARG_TYPE_DOUBLE 3

/* The PowerPC EABI va_list. */
typedef struct VaListState {
    s8 gprIndex;       /* 0x0: next GPR (r3-r10) to use */
    s8 fprIndex;       /* 0x1: next FPR (f1-f8) to use */
    u8 pad_02[2];
    u32 stackArgs;     /* 0x4: next argument on the stack */
    u32 savedGprBase;  /* 0x8: register save area (GPRs, then FPRs at +0x20) */
} VaListState;

#pragma use_lmw_stmw on
#pragma optimization_level 2

/* Returns the address of the next argument of the given kind (or, for ARG_TYPE_ANY, the
   argument itself), taking it from the register save area or the stack. */
s32 __va_arg(u8 *argList, s32 argType) {
    s32 alignmentPadding;
    u8 *indexPointer;
    s32 argumentIndex;
    s32 argumentSize;
    s32 indexLimit;
    s32 indexIncrement;
    s32 registerBase;
    s32 registerStride;
    s32 savedRegisters;
    s32 argument;

    argumentIndex = *(s8 *)argList;
    indexPointer = argList;
    indexLimit = 8;
    argumentSize = 4;
    indexIncrement = 1;
    alignmentPadding = 0;
    registerBase = 0;
    registerStride = 4;
    if (argType == ARG_TYPE_DOUBLE) {
        argumentIndex = *((s8 *)argList + 1);
        indexPointer = argList + 1;
        argumentSize = 8;
        registerBase = 0x20;
        registerStride = 8;
    }
    if (argType == ARG_TYPE_LONGLONG) {
        argumentSize = 8;
        indexLimit = 7;
        if (argumentIndex & 1) alignmentPadding = 1;
        indexIncrement = 2;
    }
    if (argumentIndex < indexLimit) {
        argumentIndex += alignmentPadding;
        savedRegisters = ((VaListState *)argList)->savedGprBase;
        argument = registerBase + argumentIndex * registerStride;
        argument = savedRegisters + argument;
        *indexPointer = argumentIndex + indexIncrement;
    } else {
        *indexPointer = 8;
        argument = ~(argumentSize - 1);
        {
            s32 next = argumentSize + ((VaListState *)argList)->stackArgs;
            next -= 1;
            argument &= next;
        }
        ((VaListState *)argList)->stackArgs = argument + argumentSize;
    }
    if (argType == ARG_TYPE_ANY) argument = *(s32 *)argument;
    return argument;
}
