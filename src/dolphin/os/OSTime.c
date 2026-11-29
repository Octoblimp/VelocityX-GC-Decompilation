/* Dolphin SDK OS library: the time base and calendar conversion. */

#include <dolphin/os.h>

/* Compiler state this code was built with: the earlier SDK files' leftovers, and OSThread.c's
   un-pushed optimization_level 1. */
#pragma dont_inline on

#define OS_SYSTEM_TIME (*(OSTime *)0x800030D8) /* time base offset kept across resets */

/* Read through a plain pointer rather than <dolphin/os.h>'s __OSBusClock. */
#define TIMER_CLOCK (*(volatile u32 *)0x800000F8 / 4)

#define SECS_IN_DAY    86400
#define BIAS           0xB2575 /* days from 1 Jan 0000 to 1 Jan 2000, the time base epoch */

/* Day of the year each month starts on. */
static s32 YearDays[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
static s32 LeapYearDays[12] = { 0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335 };

/* The SDK reads the time base in asm; this build's source has a stub. */
OSTime OSGetTime(void) {
    return 0;
}

OSTick OSGetTick(void) {
    return __mftb();
}

#pragma push
#pragma scheduling off
OSTime __OSGetSystemTime(void) {
    BOOL enabled;
    OSTime dummy;
    OSTime result;

    enabled = OSDisableInterrupts();
    result = OSGetTime() + OS_SYSTEM_TIME;
    OSRestoreInterrupts(enabled);
    return result;
}
#pragma pop

#pragma peephole off
#pragma dont_inline off
static inline int IsLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

/* Leap days in the years before `year`. */
static inline int GetLeapDays(int year) {
    if (year < 1) {
        return 0;
    }
    return (year + 3) / 4 - (year - 1) / 100 + (year - 1) / 400;
}

/* Fills in mday, mon, year, wday and yday of `td` from a day count since 1 Jan 0000. */
static void GetDates(s32 days, OSCalendarTime *td) {
    s32 year;
    s32 yearStartDay;
    s32 month;
    s32 *monthStartDays;

    td->wday = (days + 6) % 7; /* 1 Jan 0000 was a Saturday */
    for (year = days / 365; days < (yearStartDay = year * 365 + GetLeapDays(year)); year--) {
    }
    days -= yearStartDay;
    td->year = year;
    td->yday = days;
    monthStartDays = IsLeapYear(year) ? LeapYearDays : YearDays;
    for (month = 12; days < monthStartDays[--month];) {
    }
    td->mon = month;
    td->mday = days - monthStartDays[month] + 1;
}

#pragma dont_inline on
void OSTicksToCalendarTime(OSTime ticks, OSCalendarTime *td) {
    int days;
    int secs;
    OSTime ticksInSec;

    ticksInSec = ticks % (OSTime)TIMER_CLOCK;
    if (ticksInSec < 0) {
        ticksInSec += (OSTime)TIMER_CLOCK;
    }
    td->usec = (s32)(((ticksInSec) * 8) / (TIMER_CLOCK / 125000) % 1000);
    td->msec = (s32)((ticksInSec) / (TIMER_CLOCK / 1000) % 1000);

    ticks -= ticksInSec;
    days = (int)((ticks / TIMER_CLOCK) / SECS_IN_DAY + BIAS);
    secs = (int)((ticks / TIMER_CLOCK) % SECS_IN_DAY);
    if (secs < 0) {
        days -= 1;
        secs += SECS_IN_DAY;
    }

    GetDates(days, td);
    td->hour = secs / 60 / 60;
    td->min = (secs / 60) % 60;
    td->sec = secs % 60;
}
