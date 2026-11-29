#ifndef ACTION_H
#define ACTION_H

#include "common.h"

/* One queued action: a handler index, its argument and a countdown in ms. */
typedef struct ActionEntry {
    s32 type;        /* index into g_actionHandlers */
    void *param;     /* argument for the handler */
    char pad_08[0x4];
    s32 delay;       /* ms the timer is armed with when queued */
    u32 repeatCount; /* repeats left; 0xFFFFFFFF = infinite */
    s32 timer;       /* ms until the action fires; decremented by g_iDeltaTimeMS */
} ActionEntry;

/* The list of vehicles a vehicle action (ActionVehicleChangeMode, ...) works on. */
typedef struct VehicleActionArgs {
    u32 mode;               /* 0x00 */
    u32 count;              /* 0x04 */
    struct VehiclePlacement *vehicles[1]; /* 0x08, count entries */
} VehicleActionArgs;

/* ActionVehicleChangeControl's argument. */
typedef struct VehicleControlArgs {
    u32 control;            /* 0x00: VEHICLE_CONTROL_* */
    u8 pad_04[4];
    u32 count;              /* 0x08 */
    struct VehiclePlacement *vehicles[1]; /* 0x0C, count entries */
} VehicleControlArgs;

/* VehicleControlArgs.control */
#define VEHICLE_CONTROL_DISABLE 0x22 /* take control away (cutscenes); anything else gives it back */


#endif
