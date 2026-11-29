#ifndef DOLPHIN_OS_OSCONTEXT_H
#define DOLPHIN_OS_OSCONTEXT_H

/* Saved processor state and FPU context switching (the parts of the SDK's OSContext.h used here).
   OSContext itself is in <dolphin/os.h>. */

#include <dolphin/os.h>

#define OS_CONTEXT_MODE_FPU      0x01 /* the FPU registers are saved too */
#define OS_CONTEXT_STATE_FPSAVED 0x01 /* fpr[] holds valid values */
#define OS_CONTEXT_STATE_EXC     0x02 /* saved by an exception */

/* Low-memory OS globals. */
#define OS_CURRENTCONTEXT_PADDR 0x00C0                          /* physical address of the current context */
#define __OSCurrentContext      (*(OSContext **)0x800000D4)
#define __OSFPUContext          (*(OSContext **)0x800000D8) /* the context that owns the FPU */

void OSSetCurrentContext(OSContext *context);
OSContext *OSGetCurrentContext(void);
u32 OSSaveContext(OSContext *context);
void OSLoadContext(OSContext *context);
u32 OSGetStackPointer(void);
void OSClearContext(OSContext *context);
void OSInitContext(OSContext *context, u32 pc, u32 sp);
void OSDumpContext(OSContext *context);
void __OSContextInit(void);

#endif
