#ifndef DOLPHIN_DB_H
#define DOLPHIN_DB_H

/* The debugger interface in low memory (the parts of the SDK's <dolphin/db.h> used here). */

#include <dolphin/os.h>
#include <dolphin/os/OSException.h>

typedef struct DBInterface {
    u32 bPresent;                     /* 0x00 */
    u32 exceptionMask;                /* 0x04: one bit per __OSException the debugger handles */
    void (*ExceptionDestination)(void); /* 0x08: physical address */
    void *exceptionReturn;            /* 0x0C */
} DBInterface;

#define OS_DBINTERFACE_ADDR 0x00000040

extern DBInterface *__DBInterface;
extern BOOL DBVerbose;

void DBInit(void);
BOOL __DBIsExceptionMarked(__OSException exception);

#endif
