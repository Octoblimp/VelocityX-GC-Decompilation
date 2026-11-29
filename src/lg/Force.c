/* Force: the effect table base class of the Logitech wheel library (start, destroy, overall gain). */
#include "lg/LGWheels.h"

/* Messages are const data in .rodata. */
#pragma readonly_strings on

/* Force::Force() */
Force *__ct__5ForceFv(Force *self) {
    InitVars__5ForceFv(self);
    return self;
}

/* Marks every effect slot as stopped with no effect downloaded. */
void InitVars__5ForceFv(Force *self) {
    s32 chan;
    s32 i;

    for (chan = 0; chan < LG_NUM_CHANNELS; chan++) {
        for (i = 0; i < LG_NUM_EFFECTS; i++) {
            self->playing[chan][i] = 0;
            self->effectId[chan][i] = LG_INVALID_HANDLE;
        }
    }
}

/* Starts the effect in slot [chan][index]. */
s32 Start__5ForceFll(Force *self, s32 chan, s32 index) {
    s32 ret = 0;
    u32 effectId = self->effectId[chan][index];

    if (effectId != LG_INVALID_HANDLE) {
        ret = LGStartForceEffect(effectId);
        if (ret < 0) {
            OSReport("ERROR: Failed to start force effect on channel %d\n", chan);
        } else {
            self->playing[chan][index] = 1;
        }
    } else {
        /* the format's %d has no argument here */
        OSReport("ERROR: Trying to start force effect on channel %d but we have an invalid effectid\n");
    }
    return ret;
}

/* Destroys the effect in slot [chan][index]. The slot keeps its effect id. */
s32 Destroy__5ForceFll(Force *self, s32 chan, s32 index) {
    s32 ret = 0;
    u32 effectId = self->effectId[chan][index];

    if (effectId != LG_INVALID_HANDLE) {
        ret = LGDestroyForceEffect(effectId);
        if (ret < 0) {
            OSReport("ERROR: Failed to destroy force effect on channel %d\n", chan);
        } else {
            self->playing[chan][index] = 0;
        }
    } else {
        OSReport("ERROR: Trying to destroy force effect on channel %d but we have an invalid effectid\n");
    }
    return ret;
}

void SetOverallForceGain__5ForceFRUll(Force *self, u32 *device, s32 gain) {
    if (LGSetDeviceProperty(*device, LG_PROP_FORCE_GAIN, gain) < 0) {
        OSReport("ERROR: Failed to set overall force gain.\n");
    }
}

/* Returns the device's overall force gain, or the (negative) error code. */
s32 GetOverallForceGain__5ForceFRUl(Force *self, u32 *device) {
    s32 gain;
    s32 ret = LGGetDeviceProperty(*device, LG_PROP_FORCE_GAIN, &gain);

    if (ret < 0) {
        OSReport("ERROR: Failed to get overall force gain.\n");
        return ret;
    }
    return gain;
}
