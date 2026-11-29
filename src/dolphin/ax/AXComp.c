/* Dolphin SDK AX library: the DSP compressor gain table. */

#include "common.h"

/* Extracted from the DOL at build time (config.yml extract). */
u8 __AXCompressorTable[] = {
#include "dolphin/ax/__AXCompressorTable.inc"
};
