/* Functions from 0x800057E0 to 0x80095C8C, found by decomp-toolkit. */
#include "common.h"
#include "physical_object.h"
#include "item.h"
#include "world.h"
#include "datapack.h"
#include "creature.h"
#include "GameSettings.h"
#include "trigger.h"
#include "StateManager.h"
/* This unit declares InterfaceManager_PauseAllInterface with an s8 argument (the caller passes the
   sign-extended byte); keep interface.h's u8 prototype out of the way. */
#define InterfaceManager_PauseAllInterface InterfaceManager_PauseAllInterface_u8
#include "interface.h"
#undef InterfaceManager_PauseAllInterface
void InterfaceManager_PauseAllInterface(s8 pause);
static inline void ProgressionEnd_Init(u32 *p, u32 state, u32 index)
{
    p[0] = state;
    p[1] = index;
}
extern u8 g_creatureVTable[];
f64 atan2(f64, f64);
extern u8 g_thingManager[];
s32 StateManager_GotoState();
void ParticleManager_Init(void);
void Input_Init(void);
void PlayerManager_Release(void);
s32 Thing_Init();

extern s32 g_loadState;
extern s32 g_prevLoadState;
extern s32 g_dataPackHandle;
extern s32 g_quadPackLoadIndex;
extern s32 g_quadPackCount;
extern s32 g_loadPoint; /* the placement the first quadrants are loaded around */
extern s32 g_quadLoopIndex;
extern s8 g_quadLoopFirstPass;
extern void *g_quadPackList[50];
s8 GameSettings_IsCheatEnabled(s32);
void SoundManager_Pause(s8);
void Input_ForceFeedbackPause(s8);
void InterfaceManager_SetObjectState();
void InterfaceManager_CheckConditions();
void InterfaceManager_ExecuteActions();
void InterfaceManager_MoveObject();
extern f32 g_floatZero_803C80C8;
u32 GameSettings_GetCodeVariable();
typedef struct ProgStep {
    u8 type;
    u8 pad_01[3];
    void *data;
} ProgStep;
typedef struct ProgRecord {
    u32 time;
    ProgStep *steps;
    u16 unk8;
    u16 pad_a;
} ProgRecord;
typedef struct ProgList {
    s32 count;
    ProgRecord *list;
} ProgList;
typedef struct ProgData {
    void *name;
    s32 key;
} ProgData;
typedef struct ProgEntry {
    u32 time;
    ProgStep *steps;
    ProgData *data;
    void *world;
    s32 count1;
    ProgRecord *list1;
    s32 count2;
    ProgRecord *list2;
} ProgEntry;
typedef struct ProgScript {
    s32 count;
    ProgEntry *entries;
} ProgScript;
typedef struct GameProgressionState {
    ProgScript *script;
    s32 phase;
    s32 index;
    u32 record;
    s8 loading;
    u8 pad_11[3];
    s32 worldResult;
    u32 pad_18;
    void *packName;
} GameProgressionState;
extern u32 g_GameProgressionState[8];
extern u8 g_bLoadingDemoLand;
extern s32 g_ProgressionLoadingInterface;
extern u8 g_zeroVector[];
int sprintf(void *, void *, ...);
void SinCosRad(f32 *, f32 *, f32);
extern u8 g_playerManager[8416];
/* Sets up a player slot's callbacks and pushes it on the player manager's free list. */
static void PlayerManager_Link(Player *node, void *controlReader, void *init, void *update) {
    Player *head;
    node->controlReader = controlReader;
    node->init = (void (*)(Player *, s32))init;
    node->update = (void (*)(Player *))update;
    head = ((PlayerManager *)g_playerManager)->freeList;
    node->next = head;
    node->prev = NULL;
    if (head != NULL) {
        head->prev = node;
    }
    ((PlayerManager *)g_playerManager)->freeList = node;
}
void PSVECNormalize(f32 *, f32 *);
void PSVECSubtract(s32, s32, void *);
extern u32 g_iDeltaTimeMS;
void Thing_Release();
void XformVec(void *, void *, void *);
void ThingManagerList_Remove(void *, void *);
extern u8 g_zeroVector[32];
void PlayerManager_Init(void);

s32 StateManager_QueueChange(s32);

typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;

void MotionState_Draw(void *);
void Gfx_DrawGeometry();
f32 PSVECSquareMag(f32 *a);
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
extern u8 g_bFreezeWorld;

void ShaderHolder_Init(void);


void MotionState_Release(void *);
void ExitStateGamePlay();
void ProcessManager_Release(void *);
void ProcessManager_Add(void *, s32, void *, s32, s32);
u32 g_GameProgressionEndState[2] = {4, 0};
s32 LoadWorldProcess(void *, s32);
extern s8 g_bRestartCurrentLevel;

s32 FileStreaming_ReleaseAllDataPacks(s32, s8);
void ShowStats_StartFrame();
void ViewManager_PrepForRender();
void ProcessManager_Heartbeat();
void ShowStats_BeginScene();
void ProcessManager_Render();
void ShowStats_EndScene();

#pragma use_lmw_stmw on

void MotionState_Init();

void ThingManagerList_Append(void **, void *);

extern void ThingManagerList_RemoveReleasedThings();
void ThingManagerList_EmancipateSlaves();
void ThingManagerList_ReleaseAll();



void MotionState_Draw2(void *state, void *worldMtx, void *matrices);

/* Attaches the slaves of `list` whose trigger time falls in this frame, [time, time + frame). */
void MotionState_InitSlavesTimed(state, list, group, time)
    CreatureMotion *state;
    MotionSlaveList *list;
    s32 group;
    u32 time;
{
    struct SlaveParam { s32 v[4]; };
    extern const struct SlaveParam lbl_800CC418; /* identity quaternion */
    u32 i;
    for (i = 0; i < list->count; i++) {
        struct SlaveParam p = lbl_800CC418;
        MotionSlaveDesc *item = &list->items[i];
        if (item->triggerTime >= (f32)time && item->triggerTime < (f32)(time + g_iDeltaTimeMS)) {
            ThingManagerList_TriggerSlaves(&state->slaves, item, &p, &g_zeroVector, group);
        }
    }
}

void MotionState_BuildMatricesWorld(void *outMatrices, void *parentMatrix, void *motionState, f32 blend);

void SoundManager_Init(void);

void SoundManager_Heartbeat(void);

void *GetCameraManager(void);

void CameraManager_Init(void);

void *CameraManager_GetNewCamera(void);

void CameraManager_Pause(u8 paused);


void Grid_FreeObject(void *);

s32 Thing_AddToGrid(void *, void *);


extern void Creature_MotionStateInit(void *, s32, s32, s32);


void DataPack_EnableLoadingSounds(s8 enabled);

void DataPack_CloseFiles(void);

void FileStreaming_HeartBeat(void);

s8 IsLoadingThreadRunning(void);

s32 FileStreaming_GetNumAvailableQuadPacks(void);


void DataPack_RefreshPtrs(void *);

  

void GameSettings_SetCodeVariable();
s32 GameSettings_GetGameType(void);



void Grid_Init(f32 *boundsMin, f32 *boundsMax, s32 width, s32 height, f32 unused);


void InterfaceManager_Init(void);

void SoundSequence_Stop(void *);

#pragma dont_inline on

s32 InterfaceManager_GetTotalActiveInterfaces(void);

void InterfaceManager_EndInterface(s32 index);

#pragma optimization_level 3
/* Puts an interface object into a state: finds the first script entry of each state, stops the old
   state's sound and thing, then starts the new state's animation, sound and actions. Without an entry,
   default/enter/exit hide the object and the others fall back (normal -> default, selected -> normal,
   pressed -> selected). */
void InterfaceManager_SetObjectState(self, obj, state, unused)
Interface *self;
InterfaceObject *obj;
s32 state;
s32 unused;
{
s32 off; InterfaceObjectDesc *d; u32 i; u8 *seq; InterfaceSelectInfo *list; InterfaceStateEntry *entry; s32 index;
u32 n0,n1,n2,n3,n5;
n0=0;n1=0;n2=0;n3=0;n5=0;
if(obj) {
off=0; obj->hidden=off; i=0; obj->state=state;
obj->desc->firstState[INTERFACE_STATE_DEFAULT]=-1;
obj->desc->firstState[INTERFACE_STATE_NORMAL]=-1;
obj->desc->firstState[INTERFACE_STATE_SELECTED]=-1;
obj->desc->firstState[INTERFACE_STATE_PRESSED]=-1;
obj->desc->firstState[INTERFACE_STATE_ENTER]=-1;
obj->desc->firstState[INTERFACE_STATE_EXIT]=-1;
for(off=0;i<(d=obj->desc)->numStates;off+=12,i++) {
switch(((InterfaceStateEntry *)((u8 *)d->states+off))->state) {case 0: if(n0<=0U) d->firstState[0]=i; n0++; break;case 1: if(n1<=0U) d->firstState[1]=i; n1++; break;case 2: if(n2<=0U) d->firstState[2]=i; n2++; break;case 3: if(n3<=0U) d->firstState[3]=i; n3++; break;case 4: if(n1<=0U) d->firstState[4]=i;  break;case 5: if(n5<=0U) d->firstState[5]=i; n5++; break;}}
if(obj->sound!=0xffffffff) { SoundSequence_Stop((void *)obj->sound); obj->sound=-1; }
if(obj->thing) { Thing_Release(obj->thing); obj->thing=0; obj->thingCreated=0; }
switch(state) {
case INTERFACE_STATE_HIDDEN: obj->hidden=1; obj->textDirty=0; obj->selectTimer=0; obj->selectTimerDone=1; obj->anim=0; return;
case INTERFACE_STATE_ENTER:
d=obj->desc; i=d->firstState[INTERFACE_STATE_ENTER];
if(i==0xffffffff) {obj->hidden=1;obj->textDirty=0;obj->anim=0;return; }
entry=d->states+(s32)i; obj->anim=entry->anim;obj->selectTimer=0;obj->selectTimerDone=1;d=obj->desc; index=d->firstState[INTERFACE_STATE_ENTER]; entry=d->states+index; if(entry->anim->sound) obj->sound=SoundSequence_Play(entry->anim->sound,0);
InterfaceManager_ExecuteActions(self,&obj->anim->actions);break;case INTERFACE_STATE_EXIT:
d=obj->desc; i=d->firstState[INTERFACE_STATE_EXIT];
if(i==0xffffffff) {obj->hidden=1;obj->textDirty=0;obj->anim=0;return; }
entry=d->states+(s32)i; obj->anim=entry->anim;obj->selectTimer=0;obj->selectTimerDone=1;d=obj->desc; index=d->firstState[INTERFACE_STATE_EXIT]; entry=d->states+index; if(entry->anim->sound) obj->sound=SoundSequence_Play(entry->anim->sound,0);
InterfaceManager_ExecuteActions(self,&obj->anim->actions);break;case INTERFACE_STATE_DEFAULT:
d=obj->desc; i=d->firstState[INTERFACE_STATE_DEFAULT];
if(i==0xffffffff) {obj->hidden=1;obj->textDirty=0;obj->anim=0;return; }
entry=d->states+(s32)i; obj->anim=entry->anim;obj->selectTimer=0;obj->selectTimerDone=1;d=obj->desc; index=d->firstState[INTERFACE_STATE_DEFAULT]; entry=d->states+index; if(entry->anim->sound) obj->sound=SoundSequence_Play(entry->anim->sound,0);
InterfaceManager_ExecuteActions(self,&obj->anim->actions);break;case INTERFACE_STATE_NORMAL:
d=obj->desc; i=d->firstState[INTERFACE_STATE_NORMAL];
if(i==0xffffffff) {InterfaceManager_SetObjectState(self,obj,INTERFACE_STATE_DEFAULT,0);obj->state=INTERFACE_STATE_NORMAL;return; }
entry=d->states+(s32)i; obj->anim=entry->anim;obj->selectTimer=0;obj->selectTimerDone=1;d=obj->desc; index=d->firstState[INTERFACE_STATE_NORMAL]; entry=d->states+index; if(entry->anim->sound) obj->sound=SoundSequence_Play(entry->anim->sound,0);
InterfaceManager_ExecuteActions(self,&obj->anim->actions);break;case INTERFACE_STATE_SELECTED:
d=obj->desc; i=d->firstState[INTERFACE_STATE_SELECTED];
if(i==0xffffffff) {InterfaceManager_SetObjectState(self,obj,INTERFACE_STATE_NORMAL,0);if(obj->desc->select) {
obj->selectTimerDone=0;
for(i=0,off=0;i<(list=obj->desc->select)->events.count;off+=12,i++) {
obj->selectTimer=((InterfaceEvent *)((u8 *)list->events.events+off))->value;
if(obj->selectTimer) break;
}} else { obj->selectTimer=0; obj->selectTimerDone=1; }obj->textDirty=0;return; }
entry=d->states+(s32)i; obj->anim=entry->anim;if(obj->desc->select) {
obj->selectTimerDone=0;
for(i=0,off=0;i<(list=obj->desc->select)->events.count;off+=12,i++) {
obj->selectTimer=((InterfaceEvent *)((u8 *)list->events.events+off))->value;
if(obj->selectTimer) break;
}} else { obj->selectTimer=0; obj->selectTimerDone=1; }d=obj->desc; index=d->firstState[INTERFACE_STATE_SELECTED]; entry=d->states+index; if(entry->anim->sound) obj->sound=SoundSequence_Play(entry->anim->sound,0);
InterfaceManager_ExecuteActions(self,&obj->anim->actions);break;case INTERFACE_STATE_PRESSED:
d=obj->desc; i=d->firstState[INTERFACE_STATE_PRESSED];
if(i==0xffffffff) {InterfaceManager_SetObjectState(self,obj,INTERFACE_STATE_SELECTED,0);obj->textDirty=0;return; }
entry=d->states+(s32)i; obj->anim=entry->anim;self->loadState=3;
d=obj->desc; index=d->firstState[INTERFACE_STATE_PRESSED]; entry=d->states+index; self->timer=entry->value;
if(obj->desc->select) { obj->selectTimerDone=0; obj->selectTimer=obj->desc->select->events.events[0].value; }
else {obj->selectTimer=0;obj->selectTimerDone=1;}
if(!self->timer)obj->hidden=1;d=obj->desc; index=d->firstState[INTERFACE_STATE_PRESSED]; entry=d->states+index; if(entry->anim->sound) obj->sound=SoundSequence_Play(entry->anim->sound,0);
InterfaceManager_ExecuteActions(self,&obj->anim->actions);break;}
/* restart every animation track */
obj->color.reset=1;obj->scale.reset=1;obj->uv.reset=1;obj->position.reset=1;obj->rotation.reset=1;obj->active.reset=1;obj->textScale.reset=1;obj->textKeys2.reset=1;obj->textDirty=1;InterfaceManager_CheckConditions(self,obj); InterfaceManager_MoveObject(self,obj,0,g_floatZero_803C80C8); }}



void InterfaceManager_Render(void);



void ParticleManager_Render(void);

#pragma optimization_level 4

void Player_DetachThingDeath(void *playerArg);

void ProcessManager_Init(void);





void ShowStats_Init(void);





extern s32 g_targetGameState;
extern u8 g_bExitStateGamePlay;
void ExitStateGamePlay(state)
s32 state;
{
    g_targetGameState = state;
    g_bExitStateGamePlay = 1;
}

int StateGamePlay_Pause(pause) u8 pause; {
    CameraManager_Pause((s8) pause);
    SoundManager_Pause(pause);
    Input_ForceFeedbackPause(pause);
    InterfaceManager_PauseAllInterface(pause);
    g_bFreezeWorld = 1;
}

s32 ActionEndLevel(u32 *endState);

void StateMovie_SetMovieToPlay(s32 movies);

void TimeHandler_Heartbeat(void);
void Input_Heartbeat(void);

void StateGameManager_RefreshMCPTextures(void);

typedef struct StateRenderTestData {
    f32 carPos[80][4];
    f32 angles[80];
    f32 look[4];
    f32 orbit[4];
} StateRenderTestData;
static inline f32 *StateRenderTest_GetOrbit(StateRenderTestData *data) {
    return data->orbit;
}
static inline f32 *StateRenderTest_GetCar(StateRenderTestData *data) {
    return data->carPos[0];
}

s32 StateProgressionManager_Heartbeat(void);
s32 StateProgressionManager_Init(s32);
s32 StateProgressionManager_Shutdown(void);


void Thing_Release(thing)
    PhysicalObject *thing;
{
    Player *p;
    thing->flags |= THING_FLAG_RELEASED;
    thing->flags |= THING_FLAG_NO_COLLIDE;
    thing->flags |= THING_FLAG_DISABLED;
    if ((void *)thing->gridObject != NULL) {
        Grid_FreeObject((void *)thing->gridObject);
    }
    thing->gridObject = 0;
    ThingManagerList_EmancipateSlaves(thing->orientation, &thing->slaves);
    ThingManagerList_ReleaseAll(&thing->slaves);
    ThingManagerList_RemoveReleasedThings(&thing->slaves);
    p = thing->player;
    if (p != NULL && (void *)p->car == thing) {
        Player_DetachThingDeath(p);
    }
}







void ThingManager_DARYL_Init(void);


void ThingManager_DARYL_Heartbeat(void);

void ThingManager_DARYL_Render(void);


void Trigger_CreatureDroppedOff(u32 targetId, u32 creature);

s8 BSPN0_CollideWithVector(s32, void *);

void World_Init(void);

void World_Refresh(void);

extern u8 g_playerManager[];

void *PlayerManager_NewHumanPlayer(void);

void ViewManager_Init(void);

void ViewManager_SetCamera(void *camera, u32 viewIndex);


void InterfaceManager_Heartbeat(void);
void LidHandler_Init(void);
void LidHandler_Heartbeat(void);

s32 StateGameManager_GetProgScript(u32 index);

extern u32 g_GameProgressionID;

void StateProgressionManager_SetProgressionID(s32 id, s32 state) {
    g_GameProgressionID = id;
    g_GameProgressionState[2] = state;
}

void StateProgressionManager_GetProgressionID(u32 *id, u32 *state) {
    *id = g_GameProgressionID;
    *state = g_GameProgressionState[2];
}

void StateProgressionManager_RestartCurrentLevel(void) {
    g_bRestartCurrentLevel = 1;
    ExitStateGamePlay(STATE_PROGRESSION);
}

#pragma readonly_strings on

#pragma push
#pragma dont_inline off
/* Initialises the gameplay state: starts the engine's process managers, sets up the
   camera/view/player and grid, then advances the game-progression state machine
   according to `state`. Returns 1 on success, 0 if there is no progression script. */
#define CAMERA_MANAGER_NUM_CAMERAS 0x640 /* byte: cameras in use (CameraManager.c) */
s32 StateProgressionManager_Init(s32 state) {
    extern void ParticleManager_Heartbeat(void), ParticleManager_Render(void), ShaderHolder_Heartbeat(void), ThingManager_DARYL_Init(void), ThingManager_DARYL_Heartbeat(void), ThingManager_DARYL_Render(void), LidHandler_Init(void), LidHandler_Heartbeat(void);
    extern void ShowStats_Init(void), Gfx_TextureManager_Init(void), StateGameManager_RefreshMCPTextures(void), ProcessManager_Init(void), Gfx_FontManager_Init(void), Gfx_SetEnviroMapMode(s32), CameraManager_Init(void), ViewManager_Init(void), PlayerManager_Init(void), PlayerManager_NewHumanPlayer(void);
    extern void GameSettings_SetCodeVariable(s32, s32, s32), StateManager_QueueChange(s32), GameSettings_GetMCP(void);
    extern u32 g_GameProgressionID, g_GameProgressionState[8];
    extern s32 StateGameManager_GetProgScript(u32);
    extern void *GetCameraManager(void), *CameraManager_GetNewCamera(void);
    extern void ViewManager_SetCamera(void *, s32);
    f32 gridMin[4] __attribute__((aligned(16))), gridMax[4] __attribute__((aligned(16)));
    void *cam;

    ShowStats_Init();
    Gfx_TextureManager_Init();
    StateGameManager_RefreshMCPTextures();
    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", 0, (void *)TimeHandler_Heartbeat, 0, 0);
    ProcessManager_Add("Input", (s32)Input_Init, (void *)Input_Heartbeat, 0, 1);
    ProcessManager_Add("SoundManager", (s32)SoundManager_Init, (void *)SoundManager_Heartbeat, 0, 1);
    ProcessManager_Add("Interface", (s32)InterfaceManager_Init, (void *)InterfaceManager_Heartbeat, (s32)InterfaceManager_Render, 1);
    ProcessManager_Add("Particle", (s32)ParticleManager_Init, (void *)ParticleManager_Heartbeat, (s32)ParticleManager_Render, 0);
    ProcessManager_Add("Shader", 0, (void *)ShaderHolder_Heartbeat, 0, 0);
    ProcessManager_Add("ThingManager", (s32)ThingManager_DARYL_Init, (void *)ThingManager_DARYL_Heartbeat, (s32)ThingManager_DARYL_Render, 0);
    ProcessManager_Add("Lid Handler", (s32)LidHandler_Init, (void *)LidHandler_Heartbeat, 0, 1);
    Gfx_FontManager_Init();
    Gfx_SetEnviroMapMode(1);
    CameraManager_Init();
    ViewManager_Init();
    PlayerManager_Init();
    PlayerManager_NewHumanPlayer();

    gridMin[2] = -5.0e2f;
    gridMin[1] = -5.0e2f;
    gridMin[0] = -5.0e2f;
    gridMax[2] = 5.0e2f;
    gridMax[1] = 5.0e2f;
    gridMax[0] = 5.0e2f;
    Grid_Init(gridMin, gridMax, 16, 16, -5.0e2f);

    if (((u8 *)GetCameraManager())[CAMERA_MANAGER_NUM_CAMERAS] == 0) cam = CameraManager_GetNewCamera();
    ViewManager_SetCamera(cam, 0);
    GameSettings_GetMCP();
    if (GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0) == 4) GameSettings_SetCodeVariable(CODEVAR_RULES_MODE, 0, 0);
    if (state == 12 && GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) state = 2;

    switch (state) {
    case 2:
    case 11:
        g_GameProgressionState[0] = StateGameManager_GetProgScript(g_GameProgressionID);
        g_GameProgressionState[1] = 0;
        g_GameProgressionState[3] = 0;
        ((u8 *)g_GameProgressionState)[16] = 0;
        g_GameProgressionState[5] = 0;
        if ((s32)g_GameProgressionState[2] >= *(s32 *)g_GameProgressionState[0]) {
            g_GameProgressionState[2] = 0;
        }
        {
            enum { END_STATE_INITIAL = 4 };
            ProgressionEnd_Init(g_GameProgressionEndState, END_STATE_INITIAL, 0);
        }
        break;
    case 5:
        g_GameProgressionState[5] = 0;
        if (!g_GameProgressionState[0]) return 1;
        if (g_bRestartCurrentLevel) {
            g_GameProgressionState[1] = 0;
            g_GameProgressionState[3] = 0;
        } else {
            g_GameProgressionState[3] = 0;
            g_GameProgressionState[1] = 2;
        }
        break;
    case 3:
        if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0)) {
            StateManager_QueueChange(2);
            return 1;
        }
        if (!g_GameProgressionState[0]) return 0;
        switch ((s32)g_GameProgressionState[1]) {
        case 0:
        case 2:
            g_GameProgressionState[3]++;
            break;
        }
        break;
    case 12:
        g_GameProgressionState[1] = 1;
        g_GameProgressionState[5] = 0;
        break;
    case 0: case 1: case 4: case 6: case 7: case 8: case 9: case 10:
    default:
        return 0;
    }
    return 1;
}
#pragma pop
/* Per-frame driver of the game progression script: plays movies and interface
 * packs (phases 0/2), then loads the world and runs it (phase 1). */
s32 StateProgressionManager_Heartbeat(void) {
#define GPS ((GameProgressionState *)g_GameProgressionState)
    ProgEntry *entry = NULL;
    ProgRecord *rec;
    ProgScript *script;
    void *world;
    DataPack *pack;
    s32 phase;
    s32 idx;
    ProgData *pd;
    char buf[0x200];

    script = GPS->script;
    if (script != NULL) {
        idx = GPS->index;
        entry = &script->entries[idx];
        if (idx >= script->count || idx < 0) {
            if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
                StateManager_GotoState(0xC);
            } else {
                StateManager_GotoState(2);
            }
            return 1;
        }
        world = entry->world;
    } else {
        world = "Demoland";
        g_bLoadingDemoLand = 1;
    }
    phase = GPS->phase;
    switch (phase) {
    case 0:
    case 2:
        if (phase == 0) {
            rec = (ProgRecord *)entry;
        } else if (g_GameProgressionEndState[0] == 4) {
            if (g_GameProgressionEndState[1] > (u32)entry->count1) {
                StateManager_GotoState(2);
                return 1;
            }
            rec = &entry->list1[g_GameProgressionEndState[1]];
        } else {
            if (g_GameProgressionEndState[1] > (u32)entry->count2) {
                StateManager_GotoState(2);
                return 1;
            }
            rec = &entry->list2[g_GameProgressionEndState[1]];
        }
        if (GPS->record >= rec->time) {
            if (phase == 0) {
                GPS->phase = 1;
            } else {
                ProgList *sub;
                u32 index = GPS->index;
                if (g_GameProgressionEndState[0] == 4) {
                    sub = (ProgList *)&entry->count1;
                } else {
                    sub = (ProgList *)&entry->count2;
                }
                GPS->index = index + sub->list[g_GameProgressionEndState[1]].unk8;
                GPS->phase = 0;
                GPS->worldResult = 0;
                GPS->record = 0;
            }
        } else {
            ProgStep *steps = rec->steps;
            u32 rcd = GPS->record;
            switch (steps[rcd].type) {
            case 0:
                StateMovie_SetMovieToPlay((s32)steps[rcd].data);
                StateManager_QueueChange(3);
                break;
            case 1:
                if (GPS->loading == 0) {
                    s32 id;
                    pd = (ProgData *)steps[rcd].data;
                    entry = (ProgEntry *)pd;
                    GameSettings_GetMCP();
                    id = FileStreaming_LoadDataPack(pd->name, 1, pd->key, 0);
                    pack = FileStreaming_InitializeDataPack(id, 1, 1);
                    if (pack == 0) {
                        sprintf(buf, "Could not loading the interface data pack: %s (%d)", pd->name, pd->key);
                    }
                    InterfaceManager_Create(DataPack_GetScript(pack, pd->key), 0, 0);
                    GPS->loading = 1;
                } else if ((u32)InterfaceManager_GetTotalActiveInterfaces() == 0) {
                    ProgData *d2 = (ProgData *)rec->steps[GPS->record].data;
                    GPS->loading = 0;
                    GPS->record = GPS->record + 1;
                    FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(d2->name, 1, d2->key), 1);
                    FileStreaming_HeartBeat();
                    SoundManager_Init();
                } else {
                    ShowStats_StartFrame();
                    ViewManager_PrepForRender();
                    ProcessManager_Heartbeat(0);
                    ShowStats_BeginScene();
                    ProcessManager_Render(1);
                    ShowStats_EndScene();
                }
                break;
            }
        }
        break;
    case 1:
        if (script != NULL && GPS->loading == 0 && entry->data->name != 0) {
            s32 id2;
            ProcessManager_Release("SoundSeq");
            DataPack_EnableLoadingSounds(0);
            id2 = FileStreaming_LoadDataPack(entry->data->name, 1, entry->data->key, 0);
            DataPack_EnableLoadingSounds(1);
            rec = (ProgRecord *)id2;
            pack = FileStreaming_InitializeDataPack((u32)rec, DATAPACK_INTERFACE, 1);
            g_ProgressionLoadingInterface = InterfaceManager_Create(DataPack_GetScript(pack, entry->data->key), 0, 0);
            GPS->loading = 1;
        }
        ShowStats_StartFrame();
        ProcessManager_Heartbeat(0);
        ShowStats_BeginScene();
        ProcessManager_Render(1);
        ShowStats_EndScene();
        if (GPS->worldResult != 7) {
            GPS->worldResult = LoadWorldProcess(world, (u8)GPS->loading);
            switch (GPS->worldResult) {
            case 8:
                GPS->worldResult = 7;
                break;
            case 7:
                if (GPS->loading != 0) {
                    InterfaceManager_EndInterface(g_ProgressionLoadingInterface);
                }
                break;
            }
        } else if (GPS->worldResult == 7 && (u32)InterfaceManager_GetTotalActiveInterfaces() == 0) {
            if (GPS->loading != 0) {
                ProgData *d3 = entry->data;
                FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(d3->name, 1, d3->key), 1);
                GPS->loading = 0;
            }
            DataPack_CloseFiles();
            StateManager_QueueChange(5);
        }
        break;
    default:
        break;
    }
    return 1;
}

/* Shuts down the progression: releases PlayerManager, the pack loaded for the
 * current progression entry, and the level's data packs. */
s32 StateProgressionManager_Shutdown(void) {
    GameProgressionState *gps;
    u32 i;

    PlayerManager_Release();
    gps = (GameProgressionState *)g_GameProgressionState;
    if (gps->loading != 0) {
        FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(gps->packName, 1, gps->loading), 1);
        gps->loading = 0;
    }
    FileStreaming_ReleaseAllDataPacks(1, 1);
    if ((s32)g_GameProgressionState[5] != 7) {
        for (i = 0; i < 11; i++) {
            if (i != 3) {
                FileStreaming_ReleaseAllDataPacks(1, 1);
            }
        }
    }
    return 1;
}
/* Script action: ends the level. If the code variable 0x198 is set, exits gameplay with state 0xC; otherwise stores the action's end-state pair and exits with state 0xB. */
s32 ActionEndLevel(u32 *endState)
{
  if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0)
  {
    ExitStateGamePlay(0xC);
  }
  else
  {
    g_bRestartCurrentLevel = 0;
    g_GameProgressionEndState[0] = endState[0];
    g_GameProgressionEndState[1] = endState[1];
    ExitStateGamePlay(0xB);
  }
  return 1;
}

extern s32 g_aiCarsRemaining; /* AI cars still allowed to spawn this level */
extern u32 g_aiCarVehicleOffset; /* random offset for the vehicles of AI cars */
u32 RandomNumberGenerator_GetRandomInteger(u32, u32);
void FileStreaming_InitializeAllQuads(void);
void FileStreaming_LoadQuadPacks(void *, s32, s32);

/* LoadWorldProcess states (g_loadState); it returns the state it is in. */
enum WorldLoadState {
    WORLD_LOAD_WORLD = 0,       /* the World pack */
    WORLD_LOAD_SHARED = 1,      /* World.sharedPackName */
    WORLD_LOAD_BASE = 2,        /* World.basePackName */
    WORLD_LOAD_QUADRANTS = 3,   /* quadrant packs around player 1 (not entered by the loader) */
    WORLD_LOAD_GARAGE = 4,      /* the garage's table of contents */
    WORLD_LOAD_WILDCARDS = 5,   /* wild card pickups and the wild cards of the cars */
    WORLD_LOAD_VEHICLES = 6,    /* the cars of the vehicle placements */
    WORLD_LOAD_DONE = 7,
    WORLD_LOAD_FAILED = 8
};

/* The base pack's data starts with a header whose format must match the code. */
typedef struct WorldBaseHeader {
    u8 pad00[0x24];
    u32 format;                 /* 0x24 */
} WorldBaseHeader;
#define WORLD_BASE_FORMAT 0xD

#define MAX_HUMAN_SLOT      4       /* VehiclePlacement.slot above this: an AI car */
#define AI_SLOT_DISABLED    6       /* slot given to the extra human placements of a progression */
#define NO_PLACEMENT_KEY    0xFF    /* VehiclePlacement.dropItemKey / wildCardKey */
#define CODEVAR_OPPONENTS   0x133   /* AI cars to race against */
#define CODEVAR_PICKUPS     0x134   /* wild card pickups: PICKUPS_* */
#define PICKUPS_NONE        0
#define PICKUPS_PLACED      1       /* as placed, random where the level leaves it open */
#define PICKUPS_RANDOM      2
#define CHEAT_WILDCARD      8       /* standard game: wild card 3 becomes WILDCARD_CHEATED */
#define WILDCARD_CHEATED    0x4D
#define AI_CARS_UNLIMITED   100000

/* Loads the world `worldName` a step per call (the loading thread does the file reads):
   the world and its packs, the garage, wild cards and the cars of its vehicle placements.
   Returns the state reached, WORLD_LOAD_DONE when finished, WORLD_LOAD_FAILED on error. */
s32 LoadWorldProcess(void *worldName, s32 async)
{
    u32 i;
    DataPack *r;
    switch ((u32)g_loadState) {
    case WORLD_LOAD_WORLD:
        if (g_loadState != g_prevLoadState) {
            ShaderHolder_Init();
            LOADED_WORLD->loading = 1;
            g_dataPackHandle = FileStreaming_LoadDataPack(worldName, DATAPACK_WORLD, 0, async);
            g_prevLoadState = g_loadState;
        }
        if (IsLoadingThreadRunning() == 0) {
            r = FileStreaming_InitializeDataPack(g_dataPackHandle, DATAPACK_WORLD, 0);
            LOADED_WORLD->pack = r;
            if (r == 0) {
                return WORLD_LOAD_FAILED;
            }
            if ((LOADED_WORLD->world = (World *)r->data) == 0) {
                return WORLD_LOAD_FAILED;
            }
            g_loadState = WORLD_LOAD_SHARED;
        }
        return g_loadState;
    case WORLD_LOAD_SHARED:
        if (g_loadState != g_prevLoadState) {
            g_dataPackHandle = FileStreaming_LoadDataPack(LOADED_WORLD->world->sharedPackName, DATAPACK_WORLD_SHARED, LOADED_WORLD->world->sharedPackKey, async);
            g_prevLoadState = g_loadState;
        }
        if (IsLoadingThreadRunning() == 0) {
            r = FileStreaming_InitializeDataPack(g_dataPackHandle, DATAPACK_WORLD_SHARED, 0);
            LOADED_WORLD->sharedPack = r;
            if (r == 0) {
                return WORLD_LOAD_FAILED;
            }
            g_loadState = WORLD_LOAD_BASE;
        }
        return g_loadState;
    case WORLD_LOAD_BASE:
        if (g_loadState != g_prevLoadState) {
            g_dataPackHandle = FileStreaming_LoadDataPack(LOADED_WORLD->world->basePackName, DATAPACK_WORLD_BASE, LOADED_WORLD->world->basePackKey, async);
            g_prevLoadState = g_loadState;
        }
        if (IsLoadingThreadRunning() == 0) {
            r = FileStreaming_InitializeDataPack(g_dataPackHandle, DATAPACK_WORLD_BASE, 0);
            LOADED_WORLD->basePack = r;
            if (r == 0) {
                return WORLD_LOAD_FAILED;
            }
            if (((WorldBaseHeader *)r->data)->format != WORLD_BASE_FORMAT) {
                return WORLD_LOAD_FAILED;
            }
            FileStreaming_InitializeAllQuads();
            g_loadState = WORLD_LOAD_GARAGE;
        }
        return g_loadState;
    case WORLD_LOAD_QUADRANTS:
        if (g_loadState != g_prevLoadState) {
            VehiclePlacement *placement;
            QuadPack *e;
            g_prevLoadState = g_loadState;
            FileStreaming_InitializeAllQuads();
            g_quadPackLoadIndex = 0;
            g_quadPackCount = 0;
            g_loadPoint = 0;
            /* the quadrants are picked around player 1's start */
            for (i = 0; i < LOADED_WORLD->world->numPlacements; i++) {
                placement = &LOADED_WORLD->world->placements[i];
                if (placement->slot == 1) {
                    g_loadPoint = (s32)placement;
                    break;
                }
            }
            if (FileStreaming_GetNumAvailableQuadPacks() >= LOADED_WORLD->world->numEntities) {
                World *world = LOADED_WORLD->world;
                for (i = 0; i < world->numEntities; i++) {
                    g_quadPackList[g_quadPackCount++] = &world->entities[i];
                }
            } else {
                for (i = 0; i < LOADED_WORLD->world->numEntities; i++) {
                    e = &LOADED_WORLD->world->entities[i];
                    if (e->bspNode == 0) {
                        g_quadPackList[g_quadPackCount++] = e;
                    } else if ((u32)g_loadPoint != 0 && BSPN0_CollideWithVector(e->bspNode, (void *)g_loadPoint)) {
                        u32 j;
                        QuadPack *q;
                        q = &LOADED_WORLD->world->entities[i];
                        g_quadPackList[g_quadPackCount++] = q;
                        for (j = 0; j < q->numRefs; j++) {
                            g_quadPackList[g_quadPackCount++] = &LOADED_WORLD->world->entities[q->refs[j]];
                        }
                        break;
                    }
                }
            }
        }
        if (IsLoadingThreadRunning() == 0) {
            if ((u32)g_quadPackLoadIndex < (u32)g_quadPackCount) {
                FileStreaming_LoadQuadPacks(&g_quadPackList[g_quadPackLoadIndex++], 1, 1);
            } else {
                g_loadState = WORLD_LOAD_GARAGE;
            }
        }
        return g_loadState;
    case WORLD_LOAD_GARAGE:
        if (g_loadState != g_prevLoadState) {
            g_prevLoadState = g_loadState;
            g_quadPackLoadIndex = 0;
            g_quadPackCount = 0;
            g_dataPackHandle = -1;
            /* only needed when the level's cars are chosen in the garage */
            if (LOADED_WORLD->world->numPlacements == 0 || LOADED_WORLD->world->placements->vehicle != 0) {
                g_loadState = WORLD_LOAD_WILDCARDS;
                return WORLD_LOAD_WILDCARDS;
            }
        }
        if (IsLoadingThreadRunning() == 0) {
            void *p = 0;
            switch (g_quadPackLoadIndex) {
            case 0: {
                MCP *mcp = GameSettings_GetMCP();
                if (mcp != 0) {
                    p = mcp->garagePackName;
                }
                break;
            }
            case 1:
                g_loadState = WORLD_LOAD_WILDCARDS;
                return WORLD_LOAD_WILDCARDS;
            }
            if (p == 0) {
                g_quadPackLoadIndex++;
            } else if ((u32)g_dataPackHandle == 0xffffffff) {
                g_dataPackHandle = FileStreaming_LoadDataPack(p, DATAPACK_TOC, DATAPACK_TOC_GARAGE, async);
            } else {
                FileStreaming_InitializeDataPack(g_dataPackHandle, DATAPACK_TOC, 1);
                g_dataPackHandle = -1;
                g_quadPackLoadIndex++;
            }
        }
        return g_loadState;
    case WORLD_LOAD_WILDCARDS:
        /* first pass: start loading each quadrant's pickups; second pass: fetch their scripts;
           then the drop items and wild cards of the vehicle placements */
        if (g_loadState != g_prevLoadState) {
            MCP *mcp = GameSettings_GetMCP();
            g_quadLoopIndex = 0;
            g_quadPackLoadIndex = 0;
            g_quadLoopFirstPass = 1;
            g_prevLoadState = g_loadState;
            DataPack_RefreshPtrs(LOADED_WORLD->pack);
            DataPack_RefreshPtrs(LOADED_WORLD->sharedPack);
            DataPack_RefreshPtrs(LOADED_WORLD->basePack);
            if (mcp != 0) {
                void *p = LOADED_WORLD->world->info->wildCardPack;
                if (p != 0 && mcp->invalid == 0) {
                    g_dataPackHandle = FileStreaming_LoadDataPack(p, DATAPACK_TOC, DATAPACK_TOC_WILDCARDS, 0);
                }
            }
        }
        if (IsLoadingThreadRunning() == 0) {
            if ((u32)g_quadLoopIndex < LOADED_WORLD->world->numEntities) {
                /* q steps from the quadrant's offset to the quadrant to its data (one register) */
                u32 qoff = g_quadLoopIndex * sizeof(QuadPack);
                QuadPackObjects *q = (QuadPackObjects *)qoff;
                q = (QuadPackObjects *)((u32)LOADED_WORLD->world->entities + (u32)q);
                q = ((QuadPack *)q)->objects;
                if ((u32)g_quadPackLoadIndex < q->numItems) {
                    if (g_quadLoopFirstPass) {
                        ItemPlacement *pickup = &q->items[g_quadPackLoadIndex++];
                        if (pickup->def == 0) {
                            void *pk;
                            u32 sv;
                            sv = pickup->wildCard;
                            pk = LOADED_WORLD->world->info->wildCardPack;
                            switch (GameSettings_GetCodeVariable(CODEVAR_PICKUPS, 0)) {
                            case PICKUPS_NONE:
                                pickup->wildCard = WILDCARD_NONE;
                                break;
                            case PICKUPS_PLACED:
                                if (sv == WILDCARD_NONE) {
                                    sv = RandomNumberGenerator_GetRandomInteger(pickup->randomMin, pickup->randomMax + 1);
                                }
                                if (GameSettings_GetGameType() == GAMETYPE_STANDARD && sv == 3 && GameSettings_IsCheatEnabled(CHEAT_WILDCARD)) {
                                    sv = WILDCARD_CHEATED;
                                }
                                pickup->wildCard = sv;
                                FileStreaming_LoadDataPack(pk, DATAPACK_WILDCARD, sv, async);
                                break;
                            case PICKUPS_RANDOM:
                                sv = RandomNumberGenerator_GetRandomInteger(pickup->randomMin, pickup->randomMax + 1);
                                if (GameSettings_GetGameType() == GAMETYPE_STANDARD && sv == 3 && GameSettings_IsCheatEnabled(CHEAT_WILDCARD)) {
                                    sv = WILDCARD_CHEATED;
                                }
                                pickup->wildCard = sv;
                                FileStreaming_LoadDataPack(pk, DATAPACK_WILDCARD, sv, async);
                                break;
                            }
                        }
                    } else {
                        ItemPlacement *pickup = &q->items[g_quadPackLoadIndex++];
                        if (pickup->def == 0) {
                            u32 sv;
                            if ((sv = pickup->wildCard) != WILDCARD_NONE) {
                                r = FileStreaming_InitializeDataPack(FileStreaming_GetPackID(LOADED_WORLD->world->info->wildCardPack, DATAPACK_WILDCARD, sv), DATAPACK_WILDCARD, 1);
                                if (r == 0) {
                                    return WORLD_LOAD_FAILED;
                                }
                                pickup->def = (ItemDef *)DataPack_GetScript(r, sv);
                            }
                        }
                    }
                } else {
                    g_quadLoopIndex = g_quadLoopIndex + 1;
                    g_quadPackLoadIndex = 0;
                }
            } else if (g_quadLoopFirstPass) {
                g_quadLoopIndex = 0;
                g_quadPackLoadIndex = 0;
                g_quadLoopFirstPass = 0;
            } else {
                u32 v;
                VehiclePlacement *e;
                for (i = 0; i < LOADED_WORLD->world->numPlacements; i++) {
                    e = &LOADED_WORLD->world->placements[i];
                    if (e->dropItemKey != NO_PLACEMENT_KEY && e->dropItem == 0) {
                        g_dataPackHandle = FileStreaming_LoadDataPack(LOADED_WORLD->world->info->wildCardPack, DATAPACK_WILDCARD, e->dropItemKey, 0);
                        r = FileStreaming_InitializeDataPack(g_dataPackHandle, DATAPACK_WILDCARD, 1);
                        if (r == 0) {
                            return WORLD_LOAD_FAILED;
                        }
                        e->dropItem = (struct ItemDef *)DataPack_GetScript(r, e->dropItemKey);
                    }
                    if (e->wildCardKey != NO_PLACEMENT_KEY && e->wildCard == 0) {
                        g_dataPackHandle = FileStreaming_LoadDataPack(LOADED_WORLD->world->info->wildCardPack, DATAPACK_WILDCARD, e->wildCardKey, 0);
                        r = FileStreaming_InitializeDataPack(g_dataPackHandle, DATAPACK_WILDCARD, 1);
                        if (r == 0) {
                            return WORLD_LOAD_FAILED;
                        }
                        e->wildCard = (WildCardScript *)DataPack_GetScript(r, e->wildCardKey);
                    }
                    /* the wild card each human player chose */
                    if (e->slot <= MAX_HUMAN_SLOT) {
                        v = GameSettings_GetCodeVariable(CODEVAR_WILDCARD, e->slot);
                        if (v != -1) {
                            if (GameSettings_GetGameType() == GAMETYPE_STANDARD && v == 3 && GameSettings_IsCheatEnabled(CHEAT_WILDCARD)) {
                                v = WILDCARD_CHEATED;
                            }
                            FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(LOADED_WORLD->world->info->wildCardPack, DATAPACK_WILDCARD, v, 0), DATAPACK_WILDCARD, 1);
                        }
                    }
                }
                g_loadState = WORLD_LOAD_VEHICLES;
            }
        }
        return g_loadState;
    case WORLD_LOAD_VEHICLES:
        if (g_loadState != g_prevLoadState) {
            MCP *mcp = GameSettings_GetMCP();
            g_quadPackLoadIndex = 0;
            g_prevLoadState = g_loadState;
            if ((s32)GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0) != 0) {
                u32 cnt = 0;
                u32 t;
                if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
                    /* a progression is played by one human: the other human placements are not used */
                    u32 k = 0;
                    for (i = 0; i < LOADED_WORLD->world->numPlacements; i++) {
                        if (LOADED_WORLD->world->placements[i].slot <= MAX_HUMAN_SLOT) {
                            cnt++;
                        }
                    }
                    cnt = 1;
                    for (i = 0; i < LOADED_WORLD->world->numPlacements; i++) {
                        if (LOADED_WORLD->world->placements[i].slot <= MAX_HUMAN_SLOT) {
                            k++;
                            if (k > 1) {
                                LOADED_WORLD->world->placements[i].slot = AI_SLOT_DISABLED;
                            }
                        }
                    }
                } else {
                    u32 j;
                    for (j = 1; j <= MAX_HUMAN_SLOT; j++) {
                        if (GameSettings_GetCodeVariable(CODEVAR_GARAGE_CAR, j) != -1) {
                            cnt++;
                        }
                    }
                }
                t = GameSettings_GetCodeVariable(CODEVAR_OPPONENTS, 0) + 1;
                g_aiCarsRemaining = cnt < t ? t - cnt : 0;
            } else {
                g_aiCarsRemaining = AI_CARS_UNLIMITED;
            }
            g_aiCarVehicleOffset = RandomNumberGenerator_GetRandomInteger(0, 0x24);
            if (mcp != 0) {
                void *p = LOADED_WORLD->world->info->vehiclePack;
                if (p != 0 && mcp->invalid == 0) {
                    g_dataPackHandle = FileStreaming_LoadDataPack(p, DATAPACK_TOC, DATAPACK_TOC_CARS, 0);
                }
            }
        }
        if (IsLoadingThreadRunning() == 0) {
            if ((u32)g_quadPackLoadIndex < LOADED_WORLD->world->numPlacements) {
                VehiclePlacement *e = &LOADED_WORLD->world->placements[g_quadPackLoadIndex];
                ++g_quadPackLoadIndex;
                if (e->vehicle == 0) {
                    void *pk;
                    i = e->vehicleIndex;
                    pk = LOADED_WORLD->world->info->vehiclePack;
                    if (e->slot <= MAX_HUMAN_SLOT && GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) == 0) {
                        if (*(s8 *)&g_bLoadingDemoLand == 0) {
                            /* the car chosen in the garage; wait while there is none */
                            i = GameSettings_GetCodeVariable(CODEVAR_GARAGE_CAR, e->slot);
                            if (i == -1) {
                                return g_prevLoadState;
                            }
                        }
                    } else if (i == -1 || GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
                        /* an AI car: a random car other than player 1's */
                        u32 c = GameSettings_GetCodeVariable(CODEVAR_GARAGE_CAR, 1);
                        i = c + g_aiCarVehicleOffset;
                        i = (i + g_quadPackLoadIndex) % (u32)(e->maxVehicle + 1);
                        if (i == c) {
                            i = (c + g_quadPackLoadIndex) % (u32)(e->maxVehicle + 1);
                        }
                    }
                    if (e->slot > MAX_HUMAN_SLOT && --g_aiCarsRemaining < 0) {
                        return g_prevLoadState;
                    }
                    r = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(pk, DATAPACK_CAR, i, 0), DATAPACK_CAR, 1);
                    e->vehicleIndex = i;
                    if (r == 0) {
                        return WORLD_LOAD_FAILED;
                    }
                    e->vehicle = (VehicleConfig *)DataPack_GetScript(r, i);
                }
            } else {
                g_loadState = WORLD_LOAD_DONE;
            }
        }
        if (g_loadState == WORLD_LOAD_DONE) {
            LOADED_WORLD->world->bounds = (WorldBounds *)LOADED_WORLD->basePack->data;
            g_loadState = WORLD_LOAD_WORLD;
            g_prevLoadState = WORLD_LOAD_DONE;
            World_Init();
            World_Refresh();
        }
        return g_prevLoadState;
    }
}
