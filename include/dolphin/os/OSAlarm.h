#ifndef DOLPHIN_OS_OSALARM_H
#define DOLPHIN_OS_OSALARM_H

/* One-shot and periodic alarms driven by the decrementer (the SDK's OSAlarm.h). */

#include <dolphin/os.h>

typedef struct OSAlarm OSAlarm;
typedef void (*OSAlarmHandler)(OSAlarm *alarm, OSContext *context);

struct OSAlarm {
    OSAlarmHandler handler; /* 0x00: NULL while the alarm is not queued */
    u32 tag;                /* 0x04 */
    OSTime fire;            /* 0x08: time base value it goes off at */
    OSAlarm *prev;          /* 0x10 */
    OSAlarm *next;          /* 0x14 */
    OSTime period;          /* 0x18: 0 for a one-shot alarm */
    OSTime start;           /* 0x20: first fire time of a periodic alarm */
};

void OSInitAlarm(void);
void OSCreateAlarm(OSAlarm *alarm);
void OSSetAlarm(OSAlarm *alarm, OSTime tick, OSAlarmHandler handler);
void OSCancelAlarm(OSAlarm *alarm);

OSTime __OSGetSystemTime(void);

#endif
