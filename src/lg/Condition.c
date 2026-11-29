/* Condition: the condition-force (spring, damper) effect class of the Logitech wheel library. */
#include "lg/LGWheels.h"

/* Messages are const data in .rodata. */
#pragma readonly_strings on
/* Register save/restore is done by lmw/stmw. */
#pragma use_lmw_stmw on

typedef struct LGCondition {
    s8 offset;          /* 0x00 */
    u8 deadband;        /* 0x01 */
    u8 saturationPos;   /* 0x02 */
    u8 saturationNeg;   /* 0x03 */
    s16 coefficientPos; /* 0x04 */
    s16 coefficientNeg; /* 0x06 */
} LGCondition;

/* Condition (spring/damper) effect description; both axes get the same values. */
typedef struct LGConditionEffect {
    u8 type;                  /* 0x00 LG_TYPE_* */
    u32 duration;             /* 0x04 */
    u32 startDelay;           /* 0x08 */
    LGCondition condition[2]; /* 0x0C */
    u8 pad1C[0x24 - 0x1C];
} LGConditionEffect;

/* Condition::Condition() */
Force *__ct__9ConditionFv(Force *self) {
    __ct__5ForceFv(self);
    return self;
}

/* Downloads a condition force into effect slot [chan][index], destroying whatever was there. */
s32 DownloadForce__9ConditionFllRUlUcUlUlScUcUcUcss(Force *self, s32 chan, s32 index, u32 *device, u8 type,
                                                     u32 duration, u32 startDelay, s8 offset, u8 deadband,
                                                     u8 saturationPos, u8 saturationNeg, s16 coefficientPos,
                                                     s16 coefficientNeg) {
    LGConditionEffect effect;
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
        effect.condition[0].offset = offset;
        effect.condition[0].deadband = deadband;
        effect.condition[0].saturationPos = saturationPos;
        effect.condition[0].saturationNeg = saturationNeg;
        effect.condition[0].coefficientPos = coefficientPos;
        effect.condition[0].coefficientNeg = coefficientNeg;
        effect.condition[1].offset = offset;
        effect.condition[1].deadband = deadband;
        effect.condition[1].saturationPos = saturationPos;
        effect.condition[1].saturationNeg = saturationNeg;
        effect.condition[1].coefficientPos = coefficientPos;
        effect.condition[1].coefficientNeg = coefficientNeg;
        ret = LGDownloadForceEffect(*device, &self->effectId[chan][index], &effect);
        if (ret < 0) {
            OSReport("ERROR: DownloadForce(condition force) on channel %d returned %d\n", chan, ret);
            self->effectId[chan][index] = LG_INVALID_HANDLE;
        }
    } else {
        OSReport("ERROR: Trying to download a condition force to channel %d but wheel has not been opened.\n", chan);
    }
    return ret;
}

/* Condition::UpdateForce: changes the parameters of the condition force in slot [chan][index].
   The effect is filled in as raw bytes (LGConditionEffect layout); filling it through the struct
   schedules one instruction differently. */
s32 UpdateForce__9ConditionFllUcUlUlScUcUcUcss(Force *self, s32 chan, s32 index, u8 type, u32 duration, u32 startDelay, s8 offset,
                          u8 deadband, u8 saturationPos, u8 saturationNeg, s16 coefficientPos, s16 coefficientNeg) {
    u8 effect[sizeof(LGConditionEffect)];
    s32 ret;

    memset(effect, 0, sizeof(effect));
    effect[0x00] = type;
    *(u32 *)(effect + 0x04) = duration;
    *(u32 *)(effect + 0x08) = startDelay;
    effect[0x0C] = offset;         /* condition[0] */
    effect[0x0D] = deadband;
    effect[0x0E] = saturationPos;
    effect[0x0F] = saturationNeg;
    *(s16 *)(effect + 0x10) = coefficientPos;
    *(s16 *)(effect + 0x12) = coefficientNeg;
    effect[0x14] = offset;         /* condition[1] */
    effect[0x15] = deadband;
    effect[0x16] = saturationPos;
    effect[0x17] = saturationNeg;
    *(s16 *)(effect + 0x18) = coefficientPos;
    *(s16 *)(effect + 0x1A) = coefficientNeg;
    ret = LGUpdateForceEffect(self->effectId[chan][index], effect);
    if (ret < 0) {
        OSReport("ERROR: UpdateForce(condition force) on channel %d returned %d\n", chan, ret);
        self->effectId[chan][index] = LG_INVALID_HANDLE;
    }
    return ret;
}
