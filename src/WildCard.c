/* The wild card rack: the items a car carries, fires and drops. */

#include "common.h"
#include "player.h"
#include "physical_object.h"
#include "item.h"

/* WildCardInfo.spinType: how the card's spinning node is driven. */
#define WILD_CARD_SPIN_STICK  1 /* the stick turns it */
#define WILD_CARD_SPIN_AIM    2 /* it aims at the best target in front of the rack */
#define WILD_CARD_SPIN_TARGET 3 /* the whole rack faces its target */

/* WeaponRack.flags: the rack holds one card at a time */
#define WEAPON_RACK_SINGLE_CARD 0x10

/* WeaponRackSlot.mode */
#define WEAPON_SLOT_MODE_FIRE    1
#define WEAPON_SLOT_MODE_RELOAD  2

extern u8 g_carAVTable[];
extern f32 g_fDeltaTimeSec;
typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;

/* AnimHandler.c's view of a slot. */
typedef struct WildcardState WildcardState;

s32 Thing_Init(void *pArg, s32 params);
void Thing_Release();
s8 Thing_HasThing(u32 thing, s32 other);
s8 GameSettings_IsCheatEnabled(s32 id);
f32 _fabs(f32);
void SubMatrixToQuaternion(void *, void *);
void QuaternionToSubMatrix(void *, void *);
void QuaternionMult(void *, void *, void *);
void GenerateQuaternion(void *, void *, f32);
void PSVECNormalize(f32 *, f32 *);
void PSVECSubtract();
f32 PSVECCrossProduct();
f32 PSVECSquareMag(f32 *);
void MultiplyMatrix(void *, void *, void *);
void InverseXformVec(void *, void *, void *);
u8 FloatsEqual(f32, f32, f32);
f64 atan2(f64, f64);
int GetAllTargets(u8 **out);
u32 ThingManagerList_GetByType(void *list, s32 type);
void MotionState_Init();
void MotionState_Release();
void MotionState_Draw(void *self);
void MotionState_Draw2(void *, void *, void *);
void WildcardState_Heartbeat(WildcardState *state, void *worldMtx, s32 boundsOverride);
s8 Timer_Interrupt300(void);
s8 RayHitsTerrain(void *from, void *to, f32 *t, void *outHit);
void WildCardRack_Add();

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

typedef struct WCPos { u32 a, b, c, d; } WCPos;
/* Places the rack and empties its slots (six per pass). */
s32 WildCardRack_Init(u8 *self, WCPos *pos) {
    f32 f;
    WeaponRack *p;
    s32 i;
    WeaponRack *rack = (WeaponRack *)self;
    WCPos *position = pos;
    Thing_Init(rack, 0);
    p = rack;
    *(WCPos *)rack->position = *position;
    f = 0.0f;
    rack->current = 0;
    rack->busy = 0;
    for (i = 0; i < 2; i++) {
        p->slots[0].ammo = 0;
        p->slots[0].active = 0;
        p->slots[0].slotFlags = 0;
        p->slots[0].spinAngle = f;
        p->slots[0].weapon = 0;
        p->slots[1].ammo = 0;
        p->slots[1].active = 0;
        p->slots[1].slotFlags = 0;
        p->slots[1].spinAngle = f;
        p->slots[1].weapon = 0;
        p->slots[2].ammo = 0;
        p->slots[2].active = 0;
        p->slots[2].slotFlags = 0;
        p->slots[2].spinAngle = f;
        p->slots[2].weapon = 0;
        p->slots[3].ammo = 0;
        p->slots[3].active = 0;
        p->slots[3].slotFlags = 0;
        p->slots[3].spinAngle = f;
        p->slots[3].weapon = 0;
        p->slots[4].ammo = 0;
        p->slots[4].active = 0;
        p->slots[4].slotFlags = 0;
        p->slots[4].spinAngle = f;
        p->slots[4].weapon = 0;
        p->slots[5].ammo = 0;
        p->slots[5].active = 0;
        p->slots[5].slotFlags = 0;
        p->slots[5].spinAngle = f;
        p->slots[5].weapon = 0;
        p = (WeaponRack *)((u8 *)p + 6 * sizeof(WeaponRackSlot));
    }
    rack->target = 0;
    rack->targetTime = -1.0f;
    return 0;
}
/* Releases the rack's 12 slot motion states, then the base thing. */
void WildCardRack_Release(s32 rack) {
    WeaponRack *view; /* slid one slot per pass so that view->slots[0] is slot i */
    u32 i;
    view = (WeaponRack *)rack;
    i = 0;
    do {
        MotionState_Release(view->slots);
        i++;
        view = (WeaponRack *)((u8 *)view + sizeof(WeaponRackSlot));
    } while (i < WEAPON_RACK_SLOTS);
    Thing_Release(rack);
}

/* Per-frame update of the wild card rack: fires the selected card on the fire button, steps to
 * the next card, grows the selected card in, and aims it (target selection, angle tracking,
 * orientation). */
s32 WildCardRack_Move(WeaponRack *self)
{
    typedef struct { u32 w[4]; } W4;
    typedef struct { u32 a, b; } W2;
    typedef struct { f32 rot[12]; W2 p0; W2 p1; } M; /* one node matrix */
    u8 *candidates[32];
    Struct64 aimMtx __attribute__((aligned(16)));
    f32 targetWorldPos[4] __attribute__((aligned(16)));
    f32 localPos[4] __attribute__((aligned(16)));
    f32 candPos[4] __attribute__((aligned(16)));
    f32 localPos2[4] __attribute__((aligned(16)));
    f32 targetPos2[4] __attribute__((aligned(16)));
    f32 slerpQuat[4] __attribute__((aligned(16)));
    f32 slerpQuat2[4] __attribute__((aligned(16)));
    f32 hitT;
    WeaponRackSlot *slot;
    M *mp;
    Player *owner;
    PlayerCar *ownerCar;
    u8 **candIter;
    u32 i;
    u32 numCands;
    u32 bestIdx;
    u8 oldIdx;
    u8 slotType;
    s8 ready;
    f32 angleStep;
    f32 one;
    f32 wantAngle;
    f32 bestScore;
    f32 score;
    f32 angleLimit;
    f32 sqMag;

    /* a car that holds an item does nothing with its cards */
    owner = self->player;
    if (owner != NULL) {
        ownerCar = owner->car;
        if (ownerCar != NULL && ownerCar->vtable == g_carAVTable &&
            ThingManagerList_GetByType(ownerCar->slaves, THING_KIND_ITEM) != 0) {
            return 1;
        }
    }
    if (self->player != NULL && !(self->flags & THING_FLAG_DISABLED)) {
        if (self->slots[self->current].weapon != NULL) {
            ready = 0;
            if (self->slots[self->current].state != NULL && self->slots[self->current].highlight > 0.6f) {
                if (self->slots[self->current].playing->reloads != 0) {
                    ready = self->slots[self->current].mode == WEAPON_SLOT_MODE_RELOAD;
                } else {
                    ready = self->slots[self->current].refilled > 1;
                }
            }
            if (ready &&
                (self->slots[self->current].ammo >= self->slots[self->current].weapon->info->ammoPerStep ||
                 GameSettings_IsCheatEnabled(0)) &&
                self->busy == 0 && self->player->controls.useItem != 0) {
                self->slots[self->current].refilled = 0;
                if (GameSettings_IsCheatEnabled(0) ||
                    self->slots[self->current].ammo >= (s16)self->slots[self->current].weapon->info->ammoPerStep) {
                    if (!GameSettings_IsCheatEnabled(0)) {
                        self->slots[self->current].ammo -= (s16)self->slots[self->current].weapon->info->ammoPerStep;
                    } else {
                        self->slots[self->current].ammo = self->slots[self->current].weapon->info->maxAmmo;
                    }
                    self->slots[self->current].stateTime = self->slots[self->current].playing->times[1];
                    self->slots[self->current].mode = WEAPON_SLOT_MODE_FIRE;
                }
            }
        }
        if (self->player->controls.buttons & CONTROL_NEXT_CARD) {
            oldIdx = self->current;
            slot = &self->slots[oldIdx];
            if (slot->state == NULL || slot->mode == WEAPON_SLOT_MODE_RELOAD ||
                slot->stateTime > slot->playing->times[0] + slot->state->fireDelay) {
                while (++self->current <= 2 * WEAPON_RACK_SLOTS && self->slots[self->current % WEAPON_RACK_SLOTS].state == NULL) {
                }
                self->current = self->current % WEAPON_RACK_SLOTS;
            }
            if (oldIdx != self->current) {
                self->slots[self->current].highlight = 0.0f;
            }
        }
    }
    if (self->slots[self->current].weapon != NULL) {
        self->slots[self->current].highlight += 6.0f * g_fDeltaTimeSec;
        if (self->slots[self->current].highlight > 1.0f) {
            self->slots[self->current].highlight = 1.0f;
        }
        slotType = self->slots[self->current].weapon->info->spinType;
        if (slotType == WILD_CARD_SPIN_TARGET) {
            if (self->target != NULL) {
                if (self->target->hitPoints < 0 || (self->target->flags & THING_FLAG_FREE)) {
                    self->target = NULL;
                    self->targetTime = -1.0f;
                } else {
                    ((void (*)(void *, void *))self->target->vtable[THING_VT_GET_TARGET_POS])(self->target, targetWorldPos);
                    PSVECSubtract((s32)targetWorldPos, (s32)self->position, self->forward);
                    PSVECCrossProduct(self->up, self->forward, self->right);
                    PSVECCrossProduct(self->forward, self->right, self->up);
                    sqMag = PSVECSquareMag(self->forward);
                    if (sqMag) {
                        PSVECNormalize(self->forward, self->forward);
                    }
                    sqMag = PSVECSquareMag(self->up);
                    if (sqMag) {
                        PSVECNormalize(self->up, self->up);
                    }
                    sqMag = PSVECSquareMag(self->right);
                    if (sqMag) {
                        PSVECNormalize(self->right, self->right);
                    }
                    SubMatrixToQuaternion(self->right, self->rotation);
                }
            }
        } else if (slotType == WILD_CARD_SPIN_AIM) {
            slot = &self->slots[self->current];
            wantAngle = 0.0f;
            angleStep = 0.9f * g_fDeltaTimeSec;
            if (Timer_Interrupt300()) {
                /* pick the visible target nearest the rack's forward axis */
                numCands = GetAllTargets(candidates);
                bestScore = 999999.9f;
                bestIdx = -1;
                if (self->target != NULL && self->targetTime > 0.0f) {
                    candidates[numCands] = (u8 *)self->target;
                    numCands++;
                }
                one = 1.0f;
                candIter = candidates;
                for (i = 0; i < numCands; candIter++, i++) {
                    hitT = one;
                    if (*candIter == (u8 *)self) {
                        continue;
                    }
                    if (self->player != NULL && *candIter == (u8 *)self->player->car) {
                        continue;
                    }
                    ((void (*)(void *, void *))((PhysicalObject *)*candIter)->vtable[THING_VT_GET_TARGET_POS])(*candIter, candPos);
                    InverseXformVec(self->right, candPos, localPos);
                    score = _fabs(localPos[2] * (localPos[0] * localPos[1]));
                    if (localPos[2] < 1.0f) {
                        continue;
                    }
                    if (_fabs(localPos[0] / localPos[2]) > 1.0f) {
                        continue;
                    }
                    if (RayHitsTerrain(self->position, candPos, &hitT, 0)) {
                        continue;
                    }
                    if (score < bestScore) {
                        bestScore = score;
                        bestIdx = i;
                    }
                }
                if (bestIdx < numCands) {
                    self->target = (PhysicalObject *)candidates[bestIdx];
                } else {
                    self->target = NULL;
                }
            }
            if (self->target != NULL) {
                /* the target's pitch as seen from the spinning node */
                aimMtx = *(Struct64 *)self->right;
                mp = &((M *)self->slots[self->current].matrices)[self->slots[self->current].weapon->info->spinNode];
                ((W2 *)&aimMtx)[6] = mp->p0;
                ((W2 *)&aimMtx)[7] = mp->p1;
                ((void (*)(void *, void *))self->target->vtable[THING_VT_GET_TARGET_POS])(self->target, targetPos2);
                InverseXformVec(&aimMtx, targetPos2, localPos2);
                wantAngle = -atan2(localPos2[1], localPos2[2]);
            }
            if (FloatsEqual(wantAngle, slot->spinAngle, angleStep)) {
                slot->spinAngle = wantAngle;
            } else if (slot->spinAngle > wantAngle) {
                slot->spinAngle -= angleStep;
            } else {
                slot->spinAngle += angleStep;
            }
            angleLimit = 0.017453292f * (f32)slot->weapon->info->spinLimit;
            if (slot->spinAngle > angleLimit) {
                slot->spinAngle = angleLimit;
            } else {
                angleLimit = 0.017453292f * (f32)-(s32)slot->weapon->info->spinLimit;
                if (slot->spinAngle < angleLimit) {
                    slot->spinAngle = angleLimit;
                }
            }
        } else if (slotType == WILD_CARD_SPIN_STICK) {
            owner = self->player;
            if (owner != NULL && owner->controls.stickY != 0) {
                slot = &self->slots[self->current];
                slot->spinAngle = 0.017453292f * ((f32)owner->controls.stickY * g_fDeltaTimeSec) + slot->spinAngle;
                angleLimit = 0.017453292f * (f32)slot->weapon->info->spinLimit;
                if (slot->spinAngle > angleLimit) {
                    slot->spinAngle = angleLimit;
                } else {
                    angleLimit = 0.017453292f * (f32)-(s32)slot->weapon->info->spinLimit;
                    if (slot->spinAngle < angleLimit) {
                        slot->spinAngle = angleLimit;
                    }
                }
            }
        }
        if (self->slots[self->current].state != NULL && self->slots[self->current].highlight < 1.0f) {
            /* a newly selected card swings in */
            f32 axis[4] __attribute__((aligned(16))) = {1.0f, 0.0f, 0.0f, 0.0f};
            GenerateQuaternion(axis, slerpQuat, 3.1415927f * (self->slots[self->current].highlight - 1.0f));
            QuaternionMult(self->rotation, slerpQuat, slerpQuat2);
            QuaternionToSubMatrix(slerpQuat2, self->right);
        }
        WildcardState_Heartbeat((WildcardState *)&self->slots[self->current], self->right, (s32)self);
    }
    return 1;
}
/* Draws the currently selected wildcard slot of the rack. If the slot's scale is below 1,
   it is drawn with a scale-about-the-rack-position matrix; otherwise drawn normally. */
void WildCardRack_Draw(void *selfArg) {
    WeaponRack *self = selfArg;
    Struct64 scaleMtx __attribute__((aligned(16)));
    Struct64 negTransMtx __attribute__((aligned(16)));
    Struct64 finalMtx __attribute__((aligned(16)));
    Struct64 unusedMtx __attribute__((aligned(16)));
    f32 scale;

    if (self->slots[self->current].active != 0) {
        QuaternionToSubMatrix(self->rotation, self->right);
        scale = self->slots[self->current].highlight;
        if (scale < 1.0f) {
            scaleMtx = g_identity;
            negTransMtx = g_identity;
            unusedMtx = g_identity;
            ((f32 *)&scaleMtx)[10] = scale;
            ((f32 *)&scaleMtx)[5] = scale;
            ((f32 *)&scaleMtx)[0] = scale;
            ((f32 *)&scaleMtx)[12] = self->position[0];
            ((f32 *)&scaleMtx)[13] = self->position[1];
            ((f32 *)&scaleMtx)[14] = self->position[2];
            ((f32 *)&negTransMtx)[12] = -self->position[0];
            ((f32 *)&negTransMtx)[13] = -self->position[1];
            ((f32 *)&negTransMtx)[14] = -self->position[2];
            MultiplyMatrix(&negTransMtx, &scaleMtx, &finalMtx);
            MotionState_Draw2(&self->slots[self->current], &finalMtx, NULL);
        } else {
            MotionState_Draw(&self->slots[self->current]);
        }
    }
}

void WildCardRack_Jettison(void *, u8);
/* Jettisons all 12 wild card slots of the given rack. */
int WildCardRack_JettisonAll(void *rack) {
    u32 slot;
    if (rack != 0) {
        for (slot = 0; slot < WEAPON_RACK_SLOTS; slot++) {
            WildCardRack_Jettison(rack, (u8)slot);
        }
    }
}

/* Empties a slot and selects the last slot that still holds a card. */
inline void WildCardRack_Jettison(void *rackPtr, u8 slotIndex) {
    WeaponRack *rack = rackPtr;
    s32 i;
    f32 zero;

    if (rack->slots[slotIndex].active == 0) {
        return;
    }

    rack->slots[slotIndex].weapon = 0;
    zero = 0.0f;
    rack->slots[slotIndex].active = 0;

    for (i = 0; i < WEAPON_RACK_SLOTS; i++) {
        if (rack->slots[i].weapon != 0 && rack->slots[i].active != 0) {
            rack->current = (u8)i;
            rack->slots[i].highlight = zero;
        }
    }
}

/* Adds `amount` of an item to the rack: stacks onto an existing slot holding the same item type (clamped to the item's max), otherwise fills a free slot. */
void WildCardRack_Add(void *rackPtr, WildCardScript *item, s32 amount) {
    u32 i;
    s8 found = 0;
    WeaponRack *self = rackPtr;
    s8 freeSlot = self->current;

    if (self->flags & WEAPON_RACK_SINGLE_CARD) {
        /* one card at a time: anything else replaces the current one */
        if (self->slots[self->current].weapon != NULL) {
            if (self->slots[self->current].weapon->info == item->info) {
                if (self->slots[self->current].ammo == 0) {
                    self->slots[self->current].mode = WEAPON_SLOT_MODE_FIRE;
                    self->slots[self->current].stateTime = self->slots[self->current].state->times[1];
                }
                self->slots[self->current].ammo += (s16)amount;
                if (self->slots[self->current].ammo > (s16)item->info->maxAmmo) {
                    self->slots[self->current].ammo = item->info->maxAmmo;
                }
                found = 1;
            } else {
                WildCardRack_Jettison(rackPtr, self->current);
            }
        }
    } else {
        for (i = 0; i < WEAPON_RACK_SLOTS; i++) {
            if (self->slots[i].weapon != NULL && self->slots[i].weapon->info == item->info) {
                if (self->slots[i].ammo == 0) {
                    self->slots[i].mode = WEAPON_SLOT_MODE_FIRE;
                    self->slots[i].stateTime = self->slots[i].state->times[1];
                }
                self->slots[i].ammo += (s16)amount;
                if (self->slots[i].ammo > (s16)item->info->maxAmmo) {
                    self->slots[i].ammo = item->info->maxAmmo;
                }
                found = 1;
                if (self->current != i) {
                    self->current = i;
                    self->slots[i].highlight = 0.0f;
                }
                break;
            }
            if (self->slots[i].weapon == NULL || self->slots[i].state == NULL) {
                freeSlot = i;
            }
        }
    }
    if (found == 0) {
        WeaponRackSlot *newSlot;
        self->slots[freeSlot].state = item->info->firstState;
        newSlot = &self->slots[freeSlot];
        self->slots[freeSlot].ammo = amount;
        if (self->slots[freeSlot].ammo > (s16)item->info->maxAmmo) {
            self->slots[freeSlot].ammo = item->info->maxAmmo;
        }
        self->slots[freeSlot].weapon = item;
        newSlot->unk24 = 0.0f;
        MotionState_Init(newSlot, 0);
        if (newSlot->state != NULL) {
            if (newSlot->state->reloads != 0) {
                self->slots[freeSlot].stateTime = *newSlot->state->reloadTime;
                self->slots[freeSlot].mode = WEAPON_SLOT_MODE_RELOAD;
            } else {
                self->slots[freeSlot].stateTime = newSlot->state->times[1];
            }
            self->slots[freeSlot].refilled = 1;
            self->slots[freeSlot].spinAngle = self->slots[freeSlot].highlight = 0.0f;
            self->current = freeSlot;
        }
    }
}
/* Checks whether any selected player already carries this pickup. triggerLists holds two
   counted lists: the item placements, then the vehicle placements of the players. */
s32 TriggerItemPickup(u32 *triggerLists) {
    u32 pickupIndex;
    u32 playerIndex;
    u32 playerListIndex = triggerLists[0] + 1;
    ItemPlacement *pickupPlacement;
    PlayerCar *playerCar;
    u8 *rackSlot;
    WildCardScript *heldItem;
    u32 slotIndex;
    u32 rack;
    u32 found;

    for (pickupIndex = 0; pickupIndex < triggerLists[0]; pickupIndex++) {
        pickupPlacement = (ItemPlacement *)triggerLists[pickupIndex + 1];
        for (playerIndex = 0; playerIndex < triggerLists[playerListIndex]; playerIndex++) {
            found = 0;
            playerCar = ((VehiclePlacement *)triggerLists[playerIndex + playerListIndex + 1])->car;
            if (playerCar != 0) {
                if (Thing_HasThing((u32)playerCar, (s32)pickupPlacement->thing) != 0)
                    return 1;
                rack = ThingManagerList_GetByType(playerCar->slaves, THING_KIND_WILD_CARD_RACK);
                /* rackSlot steps one slot at a time; slots[0] is the current one */
                rackSlot = (u8 *)rack;
                for (slotIndex = 0; rack != 0 && slotIndex < WEAPON_RACK_SLOTS; rackSlot += (s32)sizeof(WeaponRackSlot), slotIndex++) {
                    heldItem = ((WeaponRack *)rackSlot)->slots[0].weapon;
                    if (heldItem != 0 && ((WildCardScript *)pickupPlacement->def)->info == heldItem->info)
                        found = 1;
                }
                if (found != 0)
                    return 1;
            }
        }
    }
    return 0;
}

/* Returns 1 if a slot's card lies in [rangeStart, rangeEnd) (data about to be unloaded). */
int WildCardRack_Invalidate(u8 *rack, u32 rangeStart, u32 rangeEnd) {
    s32 slotIndex;
    for (slotIndex = 0; slotIndex < WEAPON_RACK_SLOTS; slotIndex++) {
        u32 definitionAddress = (u32)((WeaponRack *)rack)->slots[slotIndex].weapon;
        if (definitionAddress >= rangeStart && definitionAddress < rangeEnd) return 1;
    }
    return 0;
}

void Thing_PreMove();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* The wild card rack's class table (THING_VT_* slots). */
void *g_wildCardRackVTable[18] = {
    WildCardRack_Init, WildCardRack_Release, Thing_PreMove, WildCardRack_Move, WildCardRack_Draw,
    Thing_GetMass, Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
