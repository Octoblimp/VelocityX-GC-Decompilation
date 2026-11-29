/* AMC debugger EXI2 stubs (AmcExi2Stubs.c in the SDK's amcstubs library): the build links the
 * do-nothing versions of the EXI2 debugger-channel API. */

#include "common.h"

/* EXI channel 2 initialisation: intentionally empty (stubbed out in this build). */
void EXI2_Init(void) {
}

/* Intentionally empty: EXI channel 2 interrupts are not used (stub). */
void EXI2_EnableInterrupts(void) {
}

/* Stub: EXI2 polling is not supported, always reports 0. */
s32 EXI2_Poll(void) {
    return 0;
}

/* Stub: EXI channel 2 read is unsupported in this build; always returns 0. */
s32 EXI2_ReadN(void) {
    return 0;
}

/* EXI channel 2 write stub: does nothing and reports failure (0). */
s32 EXI2_WriteN(void) {
    return 0;
}

/* EXI channel 2 reservation stub; does nothing in this build. */
void EXI2_Reserve(void) {
}

/* Releases the EXI channel 2 reservation: intentionally empty (stubbed out in this build). */
void EXI2_Unreserve(void) {
}

/* AMC (debugger comm) stub build: always reports that this is a stub. */
s32 AMC_IsStub(void) {
    return 1;
}
