#include "common.h"
#include "TimeHandler.h"
#include "player.h"
#include "world.h"

/* The player manager: a fixed pool of player slots (humans, AI cars, the AI creature and a
   spare plain player), kept on a free list and an active list. */

extern s32 g_aiHoldIndex;
extern s32 g_attackDelay;           /* ms before the AI may attack again */
extern s16 g_AI_FramesSinceAsyncEventProcessed;

/* The event that runs the AI's asynchronous processing. */
typedef struct AIEvent {
    u8 pad00[0xC];
    s8 queued;                      /* 0x0C */
    u8 pad0D[3];
} AIEvent;
extern AIEvent g_AI_AsyncProcess;

s32 Player_DefaultControlReader(u8 *player);
void Player_Init();
void Player_Heartbeat(void *player);
s32 Player_NULL(void);
s8 Player_IsHuman(void *player);
s32 Player_InputHeartbeat(void *player);
void Player_ReleaseInterface(void *player);
void PlayerHuman_Init(u8 *player);
void PlayerHuman_Heartbeat(u8 *player);
void AI_Car_Init(u8 *player, u8 *params);
void AI_Car_Heartbeat(void *player);
void AI_Create(void);
void AI_AddEvent(AIEvent *event);
s8 AI_ProcessEvent(void);
void ForceFeedback_Init(void);
void AI_Creature_Heartbeat(void);
void AI_Creature_Init(void *self, AIPlayerParams *params);

PlayerManager g_playerManager;

/* Nothing to set up or tear down: the pool is static (see PlayerManager_Init). */
void PlayerManager_Create(void) {
}

void PlayerManager_Destroy(void) {
}

/* Takes the first player off the active list, or returns NULL. */
static inline Player *PlayerManager_PopActive(void) {
    Player *player = g_playerManager.activeList;
    Player *next;

    if (player == NULL) {
        return NULL;
    }
    next = player->next;
    g_playerManager.activeList = next;
    if (next != NULL) {
        next->prev = NULL;
    }
    player->next = NULL;
    return player;
}

/* Puts a player at the head of a list. */
#define PLAYER_PUSH(list, player)                       \
    do {                                                \
        (player)->next = (list);                        \
        (player)->prev = NULL;                          \
        if ((player)->next != NULL) {                   \
            (player)->next->prev = (player);            \
        }                                               \
        (list) = (player);                              \
    } while (0)

/* Moves every active player back onto the free list, releasing its interface. */
void PlayerManager_Release(void) {
    Player *player;

    while ((player = PlayerManager_PopActive()) != NULL) {
        Player_ReleaseInterface(player);
        PLAYER_PUSH(g_playerManager.freeList, player);
    }
}

/* Gives a slot its callbacks and puts it on the free list. */
#define PLAYER_ADD_SLOT(slot, controlReader_, init_, update_)           \
    do {                                                                \
        Player *player_ = (Player *)(slot);                             \
        player_->controlReader = (void *)(controlReader_);              \
        player_->init = (void *)(init_);                                \
        player_->update = (void *)(update_);                            \
        PLAYER_PUSH(m->freeList, player_);                              \
    } while (0)

/* Builds the free list of player slots. */
void PlayerManager_Init(void) {
    PlayerManager *m = &g_playerManager;
    s32 i;

    m->activeList = NULL;
    m->freeList = NULL;
    for (i = 0; i < 4; i++) {
        PLAYER_ADD_SLOT((Player *)m->humans[i], Player_DefaultControlReader,
                        PlayerHuman_Init, PlayerHuman_Heartbeat);
    }
    for (i = 0; i < 4; i++) {
        PLAYER_ADD_SLOT((Player *)m->aiCars[i], AI_Car_Heartbeat, AI_Car_Init,
                        Player_Heartbeat);
    }
    for (i = 0; i < 1; i++) {
        PLAYER_ADD_SLOT((Player *)m->aiCreatures[i], AI_Creature_Heartbeat,
                        AI_Creature_Init, Player_Heartbeat);
    }
    for (i = 0; i < 1; i++) {
        PLAYER_ADD_SLOT((Player *)m->players[i], Player_NULL, Player_Init, Player_NULL);
    }
    g_aiHoldIndex = 0;
    AI_Create();
    ForceFeedback_Init();
    PlayerManager_Release();
}

/* Takes the first human slot off the free list, starts it and makes it active. Returns NULL
   if there is none left. */
Player *PlayerManager_NewHumanPlayer(void) {
    Player *player;

    for (player = g_playerManager.freeList; player != NULL; player = player->next) {
        if (Player_IsHuman(player)) {
            if (player->prev == NULL) {
                g_playerManager.freeList = player->next;
            } else {
                player->prev->next = player->next;
            }
            if (player->next != NULL) {
                player->next->prev = player->prev;
                player->next = NULL;
            }
            player->prev = NULL;
            break;
        }
    }
    if (player == NULL) {
        return NULL;
    }
    player->init(player, 0);
    PLAYER_PUSH(g_playerManager.activeList, player);
    return player;
}

/* Takes a free AI slot of the kind params asks for, starts it with params and makes it
   active. Returns NULL if there is none left. */
Player *PlayerManager_NewAIPlayer(AIPlayerParams *params) {
    Player *player;
    void *init;

    player = g_playerManager.freeList;
    switch (params->kind) {
    case AI_KIND_CAR:
        init = AI_Car_Init;
        break;
    case AI_KIND_CREATURE:
        init = AI_Creature_Init;
        break;
    default:
        init = NULL;
        break;
    }
    for (; player != NULL; player = player->next) {
        if ((void *)player->init == init) {
            if (player->prev == NULL) {
                g_playerManager.freeList = player->next;
            } else {
                player->prev->next = player->next;
            }
            if (player->next != NULL) {
                player->next->prev = player->prev;
                player->next = NULL;
            }
            player->prev = NULL;
            break;
        }
    }
    if (player == NULL) {
        return NULL;
    }
    ((void (*)(Player *, AIPlayerParams *))player->init)(player, params);
    PLAYER_PUSH(g_playerManager.activeList, player);
    return player;
}

u8 PlayerManager_PlayerHumanCount(void) {
    u8 count = 0;
    Player *player = g_playerManager.activeList;

    while (player != NULL) {
        if (Player_IsHuman(player)) {
            count++;
        }
        player = player->next;
    }
    return count;
}

PlayerManager *g_pPlayerManager = &g_playerManager;

s32 PlayerManager_PlayerCount(void) {
    Player *player = g_playerManager.activeList;
    s32 count;

    for (count = 0; player != NULL; count++) {
        player = player->next;
    }
    return count;
}

/* The index-th active player, or NULL. */
Player *PlayerManager_GetPlayerByIndex(u8 index) {
    Player *player = g_pPlayerManager->activeList;
    u8 i = 0;

    while (player != NULL) {
        if (i == index) {
            return player;
        }
        player = player->next;
        i++;
    }
    return NULL;
}

/* The index-th active human player, or NULL. */
Player *PlayerManager_GetHumanPlayerByIndex(u8 index) {
    Player *player = g_pPlayerManager->activeList;
    u8 i = 0;

    while (player != NULL) {
        if (Player_IsHuman(player)) {
            if (i == index) {
                return player;
            }
            i++;
        }
        player = player->next;
    }
    return NULL;
}

/* Reads every player's controls, runs the AI's queued events, then updates every player. */
void PlayerManager_Heartbeat(void) {
    Player *player;
    Player *next;

    for (player = g_pPlayerManager->activeList; player != NULL; player = player->next) {
        Player_InputHeartbeat(player);
    }
    if ((u32)g_attackDelay > (u32)g_iDeltaTimeMS[0]) {
        g_attackDelay -= g_iDeltaTimeMS[0];
    } else {
        g_attackDelay = 0;
    }
    g_AI_FramesSinceAsyncEventProcessed++;
    if (g_worldData[0] != NULL) {
        if (g_AI_AsyncProcess.queued == 0) {
            AI_AddEvent(&g_AI_AsyncProcess);
        }
        while (AI_ProcessEvent() != 0) {
        }
    }
    for (player = g_pPlayerManager->activeList; player != NULL; player = next) {
        next = player->next;
        player->update(player);
    }
}

void PlayerManager_Render_DEBUG(void) {
}

/* Clears every active player's 0x10 flag. */
void PlayerManager_ClearAllCameraFlags_PRIVATE(void) {
    Player *player;

    for (player = g_pPlayerManager->activeList; player != NULL; player = player->next) {
        player->flags &= ~0x10;
    }
}

/* Moves an active player back onto the free list. Returns 0 if it was not active. */
s32 PlayerManager_RemovePlayer(Player *player) {
    PlayerManager *m;
    Player *p;
    Player **freeList;
    Player *prev;

    for (p = g_playerManager.activeList; p != NULL; p = p->next) {
        if (p == player) {
            break;
        }
    }
    if (p == NULL) {
        return 0;
    }
    prev = p->prev;
    m = g_pPlayerManager;
    if (prev == NULL) {
        m->activeList = p->next;
    } else {
        prev->next = p->next;
    }
    if (p->next != NULL) {
        p->next->prev = p->prev;
        p->next = NULL;
    }
    p->prev = NULL;
    m = g_pPlayerManager;
    freeList = &m->freeList;
    PLAYER_PUSH(*freeList, p);
    return 1;
}
