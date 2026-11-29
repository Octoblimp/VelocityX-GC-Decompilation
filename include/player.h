/* Players and the cars they drive, as code outside the car code sees them. */
#ifndef PLAYER_H
#define PLAYER_H

#include "common.h"

/* A car's type data, from a data pack. */
typedef struct VehicleConfig {
    u8 pad_00[0x30];
    struct VehicleConfigInfo *info; /* 0x30 */
    u8 pad_34[0x5C];
    u32 aiScripts[4];       /* 0x90: default AI script per difficulty */
} VehicleConfig;

typedef struct VehicleConfigInfo {
    u8 pad_00[0x20];
    s32 kind;               /* 0x20 */
} VehicleConfigInfo;

/* A wild card (pick-up weapon) script. */
typedef struct WildCardScript {
    u8 type;                /* 0x00: as ItemDef.type */
    u8 pad_01[0x1F];
    char **name;            /* 0x20 */
    u8 pad_24[0xC];
    struct WildCardInfo {
        struct WeaponRackSlotState *firstState; /* 0x00: the state a new slot starts in */
        u8 pad_04[0xC];
        u32 icon;           /* 0x10: HUD icon */
        u8 pad_14[4];
        u32 hudValue;       /* 0x18 */
        u8 pad_1C[4];
        s32 type;           /* 0x20 */
        u32 ammoPerStep;    /* 0x24 */
        u32 maxAmmo;        /* 0x28 */
        u8 spinType;        /* 0x2C: 1 or 2: a node of its model spins (WildcardState_Heartbeat) */
        u8 spinLimit;       /* 0x2D: how far the node may turn, in steps */
        u16 spinNode;       /* 0x2E */
        u32 aiFireDelay;    /* 0x30: AI cars: ms between shots (scaled by a random AIConfig factor) */
        u8 aiClass;         /* 0x34: AI cars prefer their AIConfig.favouriteClass */
        u8 pad_35[3];
        f32 aiMinRange;     /* 0x38: AI cars fire it between these distances (both 0: any) */
        f32 aiMaxRange;     /* 0x3C */
        f32 aiAngle;        /* 0x40: and within an angle of this direction, */
        f32 aiAngleRangeFar; /* 0x44: shrinking from this at aiMaxRange (both 0: any angle) */
        f32 aiAngleRangeNear; /* 0x48: to this at aiMinRange */
    } *info;                /* 0x30 */
} WildCardScript;

/* One slot of a car's weapon rack. */
typedef struct WeaponRackSlot {
    union {
        u32 active;         /* 0x00 */
        struct WeaponRackSlotState *state; /* 0x00: the slot's current fire state */
    };
    u8 pad_04[0xC];
    u8 *matrices;           /* 0x10: the model's node matrices (0x38 bytes each) */
    u8 pad_14[4];
    struct WeaponRackSlotState *playing; /* 0x18: the state being played */
    u8 mode;                /* 0x1C: WEAPON_SLOT_MODE_* */
    u8 refilled;            /* 0x1D: set when ammo is added; > 1 once ready again */
    u8 pad_1E[2];
    f32 stateTime;          /* 0x20 */
    f32 unk24;              /* 0x24: zeroed when the slot is filled */
    u8 pad_28[0x18];
    s16 ammo;               /* 0x40 */
    u16 slotFlags;          /* 0x42 */
    f32 highlight;          /* 0x44: HUD flash; the rack grows the selected card in with it */
    f32 spinAngle;          /* 0x48: the card's spinning node (WildCardInfo.spinType) */
    WildCardScript *weapon; /* 0x4C: NULL if the slot is empty */
} WeaponRackSlot;           /* 0x50 */

/* A fire state of a weapon rack slot. */
typedef struct WeaponRackSlotState {
    u8 pad_00[0x18];
    f32 fireDelay;          /* 0x18: added to times[0] before the next card can be selected */
    u8 pad_1C[2];
    u8 reloads;             /* 0x1E */
    u8 pad_1F[5];
    f32 *times;             /* 0x24: [1] = the state's length */
    f32 *reloadTime;        /* 0x28 */
} WeaponRackSlotState;

/* The weapon rack a car carries (the slave of type THING_WEAPON_RACK in PlayerCar.slaves). */
#define THING_WEAPON_RACK  8
#define WEAPON_RACK_SLOTS  12
typedef struct WeaponRack {
    u8 pad_00[0x10];
    f32 right[4];           /* 0x10: orientation rows (aimed at the target) */
    f32 up[4];              /* 0x20 */
    f32 forward[4];         /* 0x30 */
    f32 position[4];        /* 0x40: on its car */
    f32 rotation[4];        /* 0x50: the orientation as a quaternion */
    u8 pad_60[0x14];
    u32 flags;              /* 0x74 */
    u8 pad_78[0xA];
    u8 parentNode;          /* 0x82: car node it sits on */
    u8 pad_83[0x11];
    struct Player *player;  /* 0x94 */
    u8 pad_98[0x18];
    WeaponRackSlot slots[WEAPON_RACK_SLOTS]; /* 0xB0 */
    u8 current;             /* 0x470: selected slot */
    u8 pad_471;
    u8 busy;                /* 0x472: no firing while set */
    u8 pad_473[5];
    struct PhysicalObject *target; /* 0x478: what the aimed card points at */
    f32 targetTime;         /* 0x47C */
} WeaponRack;

/* A vehicle a level places; trigger actions name the vehicles they act on by these. */
typedef struct VehiclePlacement {
    f32 position[4];        /* 0x00 */
    f32 angles[3];          /* 0x10: x, y, z (SetOrientation takes them as y, x, z) */
    u8 pad_1C[8];
    VehicleConfig *vehicle; /* 0x24: which car to spawn (its creation parameter) */
    struct PlayerCar *car;  /* 0x28: the car spawned for it, NULL if none */
    s32 mode;               /* 0x2C: initial mode (ActionVehicleChangeMode) */
    u32 vehicleIndex;       /* 0x30: key of its car in WorldInfo.vehiclePack (the drop ship chosen in Armageddon), -1 to pick one */
    u8 aiFlags;             /* 0x34 */
    u8 slot;                /* 0x35: 1-4 a human player's slot, above that an AI car */
    u8 pad_36;
    u8 maxVehicle;          /* 0x37: highest vehicle key an AI car picks from at random */
    f32 aiRange1;           /* 0x38: AI parameters (squared on spawning) */
    f32 aiRange2;           /* 0x3C */
    u32 aiScripts[4];       /* 0x40: AI script per difficulty, 0 for the vehicle's own */
    struct ItemDef *dropItem; /* 0x50: item left behind when the car dies, may be NULL */
    WildCardScript *wildCard; /* 0x54: item an AI car starts with */
    f32 health;             /* 0x58: DD Rescue saves: health left as a fraction of the maximum */
    s8 respawns;            /* 0x5C: 0 = its player is removed instead of respawned */
    u8 dropItemKey;         /* 0x5D: key of dropItem in WorldInfo.wildCardPack, 0xFF none */
    u8 wildCardKey;         /* 0x5E: key of wildCard, 0xFF none */
    u8 alwaysSpawn;         /* 0x5F */
} VehiclePlacement;         /* 0x60 */

/* The car's tuning data (CarA config): only its stats block is read outside the car code. */
typedef struct PlayerCarStats {
    f32 inertiaScale[3];    /* 0x00: per axis */
    u8 pad_0C[4];
    u8 shape;               /* 0x10: collision shape, 0 = box, 1 = convex hull */
    u8 pad_11[3];
    s32 maxHealth;          /* 0x14 */
    s32 armor;              /* 0x18: taken off the damage of every hit */
    u8 pad_1C[4];
    f32 mass;               /* 0x20 */
    f32 gravity;            /* 0x24: downward acceleration (times mass in the force) */
    u8 pad_28[4];
    f32 angularDrag;        /* 0x2C: airborne spin damping */
    s32 surfaceScript;      /* 0x30: surface script the car drives on */
    u8 pad_34[0x10];
    union {
        s32 boxIndex;       /* 0x44: OBox for a box shape */
        f32 (*box)[4];      /* 0x44: ... as data: min, max, then the radius */
    };
    union {
        s32 hullIndex;      /* 0x48: OConvexHull for a hull shape */
        struct CarHull *hull;
    };
} PlayerCarStats;

/* Surface script data: bounciness at 0x18. */
typedef struct SurfaceScriptInfo {
    u8 pad_00[0x18];
    f32 restitution;        /* 0x18 */
} SurfaceScriptInfo;

/* A sound a car plays (engine, idle, tyres). */
typedef struct CarSoundDef {
    u8 fixedVolume;         /* 0x00: 0 = the source gets the falloff range */
    u8 pad_01[0xB];
    f32 pitch;              /* 0x0C */
    u8 pad_10[4];
    u32 sample;             /* 0x14 */
    f32 *range;             /* 0x18: [near, far] falloff distance */
} CarSoundDef;

/* A camera point: how the chase camera follows (Camera_UpdatePosition). */
typedef struct CameraPoint {
    u8 mode;                /* 0x00: 0 = chase, 2 = zoom on the car, 3 = orbit, 4 = on a model node */
    u8 pad01[3];
    void *params;           /* 0x04: the mode's parameters */
    u8 pad08[4];
} CameraPoint;              /* 0xC */

/* A list of camera points the car's chase camera cycles through. */
typedef struct CameraPointList {
    u32 count;
    u32 points;             /* points, 0xC bytes each */
} CameraPointList;

/* The car's handling and camera setup. */
typedef struct CarCameraSetup {
    f32 position[4];        /* 0x00 */
    s32 rightingDelay;      /* 0x10: ms in the air before the car starts righting itself */
    f32 steerSpeed;         /* 0x14: radians per second the front wheels turn */
    u32 reverseDelay;       /* 0x18: ms the brake must be held at a standstill before reversing */
    u8 pad_1C[4];
    f32 rightingStrength;   /* 0x20: torque that turns the car's up vector back up in the air */
    f32 torqueAtIdle;       /* 0x24: the torque curve (a cubic in engine speed) is fitted to these */
    f32 torqueAtRedline;    /* 0x28 */
    f32 torqueSlopeAtIdle;  /* 0x2C */
    f32 torqueSlopeAtRedline; /* 0x30 */
    f32 steerAnimScale;     /* 0x34: steering animation time per radian of steerAngle */
    f32 maxHitSpeed;        /* 0x38: the speed into a hit is clamped to this */
    f32 maxAngularSpeed;    /* 0x3C */
    f32 itemDropImpact;     /* 0x40: a car-car hit harder than this knocks the held item off */
    f32 topSpeed;           /* 0x44: wheel speed limit (scaled by boostScale while boosting) */
    u8 pad_48[0x10];
    f32 downforce;          /* 0x58: contact forces grow by this as the car tips over */
    f32 ramDamage;          /* 0x5C: damage per unit of impulse of a nose-first car hit */
    u8 pad_60[4];
    f32 idlePitch;          /* 0x64: idle sound pitch at standstill */
    f32 idleFadeSpeed;      /* 0x68: the idle sound fades out up to this engine speed */
    f32 suspensionMode;     /* 0x6C: 1.0 = the wheel sits at its rest length below the hub */
    f32 itemMountHeight;    /* 0x70: a held item sits this far above the rack */
    u8 pad_74[0xC];
    CameraPointList lists[2]; /* 0x80: one list per view format (0x88 for split screen) */
} CarCameraSetup;

/* The car's freestyle stunt tuning (CarA_DoFreeStyleStunts, CarA_StuntsGetNewOrientation). */
typedef struct CarStuntConfig {
    f32 spinSpeed;          /* 0x00: radians per second, stick left/right */
    f32 flipSpeed;          /* 0x04: stick up/down */
    f32 rollSpeed;          /* 0x08: roll buttons */
    f32 rampTime;           /* 0x0C: ms in the air before a stunt turns at full speed */
    u8 pad_10[4];
    f32 nitroPerPoint;      /* 0x14: nitro ms earned per stunt point */
    f32 flipPoints;         /* 0x18: score per second, per axis */
    f32 spinPoints;         /* 0x1C */
    u8 pad_20[8];
    s32 thresholdMS;        /* 0x28: airtime and ground time must both exceed this to stunt */
    f32 minScore;           /* 0x2C: a stunt scores (or fails) only above this */
    f32 maxScore;           /* 0x30: picks the last fail effect */
    u32 effectCount;        /* 0x34 */
    u32 *effects;           /* 0x38: landing effect thing ids, worst to best */
    u32 messageCount;       /* 0x3C */
    u32 **messages;         /* 0x40: stunt names, worst to best (each points at its text) */
    u8 pad_44[4];
    char *failMessage;      /* 0x48: NULL for the default "Stunt Failed" */
    u32 failEffectCount;    /* 0x4C */
    u32 *failEffects;       /* 0x50: effect thing ids, worst to best */
    f32 rollPoints;         /* 0x54 */
} CarStuntConfig;

/* The car's braking tuning. */
typedef struct CarBrakeConfig {
    u8 pad_00[4];
    f32 driveScale;         /* 0x04: wheel speed gained per unit of traction */
    u8 pad_08[0xC];
    f32 sideForceHeight;    /* 0x14: how far up the suspension the tyre side forces act (0 = at the contact) */
    f32 brakeForce;         /* 0x18: per unit of brake pedal */
    f32 coastDrag;          /* 0x1C: per unit, with no pedal pressed */
    f32 reverseBrakeForce;  /* 0x20: per unit of throttle while rolling backwards */
    f32 airBrakeBase;       /* 0x24: airborne nose-down torque, base */
    f32 airBrakePerMS;      /* 0x28: ... plus this per ms since the last collision */
    f32 airBrakeMax;        /* 0x2C */
    s32 airBrakeDelay;      /* 0x30: ms in the air before it applies */
    f32 sideHopSpeed;       /* 0x34: side hop speed per unit of forward speed */
    f32 sideHopDecay;       /* 0x38: per second, times 20 */
} CarBrakeConfig;

/* One wheel of the car's tuning (PlayerCarConfig.wheels). */
typedef struct CarWheelDef {
    f32 radius;             /* 0x00 */
    f32 skidWidth;          /* 0x04: skid mark trail parameters, see Trail_AddSegment */
    f32 skidFade;           /* 0x08 */
    f32 travel;             /* 0x0C: suspension travel below the rest point */
    f32 springRate;         /* 0x10 */
    f32 driveShare;         /* 0x14: share of the drive torque (0 = free wheel) */
    f32 gripPerLoad;        /* 0x18: grip per unit of spring force */
    f32 damping;            /* 0x1C */
    f32 maxGrip;            /* 0x20 */
    f32 boostGripLoss;      /* 0x24: grip lost while the boost button is held */
    u8 pad_28[0x10];
    f32 maxDamping;         /* 0x38: 0 = unlimited */
    u8 hasSuspension;       /* 0x3C */
    u8 pad_3D;
    u8 leavesSkids;         /* 0x3E */
    u8 nodeOffset;          /* 0x3F: nonzero: the wheel takes its axes from node boneIndex - nodeOffset */
    u16 boneIndex;          /* 0x40: node of the wheel hub */
    u8 makesDust;           /* 0x42 */
    u8 pad_43[0xD];
} CarWheelDef;              /* 0x50 */

/* One gear of the gearbox: engine speed = wheel speed / ratio. */
typedef struct CarGear {
    f32 ratio;              /* 0x0 */
    CarSoundDef *sound;     /* 0x4: gear 1's is the engine sound */
} CarGear;

/* One weapon slave group of a car: its slave list is the one CarA_SlaveWeaponHeartbeat keeps alive. */
typedef struct SlaveWeapon {
    u32 unk0;
    union {
        u8 slaves[4];       /* 0x4: the slave group MotionState_InitAllSlavesNow spawns from */
        u32 slaveCount;     /* 0x4: ... which starts with its entry count */
    };
    u8 *slaveDefs;          /* 0x8: slaveCount entries */
} SlaveWeapon;

/* PlayerCarConfig.slaveGroups: the slave effects a car shows for each event. */
#define CAR_SLAVES_SPAWN       0   /* started with the car */
#define CAR_SLAVES_BOOST       1   /* nitro flames */
#define CAR_SLAVES_DAMAGE      2   /* smoke and fire by health; entries are CarDamageSlaveDef */
#define CAR_SLAVES_BRAKE       3   /* brake lights */
#define CAR_SLAVES_STUNT       4
#define CAR_SLAVES_HOP_RIGHT   5   /* side hops */
#define CAR_SLAVES_HOP_LEFT    6
#define CAR_SLAVES_STUNT_LAND  7   /* a scored stunt landing */
#define CAR_SLAVES_AIRBORNE    8   /* long in the air */
#define CAR_SLAVES_RECOVERING  9   /* after a hard hit, until boostLevel is back to 1 */
#define CAR_SLAVES_STUNT_FAIL  10

/* One entry of the CAR_SLAVES_DAMAGE group: shown while health is below a threshold. */
typedef struct CarDamageSlaveDef {
    u8 pad_00[0x14];
    f32 healthPercent;      /* 0x14 */
    u8 pad_18[8];
} CarDamageSlaveDef;        /* 0x20 */

/* A body point that pushes the car along -up (PlayerCarConfig.contacts). */
typedef struct CarContactPoint {
    f32 position[4];        /* 0x00: car space */
    u8 alwaysOn;            /* 0x10: 0 = only while a wheel is off the ground and the point touches */
    u8 pad_11[3];
    f32 strength;           /* 0x14 */
    u8 pad_18[0x18];
} CarContactPoint;          /* 0x30 */

typedef struct CarContactList {
    u32 unk0;
    u32 count;              /* 0x4 */
    CarContactPoint *points; /* 0x8 */
} CarContactList;

/* A thing a car carries from the start (a type 0xD slave). */
typedef struct CarAttachmentDef {
    u8 pad_00[0x32];
    u16 node;               /* 0x32 */
    u32 count;              /* 0x34 how many it counts as (interface ICOND_ATTACHMENTS) */
    u8 pad_38[4];
    u32 enabled;            /* 0x3C */
    u8 pad_40[0x10];
} CarAttachmentDef;         /* 0x50 */

/* HUD setup of a car, and the colour it is painted in on the garage screens. */
typedef struct CarHudSetup {
    u8 pad_00[0x10];
    u32 layoutSingle;       /* 0x10: HUD layout with one player */
    u8 pad_14[4];
    u32 layoutTwo;          /* 0x18: two players */
    u32 layoutFour;         /* 0x1C: three or four players */
    u8 pad_20[0x14];
    u8 color[4];            /* 0x34 */
} CarHudSetup;

/* The car's idle sound. */
typedef struct CarIdleSound {
    u32 unk0;
    CarSoundDef *sound;     /* 0x4 */
} CarIdleSound;

/* The car's model and animations (PlayerCarConfig.motion). */
typedef struct CarMotionSetup {
    u8 pad_00[0x10];
    struct MotionDef *model; /* 0x10 */
    void *tracks[3];        /* 0x14: animations layered on by trackTime, may be NULL */
} CarMotionSetup;

/* PlayerCarConfig.driveType */
#define CAR_DRIVE_FRONT 0
#define CAR_DRIVE_REAR  1
#define CAR_DRIVE_NONE  2

typedef struct PlayerCarConfig {
    f32 modelOffset[3];     /* 0x00: shift of the car model when an interface shows it */
    u8 pad_0C[4];
    u8 damagePercent;       /* 0x10: parts come off only below this health percentage */
    u8 driveType;           /* 0x11: CAR_DRIVE_* */
    u8 pad_12[2];
    u16 skidLife;           /* 0x14: skid mark lifetime on plain ground (x16 ms, see Trail_AddSegment) */
    u8 pad_16[2];
    s32 minDamageImpact;    /* 0x18: smaller hits knock no parts off (unless fast) */
    f32 redline;            /* 0x1C: engine speed the throttle stops at */
    f32 shiftUpSpeed;       /* 0x20: engine speed to change up a gear (and reverse limit) */
    f32 shiftDownSpeed;     /* 0x24: engine speed to change down a gear */
    u8 pad_28[8];
    f32 boostScale;         /* 0x30: redline and top speed multiplier while boosting */
    f32 boostTorqueScale;   /* 0x34 */
    u8 pad_38[0x10];
    void *steerAnim;        /* 0x48: animation layered on by steering, may be NULL */
    u8 pad_4C[4];
    u32 skidTexture;        /* 0x50: skid mark trail texture, 0 = the car leaves no skid marks */
    void *overlayGeometry;  /* 0x54: extra geometry drawn with the car, may be NULL */
    u8 pad_58[8];
    CarSoundDef *rollSound; /* 0x60: tyre rolling sound, may be NULL */
    u8 pad_64[8];
    u32 *skidColor;         /* 0x6C: skid mark colour on plain ground */
    u8 pad_70[8];
    struct CarMotionSetup *motion; /* 0x78: what the car's MotionState is started from */
    f32 *unk7C;             /* 0x7C: its first value starts PlayerCar.unk468 */
    CarCameraSetup *camera; /* 0x80 */
    CarHudSetup *hud;       /* 0x84 */
    CarBrakeConfig *brakes; /* 0x88 */
    CarStuntConfig *stunts; /* 0x8C */
    u8 pad_90[0x10];
    PlayerCarStats *stats;  /* 0xA0 */
    CarContactList *contacts; /* 0xA4 */
    u8 pad_A8[8];
    u32 deathEffect;        /* 0xB0: effect thing spawned when an AI car dies, 0 = none */
    u8 pad_B4[0x1C];
    u32 wheelCount;         /* 0xD0 */
    CarWheelDef *wheels;    /* 0xD4 */
    u32 gearCount;          /* 0xD8 */
    CarGear *gears;         /* 0xDC */
    u32 slaveGroupCount;    /* 0xE0 */
    SlaveWeapon *slaveGroups; /* 0xE4: indexed by CAR_SLAVES_* */
    u32 slaveWeaponCount;   /* 0xE8 */
    u8 *slaveWeapons;       /* 0xEC: SlaveWeapon array, 0xC bytes each */
    u32 pickupSlaveCount;   /* 0xF0 */
    SlaveWeapon *pickupSlaves; /* 0xF4: slave groups a pick-up can start (ItemDef.value picks one) */
    u8 pad_F8[8];
    u32 attachmentCount;    /* 0x100 */
    CarAttachmentDef *attachments; /* 0x104 */
    u32 weaponCount;        /* 0x108 */
    WildCardScript **weapons; /* 0x10C: wild cards the car starts with */
    u32 shiftEffectCount;   /* 0x110 */
    u32 *shiftEffects;      /* 0x114: effect thing ids, one picked at random on a down shift */
    u32 hasIdleSound;       /* 0x118 */
    CarIdleSound *idleSound; /* 0x11C: may be NULL */
} PlayerCarConfig;

/* What CarA_GetCameraOrientationInfo fills in for the camera. */
typedef struct CarCameraInfo {
    u8 pad_00[8];
    f32 unk08;              /* 0x08: Thing default 5 */
    f32 unk0C;              /* 0x0C: Thing default 5 */
    f32 unk10;              /* 0x10: Thing default 90 */
    f32 fov;                /* 0x14: degrees */
    u8 pad_18[8];
    union {
        f32 transform[16];  /* 0x20: the camera matrix (Thing: the thing's orientation) */
        struct {
            u8 pad_20[0x10];
            f32 lookDir[4]; /* 0x30 */
        };
    };
    f32 relativePos[4];     /* 0x60: car-relative camera offset */
    f32 shapeOffset[4];     /* 0x70 */
    u32 flags;              /* 0x80 */
    u32 pointAddr;          /* 0x84: the chosen camera point */
    u32 numPoints;          /* 0x88 */
    f32 weight;             /* 0x8C */
} CarCameraInfo;

/* A model node's world matrix: three axis rows, then the position (0x40 bytes). */
typedef struct NodeMatrix {
    f32 right[4];           /* 0x00 */
    f32 up[4];              /* 0x10 */
    f32 forward[4];         /* 0x20 */
    f32 position[4];        /* 0x30 */
} NodeMatrix;

/* Per-wheel state of a car (PlayerCar.wheels), updated by CarA_ComputeSuspensionForces. */
typedef struct CarWheelState {
    f32 angle;              /* 0x00: spin angle */
    s16 dustTimer;          /* 0x04: ms towards the next dust particle */
    s16 effectTimer;        /* 0x06: ms towards the next spray/skid effect */
    s32 skidTrail;          /* 0x08: skid mark trail being laid, -1 for none */
    f32 restCompression;    /* 0x0C: drawn compression */
    f32 compression;        /* 0x10: last frame's, for the damper */
    u32 skidColor;          /* 0x14: RGBA, alpha 0 = no skid mark */
    u32 skidLife;           /* 0x18: lifetime of the skid mark being laid (x16 ms) */
    u8 pad_1C[4];
    f32 slip[4];            /* 0x20: contact patch slip velocity */
} CarWheelState;            /* 0x30 */

/* A player's car (a CarA thing). */
typedef struct PlayerCar {
    f32 velocity[4];        /* 0x000 */
    union {
        f32 orientation[12]; /* 0x010: rotation rows, see SetOrientation */
        struct {
            f32 right[4];   /* 0x010 */
            f32 up[4];      /* 0x020 */
            f32 forward[4]; /* 0x030 */
        };
    };
    f32 position[4];        /* 0x040 */
    f32 rotation[4];        /* 0x050: the orientation as a quaternion */
    u8 pad_060[0x10];
    f32 radius;             /* 0x070: grid bounding radius */
    u32 flags;              /* 0x074 */
    s32 health;             /* 0x078 */
    u8 pad_07C[4];
    u16 gridShape;          /* 0x080: 1 = box, 4 = convex hull */
    u8 pad_082[0xA];
    void *vtable;           /* 0x08C: g_carAVTable for a CarA; slot 3 resets it */
    VehiclePlacement *placement; /* 0x090: where it was spawned */
    struct Player *player;  /* 0x094: the player driving it, NULL if none */
    u8 pad_098[0x10];
    u32 kind;               /* 0x0A8: enum ThingKind */
    u8 pad_0AC[0x14];
    union {
        f32 offset[4];      /* 0x0C0: box offset, see BuildOOBOffset */
        u32 box[60];        /* 0x0C0: the whole oriented box */
    };
    CarWheelState wheels[4]; /* 0x1B0 */
    u8 pad_270[0xC0];
    union {
        u8 motion[0x10];    /* 0x330: MotionState of its slave effects (0x14 bytes, up to nodeMatrices) */
        struct MotionDef *model; /* 0x330: the motion state's model */
    };
    NodeMatrix *nodeMatrices; /* 0x340: the motion state's node matrices */
    u8 slaves[4];           /* 0x344: ThingManagerList of the things it carries */
    u8 pad_348[0xC];
    f32 unk354;             /* 0x354: zeroed on init */
    u8 pad_358[0x18];
    void *hullOffset;       /* 0x370: hull offset, see BuildOConvexHullOffset */
    u32 gibMask;            /* 0x374: parts knocked off (drawn with their damaged geometry) */
    f32 steerAngle;         /* 0x378: front wheel angle, radians (also drives the steering animation) */
    u8 pad_37C[4];
    f32 angularMomentum[4]; /* 0x380 */
    f32 force[4];           /* 0x390: accumulated over the frame */
    f32 torque[4];          /* 0x3A0: accumulated over the frame */
    s32 nearestNavPoint;    /* 0x3B0: -1 until looked up */
    s32 navRefreshTimer;    /* 0x3B4: ms until nearestNavPoint is looked up again */
    u32 wheelsOnGround;     /* 0x3B8: <= 1 clamps angular speed */
    PlayerCarConfig *config; /* 0x3BC */
    union {
        f32 invInertia[16]; /* 0x3C0: inverse body inertia tensor, a diagonal 4x4 matrix */
        struct {
            f32 inertiaX;   /* 0x3C0 */
            u8 pad_3C4[0x10];
            f32 inertiaY;   /* 0x3D4 */
            u8 pad_3D8[0x10];
            f32 inertiaZ;   /* 0x3E8 */
        };
    };
    s32 nitro;              /* 0x400: ms of boost left, up to CAR_MAX_NITRO */
    s32 collisionFreeTime;  /* 0x404: ms since it last hit something */
    u8 pad_408[8];
    f32 angularVelocity[4]; /* 0x410 */
    f32 trackTime[3];       /* 0x420: time of each extra animation track */
    u8 pad_42C[0x14];
    f32 prevVelocity[4];    /* 0x440: last frame's velocity */
    u32 reverseHoldTime;    /* 0x450: ms the brake has been held at a standstill */
    void *rollSurface;      /* 0x454: surface whose rolling sound is playing */
    f32 wheelSpin;          /* 0x458 */
    s32 tipTimer;           /* 0x45C: ms left of a tipping hit; stuckTime grows meanwhile */
    s32 airTime;            /* 0x460: ms in the air, 0 on the ground */
    s32 stuckTime;          /* 0x464: ms spent tipped over, reset once upright */
    f32 unk468;             /* 0x468: from PlayerCarConfig.unk7C */
    union {
        s32 cameraDistance;     /* 0x46C: below 10000 the camera weight is 0 */
        s32 slaveWeaponTimers[8]; /* 0x46C: ms since each weapon slave group fired, 10000 up when idle */
    };
    u32 stateFlags;         /* 0x48C: bit 0x2 = slaves active (cleared when released); 0x40002 blocks stunts */
    u8 comShift;            /* 0x490: CAR_COM_*: where the centre of mass is pushed to right a tipped car */
    u8 stuntMode;           /* 0x491: CAR_STUNT_* */
    u8 pad_492[2];
    char *stuntMessage;     /* 0x494: one-off stunt text to show (a combo or stunt name), NULL for none */
    u32 pickupMessage;      /* 0x498: text of the item last picked up */
    char **scoreMessage;    /* 0x49C: stunt score text to show, NULL for none */
    char *failMessage;      /* 0x4A0: stunt fail text to show */
    s32 bonusPickups;       /* 0x4A4: bonus items collected */
    u8 pad_4A8[8];
    f32 stuntTurn[4];       /* 0x4B0: [0] grows with the stunt rotation; cleared on a fail */
    f32 torqueCurve[4];     /* 0x4C0: cubic coefficients (x^3 first) of torque over engine speed */
    u8 pad_4D0[0x10];
    f32 unk4E0;             /* 0x4E0: the idle sound plays while this is below idleFadeSpeed */
    f32 engineSpeed;        /* 0x4E4 */
    u8 gear;                /* 0x4E8 */
    u8 pad_4E9[7];
    s32 engineSound;        /* 0x4F0: sound sources, -1 if none */
    s32 idleSound;          /* 0x4F4 */
    s32 rollSound;          /* 0x4F8: the tyres */
    f32 boostLevel;         /* 0x4FC: 0 after a hard hit, back to 1 within a second */
    s32 damage;             /* 0x500: damage not yet taken off health (in steps of 30) */
    s32 landedTime;         /* 0x504: ms on the ground since the last landing */
    f32 cameraWeight;       /* 0x508 */
    f32 sideHop;            /* 0x50C: sideways hop speed (along right), decays to 0 */
    f32 stuntAxis[4];       /* 0x510: car axis the stick stunt turns about, fixed at its start */
    f32 centerOfMass[4];    /* 0x520: car space */
    f32 groundNormal[4];    /* 0x530: average normal under the wheels (kept while airborne) */
    f32 boxMin[4];          /* 0x540: collision shape minimum corner */
    s32 boostTimer;         /* 0x550: ms of the boost window, -1 when closed */
    f32 stuntScore;         /* 0x554 */
    u8 pad_558[4];
    s32 routeTimer;         /* 0x55C: ms until navRoute is searched again */
    f32 routeLength;        /* 0x560: path cost of navRoute */
    f32 routeDistance;      /* 0x564: distance left to the route's goal (target arrow) */
    struct NavPoint *navRoute[7]; /* 0x568: nav points on the car's route, NULL-terminated */
    s8 hudSpeedRising;      /* 0x584: HUD speed readout direction, it only turns after 6 frames */
    u8 pad_585[3];
    u32 hudSpeedFrames;     /* 0x588 */
    u32 hudSpeed;           /* 0x58C: the speed shown */
} PlayerCar;

/* Byte offset of PlayerCar.navRoute, for the route walks that step a byte cursor. */
#define CAR_NAV_ROUTE 0x568

/* PlayerCar.comShift */
#define CAR_COM_NONE   0
#define CAR_COM_RIGHT  1   /* stick right while stuck */
#define CAR_COM_LEFT   2
#define CAR_COM_FRONT  3   /* nose against a wall */

#define CAR_MAX_NITRO 30000

/* PlayerCar.stuntMode: what the stick is doing in a freestyle stunt. */
#define CAR_STUNT_NONE  0
#define CAR_STUNT_SPIN  1   /* stick left/right */
#define CAR_STUNT_FLIP  2   /* stick up/down */

/* PlayerCar.stateFlags */
#define CAR_FLAG_STUNTING     0x2       /* a stunt impulse was applied */
#define CAR_FLAG_REVERSING    0x4
#define CAR_FLAG_RESYNC_ENGINE 0x10      /* set the engine speed from the road speed on landing */
#define CAR_FLAG_BRAKE_LIGHTS 0x20
#define CAR_FLAG_HOPPED       0x40      /* a side hop started this frame */
#define CAR_FLAG_NOT_SPINNING 0x100     /* turning slowly about its up axis: the tyres may hold it still */
#define CAR_FLAG_BOOSTING     0x1000
#define CAR_FLAG_RECOVERING_FX 0x4000   /* the CAR_SLAVES_RECOVERING effect is running */
#define CAR_FLAG_BOOST_HELD   0x8000
#define CAR_FLAG_NO_AIR_FORCE 0x10000   /* no force-feedback rumble while airborne */
#define CAR_FLAG_STUNT_SCORED 0x20000   /* the stunt score was added this frame */
#define CAR_FLAG_STUNT_FAILED 0x40000
#define CAR_FLAG_AIRBORNE_FX  0x80000   /* the CAR_SLAVES_AIRBORNE effect is running */
#define CAR_FLAG_NO_STUNTS    (CAR_FLAG_STUNT_FAILED | CAR_FLAG_STUNTING)

/* Saved controller-binding profiles (GameSettings_GetMCP). */
typedef struct ControlProfileSet {
    u8 pad_00[0x3C];
    u32 profileCount;       /* 0x3C */
    u32 ***profiles;        /* 0x40: per-profile pointer to binding data */
} ControlProfileSet;

/* Interface info a car fills in for its player's HUD (Player_RefreshInterface). */
typedef struct PlayerInterfaceInfo {
    u8 pad_00[4];
    u32 interfaceType;      /* 0x04: interface to create, 0 = none */
    u32 offsetX;            /* 0x08: screen offset, integer */
    u32 offsetY;            /* 0x0C */
    u8 pad_10[0xC0];
} PlayerInterfaceInfo;

/* What a player's controller (or AI) asks the car to do this frame. */
typedef struct PlayerControls {
    s8 stickX;              /* 0x00: steering, right is positive */
    s8 stickY;              /* 0x01 */
    u8 pad_02[0xA];
    u32 buttons;            /* 0x0C: CONTROL_* */
    u8 rollLeft;            /* 0x10 */
    u8 nextCard;            /* 0x11: CONTROL_NEXT_CARD */
    u8 throttle;            /* 0x12: 0-255 */
    u8 brake;               /* 0x13: 0-255 */
    u8 handbrake;           /* 0x14 */
    u8 boost;               /* 0x15 */
    u8 pad_16[4];
    u8 rollRight;           /* 0x1A */
    u8 useItem;             /* 0x1B: fires the wild card */
    u8 pad_1C[4];
} PlayerControls;           /* 0x20 */

/* PlayerControls.buttons */
#define CONTROL_HOP_RIGHT  0x1
#define CONTROL_NEXT_CARD  0x2   /* select the next wild card */
#define CONTROL_BOOST      0x4
#define CONTROL_HOP_LEFT   0x400
#define CONTROL_CHANGE_VIEW 0x1000

/* A player (PlayerManager_GetPlayerByIndex). */
typedef struct Player {
    PlayerControls controls; /* 0x00 */
    void *controlReader;    /* 0x20: control reader callback (Player_DefaultControlReader for humans) */
    void (*init)(struct Player *, s32); /* 0x24: player initialization callback */
    void (*update)(struct Player *); /* 0x28: per-frame update callback */
    PlayerCar *car;         /* 0x2C */
    u8 carLost;             /* 0x30: set when its car is destroyed (Player_DetachThingDeath) */
    u8 viewIndex;           /* 0x31: index into the car's camera point list */
    u8 combo;               /* 0x32: CarA_ExecuteCombo command, 0 = none */
    u8 pad_33;
    u32 deadTime;           /* 0x34: ms without a car (respawn after PLAYER_RESPAWN_DELAY) */
    u32 thingKind;          /* 0x38: enum ThingKind of its car or creature */
    VehicleConfig *vehicle; /* 0x3C: AI players: the car they drive */
    char name[0x20];        /* 0x40: player display name */
    u32 playerNumber;       /* 0x60: 1-based slot */
    u32 view;               /* 0x64: 1-based view it is shown in */
    u32 interfaceId;        /* 0x68: the player's interface (InterfaceManager_Create), -1 when none */
    u32 flags;              /* 0x6C: 0x10 = hides the car in some views, 0x80 = always draw, 0x200 = refreshing interface */
    u8 pad_70;
    u8 interfaceDirty;      /* 0x71: set when the interface has been recreated */
    u8 pad_72[6];
    u32 secondaryScore;     /* 0x78 */
    u32 primaryScore;       /* 0x7C */
    u8 pad_80[0xC];
    s32 damageDealt;        /* 0x8C: damage done by its projectiles */
    u8 pad_90[4];
    u16 creatureCounts[8];  /* 0x94: DD Rescue: creatures per CreatureType.kind (see Pod_Move) */
    u8 creaturesChanged;    /* 0xA4 */
    u8 pad_A5[3];
    VehiclePlacement *placement; /* 0xA8: the vehicle placement it starts from */
    s16 lastNavPoint;       /* 0xAC: where its car died (online variants), -1 = none */
    s16 nextNavId;          /* 0xAE: the route point after it, faced on respawning */
    struct Player *next;    /* 0xB0: next player in active/free list */
    struct Player *prev;    /* 0xB4: previous player in active/free list */
    u8 keyMap[14];          /* 0xB8: input key per control slot, 0xFF = unbound */
    u8 stickMode;           /* 0xC6: what the main stick drives */
    u8 cStickMode;          /* 0xC7: what the C stick drives */
    s32 inputPort;          /* 0xC8: controller/force-feedback port */
    u8 pad_CC[4];
    f32 *aiConfig;          /* 0xD0: AI players: their tuning, [0] scales the HUD health */
    u8 pad_D4[0x40];
    u8 *controlState;       /* 0x114: points at the human control state at 0x118 */
} Player;

#define PLAYER_CREATURE_COUNTS 0x94 /* offsetof(Player, creatureCounts) */

/* Player.flags */
#define PLAYER_FLAG_NO_CONTROL      0x1   /* controls taken away (ActionVehicleChangeControl) */
#define PLAYER_FLAG_HAS_INTERFACE   0x10  /* gets a HUD interface from its car */
#define PLAYER_FLAG_CHEATS          0x20  /* the cheat code has been entered */
#define PLAYER_FLAG_REFRESHING      0x200 /* recreating the interface */

/* Player.deadTime: ms without a car before it may respawn. */
#define PLAYER_RESPAWN_DELAY 2000

/* The player manager (g_playerManager): a fixed pool of player slots, each on either the
   active list or the free list. */
typedef struct PlayerManager {
    u8 humans[4][0x158];    /* 0x0000: PlayerHuman */
    u8 aiCars[4][0x670];    /* 0x0560: AI_Car */
    u8 aiCreatures[1][0x100]; /* 0x1F20: AI_Creature */
    u8 players[1][0xB8];    /* 0x2020: plain Player */
    Player *activeList;     /* 0x20D8 */
    Player *freeList;       /* 0x20DC */
} PlayerManager;            /* 0x20E0 */

/* AIPlayerParams.kind */
#define AI_KIND_CAR      0
#define AI_KIND_CREATURE 1

/* What PlayerManager_NewAIPlayer starts an AI player with. */
typedef struct AIPlayerParams {
    u32 script;             /* 0x0: AI script (cars: their AIConfig; creatures: place in the ring) */
    f32 range1;             /* 0x4 */
    f32 range2;             /* 0x8: cars: AICarDriver.engageRadius */
    u8 flags;               /* 0xC: cars: nonzero starts the car active (state 1, else 3) */
    u8 kind;                /* 0xD: AI_KIND_* */
} AIPlayerParams;

#endif

