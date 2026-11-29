/* GameSettings: game options, code variables, saved games and memory card access. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "player.h"
#include "world.h"
#include "item.h"
#include "physical_object.h"
#include "creature.h"
#include "GameSettings.h"

void GameSettings_GetSaveGameName(void *);
void *PlayerManager_GetHumanPlayerByIndex(u8);
s8 Player_IsHuman(void *);
void *memcpy();
void strcpy();
int sprintf(void *, void *, ...);
extern s32 g_mcStatusCallCount;
extern s32 g_mcCachedDevice;
extern s32 g_mcCachedStatus;
extern s32 g_mcDeviceState;
extern u8 g_DDRescueGameData[];
/* Save file description of a game type (g_gameInfo, indexed by the game script's type byte). */
typedef struct GameInfoEntry {
    char *appInfo[3]; /* 0x00: memory card app info strings (FileManager_SetAppInfo) */
    char *name;     /* 0x0C: save file name, also the 4th app info string */
    char *appInfo4; /* 0x10 */
    s32 id;         /* 0x14 */
    s32 size;       /* 0x18: of the game data */
} GameInfoEntry;    /* 0x1C */
#define GAME_INFO_NAME 0xC /* offsetof(GameInfoEntry, name) */
extern u8 g_gameInfo[];
extern u8 g_DDRsavedGameData[];
extern u8 g_bGameSettingsInitialized;
extern void *g_pGameData;
extern void *g_pSavedGameData;

/* A save file's header for one of its eight saved games. */
typedef struct MCSaveSlot {
    s8 valid;               /* 0x00 */
    char name[11];          /* 0x01 */
    u32 year;               /* 0x0C: when it was saved (GetSystemDate) */
    u32 month;              /* 0x10 */
    u32 day;                /* 0x14 */
    u32 hour;               /* 0x18 */
    u32 minute;             /* 0x1C */
} MCSaveSlot;               /* 0x20 */

/* A memory card save file (g_pSavedGameData): the general settings and eight saved games. */
typedef struct SaveFile {
    u32 version;            /* 0x000: SAVE_FILE_VERSION */
    u32 id;                 /* 0x004: GameInfoEntry.id */
    u32 checksum;           /* 0x008: of everything after it (FileManager_GetChecksum) */
    u8 settings[0x50];      /* 0x00C: g_generalGameSettings, which ends with a copy of slots */
    MCSaveSlot slots[8];    /* 0x05C */
    u8 games[1];            /* 0x15C: the saved games' data, GameInfoEntry.size each */
} SaveFile;
#define SAVE_FILE_VERSION 4
#define SAVE_FILE_SIZE(gameSize) ((gameSize) * 8 + 0x15C)
#define SAVED_SLOTS 0x5C  /* offsetof(SaveFile, slots) */
#define SAVED_GAMES 0x15C /* offsetof(SaveFile, games) */
/* The general settings (g_generalGameSettings), kept at the start of every save file. */
typedef struct GeneralSettings {
    s32 difficulty;         /* 0x00: CODEVAR_DIFFICULTY */
    AudioSettings audio;    /* 0x04 */
    u8 soundMode;           /* 0x06: speaker mode (mono/stereo/surround) */
    u8 pad07;
    ControllerSettings ctl[4]; /* 0x08: per controller port */
    MCSaveSlot slots[8];    /* 0x50: copy of the save file's slot headers */
} GeneralSettings;          /* 0x150 */
#define SETTINGS ((GeneralSettings *)g_generalGameSettings)
#define SETTINGS_CONTROLLERS 0x08 /* offsetof(GeneralSettings, ctl): ctl[index] compiles differently */
s32 PlayerManager_PlayerCount(void);
void *PlayerManager_GetPlayerByIndex(u8 index);
extern u32 File_Read(s32, s32, void *);
extern s8 File_Write(s32, s32, void *);
void File_Close();
/* The code variables kept by GameSettings (g_codeVariables), see GameSettings_GetCodeVariable.
   Per-player values are indexed by player slot 1-4. */
typedef struct CodeVariables {
    s32 garageCar[4];       /* 0x000: CODEVAR_GARAGE_CAR, -1 none */
    s32 wildCard[4];        /* 0x010: CODEVAR_WILDCARD, -1 none */
    u32 controllerState[4]; /* 0x020: 0xC9 */
    u32 round;              /* 0x030: CODEVAR_ROUND */
    u32 roundWins[4];       /* 0x034: CODEVAR_ROUND_WINS */
    u32 roundScore[4];      /* 0x044: CODEVAR_ROUND_SCORE */
    u32 roundSecondary[4];  /* 0x054: CODEVAR_ROUND_SECONDARY */
    u8 roundLeader[4];      /* 0x064: CODEVAR_ROUND_LEADER */
    f32 scriptValues[30];   /* 0x068: 0x19C */
    u32 pausePort;          /* 0x0E0: CODEVAR_PAUSE_PORT */
    s8 rulesActive;         /* 0x0E4: CODEVAR_RULES_ACTIVE */
    u8 pad0E5[3];
    s32 rulesMode;          /* 0x0E8: CODEVAR_RULES_MODE */
    u32 timeLimit;          /* 0x0EC: CODEVAR_TIME_LIMIT, in ms (set in units of 5 minutes) */
    u32 secondaryGoal;      /* 0x0F0: CODEVAR_SECONDARY_GOAL */
    u32 scoreGoal;          /* 0x0F4: CODEVAR_SCORE_GOAL (set in thousands) */
    u32 roundGoal;          /* 0x0F8: CODEVAR_ROUND_GOAL */
    s8 playToWins;          /* 0x0FC: CODEVAR_PLAY_TO_WINS */
    u8 pad0FD[3];
    u32 opponents;          /* 0x100: CODEVAR_OPPONENTS (0x133) */
    u32 pickups;            /* 0x104: CODEVAR_PICKUPS (0x134) */
    s8 var136;              /* 0x108: 0x136 */
    s8 gameOver;            /* 0x109: CODEVAR_GAME_OVER */
    s8 progression;         /* 0x10A: CODEVAR_PROGRESSION */
    u8 pad10B[5];
    s8 jettisonItems;       /* 0x110: CODEVAR_JETTISON_ITEMS */
    s8 pausable;            /* 0x111: CODEVAR_PAUSABLE */
    u8 pad112[2];
    s32 card;               /* 0x114: 0x1F7: memory card slot, from 1 (device card + 0xA) */
    s32 saveFile;           /* 0x118: 0x1F8: save file on it, from 1 */
    s8 saveResult;          /* 0x11C: 0x1F9: last save succeeded */
    s8 loadResult;          /* 0x11D: 0x1FA: last load succeeded */
    u8 cardResult;          /* 0x11E: 0x1FD: result of the last format or delete */
    s8 overwritingFile;     /* 0x11F: 0x1FB: saveFile already holds a save */
    s8 blockReset;          /* 0x120: 0x1FE */
    u8 pad121[3];
    u32 levelStarCount;     /* 0x124: 0x1FC */
    u8 cheats[11];          /* 0x128: 0x6C, see GameSettings_IsCheatEnabled */
    u8 pad133;
} CodeVariables;            /* 0x134 */

#define CODE_VARS ((CodeVariables *)g_codeVariables)

/* Byte offsets of CodeVariables fields. GetCodeVariable / SetCodeVariable index
   g_codeVariables by these (indexing the fields themselves compiles differently).
   Per-player values are indexed by player slot 1-4, hence the "- 4" and "- 1" bases. */
#define CV_GARAGE_CAR       0x000
#define CV_WILD_CARD        0x010
#define CV_CONTROLLER_STATE 0x020
#define CV_GARAGE_CAR_BY_SLOT_9 0x020 /* [slot - 9] of this is garageCar[slot - 1] */
#define CV_ROUND_WINS       0x034
#define CV_ROUND_SCORE      0x044
#define CV_ROUND_SECONDARY  0x054
#define CV_ROUND_LEADER     0x064
#define CV_SCRIPT_VALUES    0x068
#define CV_CHEATS           0x128
#define CHEAT_10            10    /* also needed for cheats 1-3 and 4, see GameSettings_IsCheatEnabled */

/* The Hot Wheels game's save data (g_HotWheelsGameData, saved with each save file).
   The unlock tables are read and set through code variables 0x64-0x6A. */
typedef struct HotWheelsGameData {
    s8 cars[33];            /* 0x00: 0x64 cars unlocked */
    s8 levels[57];          /* 0x21: 0x65 levels unlocked (missions from 5, challenges from 0x27) */
    u8 pad5A[0x39];
    s8 extras[12];          /* 0x93: 0x66 */
    s8 cheats[11];          /* 0x9F: 0x6A cheats unlocked, [9] is also 0x69 */
    s8 unlocks68[5];        /* 0xAA: 0x68 */
    u8 padAF;
    u16 values[30];         /* 0xB0: 0xCA */
    s32 garageCar;          /* 0xEC: player 1's CODEVAR_GARAGE_CAR */
    s32 wildCard;           /* 0xF0: player 1's CODEVAR_WILDCARD */
} HotWheelsGameData;        /* 0xF4 */

/* The Dino Dig Rescue game's save data (g_DDRescueGameData). Besides the unlock tables it keeps
   a snapshot of the level in progress (GameSettings_GatherGameData / RestoreGameData). */
typedef struct DDRescueGameData {
    s8 cars[20];            /* 0x0000: 0x64 */
    s8 levels[10];          /* 0x0014: 0x65 */
    s8 cheats[11];          /* 0x001E: 0x6A, [9] is also 0x69 */
    s8 unlocks68[5];        /* 0x0029: 0x68 */
    u16 values[30];         /* 0x002E: 0xCA */
    u8 pad6A[2];
    u32 progression;        /* 0x006C: see StateProgressionManager_GetProgressionID */
    s32 progressionStep;    /* 0x0070 */
    s8 inLevel;             /* 0x0074: saved in the middle of a level (CODEVAR 0x1FE): the snapshot below is valid */
    u8 pad75[3];
    u8 playerStats[0x38];   /* 0x0078: the human player's scores and counts (Player 0x70-0xA7) */
    u8 triggerStates[500 * 4]; /* 0x00B0: Trigger_SaveActions */
    f32 timerTimes[50];     /* 0x0880: World.scriptObjects */
    u8 timerOwners[50][2];  /* 0x0948 */
    f32 counterValues[50];  /* 0x09AC: World.counters */
    u8 counterOwners[50][2]; /* 0x0A74 */
    u8 creaturesAvailable[200]; /* 0x0AD8: World.creatureTiles */
    u8 pickupStates[1000];  /* 0x0BA0: quadrant wild card pickups (ItemPlacement) */
    u8 objectStates[2000];  /* 0x0F88: quadrant objects (DestructiblePlacement) */
    u8 pathsEnabled[500];   /* 0x1758: World.paths */
    u8 placementModes[50];  /* 0x194C: World.placements */
    u8 pad197E[2];
    f32 placementPositions[50][3]; /* 0x1980 */
    f32 placementHealth[50]; /* 0x1BD8 */
    u8 placementHasCar[50]; /* 0x1CA0 */
    u8 pad1CD2[2];
    s32 garageCar;          /* 0x1CD4: player 1's CODEVAR_GARAGE_CAR */
    s32 wildCard;           /* 0x1CD8: player 1's CODEVAR_WILDCARD */
} DDRescueGameData;         /* 0x1CDC */

/* Byte offsets of the unlock tables: indexed accesses add the index to these
   (indexing the fields compiles differently). */
#define HWD_LEVELS      0x21
#define HWD_EXTRAS      0x93
#define HWD_CHEATS      0x9F
#define HWD_UNLOCKS68   0xAA
#define HWD_VALUES      0xB0
#define DDRD_LEVELS     0x14
#define DDRD_CHEATS     0x1E
#define DDRD_UNLOCKS68  0x29
#define DDRD_VALUES     0x2E

#define HW_DATA  ((HotWheelsGameData *)g_HotWheelsGameData)
#define DDR_DATA ((DDRescueGameData *)g_DDRescueGameData)
#define PLAYER_SAVED_STATS 0x70 /* the part of Player that DD Rescue saves */
u8 g_codeVariables[0x134];
u8 g_DDRescueGameData[7388];
u8 g_HWsavedGameData[0x8FC];
u8 g_HotWheelsGameData[0xF4];
u8 g_generalGameSettings[336];
typedef struct { s8 v; } CVs8;
typedef struct { u8 v; } CVu8;
typedef struct { u16 v; } CVu16;
typedef struct { u32 v; } CVu32;
typedef struct { s32 v; } CVs32;
typedef struct { f32 v; } CVf32;
extern s8 g_scriptPackNeedsLoad;
extern s32 g_gameScript;
extern u8 g_strMcpPack[4];
s32 PlayerManager_PlayerHumanCount(void);
extern f32 g_f32Hundred;
extern char g_strDefaultSaveFileName[];
s32 GameSettings_GetDefaultMemoryCardStatus(s32 *selectedSlot, s8 forceRefresh);
extern u8 g_codeVariables[];
void Trigger_RestoreActions(void *saved, u32 count);
void StateProgressionManager_GetProgressionID(u32 *id, u32 *state);
void Trigger_SaveActions(void *, s32);
extern s8 g_bRefreshMC;
extern s8 g_bRefreshMC_FileList;
extern s8 g_bRefreshMC_FileInfo;
extern s32 g_mcFileInfoStatus;
extern u32 g_mcFileInfoSlot;
extern u32 g_mcFileInfoSaveFile;
extern char g_szLevelDetailsText[];
extern char g_szLevelDetailsFormat[];
s32 GameSettings_GetMemoryCardStatus(s32 slot, s8 force);
BOOL FileManager_FormatDevice(s32);
extern s8 g_bValidFileName[8];
void SetPlayerControls(void);
void SetMusicGVol();
void SetSFXVol();
void SetSpeakerMode(u8);
void OSSetSoundMode(u8);
u32 FileStreaming_InitializeDataPack(u32, s32, s8);
s32 DataPack_GetScript();
u32 FileManager_GetDeviceStatus();
void *memset(void *, int, unsigned long);
s32 FileStreaming_LoadDataPack(void *, s32, s32, s32);
s32 StateManager_CurrState(void);

/* Compiler settings these functions were built with. */
#pragma optimization_level 3
#pragma use_lmw_stmw on

void GameSettings_ResetGame(void);
void GameSettings_ResetPlayerVehicleItem(void);
void GameSettings_SetDefaultControllerState();
void GameSettings_ResetControllerConfig();
s32 OSGetSoundMode(void);
/* Resets all game settings to defaults: code variables, general settings
   (sound mode, volumes, controller configs), then the per-game save data
   for the current game type (0 = Hot Wheels, 1 = Dino Dig Rescue). */
void GameSetting_Init(void) {
    HotWheelsGameData *hwData;
    u32 port;

    g_bGameSettingsInitialized = 1;
    memset(g_codeVariables, 0, sizeof(CodeVariables));
    CODE_VARS->card = 1;
    GameSettings_SetDefaultControllerState();
    GameSettings_ResetPlayerVehicleItem();
    GameSettings_ResetGame();
    memset(g_generalGameSettings, 0, 0x150);
    SETTINGS->difficulty = 0;
    SETTINGS->soundMode = OSGetSoundMode();
    SETTINGS->audio.musicVolume = 100;
    SETTINGS->audio.sfxVolume = 100;
    for (port = 1; port <= 4; port++) {
        GameSettings_ResetControllerConfig(port);
        SETTINGS->ctl[port - 1].rumble = 1;
    }

    switch (GameSettings_GetGameType()) {
    case 0:
        ((GameInfoEntry *)g_gameInfo)[0].id = 0x8F0;
        ((GameInfoEntry *)g_gameInfo)[0].size = 0xF4;
        g_pGameData = g_HotWheelsGameData;
        g_pSavedGameData = g_HWsavedGameData;
        memset(g_HotWheelsGameData, 0, sizeof(HotWheelsGameData));
        hwData = HW_DATA;
        hwData->cars[3] = 1;
        hwData->cars[4] = 1;
        hwData->cars[5] = 1;
        hwData->extras[0] = 1;
        hwData->extras[1] = 1;
        hwData->extras[2] = 1;
        hwData->levels[0] = 1;
        hwData->levels[5] = 1;
        hwData->levels[0x13] = 1;
        hwData->levels[0x14] = 1;
        hwData->levels[0x15] = 1;
        hwData->levels[0x16] = 1;
        hwData->levels[0x1D] = 1;
        hwData->levels[0x1E] = 1;
        hwData->levels[0x1F] = 1;
        hwData->levels[0x20] = 1;
        hwData->levels[0x27] = 1;
        hwData->unlocks68[0] = 1;
        hwData->unlocks68[1] = 1;
        hwData->unlocks68[4] = 1;
        break;
    case 1:
        ((GameInfoEntry *)g_gameInfo)[1].id = 0xE830;
        ((GameInfoEntry *)g_gameInfo)[1].size = 0x1CDC;
        g_pGameData = g_DDRescueGameData;
        g_pSavedGameData = g_DDRsavedGameData;
        memset(g_DDRescueGameData, 0, sizeof(DDRescueGameData));
        DDR_DATA->cars[0] = 1;
        DDR_DATA->levels[0] = 1;
        GameSettings_SetCodeVariable(0x6A, CHEAT_10, 1);
        GameSettings_SetCodeVariable(0x6B, CHEAT_10, 1);
        break;
    }
}
/* Resets the game-rules part of the code variables to new-game defaults. */
void GameSettings_ResetGame(void) {
    CODE_VARS->round = 1;
    CODE_VARS->roundWins[0] = 0;
    CODE_VARS->roundScore[0] = 0;
    CODE_VARS->roundSecondary[0] = 0;
    CODE_VARS->roundLeader[0] = 0;
    CODE_VARS->roundWins[1] = 0;
    CODE_VARS->roundScore[1] = 0;
    CODE_VARS->roundSecondary[1] = 0;
    CODE_VARS->roundLeader[1] = 0;
    CODE_VARS->roundWins[2] = 0;
    CODE_VARS->roundScore[2] = 0;
    CODE_VARS->roundSecondary[2] = 0;
    CODE_VARS->roundLeader[2] = 0;
    CODE_VARS->roundWins[3] = 0;
    CODE_VARS->roundScore[3] = 0;
    CODE_VARS->roundSecondary[3] = 0;
    CODE_VARS->roundLeader[3] = 0;
    CODE_VARS->rulesActive = 0;
    CODE_VARS->rulesMode = 0;
    CODE_VARS->timeLimit = 0x493E0;
    CODE_VARS->secondaryGoal = 0xA;
    CODE_VARS->scoreGoal = 0x3E8;
    CODE_VARS->roundGoal = 3;
    CODE_VARS->playToWins = 0;
    CODE_VARS->opponents = 3;
    CODE_VARS->pickups = 1;
    CODE_VARS->var136 = 1;
    CODE_VARS->pausable = 1;
}

/* Resets the four controller-state settings (code variables 1-4) to 1. */
void GameSettings_SetDefaultControllerState(void) {
    u32 *controllerState = CODE_VARS->controllerState;
    controllerState[0] = 1;
    controllerState[1] = 1;
    controllerState[2] = 1;
    controllerState[3] = 1;
}

/* Resets all 8 player vehicle-item slots in the code variables to -1 (none). */
void GameSettings_ResetPlayerVehicleItem(void) {
    s32 *slots = CODE_VARS->garageCar;
    slots[0] = -1;
    slots[4] = -1;
    slots[1] = -1;
    slots[5] = -1;
    slots[2] = -1;
    slots[6] = -1;
    slots[3] = -1;
    slots[7] = -1;
}

/* Returns the game type byte (offset 1) of the MCP game settings, or 0 if they aren't available. */
s32 GameSettings_GetGameType(void) {
    u8 *mcp;

    mcp = (u8 *)GameSettings_GetMCP();
    if (mcp != 0) {
        return mcp[1];
    }
    return 0;
}

#pragma dont_inline on
/* Returns the game script from the MCP data pack, loading the pack on first use (0 if it fails to load). */
MCP *GameSettings_GetMCP(void) {
    u32 dataPack;

    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        dataPack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (dataPack == 0) {
            return NULL;
        }
        g_gameScript = DataPack_GetScript(dataPack, 0);
    }
    return (MCP *)g_gameScript;
}

void GameSettings_ResetControllerConfig(s32 controllerIndex) {
    MCP *mcp;
    ControllerSettings *controllerSettings;
    u32 packIndex;

    // Load the game script pack if needed, then restore this controller's config from it.
    if (g_scriptPackNeedsLoad) {
        g_scriptPackNeedsLoad = 0;
        packIndex = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (packIndex == 0) {
            mcp = NULL;
            goto done;
        }
        g_gameScript = (s32)DataPack_GetScript(packIndex, 0);
    }
    mcp = (MCP *)g_gameScript;
done:
    controllerSettings = (ControllerSettings *)GameSettings_GetControllerSettings(controllerIndex);
    if (mcp == NULL || mcp->numControlProfiles == 0) {
        memset(controllerSettings->keys, 0, sizeof(controllerSettings->keys));
    } else {
        memcpy(controllerSettings->keys, (**mcp->controlProfiles)->defaultKeys, 0x10);
    }
}

extern u8 g_bBlockReset;
void GameSettings_ApplyDefaultGameData();
void GameSettings_DetermineIfOverwritingFile();
/* called with the same extra int argument as in CarA.c */
void Input_SetForceFeedback(s32 port, s32 unused, f32 duration, f32 scale);
/* Script hook: sets game-setting / code variable `variable` (index `index`) to `value`.
   Writes into the per-game save data (Hot Wheels or DD Rescue, chosen by the loaded script's
   game id), the general settings, or the shared code-variable block. */
void GameSettings_SetCodeVariable(s32 variable, s32 indexIn, s32 valueIn) {
    s32 port;
    u32 index = indexIn;
    u32 value = valueIn;
    void *script;
    s32 gameId;
    u32 pack;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            script = NULL;
            goto done;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    script = (void *)g_gameScript;
done:
    if (script) {
        gameId = ((u8 *)script)[1];
    } else {
        gameId = 0;
    }
    if ((s8)g_bGameSettingsInitialized == 0) {
        GameSetting_Init();
    }

    switch (variable) {
    case 0x64:
        switch (gameId) {
        case 0:
            if (index < 0x21) {
                HW_DATA->cars[index] = (value != 0);
            }
            break;
        case 1:
            if (index < 0x14) {
                DDR_DATA->cars[index] = (value != 0);
            }
            break;
        }
        break;
    case 0x65:
        switch (gameId) {
        case 0:
            if (index < 0x39) {
                g_HotWheelsGameData[index + HWD_LEVELS] = (value != 0);
            }
            break;
        case 1:
            if (index < 0xA) {
                g_DDRescueGameData[index + DDRD_LEVELS] = (value != 0);
            }
            break;
        }
        break;
    case 0x66:
        switch (gameId) {
        case 0:
            if (index < 0xC) {
                g_HotWheelsGameData[index + HWD_EXTRAS] = (value != 0);
            }
            break;
        }
        break;
    case 0x68:
        switch (gameId) {
        case 0:
            if (index < 5) {
                g_HotWheelsGameData[index + HWD_UNLOCKS68] = (value != 0);
            }
            break;
        case 1:
            if (index < 5) {
                g_DDRescueGameData[index + DDRD_UNLOCKS68] = (value != 0);
            }
            break;
        }
        break;
    case 0x69:
        switch (gameId) {
        case 0:
            HW_DATA->cheats[9] = (value != 0);
            break;
        case 1:
            DDR_DATA->cheats[9] = (value != 0);
            break;
        }
        break;
    case 0x6A:
        switch (gameId) {
        case 0:
            if (index < 0xB) {
                g_HotWheelsGameData[index + HWD_CHEATS] = (value != 0);
            }
            break;
        case 1:
            if (index < 0xB) {
                g_DDRescueGameData[index + DDRD_CHEATS] = (value != 0);
            }
            break;
        }
        break;
    case 0x6B:
        if (index < 0xB) {
            g_codeVariables[index + CV_CHEATS] = (value != 0);
        }
        break;
    case 0x6C:
        if (index < 0xB) {
            g_codeVariables[index + CV_CHEATS] = value;
        }
        break;
    case 0xC8:
        SETTINGS->difficulty = value;
        break;
    case 0xC9:
        if (index >= 1 && index <= 0xA) {
            ((CVu32 *)(g_codeVariables + CV_CONTROLLER_STATE))[index - 1].v = value;
        }
        break;
    case 0xCA:
        switch (gameId) {
        case 0:
            if (index < 0x1E) {
                ((CVu16 *)(g_HotWheelsGameData + HWD_VALUES))[index].v = value;
            }
            break;
        case 1:
            if (index < 0x1E) {
                ((CVu16 *)(g_DDRescueGameData + DDRD_VALUES))[index].v = value;
            }
            break;
        }
        break;
    case 0xCB:
        ((CVu32 *)(g_codeVariables + CV_GARAGE_CAR + 4))[index - 2].v = value;
        if (index - 1 == 0) {
            switch (gameId) {
            case 0:
                HW_DATA->garageCar = value;
                break;
            case 1:
                DDR_DATA->garageCar = value;
                break;
            }
        }
        break;
    case 0xCC:
        ((CVu32 *)(g_codeVariables + CV_WILD_CARD))[index - 1].v = value;
        if (index - 1 == 0) {
            switch (gameId) {
            case 0:
                HW_DATA->wildCard = value;
                break;
            case 1:
                DDR_DATA->wildCard = value;
                break;
            }
        }
        break;
    case 0xCE:
        if (index <= 4) {
            ((ControllerSettings *)(g_generalGameSettings + SETTINGS_CONTROLLERS))[index - 1].controlProfile = value;
            GameSettings_ApplyDefaultGameData();
        }
        break;
    case 0xD1:
        if (index <= 4) {
            ((ControllerSettings *)(g_generalGameSettings + SETTINGS_CONTROLLERS))[index - 1].rumble = value;
            GameSettings_ApplyDefaultGameData();
            if (value != 0) {
                port = index - 1;
                Input_SetForceFeedbackActive(port, 1);
                Input_SetForceFeedback(port, 0, 1.0f, 5.0f);
            }
        }
        break;
    case 0xCF:
        if (value > 0x64) {
            value = 0x64;
        }
        SETTINGS->audio.musicVolume = value;
        GameSettings_ApplyDefaultGameData();
        break;
    case 0xD0:
        if (value > 0x64) {
            value = 0x64;
        }
        SETTINGS->audio.sfxVolume = value;
        GameSettings_ApplyDefaultGameData();
        break;
    case 0xD6:
        if (value > 0x64) {
            value = 0x64;
        }
        SETTINGS->soundMode = value;
        GameSettings_ApplyDefaultGameData();
        break;
    case 0xD5:
        CODE_VARS->pausePort = value;
        break;
    case 0x12C:
        CODE_VARS->rulesActive = (value != 0);
        break;
    case 0x12D:
        CODE_VARS->rulesMode = value;
        break;
    case 0x12E:
        CODE_VARS->timeLimit = value * 0x493E0;
        break;
    case 0x12F:
        CODE_VARS->secondaryGoal = value;
        break;
    case 0x130:
        CODE_VARS->scoreGoal = value * 0x3E8;
        break;
    case 0x131:
        CODE_VARS->roundGoal = value;
        break;
    case 0x132:
        CODE_VARS->playToWins = (value != 0);
        break;
    case 0x133:
        CODE_VARS->opponents = value;
        break;
    case 0x134:
        CODE_VARS->pickups = value;
        break;
    case 0x136:
        CODE_VARS->var136 = (value != 0);
        break;
    case 0x190:
        CODE_VARS->round = value;
        break;
    case 0x191:
        if (index <= 4) {
            ((CVu32 *)(g_codeVariables + CV_ROUND_WINS - 4))[index].v = value;
        }
        break;
    case 0x192:
        if (index <= 4) {
            ((CVu32 *)(g_codeVariables + CV_ROUND_SCORE - 4))[index].v = value;
        }
        break;
    case 0x193:
        if (index <= 4) {
            ((CVu32 *)(g_codeVariables + CV_ROUND_SECONDARY - 4))[index].v = value;
        }
        break;
    case 0x194:
        if (index <= 4) {
            g_codeVariables[index + (CV_ROUND_LEADER - 1)] = (value != 0);
        }
        break;
    case 0x197:
        CODE_VARS->gameOver = (value != 0);
        break;
    case 0x135:
        CODE_VARS->jettisonItems = (value != 0);
        break;
    case 0x198:
        CODE_VARS->progression = (value != 0);
        break;
    case 0x1F7:
        CODE_VARS->card = value;
        break;
    case 0x1F8:
        CODE_VARS->saveFile = value;
        GameSettings_DetermineIfOverwritingFile(g_codeVariables);
        break;
    case 0x1FE: {
        u8 temp = (value != 0);
        CODE_VARS->blockReset = temp;
        g_bBlockReset = temp;
        break;
    }
    case 0x19B:
        CODE_VARS->pausable = (value != 0);
        break;
    case 0x19C:
        if (index < 0x1E) {
            ((CVf32 *)(g_codeVariables + CV_SCRIPT_VALUES))[index].v = (f32)value;
        }
        break;
    }
}
/* the game-type script (pack 3), loaded on first use */
static inline u8 *GameSettings_GetGameScript(void) {
    u32 pack;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            return NULL;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    return (u8 *)g_gameScript;
}
/* 0 = Hot Wheels progression, 1 = DD Rescue */
static inline s32 GameSettings_GetGameMode(void) {
    u8 *script = GameSettings_GetGameScript();
    if (script != NULL) {
        return script[1];
    }
    return 0;
}
#pragma push
#pragma dont_inline off
/* Script-facing lookup of a game "code variable": varId selects the setting (unlock tables,
 * cheats, controller/player info, memory card status, ...) and index picks the element where
 * the variable is an array. Returns 0 for unknown ids or out-of-range indices. */
u32 GameSettings_GetCodeVariable(s32 varId, s32 indexIn) {
    s32 cardStatusA;
    s32 cardStatusB;
    u32 index = indexIn;
    s32 gameType;
    u8 *script;
    s32 cnt;

    script = GameSettings_GetGameScript();
    if (script != NULL) {
        gameType = script[1];
    } else {
        gameType = 0;
    }
    if ((s8)g_bGameSettingsInitialized == 0) {
        GameSetting_Init();
    }

    switch (varId) {
    case 0x64:
        if (GameSettings_IsCheatEnabled(1)) {
            return 1;
        }
        switch (gameType) {
        case 0:
            if (index < 0x21) {
                return HW_DATA->cars[index];
            }
            break;
        case 1:
            if (index < 0x14) {
                return DDR_DATA->cars[index];
            }
            break;
        }
        break;
    case 0x65:
        if (GameSettings_IsCheatEnabled(3)) {
            return 1;
        }
        switch (gameType) {
        case 0:
            if (index < 0x39) {
                return ((CVs8 *)(g_HotWheelsGameData + HWD_LEVELS))[index].v;
            }
            break;
        case 1:
            if (index < 0xA) {
                return ((CVs8 *)(g_DDRescueGameData + DDRD_LEVELS))[index].v;
            }
            break;
        }
        break;
    case 0x66:
        if (GameSettings_IsCheatEnabled(2)) {
            return 1;
        }
        switch (gameType) {
        case 0:
            if (index < 0xC) {
                return ((CVs8 *)(g_HotWheelsGameData + HWD_EXTRAS))[index].v;
            }
            break;
        }
        break;
    case 0x68:
        if (GameSettings_IsCheatEnabled(4)) {
            return 1;
        }
        switch (gameType) {
        case 0:
            if (index < 5) {
                return ((CVs8 *)(g_HotWheelsGameData + HWD_UNLOCKS68))[index].v;
            }
            break;
        case 1:
            if (index < 5) {
                return ((CVs8 *)(g_DDRescueGameData + DDRD_UNLOCKS68))[index].v;
            }
            break;
        }
        break;
    case 0x69:
        return (s8)GameSettings_IsCheatEnabled(9);
    case 0x6A:
        switch (gameType) {
        case 0:
            return ((CVs8 *)(g_HotWheelsGameData + HWD_CHEATS))[index].v != 0 || HW_DATA->cheats[CHEAT_10] != 0;
        case 1:
            return ((CVs8 *)(g_DDRescueGameData + DDRD_CHEATS))[index].v != 0 || DDR_DATA->cheats[CHEAT_10] != 0;
        }
        break;
    case 0x6B:
        return (s8)GameSettings_IsCheatEnabled(index);
    case 0x6C:
        return ((CVu8 *)(g_codeVariables + CV_CHEATS))[index].v;
    case 0xC8:
        return SETTINGS->difficulty;
    case 0xC9:
        if (Input_GetContollersPluggedIn() & (1 << (index - 1))) {
            return ((CVu32 *)(g_codeVariables + CV_CONTROLLER_STATE))[index - 1].v;
        }
        ((CVs32 *)(g_codeVariables + CV_GARAGE_CAR_BY_SLOT_9))[index - 9].v = -1;
        ((CVu32 *)(g_codeVariables + CV_CONTROLLER_STATE - 4))[index].v = 1;
        return 0;
    case 0xCA:
        switch (gameType) {
        case 0:
            if (index < 0x1E) {
                return ((CVu16 *)(g_HotWheelsGameData + HWD_VALUES))[index].v;
            }
            break;
        case 1:
            if (index < 0x1E) {
                return ((CVu16 *)(g_DDRescueGameData + DDRD_VALUES))[index].v;
            }
            break;
        }
        break;
    case 0xCB:
        if (StateManager_CurrState() == 5) {
            u32 i;
            u8 count = PlayerManager_PlayerCount();
            Player *player;
            for (i = 0; i < count; i++) {
                player = PlayerManager_GetPlayerByIndex(i);
                if (player->playerNumber == index && player->placement != NULL) {
                    return player->placement->vehicleIndex;
                }
            }
        }
        if (index == 1 && CODE_VARS->rulesMode == 0) {
            switch (gameType) {
            case 0:
                return HW_DATA->garageCar;
            case 1:
                return DDR_DATA->garageCar;
            }
            break;
        }
        return ((CVu32 *)(g_codeVariables + CV_GARAGE_CAR_BY_SLOT_9))[index - 9].v;
    case 0xCC:
        return ((CVu32 *)(g_codeVariables + CV_WILD_CARD))[index - 1].v;
    case 0xCD: {
        u32 n = 0;
        u32 i;
        s32 *q;
        for (i = 0, q = CODE_VARS->garageCar; i < 4; i++, q++) {
            if (*q != -1) {
                n++;
            }
        }
        return n;
    }
    case 0xCE:
        if (index <= 4) {
            return ((ControllerSettings *)(g_generalGameSettings + SETTINGS_CONTROLLERS))[index - 1].controlProfile;
        }
        return 0;
    case 0xD1:
        if (index <= 4) {
            return ((ControllerSettings *)(g_generalGameSettings + SETTINGS_CONTROLLERS))[index - 1].rumble;
        }
        return 0;
    case 0xD2:
        if (index <= 4) {
            return ((CVs32 *)(g_codeVariables + CV_GARAGE_CAR_BY_SLOT_9))[index - 9].v != -1;
        }
        return 0;
    case 0xCF:
        return SETTINGS->audio.musicVolume;
    case 0xD0:
        return SETTINGS->audio.sfxVolume;
    case 0xD6:
        return SETTINGS->soundMode;
    case 0xD3: {
        s32 mask = Input_GetContollersPluggedIn();
        u32 n = 0;
        u32 i;
        for (i = 0; i < 4; i++) {
            if ((1 << i) & mask) {
                n++;
            }
        }
        return n;
    }
    case 0xD4: {
        s32 mask = Input_GetContollersPluggedIn();
        u32 i;
        u8 count = PlayerManager_PlayerHumanCount();
        u32 port;
        for (i = 0; i < count; i++) {
            port = ((Player *)PlayerManager_GetHumanPlayerByIndex(i))->inputPort;
            if (!(mask & (1 << port))) {
                return port + 1;
            }
        }
        return 0;
    }
    case 0x19A: {
        u32 n;
        u32 i;
        u32 off;
        World *w = *(World **)g_worldData;
        if (w != NULL) {
            n = 0;
            for (i = 0, off = 0; i < w->numObjectives; i++, off += (s32)sizeof(WorldObjectiveRef)) {
                if (((WorldObjectiveRef *)((u8 *)w->objectives + off))->objective->kind == WORLD_OBJECTIVE_KIND) {
                    n++;
                }
            }
            return n;
        }
        break;
    }
    case 0xD5:
        return CODE_VARS->pausePort;
    case 0x12C:
        return CODE_VARS->rulesActive;
    case 0x12D:
        return CODE_VARS->rulesMode;
    case 0x12E:
        return CODE_VARS->timeLimit;
    case 0x12F:
        return CODE_VARS->secondaryGoal;
    case 0x130:
        return CODE_VARS->scoreGoal;
    case 0x131:
        return CODE_VARS->roundGoal;
    case 0x132:
        return CODE_VARS->playToWins;
    case 0x133:
        return CODE_VARS->opponents;
    case 0x134:
        return CODE_VARS->pickups;
    case 0x136:
        return CODE_VARS->var136;
    case 0x135:
        return CODE_VARS->jettisonItems;
    case 0x190:
        return CODE_VARS->round;
    case 0x191:
        if (index <= 4) {
            return ((CVu32 *)(g_codeVariables + CV_ROUND_WINS - 4))[index].v;
        }
        break;
    case 0x192:
        if (index <= 4) {
            return ((CVu32 *)(g_codeVariables + CV_ROUND_SCORE - 4))[index].v;
        }
        break;
    case 0x193:
        if (index <= 4) {
            return ((CVu32 *)(g_codeVariables + CV_ROUND_SECONDARY - 4))[index].v;
        }
        break;
    case 0x194:
        if (index <= 4) {
            return ((CVs8 *)(g_codeVariables + CV_ROUND_LEADER))[index - 1].v;
        }
        break;
    case 0x195:
        switch (gameType) {
        case 0:
            if (GameSettings_IsCheatEnabled(3)) {
                return 0xD;
            }
            for (cnt = 0x12; cnt >= 5; cnt--) {
                if (((CVs8 *)g_HotWheelsGameData)[cnt + HWD_LEVELS].v != 0) {
                    return cnt - 5;
                }
            }
            break;
        }
        break;
    case 0x199:
        switch (gameType) {
        case 0:
            if (GameSettings_IsCheatEnabled(3)) {
                return 0x11;
            }
            for (cnt = 0x38; cnt >= 0x27; cnt--) {
                if (((CVs8 *)g_HotWheelsGameData)[cnt + HWD_LEVELS].v != 0) {
                    return cnt - 0x27;
                }
            }
            break;
        case 1:
            break;
        }
        break;
    case 0x196: {
        Player *player;
        u32 i;
        u8 count = PlayerManager_PlayerCount();
        for (i = 0; i < count; i++) {
            player = PlayerManager_GetPlayerByIndex(i);
            if (player->playerNumber == index) {
                if (Player_IsHuman(player)) {
                    return player->playerNumber;
                }
                return 5;
            }
        }
        return 0;
    }
    case 0x197:
        return CODE_VARS->gameOver;
    case 0x198:
        return CODE_VARS->progression;
    case 0x1F4:
        return GameSettings_GetDefaultMemoryCardStatus(&cardStatusA, 0);
    case 0x1F5:
        GameSettings_GetDefaultMemoryCardStatus(&cardStatusB, 0);
        return cardStatusB;
    case 0x1F6:
        return GameSettings_GetMemoryCardStatus(index, 0);
    case 0x1F7:
        return CODE_VARS->card;
    case 0x1F8:
        return CODE_VARS->saveFile;
    case 0x1F9:
        return CODE_VARS->saveResult;
    case 0x1FA:
        return CODE_VARS->loadResult;
    case 0x1FB:
        return CODE_VARS->overwritingFile;
    case 0x1FC:
        return CODE_VARS->levelStarCount;
    case 0x1FD:
        return *(s8 *)&CODE_VARS->cardResult;
    case 0x1FE:
        return CODE_VARS->blockReset;
    case 0x258:
        return 2;
    case 0x259:
        return 1;
    case 0x19B:
        return CODE_VARS->pausable;
    case 0x19C:
        if (index < 0x1E) {
            return ((CVf32 *)(g_codeVariables + CV_SCRIPT_VALUES))[index].v;
        }
        break;
    }
    return 0;
}
#pragma pop
/* Loads the GBA connection script on first use; when the script's mode byte is 0, sets the three GameBoy-connected game flags to 1. */
void GameSettings_GameBoyConnected(void) {
    u8 *script;
    s32 mode;
    u32 pack;

    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            script = 0;
            goto check;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    script = (u8 *)g_gameScript;
check:
    if (script != 0) {
        mode = script[1];
    } else {
        mode = 0;
    }
    switch (mode) {
    case 0:
        HW_DATA->cars[0] = 1;
        HW_DATA->cars[1] = 1;
        HW_DATA->cars[2] = 1;
        break;
    case 1:
        break;
    }
}

/* Returns the difficulty setting, the first word of the general game settings. */
s32 GameSettings_GetDifficulty(void) {
    return SETTINGS->difficulty;
}

/* Returns the number of human players in the game. */
u32 GameSettings_GetNumOfPlayers(void) {
    return (u8)PlayerManager_PlayerHumanCount();
}
/* Returns whether cheat `id` is active in the current game's save data.
   id 9 means "any cheat other than 9 is enabled" (cheat 9 itself excluded). */
s8 GameSettings_IsCheatEnabled(s32 id) {
    u8 *cheat;
    void *script;
    u32 i;
    s32 gameType;
    u32 pack;
    s32 enabled;
    u8 *cheatFlags;

    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            script = NULL;
            goto done;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    script = (void *)g_gameScript;
done:
    if (script != NULL) {
        gameType = *((u8 *)script + 1);
    } else {
        gameType = 0;
    }
    switch (gameType) {
    case 0:
        cheatFlags = (u8 *)HW_DATA->cheats;
        break;
    case 1:
        cheatFlags = (u8 *)DDR_DATA->cheats;
        break;
    }

    if (id == 9) {
        for (i = 0, cheat = cheatFlags; i < 11; i++, cheat++) {
            if (i != 9 && (s8)*cheat != 0) {
                return 1;
            }
        }
        if (i == 11) return 0;
    }

    if (((u32)(id - 1) <= 2 || id == 4) && (s8)cheatFlags[0xA] != 0 && CODE_VARS->cheats[CHEAT_10] != 0) {
        return 1;
    }

    enabled = 0;
    if (((s8)cheatFlags[0xA] != 0 || cheatFlags != NULL) && g_codeVariables[id + CV_CHEATS] != 0) {
        enabled = 1;
    }
    return (s8)enabled;
}

/* Returns the settings block of the given player's controller (1-based; 0x12 bytes each, starting at offset 8). */
u8 *GameSettings_GetControllerSettings(s32 playerNum) {
    return (u8 *)&SETTINGS->ctl[playerNum - 1];
}
/* Fills out_info (7 words) from the game-info table entry selected by the loaded game script, or from built-in defaults if no script is available. */
void GameSettings_GetGameInfo(s32 *out_info) {
    extern u8 g_gameInfo[];
    u8 *defaults;
    u8 *script;
    u32 pack;

    defaults = (u8 *)"Hot Wheels(TM)   Velocity X";
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            script = 0;
            goto have_script;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    script = (u8 *)g_gameScript;
have_script:
    if (script != 0) {
        out_info[0] = (s32)((GameInfoEntry *)g_gameInfo)[script[1]].appInfo[0];
        out_info[1] = (s32)((GameInfoEntry *)g_gameInfo)[script[1]].appInfo[1];
        out_info[2] = (s32)((GameInfoEntry *)g_gameInfo)[script[1]].appInfo[2];
        out_info[3] = (s32)((GameInfoEntry *)g_gameInfo)[script[1]].name;
        out_info[4] = (s32)((GameInfoEntry *)g_gameInfo)[script[1]].appInfo4;
        out_info[5] = ((GameInfoEntry *)g_gameInfo)[script[1]].id;
        out_info[6] = ((GameInfoEntry *)g_gameInfo)[script[1]].size;
    } else {
        out_info[0] = (s32)(defaults + 0x5C);
        out_info[1] = (s32)(defaults + 0x40);
        out_info[2] = (s32)(defaults + 0x70);
        out_info[3] = (s32)(defaults + 0x7C);
        out_info[4] = (s32)"mm.ico";
        out_info[5] = 0;
        out_info[6] = 0;
    }
}
/* Returns a pointer to the audio settings block inside the general game settings. */
AudioSettings *GameSettings_GetAudioSettings(void) {
    return &SETTINGS->audio;
}

/* Applies the saved general game settings to the controls, music and sound volumes, and speaker mode. */
void GameSettings_ApplyDefaultGameData(void) {
    SetPlayerControls();
    SetMusicGVol((u32)((f32)(SETTINGS->audio.musicVolume * 0x7FFF) / g_f32Hundred));
    SetSFXVol((u32)((f32)(SETTINGS->audio.sfxVolume * 0x7FFF) / g_f32Hundred));
    SetSpeakerMode(SETTINGS->soundMode);
    OSSetSoundMode(SETTINGS->soundMode);
}

/* Reads the saved progression values of the current game's data into the two out parameters.
   Loads the game script pack on first use; script[1] selects which game's data is used. */
void GameSettings_GetLoadedProgression(s32 *out_progress_a, s32 *out_progress_b) {
    u32 pack;
    u8 *script;
    s32 game;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) { script = 0; goto have_script; }
        g_gameScript = (s32)DataPack_GetScript(pack, 0);
    }
    script = (u8 *)g_gameScript;
have_script:
    if (script != 0) game = script[1];
    else game = 0;
    switch (game) {
    case 0: *out_progress_a = 0; *out_progress_b = 0; break;
    case 1:
        *out_progress_a = DDR_DATA->progression;
        *out_progress_b = DDR_DATA->progressionStep;
        GameSettings_SetCodeVariable(CODEVAR_GARAGE_CAR, 1, DDR_DATA->garageCar);
        break;
    }
}
extern u8 g_DDRescueGameData[];
void GameSettings_RestorePlayerStats(void) {
    // Restores the saved rescue-mode player stats when the script requests it.
    u8 *script;
    s32 gameType;
    u32 dataPack;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        dataPack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (dataPack == 0) {
            script = 0;
            goto check;
        }
        g_gameScript = DataPack_GetScript(dataPack, 0);
    }
    script = (u8 *)g_gameScript;
check:
    if (script != 0) gameType = script[1];
    else gameType = 0;
    switch (gameType) {
    case 0:
        break;
    case 1:
        if (DDR_DATA->inLevel != 0 && (u8)PlayerManager_PlayerHumanCount() == 1) {
            u8 *player = (u8 *)PlayerManager_GetHumanPlayerByIndex(0);
            memcpy(player + PLAYER_SAVED_STATS, DDR_DATA->playerStats, 0x38);
        }
        break;
    }
}

/* Snapshots the current game state (progression, player data, triggers, world objects and
   cars) into g_DDRescueGameData when the loaded script requests it, then clears the request. */
void GameSettings_GatherGameData(void) {
    PlayerCar *car;
    unsigned long checkpointCount;
    s32 scriptKind;
    World *world;
    u32 i;
    u32 j;
    u32 waypointCount;
    QuadPack *obj;
    VehiclePlacement *placement;
    u8 *script;
    u32 pack;

    checkpointCount = 0;
    waypointCount = 0;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (!pack) {
            script = NULL;
            goto got;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    script = (u8 *)g_gameScript;
got:
    if (script != NULL) {
        scriptKind = script[1];
    } else {
        scriptKind = 0;
    }
    switch (scriptKind) {
    case 0:
        break;
    case 1:
        StateProgressionManager_GetProgressionID(&DDR_DATA->progression, (u32 *)&DDR_DATA->progressionStep);
        DDR_DATA->inLevel = CODE_VARS->blockReset;
        if (DDR_DATA->inLevel == 0) {
            DDR_DATA->progressionStep++;
            break;
        }
        if ((u8)PlayerManager_PlayerHumanCount() == 1) {
            u8 *player = (u8 *)PlayerManager_GetHumanPlayerByIndex(0);
            memcpy(DDR_DATA->playerStats, player + PLAYER_SAVED_STATS, 0x38);
        }
        Trigger_SaveActions(DDR_DATA->triggerStates, 500);
        for (i = 0; i < g_worldData[0]->numScriptObjects && i < 50; i++) {
            world = g_worldData[0];
            DDR_DATA->timerTimes[i] = world->scriptObjects[i]->time;
            DDR_DATA->timerOwners[i][0] = world->scriptObjects[i]->owner[0];
            DDR_DATA->timerOwners[i][1] = world->scriptObjects[i]->owner[1];
        }
        for (i = 0; i < g_worldData[0]->numCounters && i < 50; i++) {
            world = g_worldData[0];
            DDR_DATA->counterValues[i] = world->counters[i]->value;
            if (world->counters[i]->owner != NULL) {
                DDR_DATA->counterOwners[i][0] = world->counters[i]->owner[0];
                DDR_DATA->counterOwners[i][1] = world->counters[i]->owner[1];
            }
        }
        for (i = 0; i < g_worldData[0]->numCreatureTiles && i < 200; i++) {
            DDR_DATA->creaturesAvailable[i] = g_worldData[0]->creatureTiles[i].available;
        }
        {
        World **worldSlot = g_worldData;
        for (i = 0; i < (*worldSlot)->numEntities; i++) {
            world = *worldSlot;
            obj = &world->entities[i];
            for (j = 0; j < obj->objects->numItems && checkpointCount < 1000; j++) {
                DDR_DATA->pickupStates[checkpointCount++] = obj->objects->items[j].actionMode;
            }
            for (j = 0; j < obj->objects->numDestructibles && waypointCount < 2000; j++) {
                DDR_DATA->objectStates[waypointCount++] = obj->objects->destructibles[j].mode;
            }
        }
        world = *worldSlot;
        for (i = 0; i < world->numPaths && i < 500; i++) {
            DDR_DATA->pathsEnabled[i] = world->paths[i].enabled;
        }
        }
        world = g_worldData[0];
        for (i = 0; i < world->numPlacements && i < 50; i++) {
            DDR_DATA->placementModes[i] = world->placements[i].mode;
            placement = &world->placements[i];
            car = placement->car;
            if (car != NULL) {
                DDR_DATA->placementPositions[i][0] = car->position[0];
                DDR_DATA->placementPositions[i][1] = car->position[1];
                DDR_DATA->placementPositions[i][2] = car->position[2];
                DDR_DATA->placementHealth[i] = (f32)car->health / (f32)car->config->stats->maxHealth;
                DDR_DATA->placementHasCar[i] = 1;
            } else {
                DDR_DATA->placementPositions[i][0] = placement->position[0];
                DDR_DATA->placementPositions[i][1] = world->placements[i].position[1];
                DDR_DATA->placementPositions[i][2] = world->placements[i].position[2];
                DDR_DATA->placementHealth[i] = world->placements[i].health;
                DDR_DATA->placementHasCar[i] = 0;
            }
        }
        DDR_DATA->wildCard = 0;
        DDR_DATA->garageCar = CODE_VARS->garageCar[0];
        break;
    }
    CODE_VARS->blockReset = 0;
}

/* Restores the saved game state (object/trigger/counter states, code variables)
 * from g_DDRescueGameData into the live world data, for script kind 1. */
void GameSettings_RestoreGameData(void) {
    u8 *script;
    u32 n1;
    u32 n2;
    u32 i;
    u32 j;
    s32 kind;
    QuadPack *obj;
    u32 pack;

    n1 = 0;
    n2 = 0;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            script = NULL;
            goto got;
        }
        g_gameScript = (s32)DataPack_GetScript(pack, 0);
    }
    script = (u8 *)g_gameScript;
got:
    if (script != NULL) {
        kind = script[1];
    } else {
        kind = 0;
    }
    switch (kind) {
    case 0:
        break;
    case 1:
        if (DDR_DATA->inLevel == 0) {
            break;
        }
        Trigger_RestoreActions(DDR_DATA->triggerStates, 500);
        for (i = 0; i < g_worldData[0]->numScriptObjects && i < 50; i++) {
            g_worldData[0]->scriptObjects[i]->time = DDR_DATA->timerTimes[i];
            g_worldData[0]->scriptObjects[i]->owner[0] = DDR_DATA->timerOwners[i][0];
            g_worldData[0]->scriptObjects[i]->owner[1] = DDR_DATA->timerOwners[i][1];
        }
        for (i = 0; i < g_worldData[0]->numCounters && i < 50; i++) {
            g_worldData[0]->counters[i]->value = DDR_DATA->counterValues[i];
            if (g_worldData[0]->counters[i]->owner != NULL) {
                g_worldData[0]->counters[i]->owner[0] = DDR_DATA->counterOwners[i][0];
                g_worldData[0]->counters[i]->owner[1] = DDR_DATA->counterOwners[i][1];
            }
        }
        for (i = 0; i < g_worldData[0]->numCreatureTiles && i < 200; i++) {
            g_worldData[0]->creatureTiles[i].available = DDR_DATA->creaturesAvailable[i];
        }
        for (i = 0; i < g_worldData[0]->numEntities; i++) {
            obj = &g_worldData[0]->entities[i];
            for (j = 0; j < obj->objects->numItems && n1 < 1000; j++) {
                obj->objects->items[j].actionMode = DDR_DATA->pickupStates[n1++];
            }
            for (j = 0; j < obj->objects->numDestructibles && n2 < 2000; j++) {
                obj->objects->destructibles[j].mode = DDR_DATA->objectStates[n2++];
            }
        }
        for (i = 0; i < g_worldData[0]->numPaths && i < 500; i++) {
            g_worldData[0]->paths[i].enabled = DDR_DATA->pathsEnabled[i];
        }
        for (i = 0; i < g_worldData[0]->numPlacements && i < 50; i++) {
            g_worldData[0]->placements[i].mode = DDR_DATA->placementModes[i];
            g_worldData[0]->placements[i].position[0] = DDR_DATA->placementPositions[i][0];
            g_worldData[0]->placements[i].position[1] = DDR_DATA->placementPositions[i][1];
            g_worldData[0]->placements[i].position[2] = DDR_DATA->placementPositions[i][2];
            g_worldData[0]->placements[i].health = DDR_DATA->placementHealth[i];
            g_worldData[0]->placements[i].alwaysSpawn = DDR_DATA->placementHasCar[i];
        }
        CODE_VARS->wildCard[0] = DDR_DATA->wildCard;
        CODE_VARS->garageCar[0] = DDR_DATA->garageCar;
        break;
    }
}

#pragma push
static inline u8 *GameSettings_GetSaveScript(void)
{
    u32 pack;

    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (pack == 0) {
            return NULL;
        }
        g_gameScript = DataPack_GetScript(pack, 0);
    }
    return (u8 *) g_gameScript;
}

static inline void GameSettings_GetSaveFileInfo(char **name, u32 *size, s32 *count)
{
    u8 *script = GameSettings_GetSaveScript();
    u8 *info;

    if (script != NULL) {
        info = g_gameInfo + script[1] * 0x1c;
        *name = ((GameInfoEntry *)info)->name;
        *size = ((GameInfoEntry *)info)->id;
        *count = ((GameInfoEntry *)info)->size;
    } else {
        *name = g_strDefaultSaveFileName;
        *count = *size = 0;
    }
}

static inline u32 GameSettings_ReadSavedChecksum(s32 device, char *name, s32 count)
{
    SaveFile *saved = g_pSavedGameData;
    s32 fd = File_Open(device, name, 0, 0);

    if (fd != -1) {
        File_Read(fd, SAVE_FILE_SIZE(count), saved);
        File_Close(fd);
        return saved->checksum;
    }
    return -1;
}

static inline s8 GameSettings_ReadSavedGame(SaveFile *saved, s32 device, char *name, u32 size, s32 count)
{
    s8 valid = 0;
    s32 fd = File_Open(device, name, 0, 0);

    if (fd != -1) {
        File_Read(fd, SAVE_FILE_SIZE(count), saved);
        if (saved->version == SAVE_FILE_VERSION && saved->id == size && saved->checksum == FileManager_GetChecksum(size, saved->settings)) {
            valid = 1;
        }
        File_Close(fd);
    }
    return valid;
}

#pragma push
#pragma dont_inline off
/* Reads the default memory card's save file into g_pSavedGameData, copies the
   general settings out of it and applies controls, music/SFX volume and speaker mode.
   Returns 1 on success, 0 on failure. */
u8 GameSettings_LoadDefaultMemoryCardData(void) {
    s32 slot;
    s32 status;
    s32 fd;
    s32 valid;
    u8 *saved;
    GameInfoEntry entry;
    u8 *script;
    GameInfoEntry *info;
    u32 init;

    status = GameSettings_GetDefaultMemoryCardStatus(&slot, 1);
    if (status != 1 && status != 0) {
        return 0;
    }
    slot -= 1;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        init = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (init == 0) {
            script = NULL;
            goto have;
        }
        g_gameScript = DataPack_GetScript(init, 0);
    }
    script = (u8 *)g_gameScript;
have:
    if (script != NULL) {
        u32 idx = script[1];
        info = (GameInfoEntry *)g_gameInfo;
        info += idx;
        entry.name = info->name;
        entry.id = info->id;
        entry.size = info->size;
    } else {
        entry.name = g_strDefaultSaveFileName;
        entry.id = 0;
        entry.size = entry.id;
    }
    valid = GameSettings_ReadSavedGame(g_pSavedGameData, slot + 0xB, entry.name, entry.id, entry.size);
    if ((s8)valid == 0) {
        return 0;
    }
    memcpy(g_generalGameSettings, ((SaveFile *)g_pSavedGameData)->settings, 0x150);
    SetPlayerControls();
    SetMusicGVol((u32)((f32)(SETTINGS->audio.musicVolume * 0x7FFF) / g_f32Hundred));
    SetSFXVol((u32)((f32)(SETTINGS->audio.sfxVolume * 0x7FFF) / g_f32Hundred));
    SetSpeakerMode(SETTINGS->soundMode);
    OSSetSoundMode(SETTINGS->soundMode);
    return 1;
}
extern u32 g_memCardBusy;
extern s32 g_memCardSlot;
extern s32 g_memCardStatus;
/* Returns the cached default memory-card status, refreshing both slots when needed. */
s32 GameSettings_GetDefaultMemoryCardStatus(s32 *selectedSlot, s8 forceRefresh) {
    s32 slotOneStatus, slotTwoStatus;
    u32 pollCount = g_memCardBusy + 1;
    g_memCardBusy = pollCount;
    if (pollCount < 10 && forceRefresh == 0 && g_bRefreshMC == 0) {
        *selectedSlot = g_memCardSlot;
        return g_memCardStatus;
    }
    g_memCardBusy = 0;
    g_memCardStatus = 2;
    g_bRefreshMC = 0;
    slotOneStatus = GameSettings_GetMemoryCardStatus(1, 1);
    slotTwoStatus = GameSettings_GetMemoryCardStatus(2, 1);
    if (slotOneStatus == 1 || slotOneStatus == 0) {
        g_memCardStatus = slotOneStatus;
        g_memCardSlot = 1;
    } else if (slotOneStatus == 2 && slotTwoStatus != 2) {
        g_memCardStatus = slotTwoStatus;
        g_memCardSlot = 2;
    } else {
        g_memCardStatus = slotOneStatus;
        g_memCardSlot = 1;
    }
    *selectedSlot = g_memCardSlot;
    return g_memCardStatus;
}
/* Polls the memory card in the given slot and returns a status code (0 ok, 1 busy, 2 none, 3 error/full, 4 unformatted, ... 9 save exists, 10-14 other errors); results are cached for a few calls unless force is set. */
s32 GameSettings_GetMemoryCardStatus(s32 slot, s8 force)
{
    extern char g_strDefaultSaveFileName[];
    s32 result;
    s8 valid;
    struct { s32 id; s32 size; char *name; } save;
    u32 prevState;
    u32 prevDev;
    u32 state;
    u32 pack;
    u8 *script;
    u8 *info;
    u64 freeBytes;
    u64 freeFiles;
    u32 calls;
    s32 handle;

    result = 2;
    calls = g_mcStatusCallCount + 1;
    g_mcStatusCallCount = calls;
    if (calls >= 30) {
        g_mcStatusCallCount = 0;
    } else {
        if (g_bRefreshMC == 0 && force == 0 && (u32)g_mcCachedDevice == slot + 10) {
            return g_mcCachedStatus;
        }
    }
    prevDev = g_mcCachedDevice;
    g_mcCachedDevice = slot + 10;
    g_bRefreshMC = 0;
    do {
        prevState = g_mcDeviceState;
        state = FileManager_GetDeviceStatus(slot + 10);
        g_mcDeviceState = state;
        if (state == 1) {
            result = 1;
            if (prevState == state && g_bRefreshMC_FileList == 0 && force == 0 && prevDev == slot + 10) {
                return g_mcCachedStatus;
            }
            if (g_scriptPackNeedsLoad != 0) {
                g_scriptPackNeedsLoad = 0;
                pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
                if (pack == 0) {
                    script = 0;
                    goto have_script;
                }
                g_gameScript = DataPack_GetScript(pack, 0);
            }
            script = (u8 *)g_gameScript;
have_script:
            if (script != 0) {
                u32 idx = script[1];
                info = g_gameInfo;
                info += idx * 0x1c;
                save.name = ((GameInfoEntry *)info)->name;
                save.id = ((GameInfoEntry *)info)->id;
                save.size = ((GameInfoEntry *)info)->size;
            } else {
                save.name = g_strDefaultSaveFileName;
                save.id = 0;
                save.size = save.id;
            }
            if ((s8)FileManager_IsDeviceFormatted(slot + 10) == 0) {
                result = 4;
            } else {
                valid = GameSettings_ReadSavedGame(g_pSavedGameData, slot + 10, save.name, save.id, save.size);
                if (valid != 0) {
                    if (((SaveFile *)g_pSavedGameData)->slots[0].valid == 0) {
                        result = 0;
                    }
                } else {
                    handle = File_Open(slot + 10, save.name, 0, 0);
                    if (handle != -1) {
                        File_Close(handle);
                        result = 9;
                    } else {
                        FileManager_GetDeviceFreeSpace(slot + 10, &freeBytes, &freeFiles);
                        if (FileManager_GetDeviceStatus(slot + 10) == 0) {
                            result = 2;
                        } else if (freeBytes < 0x1C000) {
                            result = 3;
                        } else {
                            result = 0;
                        }
                    }
                }
            }
            g_mcCachedStatus = result;
            return result;
        }
        if (state == 3) {
            switch (FileManager_GetDeviceLastError(slot + 10)) {
            case -11: result = 14; break;
            case -10: result = 13; break;
            case -9: result = 12; break;
            case -8: result = 11; break;
            case -7: result = 10; break;
            case -6: result = 8; break;
            case -5: result = 4; break;
            case -4: result = 5; break;
            case -3: result = 6; break;
            case -2: result = 7; break;
            case -1:
                result = 3;
                break;
            case 0:
                break;
            }
        }
    } while ((u32)g_mcDeviceState == 2);
    g_mcCachedStatus = result;
    return result;
}
#pragma pop

/* Sets the overwrite flag when the selected save slot already holds a valid file name. */
void GameSettings_DetermineIfOverwritingFile(void) {
    if (g_bValidFileName[CODE_VARS->saveFile - 1] != 0) {
        CODE_VARS->overwritingFile = 1;
    } else {
        CODE_VARS->overwritingFile = 0;
    }
}

/* Builds the display name for the current save slot (stored name, or a
   default "slot N" string chosen by the game script) and converts the first
   10 characters to font indices: A-Z -> 0..25, 0-9 -> 26..35, other -> 36. */
void GameSettings_GetSaveGameName(void *outArg) {
    extern u8 g_fileNames[328];
    char name[12];
    u8 *script;
    u8 *cv;
    u8 *fmt;
    s32 kind;
    s8 *src;
    s32 *out;
    s32 i;
    s8 c;
    u32 pack;

    fmt = (u8 *)"Hot Wheels(TM)   Velocity X";
    cv = g_codeVariables;
    if ((s8)g_bValidFileName[((CodeVariables *)cv)->saveFile - 1]) {
        strncpy(name, g_fileNames + (((CodeVariables *)cv)->saveFile - 1) * 0x29, 0xB);
    } else {
        if ((s8)g_scriptPackNeedsLoad) {
            g_scriptPackNeedsLoad = 0;
            pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
            if (pack == 0) {
                script = NULL;
                goto done;
            } else {
                g_gameScript = DataPack_GetScript(pack, 0);
            }
        }
        script = (u8 *)g_gameScript;
done:
        kind = script != NULL ? script[1] : 0;
        switch (kind) {
        case 0:
            sprintf(name, fmt + 0x88, ((CodeVariables *)cv)->saveFile);
            break;
        case 1:
            sprintf(name, fmt + 0x94, ((CodeVariables *)cv)->saveFile);
            break;
        default:
            sprintf(name, fmt + 0xA0, ((CodeVariables *)cv)->saveFile);
            break;
        }
    }
    out = outArg;
    src = (s8 *)name;
    for (i = 0; i < 10; i++) {
        c = src[0];
        if (c >= 0x41 && c <= 0x5A) out[0] = c - 0x41;
        else if (c >= 0x30 && c <= 0x39) out[0] = c - 0x16;
        else out[0] = 0x24;
        src++;
        out++;
    }
}

/* Converts the 10 character indices in name_indices to the save file name (A-Z, 0-9, space), looks up the save file for the current game script, reads it and caches its checksum. */
void GameSettings_SetSaveGameName(u32 *name_indices) {
    extern char g_saveFileName[];
    extern char g_strDefaultSaveFileName[];
    extern u32 g_saveFileCheckSum;
    u32 slot = CODE_VARS->card;
    u32 checksum; u8 *script; u8 *save_data; s32 data_size, fd; GameInfoEntry *info; GameInfoEntry entry;
    u32 ch; s32 i;
    for (i=0;i<10;i++) {
        ch=name_indices[i];
        if(ch<26) g_saveFileName[i]=(s8)ch+0x41;
        else if(ch<36) g_saveFileName[i]=ch+0x16;
        else g_saveFileName[i]=0x20;
    }
    g_saveFileName[10]=0;
    if ((s8)g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad=0;
        checksum=FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack,3,0,0),3,1);
        if(checksum==0) { script=0; goto done; }
        g_gameScript=DataPack_GetScript(checksum,0);
    }
    script=(u8 *)g_gameScript;
done:
    if(script!=0) {
        u32 idx = script[1];
        info = (GameInfoEntry *)g_gameInfo;
        info += idx;
        entry.name=info->name;
        data_size=info->size;
    }
    else {entry.name=g_strDefaultSaveFileName;data_size=0;}
    save_data=g_pSavedGameData;
    fd=File_Open(slot+0xa,entry.name,0,0);
    if(fd!=-1) {File_Read(fd,SAVE_FILE_SIZE(data_size),save_data);File_Close(fd);checksum=((SaveFile *)save_data)->checksum;}
    else checksum=-1;
    g_saveFileCheckSum=checksum;
}

extern s32 g_mcFileListSlot;
extern s32 g_mcFileListStatus;
extern char g_strDefaultSaveFileName[];
#pragma push
#pragma optimization_level 4
#pragma dont_inline off
/* Returns the display name of save file `fileNumber` (1-based) on the active memory card,
 * rebuilding the cached name list when the card slot/status changed. A free slot that directly
 * follows a used one (when allowEmpty is 0) yields `newFileName`; otherwise NULL. */
char *GameSettings_GetActiveMemoryCardFileName(s8 allowEmpty, s32 fileNumber, char *newFileName)
{
    extern u8 g_fileNames[328];
    s32 count;
    u32 slot;
    s32 status;
    u32 init;
    s8 valid;
    SaveFile *saved;
    GameInfoEntry entry;
    u32 i;
    u32 hour;
    u32 hour12;
    u8 *script;
    u8 *info;

    count = CODE_VARS->card;
    slot = count - 1;
    status = GameSettings_GetMemoryCardStatus(count, 0);
    if ((g_mcFileListSlot != slot) || (status != g_mcFileListStatus) || (g_bRefreshMC_FileList != 0)) {
        g_mcFileListSlot = slot;
        g_mcFileListStatus = status;
        g_bRefreshMC_FileList = 0;
        memset(g_bValidFileName, 0, 8);
        if (status == 1) {
            if (g_scriptPackNeedsLoad != 0) {
                g_scriptPackNeedsLoad = 0;
                init = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
                if (init == 0) {
                    script = NULL;
                    goto have_script;
                }
                g_gameScript = DataPack_GetScript(init, 0);
            }
            script = (u8 *) g_gameScript;
have_script:
            if (script != NULL) {
                u32 idx = script[1];
                info = g_gameInfo;
                info += idx * 0x1c;
                entry.name = ((GameInfoEntry *)info)->name;
                entry.id = ((GameInfoEntry *)info)->id;
                entry.size = ((GameInfoEntry *)info)->size;
            } else {
                entry.name = g_strDefaultSaveFileName;
                entry.id = 0;
                entry.size = entry.id;
            }
            valid = GameSettings_ReadSavedGame(g_pSavedGameData, slot + 0xB, entry.name, entry.id, entry.size);
            if (valid) {
                saved = g_pSavedGameData;
                for (i = 0; i < 8; i++) {
                    g_bValidFileName[i] = saved->slots[i].valid;
                    if (g_bValidFileName[i] == 0) {
                        strcpy(g_fileNames + i * 0x29, newFileName);
                        break;
                    }
                    hour = saved->slots[i].hour;
                    hour12 = hour;
                    if (hour == 0) {
                        hour12 = 12;
                    } else if (hour > 12) {
                        hour12 = hour - 12;
                    }
                    sprintf(g_fileNames + i * 0x29, "%10s    %2d/%2d/%4d %2d:%02d %s", saved->slots[i].name, saved->slots[i].month, saved->slots[i].day, saved->slots[i].year, hour12, saved->slots[i].minute, hour >= 12 ? "PM" : "AM");
                }
            }
        }
    }
    if (g_bValidFileName[fileNumber - 1] != 0) {
        return (char *) (g_fileNames + (fileNumber - 1) * 0x29);
    }
    if (allowEmpty == 0 && (fileNumber - 1 == 0 || g_bValidFileName[fileNumber - 2] != 0)) {
        return newFileName;
    }
    return NULL;
}
#pragma pop

/* Builds the "Mission %d|Challenge %d|Available Cars %d|..." summary text for the
 * level selected in the memory card menu (empty string if none/locked). */
char *GameSettings_GetActiveMemoryCardLevelDetails(void) {
    u32 slot;
    u32 level;
    s32 status;
    u8 *saved;
    u8 *script;
    u32 pack;
    s8 *p;
    s8 (*entry)[sizeof(MCSaveSlot)];
    u32 i;
    u32 missionIdx;
    u32 challengeIdx;
    u32 count;
    u32 extras;
    u32 keys;
    u32 bonus;

    slot = CODE_VARS->card - 1;
    status = GameSettings_GetMemoryCardStatus(CODE_VARS->card, 0);
    level = CODE_VARS->saveFile - 1;
    if (g_mcFileInfoSlot != slot || status != g_mcFileInfoStatus) {
        g_bRefreshMC_FileInfo = 1;
    }
    if (g_mcFileInfoSaveFile != level || g_bRefreshMC_FileInfo != 0) {
        g_mcFileInfoSlot = slot;
        g_mcFileInfoSaveFile = level;
        g_mcFileInfoStatus = status;
        if (level >= 8 || status != 1) {
            return NULL;
        }
        saved = g_pSavedGameData;
        if (g_scriptPackNeedsLoad != 0) {
            g_scriptPackNeedsLoad = 0;
            pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
            if (pack == 0) {
                script = NULL;
                goto done;
            }
            g_gameScript = (s32)DataPack_GetScript(pack, 0);
        }
        script = (u8 *)g_gameScript;
    done:
        switch (script != NULL ? script[1] : 0) {
        case 0:
            level = g_mcFileInfoSaveFile;
            /* p: the Hot Wheels data of the selected game */
            p = (s8 *)g_pSavedGameData + level * sizeof(HotWheelsGameData) + SAVED_GAMES;
            /* slots[level].valid, as rows of the slot size (slots[level] compiles differently) */
            entry = (s8 (*)[sizeof(MCSaveSlot)])saved;
            if (entry[level][SAVED_SLOTS] != 0) {
                missionIdx = 1;
                for (i = 5; i < 19; i++) {
                    if (p[i + HWD_LEVELS] != 0) {
                        missionIdx = i;
                    }
                }
                challengeIdx = 1;
                for (i = 0x27; i < 0x39; i++) {
                    if (p[i + HWD_LEVELS] != 0) {
                        challengeIdx = i;
                    }
                }
                count = 0;
                for (i = 0; i < 33; i++) {
                    if (p[i] != 0) {
                        count++;
                    }
                }
                extras = 0;
                for (i = 0; i < 9; i++) {
                    if (p[i + HWD_EXTRAS + 3] != 0) {
                        extras++;
                    }
                }
                bonus = 0;
                for (i = 0; i < 2; i++) {
                    if (p[i + HWD_LEVELS + 0x21] != 0) {
                        bonus++;
                    }
                }
                keys = 0;
                for (i = 0; i < 4; i++) {
                    if (p[i + HWD_LEVELS + 0x17] != 0) {
                        keys++;
                    }
                }
                sprintf(g_szLevelDetailsText, g_szLevelDetailsFormat, missionIdx - 4, challengeIdx - 0x26, count, extras + 3, bonus + 4, keys + 4,
                        (u32)(g_f32Hundred * ((f32)(keys + (bonus + (challengeIdx + (missionIdx + (extras + (count - 0x2F)))))) / 75.0f)));
                CODE_VARS->levelStarCount = missionIdx - 5;
            } else {
                g_szLevelDetailsText[0] = 0;
                CODE_VARS->levelStarCount = 0;
            }
            break;
        case 1:
            g_szLevelDetailsText[0] = 0;
            CODE_VARS->levelStarCount = 0;
            break;
        }
    } else {
        g_szLevelDetailsText[0] = 0;
        CODE_VARS->levelStarCount = 0;
    }
    return g_szLevelDetailsText;
}
static inline s8 GameSettings_WriteSavedGame(SaveFile *saved, s32 device, char *name, u32 size, s32 count)
{
    s32 fd;
    s8 valid = 0;

    fd = File_Open(device, name, 5, 0);

    if (fd != -1) {
        saved->version = SAVE_FILE_VERSION;
        saved->id = size;
        saved->checksum = FileManager_GetChecksum(size, saved->settings);
        if (File_Write(fd, SAVE_FILE_SIZE(count), saved)) {
            valid = 1;
        }
        File_Close(fd);
    }
    return valid;
}

#pragma dont_inline off
/* Picks a usable memory card slot, then merges the general game settings into the
   saved game data and writes it to the card. Returns nonzero on success. */
u8 GameSettings_SaveGeneralGameData(void) {
    struct { s32 id; s32 size; char *name; } file;
    s32 slot;
    s32 ok;
    SaveFile *saveData;
    s32 status;
    u8 *script;
    GameInfoEntry *info;
    u32 dataPack;
    s32 statusA, statusB;

    g_memCardBusy = 0;
    g_memCardStatus = 2;
    g_bRefreshMC = 0;
    statusA = GameSettings_GetMemoryCardStatus(1, 1);
    statusB = GameSettings_GetMemoryCardStatus(2, 1);
    if (statusA == 1 || statusA == 0) {
        g_memCardStatus = statusA;
        g_memCardSlot = 1;
    } else if (statusA == 2 && statusB != 2) {
        g_memCardStatus = statusB;
        g_memCardSlot = 2;
    } else {
        g_memCardStatus = statusA;
        g_memCardSlot = 1;
    }
    slot = g_memCardSlot;
    status = g_memCardStatus;
    if (status != 1 && status != 0) {
        return 0;
    }
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        dataPack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (dataPack == 0) {
            script = NULL;
            goto have_script;
        }
        g_gameScript = DataPack_GetScript(dataPack, 0);
    }
    script = (u8 *) g_gameScript;
have_script:
    if (script != NULL) {
        u32 idx = script[1];
        info = (GameInfoEntry *) g_gameInfo;
        info += idx;
        file.name = info->name;
        file.id = info->id;
        file.size = info->size;
    } else {
        file.name = g_strDefaultSaveFileName;
        file.id = 0;
        file.size = file.id;
    }
    saveData = g_pSavedGameData;
    ok = GameSettings_ReadSavedGame(saveData, slot + 0xA, file.name, file.id, file.size);
    if ((s8) ok == 0) {
        memset(saveData->slots, 0, sizeof(saveData->slots));
    }
    memcpy(SETTINGS->slots, saveData->slots, sizeof(SETTINGS->slots));
    memcpy(saveData->settings, g_generalGameSettings, 0x150);
    ok = GameSettings_WriteSavedGame(g_pSavedGameData, slot + 0xA, file.name, file.id, file.size);
    if ((s8) ok != 0) {
        CODE_VARS->saveResult = 1;
    } else {
        CODE_VARS->saveResult = 0;
    }
    return CODE_VARS->saveResult;
}
extern u8 g_codeVariables[];
extern u32 g_saveFileCheckSum;
extern char g_saveFileName[];
void GetSystemDate(void *, void *, void *, void *, void *);
void GameSettings_GatherGameData(void);






/* Writes the current game to the selected memory card slot: reads the existing save file,
   shifts earlier slots' data up one entry, fills slot header (name, date) and game data,
   writes the file back and sets the result flag in g_codeVariables. Returns 1 on success. */
u8 GameSettings_SaveGame(void)
{
    struct { s32 id; s32 size; char *name; s32 device; } file;
    SaveFile *saveData;
    s32 status;
    s32 ok;
    u8 *dataOff;
    u8 *headerDst;
    u8 *saveScript;
    u8 *scriptInfo;
    u32 slot;

    file.device = CODE_VARS->card;
    slot = CODE_VARS->saveFile - 1;
    status = GameSettings_GetMemoryCardStatus(file.device, 1);
    saveScript = GameSettings_GetSaveScript();
    if (saveScript != NULL) {
        u32 idx = saveScript[1];
        scriptInfo = g_gameInfo;
        scriptInfo += idx * 0x1c;
        file.name = ((GameInfoEntry *)scriptInfo)->name;
        file.id = ((GameInfoEntry *)scriptInfo)->id;
        file.size = ((GameInfoEntry *)scriptInfo)->size;
    } else {
        file.name = g_strDefaultSaveFileName;
        file.id = 0;
        file.size = file.id;
    }
    if ((status != 0 && status != 1) || g_saveFileCheckSum != GameSettings_ReadSavedChecksum(file.device + 0xA, file.name, file.size)) {
        CODE_VARS->saveResult = 0;
        return 0;
    }
    saveData = g_pSavedGameData;
    ok = GameSettings_ReadSavedGame(saveData, file.device + 0xA, file.name, file.id, file.size);
    if ((s8) ok == 0) {
        memset(saveData->slots, 0, sizeof(saveData->slots));
    }
    /* the new game goes first: move the older ones up one slot (byte offsets: the
       slot-indexed forms compile differently) */
    dataOff = (u8 *)(slot * file.size);
    headerDst = (u8 *)saveData + slot * sizeof(MCSaveSlot);
    for (; slot != 0; slot--) {
        memcpy(&((u8 *)g_pSavedGameData)[(u32)dataOff + SAVED_GAMES], &((u8 *)g_pSavedGameData)[(slot - 1) * file.size + SAVED_GAMES], file.size);
        memcpy(headerDst + SAVED_SLOTS, (u8 *)saveData + (slot - 1) * sizeof(MCSaveSlot) + SAVED_SLOTS, sizeof(MCSaveSlot));
        dataOff -= file.size;
        headerDst -= (s32)sizeof(MCSaveSlot);
    }
    memcpy(SETTINGS->slots, saveData->slots, sizeof(SETTINGS->slots));
    memcpy(saveData->settings, g_generalGameSettings, 0x150);
    saveData->slots[0].valid = 1;
    strcpy(saveData->slots[0].name, g_saveFileName);
    GetSystemDate(&saveData->slots[0].year, &saveData->slots[0].month, &saveData->slots[0].day, &saveData->slots[0].hour, &saveData->slots[0].minute);
    GameSettings_GatherGameData();
    memcpy(((SaveFile *)g_pSavedGameData)->games, g_pGameData, file.size);
    ok = GameSettings_WriteSavedGame(g_pSavedGameData, file.device + 0xA, file.name, file.id, file.size);
    if ((s8) ok != 0) {
        CODE_VARS->saveResult = 1;
    } else {
        CODE_VARS->saveResult = 0;
    }
    g_bRefreshMC = 1;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    return CODE_VARS->saveResult;
}

u8 GameSettings_LoadGame(void)
{
    struct { s32 id; s32 size; char *name; s32 device; } e;
    u8 *saved;
    s32 valid;
    u8 *script;
    u8 *info;
    u32 init;
    u32 slot;
    u32 j;

    e.device = CODE_VARS->card;
    slot = CODE_VARS->saveFile - 1;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        init = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (init == 0) {
            script = NULL;
            goto have_script;
        }
        g_gameScript = DataPack_GetScript(init, 0);
    }
    script = (u8 *) g_gameScript;
have_script:
    if (script != NULL) {
        u32 idx = script[1];
        info = g_gameInfo;
        info += idx * 0x1c;
        e.name = ((GameInfoEntry *)info)->name;
        e.id = ((GameInfoEntry *)info)->id;
        e.size = ((GameInfoEntry *)info)->size;
    } else {
        e.name = g_strDefaultSaveFileName;
        e.id = 0;
        e.size = e.id;
    }
    valid = GameSettings_ReadSavedGame(g_pSavedGameData, e.device + 0xA, e.name, e.id, e.size);
    if ((s8) valid == 0) {
        CODE_VARS->loadResult = 0;
        return 0;
    }
    saved = g_pSavedGameData;
    info = (u8 *)(slot * e.size) + (u32)saved;
    memcpy(g_pGameData, info + SAVED_GAMES, e.size);
    memcpy(g_generalGameSettings, ((SaveFile *)saved)->settings, 0x150);
    CODE_VARS->loadResult = 1;
    g_bRefreshMC = 1;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    for (j = 0; j < 11; j++) {
        g_codeVariables[CV_CHEATS + j] = 0;
    }
    return CODE_VARS->loadResult;
}
/* Formats the selected memory card, stores the result code and flags the card UI lists for refresh. */
u8 GameSettings_FormatMemoryCard(void) {
    s8 result;

    result = FileManager_FormatDevice(CODE_VARS->card + 0xA);
    g_bRefreshMC = 1;
    CODE_VARS->cardResult = result;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    return result;
}

u8 File_Delete(s32 slot, char *name);
/* Deletes the current memory card save file for the active slot and flags the memory card lists for refresh. Returns the delete result stored in g_codeVariables. */
u8 GameSettings_DeleteGameFile(void) {
    s32 slot;
    u32 dataPackScript;
    u8 *script;

    slot = CODE_VARS->card + 0xA;
    if (g_scriptPackNeedsLoad != 0) {
        g_scriptPackNeedsLoad = 0;
        dataPackScript = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(g_strMcpPack, 3, 0, 0), 3, 1);
        if (dataPackScript == 0) {
            script = 0;
            goto check;
        }
        g_gameScript = (s32)DataPack_GetScript(dataPackScript, 0);
    }
    script = (u8 *)g_gameScript;
check:
    /* GameInfoEntry.name, indexed in words (7 per entry): indexing the entries compiles differently */
    CODE_VARS->cardResult = File_Delete(slot, script != 0 ? ((char **)(g_gameInfo + GAME_INFO_NAME))[script[1] * 7] : g_strDefaultSaveFileName);
    g_bRefreshMC = 1;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    return CODE_VARS->cardResult;
}
