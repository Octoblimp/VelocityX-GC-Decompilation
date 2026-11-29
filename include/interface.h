#ifndef INTERFACE_H
#define INTERFACE_H

#include "common.h"
#include "colorkey.h"

/* Front-end and HUD interfaces: scripted screens that report to a handler.
   An interface (one of INTERFACE_MAX slots in g_interface) is built from an
   InterfaceDesc; each of its objects (InterfaceObject, from g_MasterInterfaceObjectList)
   from an InterfaceObjectDesc. */

#define INTERFACE_MAX         18   /* slots in g_interface */
#define INTERFACE_MAX_VARS    30   /* Interface.vars */
#define INTERFACE_HISTORY_MAX 12   /* screens remembered for the back key */

#define INTERFACE_MSG_EVENT 0 /* an event (InterfaceMessage.event) */
#define INTERFACE_MSG_START 3 /* the interface has started */
#define INTERFACE_MSG_ACTIVE 4 /* its intro has ended */
#define INTERFACE_MSG_DONE  5 /* it has finished */
#define INTERFACE_MSG_HEARTBEAT 0xC /* sent to the handler every frame */

/* What an interface passes its handler. */
typedef struct InterfaceMessage {
    s32 id;             /* 0x00 the interface */
    u16 type;           /* 0x04 INTERFACE_MSG_*, or a state the handler sets */
    u16 event;          /* 0x06 */
    u16 keys;           /* 0x08 controller ports (bit per port) that raised the event */
    u16 objectId;       /* 0x0A selection id of the focused object */
    char text[0x10];    /* 0x0C a value callback may hand back a string here */
    f32 value;          /* 0x1C ... or a number */
    u32 result;         /* 0x20 */
    union {
        f32 lrCounter;  /* 0x24 info callbacks: the input animator's counters */
        u32 target;     /* 0x24 events: the screen (InterfaceDesc *) to switch to, -1 none */
    };
    union {
        f32 udCounter;  /* 0x28 */
        struct {
            u8 handled; /* 0x28 nonzero: the handler played the event's sound itself */
            u8 pad29;
            u8 allowNav; /* 0x2A cleared by the handler to refuse a focus move */
            u8 pad2B;
        };
    };
    u8 pad2C[4];
    u32 selection;      /* 0x30 index of the highlighted list entry */
    u32 objectIds[2];   /* 0x34 interface objects that show things, 0xFF none */
    u32 *listItems;     /* 0x3C the list's item per entry (the interface variables) */
    u16 nextEvent;      /* 0x40 the event the interface is about to raise */
    u8 pad42[2];
} InterfaceMessage;     /* 0x44 */

typedef void (*InterfaceHandler)(InterfaceMessage *msg);

/* ---- Scripts (data packs) ---- */

/* A script operand: a literal (kind == 0) or an index into the interface's variables. */
typedef struct ActionOperand {
    s8 kind;            /* 0x0 */
    u8 index;           /* 0x1 destination variable of an assignment */
    u16 value;          /* 0x2 */
} ActionOperand;

/* A game-settings code variable, indexed by an operand. */
typedef struct InterfaceCodeRef {
    s32 variable;       /* 0x0 */
    ActionOperand *index; /* 0x4 */
} InterfaceCodeRef;

/* Interface variables are kept in Interface.vars; their definitions wrap into [min, max]. */
enum InterfaceVarSource {
    IVAR_CONSTANT = 0,  /* starts at `value` */
    IVAR_CODE = 1,      /* a code variable plus `value` */
    IVAR_PLAYER = 2,    /* the owner's player number */
    IVAR_FOCUS = 3,     /* the focused object's selection id */
    IVAR_WORLD = 4      /* a world counter (World.counters) with id `value` */
};
typedef struct InterfaceVarDef {
    u8 source;          /* 0x00 enum InterfaceVarSource */
    u8 live;            /* 0x01 refreshed every frame */
    u8 persist;         /* 0x02 written back to `value` when the interface is released */
    u8 pad03;
    s32 min;            /* 0x04 */
    s32 max;            /* 0x08 */
    s32 value;          /* 0x0C */
    InterfaceCodeRef *code; /* 0x10 IVAR_CODE */
    u8 pad14[0x20];
} InterfaceVarDef;      /* 0x34 */

typedef struct InterfaceVarList {
    u32 count;
    InterfaceVarDef *defs;
} InterfaceVarList;

/* Adds `delta` to a variable after an event. */
typedef struct InterfaceVarAdjust {
    u8 var;             /* 0x0 */
    u8 pad1[3];
    s32 delta;          /* 0x4 */
} InterfaceVarAdjust;

/* InterfaceEventAction.type */
enum InterfaceEventType {
    IEVENT_GOTO = 1,            /* go to `target` */
    IEVENT_BACK = 2,            /* back to the previous screen */
    IEVENT_QUIT = 3,
    IEVENT_ASK = 4,             /* ask the handler where to go */
    IEVENT_START_LEVEL = 6,
    IEVENT_END_LEVEL_WIN = 7,
    IEVENT_END_LEVEL_LOSE = 8,
    IEVENT_EXIT_TO_TITLE = 9,
    IEVENT_RESTART_LEVEL = 10,
    IEVENT_ACTIONS = 11,
    IEVENT_SEND3 = 13,
    IEVENT_SEND1 = 14,
    IEVENT_SET_PROGRESSION = 15,
    IEVENT_PLAY_MOVIE = 16,
    IEVENT_CHOOSE_ITEM = 17,
    IEVENT_SET_MEMCARD_SLOT = 18,
    IEVENT_SAVE_GAME = 19,
    IEVENT_LOAD_GAME = 20,
    IEVENT_SET_SAVE_NAME = 21,
    IEVENT_VOLUME_CF = 22,
    IEVENT_VOLUME_D0 = 23,
    IEVENT_SAVE_SETTINGS = 24,
    IEVENT_RESET = 25,
    IEVENT_RESET_CONTROLLER = 26,
    IEVENT_LOCK_INPUT = 27,
    IEVENT_FORMAT_CARD = 28,
    IEVENT_DEMO = 29,
    IEVENT_CONTINUE = 30,
    IEVENT_OPEN = 31,
    IEVENT_GOTO_PARENT = 32,
    IEVENT_DELETE_SAVE = 33
};

/* What an event does when it fires. */
typedef struct InterfaceEventAction {
    struct InterfaceDesc *target; /* 0x00 the screen to go to (or IEVENT_ACTIONS: the action list) */
    u8 exitFlags;       /* 0x04 INTERFACE_EXIT_* */
    u8 type;            /* 0x05 enum InterfaceEventType */
    u16 param;          /* 0x06 passed on to the handler */
    ActionOperand **operands; /* 0x08 */
    s32 movie;          /* 0x0C IEVENT_PLAY_MOVIE */
    u8 pad10[4];
    void *sound;        /* 0x14 */
    u8 *args;           /* 0x18 IEVENT_SEND3 / IEVENT_SEND1 */
    u32 numAdjusts;     /* 0x1C */
    InterfaceVarAdjust *adjusts; /* 0x20 */
    s32 volumeStep;     /* 0x24 IEVENT_VOLUME_* */
} InterfaceEventAction;

/* InterfaceEvent.type: the input that raises it. */
#define IEVENT_IDLE 0x1E    /* raised after `value` ms without input */
#define IEVENT_NAVIGATE 0x2711 /* + direction (up, down, left, right): the focus is about to move */

typedef struct InterfaceEvent {
    u8 type;            /* 0x0 a button, or IEVENT_IDLE */
    u8 pad1[3];
    u32 value;          /* 0x4 IEVENT_IDLE: the delay; selections: ms the object stays reactive */
    InterfaceEventAction *action; /* 0x8 */
} InterfaceEvent;       /* 0xC */

typedef struct InterfaceEventList {
    u32 count;
    InterfaceEvent *events;
} InterfaceEventList;

/* InterfaceStateAction.command */
#define IACTION_SHOW 4  /* unhide the object and restart its animations */
#define IACTION_HIDE 5

/* IACTION_OBJECT_STATE: set an object's state (commands 0-3) or show/hide it. */
typedef struct InterfaceStateAction {
    u8 command;         /* 0x0 InterfaceObjectState, or IACTION_SHOW / IACTION_HIDE */
    s8 operandKind;     /* 0x1 10: the operand is a literal, else a variable index */
    u16 operandValue;   /* 0x2 passed on to InterfaceManager_SetObjectState */
    u32 objectIndex;    /* 0x4 */
} InterfaceStateAction;

/* IACTION_SET_CODE: GameSettings_SetCodeVariable(target, target index, value). */
typedef struct InterfaceSetCodeAction {
    InterfaceCodeRef *target; /* 0x0 */
    ActionOperand *value;     /* 0x4 */
} InterfaceSetCodeAction;

/* InterfaceAction.type */
#define IACTION_OBJECT_STATE 1
#define IACTION_SET_CODE     2
#define IACTION_ASSIGN       3  /* data: an ActionOperand; vars[index] = operand */

/* A script action, run by InterfaceManager_ExecuteActions. */
typedef struct InterfaceAction {
    u8 type;            /* 0x0 IACTION_* */
    u8 pad1[3];
    void *data;         /* 0x4 */
} InterfaceAction;

typedef struct InterfaceActionList {
    u32 count;
    InterfaceAction *actions;
} InterfaceActionList;

/* Interface.nextFlags */
#define INTERFACE_EXIT_NOW   1  /* skip the outro */
#define INTERFACE_EXIT_ENTER 2  /* the next screen starts in the active state */

/* A screen. */
typedef struct InterfaceDesc {
    u16 type;           /* 0x00 INTERFACE_TYPE_* */
    u8 pad02[2];
    u32 introTime;      /* 0x04 ms */
    u32 outroTime;      /* 0x08 */
    u32 numObjects;     /* 0x0C */
    struct InterfaceObjectDesc *objects; /* 0x10 */
    InterfaceEventList events; /* 0x14 events of the whole screen */
    InterfaceVarList *vars; /* 0x1C */
    void *introSound;   /* 0x20 */
    void *activeSound;  /* 0x24 */
    void *outroSound;   /* 0x28 */
    void *navSound;     /* 0x2C played when the focus moves */
    struct InterfaceMusic *music; /* 0x30 */
    u32 renderPriority; /* 0x34 */
    f32 musicVolume;    /* 0x38 */
    u8 inputPort;       /* 0x3C 0 any, 1-4 that controller */
} InterfaceDesc;

/* InterfaceDesc.type */
#define INTERFACE_TYPE_CAR_SELECT  2
#define INTERFACE_TYPE_ITEM_SELECT 3
#define INTERFACE_TYPE_MEMCARD     5
#define INTERFACE_TYPE_SAVE_NAME   7
#define INTERFACE_TYPE_TITLE       8

typedef struct InterfaceMusic {
    char *name;         /* 0x0 music data pack */
    u32 id;             /* 0x4 */
} InterfaceMusic;

/* ---- Objects ---- */

/* How an object is selected and navigated from. */
typedef struct InterfaceNavAdjust {
    u32 var;            /* 0x00 */
    s32 delta[4];       /* 0x04 per direction (up, down, left, right) */
    u8 absolute[4];     /* 0x14 nonzero: set the variable instead of adding */
    u8 pad18[0x10];
} InterfaceNavAdjust;   /* 0x28 */

typedef struct InterfaceSelectInfo {
    u8 id;              /* 0x00 selection id, 0 = not selectable */
    u8 nav[4];          /* 0x01 the id selected by up, down, left, right */
    u8 noPress;         /* 0x05 nonzero: no pressed state */
    u8 pad06[2];
    u32 numAdjusts;     /* 0x08 variables changed by left/right instead of moving */
    InterfaceNavAdjust *adjusts; /* 0x0C */
    InterfaceEventList events; /* 0x10 */
} InterfaceSelectInfo;

typedef struct InterfaceCondition {
    u8 type;            /* 0x00 ICOND_* */
    u8 pad01[3];
    s32 value;          /* 0x04 */
    void *ref;          /* 0x08 ActionOperand * or InterfaceCodeRef * */
    u8 pad0C[0x10];
} InterfaceCondition;   /* 0x1C */

#define ICOND_VAR         1  /* variable == value */
#define ICOND_CODE        2  /* code variable == value */
#define ICOND_CAR_FLAG    3  /* the owner's car has CAR state flag 0x80 */
#define ICOND_ATTACHMENTS 4  /* the owner's car carries `value` attachments */
#define ICOND_NO_CAR      5  /* the owner has no car */

typedef struct InterfaceConditionSet {
    u8 mode;            /* 0x0 0 all, 1 all (inverted), 2 any (inverted), 3 any */
    u8 pad1[3];
    u32 count;          /* 0x4 */
    InterfaceCondition *conds; /* 0x8 */
} InterfaceConditionSet;

/* An object's default animation tracks. */
typedef struct InterfaceKeyTracks {
    ScaleKeyList position; /* 0x00 */
    ScaleKeyList rotation; /* 0x08 */
    ScaleKeyList scale;    /* 0x10 */
    ColorKeyList color;    /* 0x18 */
    UVKeySet uv;           /* 0x20 */
} InterfaceKeyTracks;

/* The tracks, sound and actions of one object state (overriding the defaults when set). */
typedef struct InterfaceStateAnim {
    ActiveKeyTrack active; /* 0x00 */
    ScaleKeyList position; /* 0x08 */
    ColorKeyList color;    /* 0x10 */
    ScaleKeyList scale;    /* 0x18 */
    UVKeySet uv;           /* 0x20 */
    ScaleKeyList rotation; /* 0x28 */
    void *sound;           /* 0x30 */
    InterfaceActionList actions; /* 0x34 */
} InterfaceStateAnim;

typedef struct InterfaceStateEntry {
    u8 state;           /* 0x0 InterfaceObjectState */
    u8 pad1[3];
    u32 value;          /* 0x4 */
    InterfaceStateAnim *anim; /* 0x8 */
} InterfaceStateEntry;  /* 0xC */

typedef enum InterfaceObjectState {
    INTERFACE_STATE_DEFAULT = 0,
    INTERFACE_STATE_NORMAL = 1,
    INTERFACE_STATE_SELECTED = 2,
    INTERFACE_STATE_PRESSED = 3,
    INTERFACE_STATE_ENTER = 4,
    INTERFACE_STATE_EXIT = 5,
    INTERFACE_STATE_COUNT = 6,
    INTERFACE_STATE_HIDDEN = 100
} InterfaceObjectState;

/* InterfaceObjectDesc.kind */
enum InterfaceObjectKind {
    IKIND_IMAGE = 0, IKIND_TEXT = 1, IKIND_DIALOG = 2, IKIND_VECTOR_LINES = 3, IKIND_POLYLINE = 4,
    IKIND_CHILD = 6, IKIND_PLAYER_CHILD = 7, IKIND_GRID_BOX = 10, IKIND_GUIDE_LINE = 11, IKIND_DEBUG_VARS = 12
};

typedef struct InterfaceObjectDesc {
    u8 source;          /* 0x00 InterfaceObject.source */
    u8 kind;            /* 0x01 enum InterfaceObjectKind */
    u8 pad02[4];
    u8 pressable;       /* 0x06 */
    u8 pad07;
    u8 selectable;      /* 0x08 */
    u8 playerPort;      /* 0x09 ISRC_PLAYER child interfaces: 1-4 */
    u16 id;             /* 0x0A */
    s16 parentOffset;   /* 0x0C relative index of the parent object, 0 none */
    u8 pad0E[2];
    u32 chained;        /* 0x10 vector lines: each starts where the last ended */
    void *data;         /* 0x14 per kind: InterfaceTextDef, InterfaceImageDef, ... */
    s32 firstState[INTERFACE_STATE_COUNT]; /* 0x18 first state entry for each state, -1 none */
    f32 alignX;         /* 0x30 -1 left .. 1 right */
    f32 alignY;         /* 0x34 */
    u8 pad38[4];
    InterfaceDesc **child; /* 0x3C IKIND_CHILD */
    u8 *useValue;       /* 0x40 ISRC_CALLBACK: show the handler's value */
    InterfaceSelectInfo *select; /* 0x44 */
    InterfaceConditionSet *conditions; /* 0x48 */
    u8 pad4C[0x14];
    InterfaceKeyTracks *tracks; /* 0x60 */
    u32 numStates;      /* 0x64 */
    InterfaceStateEntry *states; /* 0x68 */
} InterfaceObjectDesc;  /* 0x6C */

/* IKIND_IMAGE data */
#define IIMAGE_TEXTURE  0
#define IIMAGE_GEOMETRY 1
#define IIMAGE_ANIMATED 3
typedef struct InterfaceImageDef {
    u8 type;            /* 0x00 IIMAGE_* */
    u8 quadFlags;       /* 0x01 */
    u8 pad02[2];
    u32 resource;       /* 0x04 texture or geometry */
    u8 pad08[8];
    struct InterfaceTextureList *frames; /* 0x10 IIMAGE_ANIMATED */
} InterfaceImageDef;

/* A flip-book, or (useVar) a texture picked by an interface variable. */
typedef struct InterfaceTextureList {
    u32 count;          /* 0x0 */
    u32 *textures;      /* 0x4 */
    u32 duration;       /* 0x8 */
    u8 useVar;          /* 0xC */
    u8 pad0D;
    u16 var;            /* 0xE */
} InterfaceTextureList;

/* IKIND_POLYLINE data: lines through points, each drawn in the mix of the point's and the object's colour. */
typedef struct InterfacePolyPoint {
    f32 x, y, z, w;     /* 0x00 */
    u8 r, g, b, a;      /* 0x10 */
    u8 pad14[0xC];
} InterfacePolyPoint;   /* 0x20 */

typedef struct InterfacePolyline {
    u32 count;          /* 0x0 */
    InterfacePolyPoint *points; /* 0x4 */
    u8 lineMode;        /* 0x8 Gfx_Add2DFXLine mode */
} InterfacePolyline;

/* Typing sound of a font. */
typedef struct InterfaceTypeSound {
    u8 pad00[8];
    f32 volume;         /* 0x08 */
    f32 pitchMin;       /* 0x0C */
    f32 pitchMax;       /* 0x10 */
    u32 sample;         /* 0x14 */
} InterfaceTypeSound;

typedef struct FontCharSpacing {
    u8 ch;
    u8 pad01[3];
    f32 spacingWidth;
    f32 spacingAdvance;
} FontCharSpacing;

/* A font and how text in it is typed out. */
typedef struct FontDef {
    u32 texture;        /* 0x00 */
    InterfaceTypeSound *typeSound; /* 0x04 */
    u8 pad08;
    u8 height;          /* 0x09 */
    u8 width;           /* 0x0A */
    u8 type;            /* 0x0B */
    u8 pad0C[8];
    s32 charDelay;      /* 0x14 ms per typed character, 0 = shown at once */
    ScaleKeyList scaleKeys; /* 0x18 */
    u32 numChars;       /* 0x20 */
    FontCharSpacing *chars; /* 0x24 */
    f32 spaceWidth;     /* 0x28 */
} FontDef;

/* Text picked from a list by an interface variable (or by the handler's event). */
typedef struct InterfaceTextList {
    u32 count;          /* 0x0 */
    u32 **texts;        /* 0x4 */
    u8 useVar;          /* 0x8 */
    u8 pad9;
    u16 var;            /* 0xA */
} InterfaceTextList;

/* IKIND_TEXT data */
typedef struct InterfaceTextDef {
    u32 *text;          /* 0x00 the string's source */
    FontDef *font;      /* 0x04 */
    InterfaceTextList *list; /* 0x08 */
    u8 pad0C[2];
    u8 align;           /* 0x0E */
    u8 boxed;           /* 0x0F laid out in a box of boxWidth x boxHeight */
    u8 useList;         /* 0x10 */
    u8 justify;         /* 0x11 */
    u8 paragraph;       /* 0x12 */
    u8 pad13;
    u16 boxWidth;       /* 0x14 */
    u16 boxHeight;      /* 0x16 */
    f32 lineSpacing;    /* 0x18 */
} InterfaceTextDef;

/* IKIND_GRID_BOX data (a debug grid). */
typedef struct InterfaceGridBoxDef {
    u32 width;          /* 0x00 */
    u32 height;         /* 0x04 */
    u32 columns;        /* 0x08 */
    u32 rows;           /* 0x0C */
    FontDef *font;      /* 0x10 */
} InterfaceGridBoxDef;

/* IKIND_DEBUG_VARS data */
typedef struct InterfaceDebugVarsDef {
    u8 pad00[4];
    FontDef *font;      /* 0x04 */
} InterfaceDebugVarsDef;

/* Dialog (IKIND_DIALOG): lines spoken by speakers. */
typedef struct DialogAnim {
    u32 count;          /* 0x0 the start of a TextureTrack */
    TextureKey *keys;   /* 0x4 */
    u32 frameTime;      /* 0x8 ms per frame */
    u8 pad0C[4];
} DialogAnim;
/* ExtractTextureKey track */

#define SPEAKER_IDLE      0
#define SPEAKER_START     1  /* the line has started: start talking */
#define SPEAKER_TALKING   2
#define SPEAKER_STOPPING  3
#define SPEAKER_STOPPED   4
#define SPEAKER_SPECIAL   5  /* play the special animation once */

typedef struct DialogSpeaker {
    u32 *name;          /* 0x00 */
    u32 *title;         /* 0x04 */
    FontDef *font;      /* 0x08 */
    u32 *color;         /* 0x0C */
    u32 numIdle;        /* 0x10 */
    DialogAnim *idle;   /* 0x14 */
    u32 numTalk;        /* 0x18 */
    DialogAnim *talk;   /* 0x1C */
    u8 mood;            /* 0x20 SPEAKER_* */
    u8 pad21[3];
    s32 anim;           /* 0x24 the current animation (SPEAKER_SPECIAL: its index) */
    u32 fontIndex;      /* 0x28 */
    u8 pad2C[4];
    DialogAnim *special; /* 0x30 */
    struct Vec4Words *scale; /* 0x34 */
} DialogSpeaker;

typedef struct DialogLine {
    u8 hasSpeaker;      /* 0x00 */
    u8 speakerId;       /* 0x01 */
    u8 special;         /* 0x02 play the speaker's special animation */
    u8 specialIndex;    /* 0x03 */
    u32 time;           /* 0x04 ms */
    u32 voice;          /* 0x08 voice script in the pack */
    void *voicePack;    /* 0x0C */
    u32 *text;          /* 0x10 the string's source, NULL none */
    DialogSpeaker *speaker; /* 0x14 */
    InterfaceActionList actions; /* 0x18 */
} DialogLine;           /* 0x20 */

typedef struct DialogScript {
    u32 count;
    DialogLine *lines;
} DialogScript;

/* InterfaceObject.type */
enum InterfaceObjectType {
    IOBJ_IMAGE = 0, IOBJ_ANIMATED_IMAGE = 1, IOBJ_GEOMETRY = 2, IOBJ_THING = 3, IOBJ_MODEL = 4,
    IOBJ_TEXT = 5, IOBJ_CHILD = 6, IOBJ_DIALOG = 7, IOBJ_DEBUG_VARS = 8, IOBJ_GUIDE_LINE = 9,
    IOBJ_GRID_BOX = 10, IOBJ_VECTOR_LINES = 11, IOBJ_POLYLINE = 12
};
#define INTERFACE_OBJ_TYPE_CHILD IOBJ_CHILD

/* InterfaceObject.source: what an object shows (mostly a field of the InterfaceInfo). */
enum InterfaceSource {
    ISRC_NONE = 0,
    ISRC_CALLBACK = 2,          /* asks the handler */
    ISRC_PLAYER = 3,            /* belongs to one player (InterfaceObjectDesc.playerPort) */
    ISRC_CAMERA = 4,            /* 3D reference point; sets the projection fov */
    ISRC_INFO_24 = 5,
    ISRC_INFO_28 = 6,
    ISRC_RADAR = 7,
    ISRC_COMPASS = 8,
    ISRC_HEALTH = 10,
    ISRC_NITRO = 11,
    ISRC_SPEED = 12,
    ISRC_HEIGHT = 13,
    ISRC_INFO_1C = 14,
    ISRC_INFO_30 = 15,
    ISRC_COUNT_TEXT = 16,
    ISRC_SCORE_MESSAGE = 17,
    ISRC_FAIL_MESSAGE = 18,
    ISRC_MESSAGE_60 = 19,
    ISRC_FLAG_82 = 20,
    ISRC_FLAG_81 = 21,
    ISRC_MAP = 0x1E,
    ISRC_TARGET_ARROW = 0x1F,
    ISRC_CHILD_NO_HANDLER = 0x20,
    ISRC_DIALOG_TEXT = 0x21,
    ISRC_DIALOG_FACE = 0x22,
    ISRC_DIALOG_NAME = 0x23,
    ISRC_DIALOG_TITLE = 0x24,
    ISRC_MISSION_OBJECTIVE = 0x34,
    ISRC_COLOR = 40,
    ISRC_COUNTER_FIRST = 41,    /* .. 48: InterfaceInfo.counters */
    ISRC_COUNTER_LAST = 48,
    ISRC_MESSAGE_64 = 49,
    ISRC_WORLD_TIME = 50,
    ISRC_WORLD_SCORE = 51,
    ISRC_PICKUP_MESSAGE = 60,
    ISRC_STUNT_MESSAGE = 61,
    ISRC_STATUS = 62,
    ISRC_CLEAR_TEXT = 0x40,
    ISRC_PLAYER_MESSAGE_1 = 65,
    ISRC_PLAYER_MESSAGE_2 = 66,
    ISRC_PLAYER_MESSAGE_3 = 67,
    ISRC_COLOR_R = 70,
    ISRC_COLOR_G = 71,
    ISRC_COLOR_B = 72,
    ISRC_COLOR_A = 73,
    ISRC_WEAPON_ICON = 80,
    ISRC_WEAPON_NAME = 81,
    ISRC_AMMO_PERCENT = 82,
    ISRC_ICON_2 = 83,
    ISRC_AMMO_STEP = 84,
    ISRC_ICON_3 = 86,
    ISRC_RANDOM_NUMBER = 91,
    ISRC_RANDOM_COUNTER = 92,
    ISRC_MEMCARD_FILE = 100,
    ISRC_LEVEL_DETAILS = 101,
    ISRC_VOLUME_D0 = 102,
    ISRC_VOLUME_CF = 103,
    ISRC_CONTROLLER_CONFIG = 104
};

#define INTERFACE_TEXT_MAX 0x80

typedef struct InterfaceObject {
    ColorKeyState color;        /* 0x000 color.color is the drawn colour */
    ScaleKeyState scale;        /* 0x030 */
    ScaleKeyState position;     /* 0x060 screen x, y, depth */
    ScaleKeyState rotation;     /* 0x090 degrees */
    UVTracker uv;               /* 0x0C0 */
    ActiveKeyState active;      /* 0x11C active.out: drawn */
    TextureKeyState frame;      /* 0x128 IOBJ_ANIMATED_IMAGE */
    u8 pad134[0xC];
    ScaleKeyState textScale;    /* 0x140 textScale.scale[0]: the font scale */
    ScaleKeyState textKeys2;    /* 0x170 */
    u32 *textSource;            /* 0x1A0 pointer to the string pointer */
    char *text;                 /* 0x1A4 NULL: textBuf */
    u16 textLen;                /* 0x1A8 */
    u16 textShown;              /* 0x1AA characters typed out so far */
    s32 textDelay;              /* 0x1AC ms until the next character, 0 = no typing */
    u8 font;                    /* 0x1B0 */
    u8 paragraph;               /* 0x1B1 */
    u8 pad1B2[0xE];
    char textBuf[INTERFACE_TEXT_MAX]; /* 0x1C0 */
    u8 hidden;                  /* 0x240 */
    u8 quadFlags;               /* 0x241 */
    u8 pad242;
    u8 type;                    /* 0x243 enum InterfaceObjectType */
    u8 thingCreated;            /* 0x244 */
    u8 source;                  /* 0x245 enum InterfaceSource */
    u8 state;                   /* 0x246 InterfaceObjectState */
    u8 selectTimerDone;         /* 0x247 */
    u8 textDirty;               /* 0x248 */
    u8 rndFalling;              /* 0x249 ISRC_RANDOM_COUNTER */
    u16 texture;                /* 0x24A 0xFFFF: none */
    u8 pad24C[4];
    s32 sound;                  /* 0x250 -1 none */
    InterfaceStateAnim *anim;   /* 0x254 the current state's, NULL none */
    void *data;                 /* 0x258 InterfaceObjectDesc.data (per type) */
    InterfaceObjectDesc *desc;  /* 0x25C */
    struct InterfaceObject *parent; /* 0x260 copies its position and rotation */
    struct InterfaceObject *container; /* 0x264 child interfaces: the object that holds them */
    void *geometry;             /* 0x268 IOBJ_GEOMETRY */
    void *thing;                /* 0x26C IOBJ_THING / IOBJ_MODEL */
    u32 childInterface;         /* 0x270 IOBJ_CHILD */
    u32 selectTimer;            /* 0x274 ms */
    f32 rndValue;               /* 0x278 ISRC_RANDOM_* */
    s32 rndTimer;               /* 0x27C */
    f32 rndTarget;              /* 0x280 */
    f32 rndStep;                /* 0x284 */
    struct PhysicalObject *linkedThing; /* 0x288 drawn over the object (InterfaceManager_LinkThingToObject) */
    s32 listIndex;              /* 0x28C the text/texture list entry shown */
    char savedText[0x34];       /* 0x290 ISRC_MISSION_OBJECTIVE: the template */
    u32 line;                   /* 0x2C4 IOBJ_DIALOG */
    s32 lineTimer;              /* 0x2C8 */
    u8 pad2CC[4];
    u32 voice;                  /* 0x2D0 */
    void *voiceSound;           /* 0x2D4 */
    s8 newLine;                 /* 0x2D8 */
    s8 voiceStarted;            /* 0x2D9 */
    u8 pad2DA[2];
    DialogSpeaker *speaker;     /* 0x2DC */
    u8 speakerMood;             /* 0x2E0 */
    u8 pad2E1[3];
    s32 speakerTimer;           /* 0x2E4 */
    TextureKeyState speakerFrame; /* 0x2E8 */
    u8 pad2F4[4];
    u32 colorValue;             /* 0x2F8 ISRC_COLOR */
    s32 allocIndex;             /* 0x2FC index in g_MasterInterfaceObjectList */
} InterfaceObject;              /* 0x300 */

/* A block of g_MasterInterfaceObjectList handed to an interface (g_objectAllocations). */
typedef struct InterfaceAllocation {
    s32 start;          /* 0x0 first object */
    u32 count;          /* 0x4 */
    s8 free;            /* 0x8 */
    u8 pad9[3];
} InterfaceAllocation;
#define INTERFACE_MAX_OBJECTS     500  /* g_MasterInterfaceObjectList */
#define INTERFACE_MAX_ALLOCATIONS 28   /* g_objectAllocations */

/* Analog-stick auto-repeat of one direction. */
typedef struct InterfaceStickDir {
    s8 held;            /* 0x0 */
    s8 repeat;          /* 0x1 fired this frame (cleared after the interface handles input) */
    s16 holdMs;         /* 0x2 */
} InterfaceStickDir;

/* InterfaceStick.dir */
#define STICK_UP    0
#define STICK_DOWN  1
#define STICK_RIGHT 2
#define STICK_LEFT  3
typedef struct InterfaceStick {
    InterfaceStickDir dir[4];
} InterfaceStick;       /* 0x10 per controller */

/* Interface.loadState */
#define INTERFACE_LOAD_INTRO   0
#define INTERFACE_LOAD_OUTRO   1
#define INTERFACE_LOAD_ACTIVE  2
#define INTERFACE_LOAD_PRESSED 3

typedef struct Interface {
    u32 numObjects;             /* 0x000 0: the slot is free */
    u32 loadState;              /* 0x004 INTERFACE_LOAD_* */
    struct Player *owner;       /* 0x008 */
    InterfaceObject *focus;     /* 0x00C the selected object */
    u32 timer;                  /* 0x010 ms left of the intro/outro */
    u32 sound;                  /* 0x014 -1 none */
    f32 idleTimer;              /* 0x018 */
    InterfaceEvent *idleEvent;  /* 0x01C */
    InterfaceDesc *desc;        /* 0x020 */
    InterfaceDesc *next;        /* 0x024 the screen to go to after the outro */
    InterfaceDesc *history[INTERFACE_HISTORY_MAX]; /* 0x028 */
    u8 pad058[8];
    f32 offset[3];              /* 0x060 added to every object's position */
    u8 pad06C[4];
    u8 historyFocus[INTERFACE_HISTORY_MAX]; /* 0x070 the selection on each screen */
    u8 nextFlags;               /* 0x07C INTERFACE_EXIT_* */
    u8 index;                   /* 0x07D */
    u8 hasGeometry;             /* 0x07E */
    u8 isChild;                 /* 0x07F drawn by its container object */
    u8 historyDepth;            /* 0x080 */
    u8 goingBack;               /* 0x081 */
    u8 hasOffset;               /* 0x082 */
    u8 paused;                  /* 0x083 */
    u8 inputSet;                /* 0x084 */
    u8 hidden;                  /* 0x085 */
    u8 pad086[2];
    InterfaceObject *objects;   /* 0x088 */
    s32 port;                   /* 0x08C controller, -1 any, -2 none */
    InterfaceHandler callback;  /* 0x090 */
    InterfaceHandler infoCallback; /* 0x094 */
    s32 vars[INTERFACE_MAX_VARS]; /* 0x098 */
    u32 numVars;                /* 0x110 */
    u8 player;                  /* 0x114 */
    s8 playerChild;             /* 0x115 IKIND_PLAYER_CHILD */
    InterfaceStick sticks[4];   /* 0x116 */
    u8 pad156[2];
    InterfaceObject *dialog;    /* 0x158 */
    s32 parent;                 /* 0x15C index of the containing interface */
    s8 inputLocked;             /* 0x160 */
    s8 unlockInput;             /* 0x161 */
    u8 pad162[2];
    f32 settleTimer;            /* 0x164 ms before input is taken */
    s8 navigating;              /* 0x168 */
    u8 pad169[7];
} Interface;                    /* 0x170 */

/* What a HUD owner (Player_GetInterfaceInfo) or an info callback fills in. */
typedef struct InterfaceInfo {
    u32 id;                     /* 0x00 the interface */
    u32 hudLayout;              /* 0x04 */
    u32 hudX;                   /* 0x08 */
    u32 hudY;                   /* 0x0C */
    u32 health;                 /* 0x10 percent */
    u32 speed;                  /* 0x14 */
    u32 engineSpeed;            /* 0x18 */
    u32 value1C;                /* 0x1C */
    f32 nitro;                  /* 0x20 */
    f32 value24;                /* 0x24 */
    f32 value28;                /* 0x28 */
    f32 heightGauge;            /* 0x2C */
    u32 value30;                /* 0x30 */
    u8 weaponActive;            /* 0x34 */
    u8 showIcon2;               /* 0x35 */
    u8 showIcon3;               /* 0x36 */
    u8 pad37;
    u32 ammoPercent;            /* 0x38 */
    u32 ammoStep;               /* 0x3C */
    u32 *pickupMessage;         /* 0x40 text sources */
    u32 *stuntMessage;          /* 0x44 */
    u32 *scoreMessage;          /* 0x48 */
    u32 *failMessage;           /* 0x4C */
    u8 pad50[0xC];
    u32 *numberText;            /* 0x5C */
    u32 *message60;             /* 0x60 */
    u32 *message64;             /* 0x64 */
    u32 *weaponName;            /* 0x68 */
    u16 weaponIcon;             /* 0x6C */
    u16 icon2;                  /* 0x6E */
    u16 icon3;                  /* 0x70 */
    u8 pad72[2];
    union {
        char countText[0xC];    /* 0x74 ISRC_COUNT_TEXT */
        struct {
            u8 pad74[8];
            f32 *compassMatrix; /* 0x7C ISRC_COMPASS: a 4x4 matrix, heading from [12] and [14] */
        };
    };
    union {
        struct {
            u8 status;          /* 0x80 */
            u8 flag81;          /* 0x81 */
            u8 flag82;          /* 0x82 */
        };
        u32 *colors[0x11];      /* 0x80 ISRC_COLOR, by object id */
    };
    u16 *counters;              /* 0xC4 */
    s8 countersChanged;         /* 0xC8 */
    u8 color[4];                /* 0xC9 */
    u8 padCD[3];
} InterfaceInfo;                /* 0xD0 */

void InterfaceManager_Init(void);
void InterfaceManager_Heartbeat(void);
void InterfaceManager_Render(void);
u32 InterfaceManager_Create(s32 script, s32 ownerAddr, InterfaceHandler handler);
void InterfaceManager_SetInput(s32 id, s32 port);
void InterfaceManager_SetCallBackRoutine(s32 id, InterfaceHandler handler);
void InterfaceManager_SetInfoCallBackRoutine(s32 id, InterfaceHandler callback);
void InterfaceManager_SetRadarBlip(u16 texture);
void InterfaceManager_PauseInterface(s32 pause, s32 id);
void InterfaceManager_PauseAllInterface(u8 pause);
void InterfaceManager_EndInterface(s32 id);
void InterfaceManager_ReleaseInterface(u32 id);
void InterfaceManager_ReleaseAllUnpausedInterfaces(void);
s32 InterfaceManager_GetTotalActiveInterfaces(void);

#endif
