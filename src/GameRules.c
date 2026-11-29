/* Round rules: round start and reset, winners, round and game end. */

#include "common.h"
#include "world.h"
#include "item.h"
#include "physical_object.h"
#include "GameSettings.h"

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

/* A word-wise copy of a 4-float vector (moved with lwz/stw, not lfs/stfs). */
typedef struct Vec4Words {
    u32 x, y, z, w;
} Vec4Words;
#define VEC4_WORDS(v) (*(Vec4Words *)(v))

/* ThingManager_DARYL_CreateThing / ThingManagerList_GetByType kinds */
#define THING_CAR           9
#define THING_WILDCARD_RACK 8

/* What ThingManager_DARYL_CreateThing(THING_CAR, ...) makes a car from. */
typedef struct CarSpawnParams {
    f32 position[4];        /* 0x00 */
    f32 rotation[4];        /* 0x10 quaternion */
    f32 velocity[4];        /* 0x20 */
    void *vehicle;          /* 0x30 the car's script */
    s32 unk34[2];
    Player *player;         /* 0x3C the player driving it */
} CarSpawnParams;

#define SPAWN_HEIGHT 10.0f  /* cars are dropped in this far above their placement */

extern u8 g_zeroVector[];
extern s32 g_attackDelay;
void Trigger_SaveActions(void *saved, s32 count);
void Trigger_RestoreActions(void *saved, u32 count);
void Trigger_GameRoundsComplete(void);
void Trigger_GameRoundXComplete(void);
s32 StateManager_QueueChange(s32 state);
s32 PlayerManager_PlayerHumanCount(void);
Player *PlayerManager_GetHumanPlayerByIndex(u8 index);
s32 PlayerManager_PlayerCount(void);
Player *PlayerManager_GetPlayerByIndex(u8 index);
s8 Player_IsHuman(Player *player);
void Player_SetThing(Player *player, PlayerCar *car);
void AI_Car_Reset(Player *player);
void FileStreaming_ResetQuadResources(void);
void InterfaceManager_ReleaseAllInterfaces();
void SetOrientation(f32 *matrix, f32 y, f32 x, f32 z);
void SubMatrixToQuaternion(void *matrix, void *quat);
void *ThingManager_DARYL_CreateThing(s32 kind, void *params);
void *ThingManagerList_GetByType(void *list, s32 kind);
int WildCardRack_JettisonAll(void *rack);
void MotionState_ReleaseSlavesByType(void *motion, u8 type);

#define SAVED_ACTION_COUNT 100


#define SCRIPT_OBJECT_TIMER 0xC /* WorldScriptObject.id of the round's countdown */

/* The round's countdown (its slot in the world's script objects), NULL for none. */
extern s8 g_bWaitingForRoundReset;  /* the round is over: nothing happens until GameRules_ResetRound */

/* Saves the mode of every object placed in a quadrant as its round-start mode
   (FileStreaming_ResetQuadResources puts them back). */
static inline void GameRules_ResetEntity(QuadPack *entity) {
    u32 i;
    FXPointPlacement *b;
    u32 offset;

    for (offset = i = 0; i < entity->objects->numFXPoints; i++, offset += sizeof(FXPointPlacement)) {
        b = (FXPointPlacement *)((u8 *)entity->objects->fxPoints + offset);
        b->roundStartMode = b->mode;
    }
    for (i = 0; i < entity->objects->numItems; i++) {
        entity->objects->items[i].roundStartMode = entity->objects->items[i].actionMode;
        entity->objects->items[i].spawned = 0;
    }
    for (i = 0; i < entity->objects->numDestructibles; i++) {
        entity->objects->destructibles[i].roundStartMode = entity->objects->destructibles[i].mode;
    }
}

/* .bss */
static u32 g_savedActions[SAVED_ACTION_COUNT];

/* .sbss (laid out in reverse order) */
static s8 g_bRoundEnd;
static s32 g_playerNumThatWon;
s8 g_bWaitingForRoundReset;
static s8 g_bInit;
static WorldScriptObject **g_pTimer;

/* Starts the first round of a game: resets the round code variables, saves the action states
   for GameRules_ResetRound, finds the world's countdown and sets its time from the settings
   (or, in a challenge, from the MCP when the level has none), and resets every world entity. */
void GameRules_Init(void) {
    u32 i;
    World *world;
    u32 player;
    u32 offset;

    g_bRoundEnd = 0;
    g_playerNumThatWon = 1;
    g_bWaitingForRoundReset = 0;
    g_bInit = 1;
    GameSettings_SetCodeVariable(CODEVAR_GAME_OVER, 0, 0);
    GameSettings_SetCodeVariable(CODEVAR_ROUND, 0, 1);
    for (player = 1; player < 5; player++) {
        GameSettings_SetCodeVariable(CODEVAR_ROUND_WINS, player, 0);
        GameSettings_SetCodeVariable(CODEVAR_ROUND_LEADER, player, 0);
    }
    Trigger_SaveActions(g_savedActions, SAVED_ACTION_COUNT);
    GameSettings_SetCodeVariable(CODEVAR_ROUND, 0, 1);
    g_pTimer = NULL;
    switch (GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0)) {
    case RULES_MODE_SCORE:
    case RULES_MODE_SECONDARY: {
        world = g_worldData[0];
        for (i = 0, offset = 0; i < world->numScriptObjects; i++, offset += 4) {
            WorldScriptObject **slot = (WorldScriptObject **)((u8 *)world->scriptObjects + offset);
            if ((*slot)->id == SCRIPT_OBJECT_TIMER) {
                g_pTimer = slot;
                (*g_pTimer)->time = (f32)GameSettings_GetCodeVariable(CODEVAR_TIME_LIMIT, 0);
                if (0.0f == (*g_pTimer)->time) {
                    g_pTimer = NULL;
                }
                break;
            }
        }
        break;
    }
    case RULES_MODE_CHALLENGE: {
        MCP *mcp = GameSettings_GetMCP();
        if (mcp != NULL && GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
            WorldScriptObject *timer;
            u32 timerOffset;
            world = g_worldData[0];
            for (i = 0, timerOffset = 0; i < world->numScriptObjects; i++, timerOffset += 4) {
                timer = *(WorldScriptObject **)((u8 *)world->scriptObjects + timerOffset);
                if (timer->id == SCRIPT_OBJECT_TIMER) {
                    if (0.0f == timer->time) {
                        timer->time = (f32)mcp->currentProg->demoTime;
                    }
                    break;
                }
            }
        }
        break;
    }
    }
    for (i = 0; i < g_worldData[0]->numEntities; i++) {
        QuadPack *entity = g_worldData[0]->entities + i;
        GameRules_ResetEntity(entity);
    }
}

/* Per frame: on the first frame gives the players without a slot (AI cars) the free slots
   1-4. Then ends the round when GameRules_ForceRoundEnd was called, the countdown ran out or a
   player reached the mode's score goal: records the scores and round wins, and ends the game
   when enough rounds (or round wins) have been played. */
void GameRules_HeartBeat(void)
{
    static u32 s_requiredNumWins = -1; /* CODEVAR_PLAY_TO_WINS: wins needed, -1 until a round ends */
    u32 j;
    u32 i;
    u32 winner;
    s8 roundOver;
    u8 earlyCount;
    u8 playerCount;
    s8 playToWins;
    u32 humanCount;
    u32 goal;
    u32 best;
    u32 mostWins;
    u32 wins;
    u32 score;
    s32 mode;
    Player *p;
    u32 finalBest;
    Player *finalP;

    roundOver = 0;
    if (g_bWaitingForRoundReset == 0 && GameSettings_GetCodeVariable(CODEVAR_RULES_ACTIVE, 0) != 0) {
        winner = -1;
        if (g_bInit != 0) {
            s8 slotUsed[4] = {0, 0, 0, 0};
            humanCount = (u8)PlayerManager_PlayerHumanCount();
            for (i = 0; i < humanCount; i++) {
                slotUsed[PlayerManager_GetHumanPlayerByIndex(i)->playerNumber - 1] = 1;
            }
            earlyCount = PlayerManager_PlayerCount();
            for (i = 0; i < earlyCount; i++) {
                p = PlayerManager_GetPlayerByIndex(i);
                if (p->playerNumber > 4) {
                    for (j = 0; j < 4; j++) {
                        if (slotUsed[j] == 0) {
                            slotUsed[j] = 1;
                            p->playerNumber = j + 1;
                            break;
                        }
                    }
                }
            }
            g_bInit = 0;
        }

        if (g_bRoundEnd != 0) {
            winner = g_playerNumThatWon;
            g_bRoundEnd = 0;
            roundOver = 1;
        } else if (g_pTimer != NULL && 0.0f == (*g_pTimer)->time) {
            roundOver = 1;
        } else {
            mode = GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0);
            switch (mode) {
            case RULES_MODE_SCORE:
                goal = GameSettings_GetCodeVariable(CODEVAR_SCORE_GOAL, 0);
                earlyCount = PlayerManager_PlayerCount();
                for (i = 0; i < earlyCount; i++) {
                    p = PlayerManager_GetPlayerByIndex(i);
                    if (p->primaryScore >= goal) {
                        winner = p->playerNumber;
                        roundOver = 1;
                        break;
                    }
                }
                break;
            case RULES_MODE_SECONDARY:
                goal = GameSettings_GetCodeVariable(CODEVAR_SECONDARY_GOAL, 0);
                earlyCount = PlayerManager_PlayerCount();
                for (i = 0; i < earlyCount; i++) {
                    p = PlayerManager_GetPlayerByIndex(i);
                    score = p->secondaryScore;
                    if (score >= goal) {
                        winner = p->playerNumber;
                        roundOver = 1;
                        break;
                    }
                    GameSettings_SetCodeVariable(CODEVAR_ROUND_SECONDARY, p->playerNumber, score);
                }
                break;
            }
        }

        if (roundOver) {
            playToWins = GameSettings_GetCodeVariable(CODEVAR_PLAY_TO_WINS, 0) != 0;
            goal = GameSettings_GetCodeVariable(CODEVAR_ROUND_GOAL, 0);
            roundOver = 0;
            playerCount = PlayerManager_PlayerCount();
            if (winner == -1) {
                /* No one reached the goal: the best score wins (the mode decides which score). */
                best = 0;
                for (i = 0; i < playerCount; i++) {
                    p = PlayerManager_GetPlayerByIndex(i);
                    if (p->primaryScore > best) {
                        best = p->primaryScore;
                        winner = p->playerNumber;
                    }
                }
                mode = GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0);
                switch (mode) {
                case RULES_MODE_SCORE: {
                    u32 top = 0;
                    for (i = 0; i < playerCount; i++) {
                        p = PlayerManager_GetPlayerByIndex(i);
                        if (p->primaryScore > top) {
                            top = p->primaryScore;
                            winner = p->playerNumber;
                        }
                    }
                    break;
                }
                case RULES_MODE_SECONDARY: {
                    u32 top = 0;
                    for (i = 0; i < playerCount; i++) {
                        p = PlayerManager_GetPlayerByIndex(i);
                        if (p->secondaryScore > top) {
                            top = p->secondaryScore;
                            winner = p->playerNumber;
                        }
                    }
                    break;
                }
                case RULES_MODE_CHALLENGE:
                    winner = -1;
                    break;
                }
            }

            for (i = 0; i < playerCount; i++) {
                p = PlayerManager_GetPlayerByIndex(i);
                GameSettings_SetCodeVariable(CODEVAR_ROUND_SCORE, p->playerNumber, p->primaryScore);
                GameSettings_SetCodeVariable(CODEVAR_ROUND_SECONDARY, p->playerNumber, p->secondaryScore);
                if (p->playerNumber == winner) {
                    wins = GameSettings_GetCodeVariable(CODEVAR_ROUND_WINS, p->playerNumber);
                    GameSettings_SetCodeVariable(CODEVAR_ROUND_WINS, p->playerNumber, wins + 1);
                    GameSettings_SetCodeVariable(CODEVAR_ROUND_LEADER, p->playerNumber, 1);
                } else {
                    GameSettings_SetCodeVariable(CODEVAR_ROUND_LEADER, p->playerNumber, 0);
                }
            }

            if (playToWins) {
                mostWins = 0;
                if (s_requiredNumWins == -1) {
                    s_requiredNumWins = goal;
                }
                for (i = 0; i < playerCount; i++) {
                    p = PlayerManager_GetPlayerByIndex(i);
                    wins = GameSettings_GetCodeVariable(CODEVAR_ROUND_WINS, p->playerNumber);
                    if (wins >= s_requiredNumWins) {
                        s_requiredNumWins = -1;
                        roundOver = 1;
                        break;
                    }
                    if (wins > mostWins) {
                        mostWins = wins;
                    }
                }
            } else if (goal == GameSettings_GetCodeVariable(CODEVAR_ROUND, 0)) {
                roundOver = 1;
            }

            if (roundOver) {
                /* Game over: the players with the most round wins are the leaders. */
                finalBest = 0;
                for (i = 0; i < playerCount; i++) {
                    finalP = PlayerManager_GetPlayerByIndex(i);
                    wins = GameSettings_GetCodeVariable(CODEVAR_ROUND_WINS, finalP->playerNumber);
                    if (wins >= finalBest) {
                        finalBest = wins;
                    }
                    GameSettings_SetCodeVariable(CODEVAR_ROUND_LEADER, finalP->playerNumber, 0);
                }
                for (i = 0; i < playerCount; i++) {
                    finalP = PlayerManager_GetPlayerByIndex(i);
                    wins = GameSettings_GetCodeVariable(CODEVAR_ROUND_WINS, finalP->playerNumber);
                    if (wins == finalBest) {
                        GameSettings_SetCodeVariable(CODEVAR_ROUND_LEADER, finalP->playerNumber, 1);
                    }
                }
                GameSettings_SetCodeVariable(CODEVAR_GAME_OVER, 0, 1);
                Trigger_GameRoundsComplete();
                if (GameSettings_GetCodeVariable(CODEVAR_PROGRESSION, 0) != 0) {
                    StateManager_QueueChange(0xC);
                }
            } else {
                Trigger_GameRoundXComplete();
            }
            g_bWaitingForRoundReset = 1;
        }
    }
}

/* Ends the round on the next heartbeat, won by the given player slot. */
void GameRules_ForceRoundEnd(s32 winner) {
    g_bRoundEnd = 1;
    g_playerNumThatWon = winner;
    /* Meant to reject slots outside 1-4, but the test can never be true. */
    if ((u32)winner < 1 && (u32)winner > 4) {
        g_playerNumThatWon = -1;
    }
}

/* Gives each player the slot (from 1) of its starting placement in `order`. */
void GameRules_SetPlayerOrder(VehiclePlacement **order, s32 orderCount) {
    u32 i;
    u8 playerCount;
    u32 count = orderCount;

    playerCount = PlayerManager_PlayerCount();
    for (i = 0; i < playerCount; i++) {
        Player *player = PlayerManager_GetPlayerByIndex(i);
        u32 j;
        for (j = 0; j < count; j++) {
            if (player->placement == order[j]) {
                player->playerNumber = j + 1;
                break;
            }
        }
    }
}

/* Starts the next round: restores the action states and the countdown, clears the round scores,
   respawns the cars that are gone and, as asked, repairs the cars, puts them back on their
   placements and takes their wild cards away. */
void GameRules_ResetRound(s8 repair, s8 moveToStart, s8 jettisonItems)
{
    CarSpawnParams spawn;
    f32 matrix[16] __attribute__((aligned(16)));
    VehiclePlacement *placement;
    u8 playerCount;
    unsigned int i;
    VehiclePlacement *start;
    Player *player;
    PlayerCar *car;

    GameSettings_SetCodeVariable(CODEVAR_ROUND, 0, GameSettings_GetCodeVariable(CODEVAR_ROUND, 0) + 1);
    g_bWaitingForRoundReset = 0;
    FileStreaming_ResetQuadResources();
    Trigger_RestoreActions(g_savedActions, SAVED_ACTION_COUNT);
    InterfaceManager_ReleaseAllInterfaces();
    if (g_pTimer != NULL) {
        (*g_pTimer)->time = (f32)GameSettings_GetCodeVariable(CODEVAR_TIME_LIMIT, 0);
    }
    if (GameSettings_GetCodeVariable(CODEVAR_RULES_MODE, 0) >= RULES_MODE_CHALLENGE) {
        g_attackDelay = 8000;
    }
    playerCount = PlayerManager_PlayerCount();
    for (i = 0; i < playerCount; i++) {
        player = PlayerManager_GetPlayerByIndex(i);
        GameSettings_SetCodeVariable(CODEVAR_ROUND_LEADER, player->playerNumber, 0);
        GameSettings_SetCodeVariable(CODEVAR_ROUND_SECONDARY, player->playerNumber, 0);
        player->secondaryScore = 0;
        player->primaryScore = 0;
        placement = player->placement;
        if (placement == NULL) {
            continue;
        }
        if (player->car == NULL) {
            VEC4_WORDS(spawn.position) = VEC4_WORDS(placement->position);
            spawn.position[1] += SPAWN_HEIGHT;
            spawn.player = player;
            spawn.vehicle = placement->vehicle;
            VEC4_WORDS(spawn.velocity) = VEC4_WORDS(g_zeroVector);
            SetOrientation(matrix, placement->angles[1], placement->angles[0], placement->angles[2]);
            SubMatrixToQuaternion(matrix, spawn.rotation);
            placement->car = ThingManager_DARYL_CreateThing(THING_CAR, &spawn);
            Player_SetThing(player, placement->car);
            placement->car->placement = player->placement;
        }
        start = player->placement;
        car = player->car;
        if (repair) {
            car->health = car->config->stats->maxHealth;
            car->gibMask = 0;
            MotionState_ReleaseSlavesByType(car->motion, 2);
        }
        if (moveToStart) {
            car = player->car;
            SetOrientation(car->orientation, start->angles[1], start->angles[0], start->angles[2]);
            SubMatrixToQuaternion(player->car->orientation, player->car->rotation);
            player->car->position[0] = start->position[0];
            player->car->position[1] = SPAWN_HEIGHT + start->position[1];
            player->car->position[2] = start->position[2];
            player->car->velocity[0] = 0.0f;
            player->car->velocity[1] = 0.0f;
            player->car->velocity[2] = 0.0f;
            VEC4_WORDS(car->force) = VEC4_WORDS(g_zeroVector);
            VEC4_WORDS(car->angularMomentum) = VEC4_WORDS(g_zeroVector);
            VEC4_WORDS(car->angularVelocity) = VEC4_WORDS(g_zeroVector);
            car->engineSpeed = 0.0f;
            car->wheelSpin = 0.0f;
            car->gear = 1;
            car->nearestNavPoint = -1;
            car->navRefreshTimer = 1;
            ((void (**)(PlayerCar *))player->car->vtable)[3](player->car);
            player->car->flags |= 0x800;
        }
        if (jettisonItems != 0 || GameSettings_GetCodeVariable(CODEVAR_JETTISON_ITEMS, 0) != 0) {
            void *rack = ThingManagerList_GetByType(player->car->slaves, THING_WILDCARD_RACK);
            if (rack) {
                WildCardRack_JettisonAll(rack);
            }
        }
        if (Player_IsHuman(player) == 0) {
            AI_Car_Reset(player);
        }
    }
}
