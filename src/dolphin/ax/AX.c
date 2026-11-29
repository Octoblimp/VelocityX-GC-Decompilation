/* Dolphin SDK AX library: initialisation. */

#include "common.h"

void __AXAllocInit(void);
void __AXVPBInit(void);
void __AXSPBInit(void);
void __AXAuxInit(void);
void __AXClInit(void);
void __AXOutInit(void);

/* Initializes the audio-extension (AX) library: allocator, voices, parameter blocks, aux buses, command list and output. */
void AXInit(void) {
    __AXAllocInit();
    __AXVPBInit();
    __AXSPBInit();
    __AXAuxInit();
    __AXClInit();
    __AXOutInit();
}

void __AXAllocQuit(void);
void __AXVPBQuit(void);
void __AXSPBQuit(void);
void __AXAuxQuit(void);
void __AXClQuit(void);
void __AXOutQuit(void);
/* Shuts down the AX audio library by quitting each of its subsystems. */
void AXQuit(void) {
    __AXAllocQuit();
    __AXVPBQuit();
    __AXSPBQuit();
    __AXAuxQuit();
    __AXClQuit();
    __AXOutQuit();
}
