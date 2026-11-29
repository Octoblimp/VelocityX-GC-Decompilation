/* Triggers: the trigger table of the trigger/action system and the game-event triggers. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "physical_object.h"
#include "player.h"
#include "trigger.h"

void Trigger_Create(void);
s32 Trigger_ReleaseTrigger(u8 *trigger);
u32 GameSettings_GetCodeVariable();
/* obj[10] of a value operand is the thing it reads (hit points, or its driver's score / creature counts). */
#define OPERAND_THING(obj) ((PhysicalObject *)(obj)[10])
#define OPERAND_PLAYER(obj) ((Player *)OPERAND_THING(obj)->player)
static inline f32 TriggerReadValue(s32 type, u32 *obj)
{
    u8 *p;
    u16 idx;

    switch (type) {
    case 1:
        if (obj[10] != 0) {
            return (f32) OPERAND_THING(obj)->hitPoints;
        }
        break;
    case 2:
        if (obj[10] != 0) {
            return (f32) OPERAND_PLAYER(obj)->primaryScore;
        }
        break;
    case 3:
    case 4:
        break;
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B:
        idx = (u16) type - 0x14;
        if (obj[10] != 0 && (p = (u8 *)OPERAND_THING(obj)->player) != NULL) {
            return (f32) (u32) ((Player *)p)->creatureCounts[idx];
        }
        break;
    default:
        return (f32) GameSettings_GetCodeVariable(type, obj);
    }
    return 0.0f;
}
static inline f32 TriggerReadValueSingle(s32 type, u32 *obj)
{
    u8 *p;
    u16 idx;

    switch (type) {
    case 1:
        if (obj[10] != 0) {
            return (f32) OPERAND_THING(obj)->hitPoints;
        }
        break;
    case 2:
        if (obj[10] != 0) {
            return (f32) OPERAND_PLAYER(obj)->primaryScore;
        }
        break;
    case 3:
    case 4:
        break;
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B:
        idx = (u16) type - 0x14;
        if (obj[10] != 0 && (p = (u8 *)OPERAND_THING(obj)->player) != NULL) {
            return (f32) (u32) *(u16 *) ((u8 *)((Player *)p)->creatureCounts + idx * 2); /* byte form: indexing orders the adds differently */
        }
        break;
    default:
        return (f32) GameSettings_GetCodeVariable(type, obj);
    }
    return 0.0f;
}
#define TRIGGER_COMPARE(op, a, b)          \
    switch (op) {                          \
    case 0x15:                             \
        if ((a) > (b)) {                   \
            return 1;                      \
        }                                  \
        break;                             \
    case 0x14:                             \
        if ((a) < (b)) {                   \
            return 1;                      \
        }                                  \
        break;                             \
    case 0x16:                             \
        if ((a) == (b)) {                  \
            return 1;                      \
        }                                  \
        break;                             \
    case 0x2F:                             \
        if ((a) >= (b)) {                  \
            return 1;                      \
        }                                  \
        break;                             \
    case 0x30:                             \
        if ((a) <= (b)) {                  \
            return 1;                      \
        }                                  \
        break;                             \
    }
int sprintf(void *, void *, ...);
void Trigger_DestructibleKilled();
typedef struct TriggerObjectRef {
    u8 pad_00[0x2C];
    void *object;
} TriggerObjectRef;
typedef struct DestructibleObject {
    u8 pad_00[0x74];
    u32 flags;
} DestructibleObject;
static TriggerStatsData TriggerStats;
static inline u32 Trigger_MaxForType(s32 type) {
    return TriggerStats.byType[type].capacity;
}
void Trigger_Destroy(void);
extern u32 Allocate(s32, s32, void *);
void Trigger_PauseTACSystem(s8 paused);
u8 Trigger_IsTACSystemPaused(void);
void Deallocate(void *);
f32 GetCodeVariable(void **, u32);
void SetCodeVariable(void **, u32, f32);
void Trigger_ItemPickedUp(u32, u32);
void GameSettings_SetCodeVariable();
void Trigger_InterfaceEnd(void *);
void Trigger_SoundSequenceQueueEmptied(void);
s32 SoundSequence_GetTotalElementsInQueue(void);
static s32 TriggerCheckConditions(u8 mode, u32 count, TriggerCheckEntry *entries);

/* Display names of the trigger types, used in the "trigger table full" message. */
static char *triggerLabelsArray[TRIGGER_TYPE_COUNT] = {
    "Trigger True",
    "Trigger Airbox Entered",
    "Trigger Airbox Exited",
    "Trigger Airbox StopIn",
    "Trigger Desructible Killed",
    "Trigger Creature Killed",
    "Trigger Item Pickup",
    "Trigger Interface End",
    "Trigger Level Start",
    "Trigger Timer Value Check",
    "Trigger Moveable End",
    "Trigger Variable Value Check",
    "Trigger Vehicle Killed",
    "Trigger P2P Activated",
    "Trigger Creature Dropped Off",
    "Trigger Interface Pack End",
    "Trigger Vehicle Damage",
    "Trigger Player Vehicle Gear",
    "Trigger Player Vehicle InAir",
    "Trigger Item Volume Entered",
    "Trigger Code Variable Value Check",
    "Trigger Creature Picked Up",
    "Trigger Game Rounds Complete",
    "Trigger Game Round 'X' Complete",
    "Trigger Item Dropped",
    "Trigger Movable Volume Entered",
    "Trigger Sound Sequence Queue End",
    "Trigger Creature Volume Entered",
};

/* Per-type trigger counts and capacities: {count, capacity, paused, unk09}. */
static TriggerStatsData TriggerStats = {{
    {0, 0, 0, 1}, /* TriggerTrue */
    {0, 40, 0, 1}, /* TriggerAirboxEntered */
    {0, 20, 0, 1}, /* TriggerAirboxExited */
    {0, 10, 0, 1}, /* TriggerAirboxStopIn */
    {0, 20, 1, 1}, /* TriggerDesructibleKilled */
    {0, 20, 1, 1}, /* TriggerCreatureKilled */
    {0, 10, 1, 1}, /* TriggerItemPickup */
    {0, 40, 1, 1}, /* TriggerInterfaceEnd */
    {0, 10, 0, 1}, /* TriggerLevelStart */
    {0, 10, 0, 1}, /* TriggerTimerValueCheck */
    {0, 10, 0, 1}, /* TriggerMoveableEnd */
    {0, 60, 0, 1}, /* TriggerVariableValueCheck */
    {0, 10, 1, 1}, /* TriggerVehicleKilled */
    {0, 10, 0, 1}, /* TriggerP2PActivated */
    {0, 10, 1, 1}, /* TriggerCreatureDroppedOff */
    {0, 5, 0, 1}, /* TriggerInterfacePackEnd */
    {0, 10, 0, 1}, /* TriggerVehicleDamage */
    {0, 10, 0, 1}, /* TriggerPlayerVehicleGear */
    {0, 10, 0, 1}, /* TriggerPlayerVehicleInAir */
    {0, 5, 0, 1}, /* TriggerItemVolumeEntered */
    {0, 10, 0, 0}, /* TriggerCodeVariableValueCheck */
    {0, 10, 1, 1}, /* TriggerCreaturePickedUp */
    {0, 5, 1, 1}, /* TriggerGameRoundsComplete */
    {0, 5, 1, 1}, /* TriggerGameRoundXComplete */
    {0, 5, 1, 1}, /* TriggerItemDropped */
    {0, 10, 0, 1}, /* TriggerMovableVolumeEntered */
    {0, 10, 1, 1}, /* TriggerSoundSeqQueueEnd */
    {0, 40, 0, 1}, /* TriggerCreatureVolumeEntered */
}};

/* Trigger checks implemented by the subsystems that raise them. */
s32 TriggerAirboxEntered();
s32 TriggerAirboxExited();
s32 TriggerAirboxStopIn();
s32 TriggerItemPickup();
s32 TriggerTimerValueCheck();
s32 TriggerVariableValueCheck();
s32 TriggerP2PActivated();
s32 TriggerInterfacePackEnd();
s32 TriggerVehicleDamage();
s32 TriggerPlayerVehicleGear();
s32 TriggerPlayerVehicleInAir();
s32 TriggerItemVolumeEntered();
s32 TriggerMovableVolumeEntered();
s32 TriggerCreatureVolumeEntered();
/* Trigger checks defined below. */
s32 TriggerTrue(void);
s32 TriggerDesructibleKilled(void *triggerArg);
s32 TriggerCreatureKilled(void);
s32 TriggerInterfaceEnd(void);
s32 TriggerLevelStart(void);
s32 TriggerMoveableEnd(void);
s32 TriggerVehicleKilled(u32 *listArg);
s32 TriggerCreatureDroppedOff(void);
s32 TriggerCodeVariableValueCheck(u32 *cond);
s32 TriggerCreaturePickedUp(void);
s32 TriggerGameRoundsComplete(void);
s32 TriggerGameRoundXComplete(void);
s32 TriggerItemDropped(void);
s8 TriggerSoundSeqQueueEnd(void);

/* The check for each trigger type, called with the trigger's parameters. */
static s8 (*pTriggerFuncArray[TRIGGER_TYPE_COUNT])(u32) = {
    (s8 (*)(u32))TriggerTrue,
    (s8 (*)(u32))TriggerAirboxEntered,
    (s8 (*)(u32))TriggerAirboxExited,
    (s8 (*)(u32))TriggerAirboxStopIn,
    (s8 (*)(u32))TriggerDesructibleKilled,
    (s8 (*)(u32))TriggerCreatureKilled,
    (s8 (*)(u32))TriggerItemPickup,
    (s8 (*)(u32))TriggerInterfaceEnd,
    (s8 (*)(u32))TriggerLevelStart,
    (s8 (*)(u32))TriggerTimerValueCheck,
    (s8 (*)(u32))TriggerMoveableEnd,
    (s8 (*)(u32))TriggerVariableValueCheck,
    (s8 (*)(u32))TriggerVehicleKilled,
    (s8 (*)(u32))TriggerP2PActivated,
    (s8 (*)(u32))TriggerCreatureDroppedOff,
    (s8 (*)(u32))TriggerInterfacePackEnd,
    (s8 (*)(u32))TriggerVehicleDamage,
    (s8 (*)(u32))TriggerPlayerVehicleGear,
    (s8 (*)(u32))TriggerPlayerVehicleInAir,
    (s8 (*)(u32))TriggerItemVolumeEntered,
    (s8 (*)(u32))TriggerCodeVariableValueCheck,
    (s8 (*)(u32))TriggerCreaturePickedUp,
    (s8 (*)(u32))TriggerGameRoundsComplete,
    (s8 (*)(u32))TriggerGameRoundXComplete,
    (s8 (*)(u32))TriggerItemDropped,
    (s8 (*)(u32))TriggerMovableVolumeEntered,
    (s8 (*)(u32))TriggerSoundSeqQueueEnd,
    (s8 (*)(u32))TriggerCreatureVolumeEntered,
};

/* .bss/.sbss are laid out in reverse definition order. */
static u32 m_interfaces[20];
static TriggerList m_Triggers;
static s32 m_ReleasedInterface;
static s8 g_bTACSystemPaused;
static void *m_triggerData;

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

/* Returns 1 when the sound sequence queue has run empty (trigger condition for "queue ended"). */
s8 TriggerSoundSeqQueueEnd(void) {
    return !SoundSequence_GetTotalElementsInQueue();
}

/* Trigger end hook for moveable triggers: nothing to do, returns TRUE. */
s32 TriggerMoveableEnd(void) {
    return 1;
}

/* Trigger condition stub: always reports the creature as picked up (true). */
s32 TriggerCreaturePickedUp(void) {
    return 1;
}

/* Trigger condition that is always satisfied. */
s32 TriggerTrue(void) {
    return 1;
}

/* Trigger condition: game rounds complete. Stub that always reports true. */
s32 TriggerGameRoundsComplete(void) {
    return 1;
}

/* Trigger stub: the "game round X complete" condition is always true. */
s32 TriggerGameRoundXComplete(void) {
    return 1;
}

/* Trigger callback for an item being dropped: nothing to do, returns TRUE. */
s32 TriggerItemDropped(void) {
    return 1;
}

void Trigger_Init(void);
/* Creates a trigger: tail-calls Trigger_Init, forwarding the object argument unchanged. */
void Trigger_Create(void) {
    Trigger_Init();
}

/* Frees the trigger data block and clears its pointer. */
void Trigger_Destroy(void) {
    Deallocate(m_triggerData);
    m_triggerData = 0;
}

/* Frees any previous trigger storage, sums the capacities in TriggerStats,
   allocates one block for all trigger arrays and carves it up per trigger
   list, then clears the interface slots and unpauses the TAC system. */
void Trigger_Init(void)
{
  u32 *tables[2];
  s32 offset;
  s32 totalCount;
  s32 i;
  u32 block;
  totalCount = 0;
  offset = 0;
  if (m_triggerData != 0)
  {
    Deallocate(m_triggerData);
    m_triggerData = 0;
  }
  tables[0] = (u32 *) (&TriggerStats);
  for (i = 0; i < 2; i++)
  {
    tables[0][(i * 42) + 0] = 0;
    totalCount += tables[0][(i * 42) + 1];
    tables[0][(i * 42) + 3] = 0;
    totalCount += tables[0][(i * 42) + 4];
    tables[0][(i * 42) + 6] = 0;
    totalCount += tables[0][(i * 42) + 7];
    tables[0][(i * 42) + 9] = 0;
    totalCount += tables[0][(i * 42) + 10];
    tables[0][(i * 42) + 12] = 0;
    totalCount += tables[0][(i * 42) + 13];
    tables[0][(i * 42) + 15] = 0;
    totalCount += tables[0][(i * 42) + 16];
    tables[0][(i * 42) + 18] = 0;
    totalCount += tables[0][(i * 42) + 19];
    tables[0][(i * 42) + 21] = 0;
    totalCount += tables[0][(i * 42) + 22];
    tables[0][(i * 42) + 24] = 0;
    totalCount += tables[0][(i * 42) + 25];
    tables[0][(i * 42) + 27] = 0;
    totalCount += tables[0][(i * 42) + 28];
    tables[0][(i * 42) + 30] = 0;
    totalCount += tables[0][(i * 42) + 31];
    tables[0][(i * 42) + 33] = 0;
    totalCount += tables[0][(i * 42) + 34];
    tables[0][(i * 42) + 36] = 0;
    totalCount += tables[0][(i * 42) + 37];
    tables[0][(i * 42) + 39] = 0;
    totalCount += tables[0][(i * 42) + 40];
  }

  block = Allocate(totalCount * 4, 0, "");
  m_triggerData = (void *) block;
  tables[1] = (u32 *) (&m_Triggers);
  for (i = 0; i < 4; i++)
  {
    tables[1][0] = block + (offset * 4);
    offset += tables[0][1];
    tables[1][1] = block + (offset * 4);
    offset += tables[0][4];
    tables[1][2] = block + (offset * 4);
    offset += tables[0][7];
    tables[1][3] = block + (offset * 4);
    offset += tables[0][10];
    tables[1][4] = block + (offset * 4);
    offset += tables[0][13];
    tables[1][5] = block + (offset * 4);
    offset += tables[0][16];
    tables[1][6] = block + (offset * 4);
    offset += tables[0][19];
    tables[1] += 7;
    tables[0] += 21;
  }

  for (i = 0; i < 18; i += 2)
  {
    m_interfaces[i] = 0;
  }

  g_bTACSystemPaused = 0;
  m_interfaces[18] = 0;
}

typedef struct TriggerParams {
    u8 pad_00[8];
    u32 subtype;
} TriggerParams;
typedef struct TriggerAction {
    u8 pad_00[0x10];
    u32 savedState;
    u8 pad_14[4];
} TriggerAction;
#define TRIGGER_STATE_ARMED 0x01
#define TRIGGER_STATE_DONE 0x02
#define TRIGGER_STATE_FIRED 0x10
#define TRIGGER(type, idx) (m_Triggers.byType[type][idx])

/* Walks every trigger of every type and copies each action's saved word (offset 0x10 of the 0x18-byte action record, skipping 0xFFFFFFFF) into `saved`, up to `count` entries. */
void Trigger_SaveActions(void *saved, s32 count) {
    u32 type, trigIdx, actIdx;
    u32 numSaved = 0;
    for (type = 0; type < 28; type++) {
        for (trigIdx = 0; trigIdx < ((u32 *)&TriggerStats)[type * 3]; trigIdx++) {
            for (actIdx = 0; actIdx < TRIGGER(type, trigIdx)->actionCount; actIdx++) {
                u32 value;
                if (numSaved >= count) {
                    return;
                }
                value = ((TriggerAction *)TRIGGER(type, trigIdx)->actions)[actIdx].savedState;
                if (value != 0xFFFFFFFF) {
                    ((u32 *)saved)[numSaved++] = value;
                }
            }
        }
    }
}


/* Restores saved action state words (offset 0x10 of each 0x18-byte action record, skipping 0xFFFFFFFF) across all triggers from `saved` up to `count`, and resets each trigger's state (armed for type 8, fired for all other types). */
void Trigger_RestoreActions(u32 *saved, u32 count) {
    u32 type, trigIdx, actIdx;
    u32 numRestored = 0;
    for (type = 0; type < 28; type++) {
        for (trigIdx = 0; trigIdx < ((u32 *)&TriggerStats)[type * 3]; trigIdx++) {
            for (actIdx = 0; actIdx < TRIGGER(type, trigIdx)->actionCount && numRestored < count; actIdx++) {
                TriggerAction *actions = (TriggerAction *)TRIGGER(type, trigIdx)->actions;
                if (actions[actIdx].savedState != 0xFFFFFFFF) {
                    actions[actIdx].savedState = saved[numRestored++];
                }
            }
            if (type == 8) {
                TRIGGER(type, trigIdx)->state = TRIGGER_STATE_ARMED;
            } else {
                TRIGGER(type, trigIdx)->state = TRIGGER_STATE_FIRED;
            }
        }
    }
}

/* Sets or clears the paused flag of the TAC trigger system. */
void Trigger_PauseTACSystem(s8 paused) {
    g_bTACSystemPaused = paused;
}

/* Returns whether the TAC system is currently paused. */
u8 Trigger_IsTACSystemPaused(void) {
    return (u8)g_bTACSystemPaused;
}

/* Per-frame update of all triggers of every non-paused type: fires armed triggers whose condition holds (running their actions), and re-arms fired ones once the condition goes false. */
void Trigger_Heartbeat(void) {
    u32 type;
    u32 idx;
    u32 started;
    u32 k;
    Trigger *trig;

    if (g_bTACSystemPaused == 0) {
        for (type = 0; type < 28; type++) {
            if (TriggerStats.byType[type].paused != 0)
                continue;
            for (idx = 0; idx < TriggerStats.byType[type].count; idx++) {
                trig = m_Triggers.byType[type][idx];
                if ((trig->state & TRIGGER_STATE_ARMED) &&
                    pTriggerFuncArray[trig->type]((u32)trig->params)) {
                    trig = m_Triggers.byType[type][idx];
                    if ((s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                        started = 0;
                        trig = m_Triggers.byType[type][idx];
                        if (trig->type == 0x12 && ((TriggerParams *)trig->params)->subtype == 0) {
                            for (k = 0; k < (trig = m_Triggers.byType[type][idx])->altActionCount; k++) {
                                started += Action_AddAction(trig->altActions + k * 0x18);
                            }
                        } else {
                            for (k = 0; k < (trig = m_Triggers.byType[type][idx])->actionCount; k++) {
                                started += Action_AddAction(trig->actions + k * 0x18);
                            }
                        }
                        if (started == 0) {
                            m_Triggers.byType[type][idx]->state = TRIGGER_STATE_DONE;
                        } else {
                            m_Triggers.byType[type][idx]->state = TRIGGER_STATE_FIRED;
                        }
                    } else {
                        m_Triggers.byType[type][idx]->state = TRIGGER_STATE_FIRED;
                    }
                }
                trig = m_Triggers.byType[type][idx];
                if ((trig->state & TRIGGER_STATE_FIRED) &&
                    !pTriggerFuncArray[trig->type]((u32)trig->params)) {
                    m_Triggers.byType[type][idx]->state |= TRIGGER_STATE_ARMED;
                    m_Triggers.byType[type][idx]->state &= ~TRIGGER_STATE_FIRED;
                }
            }
        }
        m_ReleasedInterface = -1;
    }
}

/* Appends a trigger to m_Triggers under its type, unless that type is already full
 * (Trigger_MaxForType). Type 8 triggers start ARMED, the rest FIRED. Clears the TAC pause flag.
 * Returns 1 on success, 0 when the type is full. */
s32 Trigger_AddTrigger(Trigger *trig) {
    char msg[0x208];
    TriggerTypeStats *stats = TriggerStats.byType;
    s32 type = trig->type;
    u32 count = stats[type].count;
    if (count == Trigger_MaxForType(type)) {
        sprintf(msg, "Could not add the trigger: \"%s\", please notify Peter.", triggerLabelsArray[type]);
        return 0;
    }
    m_Triggers.byType[type][stats[type].count++] = trig;
    if (trig->type == 8) {
        trig->state = TRIGGER_STATE_ARMED;
    } else {
        trig->state = TRIGGER_STATE_FIRED;
    }
    g_bTACSystemPaused = 0;
    return 1;
}
/* Removes a trigger from m_Triggers by swapping in the last entry of its type; returns 1 if found. */
s32 Trigger_ReleaseTrigger(u8 *trigger) {
    u32 i;
    for (i = 0; i < TriggerStats.byType[((Trigger *)trigger)->type].count; i++) {
        if (((u8 ***)m_Triggers.byType)[((Trigger *)trigger)->type][i] == trigger) {
            TriggerStats.byType[((Trigger *)trigger)->type].count--;
            ((u8 ***)m_Triggers.byType)[((Trigger *)trigger)->type][i] =
                ((u8 ***)m_Triggers.byType)[((Trigger *)trigger)->type][TriggerStats.byType[((Trigger *)trigger)->type].count];
            return 1;
        }
    }
    return 0;
}

/* Evaluates a list of trigger conditions combined by mode: all true (AND),
   any true (OR), any false (NAND) or none true (NOR). An empty list passes. */
static s32 TriggerCheckConditions(u8 mode, u32 count, TriggerCheckEntry *entries) {
    enum { TRIGGER_ALL = 0, TRIGGER_ANY = 1, TRIGGER_NOT_ALL = 2, TRIGGER_NONE = 3 };
    u32 i;
    TriggerCheckEntry *cond;

    if (count == 0) {
        return 1;
    }
    switch (mode) {
    case TRIGGER_ALL:
        cond = entries;
        for (i = 0; i < count; i++) {
            if ((*pTriggerFuncArray[cond->type])(cond->arg) == 0) {
                return 0;
            }
            cond++;
        }
        return 1;
    case TRIGGER_ANY:
        cond = entries;
        for (i = 0; i < count; i++) {
            if ((*pTriggerFuncArray[cond->type])(cond->arg) != 0) {
                return 1;
            }
            cond++;
        }
        return 0;
    case TRIGGER_NOT_ALL:
        cond = entries;
        for (i = 0; i < count; i++) {
            if ((*pTriggerFuncArray[cond->type])(cond->arg) == 0) {
                return 1;
            }
            cond++;
        }
        return 0;
    case TRIGGER_NONE:
        cond = entries;
        for (i = 0; i < count; i++) {
            if ((*pTriggerFuncArray[cond->type])(cond->arg) != 0) {
                return 0;
            }
            cond++;
        }
        return 1;
    }
    return 0;
}

/* Trigger condition: level start. Stub that always reports true. */
s32 TriggerLevelStart(void) {
    return 1;
}

f32 GetCodeVariable(void **codeVariableArg, u32 thingArg) {
    s32 codeVariable = (s32)codeVariableArg;
    ScriptThing *thing = (ScriptThing *)thingArg;
    PhysicalObject *physicalObject;
    CodeVariableModel *model;
    u16 variableIndex;

    /* Resolve a script variable from the thing's physical object or model data. */
    switch (codeVariable) {
    case 1:
        physicalObject = thing->physicalObject;
        if (physicalObject != NULL) {
            return physicalObject->hitPoints;
        }
        break;
    case 2:
        physicalObject = thing->physicalObject;
        if (physicalObject != NULL) {
            return ((Player *)physicalObject->player)->primaryScore;
        }
        break;
    case 3:
    case 4:
        break;
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B:
        physicalObject = thing->physicalObject;
        variableIndex = (u16)codeVariable - 0x14;
        if (physicalObject != NULL) {
            model = (CodeVariableModel *)physicalObject->player;
            if (model != NULL) {
                return model->variables[variableIndex];
            }
        }
        break;
    default:
        return GameSettings_GetCodeVariable(codeVariable, (s32)thing);
    }
    return 0.0f;
}

typedef struct CodeVarStats {
    char pad_00[0x14];
    s32 maxHealth;
} CodeVarStats;

typedef struct CodeVarConfig {
    char pad_00[0xA0];
    CodeVarStats *stats;
} CodeVarConfig;

typedef struct CodeVarSub {
    char pad_00[0x71];
    u8 dirtyFlag;
    char pad_72[0xA];
    u32 value;
    char pad_80[0x14];
    u16 slots[8];
    u8 slotsDirty;
} CodeVarSub;

typedef struct CodeVarOwner {
    char pad_00[0x78];
    s32 health;
    char pad_7C[0x18];
    CodeVarSub *sub;
    char pad_98[0x324];
    CodeVarConfig *config;
    char pad_3C0[0x40];
    s32 healthCode;
} CodeVarOwner;

typedef struct CodeVarObject {
    char pad_00[0x28];
    CodeVarOwner *owner;
} CodeVarObject;

/* Sets a script variable on an object: health, a sub-object value, the health
   code (clamping health to the max), or one of the 8 u16 slots (ids 0x14-0x1B);
   unknown ids fall through to the global GameSettings setter. */
void SetCodeVariable(void **varId, u32 target, f32 value) {
    CodeVarObject *object = (CodeVarObject *)target;
    s32 var = (s32)varId;
    CodeVarOwner *owner;
    CodeVarSub *sub;
    u8 slot;

    switch (var) {
    case 1:
        owner = object->owner;
        if (owner != NULL) {
            owner->health = value;
        }
        break;
    case 2:
        owner = object->owner;
        if (owner != NULL) {
            owner->sub->value = value;
            owner->sub->dirtyFlag = 1;
        }
        break;
    case 3:
        owner = object->owner;
        if (owner != NULL) {
            owner->healthCode = value;
            if (owner->health > owner->config->stats->maxHealth) {
                owner->health = owner->config->stats->maxHealth;
            }
        }
        break;
    case 4:
        break;
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B:
        owner = object->owner;
        slot = (u8)var - 0x14;
        if (owner != NULL) {
            sub = owner->sub;
            if (sub != NULL) {
                sub->slots[slot] = value;
                owner->sub->slotsDirty = 1;
            }
        }
        break;
    default:
        GameSettings_SetCodeVariable(var, (s32)object, (u32)value);
        break;
    }
}

/* Evaluates a trigger condition record: compares the value read from one or more
 * objects against a constant, a field of another record, or another read value.
 * cond layout: [0]=compare op, [1]=value type (>=100: single object), [2]=object count
 * (or the object itself in single mode), then objects, rhs kind and rhs data.
 * Returns 1 when the comparison holds, else 0. */
s32 TriggerCodeVariableValueCheck(u32 *cond)
{
    f32 lhs;
    f32 rhs;
    u32 *objPtr;
    u32 i;

    if (cond[1] < 100) {
        objPtr = cond;
        for (i = 0; i < cond[2]; objPtr++, i++) {
            lhs = TriggerReadValue(cond[1], (u32 *) objPtr[3]);
            switch (cond[3 + cond[2]]) {
            case 0:
                rhs = *(f32 *) &cond[4 + cond[2]];
                TRIGGER_COMPARE(cond[0], lhs, rhs)
                break;
            case 1:
                rhs = ((f32 *) *(u32 *) cond[4 + cond[2]])[1];
                TRIGGER_COMPARE(cond[0], lhs, rhs)
                break;
            case 2:
                rhs = TriggerReadValue(cond[4 + cond[2]], (u32 *) cond[5 + cond[2]]);
                TRIGGER_COMPARE(cond[0], lhs, rhs)
                break;
            }
        }
    } else {
        lhs = TriggerReadValueSingle(cond[1], (u32 *) cond[2]);
        switch (cond[3]) {
        case 0:
            rhs = *(f32 *) &cond[4];
            TRIGGER_COMPARE(cond[0], lhs, rhs)
            break;
        case 1:
            rhs = ((f32 *) *(u32 *) cond[4])[1];
            TRIGGER_COMPARE(cond[0], lhs, rhs)
            break;
        case 2:
            rhs = TriggerReadValueSingle(cond[4], (u32 *) cond[5]);
            TRIGGER_COMPARE(cond[0], lhs, rhs)
            break;
        }
    }
    return 0;
}
/* When an item is picked up, fires every trigger that lists `itemTypeB` among its
 * conditions and `itemTypeA` among its secondary conditions, running its actions
 * and marking it finished (state 2) if none of the actions stay pending. */
void Trigger_ItemPickedUp(u32 itemTypeA, u32 itemTypeB) {
    u32 offset;
    u32 i;
    Trigger *trig;
    u32 j;
    u32 *list;
    u8 *triggerList;
    s8 foundB;
    s8 foundA;
    u32 numPrimary;
    u32 numSecondary;
    u32 actionSum;
    TriggerCondition *cond;

    if (g_bTACSystemPaused == 0) {
        for (i = 0, offset = 0; i < TriggerStats.byType[TRIGGER_ITEM_PICKUP].count; offset += 4, i++) {
            triggerList = (u8 *)m_Triggers.byType[TRIGGER_ITEM_PICKUP];
            trig = *(Trigger **)(triggerList + offset);
            list = trig->params;
            numPrimary = list[0];
            numSecondary = list[numPrimary + 1];
            if (trig->state != 2) {
                foundB = 0;
                foundA = 0;
                for (j = 0; j < numPrimary && foundB == 0; j++) {
                    cond = (TriggerCondition *)(*(Trigger **)(triggerList + offset))->params[j + 1];
                    if (cond->item == itemTypeB) {
                        foundB = 1;
                    }
                }
                if (foundB != 0) {
                    for (j = 0; j < numSecondary && foundA == 0; j++) {
                        cond = (TriggerCondition *)(*(Trigger **)(triggerList + offset))->params[numPrimary + 2 + j];
                        if (cond->targetId == itemTypeA) {
                            foundA = 1;
                        }
                    }
                    if (foundA != 0 && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                        j = 0;
                        actionSum = 0;
                        for (; j < (trig = *(Trigger **)(offset + (u32)m_Triggers.byType[TRIGGER_ITEM_PICKUP]))->actionCount; j++) {
                            actionSum += Action_AddAction(trig->actions + j * 0x18);
                        }
                        if (actionSum == 0) {
                            (*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_ITEM_PICKUP] + offset))->state = 2;
                        }
                    }
                }
            }
        }
    }
}

/* Called when an item is dropped: for every active trigger that lists the dropped
   item as a condition and the target as a receiver, run its actions if its
   conditions hold, and mark it finished (2) once no action stays pending. */
void Trigger_ItemDropped(u32 target, u32 item) {
    u32 offset;
    u32 i;
    Trigger *trig;
    u32 j;
    u32 *list;
    u8 *triggers;
    s8 found;
    s8 hit;
    u32 numConditions;
    u32 numReceivers;
    u32 actionSum;
    TriggerCondition *cond;

    if (g_bTACSystemPaused == 0) {
        for (i = 0, offset = 0; i < TriggerStats.byType[TRIGGER_ITEM_DROPPED].count; offset += 4, i++) {
            triggers = (u8 *)m_Triggers.byType[TRIGGER_ITEM_DROPPED];
            trig = *(Trigger **)(triggers + offset);
            list = trig->params;
            numConditions = list[0];
            numReceivers = list[numConditions + 1];
            if (trig->state != 2) {
                found = 0;
                hit = 0;
                for (j = 0; j < numConditions && found == 0; j++) {
                    cond = (TriggerCondition *)(*(Trigger **)(triggers + offset))->params[j + 1];
                    if (cond->item == item) {
                        found = 1;
                    }
                }
                if (found != 0) {
                    for (j = 0; j < numReceivers && hit == 0; j++) {
                        cond = (TriggerCondition *)(*(Trigger **)(triggers + offset))->params[numConditions + 2 + j];
                        if (cond->targetId == target) {
                            hit = 1;
                        }
                    }
                    if (hit != 0 && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                        j = 0;
                        actionSum = 0;
                        for (; j < (trig = *(Trigger **)(offset + (u32)m_Triggers.byType[TRIGGER_ITEM_DROPPED]))->actionCount; j++) {
                            actionSum += Action_AddAction(trig->actions + j * 0x18);
                        }
                        if (actionSum == 0) {
                            (*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_ITEM_DROPPED] + offset))->state = 2;
                        }
                    }
                }
            }
        }
    }
}

/* Trigger stub: the "interface end" condition is always true. */
s32 TriggerInterfaceEnd(void) {
    return 1;
}

void Trigger_InterfaceEnd(void *owner) {
    s32 byteOff;
    u32 actionByteOff;
    Trigger *trig;
    u32 i, k, pending;
    /* When an interface ends, queue the actions of the triggers it owns; a trigger
       whose actions have all been queued without a pending repeat is marked done (2). */
    if (!g_bTACSystemPaused) {
        register TriggerList *tl = &m_Triggers;
        TriggerStatsData *ts = &TriggerStats;
        for (i = 0, byteOff = 0; (u32)i < ts->byType[TRIGGER_INTERFACE_END].count; byteOff += 4, i++) {
            u32 triggerOwner;
            trig = ((Trigger **)tl->byType[TRIGGER_INTERFACE_END])[i];
            triggerOwner = *trig->params;
            if (trig->state != 2 && triggerOwner == (u32)owner && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, (void *)trig->conditions) != 0) {
                pending = 0; k = 0; actionByteOff = 0;
                for (; k < (trig = ((Trigger **)tl->byType[TRIGGER_INTERFACE_END])[i])->actionCount; k++) {
                    pending += Action_AddAction(trig->actions + k * 0x18);
                }
                if (pending == 0) (((Trigger **)tl->byType[TRIGGER_INTERFACE_END])[i])->state = 2;
            }
        }
    }
}
typedef struct VehicleState { u8 pad0[0x74]; u32 flags; } VehicleState;
typedef struct VehicleObj { u8 pad0[0x28]; VehicleState *state; } VehicleObj;
typedef struct VehicleList { u32 count; VehicleObj *vehicles[1]; } VehicleList;
/* Returns 1 if any vehicle in the list has its "killed" flag (bit 1) set. */
s32 TriggerVehicleKilled(u32 *listArg) {
    VehicleList *list = (VehicleList *)listArg;
    s32 i;
    u32 n = list->count;
    for (i = 0; i < n; i++) {
        VehicleState *state = list->vehicles[i]->state;
        if (state != NULL) {
            if (state->flags & 2) {
                return 1;
            }
        }
    }
    return 0;
}

/* Fires every active trigger that has a condition on the killed vehicle and whose conditions are met; marks it done (2) if no action stays queued. */
void Trigger_VehicleKilled(u32 vehicleId) {
    u32 offset;
    u32 triggerIdx;
    Trigger *trig;
    u32 j;
    s8 found;
    u32 numConditions;
    u32 queuedSum;
    TriggerCondition *cond;

    if (g_bTACSystemPaused == 0) {
        for (triggerIdx = 0, offset = 0; triggerIdx < TriggerStats.byType[TRIGGER_VEHICLE_KILLED].count; offset += 4, triggerIdx++) {
            trig = *(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_VEHICLE_KILLED] + offset);
            numConditions = *trig->params;
            if (trig->state != 2) {
                found = 0;
                for (j = 0; j < numConditions && found == 0; j++) {
                    cond = (TriggerCondition *)(*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_VEHICLE_KILLED] + offset))->params[j + 1];
                    if (cond->targetId == vehicleId) {
                        found = 1;
                    }
                }
                if (found != 0 && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                    j = 0;
                    queuedSum = 0;
                    for (; j < (trig = *(Trigger **)(offset + (u32)m_Triggers.byType[TRIGGER_VEHICLE_KILLED]))->actionCount; j++) {
                        queuedSum += Action_AddAction(trig->actions + j * 0x18);
                    }
                    if (queuedSum == 0) {
                        (*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_VEHICLE_KILLED] + offset))->state = 2;
                    }
                }
            }
        }
    }
}

typedef struct DestructibleState {
    char pad_00[0x30];
    u32 state;              /* 0x30, 3 = killed */
} DestructibleState;

typedef struct DestructibleTrigger {
    u32 count;              /* 0x00 */
    DestructibleState *destructibles[1]; /* 0x04, count entries */
} DestructibleTrigger;

/* Returns 1 if any destructible watched by the trigger has been killed (state 3). */
s32 TriggerDesructibleKilled(void *triggerArg) {
    DestructibleTrigger *trigger = (DestructibleTrigger *)triggerArg;
    u32 i;
    for (i = 0; i < trigger->count; i++) {
        if (trigger->destructibles[i]->state == 3) {
            return 1;
        }
    }
    return 0;
}

/* For every destructible-object trigger that watches `destructible` and is not yet finished (state 2),
   checks the destructible's flag against the trigger's mode; if satisfied and the trigger's conditions
   hold, runs its actions, and marks the trigger finished when no action reports pending work. */
void Trigger_DestructibleKilled(DestructibleObject *destructible) {
    u32 idx;
    u32 i;
    Trigger *t;
    Trigger *trig;
    u32 j;
    u32 *objList;
    s8 found;
    u32 count;
    u32 actionSum;

    if (g_bTACSystemPaused == 0) {
        for (i = 0, idx = 0; i < TriggerStats.byType[TRIGGER_DESTRUCTIBLE_KILLED].count; idx += 4, i++) {
            trig = m_Triggers.byType[TRIGGER_DESTRUCTIBLE_KILLED][i];
            objList = trig->params;
            count = *objList;
            if (trig->state != 2) {
                found = 0;
                for (j = 0; j < count; j++) {
                    if (((TriggerObjectRef *)m_Triggers.byType[TRIGGER_DESTRUCTIBLE_KILLED][i]->params[j + 1])->object == destructible) {
                        u32 mode = objList[count + 1];
                        if (mode == 3) {
                            found = 1;
                            break;
                        }
                        if (mode == 2) {
                            found = !(destructible->flags & 0x20);
                            break;
                        }
                        found = destructible->flags & 0x20;
                        break;
                    }
                }
                if (found != 0) {
                    s8 ok = TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions);
                    if (ok) {
                        j = 0;
                        actionSum = 0;
                        for (; j < (t = m_Triggers.byType[TRIGGER_DESTRUCTIBLE_KILLED][i])->actionCount; j++) {
                            actionSum += Action_AddAction(t->actions + j * 0x18);
                        }
                        if (actionSum == 0) {
                            m_Triggers.byType[TRIGGER_DESTRUCTIBLE_KILLED][i]->state = 2;
                        }
                    }
                }
            }
        }
    }
}

/* Trigger callback for a creature being killed: nothing to do, returns FALSE. */
s32 TriggerCreatureKilled(void) {
    return 0;
}

/* Trigger callback for a creature being dropped off; unused, returns 0. */
s32 TriggerCreatureDroppedOff(void) {
    return 0;
}

/* Called when a creature is dropped off: finds active triggers whose condition list references the creature and the drop-off target, and runs their actions. */
void Trigger_CreatureDroppedOff(u32 targetId, u32 creature) {
    u32 offset;
    u32 triggerIdx;
    Trigger *trig;
    u32 j;
    u32 *condList;
    s8 creatureFound;
    s8 targetFound;
    u32 numCreatureConds;
    u32 numTargetConds;
    u32 actionSum;
    TriggerCondition *cond;

    if (g_bTACSystemPaused == 0) {
        for (triggerIdx = 0, offset = 0; triggerIdx < TriggerStats.byType[TRIGGER_CREATURE_DROPPED_OFF].count; offset += 4, triggerIdx++) {
            trig = *(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_CREATURE_DROPPED_OFF] + offset);
            condList = trig->params;
            numCreatureConds = condList[0];
            numTargetConds = condList[numCreatureConds + 1];
            if (trig->state != 2) {
                creatureFound = 0;
                targetFound = 0;
                for (j = 0; j < numCreatureConds && creatureFound == 0; j++) {
                    cond = (TriggerCondition *)(*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_CREATURE_DROPPED_OFF] + offset))->params[j + 1];
                    if (cond->unk1C == creature) {
                        creatureFound = 1;
                    }
                }
                if (creatureFound != 0) {
                    for (j = 0; j < numTargetConds && targetFound == 0; j++) {
                        cond = (TriggerCondition *)(*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_CREATURE_DROPPED_OFF] + offset))->params[numCreatureConds + 2 + j];
                        if (cond->targetId == targetId) {
                            targetFound = 1;
                        }
                    }
                    if (targetFound != 0 && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                        j = 0;
                        actionSum = 0;
                        for (; j < (trig = *(Trigger **)(offset + (u32)m_Triggers.byType[TRIGGER_CREATURE_DROPPED_OFF]))->actionCount; j++) {
                            actionSum += Action_AddAction(trig->actions + j * 0x18);
                        }
                        if (actionSum == 0) {
                            (*(Trigger **)((u8 *)m_Triggers.byType[TRIGGER_CREATURE_DROPPED_OFF] + offset))->state = 2;
                        }
                    }
                }
            }
        }
    }
}

void Trigger_GameRoundsComplete(void)
{
    u32 triggerIndex, actionIndex, actionsQueued;

    /* For each live trigger whose conditions hold, queue its actions. A trigger that queued nothing is marked done (state 2). */
    if (g_bTACSystemPaused == 0) {
        for (triggerIndex = 0; triggerIndex < TriggerStats.byType[TRIGGER_GAME_ROUNDS_COMPLETE].count; triggerIndex++) {
            Trigger *trig = m_Triggers.byType[TRIGGER_GAME_ROUNDS_COMPLETE][triggerIndex];
            if (trig->state != 2 && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                actionsQueued = 0;
                for (actionIndex = 0; actionIndex < m_Triggers.byType[TRIGGER_GAME_ROUNDS_COMPLETE][triggerIndex]->actionCount; actionIndex++) {
                    actionsQueued += Action_AddAction((s32)m_Triggers.byType[TRIGGER_GAME_ROUNDS_COMPLETE][triggerIndex]->actions + actionIndex * 0x18);
                }
                if (actionsQueued == 0) {
                    m_Triggers.byType[TRIGGER_GAME_ROUNDS_COMPLETE][triggerIndex]->state = 2;
                }
            }
        }
    }
}

void Trigger_GameRoundXComplete(void) {
    u32 i;
    u32 j;
    u32 added;
    Trigger *trig;

    if (g_bTACSystemPaused == 0) {
        for (i = 0; i < TriggerStats.byType[TRIGGER_GAME_ROUND_X_COMPLETE].count; i++) {
            trig = m_Triggers.byType[TRIGGER_GAME_ROUND_X_COMPLETE][i];
            if (trig->state != 2 && (s8)TriggerCheckConditions(trig->conditionType, trig->conditionCount, trig->conditions)) {
                added = 0;
                for (j = 0; j < m_Triggers.byType[TRIGGER_GAME_ROUND_X_COMPLETE][i]->actionCount; j++) {
                    added += Action_AddAction(m_Triggers.byType[TRIGGER_GAME_ROUND_X_COMPLETE][i]->actions + j * 0x18);
                }
                if (added == 0) {
                    m_Triggers.byType[TRIGGER_GAME_ROUND_X_COMPLETE][i]->state = 2;
                }
            }
        }
    }
}

void Trigger_SoundSequenceQueueEmptied(void) {
 s32 actionOffset;
 s32 triggerOffset;
 u32 triggerIndex, actionIndex, queuedCount;
 Trigger *trigger;

 /* Queue eligible trigger actions after a sound sequence finishes. */
 if(g_bTACSystemPaused==0) {
 TriggerList *triggerList=&m_Triggers;
 TriggerStatsData *triggerStats=&TriggerStats;
 for(triggerIndex=0,triggerOffset=0;triggerIndex<triggerStats->byType[TRIGGER_SOUND_SEQ_QUEUE_END].count;triggerOffset+=4,triggerIndex++) {
 trigger=((Trigger**)triggerList->byType[TRIGGER_SOUND_SEQ_QUEUE_END])[triggerIndex];
 if(trigger->state!=2 && (s8)TriggerCheckConditions(trigger->conditionType,trigger->conditionCount,(void*)trigger->conditions)!=0) {
 queuedCount=0;actionIndex=0;actionOffset=0;
 for(; actionIndex<(trigger=((Trigger**)triggerList->byType[TRIGGER_SOUND_SEQ_QUEUE_END])[triggerIndex])->actionCount;actionIndex++) {
 queuedCount+=Action_AddAction(trigger->actions+actionIndex*0x18);
 
 }
 if(queuedCount==0) (((Trigger**)triggerList->byType[TRIGGER_SOUND_SEQ_QUEUE_END])[triggerIndex])->state=2;
 }
 }
 }
}
