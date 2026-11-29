#ifndef INPUT_H
#define INPUT_H

#include "common.h"

#define INPUT_MAX_PADS 4

/* Key indices: bits of VirtualPad.held/pressed/released and indices of VirtualPad.analog */
#define KEY_START      0
#define KEY_LEFT       2
#define KEY_RIGHT      3
#define KEY_UP         4
#define KEY_DOWN       5
#define KEY_B          6
#define KEY_X          7  /* also the wheel's brake pedal */
#define KEY_Y          8
#define KEY_A          9  /* also the wheel's gas pedal */
#define KEY_L          11
#define KEY_Z          12
#define KEY_R          13
#define KEY_STICK_X    16
#define KEY_STICK_Y    17
#define KEY_SUBSTICK_X 18
#define KEY_SUBSTICK_Y 19
#define INPUT_NUM_KEYS 20

typedef struct VirtualPad {
    u8 pad0;
    s8 claimed;       /* 0x01 taken by a player */
    s8 enabled;       /* 0x02 */
    s8 rumbleEnabled; /* 0x03 */
    u32 held;         /* 0x04 keys down */
    u32 pressed;      /* 0x08 keys that went down this frame */
    u32 released;     /* 0x0C keys that went up */
    u8 analog[0x20];  /* 0x10 per key: pressure, or signed stick deflection */
} VirtualPad;

extern VirtualPad g_VirtualPad[INPUT_MAX_PADS];

/* Input_NGC.c data */
extern u8 g_padUpPos[INPUT_MAX_PADS];     /* queued release events per pad */
extern u8 g_padDownPos[INPUT_MAX_PADS];   /* queued press events per pad */
extern s32 WheelHandles[INPUT_MAX_PADS];  /* LGOpen handle per port, -1 = not opened */
extern const char s_wheelDetectedMsg[];

int Input_GetPlayerDevice(s32 device);
s32 Input_GetAnalog(s32 pad, s16 *stickX, s16 *stickY, s16 *substickX, s16 *substickY);
s8 Input_KeyPress(s32 pad, u8 key);
u8 Input_KeyDown(s32 pad, u8 key);
void Input_SetForceFeedbackActive(s32 pad, u8 enabled);
s32 Input_Create(void);

/* Input_NGC.c */
void Input_Init(void);
void Input_Heartbeat(void);
void Input_Destroy(void);
void Input_SetForceFeedback(s32 pad, f32 duration, f32 scale);
void Input_SetAlternativeForceFeedback(void);
void Input_ForceFeedbackPause(u8 pause);
s32 Input_GetContollersPluggedIn(void);
void Wheel_PlaySpringForce(s32 chan, s8 offsetPercentage, u8 saturationPercentage, s16 coefficientPercentage);
void Wheel_PlayDamperForce(s32 chan, s32 force, s32 duration);
void Wheel_PlayConstantForce(s32 chan, s32 magnitude, s32 duration);
void Wheel_PlayCarAirborne(s32 chan);
void Wheel_StopCarAirborne(s32 chan);
void Wheel_PlayFrontalCollisionForce(s32 chan, s32 strength);
s8 Wheel_IsConnected(s32 chan);
void Wheel_PlayAllAirborne(void);

#endif
