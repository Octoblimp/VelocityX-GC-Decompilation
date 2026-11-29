#ifndef DOLPHIN_PAD_H
#define DOLPHIN_PAD_H

/* The parts of the Dolphin SDK's <dolphin/pad.h> this project uses so far. */

#include <dolphin/types.h>

typedef struct PADStatus {
    u16 button;      /* 0x0 PAD_BUTTON_* bits */
    s8 stickX;       /* 0x2 */
    s8 stickY;       /* 0x3 */
    s8 substickX;    /* 0x4 */
    s8 substickY;    /* 0x5 */
    u8 triggerLeft;  /* 0x6 */
    u8 triggerRight; /* 0x7 */
    u8 analogA;      /* 0x8 */
    u8 analogB;      /* 0x9 */
    s8 err;          /* 0xA PAD_ERR_* */
} PADStatus;

#define PAD_BUTTON_LEFT  0x0001
#define PAD_BUTTON_RIGHT 0x0002
#define PAD_BUTTON_DOWN  0x0004
#define PAD_BUTTON_UP    0x0008
#define PAD_TRIGGER_Z    0x0010
#define PAD_TRIGGER_R    0x0020
#define PAD_TRIGGER_L    0x0040
#define PAD_BUTTON_A     0x0100
#define PAD_BUTTON_B     0x0200
#define PAD_BUTTON_X     0x0400
#define PAD_BUTTON_Y     0x0800
#define PAD_BUTTON_START 0x1000

#define PAD_CHAN0_BIT 0x80000000

#define PAD_ERR_NONE          0
#define PAD_ERR_NO_CONTROLLER -1
#define PAD_ERR_NOT_READY     -2
#define PAD_ERR_TRANSFER      -3

#define PAD_MOTOR_STOP      0
#define PAD_MOTOR_RUMBLE    1
#define PAD_MOTOR_STOP_HARD 2

BOOL PADInit(void);
BOOL PADReset(u32 mask);
u32 PADRead(PADStatus *status);
void PADClamp(PADStatus *status);
void PADControlMotor(int chan, u32 command);

BOOL __PADDisableRecalibration(BOOL disable);

#endif
