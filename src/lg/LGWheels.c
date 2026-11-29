/* LGWheels: the game-facing Logitech wheel object (polling and the spring, constant, damper, collision and airborne forces). */
#include "lg/LGWheels.h"

/* Messages are const data in .rodata. */
#pragma readonly_strings on
/* Register save/restore is done by lmw/stmw. */
#pragma use_lmw_stmw on

/* Effect slots used inside each Force table */
#define CONDITION_SLOT_DAMPER   1
#define CONDITION_SLOT_OVERRIDE 2 /* a condition effect in this slot keeps the damper off */
#define PERIODIC_SLOT_COLLISION 0

/* Frontal-collision shake: a short sine pulse that fades out. */
#define COLLISION_DURATION  150
#define COLLISION_DIRECTION 90
#define COLLISION_PERIOD    75
#define COLLISION_FADE_TIME 20

/* LGWheels::LGWheels() */
LGWheels *__ct__8LGWheelsFv(LGWheels *self) {
    __ct__6WheelsFv(&self->wheels);
    __ct__5ForceFv(&self->force);
    __ct__9ConditionFv(&self->condition);
    __ct__8ConstantFv(&self->constant);
    __ct__8PeriodicFv(&self->periodic);
    __ct__4RampFv(&self->ramp);
    self->savedGain = 0xFF;
    self->unk13CD = 0;
    InitLGLibrary__8LGWheelsFv(self);
    self->airborne[0] = 0;
    self->airborne[1] = 0;
    self->airborne[2] = 0;
    self->airborne[3] = 0;
    return self;
}

void InitLGLibrary__8LGWheelsFv(LGWheels *self) {
    LGInit();
}

/* Polls the wheels. When a wheel was unplugged, its effects are gone too, so forget its effect slots. */
void ReadAll__8LGWheelsFv(LGWheels *self) {
    s32 i;
    s16 chan;

    chan = ReadAll__6WheelsFv(&self->wheels);
    memcpy(self->pos, self->wheels.pos, sizeof(self->pos));
    if (chan != -1) {
        for (i = 0; i < LG_NUM_EFFECTS; i++) {
            self->condition.effectId[chan][i] = LG_INVALID_HANDLE;
            self->condition.playing[chan][i] = 0;
            self->constant.effectId[chan][i] = LG_INVALID_HANDLE;
            self->constant.playing[chan][i] = 0;
            self->periodic.effectId[chan][i] = LG_INVALID_HANDLE;
            self->periodic.playing[chan][i] = 0;
            self->ramp.effectId[chan][i] = LG_INVALID_HANDLE;
            self->ramp.playing[chan][i] = 0;
        }
    }
}

/* Plays the centring spring on a channel: downloads it the first time, updates it when the
   parameters changed, and (re)starts it unless it is already playing. */
void PlaySpringForce__8LGWheelsFlScUcs(LGWheels *self, s32 chan, s8 offset, u8 saturation, s16 coefficient) {
    if (IsOpened__6WheelsFl(&self->wheels, chan) != 0) {
        if (self->condition.playing[chan][0] != 0) {
            if (SameSpringForceParams__8LGWheelsFlScUcs(self, chan, offset, saturation, coefficient) == 0) {
                if (UpdateForce__9ConditionFllUcUlUlScUcUcUcss(&self->condition, chan, 0, LG_TYPE_SPRING, LG_DURATION_INFINITE, 0, offset,
                                          0, saturation, saturation, coefficient, coefficient) >= 0) {
                    self->spring[chan].offset = offset;
                    self->spring[chan].saturation = saturation;
                    self->spring[chan].coefficient = coefficient;
                }
            }
        } else {
            if (self->condition.effectId[chan][0] == LG_INVALID_HANDLE) {
                if (DownloadForce__9ConditionFllRUlUcUlUlScUcUcUcss(&self->condition, chan, 0, &self->wheels.device[chan],
                                                                     LG_TYPE_SPRING, LG_DURATION_INFINITE, 0, offset, 0,
                                                                     saturation, saturation, coefficient,
                                                                     coefficient) >= 0) {
                    self->spring[chan].offset = offset;
                    self->spring[chan].saturation = saturation;
                    self->spring[chan].coefficient = coefficient;
                }
                Start__5ForceFll(&self->condition, chan, 0);
                return;
            }
            if (SameSpringForceParams__8LGWheelsFlScUcs(self, chan, offset, saturation, coefficient) != 0) {
                Start__5ForceFll(&self->condition, chan, 0);
                return;
            }
            if (UpdateForce__9ConditionFllUcUlUlScUcUcUcss(&self->condition, chan, 0, LG_TYPE_SPRING, LG_DURATION_INFINITE, 0, offset, 0,
                                      saturation, saturation, coefficient, coefficient) >= 0) {
                self->spring[chan].offset = offset;
                self->spring[chan].saturation = saturation;
                self->spring[chan].coefficient = coefficient;
            }
            Start__5ForceFll(&self->condition, chan, 0);
        }
    } else {
        OSReport("ERROR: trying to play a force on port %d but no wheel opened.\n", chan);
    }
}

u8 SameSpringForceParams__8LGWheelsFlScUcs(LGWheels *self, s32 chan, s8 offset, u8 saturation, s16 coefficient) {
    if (self->spring[chan].offset == offset) {
        if (self->spring[chan].saturation == saturation) {
            if (self->spring[chan].coefficient == coefficient) {
                return 1;
            }
        }
    }
    return 0;
}

/* Plays a constant force on a channel, the same way as PlaySpringForce. */
void PlayConstantForce__8LGWheelsFlsUs(LGWheels *self, s32 chan, s16 magnitude, u16 direction) {
    if (IsOpened__6WheelsFl(&self->wheels, chan) != 0) {
        if (self->constant.playing[chan][0] != 0) {
            if (SameConstantForceParams__8LGWheelsFlsUs(self, chan, magnitude, direction) == 0) {
                if (UpdateForce__8ConstantFllUlUlsUsUlUlUcUc(&self->constant, chan, 0, LG_DURATION_INFINITE, 0,
                                                              magnitude, direction, 0, 0, 0, 0) >= 0) {
                    self->constantParams[chan].magnitude = magnitude;
                    self->constantParams[chan].direction = direction;
                }
            }
        } else {
            if (self->constant.effectId[chan][0] == LG_INVALID_HANDLE) {
                if (DownloadForce__8ConstantFllRUlUlUlsUsUlUlUcUc(&self->constant, chan, 0, &self->wheels.device[chan],
                                                                  LG_DURATION_INFINITE, 0, magnitude, direction, 0, 0,
                                                                  0, 0) >= 0) {
                    self->constantParams[chan].magnitude = magnitude;
                    self->constantParams[chan].direction = direction;
                }
                Start__5ForceFll(&self->constant, chan, 0);
                return;
            }
            if (SameConstantForceParams__8LGWheelsFlsUs(self, chan, magnitude, direction) != 0) {
                Start__5ForceFll(&self->constant, chan, 0);
                return;
            }
            if (UpdateForce__8ConstantFllUlUlsUsUlUlUcUc(&self->constant, chan, 0, LG_DURATION_INFINITE, 0, magnitude,
                                                          direction, 0, 0, 0, 0) >= 0) {
                self->constantParams[chan].magnitude = magnitude;
                self->constantParams[chan].direction = direction;
            }
            Start__5ForceFll(&self->constant, chan, 0);
        }
    } else {
        OSReport("ERROR: trying to play a force on port %d but no wheel opened.\n", chan);
    }
}


u8 SameConstantForceParams__8LGWheelsFlsUs(LGWheels *self, s32 chan, s16 magnitude, u16 direction) {
    if (self->constantParams[chan].magnitude == magnitude) {
        if (self->constantParams[chan].direction == direction) {
            return 1;
        }
    }
    return 0;
}

/* Plays the damper on a channel: downloads it the first time, updates it when the parameters
   changed, and (re)starts it unless it is already playing. */
void PlayDamperForce__8LGWheelsFlUcs(LGWheels *self, s32 chan, u8 saturation, s16 coefficient) {
    if (self->condition.playing[chan][CONDITION_SLOT_OVERRIDE] != 0) {
        return;
    }
    if (IsOpened__6WheelsFl(&self->wheels) != 0) {
        if (self->condition.playing[chan][CONDITION_SLOT_DAMPER] != 0) {
            if (SameDamperForceParams__8LGWheelsFlUcs(self, chan, saturation, coefficient) == 0) {
                if (UpdateForce__9ConditionFllUcUlUlScUcUcUcss(&self->condition, chan, CONDITION_SLOT_DAMPER, LG_TYPE_DAMPER,
                                          LG_DURATION_INFINITE, 0, 0, 0, saturation, saturation, coefficient,
                                          coefficient) >= 0) {
                    self->damper[chan].saturation = saturation;
                    self->damper[chan].coefficient = coefficient;
                }
            }
            return;
        }
        if (self->condition.effectId[chan][CONDITION_SLOT_DAMPER] == LG_INVALID_HANDLE) {
            if (DownloadForce__9ConditionFllRUlUcUlUlScUcUcUcss(&self->condition, chan, CONDITION_SLOT_DAMPER,
                                                                 &self->wheels.device[chan], LG_TYPE_DAMPER,
                                                                 LG_DURATION_INFINITE, 0, 0, 0, saturation,
                                                                 saturation, coefficient, coefficient) >= 0) {
                self->damper[chan].saturation = saturation;
                self->damper[chan].coefficient = coefficient;
            }
            Start__5ForceFll(&self->condition, chan, CONDITION_SLOT_DAMPER);
            return;
        }
        if (SameDamperForceParams__8LGWheelsFlUcs(self, chan, saturation, coefficient) != 0) {
            Start__5ForceFll(&self->condition, chan, CONDITION_SLOT_DAMPER);
            return;
        }
        if (UpdateForce__9ConditionFllUcUlUlScUcUcUcss(&self->condition, chan, CONDITION_SLOT_DAMPER, LG_TYPE_DAMPER,
                                  LG_DURATION_INFINITE, 0, 0, 0, saturation, saturation, coefficient,
                                  coefficient) >= 0) {
            self->damper[chan].saturation = saturation;
            self->damper[chan].coefficient = coefficient;
        }
        Start__5ForceFll(&self->condition, chan, CONDITION_SLOT_DAMPER);
        return;
    }
    OSReport("ERROR: trying to play a force on port %d but no wheel opened.\n", chan);
}

u8 SameDamperForceParams__8LGWheelsFlUcs(LGWheels *self, s32 chan, u8 saturation, s16 coefficient) {
    if (self->damper[chan].saturation == saturation) {
        if (self->damper[chan].coefficient == coefficient) {
            return 1;
        }
    }
    return 0;
}

/* Plays the frontal-collision shake on a channel, the same way as PlayDamperForce. */
void PlayFrontalCollisionForce__8LGWheelsFlUc(LGWheels *self, s32 chan, u8 magnitude) {
    if (IsOpened__6WheelsFl(&self->wheels) != 0) {
        if (self->periodic.playing[chan][PERIODIC_SLOT_COLLISION] != 0) {
            if (SameFrontalCollisionForceParams__8LGWheelsFls(self, chan, magnitude) != 0) {
                Start__5ForceFll(&self->periodic, chan, PERIODIC_SLOT_COLLISION);
                return;
            }
            if (UpdateForce__8PeriodicFllUcUlUlUcUsUsUssUlUlUcUc(&self->periodic, chan, PERIODIC_SLOT_COLLISION,
                                                                 LG_TYPE_SINE, COLLISION_DURATION, 0, magnitude,
                                                                 COLLISION_DIRECTION, COLLISION_PERIOD, 0, 0, 0,
                                                                 COLLISION_FADE_TIME, 0, 0) >= 0) {
                self->collisionMagnitude[chan] = magnitude;
            }
            Start__5ForceFll(&self->periodic, chan, PERIODIC_SLOT_COLLISION);
            return;
        }
        if (self->periodic.effectId[chan][PERIODIC_SLOT_COLLISION] == LG_INVALID_HANDLE) {
            if (DownloadForce__8PeriodicFllRUlUcUlUlUcUsUsUssUlUlUcUc(&self->periodic, chan, PERIODIC_SLOT_COLLISION,
                                                                      &self->wheels.device[chan], LG_TYPE_SINE,
                                                                      COLLISION_DURATION, 0, magnitude,
                                                                      COLLISION_DIRECTION, COLLISION_PERIOD, 0, 0,
                                                                      0, COLLISION_FADE_TIME, 0, 0) >= 0) {
                self->collisionMagnitude[chan] = magnitude;
            }
            Start__5ForceFll(&self->periodic, chan, PERIODIC_SLOT_COLLISION);
            return;
        }
        if (SameFrontalCollisionForceParams__8LGWheelsFls(self, chan, magnitude) != 0) {
            Start__5ForceFll(&self->periodic, chan, PERIODIC_SLOT_COLLISION);
            return;
        }
        if (UpdateForce__8PeriodicFllUcUlUlUcUsUsUssUlUlUcUc(&self->periodic, chan, PERIODIC_SLOT_COLLISION,
                                                             LG_TYPE_SINE, COLLISION_DURATION, 0, magnitude,
                                                             COLLISION_DIRECTION, COLLISION_PERIOD, 0, 0, 0,
                                                             COLLISION_FADE_TIME, 0, 0) >= 0) {
            self->collisionMagnitude[chan] = magnitude;
        }
        Start__5ForceFll(&self->periodic, chan, PERIODIC_SLOT_COLLISION);
        return;
    }
    OSReport("ERROR: trying to play a force on port %d but no wheel opened.\n", chan);
}

u8 SameFrontalCollisionForceParams__8LGWheelsFls(LGWheels *self, s32 chan, s16 magnitude) {
    return self->collisionMagnitude[chan] == magnitude;
}

/* While the car is in the air the wheel goes limp: save the force gain and set it to 0. */
void PlayCarAirborne__8LGWheelsFl(LGWheels *self, s32 chan) {
    if (IsOpened__6WheelsFl(&self->wheels) != 0) {
        if (GetOverallForceGain__8LGWheelsFl(self, chan) != 0) {
            self->savedGain = GetOverallForceGain__8LGWheelsFl(self, chan);
            SetOverallForceGain__8LGWheelsFll(self, chan, 0);
            self->airborne[chan] = 1;
        }
    } else {
        OSReport("ERROR: trying to play a force on port %d but no wheel opened.\n", chan);
    }
}

/* Landed: restore the force gain saved by PlayCarAirborne. */
void StopCarAirborne__8LGWheelsFl(LGWheels *self, s32 chan) {
    if (IsOpened__6WheelsFl(&self->wheels) != 0) {
        SetOverallForceGain__8LGWheelsFll(self, chan, self->savedGain);
        self->airborne[chan] = 0;
    } else {
        OSReport("ERROR: trying to play a force on port %d but no wheel opened.\n", chan);
    }
}

u8 IsOpened__8LGWheelsFl(LGWheels *self, s32 chan) {
    return IsOpened__6WheelsFl(&self->wheels);
}

u8 IsConnected__8LGWheelsFl(LGWheels *self, s32 chan) {
    return IsConnected__6WheelsFl(&self->wheels);
}

u8 PedalsConnected__8LGWheelsFl(LGWheels *self, s32 chan) {
    return PedalsConnected__6WheelsFl(&self->wheels);
}

void SetOverallForceGain__8LGWheelsFll(LGWheels *self, s32 chan, s32 gain) {
    SetOverallForceGain__5ForceFRUll(&self->force, &self->wheels.device[chan], gain);
}

s32 GetOverallForceGain__8LGWheelsFl(LGWheels *self, s32 chan) {
    return GetOverallForceGain__5ForceFRUl(&self->force, &self->wheels.device[chan]);
}

/* Builds the steering response curve of a channel. Note the copy takes all four channels' curves. */
void GenerateNonLinValues__8LGWheelsFlUc(LGWheels *self, s32 chan, u8 nonLinPercent) {
    GenerateNonLinValues__6WheelsFlUc(&self->wheels, chan, nonLinPercent);
    memcpy(self->nonLinear, self->wheels.nonLinear, sizeof(self->nonLinear));
}
