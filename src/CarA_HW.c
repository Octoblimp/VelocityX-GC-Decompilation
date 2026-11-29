#include "common.h"
#include "player.h"
#include "TimeHandler.h"
#include "math3d.h"
#include "RandomNumberGenerator.h"

/* The Hot Wheels part of the CarA car (kept apart from the engine's CarA.c): freestyle stunts in
   the air, stunt impulses and fails, weapon slave timers, and the throttle / brake / gearbox /
   steering model. */

/* This file was built with register save/restore done by lmw/stmw, and no inlining (except
   where turned back on below). */
#pragma use_lmw_stmw on

#define DEG_TO_RAD 0.017453292f

#define STICK_STUNT_DEADZONE    0x40    /* stick travel that counts as stunting */
#define STICK_STUNT_FULL        100     /* stick travel that starts a stick stunt */
#define SLAVE_WEAPON_IDLE_MS    10000   /* a weapon slave group's timer stops here */
#define SLAVE_WEAPON_GROUP_BASE 0xF0    /* slave type of weapon slave group 0 */
#define MAX_STEER_DEGREES       45.0f

/* A word-wise copy of a 4-float vector (moved with lwz/stw, not lfs/stfs). */
typedef struct Vec4Words {
    u32 x, y, z, w;
} Vec4Words;
#define VEC4_WORDS(v) (*(Vec4Words *)(v))
#define VEC4_F(v) ((f32 *)&(v))

typedef struct Vec3 {
    f32 x, y, z;
} Vec3;

/* What ThingManager_DARYL_CreateThing(1, ...) makes an effect from. */
typedef struct EffectParams {
    Vec4Words position;         /* 0x00 */
    Vec4Words quaternion;       /* 0x10 */
    f32 velocity[4];            /* 0x20 */
    Vec4Words angularVelocity;  /* 0x30 */
    u32 id;                     /* 0x40 */
    s32 owner;            /* 0x44: EventSeqParams layout */
    f32 timeScale;        /* 0x48 */
    f32 unk4C;
} EffectParams;

/* The constants CarA_StuntsGetNewOrientation starts from. */
typedef struct StuntDefaults {
    Vec4Words spin;             /* 0x00 */
    Vec3 axisWeight;            /* 0x10 */
    char scoreFormat[12];       /* 0x1C */
} StuntDefaults;

extern char stunt_msg_buffer[64];
extern char g_stuntLossString[4];
extern u8 g_zeroVector[];
extern Player *g_pSourcePlayer;   /* the player whose car is being moved */

s8 Player_IsHuman(Player *player);
int sprintf(char *buf, const char *format, ...);
void MotionState_InitAllSlavesNow(void *motion, void *slaves, s32 type);
void MotionState_InitSlavesTimed(u8 *motion, u8 *slaves, s32 type, u32 time);
void MotionState_ReleaseSlavesByType(void *motion, u8 type);
void ThingManagerList_RemoveReleasedThings(void *list);
void *ThingManager_DARYL_CreateThing(s32 kind, void *params);
f32 CarA_Transmission_GetTorqueAtWheels(PlayerCar *car);

/* Returns 1 while the car can do a freestyle stunt: a human is pushing the stick or a roll
   button, the car has been on the ground and in the air longer than the stunt threshold,
   and no stunt is already running or failed. */
s32 CarA_DoFreeStyleStunts(PlayerCar *car) {
    s32 threshold;
    PlayerControls *controls;

    threshold = car->config->stunts->thresholdMS;
    if (car->player == NULL || Player_IsHuman(car->player) == 0) {
        return 0;
    }
    controls = &car->player->controls;
    if (controls->rollLeft == 0 && controls->rollRight == 0) {
        if (controls->stickX > -STICK_STUNT_DEADZONE && controls->stickX < STICK_STUNT_DEADZONE) {
            if (controls->stickY > -STICK_STUNT_DEADZONE && controls->stickY < STICK_STUNT_DEADZONE) {
                return 0;
            }
        }
    }
    if (car->airTime > threshold && car->collisionFreeTime > threshold && !(car->stateFlags & CAR_FLAG_NO_STUNTS)) {
        return 1;
    }
    return 0;
}

/* Applies a car-space linear and angular stunt impulse: both are turned into world space (the
   angular one divided by the inertia first), and the stunt slaves are started. */
void CarA_StuntImpulse(PlayerCar *car, f32 *linearImpulse, f32 *angularImpulse) {
    f32 worldLinear[3] __attribute__((aligned(16)));
    f32 worldAngular[3] __attribute__((aligned(16)));
    f32 localAngular[3] __attribute__((aligned(16)));

    localAngular[0] = angularImpulse[0] / car->inertiaX;
    localAngular[1] = angularImpulse[1] / car->inertiaY;
    localAngular[2] = angularImpulse[2] / car->inertiaZ;
    XformVecOrientation(car->orientation, localAngular, worldAngular);
    XformVecOrientation(car->orientation, linearImpulse, worldLinear);
    car->velocity[0] = car->velocity[0] + worldLinear[0];
    car->velocity[1] = car->velocity[1] + worldLinear[1];
    car->velocity[2] = car->velocity[2] + worldLinear[2];
    car->angularMomentum[0] = car->angularMomentum[0] + worldAngular[0];
    car->angularMomentum[1] = car->angularMomentum[1] + worldAngular[1];
    car->angularMomentum[2] = car->angularMomentum[2] + worldAngular[2];
    car->stateFlags |= CAR_FLAG_STUNTING;
    if (car->config->slaveGroupCount > CAR_SLAVES_STUNT) {
        MotionState_InitAllSlavesNow(car->motion, &car->config->slaveGroups[CAR_SLAVES_STUNT].slaves, CAR_SLAVES_STUNT);
    }
}

/* CarA_DoFreeStyleStunts again, with an s8 result: inlined where the stunt and control code
   checks for a stunt. */
static inline s8 CarA_CanDoFreeStyleStunts(PlayerCar *car) {
    PlayerControls *controls;
    s32 threshold;

    threshold = car->config->stunts->thresholdMS;
    if (car->player == NULL || Player_IsHuman(car->player) == 0) {
        return 0;
    }
    controls = &car->player->controls;
    if (controls->rollLeft == 0 && controls->rollRight == 0) {
        if (controls->stickX > -STICK_STUNT_DEADZONE && controls->stickX < STICK_STUNT_DEADZONE) {
            if (controls->stickY > -STICK_STUNT_DEADZONE && controls->stickY < STICK_STUNT_DEADZONE) {
                return 0;
            }
        }
    }
    if (car->airTime > threshold && car->collisionFreeTime > threshold && !(car->stateFlags & CAR_FLAG_NO_STUNTS)) {
        return 1;
    }
    return 0;
}

const StuntDefaults g_StuntsOrientationRodata = {
    { 0, 0, 0, 0 },
    { 0.0f, 0.0f, 0.0f },
    "Points +%d"
};

/* Freestyle stunts: turns the stick and roll buttons into a spin, adds up the stunt score,
   and writes the car's new orientation quaternion to outQuat. Returns 1 if it turned the car. */
s32 CarA_StuntsGetNewOrientation(PlayerCar *car, f32 *outQuat, f32 dt) {
    PlayerControls *controls;
    s8 canStunt;
    f32 direction;
    f32 ramp;
    f32 axisSpin;
    f32 rollSpin;
    f32 spinSpeed;
    f32 scale;
    f32 noSpin = 0.0f;      /* a variable, not a literal: MWCC folds direction * 0.0f */
    Vec4Words spin __attribute__((aligned(16)));
    f32 spinQuat[4];
    f32 newOrient[4];
    Vec3 axisWeight;
    Vec4Words spinAxis __attribute__((aligned(16)));
    f32 localSpin[4];
    f32 carSpin[4];
    CarStuntConfig *stunts;
    const StuntDefaults *defaults = &g_StuntsOrientationRodata;

    spin = defaults->spin;
    axisWeight = defaults->axisWeight;
    stunts = car->config->stunts;
    /* The stunt speeds up over rampTime ms after the threshold. */
    ramp = (f32)(u32)(car->airTime - stunts->thresholdMS) / stunts->rampTime;
    direction = 1.0f;
    canStunt = CarA_CanDoFreeStyleStunts(car);
    if (!canStunt) {
        car->stuntMode = CAR_STUNT_NONE;
        return 0;
    }
    controls = &car->player->controls;
    if (controls->stickX > STICK_STUNT_FULL || controls->stickX < -STICK_STUNT_FULL) {
        axisWeight.x = 1.0f;
        if (car->stuntMode != CAR_STUNT_SPIN) {
            VEC4_WORDS(car->stuntAxis) = VEC4_WORDS(&car->orientation[4]);
            car->stuntMode = CAR_STUNT_SPIN;
        }
        if (car->player->controls.stickX > 0) {
            direction = -1.0f;
        }
    } else if (controls->stickY > STICK_STUNT_FULL || controls->stickY < -STICK_STUNT_FULL) {
        axisWeight.y = 1.0f;
        if (car->stuntMode != CAR_STUNT_FLIP) {
            VEC4_WORDS(car->stuntAxis) = VEC4_WORDS(&car->orientation[0]);
            car->stuntMode = CAR_STUNT_FLIP;
        }
        if (car->player->controls.stickY > 0) {
            direction = -1.0f;
        }
    } else {
        car->stuntMode = CAR_STUNT_NONE;
    }
    if (ramp > 1.0f) {
        ramp = 1.0f;
    }
    axisSpin = direction;
    switch (car->stuntMode) {
    case CAR_STUNT_NONE:
        axisSpin = direction * noSpin;
        break;
    case CAR_STUNT_SPIN:
        axisSpin = direction * car->config->stunts->spinSpeed;
        break;
    case CAR_STUNT_FLIP:
        axisSpin = direction * -car->config->stunts->flipSpeed;
        break;
    }
    VEC4_F(spin)[0] = car->stuntAxis[0] * axisSpin + VEC4_F(spin)[0];
    VEC4_F(spin)[1] = car->stuntAxis[1] * axisSpin + VEC4_F(spin)[1];
    VEC4_F(spin)[2] = car->stuntAxis[2] * axisSpin + VEC4_F(spin)[2];

    /* The roll buttons roll about the car's forward axis. */
    rollSpin = 0.0f;
    /* From here on direction holds the spin speed limit. */
    direction = 0.5f * (car->config->stunts->spinSpeed + car->config->stunts->rollSpeed);
    if (car->player->controls.rollLeft != 0) {
        rollSpin -= car->config->stunts->rollSpeed;
        axisWeight.z = 1.0f;
    }
    if (car->player->controls.rollRight != 0) {
        rollSpin += car->config->stunts->rollSpeed;
        axisWeight.z = 1.0f;
    }
    VEC4_F(spin)[0] = car->orientation[8] * rollSpin + VEC4_F(spin)[0];
    VEC4_F(spin)[1] = car->orientation[9] * rollSpin + VEC4_F(spin)[1];
    VEC4_F(spin)[2] = car->orientation[10] * rollSpin + VEC4_F(spin)[2];

    /* Score once a frame for each axis being turned about. */
    if (!(car->stateFlags & CAR_FLAG_STUNT_SCORED)) {
        CarStuntConfig *st = car->config->stunts;
        car->stuntScore = car->stuntScore +
            (g_fDeltaTimeSec * (st->flipSpeed * (axisWeight.x * st->spinPoints)) +
             g_fDeltaTimeSec * (st->spinSpeed * (axisWeight.y * st->flipPoints)) +
             g_fDeltaTimeSec * (st->rollSpeed * (axisWeight.z * st->rollPoints)));
        car->stateFlags |= CAR_FLAG_STUNT_SCORED;
    }

    spinAxis = spin;
    spinSpeed = MagnitudeVector(VEC4_F(spinAxis));
    if (spinSpeed > direction) {
        /* (The game clamps the speed before working out the scale, so scale is always 1.) */
        spinSpeed = direction;
        scale = direction / spinSpeed;
        VEC4_F(spin)[0] *= scale;
        VEC4_F(spin)[1] *= scale;
        VEC4_F(spin)[2] *= scale;
    }
    if (spinSpeed > 1.6f) {
        dt = spinSpeed * dt;
        GenerateQuaternion(&spinAxis, spinQuat, ramp * dt);
        QuaternionMult(spinQuat, car->rotation, newOrient);
        /* Keep the angular momentum in step with the stunt spin. */
        InverseXformVecOrientation(car->orientation, (f32 *)&spin, carSpin);
        localSpin[0] = carSpin[0] / car->inertiaX;
        localSpin[1] = carSpin[1] / car->inertiaY;
        localSpin[2] = carSpin[2] / car->inertiaZ;
        XformVecOrientation(car->orientation, localSpin, car->angularMomentum);
        car->stuntTurn[0] = 3.0f * dt + car->stuntTurn[0];
        VEC4_WORDS(outQuat) = VEC4_WORDS(newOrient);
        if (car->stuntScore > car->config->stunts->minScore) {
            Player *player = car->player;
            sprintf((char *)player->controlState, defaults->scoreFormat, (u32)car->stuntScore);
            car->scoreMessage = (char **)&player->controlState;
        }
        return 1;
    }
    return 0;
}

#pragma readonly_strings on
/* A stunt was failed: shows the fail message, starts the fail slaves, spawns a fail effect
   picked by how much the stunt had scored, and clears the stunt. */
void CarA_StuntFail(PlayerCar *car) {
    CarStuntConfig *stunts;
    f32 minScore;
    f32 maxScore;
    u32 numEffects;
    u32 score;
    u32 effectIndex;
    u32 effectId;
    EffectParams effect __attribute__((aligned(16)));

    stunts = car->config->stunts;
    minScore = stunts->minScore;
    if (car->stuntScore > minScore) {
        numEffects = stunts->failEffectCount;
        maxScore = stunts->maxScore;
        score = (u32)car->stuntScore;
        if (stunts->failMessage != NULL) {
            car->failMessage = stunts->failMessage;
        } else {
            sprintf(stunt_msg_buffer, "Stunt Failed");
            car->failMessage = g_stuntLossString;
        }
        if (car->config->slaveGroupCount > CAR_SLAVES_STUNT_FAIL) {
            MotionState_InitAllSlavesNow(car->motion, &car->config->slaveGroups[CAR_SLAVES_STUNT_FAIL].slaves, CAR_SLAVES_STUNT_FAIL);
        }
        if (numEffects != 0 && (f32)score > minScore) {
            effectIndex = 0;
            if (numEffects > 1) {
                effectIndex = (u32)(((f32)numEffects * (((f32)score - minScore) / (maxScore - minScore))) + 0.5f);
                if (effectIndex >= numEffects) {
                    effectIndex = numEffects - 1;
                }
            }
            effectId = stunts->failEffects[effectIndex];
            effect.id = effectId;
            if (effectId != 0) {
                effect.position = VEC4_WORDS(car->position);
                effect.quaternion = VEC4_WORDS(car->rotation);
                effect.velocity[0] = car->velocity[0];
                effect.velocity[1] = 0.0f;
                effect.velocity[2] = car->velocity[2];
                effect.owner = 0;
                effect.timeScale = 0.0f;
                effect.unk4C = 0.0f;
                effect.angularVelocity = VEC4_WORDS(g_zeroVector);
                ThingManager_DARYL_CreateThing(1, &effect);
            }
        }
    }
    car->stuntScore = 0.0f;
    VEC4_WORDS(car->stuntTurn) = VEC4_WORDS(g_zeroVector);
    car->stateFlags |= CAR_FLAG_STUNT_FAILED;
}

/* Ticks each of a car's weapon slave groups: until its timer reaches SLAVE_WEAPON_IDLE_MS a
   group keeps its slaves alive. */
void CarA_SlaveWeaponHeartbeat(void *carArg) {
    u8 *slot;       /* the car, moved on 4 bytes per group, so slot's timer [0] is the group's */
    s32 groupOffset;
    PlayerCar *car;
    u32 i;

    groupOffset = 0;
    car = carArg;
    slot = (u8 *)car;
    for (i = 0; i < car->config->slaveWeaponCount; i++) {
        s32 timer = ((PlayerCar *)slot)->slaveWeaponTimers[0];
        if (timer < SLAVE_WEAPON_IDLE_MS) {
            MotionState_InitSlavesTimed(car->motion,
                (u8 *)&((SlaveWeapon *)(car->config->slaveWeapons + groupOffset))->slaves,
                (i + SLAVE_WEAPON_GROUP_BASE) & 0xFF, timer);
            ThingManagerList_RemoveReleasedThings(car->slaves);
            ((PlayerCar *)slot)->slaveWeaponTimers[0] += g_iDeltaTimeMS[0];
        }
        slot += sizeof(s32);
        groupOffset += sizeof(SlaveWeapon);
    }
}

/* Stops a weapon slave group and releases its slaves. */
void CarA_SlaveWeaponStop(PlayerCar *car, s32 slot) {
    car->slaveWeaponTimers[slot] = SLAVE_WEAPON_IDLE_MS + 1;
    MotionState_ReleaseSlavesByType(car->motion, slot + SLAVE_WEAPON_GROUP_BASE);
    ThingManagerList_RemoveReleasedThings(car->slaves);
}

/* CarA_PreMove_Control_HW's brake mode */
#define BRAKE_NONE  0
#define BRAKE_PEDAL 1   /* braking: brake lights on */
#define BRAKE_DRAG  2   /* engine braking / coasting */

/* Changes down a gear (keeping the wheel speed) and spawns one of the car's shift effects.
   A macro: as an inline function it compiles differently. */
#define CAR_SHIFT_DOWN(car)                                                                          \
    do {                                                                                             \
        (car)->gear--;                                                                               \
        (car)->engineSpeed = (car)->wheelSpin / (car)->config->gears[(car)->gear].ratio;             \
        if ((car)->config->shiftEffectCount != 0) {                                                  \
            u32 id = (car)->config->shiftEffects[RandomAdd_s32(0, (car)->config->shiftEffectCount)]; \
            if (id != 0) {                                                                           \
                EffectParams p __attribute__((aligned(16)));                                         \
                p.id = id;                                                                           \
                p.position = VEC4_WORDS((car)->position);                                            \
                p.quaternion = VEC4_WORDS((car)->rotation);                                          \
                VEC4_WORDS(p.velocity) = VEC4_WORDS((car)->velocity);                                \
                p.owner = 0;                                                                         \
                p.timeScale = 0.0f;                                                                  \
                p.unk4C = 0.0f;                                                                      \
                p.angularVelocity = VEC4_WORDS(g_zeroVector);                                        \
                ThingManager_DARYL_CreateThing(1, &p);                                               \
            }                                                                                        \
        }                                                                                            \
    } while (0)

/* Pre-move car control: turns the throttle and brake into wheel and engine speed through the
   gearbox (driving, braking, reversing, coasting), with shift effects and brake lights, and
   turns the front wheels towards the stick. */
s32 CarA_PreMove_Control_HW(void *thing) {
    PlayerCar *car;
    u8 brakeMode;
    u8 accelerate;
    u8 reverse;
    f32 force;
    f32 scale;
    PlayerControls *controls;
    PlayerCarConfig *config;

    brakeMode = BRAKE_NONE;
    accelerate = 0;
    reverse = 0;
    controls = &((PlayerCar *)thing)->player->controls;
    car = thing;
    config = car->config;
    force = -config->brakes->brakeForce;
    if (controls->boost) car->stateFlags |= CAR_FLAG_BOOST_HELD;
    else car->stateFlags &= ~CAR_FLAG_BOOST_HELD;
    if (!CarA_CanDoFreeStyleStunts(car)) {
        controls = &car->player->controls;
        {
        u8 throttle = controls->throttle;
        if (throttle) {
            if (!controls->brake && car->wheelSpin > -2.0f) {
                if (((car->stateFlags & CAR_FLAG_BOOSTING) && car->engineSpeed >= car->config->redline * car->config->boostScale) ||
                    (!(car->stateFlags & CAR_FLAG_BOOSTING) && car->engineSpeed >= car->config->redline)) {
                    /* At the redline: the engine just drags. */
                    car->wheelSpin += (-0.1f * car->wheelSpin) * g_fDeltaTimeSec;
                    car->engineSpeed = car->wheelSpin / car->config->gears[car->gear].ratio;
                    if (car->engineSpeed < car->config->shiftDownSpeed && car->gear > 1) {
                        car->gear--;
                        car->engineSpeed = car->wheelSpin / car->config->gears[car->gear].ratio;
                    }
                    brakeMode = BRAKE_DRAG;
                    force = 255.0f * (0.2f * -car->config->brakes->coastDrag);
                } else accelerate = 1;
            } else {
                /* Throttle while rolling backwards brakes. */
                car->reverseHoldTime = 0;
                brakeMode = BRAKE_PEDAL;
                force = -(f32)car->player->controls.throttle * car->config->brakes->reverseBrakeForce;
            }
        } else if (controls->brake) {
            if (!throttle && car->wheelSpin < 1.0f) {
                /* Holding the brake at a standstill starts reversing. */
                car->reverseHoldTime += g_iDeltaTimeMS[0];
                if (car->reverseHoldTime > car->config->camera->reverseDelay) {
                    reverse = 1;
                    car->stateFlags |= CAR_FLAG_REVERSING;
                } else brakeMode = BRAKE_PEDAL;
            } else {
                car->reverseHoldTime = 0;
                brakeMode = BRAKE_PEDAL;
                force = -(f32)car->player->controls.brake * car->config->brakes->brakeForce;
            }
        } else {
            /* Coasting. */
            scale = 0.05f * car->wheelSpin;
            car->wheelSpin += (-0.1f * car->wheelSpin) * g_fDeltaTimeSec;
            car->engineSpeed = car->wheelSpin / car->config->gears[car->gear].ratio;
            if (car->engineSpeed < car->config->shiftDownSpeed && car->gear > 1) {
                CAR_SHIFT_DOWN(car);
            }
            brakeMode = BRAKE_DRAG;
            force = 255.0f * (0.5f * -car->config->brakes->coastDrag);
            if (car->wheelSpin < 20.0f) {
                if (scale < 0.1f) scale = 0.1f;
                force *= scale;
            }
        }
    }
    }
    g_pSourcePlayer = car->player;
    if (reverse) {
        f32 torque = -(0.5f * CarA_Transmission_GetTorqueAtWheels(car));
        f32 accel = torque * (f32)car->player->controls.brake;
        car->engineSpeed += accel * g_fDeltaTimeSec;
        if (car->engineSpeed < -car->config->shiftUpSpeed) car->engineSpeed = -car->config->shiftUpSpeed;
        if (car->engineSpeed < car->config->shiftDownSpeed && car->gear > 1) {
            CAR_SHIFT_DOWN(car);
        }
        car->wheelSpin = car->engineSpeed * car->config->gears[car->gear].ratio;
    } else if (accelerate) {
        f32 torque = 0.5f * CarA_Transmission_GetTorqueAtWheels(car);
        f32 accel;
        if (!(car->stateFlags & CAR_FLAG_BOOSTING)) {
            if (car->engineSpeed >= car->config->redline) accel = 0.0f;
            else accel = torque * (f32)car->player->controls.throttle;
        } else accel = torque * (f32)car->player->controls.throttle;
        if (car->player->controls.boost && car->engineSpeed < 1000.0f) {
            /* Boost from (nearly) a standstill: rev the engine right up. */
            if (car->engineSpeed < -1000.0f) car->boostLevel = 1.0f;
            else car->boostLevel = 0.0f;
            car->engineSpeed = 6000.0f;
        } else {
            car->engineSpeed += accel * g_fDeltaTimeSec;
            if (car->engineSpeed < 0.0f) car->engineSpeed *= -1.0f;
        }
        if (car->player->controls.boost && car->boostLevel < 0.5f) car->boostLevel = 0.2f;
        if (car->engineSpeed > car->config->shiftUpSpeed && car->gear < car->config->gearCount - 1) {
            car->gear++;
            car->engineSpeed = car->wheelSpin / car->config->gears[car->gear].ratio;
        }
        car->wheelSpin = car->engineSpeed * car->config->gears[car->gear].ratio;
        if (car->stateFlags & CAR_FLAG_BOOSTING) {
            if (car->wheelSpin > car->config->camera->topSpeed * car->config->boostScale)
                car->wheelSpin = car->config->camera->topSpeed * car->config->boostScale;
        } else {
            f32 max = car->config->camera->topSpeed;
            if (car->wheelSpin > max) car->wheelSpin = max;
        }
    }
    if (brakeMode) {
        /* Brake towards a standstill from either direction. */
        if (car->wheelSpin > 0.0f) {
            car->wheelSpin += force * g_fDeltaTimeSec;
            if (car->wheelSpin < 0.0f) car->wheelSpin = 0.0f;
        } else {
            car->wheelSpin -= force * g_fDeltaTimeSec;
            if (car->wheelSpin > 0.0f) car->wheelSpin = 0.0f;
        }
        car->engineSpeed = car->wheelSpin / car->config->gears[car->gear].ratio;
        if (car->engineSpeed < car->config->shiftDownSpeed && car->gear > 1) {
            CAR_SHIFT_DOWN(car);
        }
        if (car->engineSpeed < -car->config->redline) car->engineSpeed = -car->config->redline;
        if (!(car->stateFlags & CAR_FLAG_BRAKE_LIGHTS) && brakeMode == BRAKE_PEDAL) {
            car->stateFlags |= CAR_FLAG_BRAKE_LIGHTS;
            if (car->config->slaveGroupCount >= CAR_SLAVES_BRAKE)
                MotionState_InitAllSlavesNow(car->motion, &car->config->slaveGroups[CAR_SLAVES_BRAKE].slaves, CAR_SLAVES_BRAKE);
        } else if (brakeMode == BRAKE_DRAG && (car->stateFlags & CAR_FLAG_BRAKE_LIGHTS)) {
            car->stateFlags &= ~CAR_FLAG_BRAKE_LIGHTS;
            MotionState_ReleaseSlavesByType(car->motion, CAR_SLAVES_BRAKE);
        }
    } else if (car->stateFlags & CAR_FLAG_BRAKE_LIGHTS) {
        car->stateFlags &= ~CAR_FLAG_BRAKE_LIGHTS;
        MotionState_ReleaseSlavesByType(car->motion, CAR_SLAVES_BRAKE);
    }

    /* Steering: no steering while stunting, half while weapon slave group 1 is going. */
    {
        f32 angle;
        scale = ((PlayerCar *)thing)->config->camera->steerSpeed;
        angle = DEG_TO_RAD * (MAX_STEER_DEGREES * -((f32)car->player->controls.stickX / 128.0f));
        if (CarA_CanDoFreeStyleStunts(car)) angle = 0.0f;
        if (car->slaveWeaponTimers[1] < SLAVE_WEAPON_IDLE_MS) angle *= 0.5f;
        if (car->steerAngle < angle) {
            car->steerAngle += scale * g_fDeltaTimeSec;
            if (car->steerAngle > angle) car->steerAngle = angle;
        } else {
            car->steerAngle -= scale * g_fDeltaTimeSec;
            if (car->steerAngle < angle) car->steerAngle = angle;
        }
    }
    g_pSourcePlayer = NULL;
    return 1;
}
