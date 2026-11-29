#ifndef DOLPHIN_EXI_H
#define DOLPHIN_EXI_H

/* The parts of the Dolphin SDK's EXI (external interface) API this project uses so far. */

#include <dolphin/os.h>

#define EXI_READ  0
#define EXI_WRITE 1

#define EXI_FREQ_8M 3

typedef void (*EXICallback)(s32 chan, OSContext *context);

BOOL EXILock(s32 chan, u32 dev, EXICallback unlockedCallback);
BOOL EXIUnlock(s32 chan);
BOOL EXISelect(s32 chan, u32 dev, u32 freq);
BOOL EXIDeselect(s32 chan);
BOOL EXIImm(s32 chan, void *buf, s32 len, u32 type, EXICallback callback);
BOOL EXIImmEx(s32 chan, void *buf, s32 len, u32 mode);
BOOL EXIDma(s32 chan, void *buf, s32 len, u32 type, EXICallback callback);
BOOL EXISync(s32 chan);

#endif
