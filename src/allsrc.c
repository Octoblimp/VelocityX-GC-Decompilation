/* The Logitech wheel library, built as one unit (allsrc.c).

   Part 1: device slots, axis calibration, pedals and triggers, the SI sampling
   callback and the LG* API. The force effects themselves are simulated by the
   virtual device in part 2. */
#include "common.h"
#include "lg/LGTypes.h"

/* No auto-inlining: calls to functions defined earlier in the file stay calls. */
#pragma dont_inline on
/* Register save/restore is done by lmw/stmw. */
#pragma use_lmw_stmw on

#define LG_NUM_DEVICES   4
#define LG_STATUS_ERROR  -1

typedef struct LGStatus {
    u8 pad0[2];
    u8 buttons;         /* 0x2 */
    u8 pad3;
    u8 pedals[2];       /* 0x4 gas, brake */
    s8 pedalAxis;       /* 0x6 (gas - brake) / 2 */
} LGStatus;

/* Range of each pedal, learnt as it is used. */
typedef struct LGCalibration {
    u8 pad00[4];
    u8 pedalMin[2];     /* 0x04 */
    s8 pedalMinAxis;    /* 0x06 */
    u8 pad07[7];
    u8 pedalMax[2];     /* 0x0E */
    s8 pedalMaxAxis;    /* 0x10 */
    u8 pad11[7];
    u8 pedalDeadZone[2]; /* 0x18 */
    u8 pad1A[6];
    u8 lastButtons;     /* 0x20 */
    u8 pad21[7];
    s32 settleFrames;   /* 0x28 frames to ignore the pedals for after they are plugged in */
} LGCalibration;

enum {
    LG_BTN_TRIGGER_R = 0x20,
    LG_BTN_TRIGGER_L = 0x40
};
typedef struct LGTriggerOut {
    u8 pad_00[7];
    u8 triggerL;
    u8 triggerR;
} LGTriggerOut;
typedef struct LGTriggerRaw {
    u16 buttons;
    u8 pad_02[4];
    u8 triggerL;
    u8 triggerR;
} LGTriggerRaw;
typedef struct LGTriggerCalib {
    u8 pad_00[7];
    u8 minL;
    u8 minR;
    u8 pad_09[8];
    u8 maxL;
    u8 maxR;
    u8 pad_13[8];
    u8 marginL;
    u8 marginR;
    u8 pad_1D;
    u16 prevButtons;
} LGTriggerCalib;
/* Raw steering packet as read by SIReadSteering (the SI steering status). */
typedef struct LGSteerRaw {
    u16 button;    /* 0x00 */
    u8 misc;       /* 0x02 LG_PEDALS_CONNECTED */
    s8 steerX;     /* 0x03 */
    u8 gas;        /* 0x04 */
    u8 brake;      /* 0x05 */
    u8 left;       /* 0x06 left trigger */
    u8 right;      /* 0x07 right trigger */
    s8 err;        /* 0x08 -1 = error, 0 = ok */
} LGSteerRaw;

/* One Logitech wheel device slot (0x1248 bytes). Its handle is the slot's address. */
typedef struct LGDevice {
    s32 chan;              /* 0x00 */
    u8 connected : 1;      /* 0x04 opened by LGOpen */
    u8 readError : 1;      /*      a read failed; the next call closes the device */
    u8 unk4_rest : 6;
    u8 pad_05[3];
    void *handle;          /* 0x08 -1 when closed */
    LGSteerRaw raw;        /* 0x0C */
    u8 pad_16[2];
    /* Calibration per LGPosition (output) byte: range seen so far and dead zone (see LGCalibration, LGTriggerCalib). */
    u8 calMin[10];         /* 0x18 */
    u8 calMax[10];         /* 0x22 */
    u8 calDeadZone[10];    /* 0x2C */
    LGSteerRaw lastRaw;    /* 0x36 previous raw read */
    s32 settleFrames;      /* 0x40 LGCalibration.settleFrames */
    LGPosition out;        /* 0x44 calibrated state returned by LGRead */
    u8 pad_4E[2];
    u8 vdevice[0x1244 - 0x50]; /* 0x50 VDevice state */
    s32 propValue;         /* 0x1244 LG_PROP_FORCE_GAIN */
} LGDevice;
#define LG_DEV(p) ((LGDevice *)(p))
/* Byte offset of a field; the sampling callback, InitDevice and LGOpen address the slot by byte
   offset (field access changes their code). */
#define LG_OFS(field) ((s32)&((LGDevice *)0)->field)
typedef struct LGDevFlags {
    u8 connected : 1;
    u8 readError : 1;
    u8 rest : 6;
} LGDevFlags;
#define LG_FLAGS(p) ((LGDevFlags *)((p) + 4)) /* p: u8 * */
/* A raw packet copied as five halfwords (copying it as LGSteerRaw changes the code). */
typedef struct LGSteerWords {
    u16 v[5];
} LGSteerWords;

static LGDevice g_lgDevices[LG_NUM_DEVICES];
#define LG_DEVICE_BYTES ((u8 *)g_lgDevices) /* the slots as raw bytes */
static s32 g_lgInitialized;

s32 LGUpdateForceEffect(s32, void *);
s32 LGDownloadForceEffect(u8 *, s32 *, u8 *);
struct VDeviceState;
static s32 VDevice_UpdateEffect(struct VDeviceState *, u32, u8 *);
static s32 VDevice_StartEffect(void *, u32);
static s32 VDevice_Shutdown(u8 *, u32, u8);
s32 LGStartForceEffect(u32);
s32 LGDestroyForceEffect();
static s32 VDevice_DestroyEffect(void *device, u32 effectId);
s32 LGSetDeviceProperty();
void LGInit(void);
s32 LGGetDeviceProperty(s32, s32, s32 *);
void SIReadSteering(s32, void *);
static void HandleTriggers(u8 *, u8 *, u8 *);
static s32 SimThread_Step();
static void VDevice_Init(void *);
s32 LGClose(void *);
static s32 VDevice_Initialize(u8 *, s32);
static s32 VDevice_DownloadEffect(void *devArg, s32 *handle, u8 *params);

/* SIResetSteeringAsync callback. */
static void SteeringResetCallback(s32 channel, s32 result) {
    if (result != 0) {
        g_lgDevices[channel].out.err = LG_STATUS_ERROR;
    }
}

/* Widens the axis's seen range to take in value, then maps value onto -128..127 across that range
   less deadZone at each end. */
static s8 AutoCalibrateAxisSigned(u8 *minPtr, u8 *maxPtr, s8 value, s8 deadZone, s8 *outScaled) {
    s32 range;
    s32 scaled;
    s32 max;
    s32 min;

    min = *(s8 *)minPtr;
    max = *(s8 *)maxPtr;
    if (value < min) {
        *minPtr = value;
        min = value;
    }
    if (value > max) {
        max = value;
        *maxPtr = max;
    }
    range = (max - min) - (deadZone << 1);
    if (range == 0) {
        range = 1;
    }
    scaled = ((value - (min + deadZone)) * 0xFF) / range - 0x7F;
    if (scaled < -0x80) {
        scaled = -0x80;
    }
    if (0x7F < scaled) {
        scaled = 0x7F;
    }
    *outScaled = scaled;
    return scaled;
}

/* The same for an unsigned axis, mapped onto 0..255. */
static u8 AutoCalibrateAxisUnsigned(u8 *minPtr, u8 *maxPtr, u8 rawValue, u8 deadZone, u8 *outScaled) {
    int value = rawValue; /* int, not s32: s32 changes the code */
    s32 min = *minPtr;
    s32 max = *maxPtr;
    s32 range;
    s32 scaled;

    if (value < min) {
        *minPtr = rawValue;
        min = value;
    }
    if (value > max) {
        max = rawValue;
        *maxPtr = rawValue;
    }
    range = (max - min) - (deadZone << 1);
    if (range == 0) {
        range = 1;
    }
    scaled = ((value - (min + deadZone)) * 0xFF) / range;
    if (scaled < 0) {
        scaled = 0;
    }
    if (0xFF < scaled) {
        scaled = 0xFF;
    }
    *outScaled = scaled;
    return scaled;
}

#pragma push
#pragma optimize_for_size on
/* Reads the pedals into out, calibrated. */
static void HandlePedals(LGStatus *out, LGStatus *status, LGCalibration *calib) {
    s32 settle;
    s32 axis;

    if ((status->buttons ^ calib->lastButtons) & LG_PEDALS_CONNECTED) {
        /* plugged in or out: start calibrating again */
        calib->settleFrames = 0x40;
        calib->pedalMin[0] = 0x50;
        calib->pedalMin[1] = 0x50;
        axis = (calib->pedalMin[0] - calib->pedalMin[1]) / 2;
        if (axis < -0x80) {
            axis = -0x80;
        } else if (axis > 0x7F) {
            axis = 0x7F;
        }
        calib->pedalMinAxis = axis;
        calib->pedalMax[0] = 0xB0;
        calib->pedalMax[1] = 0xB0;
        axis = (calib->pedalMax[0] - calib->pedalMax[1]) / 2;
        if (axis < -0x80) {
            axis = -0x80;
        } else if (axis > 0x7F) {
            axis = 0x7F;
        }
        calib->pedalMaxAxis = axis;
        calib->pedalDeadZone[0] = 10;
        calib->pedalDeadZone[1] = 10;
    }
    settle = calib->settleFrames;
    if (settle > 0) {
        calib->settleFrames = settle - 1;
        out->pedals[1] = 0;
        out->pedals[0] = 0;
        out->pedalAxis = 0;
        return;
    }
    if (status->buttons & LG_PEDALS_CONNECTED) {
        AutoCalibrateAxisUnsigned(&calib->pedalMin[0], &calib->pedalMax[0], status->pedals[0],
                                  calib->pedalDeadZone[0], &out->pedals[0]);
        AutoCalibrateAxisUnsigned(&calib->pedalMin[1], &calib->pedalMax[1], status->pedals[1],
                                  calib->pedalDeadZone[1], &out->pedals[1]);
        axis = (out->pedals[0] - out->pedals[1]) / 2;
        if (axis < -0x80) {
            axis = -0x80;
        } else if (axis > 0x7F) {
            axis = 0x7F;
        }
        out->pedalAxis = axis;
        return;
    }
    out->pedals[1] = 0;
    out->pedals[0] = 0;
    out->pedalAxis = 0;
}
#pragma pop

#pragma push
#pragma optimize_for_size on
#pragma opt_propagation off
/* Processes the left and right analog triggers: clamps to 0xFF when the digital
   click is held (updating the max calibration on edge transitions), otherwise auto-calibrates. */
static void HandleTriggers(u8 *outBuf, u8 *rawBuf, u8 *calibBuf)
{
  u16 buttons;
  u16 state[2];
  state[1] = ((LGTriggerRaw *) rawBuf)->buttons;
  if ((state[1] ^ ((LGTriggerCalib *) calibBuf)->prevButtons) & LG_BTN_TRIGGER_L)
  {
    state[0] = 0;
    ((LGTriggerCalib *) calibBuf)->maxL = ((((LGTriggerRaw *) rawBuf)->triggerL - ((LGTriggerCalib *) calibBuf)->marginL) < state[0]) ? (0) : (((LGTriggerRaw *) rawBuf)->triggerL - ((LGTriggerCalib *) calibBuf)->marginL);
    ((LGTriggerOut *) outBuf)->triggerL = 0xFF;
  }
  else
    if (state[1] & LG_BTN_TRIGGER_L)
  {
    ((LGTriggerOut *) outBuf)->triggerL = 0xFF;
  }
  else
  {
    AutoCalibrateAxisUnsigned(&((LGTriggerCalib *) calibBuf)->minL, &((LGTriggerCalib *) calibBuf)->maxL, ((LGTriggerRaw *) rawBuf)->triggerL, ((LGTriggerCalib *) calibBuf)->marginL, &((LGTriggerOut *) outBuf)->triggerL);
  }
  buttons = ((LGTriggerRaw *) rawBuf)->buttons;
  if ((buttons ^ ((LGTriggerCalib *) calibBuf)->prevButtons) & LG_BTN_TRIGGER_R)
  {
    state[0] = 0;
    ((LGTriggerCalib *) calibBuf)->maxR = ((((LGTriggerRaw *) rawBuf)->triggerR - ((LGTriggerCalib *) calibBuf)->marginR) < state[0]) ? (0) : (((LGTriggerRaw *) rawBuf)->triggerR - ((LGTriggerCalib *) calibBuf)->marginR);
    ((LGTriggerOut *) outBuf)->triggerR = 0xFF;
    return;
  }
  if (buttons & LG_BTN_TRIGGER_R)
  {
    ((LGTriggerOut *) outBuf)->triggerR = 0xFF;
    return;
  }
  AutoCalibrateAxisUnsigned(&((LGTriggerCalib *) calibBuf)->minR, &((LGTriggerCalib *) calibBuf)->maxR, ((LGTriggerRaw *) rawBuf)->triggerR, ((LGTriggerCalib *) calibBuf)->marginR, &((LGTriggerOut *) outBuf)->triggerR);
}
#pragma pop

static void SteeringSamplingCallback(void) {
    s32 i;
    u8 *dev;
    u8 *st;

    for (i = 0; i < LG_NUM_DEVICES; i++) {
        dev = LG_DEVICE_BYTES + i * sizeof(LGDevice);
        if (LG_FLAGS(dev)->connected) {
            st = dev + LG_OFS(raw);
            SIReadSteering(i, st);
            switch ((s8)st[8]) {
            case -1:
                *(s8 *)(dev + LG_OFS(out.err)) = -1;
                LG_FLAGS(dev)->readError = 1;
                break;
            case 0:
                AutoCalibrateAxisSigned(dev + LG_OFS(calMin[3]), dev + LG_OFS(calMax[3]), *(s8 *)(st + 3), *(s8 *)(dev + LG_OFS(calDeadZone[3])), (s8 *)(dev + LG_OFS(out.wheel)));
                HandlePedals((LGStatus *)(dev + LG_OFS(out)), (LGStatus *)st, (LGCalibration *)(dev + LG_OFS(calMin)));
                HandleTriggers(dev + LG_OFS(out), st, dev + LG_OFS(calMin));
                *(u16 *)(dev + LG_OFS(out)) = *(u16 *)st;
                dev[LG_OFS(out.status)] = st[2];
                *(LGSteerWords *)(dev + LG_OFS(lastRaw)) = *(LGSteerWords *)st;
                dev[LG_OFS(out.err)] = 0;
                SimThread_Step(dev + LG_OFS(vdevice));
                break;
            }
        }
    }
}
#pragma optimize_for_size on
/* Resets a device slot: closed, neutral raw state, default calibration ranges and dead zones.
   Written by byte offset (LG_OFS) as the original; field access changes the code. */
static void InitDevice(void *devArg,s32 chan){
u8 *p=devArg;s32 v;
*(s32*)p=chan;LG_FLAGS(p)->connected=0;LG_FLAGS(p)->readError=0;
*(s32*)(p+LG_OFS(handle))=-1;*(u16*)(p+LG_OFS(raw))=0;p[LG_OFS(raw.misc)]=0;p[LG_OFS(raw.steerX)]=0;p[LG_OFS(raw.gas)]=0x80;p[LG_OFS(raw.brake)]=0x80;p[LG_OFS(raw.left)]=0x80;p[LG_OFS(raw.right)]=0x80;*(s8*)(p+LG_OFS(raw.err))=-1;
*(s8*)(p+LG_OFS(calMin[3]))=-0x40;p[LG_OFS(calMin[7])]=0x50;p[LG_OFS(calMin[8])]=0x50;p[LG_OFS(calMax[3])]=0x40;p[LG_OFS(calMax[7])]=0xB0;p[LG_OFS(calMax[8])]=0xB0;p[LG_OFS(calDeadZone[3])]=6;p[LG_OFS(calDeadZone[7])]=0xC;p[LG_OFS(calDeadZone[8])]=0xC;
p[LG_OFS(calMin[4])]=0x50;p[LG_OFS(calMin[5])]=0x50;v=(p[LG_OFS(calMin[4])]-p[LG_OFS(calMin[5])])/2;
if(v < -0x80)v=-0x80;else if(v>0x7F)v=0x7F;p[LG_OFS(calMin[6])]=v;
p[LG_OFS(calMax[4])]=0xB0;p[LG_OFS(calMax[5])]=0xB0;v=(p[LG_OFS(calMax[4])]-p[LG_OFS(calMax[5])])/2;
if(v < -0x80)v=-0x80;else if(v>0x7F)v=0x7F;p[LG_OFS(calMax[6])]=v;
p[LG_OFS(calDeadZone[4])]=0xA;p[LG_OFS(calDeadZone[5])]=0xA;
((s8(*)(u8*,u8*,u8,u8,s8*))AutoCalibrateAxisSigned)(p+LG_OFS(calMin[3]),p+LG_OFS(calMax[3]),p[LG_OFS(raw.steerX)],p[LG_OFS(calDeadZone[3])],(s8*)(p+LG_OFS(out.wheel)));
HandlePedals((LGStatus *)(p+LG_OFS(out)),(LGStatus *)(p+LG_OFS(raw)),(LGCalibration *)(p+LG_OFS(calMin)));HandleTriggers(p+LG_OFS(out),p+LG_OFS(raw),p+LG_OFS(calMin));
*(u16*)(p+LG_OFS(out))=*(u16*)(p+LG_OFS(raw));p[LG_OFS(out.status)]=p[LG_OFS(raw.misc)];*(LGSteerWords*)(p+LG_OFS(lastRaw))=*(LGSteerWords*)(p+LG_OFS(raw));p[LG_OFS(out.err)]=0;
}

void LGInit(void) {
    u8 *dev;
    s32 i;
    void SteeringSamplingCallback(void);
    void SteeringResetCallback(s32, s32);
    void InitDevice(void *, s32);
    void VDevice_Init(void *);

    if (!g_lgInitialized) {
        for (i = 0; i < LG_NUM_DEVICES; i++) {
            dev = LG_DEVICE_BYTES + i * sizeof(LGDevice);
            VDevice_Init(LG_DEV(dev)->vdevice);
            InitDevice(dev, i);
            SIResetSteeringAsync(i, SteeringResetCallback);
            SIReadSteering(i, &LG_DEV(dev)->raw);
        }
        SISetSteeringSamplingCallback(SteeringSamplingCallback);
        g_lgInitialized = 1;
    }
}

/* Opens the Logitech steering wheel on a controller port: resets and reads the device, calibrates axes, and on success returns the device handle through `handle` (0), or a negative error code. */
s32 LGOpen(s32 chan, void *handle) {
    s32 off;
    LGDevice *dev;
    u8 *calib;
    u8 *readBuf;
    u8 *state;
    if (chan >= LG_NUM_DEVICES || chan < 0) return -2;
    if (handle == NULL) return -2;
    off = chan * sizeof(LGDevice);
    dev = (LGDevice *)(LG_DEVICE_BYTES + off);
    if (dev->readError) LGClose(dev);
    if (dev->connected) { *(void **)handle = dev->handle; return -3; }
    if (SIResetSteeringAsync(chan, SteeringResetCallback) != -1) {
        InitDevice(dev, chan);
        readBuf = (u8 *)dev + LG_OFS(raw);
        SIReadSteering(chan, readBuf);
        switch ((s8)LG_DEVICE_BYTES[off + LG_OFS(raw.err)]) {
        case -1: ((s8 *)LG_DEVICE_BYTES)[off + LG_OFS(out.err)] = -1; return -4;
        case 0:
            calib = (u8 *)dev + LG_OFS(calMin); state = (u8 *)dev + LG_OFS(out);
            ((s8 (*)(u8 *, u8 *, u8, u8, s8 *))AutoCalibrateAxisSigned)(calib + 3 /* calMin[3] */, calib + 0xD /* calMax[3] */, LG_DEVICE_BYTES[off + LG_OFS(raw.steerX)], LG_DEVICE_BYTES[off + LG_OFS(calDeadZone[3])], (s8 *)(state + 3) /* out.wheel */);
            HandlePedals((LGStatus *)state, (LGStatus *)readBuf, (LGCalibration *)calib);
            HandleTriggers(state, readBuf, calib);
            *(u16 *)(off + (u32)LG_DEVICE_BYTES + LG_OFS(out)) = *(u16 *)(off + (u32)LG_DEVICE_BYTES + LG_OFS(raw));
            LG_DEVICE_BYTES[off + LG_OFS(out.status)] = LG_DEVICE_BYTES[off + LG_OFS(raw.misc)];
            *(LGSteerWords *)&LG_DEVICE_BYTES[off + LG_OFS(lastRaw)] = *(LGSteerWords *)&LG_DEVICE_BYTES[off + LG_OFS(raw)];
            LG_DEVICE_BYTES[off + LG_OFS(out.err)] = 0;
        default:
            LG_DEVICE_BYTES[off + LG_OFS(out.err)] = 0;
            *(void **)handle=dev; dev->chan=chan; dev->handle=*(void **)handle;
            VDevice_Initialize((u8 *)dev+LG_OFS(vdevice),(s32)dev); dev->connected=1; return 0;
        }
    }
    return -4;
}

/* Closes a Logitech device: clears its connected/active flags, shuts down its VDevice and invalidates its handle. Returns -2 if the device is invalid or not open, else 0. */
s32 LGClose(void *device) {
    LGDevice *dev = device;
    if (device == NULL || (u32)((u8 *)device + 0x10000) == 0xFFFF) {
        return -2;
    }
    if (!dev->connected) {
        return -2;
    }
    dev->connected = 0;
    dev->readError = 0;
    ((s32 (*)(u8 *))VDevice_Shutdown)(dev->vdevice);
    dev->handle = (void *)-1;
    return 0;
}

/* Reads a device's property value (property 3) into *value; returns -2 if the device is missing, closed or the property is not supported, else 0. */
s32 LGGetDeviceProperty(s32 device, s32 property, s32 *value) {
    u8 *ptr = (u8 *)device;
    LGDevice *dev = (LGDevice *)ptr;
    u32 end;
    if (ptr == NULL || (end = (u32)(ptr + 0x10000)) == 0xFFFF) return -2;
    if (value == NULL) return -2;
    if ((u32)property != 3) return -2;
    if (!dev->connected) return -2;
    if (dev->readError) {
        if (ptr != NULL && end != 0xFFFF && dev->connected) {
            dev->connected = 0;
            dev->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(((LGDevice *)ptr)->vdevice);
            dev->handle = (void *)-1;
        }
        return -2;
    }
    *value = dev->propValue;
    return 0;
}

/* Stores a 0-255 value in the device's property slot. If the device is open, closes it instead and fails. */
s32 LGSetDeviceProperty(s32 handle, s32 prop, s32 value) {
    u8 *dev = (u8 *)handle;
    LGDevice *hdr;
    u32 end;
    if (dev == NULL || (end = (u32)(dev + 0x10000)) == 0xFFFF) return -2;
    if (value < 0 || value > 0xFF) return -2;
    if ((u32)prop != 3) return -2;
    hdr = (LGDevice *)dev;
    if (!hdr->connected) return -2;
    if (hdr->readError) {
        if (dev != NULL && end != 0xFFFF && hdr->connected) {
            hdr->connected = 0;
            hdr->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(LG_DEV(dev)->vdevice);
            hdr->handle = (void *)-1;
        }
        return -2;
    }
    hdr->propValue = value;
    return 0;
}

s32 LGRead(s32 status) {
    s32 i;
    LGDevice *dev;
    LGPosition *pos = (LGPosition *)status;

    if (pos == NULL) return -2;
    for (i = 0; i < LG_NUM_DEVICES; i++) {
        dev = (LGDevice *)(LG_DEVICE_BYTES + i * sizeof(LGDevice));
        if (dev->readError && dev != NULL && (u32)((u8 *)dev + 0x10000) != 0xFFFF && dev->connected) {
            dev->connected = 0;
            dev->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(dev->vdevice);
            dev->handle = (void *)-1;
        }
        if (dev->connected) {
            pos[i] = dev->out;
        } else {
            pos[i].err = -1;
        }
    }
    return 0;
}

/* Downloads a force effect to a connected Logitech device; if the device is flagged active (invalid state), shuts it down and fails. Returns -2 on error. */
s32 LGDownloadForceEffect(dev, effect, params)
LGDevice *dev;
s32 *effect;
u8 *params;
{
    u8 *ptr = (u8 *)dev;
    u32 end;
    if (ptr == NULL || (end = (u32)(ptr + 0x10000)) == 0xFFFF) return -2;
    if (dev->connected == 0) return -2;
    if (effect == NULL) return -2;
    if (params == NULL) return -2;
    if (dev->readError) {
        if (ptr != NULL && end != 0xFFFF && dev->connected != 0) {
            dev->connected = 0;
            dev->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(((LGDevice *)ptr)->vdevice);
            dev->handle = (void *)-1;
        }
        return -2;
    }
    return VDevice_DownloadEffect(((LGDevice *)ptr)->vdevice, effect, params);
}

/* Sends a force-effect update to the device in the handle's slot (top 16 bits); shuts the device down if it is flagged active. */
s32 LGUpdateForceEffect(effectId, effect)
u32 effectId;
void *effect;
{
    u32 slot = effectId >> 16;
    LGDevice *dev;

    if (slot >= LG_NUM_DEVICES) {
        return -2;
    }
    dev = (LGDevice *)((u8 *)&g_lgDevices + slot * sizeof(LGDevice));
    if (dev->connected == 0) return -2;
    if (effect == NULL) return -2;
    if (dev->readError) {
        if (dev != NULL && (u32)((u8 *)dev + 0x10000) != 0xFFFF && dev->connected != 0) {
            dev->connected = 0;
            dev->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(dev->vdevice);
            dev->handle = (void *)-1;
        }
        return -2;
    }
    return VDevice_UpdateEffect((struct VDeviceState *)dev->vdevice, effectId, effect);
}

/* Starts a force effect on the device in slot (id >> 16). Returns -2 for an unknown or disconnected slot. If the device is already active it is shut down instead and -2 is returned; otherwise the effect starts. */
s32 LGStartForceEffect(u32 id)
{
    u32 slot = id >> 16;
    LGDevice *dev;

    if (slot >= LG_NUM_DEVICES) {
        return -2;
    }
    dev = (LGDevice *)((u8 *)&g_lgDevices + slot * sizeof(LGDevice));
    if (dev->connected == 0) return -2;
    if (dev->readError) {
        if (dev != NULL && (u32)((u8 *)dev + 0x10000) != 0xFFFF && dev->connected != 0) {
            dev->connected = 0;
            dev->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(dev->vdevice);
            dev->handle = (void *)-1;
        }
        return -2;
    }
    return VDevice_StartEffect(dev->vdevice, id);
}

/* Destroys the force effect in device slot (effectId >> 16). Returns -2 for an unknown or disconnected slot, or while the slot is still active; a connected device that is active is shut down. */
s32 LGDestroyForceEffect(u32 effectId) {
    u32 slot = effectId >> 16;
    LGDevice *dev;

    if (slot >= LG_NUM_DEVICES) {
        return -2;
    }
    dev = (LGDevice *)((u8 *)&g_lgDevices + slot * sizeof(LGDevice));
    if (dev->connected == 0) return -2;
    if (dev->readError) {
        if (dev != NULL && (u32)((u8 *)dev + 0x10000) != 0xFFFF && dev->connected != 0) {
            dev->connected = 0;
            dev->readError = 0;
            ((s32 (*)(u8 *))VDevice_Shutdown)(dev->vdevice);
            dev->handle = (void *)-1;
        }
        return -2;
    }
    return VDevice_DestroyEffect(dev->vdevice, effectId);
}

/* Part 2: the virtual device: effect slots and handles, the force effects (constant,
   periodic, spring, damper with envelopes) and the simulation step that drives the wheel
   motor through SIControlSteering. */

typedef struct EffectParams {
    u8 type;
    u8 pad_1[3];
    u32 tag;
    u32 extra;
    union {
        struct { s16 x; u16 angle; u32 w10; u32 w14; u8 b18; u8 b19; } t0;
        struct { s16 x; s16 y; u16 angle; } t1;
        struct { u8 c; u8 pad_d; u16 angle; u16 size; u16 angle2; s16 s14; u8 pad_16[2]; u32 w18; u32 w1c; u8 b20; u8 b21; } t2;
        struct { u8 c; u8 d; u8 e; u8 f; s16 s10; s16 s12; } t7;
    } u;
} EffectParams;
typedef struct Effect {
    u8 type;
    u8 pad_1[3];
    u32 tag;
    u32 extra;
    union {
        struct { s16 x; s16 angle; u32 w10; u32 w14; u8 b18; u8 b19; } t0;
        struct { s16 x; s16 y; s16 angle; } t1;
        struct { u8 c; u8 pad_d; s16 angle; u16 size; s16 angle2; s16 s14; u8 pad_16[2]; u32 w18; u32 w1c; u8 b20; u8 b21; } t2;
        struct { u8 c; u8 d; u8 e; u8 f; s16 s10; s16 s12; } t7;
    } u;
    void *owner;
    u32 flags;
    u32 elapsed;
    u8 pad_30[8];
    s32 range_min;
    s32 range_max;
} Effect;
typedef struct EffectS { u8 pad0[8]; u32 startValue; u8 padC[6]; u16 startHi; u8 pad14[0x14]; u32 flags; u32 elapsed; u32 current; u32 pad34; u32 hiValue; } EffectS;
extern u32 g_effectSearchStart;
extern u32 g_effectGeneration;
extern f32 k4096_f32;
extern f32 g_simThreadWeights[10];
extern s32 g_simThreadTable[10];
extern u8 g_iGammaLookup[132];
f64 pow(f32, f32);
extern s32 g_bGammaInitialized;
static void VDevice_RecalcGammaTable(void);
static void SimThread_Init();
static void Effect_Init(void *);
static s32 Effect_UpdateEffect(void *, u8 *);
f64 sin(f64);
extern unsigned int OSGetTick(void);
static s32 VDevice_GetFreeEffect(void *arg);
static s32 Effect_StartEffect(void *effectPtr);
void SIControlSteering(s32 chan, s32 motorMode, s32 force);


/* Zeroes `size` bytes at `dst`: 32-byte blocks, then words, then trailing bytes (pre-increment stores). */
static void zero_mem_aligned(u8 *dst, u32 size) {
    u8 *bytePtr = dst - 1;
    u32 *wordPtr;
    u32 blocks, words;

    if (size >= 0x20) {
        wordPtr = (u32 *)(dst - 4);
        blocks = size >> 5;
        if (blocks != 0) {
            do {
                wordPtr[1] = 0;
                wordPtr[2] = 0;
                wordPtr[3] = 0;
                wordPtr[4] = 0;
                wordPtr[5] = 0;
                wordPtr[6] = 0;
                wordPtr[7] = 0;
                *(wordPtr += 8) = 0;
            } while (--blocks);
        }
        if ((words = (size >> 2) & 7) != 0) {
            do {
                *++wordPtr = 0;
            } while (--words);
        }
        bytePtr = (u8 *)wordPtr + 3;
        size &= 3;
    }
    if (size != 0) {
        do {
            *++bytePtr = 0;
        } while (--size);
    }
}

#pragma optimize_for_size on
/* A virtual force-feedback device: 64 effect slots and the effects they point into. */
typedef struct VDeviceState {
    u8 pad00[0xF0];
    u32 *owner;             /* 0xF0: its first word is the owner id put in effect handles */
    u32 slots[0x40];        /* 0xF4: Effect *, 0 = free */
    Effect pool[0x40];      /* 0x1F4: slot i's effect storage */
    u32 mode;               /* 0x11F4 */
} VDeviceState;

/* Initializes a virtual device: runs the sim-thread init, sets its mode to 0xFF, clears its 0x40 slots and builds the shared gamma table once. */
static void VDevice_Init(void *deviceArg) {
    s32 i;
    VDeviceState *device = (VDeviceState *)deviceArg;

    SimThread_Init(deviceArg, deviceArg);
    device->mode = 0xFF;
    for (i = 0; i < 0x40; i++) {
        device->slots[i] = 0;
    }
    if (g_bGammaInitialized == 0) {
        VDevice_RecalcGammaTable();
        g_bGammaInitialized = 1;
    }
}
static inline f32 GammaCurve(s32 i) {
    if (i < 0) {
        return -((f32)pow((f32)-i / 128.0f, 0.6666667f) * 128.0f + 0.5f);
    }
    return (f32)pow((f32)i / 128.0f, 0.6666667f) * 128.0f + 0.5f;
}

// Fills g_iGammaLookup with the gamma curve: entry i = 128 * (|i| / 128)^(2/3) + 0.5, negated for negative i.
static void VDevice_RecalcGammaTable(void)
{
  f32 neg_value;
  u8 *table;
  s32 i;
  table = g_iGammaLookup;
  for (i = 0; i < 0x81; i++)
  {
    f32 value;
    if (i < 0)
    {
      neg_value = -((((f32) pow(((f32) (-i)) / 128.0f, 0.6666667f)) * 128.0f) + 0.5f);
      value = neg_value;
    }
    else
    {
      value = (((f32) pow(((f32) i) / 128.0f, 0.6666667f)) * 128.0f) + 0.5f;
    }
    table[i] = (u8) value;
  }
}
/* Allocates a free effect slot on the device, initialises it from the download
   parameters (type 0-8) and records it in the slot table. Returns 0, -2 for an
   unknown effect type, or -5 when no slot is free. */
static s32 VDevice_DownloadEffect(void *devArg, s32 *handle, u8 *params) {
    VDeviceState *dev = devArg;
    s32 result = 0;
    s32 index;
    Effect *effect;

    *handle = VDevice_GetFreeEffect(devArg);
    if ((u32)(*handle + 0x10000) == 0xffff) {
        result = -5;
    } else {
        index = *handle & 63;
        effect = &dev->pool[index];
        switch (*params) {
        case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
            Effect_Init(effect);
            effect->owner = devArg;
            Effect_UpdateEffect(effect, params);
            break;
        default:
            result = -2;
            *handle = -1;
            break;
        }
        if (effect)
            dev->slots[index] = (u32)effect;
    }
    return result;
}
/* Applies params to the device's effect slot (index & 0x3F); returns -2 if the slot is empty. */
static s32 VDevice_UpdateEffect(VDeviceState *device, u32 slotIndex, u8 *params) {
    u32 effect = device->slots[slotIndex & 0x3F];
    s32 result = -2;
    if (effect != 0) {
        result = Effect_UpdateEffect((void *)effect, params);
    }
    return result;
}

/* Frees effect slot (effectId & 0x3f) in the device's effect table; returns 0, or -2 if the slot was already empty.
   Word 0x3D is VDeviceState.slots: the typed form renumbers the unit's literal labels. */
static s32 VDevice_DestroyEffect(void *device, u32 effectId) {
    s32 result = -2;
    void **slot = (void **)((u32)device + ((effectId & 0x3f) << 2));
    if (slot[0x3d] != NULL) {
        slot[0x3d] = NULL;
        result = 0;
    }
    return result;
}

/* Starts the effect stored in the device's slot (index & 0x3F); returns -2 if the slot is empty.
   Word 0x3D is VDeviceState.slots, indexed as in VDevice_DestroyEffect. */
static s32 VDevice_StartEffect(void *device, u32 index) {
    s32 result = -2;
    void *effect;

    device = (void *)((u8 *)device + ((index & 0x3F) << 2));
    effect = ((void **)device)[0x3D];
    if (effect != NULL) {
        result = Effect_StartEffect(effect);
    }
    return result;
}

/* Resets the device state: sets mode to 0xFF, clears the 0x40 slots and stores the owner. Always returns 0. */
static s32 VDevice_Initialize(u8 *deviceArg, s32 owner) {
    s32 i;
    VDeviceState *device = (VDeviceState *)deviceArg;
    device->mode = 0xFF;
    for (i = 0; i < 0x40; i++) {
        device->slots[i] = 0;
    }
    device->owner = (u32 *)owner;
    return 0;
}

/* Shuts the device down by clearing every occupied effect slot. Always returns 0. */
static s32 VDevice_Shutdown(u8 *deviceArg, u32 unused, u8 flags) {
    s32 i;
    VDeviceState *device = (VDeviceState *)deviceArg;
    for (i = 0; i < 0x40; i++) {
        if (device->slots[i] != 0) {
            device->slots[i] = 0;
        }
    }
    return 0;
}
/* Finds a free effect slot (round-robin from the last search position) and returns
   a handle: owner id << 16 | generation << 8 | slot index; -1 if all 64 slots are used. */
static s32 VDevice_GetFreeEffect(void *arg) {
    VDeviceState *dev = arg;
    u32 handle = -1;
    s32 i;
    for (i = 0; i < 64; i++) {
        u32 slot = (i + g_effectSearchStart) & 0x3F;
        if (dev->slots[slot] == 0) {
            g_effectSearchStart = slot + 1;
            g_effectSearchStart &= 0x3F;
            handle = (*dev->owner << 16) | ((g_effectGeneration & 0xFF) << 8);
            handle = (slot & 0x3F) | (handle & ~0x3F);
            break;
        }
    }
    return handle;
}

extern s32 g_bWaveTablesInitialized;
extern s16 g_iRampUpTable[64];
extern s16 g_iQuarterSineTable[];
extern s16 g_iRampUpTable[];
#pragma opt_propagation off
static void Effect_Init(void *effect) {
    s32 i;
    f32 s;

    zero_mem_aligned(effect, 0x40);
    if (g_bWaveTablesInitialized == 0) {
        /* One-time wave tables: a quarter sine (0..pi/2) and a linear 0..1024 ramp, 64 entries each. */
        for (i = 0; i < 0x40; i++) {
            s = sin(3.14159265f * i / 128.0f);
            g_iQuarterSineTable[i] = (s16)(1024.0f * s);
            g_iRampUpTable[i] = (i * 0x400) / 63;
        }
        g_bWaveTablesInitialized = 1;
    }
}
#pragma opt_propagation reset

/* Copies and sanitizes an effect description (params, layout by params->type)
 * into an effect slot: clamps values to +-255, wraps angles mod 360 into 0..255
 * units and sets the flag word. Returns -2 for an unknown type. */
static s32 Effect_UpdateEffect(void *effect, u8 *params) {
    Effect *d = effect;
    EffectParams *s = (EffectParams *)params;
    s32 v, ret = 0;
    d->type = s->type; d->tag = s->tag; d->extra = s->extra;
    switch (s->type) {
    case 0:
        d->flags |= 0x14;
        v = (s->u.t0.x < -255) ? -255 : s->u.t0.x; d->u.t0.x = (v > 255) ? 255 : v;
        d->u.t0.angle = ((s->u.t0.angle % 360) << 8) / 360;
        d->u.t0.w10 = s->u.t0.w10; d->u.t0.w14 = s->u.t0.w14;
        v = s->u.t0.b18; d->u.t0.b18 = (v > 255) ? 255 : v;
        v = s->u.t0.b19; d->u.t0.b19 = (v > 255) ? 255 : v;
        break;
    case 1:
        d->flags |= 0x24;
        v = (s->u.t1.x < -255) ? -255 : s->u.t1.x; d->u.t1.x = (v > 255) ? 255 : v;
        v = (s->u.t1.y < -255) ? -255 : s->u.t1.y; d->u.t1.y = (v > 255) ? 255 : v;
        d->u.t1.angle = ((s->u.t1.angle % 360) << 8) / 360;
        break;
    case 2: case 3: case 4: case 5: case 6:
        d->flags |= 0x44;
        v = s->u.t2.c; d->u.t2.c = (v > 255) ? 255 : v;
        d->u.t2.angle = ((s->u.t2.angle % 360) << 8) / 360;
        d->u.t2.size = (s->u.t2.size < 2) ? 2 : s->u.t2.size;
        d->u.t2.angle2 = ((s->u.t2.angle2 % 360) << 8) / 360;
        v = (s->u.t2.s14 < -255) ? -255 : s->u.t2.s14; d->u.t2.s14 = (v > 255) ? 255 : v;
        d->u.t2.w18 = s->u.t2.w18; d->u.t2.w1c = s->u.t2.w1c;
        v = s->u.t2.b20; d->u.t2.b20 = (v > 255) ? 255 : v;
        v = s->u.t2.b21; d->u.t2.b21 = (v > 255) ? 255 : v;
        if (d->u.t2.size < 4) d->u.t2.angle2 = 0x40;
        break;
    case 7: case 8:
        d->flags |= 0x80; d->u.t7.c = s->u.t7.c; d->u.t7.d = s->u.t7.d;
        v = (s->u.t7.s12 < -255) ? -255 : s->u.t7.s12; d->u.t7.s12 = (v > 255) ? 255 : v;
        v = (s->u.t7.s10 < -255) ? -255 : s->u.t7.s10; d->u.t7.s10 = (v > 255) ? 255 : v;
        d->u.t7.e = (u32)s->u.t7.e >> 1; d->u.t7.f = (u32)s->u.t7.f >> 1;
        d->range_min = ((s8)d->u.t7.c - ((u32)d->u.t7.d >> 1)) << 12;
        d->range_max = ((s8)d->u.t7.c + ((u32)d->u.t7.d >> 1)) << 12;
        break;
    default: ret = -2;
    }
    return ret;
}
/* Restarts an effect: sets the active flag, clears the pause flag, resets elapsed time and current value. */
static s32 Effect_StartEffect(void *effectPtr) {
    EffectS *e = effectPtr;
    u32 t;
    t = e->flags; e->flags = t | 1;
    t = e->flags; e->flags = t & 0xFFFFFFFD;
    e->elapsed = 0;
    e->current = e->startValue;
    if (e->flags & 0x40) {
        e->hiValue = e->startHi << 16;
    }
    return 0;
}

/* Force-feedback effect state. */
enum {
    EFFECT_FLAG_ACTIVE = 0x01,
    EFFECT_FLAG_STARTED = 0x02,
    EFFECT_FLAG_ENVELOPE = 0x10,
    EFFECT_FLAG_RAMP = 0x20,
    EFFECT_FLAG_PERIODIC = 0x40,
    EFFECT_FLAG_CONDITION = 0x80
};
typedef struct ForceEffect {
    u8 type;
    u8 pad_01[3];
    u32 duration;
    u8 pad_08[4];
    union { s16 start; u8 envByte; } ramp;
    union { u16 magnitude; s16 rampEnd; } mag;
    u16 period;
    u8 pad_12[2];
    s16 offset;
    u8 pad_16[2];
    u8 envelope[0x10];
    u32 flags;
    u32 elapsed;
    u32 delay;
    s32 output;
    u32 phase;
} ForceEffect;
/* Envelope read by Effect_PerformEnvelope: attack and release lengths, and the levels it starts and ends at. */
typedef struct EffectEnvelope {
    s32 attack;
    s32 release;
    u8 startLevel;
    u8 endLevel;
} EffectEnvelope;
static s32 Effect_PerformEnvelope(void *, void *, s32);
static s32 Effect_UpdateSpring(void *, void *);
static s32 Effect_UpdateDamper(void *, void *);
static void Effect_PolarToRect();
/* Advances a force-feedback effect by `dt` ticks: handles delay/duration, then computes
   its output (envelope/ramp/periodic polar value or spring/damper condition) into fx->output. */
static s32 Effect_Update(void *effect, s32 dt) {
    ForceEffect *fx=(ForceEffect *)effect;
    u8 *params;
    s32 active,angle,temp,half,wave,envelope,tableValue;
    u32 flags,duration,phase;
    u8 type;
    flags=fx->flags;
    if(flags&EFFECT_FLAG_ACTIVE) {
        if(fx->delay!=0) {
            fx->delay=fx->delay-dt;
            if((s32)fx->delay<0) fx->delay=0;
        } else {
            fx->elapsed=fx->elapsed+dt;
            duration=fx->duration;
            if(duration+0x10000U!=0xFFFFU && duration<fx->elapsed) {
                register flags=fx->flags;
                if(flags&EFFECT_FLAG_STARTED) fx->flags=flags&~1U;
            }
        }
    }
    active=0;
    fx->flags|=EFFECT_FLAG_STARTED;
    flags=fx->flags;
    if((flags&EFFECT_FLAG_ACTIVE) && fx->delay==0) active=1;
    if(active!=0) {
        if(flags&EFFECT_FLAG_ENVELOPE) {
            angle=Effect_PerformEnvelope(fx,&fx->period,fx->ramp.start);
            Effect_PolarToRect(angle,fx->mag.magnitude,&fx->output); goto done;
        }
        if(flags&EFFECT_FLAG_RAMP) {
            s32 span, elapsed, total, end, start, h;
            start=fx->ramp.start; end=fx->mag.rampEnd;
            span=end-start; total=fx->duration; elapsed=fx->elapsed; h=total/2;
            if(span<0) h=-h;
            span *= elapsed;
            span += h;
            angle=start+span/total;
            Effect_PolarToRect(angle,fx->period,&fx->output); goto done;
        }
        if(flags&EFFECT_FLAG_PERIODIC) {
            dt = (u32)(dt << 24) / fx->period;
            fx->phase += dt;
            if(fx->phase>=0x1000000U) fx->phase=fx->phase-(fx->phase&0xFF000000U);
            envelope=(s16)Effect_PerformEnvelope(fx,fx->envelope,fx->ramp.envByte);
            type=fx->type; params=(u8 *)&fx->ramp;
            switch(type) {
            case 2:
                phase=(fx->phase>>16)&0xFF;
                if(phase<0x40) tableValue=g_iQuarterSineTable[phase];
                else if(phase<0x80) tableValue=g_iQuarterSineTable[0x7F-phase];
                else if(phase<0xC0) tableValue=-g_iQuarterSineTable[phase-0x80];
                else tableValue=-g_iQuarterSineTable[0xFF-phase];
                wave=tableValue; break;
            case 3:
                wave=-0x400;
                if((fx->phase>>16)<0x80) wave=0x400;
                break;
            case 4:
                phase=(fx->phase>>16)&0xFF;
                if(phase<0x40) tableValue=g_iRampUpTable[phase];
                else if(phase<0x80) tableValue=g_iRampUpTable[0x7F-phase];
                else if(phase<0xC0) tableValue=-g_iRampUpTable[phase-0x80];
                else tableValue=-g_iRampUpTable[0xFF-phase];
                wave=tableValue; break;
            case 5: wave=*(s16 *)((u8 *)g_iRampUpTable+((fx->phase>>17)&0x7E)); break;
            case 6: wave=*(s16 *)((u8 *)g_iRampUpTable+(((0xFF-((fx->phase>>16)&0xFF))>>1)&0x7FFFFFFE)); break;
            default: wave=0; break;
            }
            half=wave<0?-0x200:0x200;
            temp=wave*envelope;
            temp+=half;
            angle=(temp/1024)+fx->offset;
            Effect_PolarToRect(angle,fx->mag.magnitude,&fx->output); goto done;
        }
        if(flags&EFFECT_FLAG_CONDITION) {
            params=(u8 *)&fx->ramp;
            switch(fx->type) {
            case 7: fx->output=Effect_UpdateSpring(fx,params); break;
            case 8:
                fx->output=Effect_UpdateDamper(fx,params);
                temp=fx->output; if(temp==0) fx->output=temp+1;
                break;
            default: fx->output=0; break;
            }
            goto done;
        }
        return 0;
    }
    fx->output=0;
done: return 1;
}
static inline s32 Effect_RoundingBias(s32 dur, s32 t) {
    s32 half = dur / 2;
    if (t < 0) half = -half;
    return half;
}
#pragma dont_inline off
/* Shapes an effect's value over its life: ramps from the envelope's start level up to the value over the
   attack time, holds, then fades to the end level over the release time at the end of the effect's duration. */
static s32 Effect_PerformEnvelope(void *effect, void *env, s32 value)
{
    s32 res;
    s32 attack;
    u32 elapsed;
    s32 neg;
    s32 mag;

    elapsed = ((Effect *)effect)->elapsed;
    attack = ((EffectEnvelope *)env)->attack;
    mag = __abs(value);
    neg = (u32)value >> 31;
    res = mag;
    if (elapsed < (u32)attack)
    {
        s32 start = ((EffectEnvelope *)env)->startLevel;
        s32 d = mag - start;
        s32 half = Effect_RoundingBias(attack, elapsed);
        d = (s32)elapsed * d;
        d += half;
        res = start + d / attack;
    }
    else
    {
        u32 total = ((Effect *)effect)->tag;
        if (total != 0xFFFFFFFF)
        {
            s32 release = ((EffectEnvelope *)env)->release;
            u32 fadeStart = total - release;
            if (elapsed > fadeStart)
            {
                if (elapsed < total)
                {
                    s32 n = elapsed - fadeStart;
                    s32 end = ((EffectEnvelope *)env)->endLevel;
                    s32 d = end - mag;
                    s32 half = Effect_RoundingBias(release, n);
                    d = n * d;
                    d += half;
                    res = mag + d / release;
                }
                else
                    res = ((EffectEnvelope *)env)->endLevel;
            }
        }
    }
    if (neg)
        res = -res;
    return res;
}
/* Converts a polar offset (radius, angle in 256 steps) to a rectangular one, using the
 * quarter-sine table; the result is written to out[0] with a fixed-point scale. */
static void Effect_PolarToRect(s32 radius, s32 angle, s32 *out) {
    u32 a = angle & 0xFF;
    s32 sine;
    s32 v;
    s32 bias;
    s32 div;
    s32 num;
    if (a < 0x40) {
        sine = g_iQuarterSineTable[a];
    } else if (a < 0x80) {
        sine = g_iQuarterSineTable[0x7F - a];
    } else if (a < 0xC0) {
        sine = -g_iQuarterSineTable[a - 0x80];
    } else {
        sine = -g_iQuarterSineTable[0xFF - a];
    }
    v = radius * sine;
    radius = 0x20000;
    bias = radius - 0x200;
    if (v < 0) {
        radius = -0x20000;
        bias = radius + 0x200;
    }
    num = v * 0x7F;
    radius = 0x40000;
    div = radius - 0x400;
    num += bias;
    *out = -(num / div);
}
typedef struct SpringAxisState { u8 pad_00[0xC]; s32 position; } SpringAxisState;
typedef struct SpringEffectObj { u8 pad_00[0x24]; SpringAxisState *axis; u8 pad_28[0x38 - 0x28]; s32 lowerBound; s32 upperBound; } SpringEffectObj;
typedef struct SpringParams { u8 pad_00[2]; u8 lowerLimit; u8 upperLimit; s16 lowerRate; s16 upperRate; } SpringParams;
/* Spring force: pushes back toward [lowerBound, upperBound] in proportion to the overshoot,
   scaled by the side's rate and clamped to the side's limit; returns 0 while inside the range. */
static s32 Effect_UpdateSpring(void *effect, void *params) {
    SpringEffectObj *obj = (SpringEffectObj *)effect;
    SpringParams *spring = (SpringParams *)params;
    s32 value = obj->axis->position;
    s32 bound = obj->lowerBound;
    s32 delta;
    s32 rate;
    s32 limit;
    s32 result;
    if (value < bound) {
        rate = spring->lowerRate;
        delta = value - bound;
        limit = spring->lowerLimit;
        result = (delta * rate) / 0x20000;
        if (-limit > result) result = -limit;
        if (limit < result) result = limit;
        return -result;
    }
    bound = obj->upperBound;
    if (value > bound) {
        rate = spring->upperRate;
        delta = value - bound;
        limit = spring->upperLimit;
        result = (delta * rate) / 0x20000;
        if (-limit > result) result = -limit;
        if (limit < result) result = limit;
        return -result;
    }
    return 0;
}

/* Computes a damper force from the target's velocity (scaled by a per-direction rate), clamped to the per-direction limit. */
static s32 Effect_UpdateDamper(void *effect, void *params) {
    typedef struct { u8 pad_00[0x64]; s32 velocity; } DamperTarget;
    typedef struct { u8 pad_00[0x24]; DamperTarget *target; } DamperEffect;
    typedef struct { u8 pad_00[2]; u8 limitNeg; u8 limitPos; s16 rateNeg; s16 ratePos; } DamperParams;
    DamperEffect *e = (DamperEffect *)effect;
    DamperParams *p = (DamperParams *)params;
    s32 target = (s32)e->target;
    s32 force = ((DamperTarget *)target)->velocity;
    s32 rate;
    s32 limit;

    if (force < 0) {
        rate = -p->rateNeg;
        limit = p->limitNeg;
    } else {
        rate = -p->ratePos;
        limit = p->limitPos;
    }
    force *= rate;
    target = 0x100000;
    target = (force * 0x14) / (target - 0x1000);
    if (-limit > target) {
        target = -limit;
    }
    if (limit < target) {
        target = limit;
    }
    return target;
}
static inline void SimThread_SetTable(s32 *t, s32 *w) {
    int i;
    for (i = 0; i < 10; i++) {
        t[4 + i] = w[i];
        t[0xe + i] = 0;
    }
}

static inline void SimThread_ScaleTable(s32 *dst, f32 *src) {
    int i;
    for (i = 0; i < 10; i++) {
        dst[i] = (s32)(k4096_f32 * src[i]);
    }
}

static void SimThread_Init(s32 *t, s32 device) {
    s32 singleSlot[1] = {0x1000}; /* one entry holding the full 4096 share */
    int i;
    t[1] = 0;
    t[0x18] = 0;
    t[0x3a] = 0;
    for (i = 0; i < 16; i++) {
        t[0x1a + i] = 0;
        t[0x2a + i] = 0;
    }
    t[0] = device;
    t[0x3b] = 0;
    t[3] = 0;
    t[2] = 0;
    t[0x19] = 0;
    t[1] = OSGetTick() / ((*(u32 *)0x800000F8 >> 2) / 1000);
    SimThread_SetTable(t, singleSlot);
    t[0x18] = 0;
    SimThread_ScaleTable((s32 *)g_simThreadTable, (f32 *)g_simThreadWeights);
    SimThread_SetTable(t, (s32 *)g_simThreadTable);
    t[0x18] = 0;
}
#pragma push
static inline s32 SimThread_GetElapsed(s32 *t) {
    u32 now = OSGetTick() / ((*(u32 *)0x800000F8 >> 2) / 1000);
    s32 dt = now - t[1];
    t[1] = now;
    return dt;
}
static inline s32 SimThread_FilterSteer(s32 *t, s32 steerDelta, s32 dt) {
    s32 count;
    s32 idx;
    s32 total;
    s32 totalDt;
    t[0x3a] = t[0x3a] - 1;
    if (t[0x3a] < 0) {
        t[0x3a] = 15;
    }
    count = 0;
    t[0x1a + t[0x3a]] = steerDelta;
    t[0x2a + t[0x3a]] = dt;
    totalDt = count;
    total = count;
    idx = t[0x3a];
    for (; count < 16 && (u32)totalDt < 16; count++) {
        total += t[0x1a + idx];
        totalDt += t[0x2a + idx++];
        if (idx == 16) idx = 0;
    }
    if ((u32)totalDt > 16) {
        s32 s;
        s32 a;
        s32 b;
        s32 delta;
        idx--;
        if (idx < 0) idx = 15;
        delta = totalDt - 16;
        a = t[0x2a + idx];
        s = t[0x1a + idx];
        b = a / 2;
        if (delta < 0) b = -b;
        s = delta * s;
        s += b;
        total -= s / a;
    }
    return total;
}
static inline void SimThread_FilterInput(s32 *t, s32 dt) {
    s32 total;
    s32 prevSteer;
    s32 i;
    s32 v;
    prevSteer = t[2];
    t[2] = (s8)*(u8 *)(*(u8 **)(*(u8 **)t + 0xF0) + 0x47);
    t[3] = t[2] << 12;
    total = SimThread_FilterSteer(t, t[2] - prevSteer, dt);
    i = t[0x18];
    t[0x18] = i + 1;
    t[0xe + i] = total;
    if (t[0x18] > 9) {
        t[0x18] = 0;
    }
    v = 0;
    for (i = 9; i >= 0; i--) {
        s32 k = t[0x18];
        t[0x18] = k + 1;
        v += t[0xe + k] * t[4 + i];
        if (t[0x18] > 9) {
            t[0x18] = 0;
        }
    }
    t[0x19] = v;
}
static inline s32 SimThread_UpdateSteer(s32 *t) {
    u32 now;
    s32 dt;
    s32 prevSteer;
    s32 total;
    s32 i;
    s32 v;
    dt = SimThread_GetElapsed(t);
    prevSteer = t[2];
    t[2] = (s8)*(u8 *)(*(u8 **)(*(u8 **)t + 0xF0) + 0x47);
    t[3] = t[2] << 12;
    total = SimThread_FilterSteer(t, t[2] - prevSteer, dt);
    i = t[0x18];
    t[0x18] = i + 1;
    t[0xe + i] = total;
    if (t[0x18] > 9) {
        t[0x18] = 0;
    }
    v = 0;
    for (i = 9; i >= 0; i--) {
        s32 k = t[0x18];
        t[0x18] = k + 1;
        v += t[0xe + k] * t[4 + i];
        if (t[0x18] > 9) {
            t[0x18] = 0;
        }
    }
    t[0x19] = v;
    return dt;
}
/* The effect in a device slot (0 = free). */
static inline ForceEffect *VDevice_SlotEffect(VDeviceState *dev, u32 slot) {
    return (ForceEffect *)dev->slots[slot];
}

#pragma push
#pragma opt_lifetimes off
static s32 SimThread_Step(s32 *t) {
    u32 dt;
    s32 sumA = 0;
    s32 sumB = 0;
    s32 result;
    ForceEffect *effect;
    u32 e;
    s32 half;
    s32 g;
    s32 half2;
    s32 scale;

    u32 now = OSGetTick() / ((*(u32 *)0x800000F8 >> 2) / 1000);
    dt = now - t[1];
    t[1] = now;
    SimThread_FilterInput(t, dt);
    for (e = 0; e < 0x40; e++) {
        effect = VDevice_SlotEffect((VDeviceState *)t[0], e);
        if (effect != 0 && (effect->flags & EFFECT_FLAG_ACTIVE)) {
            s32 val;
            s32 isB;
            Effect_Update(effect, dt);
            if ((effect->flags & EFFECT_FLAG_ACTIVE) && effect->delay == 0) {
                val = effect->output;
                val = (val < -127) ? -127 : val;
                val = (val > 127) ? 127 : val;
                isB = effect->flags & 4;
            } else {
                val = 0;
                isB = 0;
            }
            if (isB != 0) {
                sumA += val;
            } else {
                sumB += val;
            }
        }
    }
    scale = *(s32 *)(*(u8 **)t + 0x11F4);
    g = (sumA > 128) ? 128 : sumA;
    g = (g < -128) ? -128 : g;
    if (g < 0) g = -(s32)g_iGammaLookup[-g];
    else g = g_iGammaLookup[g];
    if (scale < 255) {
        s32 tmp;
        half = 127;
        if (g < 0) half = -half;
        g *= scale;
        g += half;
        g /= 255;
        half2 = 127;
        if (sumB < 0) half2 = -half2;
        tmp = sumB * scale;
        tmp += half2;
        sumB = tmp / 255;
    }
    result = g + sumB;
    result = (result > 128) ? 128 : result;
    result = (result < -128) ? -128 : result;
    if (t[0x3b] != result) {
        t[0x3b] = result;
        if (result == 0) {
            SIControlSteering(**(s32 **)(*(u8 **)t + 0xF0), 0x400, 0);
        } else {
            SIControlSteering(**(s32 **)(*(u8 **)t + 0xF0), 0x600, result);
        }
    }
    return result;
}
#pragma pop
