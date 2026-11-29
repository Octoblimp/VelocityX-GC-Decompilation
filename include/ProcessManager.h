#ifndef PROCESSMANAGER_H
#define PROCESSMANAGER_H

#include "common.h"

typedef void (*ProcessFunc)(void);

void ProcessManager_Init(void);
void ProcessManager_Add(const char *name, ProcessFunc init, ProcessFunc heartbeat, ProcessFunc render, s32 flags);
void ProcessManager_Heartbeat(u32 flags);

#endif
