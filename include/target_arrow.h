#ifndef TARGET_ARROW_H
#define TARGET_ARROW_H

#include "common.h"

/* The HUD target arrow (g_TargetArrow): points at targetPos, or at overridePos while a
   player's car follows a nav route towards it. */
typedef struct TargetArrowState {
    void *targetPos;        /* 0x00 */
    void *overridePos;      /* 0x04: next point on the route, NULL = none */
    void *prevPos;          /* 0x08: the override it had before */
    struct PhysicalObject *targetEntity; /* 0x0C a thing to follow (its driver's car while it has one) */
    s32 navIndex;           /* 0x10 */
    s32 navTimerMS;         /* 0x14 */
    u32 overrideTime;       /* 0x18: frames of the blend from prevPos, restarted when overridePos changes */
} TargetArrowState;

extern u8 g_TargetArrow[];
#define TARGET_ARROW ((TargetArrowState *)g_TargetArrow)

#endif
