/* Periodic: the periodic-force effect class of the Logitech wheel library. */
#include "lg/LGWheels.h"

/* Messages are const data in .rodata. */
#pragma readonly_strings on
/* Register save/restore is done by lmw/stmw. */
#pragma use_lmw_stmw on

/* Periodic effect description passed to LGDownloadForceEffect / LGUpdateForceEffect. */
typedef struct LGPeriodicEffect {
    u8 type;          /* 0x00 LG_TYPE_* */
    u32 duration;     /* 0x04 */
    u32 startDelay;   /* 0x08 */
    u8 magnitude;     /* 0x0C */
    u16 direction;    /* 0x0E */
    u16 period;       /* 0x10 */
    u16 phase;        /* 0x12 */
    s16 offset;       /* 0x14 */
    u32 attackTime;   /* 0x18 envelope */
    u32 fadeTime;     /* 0x1C */
    u8 attackLevel;   /* 0x20 */
    u8 fadeLevel;     /* 0x21 */
} LGPeriodicEffect;

/* Periodic::Periodic() */
Force *__ct__8PeriodicFv(Force *self) {
    __ct__5ForceFv(self);
    return self;
}

/* Downloads a periodic force into effect slot [chan][index], destroying whatever was there. */
s32 DownloadForce__8PeriodicFllRUlUcUlUlUcUsUsUssUlUlUcUc(Force *self, s32 chan, s32 index, u32 *device, u8 type,
                                                          u32 duration, u32 startDelay, u8 magnitude, u16 direction,
                                                          u16 period, u16 phase, s16 offset, u32 attackTime,
                                                          u32 fadeTime, u8 attackLevel, u8 fadeLevel) {
    LGPeriodicEffect effect;
    s32 ret;

    ret = 0;
    if (self->effectId[chan][index] != LG_INVALID_HANDLE) {
        Destroy__5ForceFll(self, chan, index);
    }
    if (*device != LG_INVALID_HANDLE) {
        memset(&effect, 0, sizeof(effect));
        effect.type = type;
        effect.duration = duration;
        effect.startDelay = startDelay;
        effect.magnitude = magnitude;
        effect.direction = direction;
        effect.period = period;
        effect.phase = phase;
        effect.offset = offset;
        effect.attackTime = attackTime;
        effect.fadeTime = fadeTime;
        effect.attackLevel = attackLevel;
        effect.fadeLevel = fadeLevel;
        ret = LGDownloadForceEffect(*device, &self->effectId[chan][index], &effect);
        if (ret < 0) {
            OSReport("ERROR: DownloadForce(periodic force) on channel %d returned %d\n", chan, ret);
            self->effectId[chan][index] = LG_INVALID_HANDLE;
        }
    } else {
        OSReport("ERROR: Trying to download a periodic force to channel %d but wheel has not been opened.\n", chan);
    }
    return ret;
}

/* Changes the parameters of the periodic force already downloaded into slot [chan][index]. */
s32 UpdateForce__8PeriodicFllUcUlUlUcUsUsUssUlUlUcUc(Force *self, s32 chan, s32 index, u8 type, u32 duration,
                                                     u32 startDelay, u8 magnitude, u16 direction, u16 period,
                                                     u16 phase, s16 offset, u32 attackTime, u32 fadeTime,
                                                     u8 attackLevel, u8 fadeLevel) {
    LGPeriodicEffect effect;
    s32 ret;

    memset(&effect, 0, sizeof(effect));
    effect.type = type;
    effect.duration = duration;
    effect.startDelay = startDelay;
    effect.magnitude = magnitude;
    effect.direction = direction;
    effect.period = period;
    effect.phase = phase;
    effect.offset = offset;
    effect.attackTime = attackTime;
    effect.fadeTime = fadeTime;
    effect.attackLevel = attackLevel;
    effect.fadeLevel = fadeLevel;
    ret = LGUpdateForceEffect(self->effectId[chan][index], &effect);
    if (ret < 0) {
        OSReport("ERROR: UpdateForce(periodic force) on channel %d returned %d\n", chan, ret);
        self->effectId[chan][index] = LG_INVALID_HANDLE;
    }
    return ret;
}
