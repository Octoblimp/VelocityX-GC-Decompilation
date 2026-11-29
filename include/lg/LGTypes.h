/* Logitech wheel library: types shared by the library (allsrc.c) and the wheel classes. */
#ifndef LG_LGTYPES_H
#define LG_LGTYPES_H

#include "dolphin/types.h"

#define LG_PEDALS_CONNECTED 0x08 /* in LGPosition.status */

/* One wheel's state as filled in by LGRead (10 bytes). */
typedef struct LGPosition {
    u16 button;       /* 0x00 */
    u8 status;        /* 0x02 LG_PEDALS_CONNECTED */
    s8 wheel;         /* 0x03 */
    u8 accelerator;   /* 0x04 */
    u8 brake;         /* 0x05 */
    u8 pad6;
    u8 triggerLeft;   /* 0x07 */
    u8 triggerRight;  /* 0x08 */
    s8 err;           /* 0x09 0 = opened, -1 = disconnected */
} LGPosition;

#endif
