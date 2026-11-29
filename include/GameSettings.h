#ifndef GAMESETTINGS_H
#define GAMESETTINGS_H

#include "common.h"

typedef struct AudioSettings {
    u8 sfxVolume;   /* 0x0 0-100 */
    u8 musicVolume; /* 0x1 0-100 */
} AudioSettings;

/* Code variables: game-wide values that scripts can read and set. */
#define CODEVAR_DIFFICULTY  0xC8
#define CODEVAR_WILDCARD    0xCC  /* per player slot: the wild card to start with, -1 none */
#define CODEVAR_PAUSE       0xD4  /* nonzero: forces the pause menu, for controller (value - 1) */
#define CODEVAR_PAUSE_PORT  0xD5  /* controller using the pause menu, plus 1 */
#define CODEVAR_PAUSABLE    0x19B /* zero: pausing is disabled */
#define CODEVAR_FOCUS       0x259 /* zero: the game pauses itself */
#define CODEVAR_PROGRESSION 0x198 /* nonzero: a progression is running (StateGameManager_GetProgScript) */

/* Code variables of the round rules (GameRules). Per-player ones are indexed by player slot 1-4. */
#define CODEVAR_GARAGE_CAR      0xCB  /* per player slot: the car chosen in the garage, -1 none */
#define CODEVAR_RULES_ACTIVE    0x12C /* nonzero: rounds are played to the rules below */
#define CODEVAR_RULES_MODE      0x12D /* RULES_MODE_* */
#define CODEVAR_TIME_LIMIT      0x12E /* seconds a round lasts, 0 for no limit */
#define CODEVAR_SECONDARY_GOAL  0x12F /* RULES_MODE_SECONDARY: the secondary score that wins a round */
#define CODEVAR_SCORE_GOAL      0x130 /* RULES_MODE_SCORE: the score that wins a round */
#define CODEVAR_ROUND_GOAL      0x131 /* rounds to play, or round wins needed */
#define CODEVAR_PLAY_TO_WINS    0x132 /* nonzero: CODEVAR_ROUND_GOAL counts round wins */
#define CODEVAR_JETTISON_ITEMS  0x135 /* nonzero: cars lose their wild cards each round */
#define CODEVAR_ROUND           0x190 /* the current round, from 1 */
#define CODEVAR_ROUND_WINS      0x191 /* per player: rounds won */
#define CODEVAR_ROUND_SCORE     0x192 /* per player: primary score at the end of the round */
#define CODEVAR_ROUND_SECONDARY 0x193 /* per player: secondary score */
#define CODEVAR_ROUND_LEADER    0x194 /* per player: 1 if it won the round (at the end, if it leads) */
#define CODEVAR_GAME_OVER       0x197 /* set when the last round has been played */

/* CODEVAR_RULES_MODE */
#define RULES_MODE_SCORE     1 /* first to the score goal */
#define RULES_MODE_SECONDARY 2 /* first to the secondary score goal */
#define RULES_MODE_CHALLENGE 3 /* progression challenge: the time limit comes from the MCP, no winner */

/* GameSettings_GetGameType */
#define GAMETYPE_STANDARD   0
#define GAMETYPE_ARMAGEDDON 1 /* the drop-ship game */

/* The MCP: the game's top-level data, naming the boot sequence, the front-end menus and
   the progression scripts. */

typedef struct MCPProg {
    u8 pad00[4];
    u32 demoTime;         /* 0x4 demo mode: ms before it returns to the game manager */
    s32 script;           /* 0x8 */
} MCPProg;

/* A controller layout. */
typedef struct ControlProfile {
    u8 pad00[4];
    u8 *defaultKeys;      /* 0x4 a controller's default key map (ControllerSettings.keys) */
    u8 *bindings;         /* 0x8 */
} ControlProfile;

/* A controller's part of the general settings (GameSettings_GetControllerSettings). */
typedef struct ControllerSettings {
    s8 rumble;            /* 0x00 */
    u8 controlProfile;    /* 0x01 index into MCP.controlProfiles */
    u8 keys[0x10];        /* 0x02 */
} ControllerSettings;     /* 0x12 */

typedef struct MCPPack {
    char *name;           /* 0x0 */
    s32 script;           /* 0x4 */
} MCPPack;

#define MCP_ENTRY_MOVIE          0
#define MCP_ENTRY_INTERFACE_LOAD 1 /* as MCP_ENTRY_INTERFACE, then loads the default memory card data */
#define MCP_ENTRY_INTERFACE      4

/* One step of the boot sequence. */
typedef struct MCPEntry {
    u8 type;              /* 0x0 MCP_ENTRY_* */
    u8 pad1[3];
    char *movies;         /* 0x4 MCP_ENTRY_MOVIE, see StateMovie_SetMovieToPlay */
    MCPPack *pack;        /* 0x8 the others: the data pack holding the interface script */
} MCPEntry;               /* 0xC */

typedef struct MCP {
    u8 invalid;           /* 0x00 */
    u8 pad01[3];
    char *menuPackName;   /* 0x04 */
    char *carPackName;    /* 0x08 the cars, one script per car */
    char *wildCardPackName; /* 0x0C */
    char *garagePackName; /* 0x10 the vehicle selection screen's own data */
    u32 garageEnvMap[2];  /* 0x14 its environment map textures */
    u8 pad1C[8];
    MCPProg *currentProg; /* 0x24 */
    s32 menuFile;         /* 0x28 */
    u32 numEntries;       /* 0x2C */
    MCPEntry *entries;    /* 0x30 */
    u32 numProgScripts;   /* 0x34 */
    s32 *progScripts;     /* 0x38 */
    u32 numControlProfiles; /* 0x3C */
    ControlProfile ***controlProfiles; /* 0x40 */
} MCP;

extern s32 g_gameDifficulty;

void GameSetting_Init(void);
AudioSettings *GameSettings_GetAudioSettings(void);
MCP *GameSettings_GetMCP(void);
u32 GameSettings_GetCodeVariable(s32 var, s32 index);
s32 GameSettings_GetGameType(void);
u32 GameSettings_GetNumOfPlayers(void);
s32 GameSettings_GetDifficulty(void);
s8 GameSettings_IsCheatEnabled(s32 cheat);
u8 *GameSettings_GetControllerSettings(s32 player);
void GameSettings_RestoreGameData(void);
void GameSettings_RestorePlayerStats(void);
void GameSettings_SetCodeVariable(s32 var, s32 index, s32 value);
u8 GameSettings_LoadDefaultMemoryCardData(void);

#endif
