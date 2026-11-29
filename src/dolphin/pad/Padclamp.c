/* Dolphin SDK PAD library: clamping controller stick and trigger values. */

#include "common.h"

typedef struct PADStatus {
    u16 button;
    s8 stickX;
    s8 stickY;
    s8 substickX;
    s8 substickY;
    u8 triggerL;
    u8 triggerR;
    u8 analogA;
    u8 analogB;
    s8 err;
} PADStatus;

/* Dead zones and limits of the standard controller (this SDK revision has no radius fields). */
typedef struct PADClampRegion {
    u8 minTrigger;      /* the play of the trigger */
    u8 maxTrigger;
    s8 minStick;        /* the play of the control stick */
    s8 maxStick;
    s8 xyStick;         /* max on x = y */
    s8 minSubstick;     /* the play of the C stick */
    s8 maxSubstick;
    s8 xySubstick;
} PADClampRegion;

static PADClampRegion ClampRegion = {
    30, 180,    /* trigger */
    15, 72, 40, /* stick */
    15, 59, 31  /* C stick */
};

/* Clamps a GameCube analog stick's X/Y coordinates to an octagonal region
   defined by deadzone `deadzone`, axis maximum `axisMax`, and diagonal maximum `diagMax`. */
static void ClampStick(u8 *stickX, u8 *stickY, u8 axisMax, u8 diagMax, u8 deadzone)
{
    s8 *px = (s8 *)stickX;
    s8 *py = (s8 *)stickY;
    s8 max = axisMax;
    s8 xy = diagMax;
    s8 min = deadzone;
    int x = *px;
    int y = *py;
    int signX;
    int signY;
    int d;

    if (0 <= x) {
        signX = 1;
    } else {
        signX = -1;
        x = -x;
    }
    if (0 <= y) {
        signY = 1;
    } else {
        signY = -1;
        y = -y;
    }
    if (x <= min) {
        x = 0;
    } else {
        x -= min;
    }
    if (y <= min) {
        y = 0;
    } else {
        y -= min;
    }
    if (x == 0 && y == 0) {
        *px = *py = 0;
        return;
    }
    if (xy * y <= xy * x) {
        d = xy * x + (max - xy) * y;
        if (xy * max < d) {
            x = (s8)(x * (xy * max) / d);
            y = (s8)(y * (xy * max) / d);
        }
    } else {
        d = xy * y + (max - xy) * x;
        if (xy * max < d) {
            x = (s8)(x * (xy * max) / d);
            y = (s8)(y * (xy * max) / d);
        }
    }
    *px = (s8)(signX * x);
    *py = (s8)(signY * y);
}

/* Clamp the sticks and analog triggers in each controller status record. */
void PADClamp(PADStatus *statuses) {
    s32 padIndex;
    PADStatus *status;

    padIndex = 0;
    status = statuses;
    do {
        if (status->err == 0) {
            ClampStick((u8 *)&status->stickX, (u8 *)&status->stickY, ClampRegion.maxStick, ClampRegion.xyStick, ClampRegion.minStick);
            ClampStick((u8 *)&status->substickX, (u8 *)&status->substickY, ClampRegion.maxSubstick, ClampRegion.xySubstick, ClampRegion.minSubstick);
            if (status->triggerL <= ClampRegion.minTrigger) {
                status->triggerL = 0;
            } else {
                if (ClampRegion.maxTrigger < status->triggerL) {
                    status->triggerL = ClampRegion.maxTrigger;
                }
                status->triggerL = status->triggerL - ClampRegion.minTrigger;
            }
            if (status->triggerR <= ClampRegion.minTrigger) {
                status->triggerR = 0;
            } else {
                if (ClampRegion.maxTrigger < status->triggerR) {
                    status->triggerR = ClampRegion.maxTrigger;
                }
                status->triggerR = status->triggerR - ClampRegion.minTrigger;
            }
        }
        padIndex++;
        status++;
    } while (padIndex < 4);
}
