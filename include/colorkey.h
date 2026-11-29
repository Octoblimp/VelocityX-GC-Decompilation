#ifndef COLORKEY_H
#define COLORKEY_H

#include "common.h"

/* Colour animation: a list of RGBA keys, played through a ColorKeyState. */

typedef struct ColorKey {
    u8 color[4];  /* 0x0 */
    u8 loopStart; /* 0x4 nonzero: playback loops back to this key */
    u8 mode;      /* 0x5 0 linear, 1 ease out, 2 ease in */
    u8 pad6[2];
    f32 time;     /* 0x8 */
} ColorKey;

typedef struct ColorKeyList {
    u32 count;     /* 0x0 */
    ColorKey *keys; /* 0x4 */
} ColorKeyList;

typedef struct ColorKeyState {
    f32 delta[4];  /* 0x00 */
    f32 value[4];  /* 0x10 */
    f32 time;      /* 0x20 */
    u8 color[4];   /* 0x24 the current colour */
    u16 key;       /* 0x28 */
    u16 prevKey;   /* 0x2A */
    u8 reset;      /* 0x2C set to restart from the first key */
    u8 pad2D[3];
} ColorKeyState;

/* Scale animation: the same idea for an xyz scale (ExtractScaleKey). */
typedef struct ScaleKeyList {
    u32 count;     /* 0x0 */
    void *keys;    /* 0x4 */
} ScaleKeyList;

typedef struct ScaleKeyState {
    f32 scale[4];  /* 0x00 the current scale */
    f32 delta[3];  /* 0x10 */
    f32 time;      /* 0x1C */
    u16 key;       /* 0x20 */
    u16 prevKey;   /* 0x22 */
    u8 reset;      /* 0x24 set to restart from the first key */
    u8 pad25[0xB];
} ScaleKeyState;

/* Float animation (ExtractF32Key): `out` is the current value. */
typedef struct F32KeyFrame {
    f32 value;     /* 0x0 */
    u8 stop;       /* 0x4 nonzero: playback loops back to this key */
    u8 type;       /* 0x5 0 linear, 1 ease out, 2 ease in */
    u8 pad[2];
    f32 duration;  /* 0x8 */
} F32KeyFrame;
typedef struct F32KeyAnim { u32 count; F32KeyFrame *keys; } F32KeyAnim;
typedef struct F32KeyState {
    f32 out;       /* 0x00 */
    f32 delta;     /* 0x04 */
    f32 time;      /* 0x08 */
    u16 idx;       /* 0x0C */
    u16 prev;      /* 0x0E */
    u8 reset;      /* 0x10 set to restart from the first key */
    u8 pad11[3];
} F32KeyState;

/* On/off animation (ExtractActiveKey): `out` is the current key's flag. */
typedef struct ActiveKeyEntry { u8 id; u8 active; u8 pad[2]; f32 dur; } ActiveKeyEntry;
typedef struct ActiveKeyTrack { u32 count; ActiveKeyEntry *keys; } ActiveKeyTrack;
typedef struct ActiveKeyState { f32 time; u16 cur; u16 prev; u8 out; u8 reset; } ActiveKeyState;

/* Texture-coordinate animation (ExtractUVKey). */
typedef struct UVKey { f32 v[8]; u8 skip; u8 mode; u8 pad[2]; f32 dur; } UVKey;
typedef struct UVKeySet { u32 count; UVKey *keys; } UVKeySet;
typedef struct UVTracker { UVKey cur; f32 delta[10]; f32 time; u16 idx; u16 prev; u8 reset; } UVTracker;

/* Texture flip-book (ExtractTextureKey): `texture` is the current frame. */
typedef struct TextureKey { u32 texture; } TextureKey;
typedef struct TextureTrack { u32 count; TextureKey *keys; u32 duration; } TextureTrack;
typedef struct TextureKeyState { u16 texture; u16 keyIndex; f32 time; u8 reset; } TextureKeyState;

void ExtractColorKey(ColorKeyList *list, ColorKeyState *state, f32 dt);

#endif
