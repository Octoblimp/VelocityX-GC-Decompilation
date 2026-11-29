/* Game-side input queries on the virtual pads. */
#include "input.h"

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

f32 _fabs(f32 x);

VirtualPad g_VirtualPad[INPUT_MAX_PADS];

/* Claims a pad for a player: the requested one (1-based) if in range, otherwise the
   first unclaimed one. Returns the pad index, or -2 if all are taken. */
int Input_GetPlayerDevice(s32 device) {
    u32 pad;
    s16 i;

    pad = device - 1;
    if (pad > INPUT_MAX_PADS) {
        for (i = 0; i < INPUT_MAX_PADS; i++) {
            if (g_VirtualPad[i].claimed == 0) {
                g_VirtualPad[i].claimed = 1;
                g_VirtualPad[i].enabled = 1;
                return i;
            }
        }
        return -2;
    }
    g_VirtualPad[pad].claimed = 1;
    g_VirtualPad[pad].enabled = 1;
    return pad;
}

/* Reads a pad's stick axes into the non-NULL outputs. For pad -1, each output is
   lowered to the smallest deflection across all pads. */
s32 Input_GetAnalog(s32 pad, s16 *stickX, s16 *stickY, s16 *substickX, s16 *substickY) {
    u32 i;

    if (pad == -1) {
        for (i = 0; i < INPUT_MAX_PADS; i++) {
            if (stickX != NULL) {
                if (_fabs(*stickX) > _fabs((s8)g_VirtualPad[i].analog[KEY_STICK_X])) {
                    *stickX = (s8)g_VirtualPad[i].analog[KEY_STICK_X];
                }
            }
            if (stickY != NULL) {
                if (_fabs(*stickY) > _fabs((s8)g_VirtualPad[i].analog[KEY_STICK_Y])) {
                    *stickY = (s8)g_VirtualPad[i].analog[KEY_STICK_Y];
                }
            }
            if (substickX != NULL) {
                if (_fabs(*substickX) > _fabs((s8)g_VirtualPad[i].analog[KEY_SUBSTICK_X])) {
                    *substickX = (s8)g_VirtualPad[i].analog[KEY_SUBSTICK_X];
                }
            }
            if (substickY != NULL) {
                if (_fabs(*substickY) > _fabs((s8)g_VirtualPad[i].analog[KEY_SUBSTICK_Y])) {
                    *substickY = (s8)g_VirtualPad[i].analog[KEY_SUBSTICK_Y];
                }
            }
        }
    } else {
        if (stickX != NULL) {
            *stickX = (s8)g_VirtualPad[pad].analog[KEY_STICK_X];
        }
        if (stickY != NULL) {
            *stickY = (s8)g_VirtualPad[pad].analog[KEY_STICK_Y];
        }
        if (substickX != NULL) {
            *substickX = (s8)g_VirtualPad[pad].analog[KEY_SUBSTICK_X];
        }
        if (substickY != NULL) {
            *substickY = (s8)g_VirtualPad[pad].analog[KEY_SUBSTICK_Y];
        }
    }
    return 1;
}

/* Whether the key went down this frame on a pad, or on any pad for pad -1. */
s8 Input_KeyPress(s32 pad, u8 key) {
    s32 i;

    if (key > 20) {
        return 0;
    }
    if (pad == -1) {
        for (i = 0; i < INPUT_MAX_PADS; i++) {
            if ((g_VirtualPad[i].pressed >> key) & 1) {
                return 1;
            }
        }
    } else {
        return (g_VirtualPad[pad].pressed >> key) & 1;
    }
    return 0;
}

/* The analog value of a held key, or 0 if it is up. For pad -1 any pad counts, but
   the value is then read from g_VirtualPad[-1] (a bug in the original). */
u8 Input_KeyDown(s32 pad, u8 key) {
    s32 i;

    if (key == 0xFF) {
        return 0;
    }
    if (pad == -1) {
        for (i = 0; i < INPUT_MAX_PADS; i++) {
            if ((g_VirtualPad[i].held >> key) & 1) {
                return g_VirtualPad[pad].analog[key];
            }
        }
    } else if ((g_VirtualPad[pad].held >> key) & 1) {
        return g_VirtualPad[pad].analog[key];
    }
    return 0;
}

void Input_SetForceFeedbackActive(s32 pad, u8 enabled) {
    g_VirtualPad[pad].rumbleEnabled = enabled;
}
