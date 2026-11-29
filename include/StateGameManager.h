#ifndef STATEGAMEMANAGER_H
#define STATEGAMEMANAGER_H

#include "common.h"
#include "interface.h"

/* The game manager state plays the MCP's boot sequence (movies and front-end
   interfaces), then hands over to the title screen. */

void StateGameManager_RefreshMCPTextures(void);
s32 StateGameManager_Init(void);
s32 StateGameManager_Heartbeat(void);
s32 StateGameManager_Shutdown(void);
void StateGameManager_Release(void);
s32 StateGameManager_GetProgScript(u32 index);
void StateGameManager_InterfaceHandler(InterfaceMessage *msg);

void StateProgressionManager_SetProgressionID(s32 id, s32 state);
void StateProgressionManager_GetProgressionID(u32 *id, u32 *state);
void StateProgressionManager_RestartCurrentLevel(void);

#endif
