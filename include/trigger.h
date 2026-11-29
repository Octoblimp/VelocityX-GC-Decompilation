#ifndef TRIGGER_H
#define TRIGGER_H

/* Trigger/Action/Condition (TAC) system: triggers are kept in per-type lists. */

#include "dolphin/types.h"

/* Trigger types: index into pTriggerFuncArray, m_Triggers.byType and TriggerStats.byType. */
enum TriggerType {
    TRIGGER_TRUE = 0,
    TRIGGER_AIRBOX_ENTERED = 1,
    TRIGGER_AIRBOX_EXITED = 2,
    TRIGGER_AIRBOX_STOP_IN = 3,
    TRIGGER_DESTRUCTIBLE_KILLED = 4,
    TRIGGER_CREATURE_KILLED = 5,
    TRIGGER_ITEM_PICKUP = 6,
    TRIGGER_INTERFACE_END = 7,
    TRIGGER_LEVEL_START = 8,
    TRIGGER_TIMER_VALUE = 9,
    TRIGGER_MOVEABLE_END = 10,
    TRIGGER_VARIABLE_VALUE = 11,
    TRIGGER_VEHICLE_KILLED = 12,
    TRIGGER_P2P_ACTIVATED = 13,
    TRIGGER_CREATURE_DROPPED_OFF = 14,
    TRIGGER_INTERFACE_PACK_END = 15,
    TRIGGER_VEHICLE_DAMAGE = 16,
    TRIGGER_PLAYER_VEHICLE_GEAR = 17,
    TRIGGER_PLAYER_VEHICLE_IN_AIR = 18,
    TRIGGER_ITEM_VOLUME_ENTERED = 19,
    TRIGGER_CODE_VARIABLE_VALUE = 20,
    TRIGGER_CREATURE_PICKED_UP = 21,
    TRIGGER_GAME_ROUNDS_COMPLETE = 22,
    TRIGGER_GAME_ROUND_X_COMPLETE = 23,
    TRIGGER_ITEM_DROPPED = 24,
    TRIGGER_MOVABLE_VOLUME_ENTERED = 25,
    TRIGGER_SOUND_SEQ_QUEUE_END = 26,
    TRIGGER_CREATURE_VOLUME_ENTERED = 27,
    TRIGGER_TYPE_COUNT = 28
};

typedef struct TriggerCheckEntry {
    u32 type;
    u32 arg;
    u8 pad_08[0x2C - 0x08];
} TriggerCheckEntry; /* 0x2C */

typedef struct TriggerCondition {
    u8 pad_00[0x1C];
    u32 unk1C;    /* 0x1C */
    u8 pad_20[0x24 - 0x20];
    u32 item;     /* 0x24 */
    u32 targetId; /* 0x28: id of the thing/vehicle/creature the condition refers to */
} TriggerCondition;

/* A trigger: when its type's check (pTriggerFuncArray[type]) and its conditions hold, its actions are queued. */
typedef struct Trigger {
    s32 type;                      /* 0x00: TRIGGER_* type */
    u32 *params;                   /* 0x04: type parameters (some types: [count, ids..., count, ids...]) */
    u8 pad_08[4];
    TriggerCheckEntry *conditions; /* 0x0C */
    u32 conditionCount;            /* 0x10 */
    s32 actions;                   /* 0x14: array of 0x18-byte actions */
    s32 altActions;                /* 0x18 */
    u32 actionCount;               /* 0x1C */
    u32 altActionCount;            /* 0x20 */
    u32 state;                     /* 0x24: TRIGGER_STATE_* bits */
    u8 conditionType;              /* 0x28 */
} Trigger;

typedef struct TriggerTypeStats {
    u32 count;    /* 0x00: triggers in the list */
    u32 capacity; /* 0x04 */
    s8 paused;    /* 0x08 */
    s8 unk09;     /* 0x09: 1 for every type but TRIGGER_CODE_VARIABLE_VALUE; unused */
} TriggerTypeStats; /* 0x0C */

typedef struct TriggerList {
    Trigger **byType[TRIGGER_TYPE_COUNT];
} TriggerList; /* 0x70 */

typedef struct TriggerStatsData {
    TriggerTypeStats byType[TRIGGER_TYPE_COUNT];
} TriggerStatsData; /* 0x150 */



#endif
