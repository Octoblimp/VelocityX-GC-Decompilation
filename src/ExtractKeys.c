/* Keyframe tracks: reading float, color, scale, point, active, UV, texture and sound
   keys at the current time. */

#include "common.h"
#include "colorkey.h"

typedef struct { f32 x, y, dur; u8 flag, mode; u8 pad[2]; } PKey;
typedef struct { u32 count; PKey *keys; } PKeyList;
typedef struct { f32 x, y, dx, dy, t; u16 idx, prev; u8 reset; } PKeyState;
s32 RandomAdd_s32(s32, s32);
void ExtractF32Key(u8 *, u8 *, f32);
extern f32 RandomAdd(f32, f32);
void ExtractScaleKey(u8 *, u8 *, f32);
s32 SoundManager_CreateSource(s32 keyed);
void SoundSource_Play(s32 sourceIndex);
s32 SoundAudioSample_Play(s32 sample);
void SoundAudioSample_Set(void *self, s32 mode, s32 value);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma use_lmw_stmw on

/* Advances a float keyframe animation by dt and writes the interpolated value to state->out (type 0 linear, 1 ease-out, 2 ease-in). */
void ExtractF32Key(u8 *animData, u8 *stateData, f32 dt) {
    F32KeyAnim *anim = (F32KeyAnim *)animData;
    F32KeyState *st = (F32KeyState *)stateData;
    u32 reset = 0;
    u32 i;
    f32 t;
    if (st->reset) {
        st->reset = 0;
        st->idx = 0;
        st->time = 0.0f;
        reset = 1;
    }
    if (st->idx >= anim->count) return;
    st->time += dt;
    if (reset || st->time >= anim->keys[st->idx].duration) {
        st->prev = 0;
        do {
            if (st->time < anim->keys[st->idx].duration) goto found;
            st->prev = st->idx;
            st->time -= anim->keys[st->idx].duration;
            st->idx = st->idx + 1;
        } while (st->idx < anim->count);
        for (i = 0; (u16)i < anim->count; i++) {
            if (anim->keys[(u16)i].stop) {
                st->idx = i;
                break;
            }
        }
        if (st->idx >= anim->count) {
            st->out = anim->keys[st->prev].value;
            return;
        }
found:
        st->delta = anim->keys[st->idx].value - anim->keys[st->prev].value;
        if (!anim->keys[st->idx].type) {
            t = 0.0f;
            if (anim->keys[st->idx].duration > t)
                t = 1.0f / anim->keys[st->idx].duration;
            st->delta *= t;
        }
    }
    if (!anim->keys[st->idx].type) {
        st->out = anim->keys[st->prev].value + st->delta * st->time;
        return;
    }
    t = st->time / anim->keys[st->idx].duration;
    if (anim->keys[st->idx].type == 1)
        t = 1.0f - (1.0f - t) * (1.0f - t);
    else if (anim->keys[st->idx].type == 2)
        t = t * t;
    else t = 0.0f;
    st->out = anim->keys[st->prev].value + t * st->delta;
}

/* Advances a colour-key animation by dt and writes the current interpolated
 * RGBA colour (4 bytes) into state->color. Keys are blended linearly (mode 0)
 * or with an ease-out (mode 1) / ease-in (mode 2) curve. */
void ExtractColorKey(ColorKeyList *list, ColorKeyState *state, f32 dt) {
    u32 reset = 0;
    u16 i;
    f32 w;
    ColorKey *key;
    u8 *rgba;

    if (state->reset != 0) {
        state->reset = 0;
        state->key = 0;
        state->time = 0.0f;
        reset = 1;
    }
    if (state->key >= list->count) {
        return;
    }
    state->time = state->time + dt;
    if (reset != 0 || state->time >= list->keys[state->key].time) {
        state->prevKey = 0;
        do {
            if (state->time < list->keys[state->key].time) {
                goto interp;
            }
            state->prevKey = state->key;
            state->time = state->time - list->keys[state->key].time;
            state->key++;
        } while (state->key < list->count);
        for (i = 0; i < list->count; i++) {
            if (list->keys[i].loopStart != 0) {
                state->key = i;
                break;
            }
        }
        if (state->key >= list->count) {
            *(u32 *)state->color = *(u32 *)list->keys[state->prevKey].color;
            return;
        }
interp:
        state->delta[0] = (s32)(list->keys[state->key].color[0] - list->keys[state->prevKey].color[0]);
        state->delta[1] = (s32)(list->keys[state->key].color[1] - list->keys[state->prevKey].color[1]);
        state->delta[2] = (s32)(list->keys[state->key].color[2] - list->keys[state->prevKey].color[2]);
        state->delta[3] = (s32)(list->keys[state->key].color[3] - list->keys[state->prevKey].color[3]);
        key = &list->keys[state->key];
        if (key->mode == 0) {
            w = 0.0f;
            if (key->time > 0.0f) {
                w = 1.0f / key->time;
            }
            state->delta[0] = state->delta[0] * w;
            state->delta[1] = state->delta[1] * w;
            state->delta[2] = state->delta[2] * w;
            state->delta[3] = state->delta[3] * w;
        }
    }
    key = &list->keys[state->key];
    rgba = state->color;
    if (key->mode == 0) {
        state->value[0] = state->delta[0] * state->time + list->keys[state->prevKey].color[0];
        state->value[1] = state->delta[1] * state->time + list->keys[state->prevKey].color[1];
        state->value[2] = state->delta[2] * state->time + list->keys[state->prevKey].color[2];
        state->value[3] = state->delta[3] * state->time + list->keys[state->prevKey].color[3];
        rgba[0] = state->value[0];
        rgba[1] = state->value[1];
        rgba[2] = state->value[2];
        rgba[3] = state->value[3];
        return;
    }
    w = 0.0f;
    if (key->time != w) {
        w = state->time / key->time;
    }
    if (key->mode == 1) {
        w = 1.0f - (1.0f - w) * (1.0f - w);
    } else if (key->mode == 2) {
        w = w * w;
    } else {
        w = 0.0f;
    }
    state->value[0] = w * state->delta[0] + list->keys[state->prevKey].color[0];
    state->value[1] = w * state->delta[1] + list->keys[state->prevKey].color[1];
    state->value[2] = w * state->delta[2] + list->keys[state->prevKey].color[2];
    state->value[3] = w * state->delta[3] + list->keys[state->prevKey].color[3];
    rgba[0] = state->value[0];
    rgba[1] = state->value[1];
    rgba[2] = state->value[2];
    rgba[3] = state->value[3];
}

typedef struct ScaleVec4 {
    f32 v[4];
} ScaleVec4;

typedef struct ScaleKey {
    ScaleVec4 p;
    u8 flag;
    u8 mode;
    u8 pad12[2];
    f32 time;
    u8 pad18[8];
} ScaleKey;

typedef struct ScaleTrack {
    u32 count;
    ScaleKey *keys;
} ScaleTrack;

typedef struct ScaleState {
    ScaleVec4 p;
    f32 d[3];
    f32 t;
    u16 cur;
    u16 next;
    u8 reset;
} ScaleState;

/* Advances a scale-keyframe track by dt and writes the interpolated scale into
   the state. Key modes: 0 = linear, 1 = ease-out, 2 = ease-in. */
void ExtractScaleKey(u8 *trackData, u8 *stateData, f32 dt) {
    ScaleTrack *track = (ScaleTrack *)trackData;
    ScaleState *st = (ScaleState *)stateData;
    u32 justReset = 0, i;
    f32 s;
    ScaleKey *key;

    if (st->reset) {
        st->reset = 0;
        st->cur = 0;
        st->t = 0.0f;
        justReset = 1;
    }
    if (st->cur >= track->count) {
        return;
    }
    st->t += dt;
    if (justReset || (st->t >= track->keys[st->cur].time)) {
        st->next = 0;
        do {
            if (st->t < track->keys[st->cur].time) {
                goto found;
            }
            st->next = st->cur;
            st->t -= track->keys[st->cur].time;
            st->cur++;
        } while (st->cur < track->count);
        for (i = 0; (u16)i < track->count; i++) {
            if (track->keys[(u16)i].flag) {
                st->cur = i;
                break;
            }
        }
        if (st->cur >= track->count) {
            st->p = track->keys[st->next].p;
            return;
        }
found:
        st->d[0] = track->keys[st->cur].p.v[0] - track->keys[st->next].p.v[0];
        st->d[1] = track->keys[st->cur].p.v[1] - track->keys[st->next].p.v[1];
        st->d[2] = track->keys[st->cur].p.v[2] - track->keys[st->next].p.v[2];
        key = &track->keys[st->cur];
        if (key->mode == 0) {
            s = 0.0f;
            if (key->time > s) {
                s = 1.0f / key->time;
            }
            st->d[0] *= s;
            st->d[1] *= s;
            st->d[2] *= s;
        }
    }
    if (track->keys[st->cur].mode == 0) {
        st->p.v[0] = track->keys[st->next].p.v[0] + st->d[0] * st->t;
        st->p.v[1] = track->keys[st->next].p.v[1] + st->d[1] * st->t;
        st->p.v[2] = track->keys[st->next].p.v[2] + st->d[2] * st->t;
        return;
    }
    s = 0.0f;
    if (track->keys[st->cur].time) {
        s = st->t / track->keys[st->cur].time;
    }
    if (track->keys[st->cur].mode == 1) {
        s = 1.0f - (1.0f - s) * (1.0f - s);
    } else if (track->keys[st->cur].mode == 2) {
        s *= s;
    } else {
        s = 0.0f;
    }
    st->p.v[0] = track->keys[st->next].p.v[0] + s * st->d[0];
    st->p.v[1] = track->keys[st->next].p.v[1] + s * st->d[1];
    st->p.v[2] = track->keys[st->next].p.v[2] + s * st->d[2];
}

/* Advances a keyframed 2D point animation by dt and writes the interpolated
   position (x, y) into the state; keys can be linear, ease-out or ease-in. */
void ExtractPointKey(void *keyListArg, void *stateArg, f32 dt) {
    PKeyList *list = keyListArg;
    PKeyState *state = stateArg;
    u32 restarted = 0;
    u32 i;
    f32 blend;
    if (state->reset) {
        state->reset = 0;
        state->idx = 0;
        state->t = 0.0f;
        restarted = 1;
    }
    if (state->idx >= list->count) return;
    state->t += dt;
    if (restarted || (state->t >= list->keys[state->idx].dur)) {
        state->prev = 0;
        do {
            if (state->t < list->keys[state->idx].dur) goto found;
            state->prev = state->idx;
            state->t -= list->keys[state->idx].dur;
            state->idx = state->idx + 1;
        } while (state->idx < list->count);
        for (i = 0; ((u16)i) < list->count; i++) {
            if (list->keys[(u16)i].flag) {
                state->idx = i;
                break;
            }
        }
        if (state->idx >= list->count) {
            state->x = list->keys[state->prev].x;
            state->y = list->keys[state->prev].y;
            return;
        }
    found:
        state->dx = list->keys[state->idx].x - list->keys[state->prev].x;
        state->dy = list->keys[state->idx].y - list->keys[state->prev].y;
        if (!list->keys[state->idx].mode) {
            blend = 0.0f;
            if (list->keys[state->idx].dur > blend) {
                blend = 1.0f / list->keys[state->idx].dur;
            }
            state->dx *= blend;
            state->dy *= blend;
        }
    }
    if (!list->keys[state->idx].mode) {
        state->x = list->keys[state->prev].x + (state->dx * state->t);
        state->y = list->keys[state->prev].y + (state->dy * state->t);
        return;
    }
    blend = state->t / list->keys[state->idx].dur;
    if (list->keys[state->idx].mode == 1) {
        blend = 1.0f - (1.0f - blend) * (1.0f - blend);
    } else if (list->keys[state->idx].mode == 2) {
        blend = blend * blend;
    } else {
        blend = 0.0f;
    }
    state->x = list->keys[state->prev].x + (blend * state->dx);
    state->y = list->keys[state->prev].y + (blend * state->dy);
}


/* Advances a keyframe track's playback by dt seconds: consumes finished keys, wraps to the
   first active key at the end of the track, and outputs the id of the key just played. */
void ExtractActiveKey(ActiveKeyTrack *track, ActiveKeyState *s, f32 dt)
{
    u32 justReset;
    u16 i;

    justReset = 0;
    if (s->reset != 0) {
        s->reset = 0;
        s->cur = 0;
        s->time = 0.0f;
        justReset = 1;
    }
    if (s->cur < track->count) {
        s->time = s->time + dt;
        if (justReset == 0 && !(s->time >= track->keys[s->cur].dur)) {
            return;
        }
        s->prev = 0;
        while (1) {
            if (s->time < track->keys[s->cur].dur) {
                break;
            }
            s->prev = s->cur;
            s->time = s->time - track->keys[s->cur].dur;
            s->cur++;
            if (s->cur >= track->count) {
                for (i = 0; i < track->count; i++) {
                    if (track->keys[i].active != 0) {
                        s->cur = i;
                        break;
                    }
                }
                if (s->cur >= track->count) {
                    s->out = track->keys[s->prev].id;
                    return;
                }
                break;
            }
        }
        s->out = track->keys[s->prev].id;
    }
}


/* Advances a UV animation tracker by dt: steps through the key set's keys by duration, then interpolates (linear, ease-out or ease-in by key mode) into tracker->cur. */
void ExtractUVKey(UVKeySet *set, UVTracker *trk, f32 dt)
{
  u32 justReset = 0;
  u32 i;
  f32 t;
  if (trk->reset)
  {
    trk->reset = 0;
    trk->idx = 0;
    trk->time = 0.0f;
    justReset = 1;
  }
  if (trk->idx >= set->count)
  {
    return;
  }
  trk->time += dt;
  if (justReset || (trk->time >= set->keys[trk->idx].dur))
  {
    trk->prev = 0;
    do
    {
      if (trk->time < set->keys[trk->idx].dur)
      {
        goto found;
      }
      trk->prev = trk->idx;
      trk->time -= set->keys[trk->idx].dur;
      trk->idx = trk->idx + 1;
    }
    while (trk->idx < set->count);
    for (i = 0; ((u16) i) < set->count; i++)
    {
      if (set->keys[(u16) i].skip)
      {
        trk->idx = i;
        break;
      }
    }

    if (trk->idx >= set->count)
    {
      trk->cur = set->keys[trk->prev];
      return;
    }
    found:
    trk->delta[0] = set->keys[trk->idx].v[0] - set->keys[trk->prev].v[0];

    trk->delta[1] = set->keys[trk->idx].v[1] - set->keys[trk->prev].v[1];
    trk->delta[6] = set->keys[trk->idx].v[6] - set->keys[trk->prev].v[6];
    trk->delta[7] = set->keys[trk->idx].v[7] - set->keys[trk->prev].v[7];
    if (!set->keys[trk->idx].mode)
    {
      t = 0.0f;
      if (set->keys[trk->idx].dur > t)
      {
        t = 1.0f / set->keys[trk->idx].dur;
      }
      trk->delta[0] *= t;
      trk->delta[1] *= t;
      trk->delta[6] *= t;
      trk->delta[7] *= t;
    }
  }
  if (!set->keys[trk->idx].mode)
  {
    trk->cur.v[0] = set->keys[trk->prev].v[0] + (trk->delta[0] * trk->time);
    trk->cur.v[1] = set->keys[trk->prev].v[1] + (trk->delta[1] * trk->time);
    trk->cur.v[6] = set->keys[trk->prev].v[6] + (trk->delta[6] * trk->time);
    trk->cur.v[7] = set->keys[trk->prev].v[7] + (trk->delta[7] * trk->time);
    return;
  }
  t = trk->time / set->keys[trk->idx].dur;
  if (set->keys[trk->idx].mode == 1)
  {
    t = 1.0f - (1.0f - t) * (1.0f - t);
  }
  else
    if (set->keys[trk->idx].mode == 2)
  {
    t = t * t;
  }
  else
  {
    t = 0.0f;
  }
  trk->cur.v[0] = set->keys[trk->prev].v[0] + (t * trk->delta[0]);
  trk->cur.v[1] = set->keys[trk->prev].v[1] + (t * trk->delta[1]);
  trk->cur.v[2] = set->keys[trk->prev].v[2] + (t * trk->delta[2]);
  trk->cur.v[3] = set->keys[trk->prev].v[3] + (t * trk->delta[3]);
  trk->cur.v[4] = set->keys[trk->prev].v[4] + (t * trk->delta[4]);
  trk->cur.v[5] = set->keys[trk->prev].v[5] + (t * trk->delta[5]);
  trk->cur.v[6] = set->keys[trk->prev].v[6] + (t * trk->delta[6]);
  trk->cur.v[7] = set->keys[trk->prev].v[7] + (t * trk->delta[7]);
}

/* Advances a texture key track by dt into a per-object texture state: on reset it restarts the track, and each time the key's time passes its duration it moves to the next key's texture. */
void ExtractTextureKey(TextureTrack *track, TextureKeyState *state, f32 dt)
{
    if (state->reset) {
        if (track->count == 0) {
            state->texture = 0;
            return;
        }
        state->texture = track->keys[0].texture;
        state->keyIndex = 0;
        state->time = 0.0f;
        state->reset = 0;
    }
    state->time += dt;
    if (state->time >= (f32)track->duration) {
        state->keyIndex++;
        if (state->keyIndex == track->count)
            state->keyIndex = 0;
        state->texture = track->keys[state->keyIndex].texture;
        state->time -= (f32)track->duration;
    }
}

void SoundSource_Set(s32, s32, void *);
typedef struct SndDef { u8 type; u8 pad1[2]; u8 keyed; u8 pad4[4]; f32 vol; f32 pitchMin; f32 pitchMax; s32 id; void **extra; } SndDef;
typedef struct SndEntry { f32 time; u8 isKey; u8 pad5[3]; u32 count; SndDef **defs; } SndEntry;
typedef struct SndSeq { u32 count; SndEntry *entries; } SndSeq;
typedef struct SndState { u32 zero; u16 idx; u16 last; f32 time; u8 reset; } SndState;
/* Advances a sound sequence by dt: fires every entry whose time has elapsed (sample or
   3D source, with random variant and pitch), then rewinds to the next key entry.
   Returns the keyed source handle, -1 if none was started, or -2 when the sequence is over. */
s32 ExtractSoundKey(SndSeq *seq, SndState *state, void *pos, f32 dt) {
    u32 justReset = 0;
    s32 keyHandle = -1;
    u16 i;
    u32 variantCount;
    SndDef *snd;
    f32 pitch;
    s32 idTmp;
    f32 pitchTmp;
    f32 zeroTime;
    state->zero = 0;
    if (state->reset != 0) {
        state->reset = 0;
        justReset = 1;
        zeroTime = 0.0f;
        state->idx = 0;
        state->time = zeroTime;
    }
    if (state->idx >= seq->count) return -2;
    state->time += dt;
    if (justReset != 0 || state->time >= seq->entries[state->idx].time) {
        state->last = 0;
        while (1) {
            i = state->idx;
            if (state->time < seq->entries[i].time) goto done;
            state->last = i;
            variantCount = seq->entries[state->idx].count;
            if (variantCount != 0) {
                s32 variant = RandomAdd_s32(0, variantCount);
                snd = seq->entries[state->idx].defs[variant];
                if (snd != 0) {
                    if (snd->type == 1) {
                        s32 sample = SoundAudioSample_Play(snd->id);
                        pitch = RandomAdd(snd->pitchMin, snd->pitchMax);
                        SoundAudioSample_Set((void *)sample, 0, (s32)(32767.0f * snd->vol));
                        SoundAudioSample_Set((void *)sample, 1, (s32)(65536.0f * pitch));
                    } else {
                        s32 src = SoundManager_CreateSource(snd->keyed);
                        idTmp = snd->id;
                        pitchTmp = RandomAdd(snd->pitchMin, snd->pitchMax);
                        SoundSource_Set(src, 8, &idTmp);
                        SoundSource_Set(src, 5, pos);
                        SoundSource_Set(src, 0, &snd->vol);
                        SoundSource_Set(src, 1, &pitchTmp);
                        if (snd->type == 0) {
                            SoundSource_Set(src, 2, snd->extra);
                            SoundSource_Set(src, 3, (u8 *)snd->extra + 4);
                        }
                        SoundSource_Play(src);
                        if (snd->keyed != 0) keyHandle = src;
                    }
                }
            }
            state->time -= seq->entries[state->idx].time;
            state->idx++;
            if (state->idx >= seq->count) break;
        }
        for (i = 0; i < seq->count; i++) {
            if (seq->entries[i].isKey != 0) {
                state->idx = i;
                break;
            }
        }
        if (state->idx >= seq->count) {
            if (keyHandle >= 0) return keyHandle;
            return -2;
        }
    }
done:
    return keyHandle;
}
