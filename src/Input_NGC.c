/* GameCube pad and Logitech wheel polling: creates the input system (pads, Logitech wheels,
   GBA link) and turns controller state into the virtual pads read through input.h. */
#include "input.h"
#include "TimeHandler.h"
#include <dolphin/pad.h>

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

/* SIProbe() device types (SDK <dolphin/os/OSSerial.h>) */
#define SI_GC_STEERING   0x08000000
#define SI_GC_CONTROLLER 0x09000000
#define SI_GC_WAVEBIRD   0x8B100000

#define LG_NO_HANDLE 0xFFFFFFFF /* WheelHandles entry of a port with no wheel opened */

#define RUMBLE_TIME_SCALE 32.0f   /* rumble duration units -> ms */
#define PAD_STICK_SCALE 1.6891892f /* scales a pad stick (-74..74) to -125..125 */

#define CURSOR_START 200
#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480

/* One wheel's state as filled in by LGRead (10 bytes). */
typedef struct LGPosition {
    u16 button;       /* 0x00 PAD_BUTTON_* bits */
    u8 pad2;
    s8 wheel;         /* 0x03 steering, -128..127 */
    u8 accelerator;   /* 0x04 */
    u8 brake;         /* 0x05 */
    u8 pad6;
    u8 triggerLeft;   /* 0x07 */
    u8 triggerRight;  /* 0x08 */
    s8 err;           /* 0x09 PAD_ERR_* */
} LGPosition;

/* Start of the LGWheels object (0x1430 bytes, created by Input_Create). */
typedef struct LGWheels {
    LGPosition pos[INPUT_MAX_PADS];          /* 0x000 */
    s16 nonLinear[INPUT_MAX_PADS][256];      /* 0x028 steering response curve, indexed by wheel + 128 */
} LGWheels;

typedef struct RumbleStatus {
    s32 remainingMs;
    s32 active;
} RumbleStatus;

typedef struct Cursor {
    s32 x;
    s32 y;
    s32 unk8;
    u8 pressed;
} Cursor;

const char s_wheelDetectedMsg[] = "opening wheel on channel %d\n";

static u32 PadChanMask[INPUT_MAX_PADS] = {0x80000000, 0x40000000, 0x20000000, 0x10000000}; /* PAD_CHAN0_BIT... */
s32 WheelHandles[INPUT_MAX_PADS] = {-1, -1, -1, -1};

s32 g_StopInput;  /* nonzero stops controller polling */
LGWheels *wheels; /* the LGWheels object, created by Input_Create */
u8 g_padUpPos[INPUT_MAX_PADS];   /* queued release events per pad */
u8 g_padDownPos[INPUT_MAX_PADS]; /* queued press events per pad */

void OSReport(const char *fmt, ...);
void *memset(void *dst, int c, u32 n);
void *memcpy(void *dst, const void *src, u32 n);
u32 SIProbe(s32 chan);
s32 LGRead(LGPosition *status);
s32 LGOpen(s32 chan, s32 *handle);
void ReadAll__8LGWheelsFv(LGWheels *self);
u8 PedalsConnected__8LGWheelsFl(LGWheels *self, s32 chan);
u8 IsOpened__8LGWheelsFl(LGWheels *self, s32 chan);
s32 IsConnected__8LGWheelsFl(LGWheels *self, s32 chan);
void PlaySpringForce__8LGWheelsFlScUcs(LGWheels *self, s32 chan, s8 offsetPercentage, u8 saturationPercentage,
                                       s16 coefficientPercentage);
/* declared with plain ints here, so the arguments are passed on without narrowing */
void PlayDamperForce__8LGWheelsFlUcs(LGWheels *self, s32 chan, s32 force, s32 duration);
void PlayConstantForce__8LGWheelsFlsUs(LGWheels *self, s32 chan, s32 magnitude, s32 duration);
void PlayCarAirborne__8LGWheelsFl(LGWheels *self, s32 chan);
void StopCarAirborne__8LGWheelsFl(LGWheels *self, s32 chan);
void PlayFrontalCollisionForce__8LGWheelsFlUc(LGWheels *self, s32 chan, s32 strength);
void GBAConnectivityLoop__Fv(void);
void pollControllers__Fv(void);
void *__nw__FUl(u32 size);                                       /* operator new */
void *__ct__8LGWheelsFv(void *self);                             /* LGWheels::LGWheels() */
void GenerateNonLinValues__8LGWheelsFlUc(void *self, s32 axis, u8 nonLinearity);
void InitTables__Fv(void);
static void PadSamplingCallback__Fv(void);
void GBAConnectivityInit__Fv(void);
void SISetSamplingRate(u32 msec);
void PADSetSamplingCallback(void (*callback)(void));

/* Built in C++ mode, which lays .bss out in declaration order; all of it is addressed from one pooled base. */
#pragma push
#pragma cplusplus on
RumbleStatus rumbleStatus[INPUT_MAX_PADS];
static Cursor g_mouse;
static u16 g_padDown[INPUT_MAX_PADS][8]; /* buttons pressed since the last heartbeat */
static u16 g_padUp[INPUT_MAX_PADS][8];   /* buttons released since the last heartbeat */
u16 g_pKeyToDI[INPUT_NUM_KEYS];           /* PAD_BUTTON_* mask of each key, 0 = unmapped */
PADStatus ngcPad[INPUT_MAX_PADS];              /* latest status of each pad, from the sampling callback */
static PADStatus ngcPadLast[INPUT_MAX_PADS];
static LGPosition Wheels[INPUT_MAX_PADS];
#pragma pop

/* Sets up the pads, the Logitech wheel driver and GBA connectivity. */
s32 Input_Create(void) {
    void *lgWheels;

    InitTables__Fv();
    Input_Init();
    SISetSamplingRate(1);
    lgWheels = __nw__FUl(0x1430);
    if (lgWheels != NULL) {
        lgWheels = __ct__8LGWheelsFv(lgWheels);
    }
    wheels = lgWheels;
    GenerateNonLinValues__8LGWheelsFlUc(lgWheels, 0, 80);
    GenerateNonLinValues__8LGWheelsFlUc(wheels, 1, 100);
    GenerateNonLinValues__8LGWheelsFlUc(wheels, 2, 100);
    GenerateNonLinValues__8LGWheelsFlUc(wheels, 3, 100);
    PADSetSamplingCallback(PadSamplingCallback__Fv);
    GBAConnectivityInit__Fv();
    return 1;
}

/* Clears the event queues, the virtual pads, rumble and the cursor. */
void Input_Init(void) {
    u32 pad;

    /* only clears the first 8 bytes of each queue; the counts below are what matter */
    memset(g_padDown, 0, 8);
    memset(g_padUp, 0, 8);
    for (pad = 0; pad < INPUT_MAX_PADS; pad++) {
        memset(&g_VirtualPad[pad], 0, sizeof(VirtualPad));
        g_VirtualPad[pad].enabled = 1;
        g_VirtualPad[pad].rumbleEnabled = 1;
        g_padUpPos[pad] = 0;
        g_padDownPos[pad] = 0;
        rumbleStatus[pad].remainingMs = -1;
        rumbleStatus[pad].active = 0;
        ngcPadLast[pad].err = PAD_ERR_NONE;
    }
    g_mouse.x = CURSOR_START;
    g_mouse.y = CURSOR_START;
    g_StopInput = 0;
}

/* Stops rumble on all four ports. */
void Input_Destroy(void) {
    PADControlMotor(0, PAD_MOTOR_STOP);
    PADControlMotor(1, PAD_MOTOR_STOP);
    PADControlMotor(2, PAD_MOTOR_STOP);
    PADControlMotor(3, PAD_MOTOR_STOP);
}

/* Per frame: polls the GBA link and the controllers, folds the queued button events of each
   pad into its held/pressed/released key masks, and counts down rumble. */
void Input_Heartbeat(void) {
    s32 pad;
    s32 evt;
    s32 key;

    if ((u32)g_StopInput == 0) {
        GBAConnectivityLoop__Fv();
        pollControllers__Fv();
    }
    for (pad = 0; pad < INPUT_MAX_PADS; pad++) {
        g_VirtualPad[pad].pressed = 0;
        for (evt = 0; evt < g_padDownPos[pad]; evt++) {
            for (key = 0; key < INPUT_NUM_KEYS; key++) {
                if (g_pKeyToDI[key] == g_padDown[pad][evt]) {
                    g_VirtualPad[pad].held |= 1 << key;
                    g_VirtualPad[pad].pressed |= 1 << key;
                }
            }
        }
        for (evt = 0; evt < g_padUpPos[pad]; evt++) {
            for (key = 0; key < INPUT_NUM_KEYS; key++) {
                if (g_pKeyToDI[key] == g_padUp[pad][evt]) {
                    g_VirtualPad[pad].held &= ~(1 << key);
                    g_VirtualPad[pad].released |= 1 << key;
                }
            }
        }
        g_padUpPos[pad] = 0;
        g_padDownPos[pad] = 0;
        if ((u32)rumbleStatus[pad].active != 0) {
            if (rumbleStatus[pad].remainingMs < 0) {
                rumbleStatus[pad].active = 0;
                PADControlMotor(pad, PAD_MOTOR_STOP);
            } else {
                rumbleStatus[pad].remainingMs -= g_iDeltaTimeMS[0];
            }
        }
    }
}

/* Starts rumble on a pad that allows it; Input_Heartbeat stops it when the time runs out. */
void Input_SetForceFeedback(s32 pad, f32 duration, f32 scale) {
    f32 durationScale;

    if (g_VirtualPad[pad].rumbleEnabled != 0) {
        durationScale = RUMBLE_TIME_SCALE * scale;
        rumbleStatus[pad].remainingMs = (s32)(durationScale * duration);
        rumbleStatus[pad].active = 1;
        PADControlMotor(pad, PAD_MOTOR_RUMBLE);
    }
}

/* Not implemented on GameCube. */
void Input_SetAlternativeForceFeedback(void) {
}

/* Not implemented on GameCube. */
void Input_ForceFeedbackPause(u8 pause) {
}

/* Bitmask of connected controllers: all four ports always count as plugged in. */
s32 Input_GetContollersPluggedIn(void) {
    return 0xF;
}

/* Maps each key index to the GameCube button that drives it. */
void InitTables__Fv(void) {
    memset(g_pKeyToDI, 0, sizeof(g_pKeyToDI));
    g_pKeyToDI[KEY_START] = PAD_BUTTON_START;
    g_pKeyToDI[1] = 0;
    g_pKeyToDI[KEY_LEFT] = PAD_BUTTON_LEFT;
    g_pKeyToDI[KEY_RIGHT] = PAD_BUTTON_RIGHT;
    g_pKeyToDI[KEY_UP] = PAD_BUTTON_UP;
    g_pKeyToDI[KEY_DOWN] = PAD_BUTTON_DOWN;
    g_pKeyToDI[KEY_B] = PAD_BUTTON_B;
    g_pKeyToDI[KEY_X] = PAD_BUTTON_X;
    g_pKeyToDI[KEY_Y] = PAD_BUTTON_Y;
    g_pKeyToDI[KEY_A] = PAD_BUTTON_A;
    g_pKeyToDI[10] = 0;
    g_pKeyToDI[KEY_L] = PAD_TRIGGER_L;
    g_pKeyToDI[KEY_Z] = PAD_TRIGGER_Z;
    g_pKeyToDI[KEY_R] = PAD_TRIGGER_R;
    g_pKeyToDI[14] = 0;
    g_pKeyToDI[15] = 0;
    g_pKeyToDI[KEY_STICK_X] = 0;
    g_pKeyToDI[KEY_STICK_Y] = 0;
    g_pKeyToDI[KEY_SUBSTICK_X] = 0;
    g_pKeyToDI[KEY_SUBSTICK_Y] = 0;
}

/* Force-feedback effects on a Logitech wheel; each does nothing unless that wheel is open. */
void Wheel_PlaySpringForce(s32 chan, s8 offsetPercentage, u8 saturationPercentage, s16 coefficientPercentage) {
    if (IsOpened__8LGWheelsFl(wheels, chan) != 0) {
        PlaySpringForce__8LGWheelsFlScUcs(wheels, chan, offsetPercentage, saturationPercentage, coefficientPercentage);
    }
}

void Wheel_PlayDamperForce(s32 chan, s32 force, s32 duration) {
    if (IsOpened__8LGWheelsFl(wheels, chan) != 0) {
        PlayDamperForce__8LGWheelsFlUcs(wheels, chan, force, duration);
    }
}

void Wheel_PlayConstantForce(s32 chan, s32 magnitude, s32 duration) {
    if (IsOpened__8LGWheelsFl(wheels, chan) != 0) {
        PlayConstantForce__8LGWheelsFlsUs(wheels, chan, magnitude, duration);
    }
}

void Wheel_PlayCarAirborne(s32 chan) {
    if (IsOpened__8LGWheelsFl(wheels, chan) != 0) {
        PlayCarAirborne__8LGWheelsFl(wheels, chan);
    }
}

void Wheel_StopCarAirborne(s32 chan) {
    if (IsOpened__8LGWheelsFl(wheels, chan) != 0) {
        StopCarAirborne__8LGWheelsFl(wheels, chan);
    }
}

void Wheel_PlayFrontalCollisionForce(s32 chan, s32 strength) {
    if (IsOpened__8LGWheelsFl(wheels, chan) != 0) {
        PlayFrontalCollisionForce__8LGWheelsFlUc(wheels, chan, strength);
    }
}

s8 Wheel_IsConnected(s32 chan) {
    return IsConnected__8LGWheelsFl(wheels, chan);
}

/* Not implemented on GameCube. */
void Wheel_PlayAllAirborne(void) {
}

/* PAD sampling callback: copies the status of every pad that answered into ngcPad. */
static void PadSamplingCallback__Fv(void) {
    PADStatus status[INPUT_MAX_PADS];
    s32 chan;

    PADRead(status);
    PADClamp(status);
    for (chan = 0; chan < INPUT_MAX_PADS; chan++) {
        if (status[chan].err != PAD_ERR_TRANSFER) {
            memcpy(&ngcPad[chan], &status[chan], sizeof(PADStatus));
        }
    }
}

/* Reads every port once per frame (wheels and pads), queues the button press/release edges,
   fills the analog values of the virtual pads and moves the cursor with the first pad's C stick. */
void pollControllers__Fv(void) {
    PADStatus status[INPUT_MAX_PADS];
    u16 down;
    u16 up;
    u8 chan;
    u32 resetMask = 0;

    LGRead(Wheels);
    ReadAll__8LGWheelsFv(wheels);
    for (chan = 0; chan < INPUT_MAX_PADS; chan++) {
        u32 type;

        down = 0;
        up = 0;
        type = SIProbe(chan);
        switch (type) {
        case SI_GC_STEERING:
            if ((u32)WheelHandles[chan] == LG_NO_HANDLE) {
                OSReport(s_wheelDetectedMsg, chan);
                LGOpen(chan, &WheelHandles[chan]);
                Wheels[chan].err = PAD_ERR_NONE;
            } else if ((u32)WheelHandles[chan] != LG_NO_HANDLE) {
                switch (Wheels[chan].err) {
                case PAD_ERR_NO_CONTROLLER:
                    break;
                case PAD_ERR_NONE: {
                    u32 change;
                    u16 now, prev;
                    PADStatus *old;
                    LGPosition *pos;

                    /* the pedals also count as the A (gas) and X (brake) buttons */
                    if (wheels->pos[chan].accelerator) {
                        wheels->pos[chan].button |= PAD_BUTTON_A;
                    }
                    if (wheels->pos[chan].brake) {
                        wheels->pos[chan].button |= PAD_BUTTON_X;
                    }
                    pos = &wheels->pos[chan];
                    old = &ngcPadLast[chan];
                    now = pos->button;
                    prev = old->button;
                    old->button = now;
                    change = prev ^ now;
                    down = now & change;
                    up = prev & change;
                    old->triggerLeft = pos->triggerLeft;
                    old->triggerRight = pos->triggerRight;
                    old->err = pos->err;
                    if (PedalsConnected__8LGWheelsFl(wheels, chan)) {
                        pos = &wheels->pos[chan];
                        if (pos->accelerator) {
                            g_VirtualPad[chan].analog[KEY_A] = pos->accelerator;
                        }
                        if (pos->brake) {
                            g_VirtualPad[chan].analog[KEY_X] = pos->brake;
                        }
                    }
                    g_VirtualPad[chan].analog[KEY_STICK_X] = wheels->nonLinear[chan][wheels->pos[chan].wheel + 128];
                    break;
                }
                }
            }
            break;
        case SI_GC_CONTROLLER:
        case SI_GC_WAVEBIRD: {
            PADStatus *p = &ngcPad[chan];

            if (p->err == PAD_ERR_NO_CONTROLLER) {
                resetMask |= PadChanMask[chan];
                ngcPadLast[chan].err = PAD_ERR_NO_CONTROLLER;
            } else {
                u32 change;
                u16 now, prev;

                prev = ngcPadLast[chan].button;
                now = p->button;
                change = prev ^ now;
                down = now & change;
                up = prev & change;
                memcpy(&ngcPadLast[chan], p, sizeof(PADStatus));
                g_VirtualPad[chan].analog[KEY_STICK_X] = PAD_STICK_SCALE * p->stickX;
                g_VirtualPad[chan].analog[KEY_STICK_Y] = PAD_STICK_SCALE * p->stickY;
                g_VirtualPad[chan].analog[KEY_SUBSTICK_X] = PAD_STICK_SCALE * p->substickX;
                g_VirtualPad[chan].analog[KEY_SUBSTICK_Y] = PAD_STICK_SCALE * p->substickY;
            }
            break;
        }
        default: {
            VirtualPad *vp;

            resetMask |= PadChanMask[chan];
            vp = &g_VirtualPad[chan];
            vp->released = 0;
            vp->pressed = 0;
            vp->held = 0;
            vp->analog[KEY_SUBSTICK_Y] = 0;
            vp->analog[KEY_SUBSTICK_X] = 0;
            vp->analog[KEY_STICK_Y] = 0;
            vp->analog[KEY_STICK_X] = 0;
        }
        }
        if (down) {
            s32 bit;
            for (bit = 0; bit < 16; bit++) {
                if (down & (1 << bit)) {
                    g_padDown[chan][g_padDownPos[chan]] = 1 << bit;
                    g_padDownPos[chan]++;
                }
            }
        }
        if (up) {
            s32 bit;
            for (bit = 0; bit < 16; bit++) {
                if (up & (1 << bit)) {
                    g_padUp[chan][g_padUpPos[chan]] = 1 << bit;
                    g_padUpPos[chan]++;
                }
            }
        }
        {
            /* every button reads as fully pressed; this also overwrites the pedal values set above */
            s32 key;
            for (key = 0; key < 16; key++) {
                g_VirtualPad[chan].analog[key] = 255;
            }
        }
        if (down && chan == 0) {
            g_mouse.pressed = 1;
        }
        if (up && chan == 0) {
            g_mouse.pressed = 0;
        }
    }
    if (resetMask) {
        s32 i;
        PADStatus *src;
        PADStatus *dst;

        /* re-sample after resetting the pads that went away */
        PADReset(resetMask);
        PADRead(status);
        PADClamp(status);
        src = status;
        dst = ngcPad;
        for (i = 0; i < INPUT_MAX_PADS; i++) {
            if (src->err != PAD_ERR_TRANSFER) {
                memcpy(dst, src, sizeof(PADStatus));
            }
            src++;
            dst++;
        }
    }
    g_mouse.y = (s32)((f32)g_mouse.y - (s8)g_VirtualPad[0].analog[KEY_SUBSTICK_Y] / 10.0f);
    g_mouse.x = (s32)((f32)g_mouse.x + (s8)g_VirtualPad[0].analog[KEY_SUBSTICK_X] / 10.0f);
    if (g_mouse.y > SCREEN_HEIGHT) {
        g_mouse.y = SCREEN_HEIGHT;
    }
    if (g_mouse.y < 0) {
        g_mouse.y = 0;
    }
    if (g_mouse.x > SCREEN_WIDTH) {
        g_mouse.x = SCREEN_WIDTH;
    }
    if (g_mouse.x < 0) {
        g_mouse.x = 0;
    }
}
