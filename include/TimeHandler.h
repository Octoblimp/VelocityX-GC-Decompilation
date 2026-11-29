#ifndef TIMEHANDLER_H
#define TIMEHANDLER_H

#include "common.h"
#include <dolphin/os.h>

/* Frame timing, updated once per frame by TimeHandler_Heartbeat. */
extern s32 g_iDeltaTimeMS[2];   /* frame delta, whole milliseconds (only [0] is used) */
extern s32 g_iLastDeltaTimeMS;  /* previous frame's g_iDeltaTimeMS */
extern u32 g_iDeltaTime60th;    /* frame delta, whole 60ths of a second */
extern f32 g_fDeltaTimeMS;      /* frame delta, milliseconds */
extern f32 g_fDeltaTime60th;    /* frame delta, 60ths of a second */
extern f32 g_fDeltaTimeSec;     /* frame delta, seconds */
extern f32 g_fDeltaTimeSec_inv; /* 1 / g_fDeltaTimeSec */
extern s32 g_iLastTimeMS;       /* time of the last heartbeat, milliseconds */
extern u8 g_iTimeShift;         /* nonzero while slow motion is on */

extern OSCalendarTime g_todaysDate;

/* Free-running countdown timers, in milliseconds. */
extern s32 g_timer300;
extern s32 g_timer163;
extern s32 g_timer78[2]; /* only [0] is used */

void TimeHandler_Init(void);
void TimeHandler_Heartbeat(void);
void TimeHandler_SetTimeElapsedSec_f32(f32 seconds);
void TimeHandler_SetSlowMotion(void);

void Timer_Heartbeat(void);
s8 Timer_Interrupt300(void);

void Performance_Start(void);
void Performance_End(void);
void Release_Performance_Get(u32 *outUs);
void Release_Performance_Diff(u32 *startUs);

#endif
