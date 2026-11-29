/* Logitech wheel classes (LG SDK style, built as C with mangled method names): shared types and methods. */
#ifndef LG_LGWHEELS_H
#define LG_LGWHEELS_H

#include "common.h"
#include "lg/LGTypes.h"

#define LG_NUM_CHANNELS   4
#define LG_NUM_EFFECTS    8          /* effect slots per channel */
#define LG_INVALID_HANDLE 0xFFFFFFFF /* device or effect handle not in use */

#define LG_PROP_FORCE_GAIN 3 /* LGGetDeviceProperty / LGSetDeviceProperty: overall force gain */

#define LG_TYPE_CONSTANT     0
#define LG_TYPE_SINE         3
#define LG_TYPE_SPRING       7
#define LG_TYPE_DAMPER       8
#define LG_DURATION_INFINITE 0xFFFFFFFF

#define LG_NONLIN_INPUT_RANGE 256 /* entries in a steering response curve */


/* Wheels: device handles and polled state of the four ports (0x880 bytes). */
typedef struct Wheels {
    LGPosition pos[LG_NUM_CHANNELS];                       /* 0x000 */
    s16 nonLinear[LG_NUM_CHANNELS][LG_NONLIN_INPUT_RANGE]; /* 0x028 */
    u32 device[LG_NUM_CHANNELS];                           /* 0x828 LGOpen handle, LG_INVALID_HANDLE = not opened */
    s32 siType[LG_NUM_CHANNELS];                           /* 0x838 last SIProbe result */
    u8 pad848[0x858 - 0x848];
    LGPosition prevPos[LG_NUM_CHANNELS];                   /* 0x858 pos before the last LGRead */
} Wheels;

/* Force: an effect table per channel; Condition, Constant, Periodic and Ramp share this layout (0xA0 bytes). */
typedef struct Force {
    u8 playing[LG_NUM_CHANNELS][LG_NUM_EFFECTS];   /* 0x00 effect started */
    u32 effectId[LG_NUM_CHANNELS][LG_NUM_EFFECTS]; /* 0x20 LG_INVALID_HANDLE = none downloaded */
} Force;

typedef struct SpringParams {
    s8 offset;
    u8 saturation;
    s16 coefficient;
} SpringParams;

typedef struct ConstantParams {
    s16 magnitude;
    u16 direction;
} ConstantParams;

typedef struct DamperParams {
    u8 saturation;
    s16 coefficient;
} DamperParams;

/* LGWheels (0x1430 bytes): the game's wheel object, created by Input_Create. */
typedef struct LGWheels {
    LGPosition pos[LG_NUM_CHANNELS];                       /* 0x0000 copy of wheels.pos made each ReadAll */
    s16 nonLinear[LG_NUM_CHANNELS][LG_NONLIN_INPUT_RANGE]; /* 0x0028 steering response curve */
    u8 airborne[LG_NUM_CHANNELS];                          /* 0x0828 car-airborne effect active */
    Wheels wheels;                                         /* 0x082C */
    Force force;                                           /* 0x10AC */
    Force condition;                                       /* 0x114C */
    Force constant;                                        /* 0x11EC */
    Force periodic;                                        /* 0x128C */
    Force ramp;                                            /* 0x132C */
    u8 savedGain;                                          /* 0x13CC force gain saved while airborne */
    u8 unk13CD;                                            /* 0x13CD */
    SpringParams spring[LG_NUM_CHANNELS];                  /* 0x13CE last spring force played per channel */
    ConstantParams constantParams[LG_NUM_CHANNELS];        /* 0x13DE last constant force played */
    DamperParams damper[LG_NUM_CHANNELS];                  /* 0x13EE last damper force played */
    u8 pad13FE[0x140E - 0x13FE];
    s16 collisionMagnitude[LG_NUM_CHANNELS];               /* 0x140E last frontal collision played */
    u8 pad1416[0x1430 - 0x1416];
} LGWheels;

void *memset(void *dst, int c, u32 n);
void *memcpy(void *dst, const void *src, u32 n);
void OSReport(const char *fmt, ...);

/* Logitech wheel library (C API) */
void LGInit(void);
s32 LGOpen(s32 chan, u32 *device);
s32 LGRead(LGPosition *pos);
s32 LGDownloadForceEffect(u32 device, u32 *effectId, void *effect);
s32 LGUpdateForceEffect(u32 effectId, void *effect);
s32 LGStartForceEffect(u32 effectId);
s32 LGDestroyForceEffect(u32 effectId);
s32 LGGetDeviceProperty(u32 device, s32 property, s32 *value);
s32 LGSetDeviceProperty(u32 device, s32 property, s32 value);

/* Force */
Force *__ct__5ForceFv(Force *self);
void InitVars__5ForceFv(Force *self);
s32 Start__5ForceFll(Force *self, s32 chan, s32 index);
s32 Destroy__5ForceFll(Force *self, s32 chan, s32 index);
void SetOverallForceGain__5ForceFRUll(Force *self, u32 *device, s32 gain);
s32 GetOverallForceGain__5ForceFRUl(Force *self, u32 *device);

/* Constant */
Force *__ct__8ConstantFv(Force *self);
s32 DownloadForce__8ConstantFllRUlUlUlsUsUlUlUcUc(Force *self, s32 chan, s32 index, u32 *device, u32 duration,
                                                  u32 startDelay, s16 magnitude, u16 direction, u32 attackTime,
                                                  u32 fadeTime, u8 attackLevel, u8 fadeLevel);
s32 UpdateForce__8ConstantFllUlUlsUsUlUlUcUc(Force *self, s32 chan, s32 index, u32 duration, u32 startDelay,
                                              s16 magnitude, u16 direction, u32 attackTime, u32 fadeTime,
                                              u8 attackLevel, u8 fadeLevel);

/* Periodic */
Force *__ct__8PeriodicFv(Force *self);
s32 DownloadForce__8PeriodicFllRUlUcUlUlUcUsUsUssUlUlUcUc(Force *self, s32 chan, s32 index, u32 *device, u8 type,
                                                          u32 duration, u32 startDelay, u8 magnitude, u16 direction,
                                                          u16 period, u16 phase, s16 offset, u32 attackTime,
                                                          u32 fadeTime, u8 attackLevel, u8 fadeLevel);
s32 UpdateForce__8PeriodicFllUcUlUlUcUsUsUssUlUlUcUc(Force *self, s32 chan, s32 index, u8 type, u32 duration,
                                                     u32 startDelay, u8 magnitude, u16 direction, u16 period,
                                                     u16 phase, s16 offset, u32 attackTime, u32 fadeTime,
                                                     u8 attackLevel, u8 fadeLevel);

/* Ramp */
Force *__ct__4RampFv(Force *self);

/* Condition */
Force *__ct__9ConditionFv(Force *self);
s32 DownloadForce__9ConditionFllRUlUcUlUlScUcUcUcss(Force *self, s32 chan, s32 index, u32 *device, u8 type,
                                                     u32 duration, u32 startDelay, s8 offset, u8 deadband,
                                                     u8 saturationPos, u8 saturationNeg, s16 coefficientPos,
                                                     s16 coefficientNeg);
s32 UpdateForce__9ConditionFllUcUlUlScUcUcUcss(Force *self, s32 chan, s32 index, u8 type, u32 duration, u32 startDelay, s8 offset,
                          u8 deadband, u8 saturationPos, u8 saturationNeg, s16 coefficientPos, s16 coefficientNeg);

/* Wheels. IsOpened/IsConnected/PedalsConnected are declared without parameters: the LGWheels
   methods pass only the Wheels pointer and leave chan in r4. */
Wheels *__ct__6WheelsFv(Wheels *self);
s16 ReadAll__6WheelsFv(Wheels *self);
u8 IsOpened__6WheelsFl();
u8 IsConnected__6WheelsFl();
u8 PedalsConnected__6WheelsFl();
void GenerateNonLinValues__6WheelsFlUc(Wheels *self, s32 chan, u8 nonLinPercent);
f32 CalculateNonLinValue__6WheelsFlUcss(Wheels *self, s32 input, u8 nonLinPercent, s16 minValue, s16 maxValue);

/* LGWheels */
LGWheels *__ct__8LGWheelsFv(LGWheels *self);
void InitLGLibrary__8LGWheelsFv(LGWheels *self);
void ReadAll__8LGWheelsFv(LGWheels *self);
void PlaySpringForce__8LGWheelsFlScUcs(LGWheels *self, s32 chan, s8 offset, u8 saturation, s16 coefficient);
u8 SameSpringForceParams__8LGWheelsFlScUcs(LGWheels *self, s32 chan, s8 offset, u8 saturation, s16 coefficient);
void PlayConstantForce__8LGWheelsFlsUs(LGWheels *self, s32 chan, s16 magnitude, u16 direction);
u8 SameConstantForceParams__8LGWheelsFlsUs(LGWheels *self, s32 chan, s16 magnitude, u16 direction);
void PlayDamperForce__8LGWheelsFlUcs(LGWheels *self, s32 chan, u8 saturation, s16 coefficient);
u8 SameDamperForceParams__8LGWheelsFlUcs(LGWheels *self, s32 chan, u8 saturation, s16 coefficient);
void PlayFrontalCollisionForce__8LGWheelsFlUc(LGWheels *self, s32 chan, u8 magnitude);
u8 SameFrontalCollisionForceParams__8LGWheelsFls(LGWheels *self, s32 chan, s16 magnitude);
void PlayCarAirborne__8LGWheelsFl(LGWheels *self, s32 chan);
void StopCarAirborne__8LGWheelsFl(LGWheels *self, s32 chan);
u8 IsOpened__8LGWheelsFl(LGWheels *self, s32 chan);
u8 IsConnected__8LGWheelsFl(LGWheels *self, s32 chan);
u8 PedalsConnected__8LGWheelsFl(LGWheels *self, s32 chan);
void SetOverallForceGain__8LGWheelsFll(LGWheels *self, s32 chan, s32 gain);
s32 GetOverallForceGain__8LGWheelsFl(LGWheels *self, s32 chan);
void GenerateNonLinValues__8LGWheelsFlUc(LGWheels *self, s32 chan, u8 nonLinPercent);

#endif
