#ifndef DOLPHIN_SI_H
#define DOLPHIN_SI_H

/* The parts of the Dolphin SDK's <dolphin/si.h> (serial interface) used so far. */

#include <dolphin/os.h>

typedef void (*SICallback)(s32 chan, u32 sr, OSContext *context);
typedef void (*SITypeAndStatusCallback)(s32 chan, u32 type);

BOOL SITransfer(s32 chan, void *output, u32 outputBytes, void *input, u32 inputBytes, SICallback callback,
                OSTime delay);
u32 SIGetTypeAsync(s32 chan, SITypeAndStatusCallback callback);

#endif
