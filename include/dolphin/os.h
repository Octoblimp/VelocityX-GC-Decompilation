#ifndef DOLPHIN_OS_H
#define DOLPHIN_OS_H

/* The parts of the Dolphin SDK's <dolphin/os.h> (GCN_SDK_20-Apr-2004) this project uses so far,
   written to expand exactly as the SDK's do on hardware builds. */

#include <dolphin/types.h>

#define AT_ADDRESS(xyz) : (xyz)

#define OS_CACHED_REGION_PREFIX 0x8000
#define OS_BASE_CACHED          (OS_CACHED_REGION_PREFIX << 16)

typedef s64 OSTime;
typedef u32 OSTick;

#define OSRoundUp32B(x)   (((u32)(x) + 32 - 1) & ~(32 - 1))
#define OSRoundDown32B(x) (((u32)(x)) & ~(32 - 1))

void OSInit(void);
void OSPanic(const char *file, int line, const char *msg, ...);

/* Arena and heap */
typedef int OSHeapHandle;
extern volatile OSHeapHandle __OSCurrHeap;
void *OSGetArenaLo(void);
void *OSGetArenaHi(void);
void OSSetArenaLo(void *newLo);
void OSSetArenaHi(void *newHi);
void *OSInitAlloc(void *arenaStart, void *arenaEnd, int maxHeaps);
OSHeapHandle OSCreateHeap(void *start, void *end);
OSHeapHandle OSSetCurrentHeap(OSHeapHandle heap);
void *OSAllocFromHeap(OSHeapHandle heap, u32 size);
void OSFreeToHeap(OSHeapHandle heap, void *ptr);

/* Reset */
#define OS_RESET_RESTART 0
#define OS_RESET_HOTRESET 1
BOOL OSGetResetButtonState(void);
void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu);

u32 __OSBusClock  AT_ADDRESS(OS_BASE_CACHED | 0x00F8); /* set by the boot ROM */
u32 __OSCoreClock AT_ADDRESS(OS_BASE_CACHED | 0x00FC);
#define OS_BUS_CLOCK   __OSBusClock
#define OS_CORE_CLOCK  __OSCoreClock
#define OS_TIMER_CLOCK (OS_BUS_CLOCK / 4)

#define OSTicksToMilliseconds(ticks) ((ticks) / (OS_TIMER_CLOCK / 1000))
#define OSTicksToMicroseconds(ticks) (((ticks) * 8) / (OS_TIMER_CLOCK / 125000))
#define OSMillisecondsToTicks(msec)  ((msec) * (OS_TIMER_CLOCK / 1000))
#define OSMicrosecondsToTicks(usec)  (((usec) * (OS_TIMER_CLOCK / 125000)) / 8)

BOOL OSDisableInterrupts(void);
BOOL OSRestoreInterrupts(BOOL level);

typedef struct OSContext {
    u32 gpr[32];
    u32 cr;
    u32 lr;
    u32 ctr;
    u32 xer;
    f64 fpr[32];
    u32 fpscr_pad;
    u32 fpscr;
    u32 srr0;
    u32 srr1;
    u16 mode;
    u16 state;
    u32 gqr[8];
    u32 psf_pad;
    f64 psf[32];
} OSContext;

typedef s32 OSPriority;
typedef struct OSThread OSThread;
typedef struct OSMutex OSMutex;

typedef struct OSThreadQueue {
    OSThread *head;
    OSThread *tail;
} OSThreadQueue;

typedef struct OSThreadLink {
    OSThread *next;
    OSThread *prev;
} OSThreadLink;

typedef struct OSMutexQueue {
    OSMutex *head;
    OSMutex *tail;
} OSMutexQueue;

/* The layout of the SDK this game was built with: no error/specific fields yet (0x310 bytes). */
struct OSThread {
    OSContext context;
    u16 state;
    u16 attr;
    s32 suspend;
    OSPriority priority;
    OSPriority base;
    void *val;
    OSThreadQueue *queue;
    OSThreadLink link;
    OSThreadQueue queueJoin;
    OSMutex *mutex;
    OSMutexQueue queueMutex;
    OSThreadLink linkActive;
    u8 *stackBase;
    u32 *stackEnd;
};

#define OS_THREAD_ATTR_DETACH 0x0001u

OSThread *OSGetCurrentThread(void);
BOOL OSCreateThread(OSThread *thread, void *(*func)(void *), void *param, void *stack, u32 stackSize,
                    OSPriority priority, u16 attr);
void OSExitThread(void *val);
s32 OSResumeThread(OSThread *thread);

OSTick OSGetTick(void);
OSTime OSGetTime(void);

typedef struct OSCalendarTime {
    int sec;  /* seconds after the minute [0, 61] */
    int min;  /* minutes after the hour [0, 59] */
    int hour; /* hours since midnight [0, 23] */
    int mday; /* day of the month [1, 31] */
    int mon;  /* month since January [0, 11] */
    int year; /* years since 0000 */
    int wday; /* days since Sunday [0, 6] */
    int yday; /* days since January 1 [0, 365] */
    int msec; /* milliseconds after the second [0, 999] */
    int usec; /* microseconds after the millisecond [0, 999] */
} OSCalendarTime;

void OSTicksToCalendarTime(OSTime ticks, OSCalendarTime *td);

/* From <dolphin/os/OSFastCast.h>: sets GQR2-5 for u8, u16, s8 and s16 paired-single loads and stores. */
static inline void OSInitFastCast(void) {
    asm {
        li   r3, 0x0004
        oris r3, r3, 0x0004
        mtspr GQR2, r3
        li   r3, 0x0005
        oris r3, r3, 0x0005
        mtspr GQR3, r3
        li   r3, 0x0006
        oris r3, r3, 0x0006
        mtspr GQR4, r3
        li   r3, 0x0007
        oris r3, r3, 0x0007
        mtspr GQR5, r3
    }
}

#endif
