#ifndef DOLPHIN_OS_OSTHREAD_H
#define DOLPHIN_OS_OSTHREAD_H

/* Thread queues and the scheduler (the parts of the SDK's OSThread.h not in <dolphin/os.h>). */

#include <dolphin/os.h>

void OSInitThreadQueue(OSThreadQueue *queue);
void OSSleepThread(OSThreadQueue *queue);
void OSWakeupThread(OSThreadQueue *queue);
void OSCancelThread(OSThread *thread);

s32 OSDisableScheduler(void);
s32 OSEnableScheduler(void);
void __OSReschedule(void);

#endif
