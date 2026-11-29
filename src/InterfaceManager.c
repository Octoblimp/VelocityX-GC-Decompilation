/* Interface: the menu and HUD interface manager. */

#include "common.h"
#include "colorkey.h"
#include "interface.h"
#include "target_arrow.h"
#include "world.h"
#include "physical_object.h"
#include "gfx.h"
#include "radar_blip.h"
#include "thing_params.h"
#include "datapack.h"

extern void *g_curMusicPackName;
extern s32 g_curMusicPackID;
extern s8 g_bUnloadMusicPack;
s32 InterfaceManager_PlayEvent(Interface *, InterfaceObject *, InterfaceEvent *, u16);
void Player_GetInterfaceInfo();
s32 InterfaceManager_ProcessInput(Interface *, InterfaceObject *, InterfaceEventList *);
u32 InterfaceManager_KeyPress(Interface *,s32,u8);
typedef struct InterfacePointerSlot { u8 *value; } InterfacePointerSlot;
void InterfaceManager_SetMissionObjectiveText();
void InterfaceManager_SetObjectText(u8 *,u32 *);
typedef struct InterfaceDebugString { char text[512]; } InterfaceDebugString;
extern s32 g_pInterfaceToEnd;
extern s32 g_playerIndex;
extern s8 g_bMemoryCardHWHack;
extern f32 g_floatZero_803C80C8;
void InterfaceManager_AddInterfaceToRender(s32, u32);
void GameSettings_GetSaveGameName(void *);
#define IM_ADDOBJ_RET void
IM_ADDOBJ_RET InterfaceManager_AddObject(Interface *self, InterfaceObjectDesc *desc);
void InterfaceManager_PreprocessInterface(void *interfaceMgr);
void GSI_VehicleItemSelection();
void ArmageddonDropShip();
void TitleScreen_Interface();
typedef struct { s32 *name; s32 id; s32 handle; } IfacePackEntry;
typedef struct ObjectAllocationFlag { s8 value; u8 pad[11]; } ObjectAllocationFlag;
typedef struct ObjectAllocationSize { u32 value; u8 pad[8]; } ObjectAllocationSize;
void InterfaceManager_SetObjectReactive();
void SongManager_StopBKSong(void);
/* .rodata image of a local vector initialiser, copied where it is used; an initialised local moves the copy (codegen differs) */
extern f32 lbl_800CCFA0[4];
extern f32 lbl_800CCFB0[4];
extern f32 g_crosshairHalfSize;
extern f32 g_screenWidth;
extern f32 g_screenHeight;
void InterfaceManager_SetObjectState();
void InterfaceManager_CheckConditions();
void InterfaceManager_ExecuteActions();
void InterfaceManager_MoveObject(Interface *mgr, InterfaceObject *obj, InterfaceInfo *stats, f32 dt);
void SubMatrixToQuaternion(void *, void *);
f32 RandomAdd(f32, f32);
f64 sin(f64);
f32 Gfx_GetProjectionMatrix(void);
void SetOrientation(f32 *, f32, f32, f32);
u32 GameSettings_GetCodeVariable();
extern u8 g_zeroVector[];
void *memcpy();
void strcpy();
u32 strlen();
int sprintf(void *, void *, ...);
void *Gfx_Add2DRectangle(void);
f32 ArcTan(f32, f32);
void PSVECNormalize(f32 *, f32 *);
extern s32 g_numInterfaceObjectAllocations;
extern s32 g_numInterfaceObjectsAllocated;
extern u8 g_objectAllocations[];
extern u8 g_MasterInterfaceObjectList[];
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
extern f32 RandomAdd(f32, f32);
extern u32 g_iDeltaTimeMS;
void Thing_Release();
void XformVec(void *, void *, void *);
void MultiplyMatrix(void *, void *, void *);
extern f32 g_fDeltaTimeMS;
typedef struct Vec4Local {
    f32 x, y, z, w;
} Vec4Local;
extern u8 g_carAVTable[];
extern u8 g_zeroVector[32];
void StateProgressionManager_RestartCurrentLevel(void);
s32 StateManager_QueueChange();
typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;
extern u8 g_interface[];
extern s32 g_playerMessage1;
extern s32 g_playerMessage2;
extern s32 g_playerMessage3;
void InterfaceManager_SetLoadState(void *, s32);
void Gfx_DrawGeometry();
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
void *ThingManager_DARYL_CreateThing(s32, void *);
void InterfaceManager_MoveInterface(Interface *, f32);
extern u8 g_TargetArrow[];
extern s32 g_interfaceRenderOrder[];
extern s32 g_numInterfacesToRender;
void InterfaceManager_RenderInterface(void *);
extern void SetMusicVol();
u32 GameSettings_GetCodeVariable(s32, s32);
void InterfaceManager_ReleaseAllInterfaces();
void *memset(void *, int, unsigned long);
s32 StateManager_CurrState(void);
s32 SoundAudioSample_Play(s32 sample);
void SoundAudioSample_Set(void *self, s32 mode, s32 value);
void SetMusicVol();
void SongManager_PlaySong(void);
void *memset(void *, int, u32);
extern void Thing_Release();
s32 strcmp();
typedef struct Vec4F64 { f64 lo, hi; } Vec4F64;
void SinCos(f32, f32 *, f32 *);
void InterfaceManager_ReleaseInterface(u32);
#pragma optimization_level 3
#pragma use_lmw_stmw on
static inline void InterfaceManager_BackupRelease(void) {
    extern u8 g_interface[];
    extern u8 g_TargetArrow[];
    extern s32 g_pInterfaceToEnd;
    u32 i;
    for (i = 0; i < INTERFACE_MAX; ++i) {
        if (((Interface *)g_interface)[i].numObjects) InterfaceManager_ReleaseInterface(i);
    }
    g_pInterfaceToEnd = 0;
    ((TargetArrowState *)g_TargetArrow)->targetPos = 0;
    ((TargetArrowState *)g_TargetArrow)->overridePos = 0;
    ((TargetArrowState *)g_TargetArrow)->targetEntity = 0;
    ((TargetArrowState *)g_TargetArrow)->navIndex = -1;
    ((TargetArrowState *)g_TargetArrow)->navTimerMS = 0;
}
void ExtractScaleKey(ScaleKeyList *list, ScaleKeyState *state, f32 dt);
void ExtractActiveKey(ActiveKeyTrack *track, ActiveKeyState *s, f32 dt);
void ExtractUVKey(UVKeySet *set, UVTracker *b, f32 dt);
void ExtractTextureKey(TextureTrack *track, TextureKeyState *state, f32 dt);
void GameSettings_SetDefaultControllerState();
void GameSettings_ResetControllerConfig();
void GameSettings_SetCodeVariable();
s32 GameSettings_GetGameType(void);
void GameSettings_SetDefaultControllerState(void);
void GameSettings_ResetControllerConfig(s32 controllerIndex);
void GameSettings_SetCodeVariable(s32 variable, s32 indexIn, s32 valueIn);
u32 GameSettings_GetCodeVariable(s32 varId, s32 indexIn);
void GameSettings_GetLoadedProgression(s32 *out_progress_a, s32 *out_progress_b);
void GameSettings_SetSaveGameName(u32 *name_indices);
char *GameSettings_GetActiveMemoryCardFileName(s8 allowEmpty, s32 fileNumber, char *newFileName);
char *GameSettings_GetActiveMemoryCardLevelDetails(void);
u8 GameSettings_SaveGeneralGameData(void);
u8 GameSettings_SaveGame(void);
u8 GameSettings_LoadGame(void);
u8 GameSettings_FormatMemoryCard(void);
u8 GameSettings_DeleteGameFile(void);

#define g_allocs ((InterfaceAllocation *)g_objectAllocations)
#define g_masterObjects ((InterfaceObject *)g_MasterInterfaceObjectList)
/* Field `f` of allocation i + k, through a one-field view of the table (keeps each field's
   address computed separately, as the original code did). */
#define ALLOC_FREE(k, i) (((ObjectAllocationFlag *)&g_allocs[k].free)[i].value)
#define ALLOC_COUNT(k, i) (((ObjectAllocationSize *)&g_allocs[k].count)[i].value)
#define ALLOC_START(k, i) (((ObjectAllocationSize *)&g_allocs[k].start)[i].value)
/* Hands out `count` consecutive objects: from the first free block big enough (splitting
   off the rest, after merging neighbouring free blocks), else from the end of the list. */
void *InterfaceManager_GetInterfaceObjects(u32 count) {
    InterfaceAllocation *b, *a;
    InterfaceObject *obj;
    u32 j, sum, i;
    s32 idx;

    for (i = 0; (u32)g_numInterfaceObjectAllocations != 0 && i < (u32)g_numInterfaceObjectAllocations - 1; i++) {
        a = &g_allocs[i];
        if (a->free != 0) {
            j = i + 1;
            sum = 0;
            b = &g_allocs[j];
            while (j < (u32)g_numInterfaceObjectAllocations && (b->free != 0 || b->count == 0)) {
                sum += b->count;
                memset(b, 0, sizeof(InterfaceAllocation));
                b++;
                j++;
            }
            i = j - 1;
            a->count += sum;
        }
    }
    a = g_allocs;
    for (i = 0; i < (u32)g_numInterfaceObjectAllocations; a++, i++) {
        if (a->free != 0 && a->count >= count) {
            if (i + 1 < (u32)g_numInterfaceObjectAllocations && (ALLOC_FREE(1, i) != 0 || ALLOC_COUNT(1, i) == 0)) {
                /* split: the rest becomes the next (free) block */
                ALLOC_FREE(0, i) = 0;
                idx = g_allocs[i].start;
                obj = &g_masterObjects[idx];
                ALLOC_START(1, i) = count + idx;
                obj->allocIndex = idx;
                ALLOC_COUNT(1, i) = ALLOC_COUNT(0, i) - count;
                ALLOC_FREE(1, i) = 1;
                ALLOC_COUNT(0, i) = count;
                return obj;
            } else {
                /* g_allocs[i].free = 0; idx = g_allocs[i].start; (written out: the field form compiles differently) */
                *(s8 *)(g_objectAllocations + i * sizeof(InterfaceAllocation) + 8) = 0;
                idx = ((s32 *)g_objectAllocations)[i * 3];
                obj = &g_masterObjects[idx];
                obj->allocIndex = idx;
                return obj;
            }
        }
    }
    if ((u32)g_numInterfaceObjectAllocations + count > INTERFACE_MAX_OBJECTS) return NULL;
    if ((u32)g_numInterfaceObjectAllocations >= INTERFACE_MAX_ALLOCATIONS) return NULL;
    idx = g_numInterfaceObjectsAllocated;
    j = g_numInterfaceObjectAllocations++;
    g_numInterfaceObjectsAllocated += count;
    obj = &g_masterObjects[idx];
    obj->allocIndex = idx;
    ALLOC_START(0, j) = obj->allocIndex;
    ALLOC_COUNT(0, j) = count;
    ALLOC_FREE(0, j) = 0;
    return obj;
}
/* Resets the interface manager: clears the allocation counters, gives each
   interface slot its index, and resets the target arrow and player messages. */
void InterfaceManager_Init(void) {
    extern u8 g_interface[];
    extern u8 g_TargetArrow[];
    extern s32 g_numInterfaceObjectsAllocated;
    extern s32 g_numInterfaceObjectAllocations;
    extern s32 g_pInterfaceToEnd;
    extern s32 g_playerMessage3;
    extern s32 g_playerMessage2;
    extern s32 g_playerMessage1;
    extern s32 g_numInterfacesToRender;
    u32 slot;

    g_numInterfaceObjectsAllocated = 0;
    g_numInterfaceObjectAllocations = 0;
    g_numInterfacesToRender = 0;
    g_pInterfaceToEnd = 0;
    for (slot = 0; slot < 18; slot++) {
        ((Interface *)g_interface)[slot].numObjects = 0;
        ((Interface *)g_interface)[slot].index = slot;
    }
    ((TargetArrowState *)g_TargetArrow)->targetPos = 0;
    g_playerMessage1 = 0;
    ((TargetArrowState *)g_TargetArrow)->overridePos = 0;
    ((TargetArrowState *)g_TargetArrow)->targetEntity = 0;
    ((TargetArrowState *)g_TargetArrow)->navIndex = -1;
    ((TargetArrowState *)g_TargetArrow)->navTimerMS = 0;
    g_playerMessage2 = 0;
    g_playerMessage3 = 0;
}

/* Selects which texture the radar blip uses. */
void InterfaceManager_SetRadarBlip(u16 textureIndex) {
    extern s32 g_radarTextureIndex;
    g_radarTextureIndex = (s32) textureIndex;
}

/* Sets the controller port an interface listens to, and that of its child interfaces
   (except those that belong to one player). */
void InterfaceManager_SetInput(s32 index, s32 port)
{
    u32 i;
    Interface *ifaces = (Interface *)g_interface;

    ifaces[index].port = port;
    ifaces[index].inputSet = 1;
    for (i = 0; i < ifaces[index].numObjects; i++) {
        switch (((Interface *)g_interface)[index].objects[i].desc->kind) {
        case IKIND_CHILD:
        case IKIND_PLAYER_CHILD:
            if (((Interface *)g_interface)[index].objects[i].desc->source != ISRC_PLAYER) {
                InterfaceManager_SetInput(((Interface *)g_interface)[index].objects[i].childInterface, port);
            }
            break;
        }
    }
}
void InterfaceManager_RemoveInterfaceFromRender();
void Gfx_FontManager_ReleaseFont(s32);
void SoundSequence_Stop(void *);
void InterfaceManager_RestoreMissionObjString(void *);
void SongManager_StopBKSong(void);
void Trigger_InterfaceEnd(void *);
void InterfaceHasEnded(u32);
/* Writes the persistent constant variables back into the screen's variable definitions. */
static inline void InterfaceManager_RestoreObjectData(Interface *iface) {
    u32 i;
    u8 *saved;
    u32 offset;
    i = 0;
    saved = (u8 *)iface;
    offset = i;
    for (; i < iface->desc->vars->count; i++) {
        InterfaceVarList *base = iface->desc->vars;
        InterfaceVarDef *entry = (InterfaceVarDef *)((u8 *)base->defs + offset);
        if (entry->source == IVAR_CONSTANT && entry->persist != 0)
            entry->value = ((Interface *)saved)->vars[0];
        offset += sizeof(InterfaceVarDef);
        saved += sizeof(s32); /* steps through vars[] */
    }
}

/* Releases interface slot `interfaceIdx`: runs its close callback, releases the resources
   held by each of its objects (nested interfaces, fonts, sounds), frees its object allocation
   and marks the slot unused. */
void InterfaceManager_ReleaseInterface(u32 interfaceIdx) {
    extern u8 g_interface[];
    extern s8 g_bUnloadMusicPack;
    extern void *g_curMusicPackName;
    extern s32 g_curMusicPackID;
    extern s32 g_numInterfaceObjectAllocations;
    extern s32 g_numInterfaceObjectsAllocated;
    extern u8 g_objectAllocations[];
    InterfaceObject *objects;
    Interface *iface;
    InterfaceHandler onClose;
    u32 objOffset, objIdx;
    int allocIdx;
    u32 ifaceOffset;
    u32 unused;

    if (interfaceIdx >= INTERFACE_MAX || (iface = (Interface *)(g_interface + (ifaceOffset = interfaceIdx * sizeof(Interface))))->numObjects == 0) return;
    {
    InterfaceManager_RemoveInterfaceFromRender(interfaceIdx);
    onClose = iface->callback;
    if (onClose != 0) {
        struct {
            InterfaceMessage m;
            u8 pad44[4];
        } msg;
        msg.m.id = iface->index;
        msg.m.type = INTERFACE_MSG_DONE;
        msg.m.event = 0;
        msg.m.keys = 0;
        msg.m.target = 0;
        msg.m.objectId = 0;
        msg.m.handled = 0;
        onClose(&msg.m);
    }
    objIdx = 0;
    for (objOffset = 0; objIdx < iface->numObjects; objIdx++) {
        InterfaceObject *obj = (InterfaceObject *)((u8 *)iface->objects + objOffset);
        if (obj->thing != NULL && (obj->type == IOBJ_MODEL || obj->type == IOBJ_THING)) {
            obj->thing = NULL;
            obj->thingCreated = 0;
        } else if (obj->type == IOBJ_CHILD) {
            u32 childIdx = obj->childInterface;
            if (&((Interface *)g_interface)[childIdx] != iface) InterfaceManager_ReleaseInterface(childIdx);
        } else if (obj->type == IOBJ_TEXT) {
            Gfx_FontManager_ReleaseFont(obj->font);
        } else if (obj->type == IOBJ_DIALOG) {
            if (obj->voice != 0) SoundSequence_Stop(obj->voiceSound);
            FileStreaming_ReleaseAllDataPacks(9, 1);
        }
        if (obj->source == ISRC_MISSION_OBJECTIVE) {
            InterfaceManager_RestoreMissionObjString(obj);
        }
        objOffset += sizeof(InterfaceObject);
    }

    InterfaceManager_RestoreObjectData(iface);

    if (g_bUnloadMusicPack != 0 && g_curMusicPackName != 0) {
        SongManager_StopBKSong();
        FileStreaming_GetPackID(g_curMusicPackName, 0xa, g_curMusicPackID);
        FileStreaming_ReleaseAllDataPacks(0xa, 1);
        g_curMusicPackName = 0;
    }

    Trigger_InterfaceEnd(iface->desc);
    InterfaceHasEnded(interfaceIdx);

    /* give the objects back */
    objects = ((Interface *)((u32)g_interface + ifaceOffset))->objects;
    if (objects != 0) {
        allocIdx = g_numInterfaceObjectAllocations - 1;
        while (allocIdx >= 0) {
            InterfaceAllocation *entry = &g_allocs[allocIdx];
            if ((u32)objects->allocIndex == (u32)entry->start) break;
            allocIdx--;
        }
        if (allocIdx != -1) {
            InterfaceAllocation *entry = (InterfaceAllocation *)(g_objectAllocations + allocIdx * sizeof(InterfaceAllocation));
            u32 start = ((u32 *)g_objectAllocations)[allocIdx * 3];
            u32 len = entry->count;
            if (g_numInterfaceObjectsAllocated == start + len) {
                /* the last block: shrink the list, and drop the free blocks before it */
                g_numInterfaceObjectsAllocated -= len;
                g_numInterfaceObjectAllocations--;
                while ((u32)g_numInterfaceObjectAllocations != 0 &&
                    ((&g_allocs[g_numInterfaceObjectAllocations])[-1].free != 0 ||
                    (&g_allocs[g_numInterfaceObjectAllocations])[-1].count == 0)) {
                    entry = &g_allocs[g_numInterfaceObjectAllocations];
                    g_numInterfaceObjectsAllocated -= entry[-1].count;
                    memset(&g_allocs[g_numInterfaceObjectAllocations - 1], 0, sizeof(InterfaceAllocation));
                    g_numInterfaceObjectAllocations--;
                }
            } else {
                entry->free = 1;
            }
            objects->allocIndex = -1;
        }
    }
    iface->numObjects = 0;
    }
}
/* Releases every active interface slot, then resets the target arrow and the pending-end interface pointer. */
void InterfaceManager_ReleaseAllInterfaces(void) {
    extern u8 g_interface[];
    extern u8 g_TargetArrow[];
    extern s32 g_pInterfaceToEnd;
    u32 slot;

    for (slot = 0; slot < 0x12; slot++) {
        if (((Interface *)g_interface)[slot].numObjects != 0) {
            InterfaceManager_ReleaseInterface(slot);
        }
    }

    ((TargetArrowState *)g_TargetArrow)->targetPos = 0;
    g_pInterfaceToEnd = 0;
    ((TargetArrowState *)g_TargetArrow)->overridePos = 0;
    ((TargetArrowState *)g_TargetArrow)->targetEntity = 0;
    ((TargetArrowState *)g_TargetArrow)->navIndex = -1;
    ((TargetArrowState *)g_TargetArrow)->navTimerMS = 0;
}
void InterfaceManager_ReleaseInterface(u32);
/* Releases every in-use interface slot that is not paused. */
void InterfaceManager_ReleaseAllUnpausedInterfaces(void) {
    extern u8 g_interface[];
    u32 i;

    for (i = 0; i < 0x12; i++) {
        Interface *slot = (Interface *)(g_interface + i * sizeof(Interface));
        if (slot->numObjects != 0 && slot->paused == 0) {
            InterfaceManager_ReleaseInterface(i);
        }
    }
}
/* Sets the callback routine of the interface slot at the given index. */
void InterfaceManager_SetCallBackRoutine(s32 interfaceIndex, InterfaceHandler callback) {
    extern u8 g_interface[];
    ((Interface *)g_interface)[interfaceIndex].callback = callback;
}

/* Sets the info callback of the interface slot at slotIndex. */
void InterfaceManager_SetInfoCallBackRoutine(s32 slotIndex, InterfaceHandler callback) {
    extern u8 g_interface[];
    ((Interface *)g_interface)[slotIndex].infoCallback = callback;
}

/* Sets the paused flag on an interface and recursively on all its child-interface entries (type 6). */
void InterfaceManager_PauseInterface(s32 paused, s32 interfaceIndex) {
    u32 i;
    Interface *ifaces = (Interface *)g_interface;
    ifaces[interfaceIndex].paused = paused;
    for (i = 0; i < ifaces[interfaceIndex].numObjects; i++) {
        if (((Interface *)g_interface)[interfaceIndex].objects[i].type == IOBJ_CHILD) {
            InterfaceManager_PauseInterface(paused, ((Interface *)g_interface)[interfaceIndex].objects[i].childInterface);
        }
    }
}
/* Counts the interface slots in g_interface that are in use (non-zero first word). */
s32 InterfaceManager_GetTotalActiveInterfaces(void) {
    extern u8 g_interface[];
    s32 count = 0;
    Interface *slot = (Interface *)g_interface;
    s32 i;
    for (i = 0; i < INTERFACE_MAX; i++) {
        if (slot->numObjects != 0) {
            count++;
        }
        slot++;
    }
    return count;
}

/* Sets the paused flag of every interface slot. */
void InterfaceManager_PauseAllInterface(u8 paused) {
    extern u8 g_interface[];
    Interface *ifaces = (Interface *)g_interface;
    ifaces[0].paused = paused;
    ifaces[1].paused = paused;
    ifaces[2].paused = paused;
    ifaces[3].paused = paused;
    ifaces[4].paused = paused;
    ifaces[5].paused = paused;
    ifaces[6].paused = paused;
    ifaces[7].paused = paused;
    ifaces[8].paused = paused;
    ifaces[9].paused = paused;
    ifaces[10].paused = paused;
    ifaces[11].paused = paused;
    ifaces[12].paused = paused;
    ifaces[13].paused = paused;
    ifaces[14].paused = paused;
    ifaces[15].paused = paused;
    ifaces[16].paused = paused;
    ifaces[17].paused = paused;
}

/* Sets the screen offset (x, y) of interface slot `index` and flags it as offset. */
void InterfaceManager_SetOffset(s32 index, f32 offsetX, f32 offsetY) {
    Interface *slot;
    slot = (Interface *)(g_interface + index * sizeof(Interface));
    slot->hasOffset = 1;
    slot->offset[0] = offsetX;
    slot->offset[1] = offsetY;
}

/* Allocates a free interface slot, initialises it from the interface description, runs its setup callback and returns the slot index (-1 on failure). */
u32 InterfaceManager_Create(s32 descAddr, s32 ownerAddr, InterfaceHandler callback) {
    InterfaceDesc *desc = (InterfaceDesc *)descAddr;
    Player *owner = (Player *)ownerAddr;
    u32 lowest;
    register u32 i;
    s32 idx;
    Interface *iface;
    InterfaceObjectDesc *obj;
    InterfaceObject *ent;
    u32 j;
    InterfaceMessage msg;

    idx = -1;
    lowest = -1;
    iface = NULL;
    if (desc == NULL) return -1;
    if ((u32)desc == (u32)g_pInterfaceToEnd) {
        g_pInterfaceToEnd = 0;
        Trigger_InterfaceEnd(desc);
        return -1;
    }
    for (i = 0; i < INTERFACE_MAX; i++) {
        if (((Interface *)g_interface)[i].numObjects == 0) {
            idx = i;
            iface = &((Interface *)g_interface)[i];
            break;
        }
    }
    if (iface == NULL) return -1;
    iface->objects = InterfaceManager_GetInterfaceObjects(desc->numObjects);
    if (iface->objects == NULL) return -1;
    iface->paused = 0;
    iface->numObjects = 0;
    iface->owner = owner;
    iface->focus = NULL;
    iface->desc = desc;
    iface->next = NULL;
    iface->callback = callback;
    iface->sound = -1;
    iface->hasGeometry = 0;
    iface->isChild = 0;
    iface->playerChild = 0;
    iface->inputSet = 0;
    iface->historyDepth = 0;
    iface->goingBack = 0;
    iface->hasOffset = 0;
    iface->idleEvent = NULL;
    iface->idleTimer = 0.0f;
    iface->infoCallback = NULL;
    iface->hidden = 0;
    iface->dialog = NULL;
    iface->player = g_playerIndex;
    iface->index = idx;
    iface->inputLocked = 0;
    iface->unlockInput = 0;
    iface->settleTimer = 500.0f;
    iface->navigating = 0;
    switch (desc->inputPort) {
    case 1: iface->port = 0; break;
    case 2: iface->port = 1; break;
    case 3: iface->port = 2; break;
    case 4: iface->port = 3; break;
    case 0:
    default: iface->port = -1; break;
    }
    memset(iface->sticks, 0, sizeof(iface->sticks));
    if (desc->renderPriority == 0) desc->renderPriority = 5;
    InterfaceManager_AddInterfaceToRender(idx, desc->renderPriority);
    /* some screens have a built-in handler */
    switch (desc->type) {
    case INTERFACE_TYPE_CAR_SELECT:
        if (GameSettings_GetGameType() == 0) {
            iface->callback = (InterfaceHandler)GSI_VehicleItemSelection;
        } else if (GameSettings_GetGameType() == 1) {
            if (StateManager_CurrState() == 2)
                iface->callback = (InterfaceHandler)GSI_VehicleItemSelection;
            else
                iface->callback = (InterfaceHandler)ArmageddonDropShip;
        }
        GameSettings_SetDefaultControllerState();
        break;
    case INTERFACE_TYPE_ITEM_SELECT:
        if (GameSettings_GetGameType() == 0) {
            iface->callback = (InterfaceHandler)GSI_VehicleItemSelection;
        } else if (GameSettings_GetGameType() == 1) {
            iface->callback = (InterfaceHandler)ArmageddonDropShip;
        }
        GameSettings_SetDefaultControllerState();
        break;
    case INTERFACE_TYPE_TITLE:
        iface->callback = (InterfaceHandler)TitleScreen_Interface;
        break;
    }
    for (i = 0; i < desc->numObjects; i++)
        InterfaceManager_AddObject(iface, &desc->objects[i]);
    InterfaceManager_SetLoadState(iface, INTERFACE_LOAD_INTRO);
    for (i = 0; i < iface->desc->events.count; i++) {
        if (iface->desc->events.events[i].type == IEVENT_IDLE) {
            iface->idleEvent = &iface->desc->events.events[i];
            iface->idleTimer = iface->desc->events.events[i].value;
            break;
        }
    }
    /* focus the selectable object with the lowest selection id */
    for (i = 0; i < iface->numObjects; i++) {
        ent = &iface->objects[i];
        obj = ent->desc;
        if (obj->selectable != 0 && obj->select->id != 0 && obj->select->id < lowest) {
            lowest = obj->select->id;
            iface->focus = ent;
        }
    }
    iface->numVars = 0;
    for (i = 0; i < desc->vars->count && i < INTERFACE_MAX_VARS; i++) {
        InterfaceVarDef *e = desc->vars->defs + i;
        switch (e->source) {
        case IVAR_CONSTANT:
            iface->vars[i] = e->value;
            break;
        case IVAR_CODE: {
            InterfaceCodeRef *code = e->code;
            if (code->index->kind)
                iface->vars[i] = GameSettings_GetCodeVariable(code->variable, iface->vars[code->index->value]);
            else
                iface->vars[i] = GameSettings_GetCodeVariable(code->variable, code->index->value);
            iface->vars[i] += desc->vars->defs[i].value;
            e = desc->vars->defs + i;
            {
                s32 value = iface->vars[i];
                if (value > e->max) {
                    s32 wrapped = value - e->max;
                    wrapped += e->min;
                    iface->vars[i] = wrapped - 1;
                } else if (value < e->min) {
                    iface->vars[i] = e->max - (e->min - value - 1);
                }
            }
            break;
        }
        case IVAR_PLAYER:
            if (owner != NULL)
                iface->vars[i] = owner->playerNumber;
            else
                iface->vars[i] = g_playerIndex;
            break;
        case IVAR_FOCUS:
            if (iface->focus != NULL)
                iface->vars[i] = iface->focus->desc->select->id;
            else
                iface->vars[i] = 0;
            break;
        case IVAR_WORLD:
            if (*(World **)g_worldData != NULL) {
                iface->vars[i] = 0;
                for (j = 0; j < (*(World **)g_worldData)->numCounters; j++) {
                    WorldCounter *counter = (*(World **)g_worldData)->counters[j];
                    if (counter->id == desc->vars->defs[i].value)
                        iface->vars[i] = counter->value;
                }
            }
            break;
        }
        iface->numVars++;
    }
    if (desc->type == INTERFACE_TYPE_SAVE_NAME) GameSettings_GetSaveGameName(iface->vars);
    if (iface->callback != NULL) {
        msg.id = iface->index;
        msg.type = INTERFACE_MSG_START;
        msg.event = desc->type;
        msg.objectId = 0;
        msg.handled = 0;
        msg.listItems = (u32 *)iface->vars;
        iface->callback(&msg);
        /* the handler may pick the object to focus */
        if (msg.objectId != 0) {
            for (i = 0; i < iface->numObjects; i++) {
                ent = &iface->objects[i];
                obj = ent->desc;
                if (obj->selectable != 0 && obj->select->id == msg.objectId)
                    iface->focus = ent;
            }
        }
    }
    InterfaceManager_PreprocessInterface(iface);
    /* the memory-card screen (14 objects): object 9's first event fires after 100 ms */
    if (g_bMemoryCardHWHack && iface->numObjects == 0xE) {
        obj = iface->objects[9].desc;
        if (obj->selectable != 0) {
            obj = (InterfaceObjectDesc *)obj->select;
            if (((InterfaceSelectInfo *)obj)->id == 6 && ((InterfaceSelectInfo *)obj)->events.count == 1) {
                g_bMemoryCardHWHack = 0;
                iface->objects[9].desc->select->events.events->value = 100;
            }
        }
    }
    return idx;
}

extern u8 g_interface[6624];
void InterfaceManager_SetObjectText(u8 *objArg, u32 *textSource);
s32 InterfaceManager_AddFont();
extern s32 g_playerIndex;
extern u8 lbl_800CCD08[]; /* the unit's .rodata initialiser images, one symbol in symbols.txt; read by offset */
/* Appends a new interface object built from a descriptor to the manager's object array,
   initialising its animation keys, parent link and type-specific data (text, fonts, sub-interfaces). */
void InterfaceManager_AddObject(Interface *self, InterfaceObjectDesc *desc) {
    s32 idx;
    InterfaceObject *obj;
    InterfaceImageDef *image;
    InterfaceObjectDesc *objDesc;
    Interface *child;
    s32 parentOff;
    s32 savedPlayerIndex;
    u32 byteOffset;
    u32 i;
    InterfaceDesc **childDesc;

    idx = self->numObjects;
    self->numObjects = idx + 1;
    obj = (InterfaceObject *)((u8 *)self->objects + idx * sizeof(InterfaceObject));
    obj->desc = desc;
    obj->sound = -1;
    obj->thing = NULL;
    obj->thingCreated = 0;
    obj->source = desc->source;
    obj->selectTimerDone = 1;
    obj->textDirty = 1;
    obj->selectTimer = 0;
    obj->linkedThing = NULL;
    obj->speaker = NULL;
    obj->colorValue = 0;
    obj->container = NULL;
    obj->savedText[0] = 0;
    obj->rndTimer = -1;
    obj->rndFalling = 1;
    obj->rndValue = 0.0f;
    obj->rndTarget = 10.0f;
    obj->listIndex = -1;
    obj->voice = 0;
    obj->color.reset = 1;
    obj->scale.reset = 1;
    obj->uv.reset = 1;
    obj->position.reset = 1;
    obj->rotation.reset = 1;
    obj->active.reset = 1;
    obj->textScale.reset = 1;
    obj->textKeys2.reset = 1;
    ExtractColorKey(&obj->desc->tracks->color, &obj->color, 0.0f);
    ExtractScaleKey(&obj->desc->tracks->scale, &obj->scale, 0.0f);
    ExtractScaleKey(&obj->desc->tracks->position, &obj->position, 0.0f);
    ExtractScaleKey(&obj->desc->tracks->rotation, &obj->rotation, 0.0f);
    ExtractUVKey(&obj->desc->tracks->uv, &obj->uv, 0.0f);
    if (obj->source == 1) {
        obj->source = ISRC_NONE;
    }
    parentOff = desc->parentOffset;
    if (parentOff != 0) {
        parentOff += idx;
        if (parentOff > 0) {
            obj->parent = (InterfaceObject *)((u8 *)self->objects + parentOff * sizeof(InterfaceObject));
        }
    } else {
        obj->parent = NULL;
    }
    switch (desc->kind) {
    case IKIND_IMAGE:
        image = desc->data;
        obj->quadFlags = image->quadFlags;
        switch (image->type) {
        case IIMAGE_TEXTURE:
            obj->texture = image->resource;
            obj->type = IOBJ_IMAGE;
            break;
        case IIMAGE_GEOMETRY:
            obj->geometry = (void *)image->resource;
            obj->type = IOBJ_GEOMETRY;
            self->hasGeometry = 1;
            break;
        case IIMAGE_ANIMATED:
            obj->type = IOBJ_ANIMATED_IMAGE;
            obj->frame.reset = 1;
            obj->data = image->frames;
            break;
        }
        break;
    case IKIND_TEXT:
        obj->data = obj->desc->data;
        obj->type = IOBJ_TEXT;
        obj->font = InterfaceManager_AddFont(((InterfaceTextDef *)obj->data)->font);
        InterfaceManager_SetObjectText((u8 *)obj, ((InterfaceTextDef *)obj->data)->text);
        if (obj->source == ISRC_CLEAR_TEXT) {
            obj->text = NULL;
            strcpy(obj->textBuf, lbl_800CCD08);
        }
        break;
    case IKIND_VECTOR_LINES:
        obj->type = IOBJ_VECTOR_LINES;
        break;
    case IKIND_POLYLINE:
        obj->type = IOBJ_POLYLINE;
        break;
    case IKIND_CHILD:
    case IKIND_PLAYER_CHILD:
        savedPlayerIndex = g_playerIndex;
        childDesc = desc->child;
        obj->type = IOBJ_CHILD;
        if (obj->desc->source == ISRC_PLAYER) {
            g_playerIndex = obj->desc->playerPort;
        }
        if (obj->source == ISRC_CHILD_NO_HANDLER) {
            obj->childInterface = InterfaceManager_Create((s32)*childDesc, (s32)self->owner, NULL);
        } else {
            obj->childInterface = InterfaceManager_Create((s32)*childDesc, (s32)self->owner, self->callback);
        }
        if (obj->desc->source == ISRC_PLAYER) {
            g_playerIndex = savedPlayerIndex;
        }
        ((Interface *)g_interface)[obj->childInterface].isChild = 1;
        if (desc->kind == IKIND_PLAYER_CHILD) {
            ((Interface *)g_interface)[obj->childInterface].playerChild = 1;
        }
        child = &((Interface *)g_interface)[obj->childInterface];
        child->parent = self->index;
        i = 0;
        byteOffset = 0;
        for (; i < ((Interface *)g_interface)[obj->childInterface].numObjects; i++) {
            ((InterfaceObject *)((u8 *)((Interface *)g_interface)[obj->childInterface].objects + byteOffset))->container = obj;
            byteOffset += sizeof(InterfaceObject);
        }
        objDesc = obj->desc;
        if (objDesc->source == ISRC_PLAYER) {
            switch (objDesc->playerPort) {
            case 1:
                InterfaceManager_SetInput(obj->childInterface, 0);
                break;
            case 2:
                InterfaceManager_SetInput(obj->childInterface, 1);
                break;
            case 3:
                InterfaceManager_SetInput(obj->childInterface, 2);
                break;
            case 4:
                InterfaceManager_SetInput(obj->childInterface, 3);
                break;
            }
        } else {
            InterfaceManager_SetInput(obj->childInterface, self->port);
        }
        break;
    case IKIND_DIALOG:
        self->dialog = obj;
        obj->type = IOBJ_DIALOG;
        obj->data = obj->desc->data;
        break;
    case IKIND_GRID_BOX:
        obj->type = IOBJ_GRID_BOX;
        obj->data = obj->desc->data;
        obj->font = InterfaceManager_AddFont(((InterfaceGridBoxDef *)obj->data)->font);
        break;
    case IKIND_GUIDE_LINE:
        obj->data = obj->desc->data;
        obj->type = IOBJ_GUIDE_LINE;
        break;
    case IKIND_DEBUG_VARS:
        obj->data = obj->desc->data;
        obj->type = IOBJ_DEBUG_VARS;
        obj->font = InterfaceManager_AddFont(((InterfaceDebugVarsDef *)obj->data)->font);
        break;
    }
}

static inline void InterfaceManager_PreprocessObject(InterfaceObject *o) {
    extern void InterfaceManager_SetMissionObjectiveText(u8 *, WorldObjectiveRef *);
    extern void InterfaceManager_SetObjectText(u8 *, u32 *);
    u32 id;
    WorldObjective *ent;
    WorldObjectiveRef *we;
    World *w;
    u32 j;
    u32 joff;

    switch (o->source) {
    case ISRC_MISSION_OBJECTIVE:
        id = o->desc->id;
        w = *(World **)g_worldData;
        if (w != 0) {
            for (joff = 0, j = 0; j < w->numObjectives; joff += 8, j++) {
                we = (WorldObjectiveRef *)((u8 *)w->objectives + joff);
                ent = we->objective;
                if (ent->id == id) {
                    if (ent->kind == WORLD_OBJECTIVE_KIND) {
                        InterfaceManager_SetMissionObjectiveText((u8 *)o, we);
                    } else {
                        InterfaceManager_SetObjectText((u8 *)o, 0);
                    }
                    break;
                }
            }
        }
        break;
    }
}

static inline void InterfaceManager_PreprocessObjects(Interface *m, u32 i) {
    u32 moff;

    for (moff = i; i < m->numObjects; moff += sizeof(InterfaceObject), i++) {
        InterfaceManager_PreprocessObject((InterfaceObject *)((u8 *)m->objects + moff));
    }
}

/* Starts the interface's background music pack if it changed, then loads the fonts and
   dialog sound packs for the interface's objects and preprocesses them. */
void InterfaceManager_PreprocessInterface(void *interfaceMgr) {
    typedef struct { u32 handle; DataPack *pack; } PackSlot;
    extern void *g_curMusicPackName;
    extern s32 g_curMusicPackID;
    extern s32 g_numInterfaceDialogSoundPacks;
    extern s32 g_curInterfaceDialogSoundPack;
    extern s32 g_curInterfaceDialogSoundIndex;
    extern PackSlot g_interfaceDialogSoundPacks[];
    extern s32 InterfaceManager_AddFont();
    Interface *m = interfaceMgr;
    u32 off;
    u32 i;
    u32 totalSize;
    DialogScript *objTable;
    InterfaceMusic *musicInfo;
    DialogSpeaker *obj;
    DialogLine *entry;
    u32 handle;
    DataPack *pack;
    PackSlot *slot;

    musicInfo = m->desc->music;
    if (musicInfo != 0 && musicInfo->name != 0) {
        if (g_curMusicPackName == 0 || strcmp(g_curMusicPackName, musicInfo->name) != 0
            || g_curMusicPackID != m->desc->music->id) {
            SongManager_StopBKSong();
            if (g_curMusicPackName != 0) {
                FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(g_curMusicPackName, 0xa, g_curMusicPackID), 0xa);
            }
            musicInfo = m->desc->music;
            FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(musicInfo->name, 0xa, musicInfo->id, 0), 0xa, 1);
            SongManager_PlaySong();
            SetMusicVol((u32)(32767.0f * m->desc->musicVolume));
            g_curMusicPackName = m->desc->music->name;
            g_curMusicPackID = m->desc->music->id;
        }
    }
    g_curInterfaceDialogSoundIndex = g_curInterfaceDialogSoundPack = g_numInterfaceDialogSoundPacks = off = 0;
    if (m->dialog != 0) {
        objTable = m->dialog->data;
        totalSize = 0;
        for (i = 0; i < objTable->count; off += 0x20, i++) {
            obj = ((DialogLine *)((u8 *)objTable->lines + off))->speaker;
            if (obj != 0) {
                if (obj->font == 0) {
                    continue;
                }
                ((DialogLine *)((u8 *)objTable->lines + off))->speaker->fontIndex = InterfaceManager_AddFont(obj->font);
            }
            entry = (DialogLine *)((u8 *)objTable->lines + off);
            if (entry->voicePack == 0 || (u32)g_numInterfaceDialogSoundPacks >= 0xf || totalSize >= 1000000) {
                continue;
            }
            handle = FileStreaming_LoadDataPack(entry->voicePack, 9, entry->voice, 0);
            pack = FileStreaming_InitializeDataPack(handle, 9, 1);
            slot = &g_interfaceDialogSoundPacks[g_numInterfaceDialogSoundPacks];
            g_numInterfaceDialogSoundPacks++;
            slot->handle = handle;
            slot->pack = pack;
            totalSize += pack->soundSize; /* sample data */
            g_curInterfaceDialogSoundIndex = i + 1;
        }
    }
    g_curInterfaceDialogSoundPack = 0;
    InterfaceManager_PreprocessObjects(m, 0);
}
/* Shows a fixed string (copied into the object, at most INTERFACE_TEXT_MAX characters) in a text object. */
void InterfaceManager_SetObjectString(char *objArg, char *str) {
    InterfaceObject *obj = (InterfaceObject *)objArg;
    FontDef *font = ((InterfaceTextDef *)obj->data)->font;
    obj->textDirty = 1;
    obj->position.reset = 1;
    obj->color.reset = 1;
    obj->textScale.reset = 1;
    obj->textKeys2.reset = 1;
    obj->textShown = 0;
    obj->textDelay = font->charDelay;
    obj->textLen = 0;
    obj->textBuf[0] = 0;
    obj->textSource = NULL;
    obj->text = NULL;
    obj->paragraph = 0;
    if (str) {
        if (strlen(str) > INTERFACE_TEXT_MAX) strncpy(obj->textBuf, str, INTERFACE_TEXT_MAX);
        else strcpy(obj->textBuf, str);
        obj->textLen = strlen(str);
        if (obj->textDelay == 0) obj->textShown = obj->textLen;
        if (((InterfaceTextDef *)obj->data)->paragraph) obj->paragraph = 1;
    }
}
/* Points an interface text object (objArg) at a new string source (*textSource is the string, NULL = empty)
 * and resets its length, shown-length and flags from the object's text style. */
void InterfaceManager_SetObjectText(u8 *objArg, u32 *textSource) {
    InterfaceObject *obj = (InterfaceObject *)objArg;
    u32 str;
    FontDef *font;

    if (textSource != NULL) {
        font = ((InterfaceTextDef *)obj->data)->font;
        obj->textDirty = 1;
        obj->color.reset = 1;
        obj->scale.reset = 1;
        obj->position.reset = 1;
        obj->textScale.reset = 1;
        obj->textKeys2.reset = 1;
        obj->textShown = 0;
        obj->textDelay = font->charDelay;
        obj->textLen = 0;
        obj->textBuf[0] = 0;
        obj->textSource = textSource;
        obj->text = NULL;
        obj->paragraph = 0;
        str = *textSource;
        if (str != 0) {
            obj->text = (char *)str;
            obj->textLen = strlen((char *)str);
            if (obj->textDelay == 0) {
                obj->textShown = obj->textLen;
            }
            if (((InterfaceTextDef *)obj->data)->paragraph != 0) {
                obj->paragraph = 1;
            }
        }
    }
}

static inline u32 InterfaceManager_GetLoadStateOf(u32 index) {
    return ((Interface *)g_interface)[index].loadState;
}

/* Ends the interface at `index`: starts its outro. */
void InterfaceManager_EndInterface(s32 index) {
    Interface *interface = (Interface *)(g_interface + index * sizeof(Interface));
    if (interface != NULL) {
        InterfaceManager_SetLoadState(interface, INTERFACE_LOAD_OUTRO);
    }
}
/* Switches an interface to a new load state (intro, outro or active): resets its timer, stops
   the current sound, puts every object into the matching state (and child interfaces into the
   same load state), and starts the state's sound. A per-player child interface follows the
   load state of its parent instead. */
void InterfaceManager_SetLoadState(void *iface, s32 newState) {
    InterfaceObject *obj;
    u32 i;
    u32 off;
    s32 state = newState;
    Interface *self = iface;

    if (self->isChild != 0 && self->playerChild != 0) {
        if (self->loadState == ((Interface *)g_interface)[self->parent].loadState) {
            goto exit;
        }
        state = ((Interface *)g_interface)[self->parent].loadState;
        goto block_5;
    } else {
        goto block_5;
    }
exit:
    return;
block_5:
    self->timer = 0;
    if (self->sound < (u32)-1) {
        SoundSequence_Stop((void *)self->sound);
    }
    self->sound = -1;
    switch (state) {
    case INTERFACE_LOAD_INTRO:
        self->loadState = state;
        i = 0;
        off = 0;
        for (; i < self->numObjects; off += sizeof(InterfaceObject), i++) {
            InterfaceManager_SetObjectState(self, (InterfaceObject *)((u8 *)self->objects + off), INTERFACE_STATE_ENTER, 0);
            obj = (InterfaceObject *)((u8 *)self->objects + off);
            if (obj->type == IOBJ_CHILD) {
                if (((Interface *)g_interface)[obj->childInterface].playerChild != 0) {
                    InterfaceManager_SetLoadState(&((Interface *)g_interface)[obj->childInterface], state);
                }
                obj = (InterfaceObject *)((u8 *)self->objects + off);
                ((Interface *)g_interface)[obj->childInterface].hidden = obj->hidden;
            }
        }
        self->timer = self->desc->introTime;
        if (self->desc->introSound != 0) {
            self->sound = (u32)SoundSequence_Play(self->desc->introSound, 0);
        }
        break;
    case INTERFACE_LOAD_OUTRO:
        off = 0;
        self->loadState = state;
        i = off;
        for (; off < self->numObjects; i += sizeof(InterfaceObject), off++) {
            InterfaceManager_SetObjectState(self, (InterfaceObject *)((u8 *)self->objects + i), INTERFACE_STATE_EXIT, 0);
            obj = (InterfaceObject *)((u8 *)self->objects + i);
            if (obj->type == IOBJ_CHILD) {
                if (((Interface *)g_interface)[obj->childInterface].playerChild != 0) {
                    InterfaceManager_SetLoadState(&((Interface *)g_interface)[obj->childInterface], state);
                }
                obj = (InterfaceObject *)((u8 *)self->objects + i);
                ((Interface *)g_interface)[obj->childInterface].hidden = obj->hidden;
            }
        }
        self->timer = self->desc->outroTime;
        if (self->desc->outroSound != 0) {
            self->sound = (u32)SoundSequence_Play(self->desc->outroSound, 0);
        }
        break;
    case INTERFACE_LOAD_ACTIVE:
        off = 0;
        self->loadState = state;
        i = off;
        for (; off < self->numObjects; i += sizeof(InterfaceObject), off++) {
            InterfaceManager_SetObjectState(self, (InterfaceObject *)((u8 *)self->objects + i), INTERFACE_STATE_NORMAL, 0);
            obj = (InterfaceObject *)((u8 *)self->objects + i);
            if (obj->type == IOBJ_CHILD) {
                if (((Interface *)g_interface)[obj->childInterface].playerChild != 0) {
                    InterfaceManager_SetLoadState(&((Interface *)g_interface)[obj->childInterface], state);
                }
                obj = (InterfaceObject *)((u8 *)self->objects + i);
                ((Interface *)g_interface)[obj->childInterface].hidden = obj->hidden;
            }
        }
        if (self->focus != NULL) {
            InterfaceManager_SetObjectReactive(self, 0, self->focus->desc->select->id);
        }
        if (self->desc->activeSound != 0) {
            self->sound = (u32)SoundSequence_Play(self->desc->activeSound, 0);
        }
        break;
    }
}
/* Switches an interface object to a new state (0-5, or 100 = idle/disabled): indexes the first
   entry of each state type in the object's descriptor, stops the old sound/thing, then starts the
   new state's sequence, sound and actions, and finally refreshes conditions and movement. */
void InterfaceManager_SetObjectState(manager, object, state, unused)
Interface *manager;
InterfaceObject *object;
s32 state;
s32 unused;
{
    s32 off;
    InterfaceObjectDesc *desc;
    u32 i;
    InterfaceStateAnim *seq;
    InterfaceSelectInfo *list;
    InterfaceStateEntry *stateEntry;
    s32 index;
    u32 n0, n1, n2, n3, n5;
    u32 lim;

    n0 = 0; n1 = 0; n2 = 0; n3 = 0; n5 = 0; lim = 0;
    if (object) {
        object->hidden = off = 0;
        i = 0;
        object->state = state;
        object->desc->firstState[INTERFACE_STATE_DEFAULT] = -1;
        object->desc->firstState[INTERFACE_STATE_NORMAL] = -1;
        object->desc->firstState[INTERFACE_STATE_SELECTED] = -1;
        object->desc->firstState[INTERFACE_STATE_PRESSED] = -1;
        object->desc->firstState[INTERFACE_STATE_ENTER] = -1;
        object->desc->firstState[INTERFACE_STATE_EXIT] = -1;
        /* record the first entry index of each state (the ENTER count is never advanced) */
        for (; i < (desc = object->desc)->numStates; off += sizeof(InterfaceStateEntry), i++) {
            switch (((InterfaceStateEntry *)((u8 *)desc->states + off))->state) {
            case INTERFACE_STATE_DEFAULT: if (n0 <= lim) desc->firstState[0] = i; n0++; break;
            case INTERFACE_STATE_NORMAL: if (n1 <= lim) desc->firstState[1] = i; n1++; break;
            case INTERFACE_STATE_SELECTED: if (n2 <= lim) desc->firstState[2] = i; n2++; break;
            case INTERFACE_STATE_PRESSED: if (n3 <= lim) desc->firstState[3] = i; n3++; break;
            case INTERFACE_STATE_ENTER: if (n1 <= lim) desc->firstState[4] = i; break;
            case INTERFACE_STATE_EXIT: if (n5 <= lim) desc->firstState[5] = i; n5++; break;
            }
        }
        if ((u32)object->sound != 0xffffffff) {
            SoundSequence_Stop((void *)object->sound);
            object->sound = -1;
        }
        if (object->thing) {
            Thing_Release(object->thing);
            object->thing = NULL;
            object->thingCreated = 0;
        }
        switch (state) {
        case INTERFACE_STATE_HIDDEN:
            object->hidden = 1;
            object->textDirty = 0;
            object->selectTimer = 0;
            object->selectTimerDone = 1;
            object->anim = NULL;
            return;
    case INTERFACE_STATE_ENTER:
        desc = object->desc;
        i = desc->firstState[4];
        if (i == 0xffffffff) {
            object->hidden = 1;
            object->textDirty = 0;
            object->anim = NULL;
            return;
        }
        stateEntry = desc->states + (s32)i;
        object->anim = stateEntry->anim;
        object->selectTimer = 0;
        object->selectTimerDone = 1;
        desc = object->desc;
        index = desc->firstState[4];
        stateEntry = desc->states + index;
        seq = stateEntry->anim;
        if (seq->sound) object->sound = SoundSequence_Play(seq->sound, 0);
        InterfaceManager_ExecuteActions(manager, &object->anim->actions);
        break;
    case INTERFACE_STATE_EXIT:
        desc = object->desc;
        i = desc->firstState[5];
        if (i == 0xffffffff) {
            object->hidden = 1;
            object->textDirty = 0;
            object->anim = NULL;
            return;
        }
        stateEntry = desc->states + (s32)i;
        object->anim = stateEntry->anim;
        object->selectTimer = 0;
        object->selectTimerDone = 1;
        desc = object->desc;
        index = desc->firstState[5];
        stateEntry = desc->states + index;
        seq = stateEntry->anim;
        if (seq->sound) object->sound = SoundSequence_Play(seq->sound, 0);
        InterfaceManager_ExecuteActions(manager, &object->anim->actions);
        break;
    case INTERFACE_STATE_DEFAULT:
        desc = object->desc;
        i = desc->firstState[0];
        if (i == 0xffffffff) {
            object->hidden = 1;
            object->textDirty = 0;
            object->anim = NULL;
            return;
        }
        stateEntry = desc->states + (s32)i;
        object->anim = stateEntry->anim;
        object->selectTimer = 0;
        object->selectTimerDone = 1;
        desc = object->desc;
        index = desc->firstState[0];
        stateEntry = desc->states + index;
        seq = stateEntry->anim;
        if (seq->sound) object->sound = SoundSequence_Play(seq->sound, 0);
        InterfaceManager_ExecuteActions(manager, &object->anim->actions);
        break;
    case INTERFACE_STATE_NORMAL:
        desc = object->desc;
        i = desc->firstState[1];
        if (i == 0xffffffff) {
            InterfaceManager_SetObjectState(manager, object, INTERFACE_STATE_DEFAULT, 0);
            object->state = INTERFACE_STATE_NORMAL;
            return;
        }
        stateEntry = desc->states + (s32)i;
        object->anim = stateEntry->anim;
        object->selectTimer = 0;
        object->selectTimerDone = 1;
        desc = object->desc;
        index = desc->firstState[1];
        stateEntry = desc->states + index;
        seq = stateEntry->anim;
        if (seq->sound) object->sound = SoundSequence_Play(seq->sound, 0);
        InterfaceManager_ExecuteActions(manager, &object->anim->actions);
        break;
    case INTERFACE_STATE_SELECTED:
        desc = object->desc;
        i = desc->firstState[2];
        if (i == 0xffffffff) {
            InterfaceManager_SetObjectState(manager, object, INTERFACE_STATE_NORMAL, 0);
        if (object->desc->select) {
            object->selectTimerDone = 0;
            for (i = 0, off = 0; i < (list = object->desc->select)->events.count; off += sizeof(InterfaceEvent), i++) {
                object->selectTimer = ((InterfaceEvent *)((u8 *)list->events.events + off))->value;
                if (object->selectTimer) break;
            }
        } else {
            object->selectTimer = 0;
            object->selectTimerDone = 1;
        }
            object->textDirty = 0;
            return;
        }
        stateEntry = desc->states + (s32)i;
        object->anim = stateEntry->anim;
        if (object->desc->select) {
            object->selectTimerDone = 0;
            for (i = 0, off = 0; i < (list = object->desc->select)->events.count; off += sizeof(InterfaceEvent), i++) {
                object->selectTimer = ((InterfaceEvent *)((u8 *)list->events.events + off))->value;
                if (object->selectTimer) break;
            }
        } else {
            object->selectTimer = 0;
            object->selectTimerDone = 1;
        }
        desc = object->desc;
        index = desc->firstState[2];
        stateEntry = desc->states + index;
        seq = stateEntry->anim;
        if (seq->sound) object->sound = SoundSequence_Play(seq->sound, 0);
        InterfaceManager_ExecuteActions(manager, &object->anim->actions);
        break;
    case INTERFACE_STATE_PRESSED:
        desc = object->desc;
        i = desc->firstState[3];
        if (i == 0xffffffff) {
            InterfaceManager_SetObjectState(manager, object, INTERFACE_STATE_SELECTED, 0);
            object->textDirty = 0;
            return;
        }
        stateEntry = desc->states + (s32)i;
        object->anim = stateEntry->anim;
        manager->loadState = INTERFACE_LOAD_PRESSED;
        desc = object->desc;
        index = desc->firstState[3];
        stateEntry = desc->states + index;
        manager->timer = stateEntry->value;
        if (object->desc->select) {
            object->selectTimerDone = 0;
            object->selectTimer = object->desc->select->events.events->value;
        } else {
            object->selectTimer = 0;
            object->selectTimerDone = 1;
        }
        if (!manager->timer) object->hidden = 1;
        desc = object->desc;
        index = desc->firstState[3];
        stateEntry = desc->states + index;
        seq = stateEntry->anim;
        if (seq->sound) object->sound = SoundSequence_Play(seq->sound, 0);
        InterfaceManager_ExecuteActions(manager, &object->anim->actions);
        break;
        }
        object->color.reset = 1;
        object->scale.reset = 1;
        object->uv.reset = 1;
        object->position.reset = 1;
        object->rotation.reset = 1;
        object->active.reset = 1;
        object->textScale.reset = 1;
        object->textKeys2.reset = 1;
        object->textDirty = 1;
        InterfaceManager_CheckConditions(manager, object);
        InterfaceManager_MoveObject(manager, object, NULL, g_floatZero_803C80C8);
    }
}
typedef struct InterfaceLinkThing {
    u8 pad_00[0x10];
    u32 id;
} InterfaceLinkThing;
typedef struct InterfaceLinkObject {
    u8 pad_000[0x25C];
    InterfaceLinkThing *thing;
    u8 pad_260[0x28];
    s32 link;
    u8 pad_28C[0x300 - 0x28C];
} InterfaceLinkObject;
/* For interface slot `slotIndex`, finds every object whose thing has id `thingId` and sets that object's link to `link`. */
void InterfaceManager_LinkThingToObject(s32 slotIndex, u32 thingId, s32 link) {
    InterfaceLinkObject *obj;
    Interface *slot;
    u32 i;

    slot = (Interface *)(g_interface + (slotIndex * 0x170));
    if (slot != 0) {
        for (i = 0; i < slot->numObjects; i++) {
            obj = (InterfaceLinkObject *)slot->objects + i;
            if (thingId == obj->thing->id) {
                obj->link = link;
            }
        }
    }
}


/* Updates all active UI interfaces each frame (dispatching heartbeat events and
 * advancing interface animations) and updates the target arrow's countdown timer
 * and tracked target position. */
void InterfaceManager_Heartbeat(void) {
    extern u8 g_interface[];
    extern u8 g_TargetArrow[];
    Interface *iface;
    u32 i;
    f32 deltaTimeMS = g_fDeltaTimeMS;

    for (i = 0; i < INTERFACE_MAX; i++) {
        iface = (Interface *)(g_interface + i * sizeof(Interface));
        if (iface->numObjects == 0 || iface->paused != 0 || iface->hidden != 0) {
            continue;
        }
        if (iface->callback != NULL) {
            InterfaceMessage msg;
            msg.id = iface->index;
            msg.type = INTERFACE_MSG_HEARTBEAT;
            msg.event = iface->desc->type;
            iface->callback(&msg);
        }
        InterfaceManager_MoveInterface(iface, deltaTimeMS);
    }

    if (((TargetArrowState *)g_TargetArrow)->navTimerMS > 0) {
        ((TargetArrowState *)g_TargetArrow)->navTimerMS -= g_iDeltaTimeMS;
    }
    if (((TargetArrowState *)g_TargetArrow)->targetEntity != NULL) {
        PhysicalObject *target = ((TargetArrowState *)g_TargetArrow)->targetEntity;
        Player *driver = target->player;
        if (driver != NULL) {
            PlayerCar *car = driver->car;
            if (car != NULL) {
                ((TargetArrowState *)g_TargetArrow)->targetPos = car->position;
                return;
            }
        }
        ((TargetArrowState *)g_TargetArrow)->targetPos = target->position;
    }
}

/* The variable definitions of an interface's current screen. */
static inline InterfaceVarList *InterfaceManager_GetVarTable(Interface *self) {
 InterfaceDesc *config = self->desc;
 return config->vars;
}

static inline s32 InterfaceAbsInt(s32 x) { return __abs(x); }

/* Interface.vars[k], addressed by byte offset from the interface (keeps the original codegen). */
#define INTERFACE_VAR_OFFSET(k) (0x98 + (k) * sizeof(s32))
#define INTERFACE_VAR_AT(self, offset) (*(s32 *)((u8 *)(self) + (offset)))
static inline s32 InterfaceManager_GetVar(Interface *self, u32 offset) { return INTERFACE_VAR_AT(self, offset); }
static inline InterfaceVarDef *InterfaceVar_Row(InterfaceVarDef *defs, u32 index) { return &defs[index]; }

/* Adds a navigation adjustment to interface variable k, wrapping it around its [min, max].
   ((s32 *)defs)[k*13+1] and [k*13+2] are defs[k].min and defs[k].max. */
static inline void InterfaceManager_ApplyNavDelta(Interface *self, u32 k, s32 delta) {
 u32 offset; InterfaceVarDef *defs; InterfaceVarDef *row; s32 value; s32 limit;
 offset=INTERFACE_VAR_OFFSET(k);
 INTERFACE_VAR_AT(self,offset)+=delta;
 value=InterfaceManager_GetVar(self,offset);
 defs=InterfaceManager_GetVarTable(self)->defs;
 row=InterfaceVar_Row(defs,k);
 if(value>(limit=row->max)) INTERFACE_VAR_AT(self,offset)=((s32 *)defs)[k*13+1] + (InterfaceAbsInt(value-limit) - 1);
 else if(value<(limit=row->min)) INTERFACE_VAR_AT(self,offset)=((s32 *)defs)[k*13+2]-(InterfaceAbsInt(value-limit)-1);
}

/* Per-frame update of one interface: runs the idle event, counts down the intro/outro/pressed
   timers (an ended outro switches to the next screen, keeping the back history), updates its
   objects, and when active refreshes the live variables, applies left/right adjustments and
   moves the focus between selectable objects. */
void InterfaceManager_MoveInterface(Interface *self, f32 dt) {
 InterfaceInfo info;
 InterfaceMessage loadEvent;
 InterfaceMessage event;
 u32 i,j,k;
 InterfaceObject *obj,*nextobj,*oldobj;
 InterfaceObjectDesc *desc;
 InterfaceVarDef *v;
 InterfaceCodeRef *code;
 ActionOperand *operand;
 InterfaceSelectInfo *sel;
 InterfaceNavAdjust *adj;
 u16 id;
 u16 oldid;
 u16 direction;
 u16 firstid;
 s8 changed, key0,key1,key2,key3;
 if (!self->numObjects) return;
 if (self->unlockInput) { self->inputLocked=0; self->unlockInput=0; }
 { f32 remaining=self->idleTimer;
 if(remaining!=g_floatZero_803C80C8) {
  if(dt<remaining) self->idleTimer=remaining-dt;
  else { self->idleTimer=g_floatZero_803C80C8; InterfaceManager_PlayEvent(self,0,self->idleEvent,0xffff); }
 }
 }
 switch(self->loadState) {
 case INTERFACE_LOAD_INTRO:
  if((f32)self->timer>dt) self->timer-=(u32)dt;
  else {
   self->timer=0; InterfaceManager_SetLoadState(self,INTERFACE_LOAD_ACTIVE);
   if(self->callback) {
    loadEvent.id=self->index; loadEvent.type=INTERFACE_MSG_ACTIVE;
    loadEvent.event=0; loadEvent.keys=0;
    loadEvent.target=0; loadEvent.objectId=0; loadEvent.handled=0;
    self->callback(&loadEvent);
   }
  } break;
 case INTERFACE_LOAD_OUTRO:
  if((f32)self->timer>dt) self->timer-=(u32)dt;
  else {
   self->timer=0;
   if(self->sound<0xffffffff) SoundSequence_Stop((void *)self->sound);
   if(self->next) {
    /* switch to the next screen in a fresh slot, carrying the back history over */
    u8 count=self->historyDepth, back=self->goingBack, selection=0, flags=self->nextFlags;
    u32 input=self->port;
    Interface *other; InterfaceDesc *config=self->desc;
    if(self->focus) selection=self->focus->desc->select->id;
    if(g_curMusicPackName) {
     InterfaceMusic *music=self->next->music;
     if(music && music->name) {
      if(strcmp(g_curMusicPackName,music->name)==0 && g_curMusicPackID==self->next->music->id) g_bUnloadMusicPack=0;
     } else g_bUnloadMusicPack=0;
    }
    InterfaceManager_ReleaseInterface(self->index);
    self->numObjects=1; /* keep the slot from being reused by Create */
    i=InterfaceManager_Create((s32)self->next,(s32)self->owner,self->callback);
    other=(Interface *)(g_interface+i*sizeof(Interface));
    memcpy(other->history,self->history,0xc); memcpy(other->historyFocus,self->historyFocus,sizeof(self->historyFocus));
    self->numObjects=0; g_bUnloadMusicPack=1;
    if(!other->inputSet) InterfaceManager_SetInput(other->index,input);
    if(!back) {
     /* going forward: push this screen (or cut the history back to it) */
     for(i=0;i<count;++i) if((u32)other->history[i]==(u32)self->desc) { count=(u8)i; break; }
     other->history[(u32)(u8)count]=config;
     other->historyFocus[(u32)(u8)count]=selection;
     other->historyDepth=(u8)(count + 1);
    } else {
     /* going back: refocus the object that was selected there */
     u8 saved=other->historyFocus[count];
     for(i=0;i<other->numObjects;i++) {
      obj=&other->objects[i];
      desc=obj->desc;
      if(desc->selectable && desc->select->id==saved) {
       other->focus=obj;
       for(j=0;j<other->desc->vars->count && j<INTERFACE_MAX_VARS;j++) {
        v=&other->desc->vars->defs[j];
        switch(v->source) {case IVAR_FOCUS: if(other->focus) other->vars[j]=other->focus->desc->select->id; else other->vars[j]=0;break;}
       } break;
      }
     }
     other->historyDepth=count;
    }
    if(flags&INTERFACE_EXIT_ENTER) InterfaceManager_SetLoadState(other,INTERFACE_LOAD_ACTIVE);
    return;
   } else if(!self->isChild) { InterfaceManager_ReleaseInterface(self->index); return; }
  } break;
 case INTERFACE_LOAD_PRESSED:
  if((f32)self->timer>dt) self->timer-=(u32)dt;
  else {
   InterfaceManager_SetObjectState(self,self->focus,INTERFACE_STATE_SELECTED,0);
   if(self->next) {
    InterfaceManager_SetLoadState(self,INTERFACE_LOAD_OUTRO);
    if(self->nextFlags&INTERFACE_EXIT_NOW) {self->timer=0;return;}
   } else InterfaceManager_SetLoadState(self,INTERFACE_LOAD_ACTIVE);
  } break;
 }
 memset(&info,0,sizeof(info)); info.id=self->index;
 if(self->owner) Player_GetInterfaceInfo((u32)self->owner,&info);
 else if(self->infoCallback) self->infoCallback((InterfaceMessage *)&info);
 for(i=0;i<self->numObjects;i++) {
  obj=&self->objects[i];
  if(!obj->hidden) {
   /* a selected object's timed events */
   sel=obj->desc->select;
   if(sel && (f32)obj->selectTimer>dt) obj->selectTimer-=(u32)dt;
   else if(sel && !obj->selectTimerDone) {
    obj->selectTimer=0; self->objects[i].selectTimerDone=1;
 obj=&self->objects[i];
 sel=obj->desc->select;
    {
    u32 j;
    for(j=0;j<sel->events.count;j++) {
     /* obj->desc->select, spelled so that it is reloaded (not shared with sel) */
     if(!obj->hidden && ((InterfaceSelectInfo **)((InterfaceObjectDesc **)obj)[0x25c / 4])[0x44 / 4]->events.events[j].value) {
      InterfaceManager_PlayEvent(self,obj,sel->events.events,0xffff);
      obj=&self->objects[i];
      obj->selectTimer=obj->desc->select->events.events[j].value;
      self->objects[i].selectTimerDone=0; break;
     }
    }
    }
   }
  }
  InterfaceManager_MoveObject(self,&self->objects[i],&info,dt);
 }
 if((self->loadState==INTERFACE_LOAD_ACTIVE || self->loadState==INTERFACE_LOAD_INTRO) && self->settleTimer>0.0f) {
  if(self->settleTimer>dt) {
   self->settleTimer-=(f32)(u32)dt;
   for(i=0;i<self->numObjects;i++) InterfaceManager_CheckConditions(self,&self->objects[i]);
   return;
  } else self->settleTimer=0.0f;
 }
 if(self->loadState!=INTERFACE_LOAD_ACTIVE) return;
 if(self->settleTimer!=0.0f) return;
 oldobj=self->focus;
 oldid=0; direction=0; changed=0;
 if(oldobj && oldobj->hidden) {
  /* the focus was hidden: move it to the visible object with the lowest selection id */
  u32 min=0xffffffff; InterfaceObject *best=0; InterfaceObject *candidate;
  u32 from=oldobj->desc->select->id;
  for(i=0;i<self->numObjects;i++) {
   candidate=&self->objects[i];
   desc=candidate->desc;
   if(!candidate->hidden && ((desc=candidate->desc)->selectable) && desc->select->id && desc->select->id<min) {min=desc->select->id;best=candidate;}
  }
  if(min!=0xffffffff) {self->focus=best;InterfaceManager_SetObjectReactive(self,from,min);}
 }

 /* refresh the live variables */
 for(i=0;i<self->numVars;i++) {
  v=&self->desc->vars->defs[i];
  if(v->live) switch(v->source) {
  case IVAR_CONSTANT: case IVAR_PLAYER: break;
  case IVAR_CODE: {code=v->code; operand=code->index;
 if(operand->kind) self->vars[i]=GameSettings_GetCodeVariable(code->variable,self->vars[operand->value]);
 else self->vars[i]=GameSettings_GetCodeVariable(code->variable,operand->value);
 self->vars[i]+=self->desc->vars->defs[i].value;
 v=&self->desc->vars->defs[i];
 if(self->vars[i]>v->max) {
 s32 min=v->min;s32 excess=self->vars[i]-v->max;
 self->vars[i]=(excess - 1)+min;
 }
 else if(self->vars[i]<v->min) self->vars[i]=v->max-((v->min-self->vars[i])-1);} break;
  case IVAR_FOCUS:
   if(self->focus) self->vars[i]=self->focus->desc->select->id; else self->vars[i]=0;
   break;
  case IVAR_WORLD:
   if(*(World **)g_worldData) {
    WorldCounter *counter;
    u32 j;
    for(j=0;j<(*(World **)g_worldData)->numCounters;j++) {
    counter=(*(World **)g_worldData)->counters[j];
    if(counter->id==self->desc->vars->defs[i].value) self->vars[i]=(s32)counter->value;
   }
   } break;
  }
 }
 key0=InterfaceManager_KeyPress(self,self->port,4); /* input.h KEY_UP */
 key1=InterfaceManager_KeyPress(self,self->port,5); /* input.h KEY_DOWN */
 key2=InterfaceManager_KeyPress(self,self->port,2); /* input.h KEY_LEFT */
 key3=InterfaceManager_KeyPress(self,self->port,3); /* input.h KEY_RIGHT */
 self->navigating=1;
 /* the focused object's adjustments: a direction key changes a variable */
 for(i=0;self->focus && i<oldobj->desc->select->numAdjusts;i++) {
  u32 navIndex;
  adj=&oldobj->desc->select->adjusts[i];
  navIndex=adj->var;
  if(navIndex<self->numVars) {
   s8 set; s32 val;
   if(key0) {set=adj->absolute[0];val=adj->delta[0];}
   else if(key1) {set=adj->absolute[1];val=adj->delta[1];}
   else if(key2) {set=adj->absolute[2];val=adj->delta[2];}
   else if(key3) {set=adj->absolute[3];val=adj->delta[3];}
   else break;
   if(!set) self->vars[navIndex]+=val; else self->vars[navIndex]=val;
 if(self->vars[navIndex]>(v=&self->desc->vars->defs[navIndex])->max) {
 s32 min=v->min;s32 excess=self->vars[navIndex]-v->max;
 self->vars[navIndex]=(excess - 1)+min;
 }
 else if(self->vars[navIndex]<v->min) self->vars[navIndex]=v->max-((v->min-self->vars[navIndex])-1); changed=1;
  }
 }
 /* code variable 0x1F6 follows the others: refresh it after a change */
 if(changed) for(i=0;i<self->desc->vars->count;i++) {
  v=&self->desc->vars->defs[i];
  if(v->live) switch(v->source) {case IVAR_CODE: if((u32)v->code->variable==0x1f6) {code=v->code; operand=code->index;
 if(operand->kind) self->vars[i]=GameSettings_GetCodeVariable(code->variable,self->vars[operand->value]);
 else self->vars[i]=GameSettings_GetCodeVariable(code->variable,operand->value);
 self->vars[i]+=self->desc->vars->defs[i].value;
 v=&self->desc->vars->defs[i];
 if(self->vars[i]>v->max) {
 s32 min=v->min;s32 excess=self->vars[i]-v->max;
 self->vars[i]=(excess - 1)+min;
 }
 else if(self->vars[i]<v->min) self->vars[i]=v->max-((v->min-self->vars[i])-1);} break;}
 }
 for(i=0;i<self->numObjects;i++) {
  obj=&self->objects[i]; changed=obj->hidden;
  InterfaceManager_CheckConditions(self,obj);
  obj=&self->objects[i];
  if(!obj->hidden && changed) InterfaceManager_MoveObject(self,obj,&info,dt);
 }
 if((u32)0 == InterfaceManager_ProcessInput(self,0,&self->desc->events)) return;
 if(self->loadState!=INTERFACE_LOAD_ACTIVE || !self->focus) return;
 if((u32)0 == InterfaceManager_ProcessInput(self,self->focus,&self->focus->desc->select->events)) {
self->sticks[0].dir[STICK_UP].repeat=0;self->sticks[0].dir[STICK_DOWN].repeat=0;self->sticks[0].dir[STICK_LEFT].repeat=0;self->sticks[0].dir[STICK_RIGHT].repeat=0;self->sticks[1].dir[STICK_UP].repeat=0;self->sticks[1].dir[STICK_DOWN].repeat=0;self->sticks[1].dir[STICK_LEFT].repeat=0;self->sticks[1].dir[STICK_RIGHT].repeat=0;self->sticks[2].dir[STICK_UP].repeat=0;self->sticks[2].dir[STICK_DOWN].repeat=0;self->sticks[2].dir[STICK_LEFT].repeat=0;self->sticks[2].dir[STICK_RIGHT].repeat=0;self->sticks[3].dir[STICK_UP].repeat=0;self->sticks[3].dir[STICK_DOWN].repeat=0;self->sticks[3].dir[STICK_LEFT].repeat=0;self->sticks[3].dir[STICK_RIGHT].repeat=0;self->navigating=0;return;}
 self->navigating=0;self->sticks[0].dir[STICK_UP].repeat=0;self->sticks[0].dir[STICK_DOWN].repeat=0;self->sticks[0].dir[STICK_LEFT].repeat=0;self->sticks[0].dir[STICK_RIGHT].repeat=0;self->sticks[1].dir[STICK_UP].repeat=0;self->sticks[1].dir[STICK_DOWN].repeat=0;self->sticks[1].dir[STICK_LEFT].repeat=0;self->sticks[1].dir[STICK_RIGHT].repeat=0;self->sticks[2].dir[STICK_UP].repeat=0;self->sticks[2].dir[STICK_DOWN].repeat=0;self->sticks[2].dir[STICK_LEFT].repeat=0;self->sticks[2].dir[STICK_RIGHT].repeat=0;self->sticks[3].dir[STICK_UP].repeat=0;self->sticks[3].dir[STICK_DOWN].repeat=0;self->sticks[3].dir[STICK_LEFT].repeat=0;self->sticks[3].dir[STICK_RIGHT].repeat=0;
 /* move the focus the way the key points, skipping hidden objects */
 sel=self->focus->desc->select;
 if((id=sel->nav[0]) && key0) direction=0;
 else if((id=sel->nav[1]) && key1) direction=1;
 else if((id=sel->nav[2]) && key2) direction=2;
 else if((id=sel->nav[3]) && key3) direction=3;
 else id=0;
 if(!id) return;
 firstid=id;
 for(i=0;i<self->numObjects;i++) {
  obj=&self->objects[i];
  desc=obj->desc;
  if(desc->selectable && desc->select->id==id) {
   if(obj->hidden) {
         u32 j,k;

    switch(direction) {
 case 0:
 id=desc->select->nav[0];
 for(j=0;j<oldobj->desc->select->numAdjusts;j++) {
  adj=&oldobj->desc->select->adjusts[j];
  k=adj->var;
  InterfaceManager_ApplyNavDelta(self,k,adj->delta[0]);
  } break;
 case 1:
 id=desc->select->nav[1];
 for(j=0;j<oldobj->desc->select->numAdjusts;j++) {
  adj=&oldobj->desc->select->adjusts[j];
  k=adj->var;
  InterfaceManager_ApplyNavDelta(self,k,adj->delta[1]);
  } break;
 case 2:
 id=desc->select->nav[2];
 for(j=0;j<oldobj->desc->select->numAdjusts;j++) {
  adj=&oldobj->desc->select->adjusts[j];
  k=adj->var;
  InterfaceManager_ApplyNavDelta(self,k,adj->delta[2]);
  } break;
 case 3:
 id=desc->select->nav[3];
 for(j=0;j<oldobj->desc->select->numAdjusts;j++) {
  adj=&oldobj->desc->select->adjusts[j];
  k=adj->var;
  InterfaceManager_ApplyNavDelta(self,k,adj->delta[3]);
  } break;
} if(id==firstid) break; i=-1;
       } else {oldid=self->focus->desc->select->id;nextobj=obj;break;}
  }
 }

 if(oldid) {
  void *sound=self->desc->navSound;
  if(sound) SoundSequence_Play(sound,0);
  if(self->callback) {
   event.id=self->index; event.type=INTERFACE_MSG_EVENT; event.event=direction+IEVENT_NAVIGATE;
   event.keys=0; event.target=0; event.objectId=id;
   event.handled=0;event.allowNav=1;
   self->callback(&event);
   if(!*(s8 *)&event.allowNav) return;
  }
  self->focus=nextobj; InterfaceManager_SetObjectReactive(self,oldid,id);
 }
}
/* Walks every object of an interface. Objects whose reactive target matches offTargetId are
   set to state 1; those matching onTargetId are set to state 2 and take the reactive data of
   their target's first entry. */
void InterfaceManager_SetObjectReactive(Interface *self, u32 offTargetId, u32 onTargetId) {
    u32 i;
    u32 j;
    InterfaceObject *obj;

    for (i = 0; i < self->numObjects; i++) {
        obj = self->objects + i;
        if (obj->desc->selectable != 0 && obj->anim != NULL) {
            if (obj->desc->select->id == offTargetId) {
                InterfaceManager_SetObjectState(self, obj, INTERFACE_STATE_NORMAL, 0);
            }
            if (obj->desc->select->id == onTargetId) {
                InterfaceSelectInfo *select;
                InterfaceManager_SetObjectState(self, obj, INTERFACE_STATE_SELECTED, 0);
                select = obj->desc->select;
                for (j = 0; j < select->events.count; j++) {
                    if (select->events.events->value != 0) {
                        obj->selectTimerDone = 0;
                        obj->selectTimer = obj->desc->select->events.events->value;
                        break;
                    }
                }
            }
        }
    }
}

/* For every object of the interface whose selection id is `id`, switch it to `state`
   (restarting its text if it is a text object); the other objects are hidden. */
void InterfaceManager_SetObjectReference(u8 *self, u32 id, u32 state) {
    s32 off;
    u32 i;
    InterfaceObject *obj;
    u32 *textList;
    u32 text;
    FontDef *textInfo;
    i = 0;
    off = 0;
    while (i < ((Interface *)self)->numObjects) {
        obj = (InterfaceObject *)((u8 *)((Interface *)self)->objects + off);
        {
            InterfaceSelectInfo *ref = obj->desc->select;
            if (ref != 0 && ref->id == id) {
                if (obj->state != state) {
                    InterfaceManager_SetObjectState(self, obj, state, 0);
                    if (obj->type == IOBJ_TEXT) {
                        textList = obj->textSource;
                        if (textList != 0) {
                            /* Restart the text (as InterfaceManager_SetObjectText). */
                            textInfo = ((InterfaceTextDef *)obj->data)->font;
                            obj->textDirty = 1;
                            obj->color.reset = 1;
                            obj->scale.reset = 1;
                            obj->position.reset = 1;
                            obj->textScale.reset = 1;
                            obj->textKeys2.reset = 1;
                            obj->textShown = 0;
                            obj->textDelay = textInfo->charDelay;
                            obj->textLen = 0;
                            obj->textBuf[0] = 0;
                            obj->textSource = textList;
                            obj->text = NULL;
                            obj->paragraph = 0;
                            text = *textList;
                            if (text != 0) {
                                obj->text = (char *)text;
                                obj->textLen = strlen((char *)text);
                                if (obj->textDelay == 0) {
                                    obj->textShown = obj->textLen;
                                }
                                if (((InterfaceTextDef *)obj->data)->paragraph != 0) {
                                    obj->paragraph = 1;
                                }
                            }
                        }
                    }
                }
            } else {
                obj->state = INTERFACE_STATE_DEFAULT;
                obj->hidden = 1;
            }
        }
        off += sizeof(InterfaceObject);
        i++;
    }
}
s8 Input_GetAnalog(s32,s16 *,s16 *,s16 *,s16 *);
s8 Input_KeyPress(s32,u8);
/* Returns a bitmask of controller ports that pressed `key`. Left/right/up/down also fire from
   the analog stick past +-100, then repeat-hold for 250 ms per direction. port -1 checks all
   four ports, -2 none. */
u32 InterfaceManager_KeyPress(Interface *self, s32 port, u8 key)
{
    s16 stickX, stickY, stickZ, stickW;
    s16 a, b, c, d;
    u32 result = 0;
    u8 *p;
    u32 i;

    if (port == -2 || self->inputLocked != 0) return 0;
    switch (port) {
    case -1: {
        for (i = 0; i < 4; i++) {
            if (Input_KeyPress(i, key)) result |= 1 << i;
        }
        if (result == 0) {
            if (key == 3) { /* input.h KEY_RIGHT */
                for (i = 0; i < 4; i++) {
                    if (Input_GetAnalog(i, &stickX, &stickY, &stickZ, &stickW)) {
                        if (stickX > 100 && self->sticks[i].dir[STICK_RIGHT].held == 0 && self->navigating == 0) {
                            self->sticks[i].dir[STICK_RIGHT].held = 1; result |= 1 << i;
                            self->sticks[i].dir[STICK_RIGHT].repeat = 1; self->sticks[i].dir[STICK_RIGHT].holdMs = 250;
                        } else if (self->sticks[i].dir[STICK_RIGHT].repeat != 0) {
                            result |= 1 << i;
                        } else {
                            self->sticks[i].dir[STICK_RIGHT].holdMs -= (s16)g_iDeltaTimeMS;
                            if (self->sticks[i].dir[STICK_RIGHT].holdMs <= 0) {
                                self->sticks[i].dir[STICK_RIGHT].holdMs = 0;
                                self->sticks[i].dir[STICK_RIGHT].held = 0;
                            }
                        }
                    }
                }
            } else if (key == 2) { /* input.h KEY_LEFT */
                for (i = 0; i < 4; i++) {
                    if (Input_GetAnalog(i, &stickX, &stickY, &stickZ, &stickW)) {
                        if (stickX < -100 && self->sticks[i].dir[STICK_LEFT].held == 0 && self->navigating == 0) {
                            self->sticks[i].dir[STICK_LEFT].held = 1; result |= 1 << i;
                            self->sticks[i].dir[STICK_LEFT].repeat = 1; self->sticks[i].dir[STICK_LEFT].holdMs = 250;
                        } else if (self->sticks[i].dir[STICK_LEFT].repeat != 0) {
                            result |= 1 << i;
                        } else {
                            self->sticks[i].dir[STICK_LEFT].holdMs -= (s16)g_iDeltaTimeMS;
                            if (self->sticks[i].dir[STICK_LEFT].holdMs <= 0) {
                                self->sticks[i].dir[STICK_LEFT].holdMs = 0;
                                self->sticks[i].dir[STICK_LEFT].held = 0;
                            }
                        }
                    }
                }
            } else if (key == 4) { /* input.h KEY_UP */
                for (i = 0; i < 4; i++) {
                    if (Input_GetAnalog(i, &stickX, &stickY, &stickZ, &stickW)) {
                        if (stickY > 100 && self->sticks[i].dir[STICK_UP].held == 0 && self->navigating == 0) {
                            self->sticks[i].dir[STICK_UP].held = 1; result |= 1 << i;
                            self->sticks[i].dir[STICK_UP].repeat = 1; self->sticks[i].dir[STICK_UP].holdMs = 250;
                        } else if (self->sticks[i].dir[STICK_UP].repeat != 0) {
                            result |= 1 << i;
                        } else {
                            self->sticks[i].dir[STICK_UP].holdMs -= (s16)g_iDeltaTimeMS;
                            if (self->sticks[i].dir[STICK_UP].holdMs <= 0) {
                                self->sticks[i].dir[STICK_UP].holdMs = 0;
                                self->sticks[i].dir[STICK_UP].held = 0;
                            }
                        }
                    }
                }
            } else if (key == 5) { /* input.h KEY_DOWN */
                for (i = 0; i < 4; i++) {
                    if (Input_GetAnalog(i, &stickX, &stickY, &stickZ, &stickW)) {
                        if (stickY < -100 && self->sticks[i].dir[STICK_DOWN].held == 0 && self->navigating == 0) {
                            self->sticks[i].dir[STICK_DOWN].held = 1; result |= 1 << i;
                            self->sticks[i].dir[STICK_DOWN].repeat = 1; self->sticks[i].dir[STICK_DOWN].holdMs = 250;
                        } else if (self->sticks[i].dir[STICK_DOWN].repeat != 0) {
                            result |= 1 << i;
                        } else {
                            self->sticks[i].dir[STICK_DOWN].holdMs -= (s16)g_iDeltaTimeMS;
                            if (self->sticks[i].dir[STICK_DOWN].holdMs <= 0) {
                                self->sticks[i].dir[STICK_DOWN].holdMs = 0;
                                self->sticks[i].dir[STICK_DOWN].held = 0;
                            }
                        }
                    }
                }
            }
        }
    } break;
    default: {
        if (Input_KeyPress(port, key)) result |= 1 << port;
        if (result == 0) {
            if (key == 3) { /* input.h KEY_RIGHT */
                if (Input_GetAnalog(port, &a, &b, &c, &d)) {
                    if (a > 100 && self->sticks[port].dir[STICK_RIGHT].held == 0 && self->navigating == 0) {
                        self->sticks[port].dir[STICK_RIGHT].held = 1; result |= 1 << port;
                        self->sticks[port].dir[STICK_RIGHT].repeat = 1; self->sticks[port].dir[STICK_RIGHT].holdMs = 250;
                    } else if (self->sticks[port].dir[STICK_RIGHT].repeat != 0) {
                        result |= 1 << port;
                    } else {
                        self->sticks[port].dir[STICK_RIGHT].holdMs -= (s16)g_iDeltaTimeMS;
                        if (self->sticks[port].dir[STICK_RIGHT].holdMs <= 0) {
                            self->sticks[port].dir[STICK_RIGHT].holdMs = 0;
                            self->sticks[port].dir[STICK_RIGHT].held = 0;
                        }
                    }
                }
            } else if (key == 2) { /* input.h KEY_LEFT */
                if (Input_GetAnalog(port, &a, &b, &c, &d)) {
                    if (a < -100 && self->sticks[port].dir[STICK_LEFT].held == 0 && self->navigating == 0) {
                        self->sticks[port].dir[STICK_LEFT].held = 1; result |= 1 << port;
                        self->sticks[port].dir[STICK_LEFT].repeat = 1; self->sticks[port].dir[STICK_LEFT].holdMs = 250;
                    } else if (self->sticks[port].dir[STICK_LEFT].repeat != 0) {
                        result |= 1 << port;
                    } else {
                        self->sticks[port].dir[STICK_LEFT].holdMs -= (s16)g_iDeltaTimeMS;
                        if (self->sticks[port].dir[STICK_LEFT].holdMs <= 0) {
                            self->sticks[port].dir[STICK_LEFT].holdMs = 0;
                            self->sticks[port].dir[STICK_LEFT].held = 0;
                        }
                    }
                }
            } else if (key == 4) { /* input.h KEY_UP */
                if (Input_GetAnalog(port, &a, &b, &c, &d)) {
                    if (b > 100 && self->sticks[port].dir[STICK_UP].held == 0 && self->navigating == 0) {
                        self->sticks[port].dir[STICK_UP].held = 1; result |= 1 << port;
                        self->sticks[port].dir[STICK_UP].repeat = 1; self->sticks[port].dir[STICK_UP].holdMs = 250;
                    } else if (self->sticks[port].dir[STICK_UP].repeat != 0) {
                        result |= 1 << port;
                    } else {
                        self->sticks[port].dir[STICK_UP].holdMs -= (s16)g_iDeltaTimeMS;
                        if (self->sticks[port].dir[STICK_UP].holdMs <= 0) {
                            self->sticks[port].dir[STICK_UP].holdMs = 0;
                            self->sticks[port].dir[STICK_UP].held = 0;
                        }
                    }
                }
            } else if (key == 5) { /* input.h KEY_DOWN */
                if (Input_GetAnalog(port, &a, &b, &c, &d)) {
                    if (b < -100 && self->sticks[port].dir[STICK_DOWN].held == 0 && self->navigating == 0) {
                        self->sticks[port].dir[STICK_DOWN].held = 1; result |= 1 << port;
                        self->sticks[port].dir[STICK_DOWN].repeat = 1; self->sticks[port].dir[STICK_DOWN].holdMs = 250;
                    } else if (self->sticks[port].dir[STICK_DOWN].repeat != 0) {
                        result |= 1 << port;
                    } else {
                        self->sticks[port].dir[STICK_DOWN].holdMs -= (s16)g_iDeltaTimeMS;
                        if (self->sticks[port].dir[STICK_DOWN].holdMs <= 0) {
                            self->sticks[port].dir[STICK_DOWN].holdMs = 0;
                            self->sticks[port].dir[STICK_DOWN].held = 0;
                        }
                    }
                }
            }
        }
    }
    }
    return result;
}
/* Checks the controller keys of each event in `events` (the screen's, or the focused object's
 * when `focus` is set) and plays every event whose key was pressed. Event 31 on the title screen
 * asks each player's car/item-select child interface whether it is ready. Returns 0 if an event
 * stopped processing, 1 otherwise (also 1 at once when `focus` is hidden). */
s32 InterfaceManager_ProcessInput(Interface *self, InterfaceObject *focus, InterfaceEventList *events) {
    extern u8 g_interface[];
    u32 event_idx;
    u32 slot_offset;
    u32 consumed;
    InterfaceEvent *event;

    if (focus != NULL && focus->hidden != 0) {
        return 1;
    }
    for (event_idx = 0; event_idx < events->count; event_idx++) {
        event = &events->events[event_idx];
        consumed = 0;
        switch (event->type) {
        case 1: consumed = InterfaceManager_KeyPress(self, self->port, 6); break;
        case 2: consumed = InterfaceManager_KeyPress(self, self->port, 7); break;
        case 3: consumed = InterfaceManager_KeyPress(self, self->port, 6); break;
        case 4:
            if (StateManager_CurrState() == 5 && GameSettings_GetCodeVariable(0x198, 0)) {
                consumed = 1;
                break;
            }
            consumed = InterfaceManager_KeyPress(self, self->port, 9);
            break;
        case 5: consumed = InterfaceManager_KeyPress(self, self->port, 0xc); break;
        case 6: consumed = InterfaceManager_KeyPress(self, self->port, 0xd); break;
        case 7: consumed = InterfaceManager_KeyPress(self, self->port, 0xf); break;
        case 10: consumed = InterfaceManager_KeyPress(self, self->port, 0xa); break;
        case 11: consumed = InterfaceManager_KeyPress(self, self->port, 0xb); break;
        case 12: consumed = InterfaceManager_KeyPress(self, self->port, 0xe); break;
        case 13: consumed = InterfaceManager_KeyPress(self, self->port, 2); break;
        case 14: consumed = InterfaceManager_KeyPress(self, self->port, 3); break;
        case 15: consumed = InterfaceManager_KeyPress(self, self->port, 4); break;
        case 16: consumed = InterfaceManager_KeyPress(self, self->port, 5); break;
        case 20: consumed = InterfaceManager_KeyPress(self, self->port, 1); break;
        case 21: consumed = InterfaceManager_KeyPress(self, self->port, 0); break;
        case 31:
            if (self->desc->type == INTERFACE_TYPE_TITLE) {
                s8 keep_going = 1;
                u32 slot_idx;
                u32 player_count = 0;
                u32 handled_count = 0;
                slot_idx = 0;
                slot_offset = 0;
                for (; slot_idx < self->numObjects && keep_going; slot_offset += sizeof(InterfaceObject), slot_idx++) {
                    InterfaceObject *slot = (InterfaceObject *)((u8 *)self->objects + slot_offset);
                    if (slot->type == IOBJ_CHILD) {
                        Interface *child = (Interface *)(g_interface + slot->childInterface * sizeof(Interface));
                        u16 type = child->desc->type;
                        if (type == INTERFACE_TYPE_CAR_SELECT || type == INTERFACE_TYPE_ITEM_SELECT) {
                            u8 player = child->player;
                            s32 code_var = GameSettings_GetCodeVariable(0xc9, player);
                            player_count++;
                            if (code_var == 2) {
                                keep_going = 0;
                            } else if (code_var == 3) {
                                Interface *entry = (Interface *)(g_interface + ((InterfaceObject *)((u8 *)self->objects + slot_offset))->childInterface * sizeof(Interface));
                                if (entry->callback != 0) {
                                    InterfaceMessage msg;
                                    msg.id = entry->index;
                                    msg.type = 0xf;
                                    msg.event = event->action->param;
                                    msg.keys = consumed;
                                    msg.target = 0;
                                    msg.objectId = 0;
                                    msg.handled = 0;
                                    msg.nextEvent = 0xffff;
                                    if ((u32)event->action->target != 0) {
                                        msg.nextEvent = *(u16 *)event->action->target;
                                    }
                                    if (self->focus != 0 && self->focus->desc != 0) {
                                        msg.objectId = self->focus->desc->select->id;
                                    }
                                    entry = (Interface *)(g_interface + ((InterfaceObject *)((u8 *)self->objects + slot_offset))->childInterface * sizeof(Interface));
                                    msg.listItems = (u32 *)entry->vars;
                                    entry->callback(&msg);
                                    if (msg.result == 0xb) {
                                        keep_going = 0;
                                    }
                                }
                                handled_count++;
                                consumed |= 1 << (player - 1);
                            }
                        }
                    }
                }
                if (!keep_going || (player_count > 1 && handled_count < 2)) {
                    consumed = 0;
                }
            }
            break;
        }
        if (consumed != 0) {
            if ((u32)InterfaceManager_PlayEvent(self, focus, event, consumed) == 0) {
                return 0;
            }
        }
    }
    return 1;
}
void InterfaceManager_Backup_Key(u8 *ifaceArg, u8 *keyArg, u8 newFlags);
void StateProgressionManager_SetProgressionID(s32 id, s32 state);
s32 ActionEndLevel(u32 *endState);
void StateMovie_SetMovieToPlay(s32 movies);
u8 GameSettings_SaveGame(void);
u8 GameSettings_LoadGame(void);
u8 GameSettings_SaveGeneralGameData(void);
u8 GameSettings_FormatMemoryCard(void);
u8 GameSettings_DeleteGameFile(void);
int ForceIPLReset();
int TitleScreen_RunDemoLoop();
/* PlayEvent helpers: the focused object's selection id into a message, sending a message to
   the interface's handler, and an operand's value (a variable, or the constant itself). */
#define IM_OBJID(self, m) \
    if ((self)->focus != NULL && (self)->focus->desc != NULL) \
        (m).objectId = (self)->focus->desc->select->id;
#define IM_SEND(self, m) { InterfaceHandler fn = (self)->callback; if (fn != NULL) fn(&(m)); }
#define IM_VAR(self, p) ((p)->kind != 0 ? (self)->vars[(p)->value] : (p)->value)
#pragma push
/* Plays an interface event (button/action entry `entry`): sends the matching message to the
   interface, runs the action selected by the action type, then applies the entry's variable adjustments. */
s32 InterfaceManager_PlayEvent(Interface *self, InterfaceObject *obj, InterfaceEvent *entry, u16 keys) {
    u8 result = 0;
    InterfaceEventAction *info;
    u32 i;

    if (obj != NULL && obj->desc->select->noPress == 0 &&
        obj->desc->pressable != 0) {
        InterfaceManager_SetObjectState(self, obj, INTERFACE_STATE_PRESSED, 0);
        result = 1;
    }
    if ((u32)entry->action->sound != 0) {
        SoundSequence_Play((u32)entry->action->sound, 0);
    }
    self->goingBack = 0;
    info = entry->action;
    switch (info->type) {
    case 1:
    case 0x20: {
        InterfaceMessage m;
        if (self->isChild != 0) {
            if (info->type == IEVENT_GOTO_PARENT) {
                self = (Interface *)(g_interface + self->parent * sizeof(Interface));
            } else {
                return;
            }
        }
        m.id = self->index;
        m.type = 0xF;
        m.event = entry->action->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        m.result = 0;
        if ((u16 *)entry->action->target != NULL) {
            m.nextEvent = *(u16 *)entry->action->target;
        }
        IM_OBJID(self, m);
        m.listItems = (u32 *)self->vars;
        IM_SEND(self, m);
        if (m.result == 0xB) {
            break;
        }
        if ((u32)entry->action->sound != 0) {
            SoundSequence_Play((u32)entry->action->sound, 0);
        }
        self->nextFlags = entry->action->exitFlags;
        self->next = entry->action->target;
        if (!result && (u32)self->next != 0) {
            InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
            if (self->nextFlags & 1) {
                self->timer = 0;
                return 0;
            }
        }
        if ((u32)self->next == 0) {
            break;
        }
        return 0;
    }
    case 3: {
        InterfaceMessage m;
        u16 kind = self->desc->type;
        if (kind == 2) {
            if (GameSettings_GetCodeVariable(0xC9, self->player) != 3) {
                return 0;
            }
        } else if (kind == 3) {
            if (GameSettings_GetCodeVariable(0xC9, self->player) != 3) {
                return 0;
            }
        }
        if (self->isChild != 0) {
            return 0;
        }
        m.id = self->index;
        m.type = 0x10;
        m.event = entry->action->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        m.nextEvent = 0xFFFF;
        m.result = 0;
        IM_OBJID(self, m);
        m.listItems = (u32 *)self->vars;
        IM_SEND(self, m);
        if (m.result == 0xB) {
            break;
        }
        if (StateManager_CurrState() == 2) {
            StateManager_QueueChange(0xB);
        }
        InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
        if (self->nextFlags & 1) {
            self->timer = 0;
        }
        return 0;
    }
    case 4: {
        InterfaceMessage m;
        m.id = self->index;
        m.type = 0;
        m.event = info->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        m.result = 0;
        IM_OBJID(self, m);
        IM_SEND(self, m);
        if (m.target != -1 && (u32)entry->action->sound != 0 && m.handled == 0) {
            SoundSequence_Play((u32)entry->action->sound, 0);
        }
        if (m.result == 4) {
            InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
            InterfaceManager_MoveInterface(self, g_floatZero_803C80C8);
            return 1;
        }
        if (m.target == 0) {
            return 1;
        }
        if (m.target != -1) {
            self->nextFlags = entry->action->exitFlags;
            self->next = (InterfaceDesc *)m.target;
            if (!result && (u32)self->next != 0) {
                InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
                if (self->nextFlags & 1) {
                    self->timer = 0;
                    return 0;
                }
            }
            return 0;
        }
    }
    case 2: {
        InterfaceMessage m;
        u32 sel = self->historyDepth;
        m.id = self->index;
        m.type = 0xF;
        m.event = entry->action->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        m.result = 0;
        if (sel != 0) {
            /* the type of the screen to go back to */
            m.nextEvent = self->history[sel - 1]->type;
        } else {
            m.nextEvent = 0xFFFF;
        }
        IM_OBJID(self, m);
        m.listItems = (u32 *)self->vars;
        IM_SEND(self, m);
        if (m.result == 0xB) {
            return 1;
        }
        InterfaceManager_Backup_Key((u8 *)self, (u8 *)entry, entry->action->exitFlags);
        return 0;
    }
    case 6:
    case 7:
    case 8:
    case 9:
    case 30:
    case 10: {
        InterfaceMessage m;
        InterfaceEventAction *in;
        u8 t;
        m.id = self->index;
        in = entry->action;
        t = in->type;
        if (t == 7) {
            u32 e[2];
            e[0] = 4;
            e[1] = in->param;
            ActionEndLevel(e);
            return 1;
        }
        if (t == 8) {
            u32 e[2];
            e[0] = 5;
            e[1] = in->param;
            ActionEndLevel(e);
            return 1;
        }
        if (t == 6 || t == 0x1E) {
            s32 lvl;
            s32 sub;
            if (t == 6) {
                ActionOperand **refs = in->operands;
                lvl = IM_VAR(self, refs[0]);
                if (refs[1]->kind != 0) {
                    sub = self->vars[refs[1]->value];
                } else {
                    sub = refs[1]->value;
                }
            } else {
                GameSettings_GetLoadedProgression(&lvl, &sub);
            }
            StateProgressionManager_SetProgressionID(lvl, sub);
            m.type = 6;
            StateManager_QueueChange(0xB);
            m.result = 4;
        } else if (t == 9) {
            m.type = 9;
            m.event = in->param;
            InterfaceManager_ReleaseInterface(m.id);
            return StateManager_QueueChange(2);
        } else if (t == 10) {
            m.type = 10;
            m.event = in->param;
            StateProgressionManager_RestartCurrentLevel();
        }
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        m.result = 0;
        IM_OBJID(self, m);
        IM_SEND(self, m);
        if (m.target != -1 && (u32)entry->action->sound != 0 && m.handled == 0) {
            SoundSequence_Play((u32)entry->action->sound, 0);
        }
        if (m.result == 4) {
            InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
            InterfaceManager_MoveInterface(self, g_floatZero_803C80C8);
            return 1;
        }
        if (m.target == 0) {
            return 1;
        }
        if (m.target == -1) {
            break;
        }
        self->nextFlags = entry->action->exitFlags;
        self->next = (InterfaceDesc *)m.target;
        if (!result && (u32)self->next != 0) {
            InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
            if (self->nextFlags & 1) {
                self->timer = 0;
                return 0;
            }
        }
        return 0;
    }
    case 13: {
        InterfaceMessage m;
        u8 *q;
        m.id = self->index;
        m.type = 0xD;
        m.event = info->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        IM_OBJID(self, m);
        q = entry->action->args;
        m.selection = q[0];
        m.objectIds[0] = q[1];
        m.objectIds[1] = q[2];
        m.listItems = (u32 *)self->vars;
        IM_SEND(self, m);
        break;
    }
    case 14: {
        InterfaceMessage m;
        m.id = self->index;
        m.type = 0xE;
        m.event = info->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        IM_OBJID(self, m);
        m.selection = *entry->action->args;
        m.listItems = (u32 *)self->vars;
        IM_SEND(self, m);
        break;
    }
    case 11:
        InterfaceManager_ExecuteActions(self, (InterfaceActionList *)info->target);
        break;
    case 15: {
        ActionOperand **refs = info->operands;
        s32 lvl = IM_VAR(self, refs[0]);
        s32 sub = IM_VAR(self, refs[1]);
        StateProgressionManager_SetProgressionID(lvl, sub);
        break;
    }
    case 16: {
        InterfaceMessage m;
        m.id = self->index;
        m.type = 0x11;
        m.event = info->param;
        m.keys = keys;
        m.target = (u32)self->desc;
        m.objectId = 0;
        m.handled = 0;
        IM_OBJID(self, m);
        IM_SEND(self, m);
        if (m.result == 4) {
            InterfaceManager_ReleaseInterface(self->index);
            StateMovie_SetMovieToPlay(entry->action->movie);
            StateManager_QueueChange(3);
        }
        break;
    }
    case 17: {
        InterfaceMessage m;
        ActionOperand *p = (ActionOperand *)info->operands; /* here a single operand */
        s32 val = IM_VAR(self, p);
        m.id = self->index;
        m.type = 0xF;
        m.event = entry->action->param;
        m.keys = keys;
        m.target = 0;
        m.objectId = 0;
        m.handled = 0;
        m.nextEvent = 0xFFFF;
        m.result = 0;
        IM_OBJID(self, m);
        m.listItems = (u32 *)self->vars;
        IM_SEND(self, m);
        if (m.result == 0xB) {
            break;
        }
        switch (self->desc->type) {
        case 2:
            if (GameSettings_GetCodeVariable(0x64, val) != 0) {
                GameSettings_SetCodeVariable(0xCB, self->player, val);
                GameSettings_SetCodeVariable(0xC9, self->player, 3);
            }
            break;
        case 3:
            if (GameSettings_GetCodeVariable(0x66, val) != 0) {
                GameSettings_SetCodeVariable(0xCC, self->player, val);
                GameSettings_SetCodeVariable(0xC9, self->player, 3);
            }
            break;
        }
        break;
    }
    case 18:
        GameSettings_SetCodeVariable(0x1F7, 0, info->param);
        break;
    case 19:
        GameSettings_SaveGame();
        break;
    case 20:
        GameSettings_LoadGame();
        break;
    case 21:
        GameSettings_SetSaveGameName((u32 *)&self->vars[info->param]);
        g_bMemoryCardHWHack = 1;
        break;
    case 22: {
        s32 v = GameSettings_GetCodeVariable(0xCF, 0);
        v += entry->action->volumeStep;
        if (v > 100) {
            v = 100;
        } else if (v < 0) {
            v = 0;
        }
        GameSettings_SetCodeVariable(0xCF, 0, v);
        break;
    }
    case 23: {
        s32 v = GameSettings_GetCodeVariable(0xD0, 0);
        v += entry->action->volumeStep;
        if (v > 100) {
            v = 100;
        } else if (v < 0) {
            v = 0;
        }
        GameSettings_SetCodeVariable(0xD0, 0, v);
        break;
    }
    case 24:
        GameSettings_SaveGeneralGameData();
        break;
    case 25:
        ForceIPLReset();
        break;
    case 26:
        GameSettings_ResetControllerConfig(1);
        break;
    case 27:
        self->inputLocked = 1;
        self->unlockInput = 0;
        break;
    case 28:
        GameSettings_FormatMemoryCard();
        break;
    case 29:
        if (self->loadState == INTERFACE_LOAD_ACTIVE) {
            TitleScreen_RunDemoLoop();
            InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
        }
        break;
    case 31:
        InterfaceManager_Create((s32)info->target, 0, 0);
        break;
    case 33:
        GameSettings_DeleteGameFile();
        break;
    }
    /* the event's variable adjustments (note: always the first one), wrapped into [min, max] */
    for (i = 0; i < entry->action->numAdjusts; i++) {
        u8 idx;
        InterfaceVarAdjust *a = entry->action->adjusts;
        idx = a->var;
        if (idx < self->numVars) {
            u8 *tbl;
            u32 voff;
            u32 off;
            s32 value;
            s32 d;
            voff = INTERFACE_VAR_OFFSET((u8)idx);
            INTERFACE_VAR_AT(self, voff) += a->delta;
            off = idx * sizeof(InterfaceVarDef);
            tbl = (u8 *)self->desc->vars->defs;
            value = INTERFACE_VAR_AT(self, voff);
            if (value > ((InterfaceVarDef *)(tbl + off))->max) {
                d = value - ((InterfaceVarDef *)(tbl + off))->max;
                d = __abs(d);
                value = d + ((InterfaceVarDef *)((u32)tbl + off))->min;
                INTERFACE_VAR_AT(self, voff) = value - 1;
            } else if (value < ((InterfaceVarDef *)(tbl + off))->min) {
                d = value - ((InterfaceVarDef *)(tbl + off))->min;
                d = __abs(d);
                INTERFACE_VAR_AT(self, voff) = ((InterfaceVarDef *)((u32)tbl + off))->max - (d - 1);
            }
            InterfaceManager_CheckConditions(self, obj);
        }
    }
    return 1;
}
/* Pops the interface stack back one entry (or more, per the key's step count);
   if the stack is empty, releases the backup and queues a state change instead. */
void InterfaceManager_Backup_Key(u8 *ifaceArg, u8 *keyArg, u8 newFlags) {
    extern u8 g_interface[];
    extern u8 g_TargetArrow[];
    extern s32 g_pInterfaceToEnd;
    s32 depth;
    Interface *iface;
    u8 *p;
    u32 steps;
    s32 newDepth;
    InterfaceEvent *key = (InterfaceEvent *)keyArg;

    iface = (Interface *)ifaceArg;
    depth = iface->historyDepth;
    if (iface->isChild != 0) {
        /* A child interface backs up its container. */
        iface = (Interface *)(g_interface + iface->parent * sizeof(Interface));
        depth = iface->historyDepth;
    }
    if (key != 0) {
        steps = key->action->param; /* screens to go back */
        if (steps != 0) {
            depth -= steps - 1;
            if (depth < 0) {
                depth = 0;
            }
        }
    }
    if (depth == 0) {
        InterfaceManager_BackupRelease();
        StateManager_QueueChange(2);
        return;
    }
    iface->nextFlags = 0;
    if (key != 0 && key->action->sound != 0) {
        SoundSequence_Play(key->action->sound, 0);
    }
    newDepth = depth - 1;
    iface->goingBack = 1;
    iface->next = iface->history[newDepth];
    iface->historyDepth = newDepth;
    iface->nextFlags = newFlags;
    InterfaceManager_SetLoadState(iface, INTERFACE_LOAD_OUTRO);
    if (iface->nextFlags & INTERFACE_EXIT_NOW) {
        iface->timer = 0;
    }
}
/* Per-frame update of the dialog system for one interface object: on a new dialog entry it
 * pushes the text/sound/animation data into the matching interface objects, plays and
 * streams the entry's voice pack, counts down the entry's timer and advances to the next
 * entry (or the load state when done), and steps the speaker's texture-track animation. */
void InterfaceManager_MoveDialogSystem(char *self, void *dialogObj, f32 deltaTime)
{
    typedef struct { u32 h; DataPack *pack; } PackSlot;
    extern u32 g_numInterfaceDialogSoundPacks;
    extern u32 g_curInterfaceDialogSoundPack;
    extern u32 g_curInterfaceDialogSoundIndex;
    extern PackSlot g_interfaceDialogSoundPacks[];
    extern u32 RandomNumberGenerator_GetRandomInteger(u32, u32);
    u32 off;
    u32 i;
    DialogScript *dlg;
    InterfaceObject *obj;
    InterfaceObject *st;
    InterfaceObjectDesc *desc;
    DialogLine *e;
    DialogSpeaker *d;
    DialogLine *de;
    s8 released;
    u32 h;
    DataPack *pack;
    u8 v;

    st = dialogObj;
    if (st->state == INTERFACE_STATE_ENTER || st->state == INTERFACE_STATE_EXIT) {
        return;
    }
    if (st->type == IOBJ_DIALOG && st->hidden == 0) {
        dlg = st->data;
        if (st->active.reset != 0 && dlg->count != 0) {
            st->line = 0;
            st->newLine = 1;
        }
        if (st->newLine != 0) {
            st->newLine = off = 0;
            st->lineTimer = dlg->lines[st->line].time;
            st->speaker = dlg->lines[st->line].speaker;
            /* show the line in the dialog's text, face, name and title objects */
            for (i = 0; i < ((Interface *)self)->numObjects; off += sizeof(InterfaceObject), i++) {
                obj = (InterfaceObject *)((u8 *)((Interface *)self)->objects + off);
                if (obj->anim == NULL) continue;
                desc = obj->desc;
                switch (desc->source) {
                case ISRC_DIALOG_TEXT:
                    if (obj->type != IOBJ_TEXT) break;
                    if (dlg->lines[((Interface *)self)->dialog->line].text != 0) {
                        obj->font = st->speaker->fontIndex;
                        ((InterfaceTextDef *)obj->data)->font = st->speaker->font;
                        obj->anim->color.count = 0;
                        obj->desc->tracks->color.count = 1;
                        *(u32 *)obj->desc->tracks->color.keys = *st->speaker->color;
                        if (st->speaker->scale != NULL) {
                            obj->anim->scale.count = 0;
                            obj->desc->tracks->scale.count = 1;
                            *(Vec4Words *)obj->desc->tracks->scale.keys = *st->speaker->scale;
                        }
                        ((InterfaceTextDef *)obj->data)->text = dlg->lines[((Interface *)self)->dialog->line].text;
                        InterfaceManager_SetObjectText((u8 *)obj, ((InterfaceTextDef *)obj->data)->text);
                    } else {
                        ((InterfaceTextDef *)obj->data)->text = NULL;
                        InterfaceManager_SetObjectText((u8 *)obj, ((InterfaceTextDef *)obj->data)->text);
                    }
                    break;
                case ISRC_DIALOG_FACE:
                    if (obj->type != IOBJ_IMAGE) break;
                    e = &dlg->lines[st->line];
                    if (e->hasSpeaker != 0 && desc->id == e->speakerId)
                        obj->speaker = st->speaker;
                    break;
                case ISRC_DIALOG_NAME:
                    if (obj->type != IOBJ_TEXT) break;
                    e = &dlg->lines[st->line];
                    if (e->hasSpeaker != 0 && desc->id == e->speakerId) {
                        ((InterfaceTextDef *)desc->data)->text = st->speaker->name;
                        InterfaceManager_SetObjectText((u8 *)obj, *(u32 **)st->data);
                    }
                    break;
                case ISRC_DIALOG_TITLE:
                    if (obj->type != IOBJ_TEXT) break;
                    e = &dlg->lines[st->line];
                    if (e->hasSpeaker != 0 && desc->id == e->speakerId) {
                        ((InterfaceTextDef *)desc->data)->text = st->speaker->title;
                        InterfaceManager_SetObjectText((u8 *)obj, *(u32 **)st->data);
                    }
                    break;
                }
            }
            st->voiceStarted = 0;
            if (dlg->lines[st->line].special != 0) {
                st->speaker->mood = SPEAKER_SPECIAL;
                st->speaker->anim = dlg->lines[st->line].specialIndex;
            } else {
                st->speaker->mood = SPEAKER_START;
            }
            InterfaceManager_ExecuteActions(self, &dlg->lines[st->line].actions);
        } else {
            st->lineTimer -= (s32)deltaTime;
            if (st->voiceStarted == 0 && st->speaker->mood == SPEAKER_TALKING) {
                /* start the line's voice (from the ring of streamed sound packs) and stream the next one */
                st->voiceStarted = 1;
                if (dlg->lines[st->line].voicePack != 0) {
                    released = 0;
                    if (st->voice != 0) {
                        SoundSequence_Stop(st->voiceSound);
                        FileStreaming_ReleaseDataPack(g_interfaceDialogSoundPacks[g_curInterfaceDialogSoundPack - 1].h, 9);
                        st->voice = 0;
                        released = 1;
                    }
                    if (g_curInterfaceDialogSoundPack == 0xf) {
                        g_curInterfaceDialogSoundPack = 0;
                    }
                    st->voice = DataPack_GetScript(g_interfaceDialogSoundPacks[g_curInterfaceDialogSoundPack].pack, dlg->lines[st->line].voice);
                    if (st->voice != 0) {
                        st->voiceSound = (void *)SoundSequence_Play(st->voice, 0);
                    }
                    g_curInterfaceDialogSoundPack++;
                    if (released) {
                        while (g_curInterfaceDialogSoundIndex < dlg->count && dlg->lines[g_curInterfaceDialogSoundIndex].voicePack == 0) {
                            g_curInterfaceDialogSoundIndex++;
                        }
                        if (g_curInterfaceDialogSoundIndex < dlg->count) {
                            de = &dlg->lines[g_curInterfaceDialogSoundIndex];
                            h = FileStreaming_LoadDataPack(de->voicePack, 9, de->voice, 0);
                            pack = FileStreaming_InitializeDataPack(h, 9, 1);
                            if (g_numInterfaceDialogSoundPacks == 0xf) {
                                g_numInterfaceDialogSoundPacks = 0;
                            }
                            g_interfaceDialogSoundPacks[g_numInterfaceDialogSoundPacks].h = h;
                            g_interfaceDialogSoundPacks[g_numInterfaceDialogSoundPacks].pack = pack;
                            g_curInterfaceDialogSoundIndex++;
                            g_numInterfaceDialogSoundPacks++;
                        }
                    }
                }
            }
            if (st->lineTimer <= 0) {
                d = st->speaker;
                if (d->mood == SPEAKER_SPECIAL || d->mood == SPEAKER_START || d->mood == SPEAKER_STOPPED) {
                    d = dlg->lines[st->line].speaker;
                    if (d != NULL) {
                        d->mood = SPEAKER_IDLE;
                    }
                    st->line += 1;
                    if (st->line < dlg->count) {
                        st->newLine = 1;
                    } else {
                        InterfaceManager_SetLoadState(self, INTERFACE_LOAD_OUTRO);
                    }
                } else {
                    d->mood = SPEAKER_STOPPING;
                }
            }
        }
    }
    if (st->type == IOBJ_IMAGE) {
        /* a speaker's face: animate it by the speaker's mood */
        d = st->speaker;
        if (d != NULL && st->hidden == 0) {
            st->speakerTimer -= (s32)deltaTime;
            if (st->active.reset != 0 || d->mood != st->speakerMood || st->speakerTimer <= 0) {
                if (d->mood == SPEAKER_START) {
                    d->mood = SPEAKER_TALKING;
                } else if (st->speakerMood == SPEAKER_SPECIAL) {
                    d->mood = SPEAKER_TALKING;
                } else if (st->speakerMood == SPEAKER_STOPPING || d->mood == SPEAKER_STOPPING) {
                    d->mood = SPEAKER_STOPPED;
                }
                st->speakerMood = d->mood;
                if (st->speakerMood != SPEAKER_STOPPING && st->speakerMood != SPEAKER_STOPPED) {
                    if (st->speakerMood == SPEAKER_SPECIAL) {
                        st->speakerTimer = d->special[d->anim].frameTime * d->special[d->anim].count;
                    } else if (st->speakerMood == SPEAKER_TALKING) {
                        d->anim = RandomNumberGenerator_GetRandomInteger(0, d->numTalk);
                        st->speakerTimer = d->talk[d->anim].frameTime * d->talk[d->anim].count;
                    } else if (st->speakerMood == SPEAKER_IDLE) {
                        d->anim = RandomNumberGenerator_GetRandomInteger(0, d->numIdle);
                        st->speakerTimer = d->idle[d->anim].frameTime * d->idle[d->anim].count;
                    }
                    st->speakerFrame.reset = 1;
                }
            }
            v = d->mood;
            if (v == SPEAKER_SPECIAL) {
                ExtractTextureKey((TextureTrack *)&d->special[d->anim], &st->speakerFrame, deltaTime);
            } else if ((u8)(v - SPEAKER_TALKING) <= 1 || v == SPEAKER_STOPPED) {
                ExtractTextureKey((TextureTrack *)&d->talk[d->anim], &st->speakerFrame, deltaTime);
            } else {
                ExtractTextureKey((TextureTrack *)&d->idle[d->anim], &st->speakerFrame, deltaTime);
            }
            st->texture = st->speakerFrame.texture;
        }
    }
}

#pragma push
#pragma dont_inline on
void InterfaceManager_SetControllerConfigInputString();
void Gfx_SetProjectionMatrix(f32);
/* Per-frame update of one interface object: advances text/sound animation,
   pulls the bound value from the player stats (selected by the object's
   source id), formats it into the object's text, and steps its color, scale,
   UV and active-key animation tracks. */
void InterfaceManager_MoveObject(Interface *mgr, InterfaceObject *obj, InterfaceInfo *stats, f32 dt)
{
  extern char rndNumberBuffer[16];
  extern u32 g_rndNumber;
  extern s32 g_playerMessage1;
  extern s32 g_playerMessage2;
  extern s32 g_playerMessage3;
  extern char kFmtFloat0[6];
  extern char kFmtInt[3];
  extern char kFmtBlank[2];
  f32 originalTime;
  f32 value;
  u32 *color = 0;
  u32 format;
  s8 isTimeFormat;
  s8 isScoreFormat;
  s8 hasWorldValue;
  s8 markDirty;
  InterfaceTypeSound *sound;
  void *voice;
  u32 i;
  u8 *constants = lbl_800CCD08;
  originalTime = dt;
  if (obj->active.out)
  {
    switch (obj->type)
    {
      case IOBJ_TEXT:
        if (*(s8 *)&obj->textDirty)
      {
        obj->textDelay -= (u32)dt;
        ExtractScaleKey(&((InterfaceTextDef *)obj->data)->font->scaleKeys, &obj->textScale, dt);
        while (((obj->textShown) < (obj->textLen)) && ((obj->textDelay) < 0))
        {
          /* type out one more character, with its typing sound */
          sound = ((InterfaceTextDef *)obj->data)->font->typeSound;
          if (sound)
          {
            f32 pitch = RandomAdd(sound->pitchMin, sound->pitchMax);
            voice = (void *) SoundAudioSample_Play(sound->sample);
            if (voice)
            {
              SoundAudioSample_Set(voice, 0, (s32) (32767.0f * sound->volume));
              SoundAudioSample_Set(voice, 1, (s32) (65536.0f * pitch));
            }
          }
          obj->textDelay += (u32)((InterfaceTextDef *)obj->data)->font->charDelay;
          ++(obj->textShown);
        }

      }
        break;

      case IOBJ_DEBUG_VARS:
      {
        InterfaceDebugString text = *((InterfaceDebugString *) (constants + 0xc));
        char temp[128];
        for (i = 0; i < mgr->desc->vars->count; ++i)
        {
          sprintf(temp, (char *)&constants[0x250], i, mgr->vars[i]);
          strcat(text.text, temp);
        }

        InterfaceManager_SetObjectString((char *)obj, text.text);
        break;
      }

    }

  }
  if (mgr->dialog)
  {
    InterfaceManager_MoveDialogSystem((char *)mgr, obj, dt);
  }
  if (((obj->source) != ISRC_NONE) && ((obj->source) != ISRC_PLAYER))
  {
    value = 99999.9921875f;
    format = 1;
    isTimeFormat = 0;
    isScoreFormat = 0;
    hasWorldValue = 1;
    markDirty = 1;
    if (stats)
    {
      switch (obj->source)
      {
        case ISRC_CALLBACK:
          if (mgr->callback)
        {
          /* ask the handler: msg.event is the object's id on the way in, a list entry on the way out */
          InterfaceMessage msg = *((InterfaceMessage *) (constants + 0x20c));
          InterfaceObjectDesc *desc = obj->desc;
          u8 *enabled = desc->useValue;
          msg.id = mgr->index;
          msg.event = desc->id;
          if (mgr->focus && mgr->focus->desc)
          {
            msg.objectId = mgr->focus->desc->select->id;
          }
          mgr->callback(&msg);
          if (*enabled)
          {
            value = msg.value;
          }
          if ((msg.result == 0) && (obj->state))
          {
            InterfaceManager_SetObjectState(mgr, obj, INTERFACE_STATE_DEFAULT, 0);
          }
          if (((msg.result == 1) && ((obj->state) == INTERFACE_STATE_DEFAULT)) && ((u32)obj->desc->firstState[INTERFACE_STATE_NORMAL] != 0xffffffff))
          {
            InterfaceManager_SetObjectState(mgr, obj, INTERFACE_STATE_NORMAL, 0);
          }
          if (msg.result == 2)
          {
            InterfaceManager_SetObjectState(mgr, obj, INTERFACE_STATE_NORMAL, 0);
          }
          if (msg.result == 10)
          {
            InterfaceManager_SetObjectState(mgr, obj, INTERFACE_STATE_HIDDEN, 0);
          }
          if ((obj->type) == IOBJ_TEXT)
          {
            InterfaceTextDef *textDef = obj->data;
            if (textDef->useList == 1)
            {
              if (msg.event < 0xffff)
              {
                InterfaceTextList *list = textDef->list;
                if (msg.event >= list->count)
                {
                  msg.event = ((u16) list->count) - 1;
                }
                if ((obj->textSource) != list->texts[msg.event])
                {
                  InterfaceManager_SetObjectText((u8 *) obj, list->texts[msg.event]);
                }
              }
            }
            else
              if (*(s8 *)msg.text)
            {
              obj->text = 0;
              strcpy(obj->textBuf, msg.text);
              obj->textLen = strlen(msg.text);
            }
            else
              if ((obj->text) == 0)
            {
              InterfaceManager_SetObjectText((u8 *) obj, obj->textSource);
            }
            format = 0;
          }
          else
            if (((obj->type) == IOBJ_CHILD) && ((obj->state) == INTERFACE_STATE_NORMAL))
          {
            InterfaceManager_SetObjectReference((u8 *)&((Interface *)g_interface)[obj->childInterface], msg.event, msg.result != 0);
          }
        }
          break;

        case ISRC_CAMERA:
          Gfx_SetProjectionMatrix((f32) obj->desc->id);
          break;

        case ISRC_INFO_24:
          value = stats->value24;
          break;

        case ISRC_INFO_28:
          value = stats->value28;
          break;

        case ISRC_COMPASS:
          if (stats->compassMatrix)
        {
          /* the heading in 0..100 (100 / 2pi = 15.915) */
          value = 15.9154949188f * (3.1415927f + ArcTan(stats->compassMatrix[14], stats->compassMatrix[12]));
        }
          break;

        case ISRC_HEALTH:
          value = (f32) (stats->health);
          break;

        case ISRC_NITRO:
          value = stats->nitro;
          break;

        case ISRC_SPEED:
          value = (f32) (stats->speed);
          break;

        case ISRC_HEIGHT:
          value = stats->heightGauge;
          break;

        case ISRC_INFO_1C:
          value = (f32) (stats->value1C);
          break;

        case ISRC_INFO_30:
          value = (f32) (stats->value30);
          break;

        case ISRC_COUNT_TEXT:
          if (stats->countText[0] != 0) {
            if ((u8)obj->type == IOBJ_TEXT) {
              InterfaceManager_SetObjectString((char *)obj, stats->countText);
            }
            obj->position.reset = 1;
            obj->color.reset = 1;
            obj->scale.reset = 1;
          }
          break;

        case ISRC_SCORE_MESSAGE:
          if (stats->scoreMessage)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->scoreMessage);
        }
          break;

        case ISRC_FAIL_MESSAGE:
          if (stats->failMessage)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->failMessage);
        }
          break;

        case ISRC_MESSAGE_60:
          if (stats->message60)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->message60);
        }
          break;

        case ISRC_FLAG_82:
          if (stats->flag82)
        {
          value = 0.0f;
          obj->scale.reset = 1;
          obj->color.reset = 1;
        }
          break;

        case ISRC_FLAG_81:
          if (stats->flag81)
        {
          value = 0.0f;
          obj->scale.reset = 1;
          obj->color.reset = 1;
        }
          break;

        case ISRC_COLOR_R:
          value = (f32) (stats->color[0]);
          break;

        case ISRC_COLOR_G:
          value = (f32) (stats->color[1]);
          break;

        case ISRC_COLOR_B:
          value = (f32) (stats->color[2]);
          break;

        case ISRC_COLOR_A:
          value = (f32) (stats->color[3]);
          break;

        case ISRC_RANDOM_NUMBER:
          if ((obj->rndTimer) < 0)
        {
          obj->rndTimer = 500;
          obj->position.reset = 1;
          obj->scale.reset = 1;
          obj->color.reset = 1;
          obj->rndValue = RandomAdd(0.0f, (f32) obj->desc->id);
          sprintf(rndNumberBuffer, kFmtFloat0, obj->rndValue);
          stats->numberText = &g_rndNumber;
          InterfaceManager_SetObjectText((u8 *) obj, stats->numberText);
        }
        else
        {
          obj->rndTimer -= g_iDeltaTimeMS;
        }
          break;

        case ISRC_RANDOM_COUNTER:
          if ((obj->rndTimer) < 0)
        {
          obj->rndValue += obj->rndStep;
          obj->rndTimer = 50;
          if ((((obj->rndFalling) != 0) && ((obj->rndValue) < (obj->rndTarget))) || (((obj->rndFalling) == 0) && ((obj->rndValue) > (obj->rndTarget))))
          {
            obj->position.reset = 1;
            obj->scale.reset = 1;
            obj->color.reset = 1;
            obj->rndTarget = RandomAdd(0.0f, (f32) obj->desc->id);
            obj->rndStep = 0.1f * ((obj->rndTarget) - (obj->rndValue));
            if ((obj->rndValue) < (obj->rndTarget))
            {
              obj->rndFalling = 0;
            }
            else
            {
              obj->rndFalling = 1;
            }
          }
        }
        else
        {
          obj->rndTimer -= g_iDeltaTimeMS;
          sprintf(rndNumberBuffer, kFmtFloat0, obj->rndValue);
          stats->numberText = &g_rndNumber;
          InterfaceManager_SetObjectText((u8 *) obj, stats->numberText);
        }
          break;

        case ISRC_COLOR:
        {
          /* stats->colors[id], through a shifted view of stats (keeps the original addressing) */
          InterfaceInfo *shifted = (InterfaceInfo *)((u8 *)stats + obj->desc->id * sizeof(u32 *));
          if (shifted->colors[0])
          {
            if (*shifted->colors[0] != obj->colorValue)
            {
              obj->position.reset = 1;
              obj->scale.reset = 1;
              obj->color.reset = 1;
            }
            obj->colorValue = *shifted->colors[0];
            color = shifted->colors[0];
          }
          break;
        }

        case ISRC_COUNTER_FIRST:

        case ISRC_COUNTER_FIRST + 1:

        case ISRC_COUNTER_FIRST + 2:

        case ISRC_COUNTER_FIRST + 3:

        case ISRC_COUNTER_FIRST + 4:

        case ISRC_COUNTER_FIRST + 5:

        case ISRC_COUNTER_FIRST + 6:

        case ISRC_COUNTER_LAST:
          if (stats->counters)
        {
          value = (f32) (stats->counters)[(u8) ((obj->source) - 41)];
          markDirty = 0;
          if ((stats->countersChanged) == 1)
          {
            obj->color.reset = 1;
            obj->scale.reset = 1;
            obj->position.reset = 1;
          }
        }
          break;

        case ISRC_MESSAGE_64:
          if (stats->message64)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->message64);
        }
          break;

        case ISRC_PICKUP_MESSAGE:
          if (stats->pickupMessage)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->pickupMessage);
        }
          break;

        case ISRC_STUNT_MESSAGE:
          if (stats->stuntMessage)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->stuntMessage);
        }
          break;

        case ISRC_STATUS:
          if ((stats->status) == 1)
        {
          obj->hidden = 0;
        }
        else
          if ((stats->status) == 0)
        {
          obj->hidden = 1;
        }
          break;

        case ISRC_PLAYER_MESSAGE_1:
          if ((u32 *) g_playerMessage1)
        {
          InterfaceManager_SetObjectText((u8 *) obj, (u32 *) g_playerMessage1);
          g_playerMessage1 = 0;
        }
          break;

        case ISRC_PLAYER_MESSAGE_2:
          if ((u32 *) g_playerMessage2)
        {
          InterfaceManager_SetObjectText((u8 *) obj, (u32 *) g_playerMessage2);
          g_playerMessage2 = 0;
        }
          break;

        case ISRC_PLAYER_MESSAGE_3:
          if ((u32 *) g_playerMessage3)
        {
          InterfaceManager_SetObjectText((u8 *) obj, (u32 *) g_playerMessage3);
          g_playerMessage3 = 0;
        }
          break;

        case ISRC_WEAPON_ICON:
          obj->texture = 0xffff;
          if (stats->weaponActive)
        {
          obj->texture = stats->weaponIcon;
        }
          break;

        case ISRC_WEAPON_NAME:
          if (stats->weaponName)
        {
          InterfaceManager_SetObjectText((u8 *) obj, stats->weaponName);
        }
          break;

        case ISRC_AMMO_PERCENT:
          value = (f32) (stats->counters)[(u8) ((obj->source) - 41)];
          value = (f32) (stats->ammoPercent);
          break;

        case ISRC_ICON_2:
          obj->texture = 0xffff;
          if (stats->showIcon2)
        {
          obj->texture = stats->icon2;
        }
          break;

        case ISRC_AMMO_STEP:
          value = (f32) (stats->ammoStep);
          break;

        case ISRC_ICON_3:
          obj->texture = 0xffff;
          if (stats->showIcon3)
        {
          obj->texture = stats->icon3;
        }
          break;

        case ISRC_WORLD_TIME:
        {
          World *w;
          u32 off;
          WorldScriptObject *item;
          u32 j;
          u32 id;
          id = obj->desc->id;
          w = *(World **)g_worldData;
          if (w)
          {
            hasWorldValue = 0;
            for (j = 0, off = 0; j < w->numScriptObjects; off += 4, ++j)
            {
              item = *(WorldScriptObject **)((u8 *)w->scriptObjects + off);
              if (item->shown && (id == item->id))
              {
                if (*w->scriptObjects[j]->owner == WORLD_OBJECTIVE_KIND)
                {
                  hasWorldValue = 1;
                }
                obj->position.reset = 1;
                obj->frame.reset = 1;
                obj->scale.reset = 1;
                obj->color.reset = 1;
                value = (*(World **)g_worldData)->scriptObjects[j]->time;
                break;
              }
            }
          }
          isTimeFormat = 1;
          break;
        }

        case ISRC_WORLD_SCORE:
        {
          World *w;
          u32 off;
          WorldCounter *item;
          u32 j;
          u32 id;
          id = obj->desc->id;
          w = *(World **)g_worldData;
          if (w)
          {
            hasWorldValue = 0;
            for (j = 0, off = 0; j < w->numCounters; off += 4, ++j)
            {
              item = *(WorldCounter **)((u8 *)w->counters + off);
              if (item->shown && (id == item->id))
              {
                if (*w->counters[j]->owner == WORLD_OBJECTIVE_KIND)
                {
                  hasWorldValue = 1;
                }
                obj->position.reset = 1;
                obj->frame.reset = 1;
                obj->scale.reset = 1;
                obj->color.reset = 1;
                value = (*(World **)g_worldData)->counters[j]->value;
                break;
              }
            }
          }
          isScoreFormat = 1;
          break;
        }

        case ISRC_MEMCARD_FILE:
          if ((mgr->loadState) == INTERFACE_LOAD_ACTIVE)
        {
          char *name = GameSettings_GetActiveMemoryCardFileName(mgr->desc->type == INTERFACE_TYPE_MEMCARD, obj->desc->id, *(char **)((InterfaceTextDef *)obj->data)->text);
          if (name)
          {
            InterfaceManager_SetObjectText((u8 *) obj, (u32 *) (&name));
          }
          if (name && (obj->anim))
          {
            obj->hidden = 0;
          }
          else
          {
            obj->hidden = 1;
          }
          if ((obj->hidden) == 0)
          {
            InterfaceManager_CheckConditions(mgr, obj);
          }
        }
          break;

        case ISRC_LEVEL_DETAILS:
          if (mgr->focus->source != ISRC_MEMCARD_FILE)
        {
          obj->hidden = 1;
        }
        else
          if (obj->anim)
        {
          obj->hidden = 0;
          InterfaceManager_SetObjectString((char *)obj, GameSettings_GetActiveMemoryCardLevelDetails());
        }
          break;

        case ISRC_VOLUME_D0:
          value = (f32) GameSettings_GetCodeVariable(0xd0, 0);
          break;

        case ISRC_VOLUME_CF:
          value = (f32) GameSettings_GetCodeVariable(0xcf, 0);
          break;

        case ISRC_CONTROLLER_CONFIG:
          InterfaceManager_SetControllerConfigInputString(mgr, obj);
          break;

      }

    }
    if (value != 99999.9921875f)
    {
      if (markDirty)
      {
        obj->rotation.reset = 1;
        obj->position.reset = 1;
        obj->uv.reset = 1;
        obj->scale.reset = 1;
        obj->color.reset = 1;
      }
      dt = value;
      if (format && ((obj->type) == IOBJ_TEXT))
      {
        if (isScoreFormat)
        {
          if (hasWorldValue)
          {
            sprintf(obj->textBuf, kFmtInt, (u32) value);
            obj->text = 0;
            obj->textLen = strlen(obj->textBuf);
          }
          else
          {
            sprintf(obj->textBuf, kFmtBlank);
            obj->text = 0;
            obj->textLen = strlen(obj->textBuf);
          }
        }
        else
          if (isTimeFormat)
        {
          if (hasWorldValue)
          {
            u32 sec = ((u32) value) / 1000;
            u32 min = sec / 60;
            sec -= min * 60;
            sprintf(obj->textBuf, (char *)&constants[0x25c], min, sec);
            obj->text = 0;
            obj->textLen = strlen(obj->textBuf);
          }
          else
          {
            sprintf(obj->textBuf, kFmtBlank);
            obj->text = 0;
            obj->textLen = strlen(obj->textBuf);
          }
        }
        else
        {
          obj->text = 0;
          sprintf(obj->textBuf, kFmtInt, (u32) value);
          obj->textLen = strlen(obj->textBuf);
        }
      }
    }
  }
  if ((obj->hidden) == 0)
  {
    if ((obj->type) == IOBJ_ANIMATED_IMAGE)
    {
      /* a flip-book, or the texture picked by an interface variable */
      InterfaceTextureList *frames = obj->data;
      if (frames->useVar)
      {
        i = mgr->vars[frames->var];
        if (i >= frames->count)
        {
          i = frames->count - 1;
        }
        obj->texture = frames->textures[i];
        if ((obj->listIndex) != i)
        {
          obj->listIndex = i;
          obj->color.reset = 1;
          obj->scale.reset = 1;
          obj->uv.reset = 1;
          obj->position.reset = 1;
          obj->rotation.reset = 1;
          obj->active.reset = 1;
          obj->textScale.reset = 1;
          obj->textKeys2.reset = 1;
          obj->textDirty = 1;
        }
      }
      else
      {
        ExtractTextureKey((TextureTrack *) frames, &obj->frame, dt);
        obj->texture = obj->frame.texture;
      }
    }
    if ((obj->type) == IOBJ_TEXT)
    {
      /* text picked from a list by an interface variable */
      InterfaceTextDef *textDef = obj->data;
      if (textDef->useList == 1)
      {
        InterfaceTextList *list = textDef->list;
        if (list->useVar)
        {
          i = mgr->vars[list->var];
          if (i >= list->count)
          {
            i = list->count - 1;
          }
          if (i != (obj->listIndex))
          {
            obj->listIndex = i;
            InterfaceManager_SetObjectText((u8 *) obj, list->texts[i]);
          }
        }
      }
    }
    /* run each track of the current state, or the object's default one */
    if (obj->anim->color.count)
    {
      ExtractColorKey(&obj->anim->color, &obj->color, dt);
    }
    else
    {
      ExtractColorKey(&obj->desc->tracks->color, &obj->color, dt);
    }
    if (obj->anim->scale.count)
    {
      ExtractScaleKey(&obj->anim->scale, &obj->scale, dt);
    }
    else
    {
      ExtractScaleKey(&obj->desc->tracks->scale, &obj->scale, dt);
    }
    if (obj->anim->position.count)
    {
      ExtractScaleKey(&obj->anim->position, &obj->position, dt);
    }
    else
    {
      ExtractScaleKey(&obj->desc->tracks->position, &obj->position, dt);
    }
    if (obj->anim->rotation.count)
    {
      ExtractScaleKey(&obj->anim->rotation, &obj->rotation, dt);
    }
    else
    {
      ExtractScaleKey(&obj->desc->tracks->rotation, &obj->rotation, dt);
    }
    if (obj->anim->uv.count)
    {
      ExtractUVKey(&obj->anim->uv, &obj->uv, dt);
    }
    else
    {
      ExtractUVKey(&obj->desc->tracks->uv, &obj->uv, dt);
    }
    ExtractActiveKey(&obj->anim->active, &obj->active, originalTime);
    if (color)
    {
      *(u32 *)obj->color.color = *color;
    }
  }
}
#pragma pop
/* Runs a list of interface scripting actions: change an object's state, set a game-settings
 * code variable, or assign an interface variable. */
void InterfaceManager_ExecuteActions(void *managerArg, void *listArg) {
    Interface *mgr = managerArg;
    InterfaceActionList *list = listArg;
    s32 off;
    u32 i;
    s32 state;

    for (i = 0, off = 0; i < list->count; off += sizeof(InterfaceAction), i++) {
        InterfaceAction *act = (InterfaceAction *)((u8 *)list->actions + off);

        switch (act->type) {
        case IACTION_OBJECT_STATE: {
            InterfaceStateAction *p = act->data;
            u32 idx = p->objectIndex;
            if (idx < mgr->numObjects) {
                InterfaceObject *obj = (InterfaceObject *)((u8 *)mgr->objects + idx * sizeof(InterfaceObject));
                s32 value;

                switch (p->command) {
                case INTERFACE_STATE_DEFAULT:
                    state = INTERFACE_STATE_DEFAULT;
                    break;
                case INTERFACE_STATE_NORMAL:
                    state = INTERFACE_STATE_NORMAL;
                    break;
                case INTERFACE_STATE_SELECTED:
                    state = INTERFACE_STATE_SELECTED;
                    break;
                case INTERFACE_STATE_PRESSED:
                    state = INTERFACE_STATE_PRESSED;
                    break;
                case IACTION_SHOW:
                    if (obj->hidden != 0) {
                        obj->hidden = 0;
                        obj->color.reset = 1;
                        obj->scale.reset = 1;
                        obj->uv.reset = 1;
                        obj->position.reset = 1;
                        obj->rotation.reset = 1;
                        obj->active.reset = 1;
                        obj->textScale.reset = 1;
                        obj->textKeys2.reset = 1;
                        obj->textDirty = 1;
                    }
                    goto done;
                case IACTION_HIDE:
                    obj->hidden = 1;
                    goto done;
                default:
                    break;
                }
                switch (p->operandKind) {
                case 10:
                    value = p->operandValue;
                    break;
                default:
                    value = mgr->vars[p->operandValue];
                    break;
                }
                InterfaceManager_SetObjectState(managerArg, obj, state, value);
            }
        done:
            break;
        }
        case IACTION_SET_CODE: {
            InterfaceSetCodeAction *q = act->data;
            InterfaceCodeRef *target = q->target;
            ActionOperand *o1 = target->index;
            s32 v4;

            if (o1->kind != 0) {
                v4 = mgr->vars[o1->value];
            } else {
                v4 = o1->value;
            }
            GameSettings_SetCodeVariable(target->variable, v4,
                q->value->kind != 0 ? mgr->vars[q->value->value] : q->value->value);
            break;
        }
        case IACTION_ASSIGN: {
            ActionOperand *q = act->data;
            if (q->kind != 0) {
                mgr->vars[q->index] = mgr->vars[q->value];
            } else {
                mgr->vars[q->index] = q->value;
            }
            break;
        }
        }
    }
}

static inline int InterfaceManager_CondIsInverted(u8 type) {
    int t = 0;
    if (type == 1 || type == 2) t = 1;
    return t;
}

static inline int InterfaceManager_CondIsAll(u8 type) {
    int t = 1;
    if (!(type <= 1)) t = 0;
    return t;
}

/* Evaluates a widget's condition list (ANY/ALL, optionally inverted) against the interface
 * manager's variables and game state, then updates the widget's visibility flag. For a type-6
 * widget (a link to another interface page) it instead loads/unloads that page and refreshes it. */
void InterfaceManager_CheckConditions(void *mgrArg, void *widgetArg) {
    Interface *mgr = mgrArg;
    InterfaceObject *widget = widgetArg;
    u32 i;
    InterfaceConditionSet *condSet;
    s32 result;
    s8 oldHidden;
    s8 inverted;
    s8 requireAll;

    if (!widget || !widget->anim || !(condSet = widget->desc->conditions)) return;
    oldHidden = (s8)widget->hidden;
    inverted = InterfaceManager_CondIsInverted(condSet->mode);
    requireAll = InterfaceManager_CondIsAll(condSet->mode);
    result = requireAll != 0;
    for (i = 0; i < condSet->count; i++) {
        s8 ok = 1;
        switch (condSet->conds[i].type) {
        case ICOND_VAR: {
            ActionOperand *varRef = (ActionOperand *)condSet->conds[i].ref;
            if (varRef->kind) {
                if (mgr->vars[mgr->vars[varRef->value]] != condSet->conds[i].value) ok = 0;
            } else {
                if (mgr->vars[varRef->value] != condSet->conds[i].value) ok = 0;
            }
            break;
        }
        case ICOND_CODE: {
            InterfaceCodeRef *ref = (InterfaceCodeRef *)condSet->conds[i].ref;
            s32 idx;
            if (ref->index->kind) idx = mgr->vars[ref->index->value];
            else idx = ref->index->value;
            if (condSet->conds[i].value != GameSettings_GetCodeVariable(ref->variable, idx)) ok = 0;
            break;
        }
        case ICOND_CAR_FLAG: {
            Player *owner = mgr->owner;
            if (!owner || !(owner->car->stateFlags & 0x80)) ok = 0;
            break;
        }
        case ICOND_ATTACHMENTS: {
            Player *owner = mgr->owner;
            PlayerCar *car;
            if (owner && (car = owner->car) != 0) {
                PlayerCarConfig *config = car->config;
                u32 sum = 0;
                u32 j;
                for (j = 0; j < config->attachmentCount; j++) sum += config->attachments[j].count;
                if (sum != condSet->conds[i].value) ok = 0;
            } else ok = 0;
            break;
        }
        case ICOND_NO_CAR: {
            Player *owner = mgr->owner;
            if (owner && owner->car) ok = 0;
            break;
        }
        }
        if (requireAll && !ok) { result = 0; break; }
        if (!requireAll && ok) { result = 1; break; }
    }
    if (widget->type == IOBJ_CHILD) {
        /* A child interface is loaded and unloaded instead of hidden. */
        Interface *other = &((Interface *)g_interface)[widget->childInterface];
        s8 changed = 0;
        if (GameSettings_GetGameType() == 1) return;
        if ((s8)result) {
            if (inverted && other->loadState == INTERFACE_LOAD_OUTRO) { InterfaceManager_SetLoadState(other, INTERFACE_LOAD_INTRO); changed = 1; }
            else if (!inverted && other->loadState != INTERFACE_LOAD_OUTRO) InterfaceManager_SetLoadState(other, INTERFACE_LOAD_OUTRO);
        } else {
            if (inverted && other->loadState != INTERFACE_LOAD_OUTRO) InterfaceManager_SetLoadState(other, INTERFACE_LOAD_OUTRO);
            else if (!inverted && other->loadState == INTERFACE_LOAD_OUTRO) { InterfaceManager_SetLoadState(other, INTERFACE_LOAD_INTRO); changed = 1; }
        }
        if (changed) {
            /* Restarted: refresh its variables (as InterfaceManager_Create does) and conditions. */
            for (i = 0; i < other->numVars; i++) {
                InterfaceVarDef *e = other->desc->vars->defs + i;
                switch (e->source) {
                case IVAR_CODE: {
                    InterfaceCodeRef *p = e->code;
                    ActionOperand *q = p->index;
                    s32 d;
                    if (q->kind) other->vars[i] = GameSettings_GetCodeVariable(p->variable, other->vars[q->value]);
                    else other->vars[i] = GameSettings_GetCodeVariable(p->variable, q->value);
                    other->vars[i] += other->desc->vars->defs[i].value;
                    e = other->desc->vars->defs + i;
                    if (other->vars[i] > e->max) {
                        d = other->vars[i] - e->max;
                        d = d + e->min;
                        other->vars[i] = d - 1;
                    }
                    else if (other->vars[i] < e->min) other->vars[i] = e->max - (e->min - other->vars[i] - 1);
                    break;
                }
                case IVAR_WORLD:
                    /* Unlike InterfaceManager_Create this clears vars[0] and stores into vars[j]. */
                    if (*(World **)g_worldData) {
                        u32 j;
                        other->vars[0] = 0;
                        for (j = 0; j < (*(World **)g_worldData)->numCounters; j++) {
                            if ((*(World **)g_worldData)->counters[j]->id == other->desc->vars->defs[i].value) other->vars[j] = (s32)(*(World **)g_worldData)->counters[j]->value;
                        }
                    }
                    break;
                }
            }
            for (i = 0; i < other->numObjects; i++) InterfaceManager_CheckConditions(other, &other->objects[i]);
        }
    } else {
        if ((s8)result) widget->hidden = !inverted;
        else widget->hidden = inverted;
        if (oldHidden != widget->hidden) {
            /* Restart its animations. */
            widget->color.reset = 1; widget->scale.reset = 1; widget->uv.reset = 1; widget->position.reset = 1; widget->rotation.reset = 1;
            widget->active.reset = 1; widget->textScale.reset = 1; widget->textKeys2.reset = 1; widget->textDirty = 1;
        }
    }
}
/* Stub: the original build left this empty (does nothing). */
void InterfaceManager_SetControllerConfigInputString(void) {

}

extern u8 lbl_800CCD08[];
extern char kFmtInt[3];
void Gfx_Add2DFXLine(f32 *, f32 *, s32 *, s32 *, s32);
void Gfx_FontManager_GetPrintRect(char *, u8, f32 *, f32 *, f32);
void Gfx_FontManager_Print(char *, f32, f32, u8, f32, s32);
/* Draws a debug grid box: vertical and horizontal 2D lines at regular steps
 * across the box, each labelled with its screen coordinate. */
void InterfaceManager_DrawBox(void *objArg) {
    InterfaceObject *obj = objArg;
    f32 origin[4] __attribute__((aligned(16)));
    f32 lineStart[4] __attribute__((aligned(16)));
    f32 lineEnd[4] __attribute__((aligned(16)));
    char text[16];
    f32 textW;
    f32 textH;
    s32 color;
    InterfaceGridBoxDef *box;
    u32 i;
    u32 step;
    f32 originY;

    *(Vec4Words *)origin = *(Vec4Words *)(lbl_800CCD08 + 0x268);
    color = *(s32 *)obj->color.color;
    box = obj->data;
    *(Vec4Words *)lineStart = *(Vec4Words *)(lbl_800CCD08 + 0x278);
    *(Vec4Words *)lineEnd = *(Vec4Words *)(lbl_800CCD08 + 0x288);
    textW = 0.5f * (f32)box->width;
    textH = 0.5f * (f32)box->height;
    origin[0] = (obj->position.scale[0] - textW) - textW * obj->desc->alignX;
    origin[1] = (obj->position.scale[1] - textH) - textH * obj->desc->alignY;
    if (box->columns == 0) {
        box->columns = 1;
    }
    step = box->width / box->columns;
    originY = origin[1];
    for (i = 0; i <= box->width; i += step) {
        lineStart[0] = origin[0] + (f32)i;
        lineEnd[0] = lineStart[0];
        lineStart[1] = originY;
        lineEnd[1] = originY + (f32)box->height;
        Gfx_Add2DFXLine(lineStart, lineEnd, &color, &color, 1);
        sprintf(text, kFmtInt, (u32)lineStart[0]);
        Gfx_FontManager_GetPrintRect(text, obj->font, &textW, &textH, *(f32 *)box->font->scaleKeys.keys);
        textW *= 0.5f;
        textH *= 0.5f;
        Gfx_FontManager_Print(text, lineStart[0] - textW, lineStart[1] - 2.0f * textH, obj->font, *(f32 *)box->font->scaleKeys.keys, 5);
    }
    if (box->rows == 0) {
        box->rows = 1;
    }
    step = box->height / box->rows;
    for (i = 0; i <= box->height; i += step) {
        lineStart[0] = origin[0];
        lineStart[1] = originY + (f32)i;
        lineEnd[0] = origin[0] + (f32)box->width;
        lineEnd[1] = lineStart[1];
        Gfx_Add2DFXLine(lineStart, lineEnd, &color, &color, 1);
        sprintf(text, kFmtInt, (u32)lineStart[1]);
        Gfx_FontManager_GetPrintRect(text, obj->font, &textW, &textH, *(f32 *)box->font->scaleKeys.keys);
        textW *= 0.5f;
        textH *= 0.5f;
        Gfx_FontManager_Print(text, lineStart[0] - 2.0f * textW, lineStart[1] - textH, obj->font, *(f32 *)box->font->scaleKeys.keys, 5);
    }
}

/* Draws a screen-space guide line (horizontal, vertical or diagonal) through the object's position, plus optional tick marks every `spacing` pixels. */
void InterfaceManager_DrawLine(void *selfArg) {
typedef struct { u8 type; u8 pad1[3]; u32 spacing; } LineCfg;
typedef struct { u8 pad0[0x24]; s32 color; u8 pad28[0x38]; f32 posX; f32 posY; u8 pad68[0x1F0]; LineCfg *cfg; } LineObj;
LineObj *self=selfArg; LineCfg *cfg=self->cfg;
f32 p0[4] __attribute__((aligned(16))); f32 p1[4] __attribute__((aligned(16))); f32 dir[3] __attribute__((aligned(16))); f32 mag,v;
*(Vec4Words *)p0=*(Vec4Words *)lbl_800CCFA0;
*(Vec4Words *)p1=*(Vec4Words *)lbl_800CCFB0;
switch(cfg->type) {
case 0:
p0[0]=g_floatZero_803C80C8;p0[1]=self->posY;p1[0]=g_screenWidth;p1[1]=self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);

if(cfg->spacing) {
p0[0]=self->posX-g_crosshairHalfSize;p0[1]=self->posY-g_crosshairHalfSize;p1[0]=g_crosshairHalfSize+self->posX;p1[1]=g_crosshairHalfSize+self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
p0[0]=g_crosshairHalfSize+self->posX;p0[1]=self->posY-g_crosshairHalfSize;p1[0]=self->posX-g_crosshairHalfSize;p1[1]=g_crosshairHalfSize+self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);

{ f32 cy,cx,r; cx=self->posX;r=g_crosshairHalfSize;p0[0]=cx;cy=self->posY;p0[1]=cy-r;p1[0]=cx;p1[1]=r+cy;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);}

for(v=self->posX+(f32)cfg->spacing;v<640.0f;v+=(f32)cfg->spacing) {p0[0]=v;p0[1]=self->posY-10.0f;p1[0]=v;p1[1]=10.0f+self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
}
for(v=self->posX-(f32)cfg->spacing;v>0.0f;v-=(f32)cfg->spacing) {p0[0]=v;p0[1]=self->posY-10.0f;p1[0]=v;p1[1]=10.0f+self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
}
} break;
case 1:
p0[0]=self->posX;p0[1]=g_floatZero_803C80C8;p1[0]=self->posX;p1[1]=g_screenHeight;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);

if(cfg->spacing) {
p0[0]=self->posX-g_crosshairHalfSize;p0[1]=self->posY-g_crosshairHalfSize;p1[0]=g_crosshairHalfSize+self->posX;p1[1]=g_crosshairHalfSize+self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
p0[0]=g_crosshairHalfSize+self->posX;p0[1]=self->posY-g_crosshairHalfSize;p1[0]=self->posX-g_crosshairHalfSize;p1[1]=g_crosshairHalfSize+self->posY;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);

{f32 cy,cx,r;cx=self->posX;r=g_crosshairHalfSize;p0[0]=cx-r;cy=self->posY;p0[1]=cy;p1[0]=r+cx;p1[1]=cy;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);}

for(v=self->posY+(f32)cfg->spacing;v<480.0f;v+=(f32)cfg->spacing) {p0[0]=self->posX-10.0f;p0[1]=v;p1[0]=10.0f+self->posX;p1[1]=v;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
}
for(v=self->posY-(f32)cfg->spacing;v>0.0f;v-=(f32)cfg->spacing) {p0[0]=self->posX-10.0f;p0[1]=v;p1[0]=10.0f+self->posX;p1[1]=v;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
}
} break;
case 2:
p0[0]=g_floatZero_803C80C8;p0[1]=g_screenHeight;p1[0]=g_screenWidth;p1[1]=g_floatZero_803C80C8;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);

dir[0]=p1[0]-p0[0];dir[1]=p1[1]-p0[1];dir[2]=g_floatZero_803C80C8;
mag=PSVECSquareMag(dir);if(mag!=g_floatZero_803C80C8) PSVECNormalize(dir,dir);
if(cfg->spacing) {f32 xx;f32 yy;xx=self->posX;yy=self->posY;while(xx<g_screenWidth || yy<g_screenHeight) {p0[0]=xx-g_crosshairHalfSize;p0[1]=yy;p1[0]=g_crosshairHalfSize+xx;p1[1]=yy;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
p0[0]=xx;p0[1]=yy-g_crosshairHalfSize;p1[0]=xx;p1[1]=g_crosshairHalfSize+yy;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
break;}} break;
case 3:
p0[0]=g_floatZero_803C80C8;p0[1]=g_floatZero_803C80C8;p1[0]=g_screenWidth;p1[1]=g_screenHeight;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);

if(cfg->spacing) {f32 xx;f32 yy;xx=self->posX;yy=self->posY;while(xx<g_screenWidth || yy<g_screenHeight) {p0[0]=xx-g_crosshairHalfSize;p0[1]=yy;p1[0]=g_crosshairHalfSize+xx;p1[1]=yy;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
p0[0]=xx;p0[1]=yy-g_crosshairHalfSize;p1[0]=xx;p1[1]=g_crosshairHalfSize+yy;Gfx_Add2DFXLine(p0,p1,&self->color,&self->color,1);
break;}} break;
}
}

/* Renders every active, visible interface in the current render order. */
void InterfaceManager_Render(void) {
    u32 i = 0;
    while (i < (u32)g_numInterfacesToRender) {
        Interface *iface = (Interface *)(g_interface + (g_interfaceRenderOrder[i] * sizeof(Interface)));
        if (iface->numObjects != 0) {
            /* an interface stops being drawn once its outro has run out */
            if (iface->loadState != INTERFACE_LOAD_OUTRO || iface->timer != 0) {
                if (iface->isChild == 0) {
                    InterfaceManager_RenderInterface(iface);
                }
            }
        }
        i++;
    }
}

void InterfaceManager_RenderObject(void *, u32);
/* Renders every object of an interface, applying the interface's and its parent's position
   offsets temporarily, and centering child text objects within the parent's label. */
void InterfaceManager_RenderInterface(void *imArg) {
    Interface *im = (Interface *)imArg;
    Vec4Local saved __attribute__((aligned(16)));
    Vec4Local saved2 __attribute__((aligned(16)));
    s32 off;
    u32 i;
    InterfaceObject *obj;
    InterfaceTextDef *anim;
    f32 scale;
    f32 mul;
    f32 w;
    u32 len;
    s32 n;
    InterfaceObjectDesc *info;
    InterfaceObject *parent;

    if (im->isChild != 0 && im->paused != 0) {
        return;
    }
    for (i = 0, off = 0; i < im->numObjects; off += sizeof(InterfaceObject), i++) {
        obj = (InterfaceObject *)((u8 *)im->objects + off);
        if (im->hasOffset != 0) {
            saved = *(Vec4Local *)obj->position.scale;
            obj->position.scale[0] += im->offset[0];
            obj->position.scale[1] += im->offset[1];
            obj->position.scale[2] += im->offset[2];
        }
        if (obj->source == ISRC_PLAYER) {
            /* Player objects are drawn relative to the focused object (and not while it is hidden). */
            if (im->focus != NULL && im->focus->hidden != 0) {
                continue;
            }
            if (obj->type == IOBJ_CHILD) {
                InterfaceManager_RenderObject(imArg, i);
            } else if (im->focus != NULL) {
                saved2 = *(Vec4Local *)obj->position.scale;
                obj->position.scale[0] += im->focus->position.scale[0];
                obj->position.scale[1] += im->focus->position.scale[1];
                obj->position.scale[2] += im->focus->position.scale[2];
                parent = im->focus;
                info = parent->desc;
                if (info->kind == IKIND_TEXT && obj->desc->alignX != g_floatZero_803C80C8 &&
                    (anim = (InterfaceTextDef *)info->data) != NULL && anim->useList == 0) {
                    /* Aligned to the focused text: move by its (estimated) width. */
                    scale = 1.0f;
                    if (parent->text != NULL) {
                        len = strlen(parent->text);
                    } else {
                        len = strlen(parent->textBuf);
                    }
                    n = (s32)*(f32 *)anim->font->scaleKeys.keys;
                    if (anim->boxed != 0) {
                        scale = im->focus->textKeys2.delta[0];
                    }
                    w = scale * (f32)(len * (anim->font->height + n));
                    if (obj->desc->alignX <= g_floatZero_803C80C8) {
                        mul = -(0.5f + 0.5f * im->focus->desc->alignX);
                    } else {
                        mul = 0.5f - 0.5f * im->focus->desc->alignX;
                    }
                    obj->position.scale[0] = w * mul + obj->position.scale[0];
                }
                InterfaceManager_RenderObject(imArg, i);
                *(Vec4Local *)obj->position.scale = saved2;
            }
        } else {
            InterfaceManager_RenderObject(imArg, i);
        }
        if (im->hasOffset != 0) {
            *(Vec4Local *)obj->position.scale = saved;
        }
    }
}

extern s8 g_bRenderCenterPoints;
extern s8 g_bRenderInterfaceHelpers;
/* GXColor initialiser images (white, 0xFF8080FF) copied at their use inside the branches */
extern u32 lbl_803C8104;
extern u32 lbl_803C8108;
void CarA_DrawReflection(void *);
void Gfx_SetTextColor(u8, u8, u8, u8);
void Gfx_FontManager_PrintParagraph(char *, f32, f32, u32, u8, f32, f32, f32, u8, u8, f32, f32 *);
void Gfx_FontManager_PrintScale(char *, f32, f32, u8, f32, f32 *, u8);
void InterfaceManager_DrawRadarBlips(void *, void *);
void InterfaceManager_DrawMap();
void InterfaceManager_DrawObject_Standard_Geometry(InterfaceObject *, Interface *);
void InterfaceManager_DrawObject_Standard_Image(void *);

/* The creation parameters of the thing an IOBJ_MODEL / IOBJ_THING object shows (in byte buffers). */
#define EMITTER_PARAMS   ((EmitterParams *)thingInfo)
#define EVENT_SEQ_PARAMS ((EventSeqParams *)thingInfo3)

/* Renders interface object `idx` of the interface `self`: applies parent offsets, draws the
   object by type (image, geometry, text, 3D thing, lines, polygon, map, radar...) and restores its transform. */
void InterfaceManager_RenderObject(void *self, u32 idx)
{
    char buf[0x200];
    u8 thingInfo3[0x50] __attribute__((aligned(16)));
    f32 mtxScale[4][4] __attribute__((aligned(16)));
    f32 mtx[4][4] __attribute__((aligned(16)));
    u8 thingInfo[0x40] __attribute__((aligned(16)));
    f32 oriMtx[4][4] __attribute__((aligned(16)));
    f32 offVec[4] __attribute__((aligned(16)));
    Vec4Local v0;
    Vec4Local savedPos __attribute__((aligned(16)));
    Vec4Local savedRot __attribute__((aligned(16)));
    Vec4Local savedScale __attribute__((aligned(16)));
    Vec4Local camPos __attribute__((aligned(16)));
    Vec4Local vD __attribute__((aligned(16)));
    Vec4Local vC __attribute__((aligned(16)));
    f32 vB[4] __attribute__((aligned(16)));
    f32 vA[4] __attribute__((aligned(16)));
    f32 p1_12[4] __attribute__((aligned(16)));
    f32 p2_12[4] __attribute__((aligned(16)));
    Vec4Local vc;
    Vec4Local vb;
    Vec4Local va;
    Vec4Local p2_cp;
    Vec4Local p1_cp;
    f32 w;
    f32 h;
    u8 c1[4];
    u8 c2[4];
    f32 s;
    f32 c;
    s32 col;
    s32 col2;
    u8 *ro = lbl_800CCD08; /* the file's table of vector initialisers (.rodata) */
    InterfaceObject *obj;
    InterfaceObject *camObj = NULL;
    s8 restored;
    f32 bw;
    f32 bh;
    InterfaceObject *base;
    u32 i;

    obj = (base = ((Interface *)self)->objects) + idx;
    if (obj->hidden != 0 || ((Interface *)self)->hidden != 0) {
        return;
    }
    if (g_bRenderCenterPoints && obj->desc->parentOffset == 0) {
        if (obj->type == IOBJ_TEXT && ((InterfaceTextDef *)obj->data)->paragraph != 0) {
            InterfaceObjectDesc *info = obj->desc;
            InterfaceTextDef *data = (InterfaceTextDef *)obj->data;
            f32 hw;
            f32 hh;
            v0 = *(Vec4Local *)(ro + 0x2B8);
            bw = (f32)data->boxWidth;
            bh = (f32)data->boxHeight;
            hw = 0.5f * bw;
            hh = 0.5f * bh;
            v0.x = (obj->position.scale[0] - hw) - hw * info->alignX;
            v0.y = (obj->position.scale[1] - hh) - hh * info->alignY;
            col = lbl_803C8108;
            va = v0;
            vb = v0;
            vc = v0;
            vb.x += bw;
            vc.y += bh;
            Gfx_Add2DFXLine(&va.x, &vb.x, &col, &col, 1);
            Gfx_Add2DFXLine(&va.x, &vc.x, &col, &col, 1);
            va.x += bw;
            va.y += bh;
            Gfx_Add2DFXLine(&va.x, &vb.x, &col, &col, 1);
            Gfx_Add2DFXLine(&va.x, &vc.x, &col, &col, 1);
        }
        col2 = lbl_803C8104;
        p1_cp = *(Vec4Local *)obj->position.scale;
        p2_cp = *(Vec4Local *)obj->position.scale;
        p1_cp.x -= 10.0f;
        p2_cp.x += 10.0f;
        Gfx_Add2DFXLine(&p1_cp.x, &p2_cp.x, &col2, &col2, 1);
        p1_cp.x += 10.0f;
        p2_cp.x -= 10.0f;
        p1_cp.y -= 10.0f;
        p2_cp.y += 10.0f;
        Gfx_Add2DFXLine(&p1_cp.x, &p2_cp.x, &col2, &col2, 1);
    }
    if (obj->active.reset != 0) {
        return;
    }
    if (obj->active.out == 0) {
        switch (obj->type) {
        case IOBJ_MODEL:
            obj->thingCreated = 0;
            if (obj->thing != NULL) {
                Thing_Release(obj->thing);
                obj->thing = NULL;
            }
            break;
        case IOBJ_THING:
            obj->thingCreated = 0;
            obj->thing = NULL;
            break;
        }
        obj->position.reset = 1;
        obj->rotation.reset = 1;
        obj->scale.reset = 1;
        obj->color.reset = 1;
        obj->uv.reset = 1;
        if (obj->type == IOBJ_ANIMATED_IMAGE) {
            obj->frame.reset = 1;
        }
        if (obj->type == IOBJ_CHILD) {
            InterfaceManager_SetLoadState(&((Interface *)g_interface)[obj->childInterface], INTERFACE_LOAD_INTRO);
        }
        return;
    }
    restored = 0;
    if (obj->parent != NULL) {
        if (obj->anim->position.count == 0) {
            *(Vec4Local *)obj->position.scale = *(Vec4Local *)obj->parent->position.scale;
        }
        if (obj->anim->rotation.count == 0) {
            *(Vec4Local *)obj->rotation.scale = *(Vec4Local *)obj->parent->rotation.scale;
        }
    }
    if (obj->container != NULL) {
        restored = 1;
        savedPos = *(Vec4Local *)obj->position.scale;
        obj->position.scale[0] += obj->container->position.scale[0];
        obj->position.scale[1] += obj->container->position.scale[1];
        obj->position.scale[2] += obj->container->position.scale[2];
        savedRot = *(Vec4Local *)obj->rotation.scale;
        obj->rotation.scale[0] += obj->container->rotation.scale[0];
        obj->rotation.scale[1] += obj->container->rotation.scale[1];
        obj->rotation.scale[2] += obj->container->rotation.scale[2];
        savedScale = *(Vec4Local *)obj->scale.scale;
        obj->scale.scale[0] += obj->container->scale.scale[0];
        obj->scale.scale[1] += obj->container->scale.scale[1];
        obj->scale.scale[2] += obj->container->scale.scale[2];
    }
    if (obj->linkedThing != NULL) {
        for (i = 0; i < ((Interface *)self)->numObjects; i++) {
            base = ((Interface *)self)->objects;
            if (base[i].source == ISRC_CAMERA) {
                camObj = base + i;
                break;
            }
        }
        Gfx_GetCameraPosition(offVec);
        if (camObj != NULL) {
            offVec[0] -= camObj->position.scale[0];
            offVec[1] -= camObj->position.scale[1];
            offVec[2] -= camObj->position.scale[2];
            SetOrientation(&mtx[0][0],
                0.017453292f * (obj->rotation.scale[1] + camObj->rotation.scale[1]),
                0.017453292f * (obj->rotation.scale[0] + camObj->rotation.scale[0]),
                0.017453292f * (obj->rotation.scale[2] + camObj->rotation.scale[2]));
        } else {
            SetOrientation(&mtx[0][0],
                0.017453292f * obj->rotation.scale[1],
                0.017453292f * obj->rotation.scale[0],
                0.017453292f * obj->rotation.scale[2]);
        }
        if (obj->linkedThing->vtable == (void **)g_carAVTable) {
            f32 *carOff = ((PlayerCar *)obj->linkedThing)->config->modelOffset;
            if (180.0f == obj->rotation.scale[2] || -180.0f == obj->rotation.scale[2]) {
                offVec[0] -= carOff[0];
                offVec[1] -= carOff[1];
                offVec[2] -= carOff[2];
            } else {
                offVec[0] += carOff[0];
                offVec[1] += carOff[1];
                offVec[2] += carOff[2];
            }
        }
        if (obj->container != NULL) {
            InterfaceObjectDesc *info = obj->container->desc;
            mtx[3][0] = info->alignX + (offVec[0] + savedPos.x);
            mtx[3][1] = info->alignY + (offVec[1] + savedPos.y);
            mtx[3][2] = offVec[2] + savedPos.z;
        } else {
            mtx[3][0] = offVec[0] + obj->position.scale[0];
            mtx[3][1] = offVec[1] + obj->position.scale[1];
            mtx[3][2] = offVec[2] + obj->position.scale[2];
        }
        memcpy(mtxScale, &g_identity, 0x40);
        mtxScale[0][0] = obj->scale.scale[0];
        mtxScale[1][1] = obj->scale.scale[1];
        mtxScale[2][2] = obj->scale.scale[2];
        MultiplyMatrix(mtxScale, mtx, obj->linkedThing->orientation);
        SubMatrixToQuaternion(obj->linkedThing->orientation, obj->linkedThing->quaternion);
        obj->linkedThing->flags |= THING_FLAG_TRANSLATED;
        if (obj->linkedThing->vtable == (void **)g_carAVTable) {
            CarA_DrawReflection(obj->linkedThing);
        } else {
            ((void (*)(void *))obj->linkedThing->vtable[THING_VT_DRAW])(obj->linkedThing);
        }
    }
    if (obj->source == ISRC_RADAR) {
        if (((Interface *)self)->owner != NULL && ((Interface *)self)->owner->car != 0) {
            InterfaceManager_DrawRadarBlips(obj->position.scale, self);
        }
    } else if (obj->source == ISRC_MAP) {
        InterfaceManager_DrawMap(obj, (u8 *)self);
    } else if (obj->source != ISRC_CAMERA) {
        switch (obj->type) {
        case IOBJ_CHILD:
            if (obj->childInterface != ((Interface *)self)->index) {
                InterfaceManager_RenderInterface(&((Interface *)g_interface)[obj->childInterface]);
            }
            break;
        case IOBJ_IMAGE:
        case IOBJ_ANIMATED_IMAGE:
            InterfaceManager_DrawObject_Standard_Image(obj);
            break;
        case IOBJ_GEOMETRY:
            InterfaceManager_DrawObject_Standard_Geometry(obj, (Interface *)self);
            break;
        case IOBJ_DEBUG_VARS:
            if (!g_bRenderInterfaceHelpers) {
                break;
            }
        case IOBJ_TEXT: {
            u32 count = obj->textShown;
            if (obj->paragraph == 0 && count < obj->textLen) {
                if (obj->text != NULL) {
                    strncpy(buf, obj->text, count);
                } else {
                    strncpy(buf, obj->textBuf, count);
                }
                buf[count] = 0;
            } else {
                if (obj->text != NULL) {
                    strcpy(buf, obj->text);
                } else {
                    strcpy(buf, obj->textBuf);
                }
                count = 1;
            }
            if (count != 0) {
                InterfaceTextDef *txtInfo = (InterfaceTextDef *)obj->desc->data;
                f32 px, py;
                Gfx_SetTextColor(obj->color.color[0], obj->color.color[1], obj->color.color[2], obj->color.color[3]);
                Gfx_FontManager_GetPrintRect(buf, obj->font, &w, &h, obj->textScale.scale[0]);
                if (txtInfo->boxed != 0) {
                    if (obj->paragraph != 0) {
                        w = (f32)txtInfo->boxWidth;
                        h = (f32)txtInfo->boxHeight;
                        w *= 0.5f;
                        h *= 0.5f;
                        px = (obj->position.scale[0] - w) - w * obj->desc->alignX;
                        py = (obj->position.scale[1] - h) - h * obj->desc->alignY;
                        Gfx_FontManager_PrintParagraph(
                            buf, px, py,
                            obj->textShown, obj->font, obj->textScale.scale[0],
                            (f32)txtInfo->boxWidth, (f32)txtInfo->boxHeight,
                            txtInfo->align, txtInfo->justify, txtInfo->lineSpacing, obj->scale.scale);
                    } else {
                        w *= 0.5f * obj->scale.scale[0];
                        h *= 0.5f * obj->scale.scale[1];
                        px = (obj->position.scale[0] - w) - w * obj->desc->alignX;
                        py = (obj->position.scale[1] - h) - h * obj->desc->alignY;
                        Gfx_FontManager_PrintScale(
                            buf, px, py,
                            obj->font, obj->textScale.scale[0], obj->scale.scale, txtInfo->align);
                    }
                } else {
                    if (obj->paragraph != 0) {
                        w = (f32)txtInfo->boxWidth;
                        h = (f32)txtInfo->boxHeight;
                        w *= 0.5f;
                        h *= 0.5f;
                        px = (obj->position.scale[0] - w) - w * obj->desc->alignX;
                        py = (obj->position.scale[1] - h) - h * obj->desc->alignY;
                        Gfx_FontManager_PrintParagraph(
                            buf, px, py,
                            obj->textShown, obj->font, obj->textScale.scale[0],
                            (f32)txtInfo->boxWidth, (f32)txtInfo->boxHeight,
                            txtInfo->align, txtInfo->justify, txtInfo->lineSpacing, NULL);
                    } else {
                        w *= 0.5f;
                        h *= 0.5f;
                        px = (obj->position.scale[0] - w) - w * obj->desc->alignX;
                        py = (obj->position.scale[1] - h) - h * obj->desc->alignY;
                        Gfx_FontManager_Print(
                            buf, px, py,
                            obj->font, obj->textScale.scale[0], txtInfo->align);
                    }
                }
            }
            break;
        }
        case IOBJ_MODEL: {
            if (obj->thingCreated == 0) {
                EMITTER_PARAMS->type = obj->data;
                EMITTER_PARAMS->range = 0.0f;
                EMITTER_PARAMS->position[2] = 0.0f;
                EMITTER_PARAMS->position[1] = 0.0f;
                EMITTER_PARAMS->position[0] = 0.0f;
                EMITTER_PARAMS->velocity[2] = 0.0f;
                EMITTER_PARAMS->velocity[1] = 0.0f;
                EMITTER_PARAMS->velocity[0] = 0.0f;
                EMITTER_PARAMS->rotation[2] = 0.0f;
                EMITTER_PARAMS->rotation[1] = 0.0f;
                EMITTER_PARAMS->rotation[0] = 0.0f;
                EMITTER_PARAMS->rotation[3] = 1.0f;
                EMITTER_PARAMS->owner = 0;
                obj->thing = ThingManager_DARYL_CreateThing(THING_KIND_EMITTER, thingInfo);
                obj->thingCreated = 1;
            }
            if (obj->thing != NULL) {
                InterfaceObject *camObj2;
                for (i = 0, camObj2 = NULL; i < ((Interface *)self)->numObjects; i++) {
                    base = ((Interface *)self)->objects;
                    if (base[i].source == ISRC_CAMERA) {
                        camObj2 = base + i;
                        break;
                    }
                }
                Gfx_GetCameraPosition((f32 *)&camPos);
                if (camObj2 != NULL) {
                    PSVECSubtract((s32)&camPos, (s32)camObj2->position.scale, &camPos);
                    SetOrientation(&oriMtx[0][0],
                        0.017453292f * (obj->rotation.scale[1] + camObj2->rotation.scale[1]),
                        0.017453292f * (obj->rotation.scale[0] + camObj2->rotation.scale[0]),
                        0.017453292f * (obj->rotation.scale[2] + camObj2->rotation.scale[2]));
                } else {
                    SetOrientation(&oriMtx[0][0],
                        0.017453292f * obj->rotation.scale[1],
                        0.017453292f * obj->rotation.scale[0],
                        0.017453292f * obj->rotation.scale[2]);
                }
                oriMtx[3][0] = camPos.x;
                oriMtx[3][1] = camPos.y;
                oriMtx[3][2] = camPos.z;
                XformVec(oriMtx, obj->position.scale, &camPos);
                *(Vec4Local *)((PhysicalObject *)obj->thing)->position = camPos;
            }
            break;
        }
        case IOBJ_THING: {
            if (obj->thingCreated == 0) {
                EVENT_SEQ_PARAMS->type = obj->data;
                EVENT_SEQ_PARAMS->position[2] = 0.0f;
                EVENT_SEQ_PARAMS->position[1] = 0.0f;
                EVENT_SEQ_PARAMS->position[0] = 0.0f;
                EVENT_SEQ_PARAMS->velocity[2] = 0.0f;
                EVENT_SEQ_PARAMS->velocity[1] = 0.0f;
                EVENT_SEQ_PARAMS->velocity[0] = 0.0f;
                EVENT_SEQ_PARAMS->rotation[2] = 0.0f;
                EVENT_SEQ_PARAMS->rotation[1] = 0.0f;
                EVENT_SEQ_PARAMS->rotation[0] = 0.0f;
                EVENT_SEQ_PARAMS->rotation[3] = 1.0f;
                EVENT_SEQ_PARAMS->owner = 0;
                EVENT_SEQ_PARAMS->timeScale = 0.0f;
                EVENT_SEQ_PARAMS->unk4c = 0.0f;
                *(Vec4Words *)EVENT_SEQ_PARAMS->zero = *(Vec4Words *)g_zeroVector;
                obj->thing = ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, thingInfo3);
                obj->thingCreated = 1;
            }
            if (obj->thing != NULL) {
                *(Vec4Local *)((PhysicalObject *)obj->thing)->position = *(Vec4Local *)obj->position.scale;
            }
            break;
        }
        case IOBJ_GUIDE_LINE:
            if (g_bRenderInterfaceHelpers) {
                InterfaceManager_DrawLine(obj);
            }
            break;
        case IOBJ_GRID_BOX:
            if (g_bRenderInterfaceHelpers) {
                InterfaceManager_DrawBox(obj);
            }
            break;
        case IOBJ_VECTOR_LINES: {
            /* Up to four line segments whose vectors are the object's animated tracks:
               rotation, scale, then two value pairs of the UV track. */
            *(Vec4Words *)vB = *(Vec4Words *)(ro + 0x2C8);
            *(Vec4Words *)vA = *(Vec4Words *)(ro + 0x2D8);
            vB[0] = obj->uv.cur.v[0];
            vB[1] = obj->uv.cur.v[1];
            vA[0] = obj->uv.cur.v[6];
            vA[1] = obj->uv.cur.v[7];
            vD = *(Vec4Local *)obj->position.scale;
            PSVECAdd(&vD, obj->rotation.scale, &vC);
            Gfx_Add2DFXLine(&vD.x, &vC.x, (s32 *)obj->color.color, (s32 *)obj->color.color, 5);
            if (obj->desc->chained != 0) {
                vD = vC;
            }
            PSVECAdd(&vD, obj->scale.scale, &vC);
            Gfx_Add2DFXLine(&vD.x, &vC.x, (s32 *)obj->color.color, (s32 *)obj->color.color, 5);
            if (obj->desc->chained != 0) {
                vD = vC;
            }
            PSVECAdd(&vD, vB, &vC);
            Gfx_Add2DFXLine(&vD.x, &vC.x, (s32 *)obj->color.color, (s32 *)obj->color.color, 5);
            if (obj->desc->chained != 0) {
                vD = vC;
            }
            PSVECAdd(&vD, vA, &vC);
            Gfx_Add2DFXLine(&vD.x, &vC.x, (s32 *)obj->color.color, (s32 *)obj->color.color, 5);
            break;
        }
        case IOBJ_POLYLINE: {
            u32 k;
            f32 rot;
            f32 zero;
            InterfacePolyline *poly = (InterfacePolyline *)obj->desc->data;
            *(Vec4Words *)p1_12 = *(Vec4Words *)(ro + 0x2E8);
            *(Vec4Words *)p2_12 = *(Vec4Words *)(ro + 0x2F8);
            if (poly->count != 0) {
                InterfacePolyPoint *pts = poly->points;
                c1[0] = (s32)(pts[0].r + obj->color.color[0]) / 2;
                c1[1] = (s32)(pts[0].g + obj->color.color[1]) / 2;
                c1[2] = (s32)(pts[0].b + obj->color.color[2]) / 2;
                c1[3] = (s32)(pts[0].a + obj->color.color[3]) / 2;
                p1_12[0] = pts[0].x * obj->scale.scale[0];
                p1_12[1] = pts[0].y * obj->scale.scale[1];
                PSVECAdd(obj->position.scale, p1_12, p1_12);
                zero = 0.0f;
                for (k = 1; k < poly->count; k++) {
                    c2[0] = (s32)(obj->color.color[0] + poly->points[k].r) / 2;
                    c2[1] = (s32)(obj->color.color[1] + poly->points[k].g) / 2;
                    c2[2] = (s32)(obj->color.color[2] + poly->points[k].b) / 2;
                    c2[3] = (s32)(obj->color.color[3] + poly->points[k].a) / 2;
                    p2_12[0] = obj->scale.scale[0] * poly->points[k].x;
                    p2_12[1] = obj->scale.scale[1] * poly->points[k].y;
                    rot = obj->rotation.scale[0];
                    if (rot != zero) {
                        f32 ang = 57.29578f * ArcTan(p2_12[0], p2_12[1]) + rot;
                        f32 len = Sqrt(p2_12[0] * p2_12[0] + p2_12[1] * p2_12[1]);
                        SinCos(ang, &s, &c);
                        p2_12[0] = len * s;
                        p2_12[1] = len * c;
                    }
                    PSVECAdd(obj->position.scale, p2_12, p2_12);
                    Gfx_Add2DFXLine(p1_12, p2_12, (s32 *)c1, (s32 *)c2, poly->lineMode);
                    *(Vec4F64 *)p1_12 = *(Vec4F64 *)p2_12;
                    *(u32 *)c1 = *(u32 *)c2;
                }
            }
            break;
        }
        }
    }
    if (restored) {
        *(Vec4Local *)obj->position.scale = savedPos;
        *(Vec4Local *)obj->rotation.scale = savedRot;
        *(Vec4Local *)obj->scale.scale = savedScale;
    }
}
static inline Vec4Local TargetArrow_GetTarget(void) {
    if (TARGET_ARROW->overridePos != NULL) {
        return *(Vec4Local *)TARGET_ARROW->overridePos;
    }
    return *(Vec4Local *)TARGET_ARROW->targetPos;
}

/* Draws an interface object's geometry. ISRC_TARGET_ARROW is the target arrow, billboarded
 * toward the current target; other objects are placed with scale * orientation * position,
 * relative to the camera (and to the interface's ISRC_CAMERA reference object, if any). */
void InterfaceManager_DrawObject_Standard_Geometry(InterfaceObject *obj, Interface *list)
{
    f32 mtxScale[4][4] __attribute__((aligned(16)));
    f32 mtxModel[4][4] __attribute__((aligned(16)));
    f32 mtxOut[4][4] __attribute__((aligned(16)));
    f32 mtxView[4][4] __attribute__((aligned(16)));
    f32 mtxScaleModel[4][4] __attribute__((aligned(16)));
    Vec4Local camPos __attribute__((aligned(16)));
    Vec4Local camX __attribute__((aligned(16)));
    Vec4Local camY __attribute__((aligned(16)));
    Vec4Local camZ __attribute__((aligned(16)));
    Vec4Local dir __attribute__((aligned(16)));
    Vec4Local tgt;
    f32 offX;
    f32 offY;
    f32 offZ;
    f32 t;
    f32 sinHalfFov;
    f32 cosA;
    f32 sinA;
    InterfaceObject *refObj;
    u32 i;

    if (obj->geometry == NULL) {
        return;
    }
    if (obj->source == ISRC_TARGET_ARROW) {
        f32 scale;
        sinHalfFov = sin(0.5f * (0.017453292f * Gfx_GetProjectionMatrix()));
        if (TARGET_ARROW->targetPos == 0 || GameSettings_GetCodeVariable(0x198, 0) != 0) {
            return;
        }
        Gfx_GetCameraPosition((f32 *)&camPos);
        Gfx_GetCameraVector(&camX.x, &camY.x, &camZ.x);
        scale = 0.1f;
        offX = -obj->position.scale[0] * scale;
        offY = scale * (1.1f * -sinHalfFov * obj->position.scale[2]);
        offZ = 0.1f * Sqrt(225.0f - sinHalfFov * (sinHalfFov * (obj->position.scale[2] * obj->position.scale[2])));
        mtxScale[0][0] = -camZ.x;
        mtxScale[0][1] = -camZ.y;
        mtxScale[0][2] = -camZ.z;
        mtxScale[1][0] = camY.x;
        mtxScale[1][1] = camY.y;
        mtxScale[1][2] = camY.z;
        mtxScale[2][0] = -camX.x;
        mtxScale[2][1] = -camX.y;
        mtxScale[2][2] = -camX.z;
        mtxScale[3][0] = camPos.x - (mtxScale[0][0] * offX + mtxScale[1][0] * offY + mtxScale[2][0] * offZ);
        mtxScale[3][1] = camPos.y - (mtxScale[0][1] * offX + mtxScale[1][1] * offY + mtxScale[2][1] * offZ);
        mtxScale[3][2] = camPos.z - (mtxScale[0][2] * offX + mtxScale[1][2] * offY + mtxScale[2][2] * offZ);
        mtxScale[2][3] = 0.0f;
        mtxScale[1][3] = 0.0f;
        mtxScale[0][3] = 0.0f;
        mtxScale[3][3] = 1.0f;
        tgt = TargetArrow_GetTarget();
        if (((f32 *)TARGET_ARROW->prevPos) != NULL && TARGET_ARROW->overrideTime < 0x13) {
            TARGET_ARROW->overrideTime += 1;
            t = (f32)TARGET_ARROW->overrideTime / 20.0f;
            tgt.x = (((f32 *)TARGET_ARROW->prevPos))[0] + t * (tgt.x - (((f32 *)TARGET_ARROW->prevPos))[0]);
            tgt.y = (((f32 *)TARGET_ARROW->prevPos))[1] + t * (tgt.y - (((f32 *)TARGET_ARROW->prevPos))[1]);
            tgt.z = (((f32 *)TARGET_ARROW->prevPos))[2] + t * (tgt.z - (((f32 *)TARGET_ARROW->prevPos))[2]);
        }
        dir.x = tgt.x - mtxScale[3][0];
        dir.y = tgt.y - mtxScale[3][1];
        dir.z = tgt.z - mtxScale[3][2];
        camZ.y = 0.0f;
        camX.y = 0.0f;
        dir.y = 0.0f;
        if (PSVECSquareMag(&dir.x)) {
            PSVECNormalize(&dir.x, &dir.x);
        }
        if (PSVECSquareMag(&camX.x)) {
            PSVECNormalize(&camX.x, &camX.x);
        }
        if (PSVECSquareMag(&camZ.x)) {
            PSVECNormalize(&camZ.x, &camZ.x);
        }
        cosA = -PSVECDotProduct(&camX.x, &dir.x);
        sinA = -PSVECDotProduct(&camZ.x, &dir.x);
        memcpy(mtxModel, &g_identity, 0x40);
        {
            f32 scale = 0.1f;
            mtxModel[0][0] = cosA * scale;
            mtxModel[0][2] = -sinA * scale;
            mtxModel[1][0] = 0.0f;
            mtxModel[1][1] = scale;
            mtxModel[1][2] = 0.0f;
            mtxModel[2][0] = sinA * scale;
            mtxModel[2][2] = cosA * scale;
        }
        MultiplyMatrix(mtxModel, mtxScale, mtxOut);
        Gfx_DrawGeometry(obj->geometry, mtxOut);
        return;
    }
    refObj = NULL;
    for (i = 0; i < list->numObjects; i++) {
        if (list->objects[i].source == ISRC_CAMERA) {
            refObj = &list->objects[i];
            break;
        }
    }
    Gfx_GetCameraPosition((f32 *)&camPos);
    Gfx_GetCameraVector(&camX.x, &camY.x, &camZ.x);
    if (camZ.x == 0.0f && camZ.y == 0.0f && camZ.z == 0.0f) {
        PSVECCrossProduct(&camY.x, &camX.x, &camZ.x);
    }
    mtxView[0][0] = camZ.x;
    mtxView[0][1] = camZ.y;
    mtxView[0][2] = camZ.z;
    mtxView[1][0] = camY.x;
    mtxView[1][1] = camY.y;
    mtxView[1][2] = camY.z;
    mtxView[2][0] = camX.x;
    mtxView[2][1] = camX.y;
    mtxView[2][2] = camX.z;
    mtxView[2][3] = 0.0f;
    mtxView[1][3] = 0.0f;
    mtxView[0][3] = 0.0f;
    mtxView[3][3] = 1.0f;
    if (refObj != NULL) {
        mtxView[3][0] = mtxView[0][0] * (camPos.x - refObj->position.scale[0]) + mtxView[1][0] * (camPos.y - refObj->position.scale[1]) + mtxView[2][0] * (camPos.z - refObj->position.scale[2]);
        mtxView[3][1] = mtxView[0][1] * (camPos.x - refObj->position.scale[0]) + mtxView[1][1] * (camPos.y - refObj->position.scale[1]) + mtxView[2][1] * (camPos.z - refObj->position.scale[2]);
        mtxView[3][2] = mtxView[0][2] * (camPos.x - refObj->position.scale[0]) + mtxView[1][2] * (camPos.y - refObj->position.scale[1]) + mtxView[2][2] * (camPos.z - refObj->position.scale[2]);
        SetOrientation(&mtxModel[0][0], 0.017453292f * (obj->rotation.scale[1] + refObj->rotation.scale[1]),
                       0.017453292f * (obj->rotation.scale[0] + refObj->rotation.scale[0]),
                       0.017453292f * (obj->rotation.scale[2] + refObj->rotation.scale[2]));
    } else {
        mtxView[3][0] = mtxView[0][0] * camPos.x + mtxView[1][0] * camPos.y + mtxView[2][0] * camPos.z;
        mtxView[3][1] = mtxView[0][1] * camPos.x + mtxView[1][1] * camPos.y + mtxView[2][1] * camPos.z;
        mtxView[3][2] = mtxView[0][2] * camPos.x + mtxView[1][2] * camPos.y + mtxView[2][2] * camPos.z;
        SetOrientation(&mtxModel[0][0], 0.017453292f * obj->rotation.scale[1],
                       0.017453292f * obj->rotation.scale[0],
                       0.017453292f * obj->rotation.scale[2]);
    }
    mtxModel[3][0] = obj->position.scale[0];
    mtxModel[3][1] = obj->position.scale[1];
    mtxModel[3][2] = obj->position.scale[2];
    memcpy(mtxScale, &g_identity, 0x40);
    mtxScale[0][0] = obj->scale.scale[0];
    mtxScale[1][1] = obj->scale.scale[1];
    mtxScale[2][2] = obj->scale.scale[2];
    MultiplyMatrix(mtxScale, mtxModel, mtxScaleModel);
    MultiplyMatrix(mtxScaleModel, mtxView, mtxOut);
    Gfx_DrawGeometry(obj->geometry, mtxOut);
}

void *Gfx_Add2DRectangle(void);
void Gfx_Add2DRectangleBack(void *);
void SinCos(f32, f32 *, f32 *);
extern f32 g_floatZero_803C80C8;
typedef struct ImageScale {
    char pad_00[0x30];
    f32 scaleX;
    f32 scaleY;
} ImageScale;

typedef struct InterfaceImageObject {
    char pad_00[0x24];
    u32 color;
    char pad_28[8];
    f32 width;
    f32 height;
    char pad_38[0x28];
    f32 posX;
    f32 posY;
    f32 depth;
    char pad_6C[0x24];
    f32 rotation;
    char pad_94[0x2C];
    f32 u0;
    f32 v1;
    char pad_C8[0x10];
    f32 u1;
    f32 v0;
    char pad_E0[0x161];
    u8 quadFlags;
    char pad_242[8];
    u16 texture;
    char pad_24C[0x10];
    ImageScale *parentScale;
} InterfaceImageObject;

/* Draws an interface image object as a textured 2D quad, rotated about its position when
   it has a rotation; with a depth set, the quad is deferred to the back list. */
void InterfaceManager_DrawObject_Standard_Image(void *objArg) {
    InterfaceImageObject *obj = objArg;
    Gfx2DQuad tmpQuad;
    f32 sinA, cosA;
    Gfx2DQuad *quad;
    f32 half, zero, halfW, halfH;
    u32 color;
    if (obj->texture == 0xffff) return;
    if (0.0f != obj->depth) quad = &tmpQuad;
    else quad = (Gfx2DQuad *)Gfx_Add2DRectangle();
    quad->mode = obj->quadFlags;
    half = 0.5f;
    zero = 0.0f;
    quad->texture = obj->texture;
    halfW = half * obj->width + half * (obj->parentScale->scaleX * obj->width);
    halfH = half * obj->height + half * (obj->parentScale->scaleY * obj->height);
    quad->vtx[0].x = -halfW;
    quad->vtx[0].y = -halfH;
    quad->vtx[1].x = -halfW + obj->width;
    quad->vtx[1].y = -halfH;
    quad->vtx[2].x = -halfW + obj->width;
    quad->vtx[2].y = -halfH + obj->height;
    quad->vtx[3].x = -halfW;
    quad->vtx[3].y = -halfH + obj->height;
    quad->vtx[0].u = obj->u0;
    quad->vtx[0].v = obj->v0;
    quad->vtx[1].u = obj->u1;
    quad->vtx[1].v = quad->vtx[0].v;
    quad->vtx[2].u = quad->vtx[1].u;
    quad->vtx[2].v = obj->v1;
    quad->vtx[3].u = quad->vtx[0].u;
    quad->vtx[3].v = quad->vtx[2].v;
    color = obj->color;
    quad->vtx[0].color.packed = color;
    quad->vtx[1].color.packed = color;
    quad->vtx[2].color.packed = color;
    quad->vtx[3].color.packed = color;
    if (obj->rotation != zero) {
        f32 vx;
        SinCos(obj->rotation, &sinA, &cosA);
        vx = quad->vtx[0].x;
        quad->vtx[0].x = obj->posX + (vx * cosA - quad->vtx[0].y * sinA);
        quad->vtx[0].y = obj->posY + (vx * sinA + quad->vtx[0].y * cosA);
        vx = quad->vtx[1].x;
        quad->vtx[1].x = obj->posX + (vx * cosA - quad->vtx[1].y * sinA);
        quad->vtx[1].y = obj->posY + (vx * sinA + quad->vtx[1].y * cosA);
        vx = quad->vtx[2].x;
        quad->vtx[2].x = obj->posX + (vx * cosA - quad->vtx[2].y * sinA);
        quad->vtx[2].y = obj->posY + (vx * sinA + quad->vtx[2].y * cosA);
        vx = quad->vtx[3].x;
        quad->vtx[3].x = obj->posX + (vx * cosA - quad->vtx[3].y * sinA);
        quad->vtx[3].y = obj->posY + (vx * sinA + quad->vtx[3].y * cosA);
    } else {
        quad->vtx[0].x += obj->posX; quad->vtx[0].y += obj->posY;
        quad->vtx[1].x += obj->posX; quad->vtx[1].y += obj->posY;
        quad->vtx[2].x += obj->posX; quad->vtx[2].y += obj->posY;
        quad->vtx[3].x += obj->posX; quad->vtx[3].y += obj->posY;
    }
    if (0.0f != obj->depth) Gfx_Add2DRectangleBack(quad);
}

/* Things the target arrow can be pointed at by a script (TargetArrowAction.type). */
#define TARGET_ARROW_NONE        0
#define TARGET_ARROW_VEHICLE     1  /* a VehiclePlacement: its car, else the placement */
#define TARGET_ARROW_DESTRUCTIBLE 2 /* a DestructiblePlacement */
#define TARGET_ARROW_FOLLOW      3  /* a placed thing, followed (its driver's car while it has one) */
#define TARGET_ARROW_THING       4
#define TARGET_ARROW_POSITION    6  /* a point */

typedef struct TargetArrowFollowPlacement {
    f32 position[4];        /* 0x00 */
    u8 pad10[0x14];
    PhysicalObject *thing;  /* 0x24 */
} TargetArrowFollowPlacement;

typedef struct TargetArrowThingRef {
    u8 pad00[0x10];
    PhysicalObject *thing;  /* 0x10 */
} TargetArrowThingRef;

typedef struct TargetArrowAction {
    s32 type;
    void *object;
} TargetArrowAction;
extern u8 g_thingManager[];
extern s32 Gfx_FontManager_AddFont(u16, u8, f32, f32, f32);
void Player_RefreshInterface();
typedef struct DropShipObjState {
    u8 stateId;
    u8 pad_01[3];
    s32 duration;
    u8 pad_08[4];
} DropShipObjState;
typedef struct DropShipObjData {
    u8 pad_00[0x64];
    u32 numStates;
    DropShipObjState *states;
} DropShipObjData;
typedef struct DropShipElement {
    u8 pad_00[0x240];
    u8 active;
    u8 pad_241[4];
    u8 type;
    u8 pad_246[0x16];
    DropShipObjData *objData;
    u8 pad_260[0x300 - 0x260];
} DropShipElement;
typedef struct DropShipCamState {
    u8 pad_00[6];
    s16 mode;
} DropShipCamState;
typedef struct DropShipCamHolder {
    u8 pad_00[8];
    DropShipCamState *camState;
} DropShipCamHolder;
typedef struct DropShipInterface {
    u32 numElements;
    u32 state;
    u8 pad_08[0x10];
    f32 animTimer;
    DropShipCamHolder *camHolder;
    u8 pad_20[0x68];
    DropShipElement *elements;
    u8 pad_8C[0x170 - 0x8C];
} DropShipInterface;
void DropShip_PullCameraForward(s32);
void DropShip_PullCameraBack(s32);
void DropShip_StartChildInterface(s32, u32);
typedef struct MapWorldData {
    u8 pad_00[4];
    f32 scaleX;
    f32 scaleZ;
    u8 pad_0C[0x4C];
    f32 originX;
    f32 originZ;
    f32 halfWidth;
    f32 halfHeight;
    u8 pad_68[0x10];
    u32 mapTexture;
} MapWorldData;
typedef struct MapTransform {
    u8 pad_00[0x30];
    f32 dirX;
    u8 pad_34[4];
    f32 dirZ;
    u8 pad_3C[4];
    f32 posX;
    u8 pad_44[4];
    f32 posZ;
} MapTransform;
typedef struct MapActor {
    u8 pad_00[0x2C];
    MapTransform *transform;
} MapActor;
typedef struct MapPlayer {
    u8 pad_00[8];
    MapActor *actor;
} MapPlayer;
typedef struct MapWidget {
    u8 pad_00[0x24];
    s32 color;
    u8 pad_28[8];
    f32 width;
    f32 height;
    u8 pad_38[0x28];
    f32 x;
    f32 y;
} MapWidget;
void *World_GetGameData(void);
void SinCosRad(f32 *, f32 *, f32);
s32 NavHolder_FindIndexOfNearestNavPoint();
extern u8 g_cameraManager[1616];
f32 GetCodeVariable(void **, u32);
extern u8 g_cameraManager[];


/* Draws the animated radar blips for all active things, clamped to the radar edge. */
#define RADAR_BLIP_POOL  0x77770 /* the radar blip pool in g_thingManager */
#define RADAR_BLIP_COUNT 64
#define RADAR_BLIP_SLOT(i) ((RadarBlip *)(g_thingManager + RADAR_BLIP_POOL + (i) * sizeof(RadarBlip)))
#define RADAR_RANGE      47.0f   /* radar radius in pixels; farther blips sit on the edge */
#define RADAR_SCALE      0.05f   /* pixels per world unit */
void InterfaceManager_DrawRadarBlips(void *radarCenter, void *interface) {
    extern u32 g_radarBlip;
    extern u8 g_thingManager[];
    u8 *targets[32];
    f32 camCos;
    f32 camSin;
    u8 color[4];
    u32 count;
    PlayerCar *camera;
    Gfx2DQuad *rect;
    u32 i;
    f32 u1;
    f32 u0;
    f32 dx;
    f32 dz;
    f32 screenX;
    f32 screenY;

    count = GetAllTargets(targets);
    camera = ((Interface *)interface)->owner->car;
    if (((Interface *)interface)->paused == 0) g_radarBlip += 1;
    if (g_radarBlip > 0xF) g_radarBlip = 0;
    /* The icon texture is a 4x4 sheet: the blip animates through the frames of a row. */
    u0 = 0.25f * (f32)(g_radarBlip >> 2);
    if (camera == NULL || count == 0) return;
    SinCosRad(&camSin, &camCos, ArcTan(camera->orientation[8 + 2], camera->orientation[8]));
    camSin *= -1.0f;
    camCos *= -1.0f;
    u1 = 0.25f + u0;
    for (i = 0; i < RADAR_BLIP_COUNT; i++) {
        u32 *flags = &RADAR_BLIP_SLOT(i)->flags;
        if ((*flags & THING_FLAG_FREE) == 0) {
            /* The slot is read through its pool address, and through blip (from flags) after the call. */
            RadarBlip *blip = (RadarBlip *)((u8 *)flags - 0x74);
            dx = RADAR_SCALE * (RADAR_BLIP_SLOT(i)->drawPos.x - camera->position[0]);
            dz = RADAR_SCALE * (RADAR_BLIP_SLOT(i)->drawPos.z - camera->position[2]);
            *(u32 *)color = *RADAR_BLIP_SLOT(i)->def->radarColor;
            rect = Gfx_Add2DRectangle();
            if ((dx * dx + dz * dz) > RADAR_RANGE * RADAR_RANGE) {
                f32 inv = RADAR_RANGE / Sqrt(dx * dx + dz * dz);
                /* Out of range: shown in red on the edge. */
                color[1] = 0;
                color[2] = 0;
                screenX = inv * (dx * camSin - dz * camCos) + ((f32 *)radarCenter)[0];
                screenY = inv * (dx * camCos + dz * camSin) + ((f32 *)radarCenter)[1];
            } else {
                screenX = ((f32 *)radarCenter)[0] + (dx * camSin - dz * camCos);
                screenY = ((f32 *)radarCenter)[1] + (dx * camCos + dz * camSin);
            }
            rect->vtx[0].x = screenX - 4.0f;
            rect->vtx[0].y = screenY - 4.0f;
            rect->vtx[1].x = screenX + 4.0f;
            rect->vtx[1].y = screenY - 4.0f;
            rect->vtx[2].x = screenX + 4.0f;
            rect->vtx[2].y = screenY + 4.0f;
            rect->vtx[3].x = screenX - 4.0f;
            rect->vtx[3].y = screenY + 4.0f;
            rect->vtx[0].color.packed = *(u32 *)color;
            rect->vtx[1].color.packed = *(u32 *)color;
            rect->vtx[2].color.packed = *(u32 *)color;
            rect->vtx[3].color.packed = *(u32 *)color;
            rect->mode = 2;
            rect->texture = blip->def->radarTexture;
            rect->vtx[0].u = u0;
            rect->vtx[0].v = 0.75f;
            rect->vtx[1].u = u1;
            rect->vtx[1].v = 0.75f;
            rect->vtx[2].u = u1;
            rect->vtx[2].v = 0.5f;
            rect->vtx[3].u = u0;
            rect->vtx[3].v = 0.5f;
        }
    }
}

/* Action handler: creates the interface whose id is the first action argument. */
s32 ActionInterfacePlay(s32 *args) {
    u32 pad[2];
    pad[0] = 0;
    InterfaceManager_Create(*args, 0, 0);
    return 1;
}

typedef struct ActionHUDModeParams {
    u32 pad_00;
    u32 mode;
} ActionHUDModeParams;
typedef struct PlayerInterfaceOwner {
    u8 pad_00[0x68];
    u32 interfaceId;
} PlayerInterfaceOwner;
/* For every active camera's player: mode 1 refreshes its HUD interface, any other mode releases the interface and clears its id. Always returns 1. */
s32 ActionHUDChangeMode(void *params) {
    u8 *base;
    u8 *camera;
    s32 i;

    base = g_cameraManager;
    i = 0;
    camera = base;
    while (i < base[0x640]) {
        if (((ActionHUDModeParams *)params)->mode == 1) {
            Player_RefreshInterface(*(void **)camera);
        } else {
            InterfaceManager_ReleaseInterface(((PlayerInterfaceOwner *)*(u8 **)camera)->interfaceId);
            ((PlayerInterfaceOwner *)*(u8 **)camera)->interfaceId = -1;
        }
        camera += 0x190;
        i++;
    }
    return 1;
}

/* Draws the minimap: a rotated map texture centred on the player's position plus a small white marker square. */
void InterfaceManager_DrawMap(MapWidget *widget, MapPlayer *player) {
    f32 posX;
    f32 posZ;
    f32 halfW;
    f32 halfH;
    f32 scaleX;
    f32 scaleZ;
    f32 originX;
    f32 originZ;
    u8 white[4];
    Gfx2DQuad *rect;
    MapTransform *obj;
    f32 cosA;
    f32 sinA;

    if (player->actor != NULL && player->actor->transform != NULL && ((MapWorldData *)World_GetGameData())->mapTexture != 0) {
        obj = player->actor->transform;
        posX = obj->posX;
        posZ = obj->posZ;
    } else {
        return;
    }

    scaleX = ((MapWorldData *)World_GetGameData())->scaleX;
    scaleZ = ((MapWorldData *)World_GetGameData())->scaleZ;
    originX = ((MapWorldData *)World_GetGameData())->originX;
    originZ = ((MapWorldData *)World_GetGameData())->originZ;
    halfW = ((MapWorldData *)World_GetGameData())->halfWidth;
    halfH = ((MapWorldData *)World_GetGameData())->halfHeight;
    rect = Gfx_Add2DRectangle();
    rect->mode = 2;
    rect->texture = ((MapWorldData *)World_GetGameData())->mapTexture;
    rect->vtx[0].x = widget->x;
    rect->vtx[0].y = widget->y;
    rect->vtx[1].x = widget->x + widget->width;
    posX = originX + (posX / scaleX);
    posZ = originZ + (-posZ / scaleZ);
    rect->vtx[1].y = widget->y;
    rect->vtx[2].x = widget->x + widget->width;
    rect->vtx[2].y = widget->y + widget->height;
    rect->vtx[3].x = widget->x;
    rect->vtx[3].y = widget->y + widget->height;
    obj = player->actor->transform;
    SinCosRad(&cosA, &sinA, 2.3561945f + ArcTan(obj->dirZ, obj->dirX));
    rect->vtx[0].u = posX - halfW * sinA;
    rect->vtx[0].v = posZ + halfH * cosA;
    rect->vtx[1].u = posX + halfW * cosA;
    rect->vtx[1].v = posZ + halfH * sinA;
    rect->vtx[2].u = posX + halfW * sinA;
    rect->vtx[2].v = posZ - halfH * cosA;
    rect->vtx[3].u = posX - halfW * cosA;
    rect->vtx[3].v = posZ - halfH * sinA;
    rect->vtx[0].color.packed = widget->color;
    rect->vtx[1].color.packed = widget->color;
    rect->vtx[2].color.packed = widget->color;
    rect->vtx[3].color.packed = widget->color;
    rect = Gfx_Add2DRectangle();
    rect->mode = 2;
    rect->texture = 0xFFFF;
    rect->vtx[0].x = (widget->x + widget->width / 2.0f) - 1.0f;
    white[2] = 0xFF;
    white[1] = 0xFF;
    white[0] = 0xFF;
    rect->vtx[0].y = (widget->y + widget->height / 2.0f) - 1.0f;
    white[3] = 0xFF;
    rect->vtx[1].x = (widget->x + widget->width / 2.0f) + 1.0f;
    rect->vtx[1].y = (widget->y + widget->height / 2.0f) - 1.0f;
    rect->vtx[2].x = (widget->x + widget->width / 2.0f) + 1.0f;
    rect->vtx[2].y = (widget->y + widget->height / 2.0f) + 1.0f;
    rect->vtx[3].x = (widget->x + widget->width / 2.0f) - 1.0f;
    rect->vtx[3].y = (widget->y + widget->height / 2.0f) + 1.0f;
    rect->vtx[0].u = 0.0f;
    rect->vtx[0].v = 1.0f;
    rect->vtx[1].u = 1.0f;
    rect->vtx[1].v = 1.0f;
    rect->vtx[2].u = 1.0f;
    rect->vtx[2].v = 0.0f;
    rect->vtx[3].u = 0.0f;
    rect->vtx[3].v = 0.0f;
    rect->vtx[0].color.packed = *(u32 *)white;
    rect->vtx[1].color.packed = *(u32 *)white;
    rect->vtx[2].color.packed = *(u32 *)white;
    rect->vtx[3].color.packed = *(u32 *)white;
}

s32 ActionTargetArrowSetTarget(TargetArrowAction *action) {
    f32 *targetPos;
    void *object;
    TargetArrowState *arrow = (TargetArrowState *)g_TargetArrow;
    /* Selects the target position used by the interface arrow. */
    arrow->targetEntity = NULL;
    switch (action->type) {
    case TARGET_ARROW_VEHICLE:
        object = action->object;
        if (((VehiclePlacement *)object)->car != NULL) targetPos = ((VehiclePlacement *)object)->car->position;
        else targetPos = object;
        break;
    case TARGET_ARROW_THING:
        object = ((TargetArrowThingRef *)action->object)->thing;
        if (object != NULL) targetPos = ((PhysicalObject *)object)->position;
        else targetPos = (f32 *)g_zeroVector;
        break;
    case TARGET_ARROW_DESTRUCTIBLE:
        object = action->object;
        if (((DestructiblePlacement *)object)->thing != NULL) targetPos = ((DestructiblePlacement *)object)->thing->position;
        else targetPos = object;
        break;
    case TARGET_ARROW_FOLLOW:
        object = action->object;
        if (((TargetArrowFollowPlacement *)object)->thing != NULL) {
            arrow->targetEntity = ((TargetArrowFollowPlacement *)object)->thing;
            targetPos = ((TargetArrowFollowPlacement *)object)->thing->position;
        } else targetPos = object;
        break;
    case TARGET_ARROW_POSITION:
        targetPos = action->object;
        break;
    case TARGET_ARROW_NONE:
    case 5:
    default:
        targetPos = NULL;
        break;
    }
    if (TARGET_ARROW->targetPos != targetPos) {
        TARGET_ARROW->targetPos = targetPos;
        TARGET_ARROW->navIndex = -1;
        TARGET_ARROW->prevPos = 0;
    }
    return 1;
}

/* Returns the target arrow's nearest nav point index, recomputing it when unset or when its 300 ms refresh timer has expired. */
s32 InterfaceManager_GetTargetArrowNearestNavPoint(void) {
    TargetArrowState *arrow = (TargetArrowState *)g_TargetArrow;
    if (arrow->navIndex == -1 || arrow->navTimerMS <= 0) {
        arrow->navIndex = NavHolder_FindIndexOfNearestNavPoint(((TargetArrowState *)g_TargetArrow)->targetPos, arrow->navIndex);
        ((TargetArrowState *)g_TargetArrow)->navTimerMS = 300;
    }
    return arrow->navIndex;
}

/* Returns 0 while any child-interface object of the given interface still points at a
   visible child interface that is loading (0) or unloading-but-still-drawn (1); else 1. */
s32 DropShip_IsChildInterfaceReady(s32 interfaceId) {
    register s32 off;
    Interface *child;
    unsigned i;
    register u32 n;
    InterfaceObject *obj;
    Interface *iface;
    unsigned long state;

    iface = (Interface *)(g_interface + interfaceId * sizeof(Interface));
    off = 0;
    n = iface->numObjects;
    for (i = 0; i < n; i++) {
        obj = (InterfaceObject *)((u8 *)iface->objects + off);
        if (obj->type == INTERFACE_OBJ_TYPE_CHILD) {
            child = (Interface *)(g_interface + obj->childInterface * sizeof(Interface));
            if (child->paused == 0) {
                state = child->loadState;
                if (state == INTERFACE_LOAD_INTRO || (state == INTERFACE_LOAD_OUTRO && child->timer != 0)) {
                    return 0;
                }
            }
        }
        off += sizeof(InterfaceObject);
    }
    return 1;
}

/* Activates the child interface matching `childId` under `interfaceId` (starting its load state
 * if not already loading) and hides/deactivates all other child interfaces. */
void DropShip_StartChildInterface(s32 interfaceId, u32 childId) {
    s32 off;
    u32 i;
    Interface *iface;

    i = 0;
    iface = &((Interface *)g_interface)[interfaceId];
    off = 0;
    for (; i < iface->numObjects; i++) {
        InterfaceObject *obj = (InterfaceObject *)((u8 *)iface->objects + off);
        if (obj->type == INTERFACE_OBJ_TYPE_CHILD) {
            Interface *child;
            if (obj->desc->id == childId && (child = &((Interface *)g_interface)[obj->childInterface])->loadState != 0) {
                child->paused = 0;
                InterfaceManager_SetLoadState(&((Interface *)g_interface)[((InterfaceObject *)((u8 *)iface->objects + off))->childInterface], 0);
            } else {
                ((Interface *)g_interface)[obj->childInterface].paused = 1;
                ((Interface *)g_interface)[((InterfaceObject *)((u8 *)iface->objects + off))->childInterface].loadState = 2;
            }
        }
        off += sizeof(InterfaceObject);
    }
}

/* Sets every child interface under `interfaceId` whose config id equals `childId` to load state 1,
 * unless it is already in that state. */
void DropShip_EndChildInterface(s32 interfaceId, u32 childId) {
    s32 off;
    u32 i;
    Interface *iface;

    i = 0;
    iface = &((Interface *)g_interface)[interfaceId];
    off = 0;
    for (; i < iface->numObjects; i++) {
        InterfaceObject *obj = (InterfaceObject *)((u8 *)iface->objects + off);
        if (obj->type == INTERFACE_OBJ_TYPE_CHILD && obj->desc->id == childId) {
            Interface *child = &((Interface *)g_interface)[obj->childInterface];
            if (child->loadState != 1) {
                InterfaceManager_SetLoadState(child, 1);
            }
        }
        off += sizeof(InterfaceObject);
    }
}
/* Marks the dropship interface as ended and starts unloading it. */
void DropShip_EndInterface(s32 interfaceIndex) {
    Interface *iface = &((Interface *)g_interface)[interfaceIndex];
    iface->idleEvent->action->param = 8;
    if (iface->loadState != 1) {
        InterfaceManager_SetLoadState(iface, 1);
        InterfaceManager_MoveInterface(iface, 0.0f);
    }
}

/* Switches the dropship interface camera element to its pull-back state and updates the camera timer and mode. */
void DropShip_PullCameraBack(s32 player) {
    u32 i;
    DropShipInterface *iface = (DropShipInterface *)((u8 *)&g_interface + player * sizeof(DropShipInterface));

    for (i = 0; i < iface->numElements; i++) {
        DropShipElement *elem = &iface->elements[i];
        if (elem->type == 4) {
            DropShipObjData *objData;
            u32 j;
            InterfaceManager_SetObjectState(iface, elem, 2, 0);
            objData = iface->elements[i].objData;
            for (j = 0; j < objData->numStates; j++) {
                if (iface->elements[i].objData->states[j].stateId == 2) {
                    iface->animTimer = objData->states[j].duration;
                    break;
                }
            }
            iface->camHolder->camState->mode = 9;
        }
    }
}

/* Switches the dropship interface camera element to its pull-forward state and updates the camera timer and mode. */
void DropShip_PullCameraForward(s32 player) {
    u32 i;
    DropShipInterface *iface = (DropShipInterface *)((u8 *)&g_interface + player * sizeof(DropShipInterface));

    for (i = 0; i < iface->numElements; i++) {
        DropShipElement *elem = &iface->elements[i];
        if (elem->type == 4) {
            DropShipObjData *objData;
            u32 j;
            InterfaceManager_SetObjectState(iface, elem, 3, 0);
            iface->elements[i].active = 0;
            objData = iface->elements[i].objData;
            for (j = 0; j < objData->numStates; j++) {
                if (iface->elements[i].objData->states[j].stateId == 3) {
                    iface->animTimer = objData->states[j].duration;
                    break;
                }
            }
            iface->camHolder->camState->mode = 10;
            iface->state = 2;
        }
    }
}

/* Returns the time value of the first type-5 record of the given interface slot, or 0 if none. */
f32 DropShip_GetLRTime(s32 slot) {
    InterfaceObject *objects;
    u32 count;
    s32 i;
    Interface *iface;
    iface = (Interface *)g_interface + slot;
    count = iface->numObjects;
    for (i = 0; i < count; i++) {
        objects = iface->objects;
        if (objects[i].source == ISRC_INFO_24) {
            return (f32)objects[i].desc->id; /* the object's id holds the time */
        }
    }
    return 0.0f;
}

/* Picks the mission objective's text entry, substitutes its '#' placeholders with the
   current value (number, mm:ss time or code variable) and installs it as the interface's active text. */
void InterfaceManager_SetMissionObjectiveText(u8 *self, WorldObjectiveRef *objective)
{
  InterfaceObject *obj = (InterfaceObject *) self;
  WorldObjective *goal;
  u32 *text;
  u32 *tmp;
  InterfaceTextDef *textDef;
  FontDef *font;
  char *str;
  s32 templateLen;
  s32 i;
  s32 j;
  u32 val;
  u32 secs;
  u32 mins;
  char buf[4];
  WorldCounter *done;
  WorldCodeRef *code;
  goal = objective->objective;
  done = goal->done;
  if (done == NULL)
  {
    tmp = goal->text;
    if (tmp != 0)
    {
      text = tmp;
    }
    else
    {
      text = goal->doneText;
    }
  }
  else
    if (done->value != g_floatZero_803C80C8)
  {
    text = goal->doneText;
  }
  else
  {
    text = goal->text;
  }
  if (text == NULL)
  {
    return;
  }
  if (goal->format == WORLD_OBJECTIVE_TEXT)
  {
    if (text != NULL)
    {
      textDef = (InterfaceTextDef *) obj->data;
      font = textDef->font;
      obj->textDirty = 1;
      obj->color.reset = 1;
      obj->scale.reset = 1;
      obj->position.reset = 1;
      obj->textScale.reset = 1;
      obj->textKeys2.reset = 1;
      obj->textShown = 0;
      obj->textDelay = font->charDelay;
      obj->textLen = 0;
      obj->textBuf[0] = 0;
      obj->textSource = text;
      obj->text = NULL;
      obj->paragraph = 0;
      str = (char *) (*text);
      if (str != NULL)
      {
        obj->text = str;
        obj->textLen = strlen(str);
        if (obj->textDelay == 0)
        {
          obj->textShown = obj->textLen;
        }
        textDef = (InterfaceTextDef *) obj->data;
        if (textDef->paragraph != 0)
        {
          obj->paragraph = 1;
        }
      }
    }
    return;
  }
  if (goal->format == WORLD_OBJECTIVE_COUNTER)
  {
    sprintf(buf, "%d", (u32) goal->source.counter->value);
  }
  else
    if (goal->format == WORLD_OBJECTIVE_TIMER)
  {
    val = (u32) goal->source.timer->time;
    secs = val / 1000;
    mins = secs / 60;
    sprintf(buf, "%.2d:%.2d", mins, secs - mins * 60);
  }
  else
    if (goal->format == WORLD_OBJECTIVE_CODE)
  {
    code = goal->source.code;
    if (code->variable < WORLD_CODE_PER_PLAYER)
    {
      val = (u32) GetCodeVariable((void **) code->variable, objective->player);
    }
    else
    {
      val = (u32) GetCodeVariable((void **) code->variable, code->index);
    }
    sprintf(buf, "%d", val);
  }
  /* The text itself is the template: keep a copy of it, or restore it if it was filled in before. */
  str = (char *) (*text);
  templateLen = strlen(str);
  j = strlen(buf);
  if (templateLen != strlen(obj->savedText))
  {
    strcpy(obj->savedText, str);
  }
  else
  {
    strcpy(str, obj->savedText);
  }
  i = templateLen - 1;
  j = j - 1;
  for (; i >= 0; i--)
  {
    if (str[i] == '#')
    {
      if (j >= 0)
      {
        str[i] = buf[j--];
      }
      else
      {
        str[i] = ' ';
      }
    }
  }

  if (text != NULL)
    {
      textDef = (InterfaceTextDef *) obj->data;
      font = textDef->font;
      obj->textDirty = 1;
      obj->color.reset = 1;
      obj->scale.reset = 1;
      obj->position.reset = 1;
      obj->textScale.reset = 1;
      obj->textKeys2.reset = 1;
      obj->textShown = 0;
      obj->textDelay = font->charDelay;
      obj->textLen = 0;
      obj->textBuf[0] = 0;
      obj->textSource = text;
      obj->text = NULL;
      obj->paragraph = 0;
      str = (char *) (*text);
      if (str != NULL)
      {
        obj->text = str;
        obj->textLen = strlen(str);
        if (obj->textDelay == 0)
        {
          obj->textShown = obj->textLen;
        }
        textDef = (InterfaceTextDef *) obj->data;
        if (textDef->paragraph != 0)
        {
          obj->paragraph = 1;
        }
      }
    }
}

void InterfaceManager_RestoreMissionObjString(void *interfaceObject) {
    InterfaceObject *self = interfaceObject;
    s32 entryOffset;
    u32 entryIndex;
    u32 objectiveId;
    f32 zero;
    /* Restore the saved mission objective text to its matching world entry. */
    if (self->desc != NULL) {
        objectiveId = self->desc->id;
        if (strlen(self->savedText) != 0 && *(World **)g_worldData != 0) {
            World **worldData = g_worldData;
            zero = g_floatZero_803C80C8;
            entryIndex = 0;
            entryOffset = 0;
            while (entryIndex < (*worldData)->numObjectives) {
                WorldObjective *objective = ((WorldObjectiveRef *)((u8 *)(*worldData)->objectives + entryOffset))->objective;
                if (objective->id == objectiveId) {
                    char **textSlot;
                    if (objective->done->value != zero) textSlot = (char **)objective->doneText;
                    else textSlot = (char **)objective->text;
                    strcpy(*textSlot, self->savedText);
                }
                entryOffset += 8;
                entryIndex++;
            }
        }
    }
}
/* Stores a message id for player slot 0, 1 or 2; other slots are ignored. */
void InterfaceManager_SetPlayerMessage(s32 message, u32 playerIndex) {
    if (playerIndex == 0) {
        g_playerMessage1 = message;
    } else if (playerIndex == 1) {
        g_playerMessage2 = message;
    } else if (playerIndex == 2) {
        g_playerMessage3 = message;
    }
}

s32 ActionEndInterface(u32 *args) {
    extern u8 g_interface[];
    extern s32 g_pInterfaceToEnd;
    u32 i;
    Interface *iface;
    s8 found;
    /* Ends interfaces for an action: every active interface when args[0] is -1,
       otherwise the active interface whose id is args[1]. If none matched and
       args[2] is set, args[1] is remembered in g_pInterfaceToEnd. */
    if (args[0] == 0xFFFFFFFF) {
        for (i = 0; i < INTERFACE_MAX; i++) {
            iface = (Interface *)(g_interface + i * sizeof(Interface));
            if (iface->numObjects != 0 && iface != NULL) {
                InterfaceManager_SetLoadState(iface, INTERFACE_LOAD_OUTRO);
            }
        }
    } else {
        found = 0;
        for (i = 0; i < INTERFACE_MAX; i++) {
            iface = (Interface *)(g_interface + i * sizeof(Interface));
            if (iface->numObjects != 0 && (u32)iface->desc == args[1]) {
                if (iface != NULL) {
                    InterfaceManager_SetLoadState(iface, INTERFACE_LOAD_OUTRO);
                }
                found = 1;
            }
        }
        if (!found && args[2] != 0) {
            g_pInterfaceToEnd = args[1];
        }
    }
    return 1;
}

/* Registers a font from a font definition block, then applies its per-character spacing. Returns the font index. */
s32 InterfaceManager_AddFont(FontDef *fontDef) {
    u32 i;
    s32 fontIdx;
    fontIdx = Gfx_FontManager_AddFont((u16)fontDef->texture, fontDef->type, (f32)fontDef->height, (f32)fontDef->width, fontDef->spaceWidth);
    for (i = 0; i < fontDef->numChars; i++) {
        FontCharSpacing *charDef = fontDef->chars + i;
        Gfx_FontManager_SetCharacterSpacing(fontIdx, charDef->ch, charDef->spacingWidth, charDef->spacingAdvance);
    }
    return fontIdx;
}

/* Inserts interface `id` into the render order list, keeping it sorted so that interfaces with higher priority than the ones already queued come first. */
void InterfaceManager_AddInterfaceToRender(s32 id, u32 priority) {
    u32 i;
    u32 insertPos;

    if ((u32)g_numInterfacesToRender == 0) {
        g_interfaceRenderOrder[g_numInterfacesToRender++] = id;
        return;
    }
    insertPos = -1;
    for (i = 0; i < (u32)g_numInterfacesToRender; i++) {
        if (priority > ((Interface *)g_interface)[g_interfaceRenderOrder[i]].desc->renderPriority) {
            insertPos = i;
            break;
        }
    }
    if (insertPos != -1) {
        for (i = g_numInterfacesToRender; i > insertPos; i--) {
            g_interfaceRenderOrder[i] = g_interfaceRenderOrder[i - 1];
        }
        g_interfaceRenderOrder[insertPos] = id;
        g_numInterfacesToRender++;
        return;
    }
    g_interfaceRenderOrder[g_numInterfacesToRender++] = id;
}

// Removes the interface with the given id from the render order list, shifting the later entries down.
void InterfaceManager_RemoveInterfaceFromRender(u32 id) {
    u32 i;
    u32 n;
    for (i = 0; i < (u32)g_numInterfacesToRender; i++) {
        if (id == (u32)g_interfaceRenderOrder[i]) {
            n = --g_numInterfacesToRender;
            while (i < n) {
                g_interfaceRenderOrder[i] = g_interfaceRenderOrder[i + 1];
                i++;
            }
            break;
        }
    }
}
