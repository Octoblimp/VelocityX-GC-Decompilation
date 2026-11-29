/* Wheels: opens and polls the Logitech wheels on the four ports and builds their steering response curves. */
#include "lg/LGWheels.h"

/* Messages are const data in .rodata. */
#pragma readonly_strings on

#define SI_GC_STEERING 0x08000000 /* SIProbe type of a steering wheel */

/* Range of the steering response curve */
#define NONLIN_MIN -128
#define NONLIN_MAX 127

s32 SIProbe(s32 chan);

/* Wheels::Wheels(): no port opened yet. */
Wheels *__ct__6WheelsFv(Wheels *self) {
    self->device[0] = LG_INVALID_HANDLE;
    self->pos[0].err = -1;
    self->device[1] = LG_INVALID_HANDLE;
    self->pos[1].err = -1;
    self->device[2] = LG_INVALID_HANDLE;
    self->pos[2].err = -1;
    self->device[3] = LG_INVALID_HANDLE;
    self->pos[3].err = -1;
    memset(self->prevPos, 0, sizeof(self->prevPos));
    return self;
}

/* Opens a newly plugged-in wheel (at most one per call), then polls all ports.
   Returns the first channel whose wheel was unplugged (its handle is dropped), or -1. */
s16 ReadAll__6WheelsFv(Wheels *self) {
    register s32 chan;

    for (chan = 0; chan < LG_NUM_CHANNELS; chan++) {
        if (IsConnected__6WheelsFl(self, chan)) {
            if (self->device[chan] == LG_INVALID_HANDLE) {
                if (LGOpen(chan, &self->device[chan]) < 0) {
                    OSReport("ERROR: Could not open wheel on channel %d\n", chan);
                    break;
                } else {
                    self->pos[chan].err = 0;
                    break;
                }
            }
        }
    }
    memcpy(self->prevPos, self->pos, sizeof(self->prevPos));
    LGRead(self->pos);
    for (chan = 0; (u32)chan < LG_NUM_CHANNELS; chan++) {
        if (self->pos[chan].err == -1 && self->device[chan] != LG_INVALID_HANDLE) {
            self->device[chan] = LG_INVALID_HANDLE;
            return chan;
        }
    }
    return -1;
}

u8 IsOpened__6WheelsFl(Wheels *self, s32 chan) {
    return self->pos[chan].err == 0;
}

/* A wheel is connected when SI reports a steering-wheel device on the port. */
u8 IsConnected__6WheelsFl(Wheels *self, s32 chan) {
    u8 connected;

    self->siType[chan] = SIProbe(chan);
    switch (self->siType[chan]) {
    case SI_GC_STEERING:
        connected = 1;
        break;
    default:
        connected = 0;
        break;
    }
    return connected;
}

u8 PedalsConnected__6WheelsFl(Wheels *self, s32 chan) {
    return (self->pos[chan].status & LG_PEDALS_CONNECTED) >> 3;
}

/* Fills the channel's response curve for every input value. */
void GenerateNonLinValues__6WheelsFlUc(Wheels *self, s32 chan, u8 nonLinPercent) {
    s32 input;

    for (input = 0; input < LG_NONLIN_INPUT_RANGE; input++) {
        self->nonLinear[chan][input] =
            CalculateNonLinValue__6WheelsFlUcss(self, input, nonLinPercent, NONLIN_MIN, NONLIN_MAX);
    }
}

/* Maps an input (0..255, centre 127.5) to [minValue, maxValue], blending a straight line with a
   cubic: nonLinPercent 0 is linear, 100 is fully cubic (softer around the centre). */
f32 CalculateNonLinValue__6WheelsFlUcss(Wheels *self, s32 input, u8 nonLinPercent, s16 minValue, s16 maxValue) {
    f32 x;
    f32 nonLin;
    f32 lin;
    s32 halfRange;
    s32 mid;

    nonLin = nonLinPercent / 100.0f;
    halfRange = (maxValue - minValue) / 2;
    mid = (maxValue + minValue) / 2;
    x = (input - 127.5f) / 127.5f;
    lin = 1.0f - nonLin;
    return halfRange * (lin * x + nonLin * (x * (x * x))) + mid;
}
