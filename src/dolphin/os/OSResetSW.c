/* Dolphin SDK OS library: the reset switch (button) interrupt and its debounced state. */

#include <dolphin/os.h>
#include <dolphin/os/OSAlarm.h>
#include <dolphin/os/OSInterrupt.h>

typedef void (*OSResetCallback)(void);

/* PI interrupt cause register: bit 16 reads 0 while the reset switch is pressed. */
#define PI_INTSR       (*(volatile u32 *)0xCC003000)
#define PI_RSW_STATE   0x10000
#define PI_INTSR_RSWST 2 /* writing this acknowledges the reset switch interrupt */

#define OS_RESET_SWITCH_INTERRUPT_MASK 0x200 /* OS_INTERRUPTMASK_PI_RSW */

/* Read through a plain pointer rather than <dolphin/os.h>'s __OSBusClock, which schedules differently. */
#define BUS_CLOCK (*(u32 *)0x800000F8)

#define OS_BOOT_INFO_RESET_ALARM (*(u8 *)0x800030E3) /* minutes until an automatic reset (0 = off) */

extern OSTime __OSStartTime;
u64 __div2i(OSTime a, u64 b);

/* The switch state. dtk splits each 8-byte OSTime into two 4-byte symbols (HoldUp/lbl_803C7284,
   HoldDown/g_loadFlags), so they are declared through their first half. */
extern OSResetCallback ResetCallback;
extern BOOL Down;
extern BOOL LastState;
extern s32 HoldUp;
extern s32 HoldDown;
#define HOLD_UP   (*(OSTime *)&HoldUp)
#define HOLD_DOWN (*(OSTime *)&HoldDown)

void __OSResetSWInterruptHandler(__OSInterrupt interrupt, OSContext *context) {
    OSTime timeout;
    OSResetCallback callback;

    /* Debounce: wait 100 us for the switch to settle. */
    HOLD_DOWN = __OSGetSystemTime();
    timeout = ((BUS_CLOCK / 4 / 125000) * 100) >> 3;
    for (; __OSGetSystemTime() - HOLD_DOWN < timeout && !(PI_INTSR & PI_RSW_STATE);) {
    }
    if (!(PI_INTSR & PI_RSW_STATE)) {
        LastState = Down = TRUE;
        __OSMaskInterrupts(OS_RESET_SWITCH_INTERRUPT_MASK);
        if (ResetCallback) {
            callback = ResetCallback;
            ResetCallback = NULL;
            callback();
        }
    }
    PI_INTSR = PI_INTSR_RSWST;
}

/* Returns TRUE while the reset button counts as pressed: held, released less than 40 ms ago, or
   (with the boot info's reset alarm set) once per two seconds after the alarm time has passed. */
BOOL OSGetResetButtonState(void) {
    BOOL enabled;
    s32 state; /* s32 rather than BOOL: the int/long choice changes the stack frame */
    s32 last;
    OSTime now;
    OSTime fire;
    u32 minutes;

    enabled = OSDisableInterrupts();
    now = __OSGetSystemTime();
    if (!(PI_INTSR & PI_RSW_STATE)) {
        if (Down == FALSE) {
            Down = TRUE;
            state = (HOLD_UP != 0) ? TRUE : FALSE;
            HOLD_DOWN = now;
        } else {
            state = (HOLD_UP != 0 || (now - HOLD_DOWN) > (OSTime)((BUS_CLOCK / 4 / 125000) * 100 / 8)) ? TRUE
                                                                                                         : FALSE;
        }
    } else if (Down != FALSE) {
        Down = FALSE;
        last = LastState;
        state = last;
        if (last != FALSE) {
            HOLD_UP = now;
        } else {
            HOLD_UP = 0;
        }
    } else if (HOLD_UP != 0 && (now - HOLD_UP) < (OSTime)((BUS_CLOCK / 4 / 1000) * 40)) {
        state = TRUE;
    } else {
        state = FALSE;
        HOLD_UP = 0;
    }
    LastState = state;
    minutes = OS_BOOT_INFO_RESET_ALARM & 0x3F;
    if (minutes != 0) {
        fire = (OSTime)(s32)(minutes * 60);
        fire = fire * (BUS_CLOCK / 4);
        fire += __OSStartTime;
        if (fire < now) {
            now -= fire;
            now = __div2i(now, BUS_CLOCK / 4);
            now = __div2i(now, 2);
            if ((now & 1) == 0) {
                state = TRUE;
            } else {
                state = FALSE;
            }
        }
    }
    OSRestoreInterrupts(enabled);
    return state;
}
