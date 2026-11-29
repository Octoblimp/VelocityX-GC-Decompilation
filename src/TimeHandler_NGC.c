#include "TimeHandler.h"

#define MIN_FRAME_US 1000  /* clamp: never step less than 1 ms per frame */
#define MAX_FRAME_US 34000 /* clamp: never step more than 34 ms per frame */

OSCalendarTime g_todaysDate;

/* m_iLastTimeUs is 8 bytes in the original, but only its first word is ever used. */

/* .sbss is laid out in reverse declaration order, so keep the order below. */
u32 m_iLastTimeUs[2];
u32 m_iDeltaTimeUs;
u32 max_time; /* highest time seen, used to undo a tick counter wraparound */

void TimeHandler_Init(void) {
    m_iLastTimeUs[0] = OSTicksToMicroseconds(OSGetTick());
    m_iDeltaTimeUs = 1;
    OSTicksToCalendarTime(OSGetTime(), &g_todaysDate);
}

void TimeHandler_Heartbeat(void) {
    u32 timeUs;
    u32 deltaUs;

    timeUs = OSTicksToMicroseconds(OSGetTick());
    if (max_time < timeUs) {
        max_time = timeUs;
    }

    deltaUs = timeUs - m_iLastTimeUs[0];
    if (m_iLastTimeUs[0] > timeUs) {
        /* the tick counter wrapped around */
        deltaUs = (timeUs + max_time) - m_iLastTimeUs[0];
    }
    m_iDeltaTimeUs = deltaUs;
    if (deltaUs >= MAX_FRAME_US) {
        m_iDeltaTimeUs = MAX_FRAME_US;
    }
    if (m_iDeltaTimeUs < MIN_FRAME_US) {
        m_iDeltaTimeUs = MIN_FRAME_US;
    }
    m_iLastTimeUs[0] = timeUs;

    g_iLastDeltaTimeMS = g_iDeltaTimeMS[0];
    g_iDeltaTimeMS[0] = m_iDeltaTimeUs / 1000;
    g_fDeltaTimeMS = m_iDeltaTimeUs / 1000.0f;
    g_iLastTimeMS = timeUs / 1000;
    g_fDeltaTime60th = g_fDeltaTimeMS / 16.666666f;
    g_fDeltaTimeSec = g_fDeltaTimeMS / 1000.0f;
    g_iDeltaTime60th = g_fDeltaTime60th;
    g_fDeltaTimeSec_inv = 1.0f / g_fDeltaTimeSec;
}

/* Sets the frame delta directly instead of measuring it. */
void TimeHandler_SetTimeElapsedSec_f32(f32 seconds) {
    u32 deltaMS = 1000.0f * seconds;

    g_iDeltaTimeMS[0] = deltaMS;
    g_fDeltaTimeSec = seconds;
    g_fDeltaTime60th = (f32)deltaMS / 16.666666f;
    g_fDeltaTimeSec_inv = 1.0f / seconds;
}

/* Profiling hooks, compiled out of the release build. */
void Performance_Start(void) {
}

void Performance_End(void) {
}

void Release_Performance_Get(u32 *outUs) {
    *outUs = OSTicksToMicroseconds(OSGetTick());
}

/* Turns a timestamp from Release_Performance_Get into the microseconds elapsed since then. */
void Release_Performance_Diff(u32 *startUs) {
    u32 nowUs = OSTicksToMicroseconds(OSGetTick());
    u32 start = *startUs;

    if (nowUs < start) {
        nowUs += max_time;
    }
    *startUs = nowUs - start;
}
