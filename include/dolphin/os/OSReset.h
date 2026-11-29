#ifndef DOLPHIN_OS_OSRESET_H
#define DOLPHIN_OS_OSRESET_H

/* Reset callbacks and the low-level reset paths (the parts of the SDK's OSReset.h not in <dolphin/os.h>). */

#include <dolphin/os.h>

/* Called twice on reset: first with final == FALSE until every callback returns TRUE, then with TRUE. */
typedef BOOL (*OSResetFunction)(BOOL final);
typedef struct OSResetFunctionInfo OSResetFunctionInfo;

struct OSResetFunctionInfo {
    OSResetFunction func;      /* 0x00 */
    u32 priority;              /* 0x04: lower runs first */
    OSResetFunctionInfo *next; /* 0x08 */
    OSResetFunctionInfo *prev; /* 0x0C */
};

void OSRegisterResetFunction(OSResetFunctionInfo *info);

void __OSDoHotReset(u32 resetCode);
void __OSReboot(u32 resetCode, BOOL forceMenu);

#endif
