/* Dolphin SDK AX library: the AX DSP microcode image and its length. */

#include "common.h"

/* Extracted from the DOL at build time (config.yml extract). */
u8 axDspSlave[] __attribute__((aligned(32))) = {
#include "dolphin/ax/axDspSlave.inc"
};

u16 axDspSlaveLength = sizeof(axDspSlave);
