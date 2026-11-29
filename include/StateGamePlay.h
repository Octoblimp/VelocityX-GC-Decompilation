#ifndef STATEGAMEPLAY_H
#define STATEGAMEPLAY_H

#include "common.h"
#include "interface.h"

/* The gameplay state, and the interface input animator it uses. */

void ExitStateGamePlay(s32 state);
s32 StateGamePlay_Init(void);
s32 StateGamePlay_Heartbeat(void);
void StateGamePlay_Pause(s32 pause);
s32 StateGamePlay_Shutdown(void);
void SetPlayerControls(void);

void GamePlay_Interface(InterfaceMessage *msg);
void GamePlay_Startup(void);
void GamePlay_PauseOptions_HandleInput(InterfaceMessage *msg);

void InterfaceHasEnded(u32 interface);
void InterfaceDataPackRouter(InterfaceMessage *msg);
void ArmageddonDropShip(InterfaceMessage *msg);
void ArmageddonDropShipInfo(InterfaceMessage *msg);

void InterfaceInputAnimator_Initialize(void);
void InterfaceInputAnimator_Release(void);
void InterfaceInputAnimator_SetCounter(s32 axis, f32 value);
void InterfaceInputAnimator_Count(s32 axis, s32 direction, f32 target);
f32 InterfaceInputAnimator_GetLRCounter(void);
f32 InterfaceInputAnimator_GetUDCounter(void);
void InterfaceInputAnimator_SetCallBack(InterfaceHandler handler, InterfaceMessage *msg);
void InterfaceInputAnimator_HeartBeat(void);

#endif
