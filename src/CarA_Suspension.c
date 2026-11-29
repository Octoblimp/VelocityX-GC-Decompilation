/* Suspension: car air control, stunt scoring and suspension forces (CarA; Drone has its own copy). */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "player.h"
#include "collision.h"

#pragma use_lmw_stmw on

/* What ThingManager_DARYL_CreateThing(1, ...) makes an effect from. */
typedef struct ThingParams {
    u32 pos[4];
    u32 rot[4];     /* 0x10: quaternion */
    u32 vel[4];
    u32 zero[4];
    u32 id;         /* 0x40: the sequence */
    s32 player;     /* 0x44: player it belongs to, 0 = none */
    f32 timeScale;  /* 0x48: see EventSeq.timeScale */
    f32 unk4C;
} ThingParams;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

#define AIRBORNE_SLAVES_RELEASE_MS 300  /* air time after which landing ends the stunt slaves */
#define EFFECT_INTERVAL_MS         50   /* ms between slide effects */
#define MAX_SPIN_EFFECT_MS         200

extern Player *g_pSourcePlayer;
extern u32 g_iDeltaTimeMS;
extern u32 g_pNoRayCollideThing;
extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];
extern f32 lbl_803C7D40;
extern f32 g_frictionTable[9][10];

void Wheel_StopCarAirborne(s32);
void ProjectVectorToNormal(void *, void *);
f32 MagnitudeVector();
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
f32 _fabs(f32);
f32 RandomAdd(f32, f32);
s8 Player_IsHuman(void *);
int sprintf(void *, void *, ...);
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void GetComponentOfVector(f32 *, f32 *);
void XformVec(void *, void *, void *);
void MotionState_InitAllSlavesNow(void *, void *, s32);
u32 ThingManagerList_GetByType(void *, s32);
f32 Gfx_GetMinCameraDistSquared(void *);
s32 ViewManager_GetViewFormat(void);
f32 PSVECSquareMag(f32 *a);
void *ThingManager_DARYL_CreateThing(s32, void *);
void MotionState_ReleaseSlavesByType(void *, u8);

void SoundSource_Set(s32 sourceIndex, s32 prop, void *value);
s32 CarA_DoFreeStyleStunts(PlayerCar *car);
void CarA_ProcessForce(PlayerCar *car, s32 point, f32 *forceDirection, f32 forceMagnitude);

/* Literals and strings from the original pools. */
extern char stunt_msg_buffer_second[];
extern char g_stuntMessageLocalString[4];
extern f32 lbl_803C7D44;
extern u32 g_iLastDeltaTimeMS;
/* 0.0167f, -1.0f, 3.0f, 62500.0f, and the 1.0f/0.0f above: as literals CarA_ComputeSuspensionForces allocates registers differently */
extern f32 lbl_803C7DAC, lbl_803C7DBC;
extern f32 lbl_803C7D78;
extern f32 lbl_803C7DD4;
/* .rodata image of a local vector initialiser, copied where it is used; an initialised local moves the copy (codegen differs) */
extern Vec4Words lbl_800CC72C,lbl_800CC73C;

/* Returns the damping multiplier for `rate` over `elapsed` ticks, by looking up
   g_frictionTable[rate][..] in steps of 10 ticks; rates above 8 are split into
   chunks of 8 and the results multiplied together. */
f32 GetDampFactor(u8 rate, u32 elapsed) {
    u8 chunk;
    f32 factor = 1.0f;
    u32 remaining = elapsed;

    if (rate <= 8) {
        while (remaining >= 10) {
            factor *= g_frictionTable[rate][9];
            remaining -= 10;
        }
        return factor * g_frictionTable[rate][remaining];
    }
    chunk = rate;
    while (chunk > 8) {
        factor *= GetDampFactor(8, elapsed);
        chunk -= 8;
    }
    return factor * GetDampFactor(chunk, elapsed);
}
/* Returns 1.0 minus the signed alignment of the hit normal with the car's
   direction (direction = +/-1), or 1.0 if the alignment is below zero. */
f32 CarA_GetImpactMultiplier(PlayerCar *car, RayHit *hit, f32 direction) {
    f32 alignment = direction * PSVECDotProduct(car->up, hit->normal);
    if (alignment < lbl_803C7D44) {
        return lbl_803C7D40;
    }
    return lbl_803C7D40 - alignment;
}

/* Per-frame car update helper: applies downforce/stunt-righting torque while airborne, decays the
 * side hop, and on landing resolves the stunt: awards score, picks the stunt message and
 * effect by score tier, charges the weapon rack and nitro, and resets the airtime accumulators. */
void CarA_ComputeSuspensionForces_Aux1(PlayerCar *carArg)
{
    PlayerCar *car;
    CarStuntConfig *stunts;
    u32 score;
    f32 forwardSpeed;
    f32 torque[4] __attribute__((aligned(16)));
    f32 lift[4] __attribute__((aligned(16)));
    CarCameraSetup *setup;
    f32 f;
    f32 oldHop;
    CarBrakeConfig *brakes;
    f32 strength;
    f32 up;

    car = carArg;
    forwardSpeed = PSVECDotProduct(car->forward, car->velocity);
    if (!(car->stateFlags & CAR_FLAG_STUNTING)) {
        /* angular drag */
        f32 t = -car->config->stats->angularDrag;
        car->torque[0] = t * car->angularVelocity[0] + car->torque[0];
        car->torque[1] = t * car->angularVelocity[1] + car->torque[1];
        car->torque[2] = t * car->angularVelocity[2] + car->torque[2];
    }
    if (car->wheelsOnGround == 0) {
        car->airTime += g_iDeltaTimeMS;
        car->landedTime = 0;
        if (!(car->stateFlags & CAR_FLAG_STUNTING) && !(s8)CarA_DoFreeStyleStunts(car) && car->up[1] > 0.3f) {
            /* Not stunting and roughly upright: turn the car's up vector back towards world up. */
            if (car->airTime > car->config->camera->rightingDelay) {
                setup = car->config->camera;
                strength = setup->rightingStrength;
                lift[0] = -car->up[0] * strength;
                up = car->up[1];
                lift[1] = (1.0f - up) * strength;
                lift[2] = -car->up[2] * strength;
                PSVECCrossProduct(car->up, lift, torque);
                car->torque[0] = car->torque[0] + torque[0];
                car->torque[1] = car->torque[1] + torque[1];
                car->torque[2] = car->torque[2] + torque[2];
            }
            /* ...and tip the nose down, harder the longer since the last collision. */
            if (car->airTime > car->config->brakes->airBrakeDelay) {
                brakes = car->config->brakes;
                f = brakes->airBrakePerMS * (f32)car->collisionFreeTime + brakes->airBrakeBase;
                if (f > brakes->airBrakeMax) f = brakes->airBrakeMax;
                f = -f;
                car->torque[0] = f * car->angularVelocity[0] + car->torque[0];
                car->torque[1] = f * car->angularVelocity[1] + car->torque[1];
                car->torque[2] = f * car->angularVelocity[2] + car->torque[2];
            }
        }
            if (!(car->stateFlags & CAR_FLAG_AIRBORNE_FX) && car->config->slaveGroupCount > CAR_SLAVES_AIRBORNE &&
                car->airTime > car->config->camera->rightingDelay) {
                MotionState_InitAllSlavesNow(car->motion, &car->config->slaveGroups[CAR_SLAVES_AIRBORNE].slaves, CAR_SLAVES_AIRBORNE);
                car->stateFlags |= CAR_FLAG_AIRBORNE_FX;
            }
        car->cameraWeight = 0.0f;
    } else {
        if (car->airTime > AIRBORNE_SLAVES_RELEASE_MS) {
            MotionState_ReleaseSlavesByType(car->motion, CAR_SLAVES_STUNT);
            car->stateFlags &= ~CAR_FLAG_STUNTING;
        }
        car->airTime = 0;
    }
    oldHop = car->sideHop;
    f = 20.0f * (car->config->brakes->sideHopDecay * g_fDeltaTimeSec);
    if (oldHop > 0.0f) {
        car->sideHop = oldHop - f;
    } else if (oldHop < 0.0f) {
        car->sideHop = oldHop + f;
    }
    if (oldHop * car->sideHop <= 0.0f) {
        car->sideHop = 0.0f;
    }
    car->stateFlags &= ~CAR_FLAG_HOPPED;

    if (car->wheelsOnGround == car->config->wheelCount) {
        /* All wheels down. */
        car->stateFlags &= ~CAR_FLAG_AIRBORNE_FX;
        MotionState_ReleaseSlavesByType(car->motion,CAR_SLAVES_AIRBORNE);
        if ((car->stateFlags&CAR_FLAG_NOT_SPINNING) && _fabs(car->wheelSpin) < 2.0f &&
            (car->up[1]>0.83f || car->up[1]>0.6f &&
             car->player && (car->stateFlags&CAR_FLAG_BRAKE_LIGHTS) && !car->player->controls.throttle)) {
            /* Nearly stopped on level ground: let it come to rest. */
            car->velocity[0] *= 0.9f;
            car->velocity[1] *= 0.9f;
            car->velocity[2] *= 0.9f;
            GetComponentOfVector(car->groundNormal,car->force);
        }
        if (car->stateFlags&CAR_FLAG_RESYNC_ENGINE) {
            car->wheelSpin=forwardSpeed;
            car->engineSpeed=car->wheelSpin / car->config->gears[car->gear].ratio;
            while (car->engineSpeed < car->config->shiftDownSpeed && car->gear>1) {
                --car->gear;
                car->engineSpeed=car->wheelSpin / car->config->gears[car->gear].ratio;
            }
            car->stateFlags&=~CAR_FLAG_RESYNC_ENGINE;
        }
        if (car->player) {
            g_pSourcePlayer=car->player;
            if ((car->player->controls.buttons&CONTROL_HOP_RIGHT) && forwardSpeed>0.0f && car->sideHop<0.1f) {
                car->sideHop=car->config->brakes->sideHopSpeed*forwardSpeed;
                car->stateFlags|=CAR_FLAG_HOPPED;
                if (car->config->slaveGroupCount>CAR_SLAVES_HOP_RIGHT && forwardSpeed>30.0f) {
                    MotionState_ReleaseSlavesByType(car->motion,CAR_SLAVES_HOP_RIGHT);
                    MotionState_ReleaseSlavesByType(car->motion,CAR_SLAVES_HOP_LEFT);
                    MotionState_InitAllSlavesNow(car->motion,&car->config->slaveGroups[CAR_SLAVES_HOP_RIGHT].slaves,CAR_SLAVES_HOP_RIGHT);
                }
            }
            if ((car->player->controls.buttons&CONTROL_HOP_LEFT) && forwardSpeed>0.0f && car->sideHop>-0.1f) {
                car->sideHop=-car->config->brakes->sideHopSpeed*forwardSpeed;
                car->stateFlags|=CAR_FLAG_HOPPED;
                if (car->config->slaveGroupCount>CAR_SLAVES_HOP_RIGHT && forwardSpeed>30.0f) {
                    MotionState_ReleaseSlavesByType(car->motion,CAR_SLAVES_HOP_RIGHT);
                    MotionState_ReleaseSlavesByType(car->motion,CAR_SLAVES_HOP_LEFT);
                    MotionState_InitAllSlavesNow(car->motion,&car->config->slaveGroups[CAR_SLAVES_HOP_LEFT].slaves,CAR_SLAVES_HOP_LEFT);
                }
            }
            g_pSourcePlayer=0;
        }
        if (car->player && (s8)Player_IsHuman(car->player) &&
            car->stuntScore>car->config->stunts->minScore) {
            /* Landed a stunt worth scoring. */
            u32 effects;
            u32 messages;
            u32 index;
            ThingParams p;
            WeaponRack *rack;
            s32 i;
            score=(u32)car->stuntScore;
            if (car->config->slaveGroupCount>CAR_SLAVES_STUNT_LAND)
                MotionState_InitAllSlavesNow(car->motion,&car->config->slaveGroups[CAR_SLAVES_STUNT_LAND].slaves,CAR_SLAVES_STUNT_LAND);
            MotionState_ReleaseSlavesByType(car->motion,CAR_SLAVES_AIRBORNE);
            stunts=car->config->stunts;
            f=stunts->maxScore-stunts->minScore;
            forwardSpeed=((f32)score-stunts->minScore)/f;   /* now the score's 0-1 tier */
            if (f>0.0f && (f32)score>stunts->minScore) {
                messages=stunts->messageCount;
                effects=stunts->effectCount;
                if (messages) {
                    /* Landing upside down or on its side multiplies the score. */
                    if (car->groundNormal[1]<-0.5f) {
                        sprintf(stunt_msg_buffer_second, "CEILING PLANT!|%d x8", score);
                        car->stuntMessage=g_stuntMessageLocalString;
                        score*=8;
                        car->stuntScore*=8.0f;
                    } else if (car->groundNormal[1]<0.25f) {
                        sprintf(stunt_msg_buffer_second, "Wall Plant|%d x3", score);
                        car->stuntMessage=g_stuntMessageLocalString;
                        score*=3;
                        car->stuntScore*=3.0f;
                    } else {
                        index=0;
                        if (messages>1) {
                            index=(u32)(forwardSpeed*(f32)messages+0.5f);
                            if (index>=messages) index=messages-1;
                        }
                        if (stunts->messages[index]) {
                            sprintf(stunt_msg_buffer_second, "%s%d\n", *stunts->messages[index],score);
                            car->stuntMessage=g_stuntMessageLocalString;
                        }
                    }
                }
                car->player->interfaceDirty=1;
                car->player->primaryScore+=score;
                if (car->player->primaryScore>99999) car->player->primaryScore=99999;
                if (effects) {
                    index=0;
                    if (effects>1) {
                        index=(u32)(forwardSpeed*(f32)effects+0.5f);
                        if (index>=effects) index=effects-1;
                    }
                    p.id=car->config->stunts->effects[index];
                    if (p.id) {
                        *(Vec4Words *)p.pos=*(Vec4Words *)car->position;
                        *(Vec4Words *)p.rot=*(Vec4Words *)car->rotation;
                        ((f32 *)p.vel)[0]=car->velocity[0];
                        ((f32 *)p.vel)[1]=0.0f;
                        ((f32 *)p.vel)[2]=car->velocity[2];
                        p.player=0; p.timeScale=0.0f; p.unk4C=0.0f;
                        *(Vec4Words *)p.zero=*(Vec4Words *)g_zeroVector;
                        ThingManager_DARYL_CreateThing(1,&p);
                    }
                }
            }
            /* The score also tops up every weapon's ammo and the nitro. */
            rack=(WeaponRack *)ThingManagerList_GetByType(car->slaves,THING_WEAPON_RACK);
            for (i=0;i<WEAPON_RACK_SLOTS;i++) {
                WeaponRackSlot *slot=&rack->slots[i];
                if (slot->weapon) {
                    slot->ammo+=(s16)score;
                    if (slot->ammo>(s16)slot->weapon->info->maxAmmo)
                        slot->ammo=slot->weapon->info->maxAmmo;
                }
            }
            car->nitro+=(s32)((f32)score*car->config->stunts->nitroPerPoint);
            if (car->nitro>CAR_MAX_NITRO) car->nitro=CAR_MAX_NITRO;
            car->stuntScore=0.0f;
        }
        car->stuntTurn[0]=0.0f;
        car->stuntTurn[1]=0.0f;
        car->stuntTurn[2]=0.0f;
        car->cameraWeight=1.0f;
        car->landedTime+=g_iDeltaTimeMS;
        car->stateFlags&=~CAR_FLAG_STUNT_FAILED;
    }
}


#pragma opt_loop_invariants off
#pragma opt_common_subs off
/* Casts a ray down from each wheel hub and applies the spring/damper and tyre forces at the contact,
   spawns the surface's slide/spin/dust effects and skid marks, integrates the engine speed from the
   drive traction, plays the force feedback and rolling sound, and averages the ground normal.
   (The car comes in as void *: typing the parameter changes the register allocation.) */
void CarA_ComputeSuspensionForces(void *carArg, void *unused1, f32 unused2, f32 unused3) {
    PlayerCar *car;
    Vec4Words *zero;
    u32 off;
    u8 *state;
    Vec4A *normal;
    u32 i;
    u32 fixed;
    SurfaceSound *rollSound;
    CarWheelDef *wheel;
    Player *player;
    PlayerCarConfig *config;
    f32 cE0, cDC, c48;
    f32 friction, speed, force, drive = lbl_803C7D44, traction = drive, side, forward, ratio, inverse;
    f32 bestForce, steerForce, volume;

    Vec4A transformed, total, down, up, right, point, front, origin, slip, velocity, angular, delta, applied, cross,
        lever, arm;
    SurfaceRayHit hit;
    f32 ray, compression, depth, spring, damper, length, scale, grip, steering, longitudinal, offset;
    NodeMatrix *matrix;
    car = carArg;
    fixed = 0;
    PSVECDotProduct(car->forward, car->velocity);
    config = car->config;
    friction = config->brakes->sideForceHeight;
    total = *(Vec4A *)g_zeroVector;
    rollSound = NULL;
    bestForce = lbl_803C7D44;
    steerForce = bestForce;
    volume = bestForce;
    force = 0.083333f * car->config->wheels->gripPerLoad;
    car->wheelsOnGround = 0;
    if (car->player != NULL && Player_IsHuman(car->player)) {
        /* Steering wheel force feedback: centring spring and damper by speed. */
        player = car->player;
        speed = MagnitudeVector(car);
        length = speed / 7.0e1f;
        ratio = lbl_803C7D40 <= length ? lbl_803C7D40 : length;
        length = lbl_803C7D40 - length;
        inverse = lbl_803C7D44 >= length ? lbl_803C7D44 : length;
        forward = _fabs(PSVECDotProduct(car->velocity, car->forward));
        side = _fabs(PSVECDotProduct(car->velocity, car->right));
        Wheel_PlaySpringForce(player->inputPort, 0, (s32)(4.0e1f * ratio), (s32)(4.0e1f * ratio));
        Wheel_PlayDamperForce(player->inputPort, (s32)(1.3e2f * inverse), 255);
        if (!car->player->controls.throttle && !(car->stateFlags & (CAR_FLAG_BOOST_HELD | CAR_FLAG_BRAKE_LIGHTS))) {
            if (side < 2.0f || forward > 1.7f * side) {
                if (speed < 7.0e1f && car->wheelSpin < 7.0e1f)
                    force = lbl_803C7DAC * speed * car->config->wheels->gripPerLoad + force;
                if (force > 1.8f)
                    force = 1.8f;
            }
        }
    }
    if (_fabs(PSVECDotProduct(car->angularVelocity, car->up)) < force)
        car->stateFlags |= CAR_FLAG_NOT_SPINNING;
    else
        car->stateFlags &= ~CAR_FLAG_NOT_SPINNING;
    XformVec(car->right, car->centerOfMass, &transformed);
    config = car->config;
    switch (config->driveType) {
    case CAR_DRIVE_FRONT:
    case CAR_DRIVE_REAR:
        drive = -config->brakes->driveScale;
        break;
    case CAR_DRIVE_NONE:
        break;
    }
    friction = -(lbl_803C7D40 - friction);
    speed = 2.0f;
    normal = &hit.normal;
    zero = (Vec4Words *)g_zeroVector;
    /* state is the car shifted by i wheel states, so WHEEL_STATE is car->wheels[i]. */
    for (i = 0, off = 0, state = (u8 *)car; i < (config = car->config)->wheelCount;
         off += sizeof(CarWheelDef), state += sizeof(CarWheelState), i++) {
#define WHEEL_STATE ((PlayerCar *)state)->wheels[0]
        u32 node;
        wheel = (CarWheelDef *)((u8 *)config->wheels + off);
        node = wheel->boneIndex - wheel->nodeOffset;
        if (wheel->nodeOffset) {
            node *= sizeof(NodeMatrix);
            matrix = car->nodeMatrices;
            *(Vec4Words *)&up = *(Vec4Words *)((NodeMatrix *)((u8 *)matrix + node))->up;
            *(Vec4Words *)&front = *(Vec4Words *)((NodeMatrix *)((u8 *)matrix + node))->forward;
            *(Vec4Words *)&right = *(Vec4Words *)((u8 *)matrix + node);
        } else {
            *(Vec4Words *)&up = *(Vec4Words *)car->up;
            *(Vec4Words *)&front = *(Vec4Words *)car->forward;
            *(Vec4Words *)&right = *(Vec4Words *)car->right;
        }
        down.x = -up.x;
        down.y = -up.y;
        down.z = -up.z;
        *(Vec4Words *)hit.surfaceVelocity = *zero;
        matrix = car->nodeMatrices;
        origin.x = matrix[wheel->boneIndex].position[0] - wheel->radius * down.x;
        origin.y = matrix[wheel->boneIndex].position[1] - wheel->radius * down.y;
        origin.z = matrix[wheel->boneIndex].position[2] - wheel->radius * down.z;
        g_pNoRayCollideThing = (u32)car;
        ray = speed * wheel->radius + wheel->travel;
        {
            s8 collided = RayHitsTerrainAndObjects(&origin, &down, &ray, &hit);
            g_pNoRayCollideThing = 0;
            ((u8 *)&WHEEL_STATE.skidColor)[3] = 0;
            compression = speed * wheel->radius - ray;
            if (collided) {
                depth = wheel->travel + compression;
                car->wheelsOnGround++;
                if (wheel->hasSuspension) {
                    damper = (compression - WHEEL_STATE.compression) / ((f32)g_iLastDeltaTimeMS / 1.0e3f);
                    total.x += hit.normal.x;
                    total.y += hit.normal.y;
                    total.z += hit.normal.z;
                    spring = wheel->springRate * depth;
                    damper *= lbl_803C7D40 * wheel->damping;
                    length = depth + wheel->radius;
                    if (lbl_803C7D40 != car->config->camera->suspensionMode)
                        length = depth;
                    if (spring > bestForce && hit.surface->rollSound) {
                        rollSound = hit.surface->rollSound;
                        bestForce = spring;
                    }
                    matrix = car->nodeMatrices;
                    point.x = down.x * length + matrix[wheel->boneIndex].position[0];
                    point.y = down.y * length + matrix[wheel->boneIndex].position[1];
                    point.z = down.z * length + matrix[wheel->boneIndex].position[2];
                    point.w = lbl_803C7D40;
                    if (wheel->maxDamping != lbl_803C7D44 && spring > lbl_803C7D44 &&
                        damper > wheel->maxDamping)
                        damper = wheel->maxDamping;
                    CarA_ProcessForce(car, (s32)&point, (f32 *)&up, (spring + damper) * PSVECDotProduct(&up, normal));
                    /* Tyre slip: contact velocity minus the wheel roll and the motion of the ground. */
                    PSVECSubtract((s32)&point, (s32)car->position, &delta);
                    PSVECCrossProduct(car->angularVelocity, &delta, &angular);
                    PSVECAdd(car, &angular, &velocity);
                    slip.x = velocity.x - front.x * car->wheelSpin - hit.surfaceVelocity[0];
                    slip.y = velocity.y - front.y * car->wheelSpin - hit.surfaceVelocity[1];
                    slip.z = velocity.z - front.z * car->wheelSpin - hit.surfaceVelocity[2];
                    ProjectVectorToNormal(normal, &slip);
                    *(Vec4Words *)WHEEL_STATE.slip = *(Vec4Words *)&slip;
                    force = MagnitudeVector(&slip);
                    if (force > lbl_803C7D44) {
                        f32 normalY;
                        u32 flags;
                        f32 sq;
                        PSVECDotProduct(&up, normal);
                        grip = wheel->gripPerLoad * spring;
                        if (grip > wheel->maxGrip)
                            grip = wheel->maxGrip;
                        PSVECCrossProduct(&front, normal, &cross);
                        sq = PSVECSquareMag((f32 *)&cross);
                        if (sq != lbl_803C7D44)
                            PSVECNormalize((f32 *)&cross, (f32 *)&cross);
                        scale = 1.1f * (lbl_803C7D40 - 1.8f * PSVECDotProduct(&cross, &up));
                        if (scale < 0.1f)
                            scale = 0.1f;
                        else if (scale > lbl_803C7D40)
                            scale = lbl_803C7D40;
                        if (car->cameraDistance < 10000)
                            scale = lbl_803C7D44;
                        flags = car->stateFlags;
                        if (flags & CAR_FLAG_BOOST_HELD)
                            grip *= lbl_803C7D40 - wheel->boostGripLoss * lbl_803C7D40;
                        scale *= hit.surface->grip * grip;
                        if ((flags & CAR_FLAG_NOT_SPINNING) && scale * g_fDeltaTimeSec > force) {
                            /* The tyre can stop the slip within this frame. */
                            fixed++;
                            scale = lbl_803C7D40 / g_fDeltaTimeSec;
                        } else
                            scale /= force;
                        applied.x = -slip.x * scale;
                        applied.y = -slip.y * scale;
                        applied.z = -slip.z * scale;
                        steering = lbl_803C7D44;
                        player = car->player;
                        if (player)
                            steering = (f32)player->controls.stickX;
                        if (player && player->controls.brake && !player->controls.throttle)
                            longitudinal = lbl_803C7D44;
                        else {
                            /* A driven wheel turns the forward slip into traction, less so while boosting. */
                            f32 dot = PSVECDotProduct(&front, &applied);
                            f32 product = wheel->driveShare * car->boostLevel;
                            longitudinal = dot * (lbl_803C7D40 - product);
                            offset = steering * (-wheel->driveShare * (lbl_803C7D40 - car->boostLevel));
                            applied.x -= front.x * longitudinal;
                            applied.y -= front.y * longitudinal;
                            applied.z -= front.z * longitudinal;
                            applied.x -= right.x * offset;
                            applied.y -= right.y * offset;
                            applied.z -= right.z * offset;
                        }
                        traction += longitudinal;
                        normalY = hit.normal.y;
                        PSVECSubtract((s32)&point, (s32)car->position, &arm);
                        length = PSVECDotProduct(&up, &arm);
                        offset = friction * length;
                        if (car->collisionFreeTime < 500)
                            offset = lbl_803C7DBC * length * normalY;
                        lever.x = up.x * offset + point.x;
                        lever.y = up.y * offset + point.y;
                        lever.z = up.z * offset + point.z;
                        CarA_ProcessForce(car, (s32)&lever, (f32 *)&applied, lbl_803C7D40);
                        if (i == 2 || i == 3)
                            steerForce += PSVECDotProduct(&right, &slip);
                    }
                    if (ViewManager_GetViewFormat() <= 1 && Player_IsHuman(car->player)) {
                        /* Wheel effects, only in one- and two-player views. */
                        if (wheel->makesDust && hit.surface->slideEffect && wheel->driveShare != lbl_803C7D44 &&
                            force > 2.0e1f) {
                            f32 emission, one, z;
                            f32 interval =
                                4.5e2f - lbl_803C7D78 * (force - 2.0e1f) * wheel->driveShare;
                            if (interval < 5.0e1f)
                                interval = 5.0e1f;
                            if (interval > 1.0e3f)
                                interval = 1.0e3f;
                            emission = 0.01f * interval;
                            one = 1.0f;
                            z = 0.0f;
                            WHEEL_STATE.effectTimer += (s16)g_iDeltaTimeMS;
                            while (WHEEL_STATE.effectTimer > EFFECT_INTERVAL_MS) {
                                ThingParams p;
                                p.id = hit.surface->slideEffect;
                                *(Vec4Words *)p.pos = *(Vec4Words *)&point;
                                ((f32 *)p.rot)[3] = one;
                                ((f32 *)p.rot)[0] = z;
                                ((f32 *)p.rot)[1] = z;
                                ((f32 *)p.rot)[2] = z;
                                *(Vec4Words *)p.vel = *(Vec4Words *)car->velocity;
                                p.player = 0;
                                *(Vec4Words *)p.zero = *(Vec4Words *)g_zeroVector;
                                p.timeScale = z;
                                p.unk4C = emission;
                                ThingManager_DARYL_CreateThing(1, &p);
                                WHEEL_STATE.effectTimer -= EFFECT_INTERVAL_MS;
                            }
                        }
                        if (hit.surface->spinEffect && _fabs(car->wheelSpin) > 5.0e1f) {
                            f32 one, z;
                            s32 step;
                            u32 interval =
                                (u32)(hit.surface->spinEffectRate * (5.0e1f / _fabs(car->wheelSpin)) +
                                      force) +
                                10;
                            interval = interval > MAX_SPIN_EFFECT_MS ? MAX_SPIN_EFFECT_MS : interval;
                            one = 1.0f;
                            z = 0.0f;
                            WHEEL_STATE.effectTimer += (s16)g_iDeltaTimeMS;
                            step = (s16)interval;
                            while (WHEEL_STATE.effectTimer > (s32)interval) {
                                ThingParams p;
                                p.id = hit.surface->spinEffect;
                                *(Vec4Words *)p.pos = *(Vec4Words *)&point;
                                ((f32 *)p.rot)[3] = one;
                                ((f32 *)p.rot)[0] = z;
                                ((f32 *)p.rot)[1] = z;
                                ((f32 *)p.rot)[2] = z;
                                *(Vec4Words *)p.vel = *(Vec4Words *)car->velocity;
                                p.player = 0;
                                *(Vec4Words *)p.zero = *(Vec4Words *)g_zeroVector;
                                p.timeScale = z;
                                p.unk4C = z;
                                ThingManager_DARYL_CreateThing(1, &p);
                                WHEEL_STATE.effectTimer -= step;
                            }
                        }
                        if (hit.surface->dustParticle && force > 6.0e1f && spring > 6.0e1f &&
                            Gfx_GetMinCameraDistSquared(car->position) < 4.0e4f) {
                            s32 interval = (s32)((lbl_803C7DD4 / spring) * hit.surface->dustRate);
                            WHEEL_STATE.dustTimer += (s16)g_iDeltaTimeMS;
                            c48 = 0.3f;
                            cDC = 0.001f;
                            cE0 = 1.02f;
                            while (WHEEL_STATE.dustTimer > (u16)interval &&
                                   ParticleManager_CanCreatureParticle(hit.surface->dustParticle)) {
                                Vec4Words a, b;
                                Vec4A v;
                                f32 k;
                                f32 roll = c48 * car->wheelSpin * wheel->driveShare;
                                a = lbl_800CC72C;
                                k = wheel->driveShare * RandomAdd(5.0f, 3.0e1f);
                                b = lbl_800CC73C;
                                v.x = cDC * (up.x * k + (cE0 * car->velocity[0] - front.x * roll));
                                v.y = cDC * (up.y * k + (cE0 * car->velocity[1] - front.y * roll));
                                v.z = cDC * (up.z * k + (cE0 * car->velocity[2] - front.z * roll));
                                CreateParticle((s32)&point, (s32)&v, (s32)&b, (s32)&a, hit.surface->dustParticle,
                                               lbl_803C7D40, lbl_803C7D44);
                                WHEEL_STATE.dustTimer -= interval;
                            }
                        }
                    }
                    if (force > 1.1e2f && car->config->skidTexture && wheel->leavesSkids &&
                        hit.surface->kind != SURFACE_NO_SKIDS) {
                        /* Skid mark: its alpha follows the spring force. */
                        PlayerCarConfig *cfg = car->config;
                        u32 color = *cfg->skidColor;
                        u32 life = cfg->skidLife;
                        u8 alpha = ((u8 *)&color)[3];
                        f32 intensity = 0.025f * spring;
                        if (intensity < 0.03f)
                            intensity = 0.03f;
                        if (intensity > lbl_803C7D40)
                            intensity = lbl_803C7D40;
                        if (hit.surface->kind == SURFACE_OWN_SKIDS) {
                            color = *hit.surface->skidColor;
                            life = hit.surface->skidLife;
                        }
                        if (force > 1.1e2f)
                            volume = 0.23f * intensity + volume;
                        else
                            volume = (0.23f * intensity) * (force / 1.1e2f) + volume;
                        ((u8 *)&color)[3] = (s32)(128.0f * intensity);
                        if (((u8 *)&color)[3] > alpha)
                            ((u8 *)&color)[3] = alpha;
                        if (intensity > 0.01f) {
                            WHEEL_STATE.skidColor = color;
                            WHEEL_STATE.skidLife = life;
                        }
                    }
                }
            } else
                *(Vec4Words *)WHEEL_STATE.slip = *(Vec4Words *)g_zeroVector;
        }
        WHEEL_STATE.compression = compression;
        if (car->config->driveType != CAR_DRIVE_REAR || compression < 0.3f)
            WHEEL_STATE.restCompression = compression;
#undef WHEEL_STATE
    }
    player = car->player;
    if (player && !(player->controls.buttons & CONTROL_BOOST)) {
        car->engineSpeed =
            car->boostLevel * (g_fDeltaTimeSec * (traction * drive)) + car->engineSpeed;
        car->wheelSpin =
            car->engineSpeed * car->config->gears[car->gear].ratio;
        if (car->stateFlags & CAR_FLAG_BOOSTING) {
            config = car->config;
            length = config->camera->topSpeed * config->boostScale;
            if (car->wheelSpin > length)
                car->wheelSpin = length;
        } else {
            length = car->config->camera->topSpeed;
            if (car->wheelSpin > length)
                car->wheelSpin = length;
        }
    }
    if (car->player && Player_IsHuman(car->player)) {
        /* Steering wheel pull from the side slip of the front tyres, and the airborne rumble. */
        player = car->player;
        if (steerForce > lbl_803C7D44) {
            scale = 1.8e2f * (steerForce / 3.0e1f);
            Wheel_PlayConstantForce(player->inputPort, (s32)(1.8e2f <= scale ? 1.8e2f : scale), 270);
        } else {
            scale = 1.8e2f * (-steerForce / 3.0e1f);
            Wheel_PlayConstantForce(player->inputPort, (s32)(1.8e2f <= scale ? 1.8e2f : scale), 90);
        }
        if (lbl_803C7D44 == steerForce) {
            if (!(car->stateFlags & CAR_FLAG_NO_AIR_FORCE))
                Wheel_PlayCarAirborne(player->inputPort);
        } else
            Wheel_StopCarAirborne(player->inputPort);
    }
    player = car->player;
    if (player && !player->controls.throttle && !player->controls.brake && !player->controls.handbrake &&
        _fabs(car->wheelSpin) < lbl_803C7D40 && fixed == car->config->wheelCount &&
        PSVECDotProduct(car->angularVelocity, car->up) < 0.05f) {
        /* No pedals and every tyre holding: park the car (drop sideways velocity and yaw). */
        ProjectVectorToNormal(car->right, car);
        scale = 0.5f * PSVECDotProduct(car->angularMomentum, car->up);
        car->angularMomentum[0] -= scale * car->up[0];
        car->angularMomentum[1] -= scale * car->up[1];
        car->angularMomentum[2] -= scale * car->up[2];
    }
    if ((u32)car->rollSound != 0xFFFFFFFF) {
        if (rollSound) {
            u32 sound = rollSound->sound;
            if (volume > lbl_803C7D40)
                volume = lbl_803C7D40;
            if (rollSound != car->rollSurface) {
                f32 zero = lbl_803C7D44;
                SoundSource_Set(car->rollSound, 0, &zero);
                SoundSource_Set(car->rollSound, 8, &sound);
                car->rollSurface = rollSound;
            } else {
                SoundSource_Set(car->rollSound, 0, &volume);
                SoundSource_Set(car->rollSound, 5, car->position);
                SoundSource_Set(car->rollSound, 6, car);
            }
        } else {
            f32 zero = lbl_803C7D44;
            SoundSource_Set(car->rollSound, 0, &zero);
        }
    }
    if (car->wheelsOnGround == car->config->wheelCount) {
        f32 sq;
        *(Vec4Words *)car->groundNormal = *(Vec4Words *)&total;
        sq = PSVECSquareMag(car->groundNormal);
        if (sq != lbl_803C7D44)
            PSVECNormalize(car->groundNormal, car->groundNormal);
    }
    CarA_ComputeSuspensionForces_Aux1(car);
}
