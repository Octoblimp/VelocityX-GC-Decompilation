/* Constant: the constant-force effect class of the Logitech wheel library. */
#include "lg/LGWheels.h"

/* Messages are const data in .rodata. */
#pragma readonly_strings on
/* Register save/restore is done by lmw/stmw. */
#pragma use_lmw_stmw on

/* Effect description passed to LGDownloadForceEffect / LGUpdateForceEffect (constant force). */
typedef struct LGForceEffect {
    u8 type;          /* 0x00 LG_TYPE_* */
    u32 duration;     /* 0x04 */
    u32 startDelay;   /* 0x08 */
    s16 magnitude;    /* 0x0C */
    u16 direction;    /* 0x0E */
    u32 attackTime;   /* 0x10 envelope */
    u32 fadeTime;     /* 0x14 */
    u8 attackLevel;   /* 0x18 */
    u8 fadeLevel;     /* 0x19 */
    u8 pad1A[0x24 - 0x1A];
} LGForceEffect;

/* Constant::Constant() */
Force *__ct__8ConstantFv(Force *self) {
    __ct__5ForceFv(self);
    return self;
}

/* Downloads a constant force into effect slot [chan][index], destroying whatever was there. */
s32 DownloadForce__8ConstantFllRUlUlUlsUsUlUlUcUc(Force *self, s32 chan, s32 index, u32 *device, u32 duration,
                                                  u32 startDelay, s16 magnitude, u16 direction, u32 attackTime,
                                                  u32 fadeTime, u8 attackLevel, u8 fadeLevel) {
    LGForceEffect effect;
    s32 ret;

    ret = 0;
    if (self->effectId[chan][index] != LG_INVALID_HANDLE) {
        Destroy__5ForceFll(self, chan, index);
    }
    if (*device != LG_INVALID_HANDLE) {
        memset(&effect, 0, sizeof(effect));
        effect.type = LG_TYPE_CONSTANT;
        effect.duration = duration;
        effect.startDelay = startDelay;
        effect.magnitude = magnitude;
        effect.direction = direction;
        effect.attackTime = attackTime;
        effect.attackLevel = attackLevel;
        effect.fadeTime = fadeTime;
        effect.fadeLevel = fadeLevel;
        ret = LGDownloadForceEffect(*device, &self->effectId[chan][index], &effect);
        if (ret < 0) {
            OSReport("ERROR: DownloadForce(constant force) on channel %d returned %d\n", chan, ret);
            self->effectId[chan][index] = LG_INVALID_HANDLE;
        }
    } else {
        OSReport("ERROR: Trying to download a constant force to channel %d but wheel has not been opened.\n", chan);
    }
    return ret;
}

/* Changes the parameters of the constant force already downloaded into slot [chan][index]. */
s32 UpdateForce__8ConstantFllUlUlsUsUlUlUcUc(Force *self, s32 chan, s32 index, u32 duration, u32 startDelay,
                                              s16 magnitude, u16 direction, u32 attackTime, u32 fadeTime,
                                              u8 attackLevel, u8 fadeLevel) {
    LGForceEffect effect;
    s32 ret;

    memset(&effect, 0, sizeof(effect));
    effect.type = LG_TYPE_CONSTANT;
    effect.duration = duration;
    effect.startDelay = startDelay;
    effect.magnitude = magnitude;
    effect.direction = direction;
    effect.attackTime = attackTime;
    effect.attackLevel = attackLevel;
    effect.fadeTime = fadeTime;
    effect.fadeLevel = fadeLevel;
    ret = LGUpdateForceEffect(self->effectId[chan][index], &effect);
    if (ret < 0) {
        OSReport("ERROR: UpdateForce(constant force) on channel %d returned %d\n", chan, ret);
        self->effectId[chan][index] = LG_INVALID_HANDLE;
    }
    return ret;
}
