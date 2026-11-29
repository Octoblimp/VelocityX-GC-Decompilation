/* Particle: the particle manager (GX and sprite particles). */

#include "common.h"
#include "gfx.h"
#include "particle.h"

extern void ParticleManager_Heartbeat(void);
extern void AccumulateVector(void *, void *, void *, f32);
void ParticleManager_Init(void);
void ParticleSprite_Render(u8 *);
typedef struct CoronaColor { u8 r, g, b, a; } CoronaColor;
void RandomNumberGenerator_GetRandomVector(void *);
f32 RandomAdd(f32, f32);
extern f32 Zero;
extern u8 g_zeroVector[];
s32 RandomAdd_s32(s32, s32);
void ExtractF32Key(F32KeyAnim *, F32KeyState *, f32);
extern u32 g_iDeltaTimeMS;
extern f32 g_fDeltaTimeMS;
extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];
f32 Gfx_GetMinCameraDistSquared(void *);
s32 ViewManager_GetViewFormat(void);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
extern u8 g_bFreezeWorld;
void *ThingManager_DARYL_CreateThing(s32, void *);
u32 SoundSequence_Play();
void ExtractScaleKey(ScaleKeyList *, ScaleKeyState *, f32);
void RayHitsTerrain(s32 start, s32 end, s32 t, s32 hitInfo);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void LineManager_Add(u8 *emitterData, u8 *pos, u8 *vel, u8 *accel);
extern u8 g_particleManager[441008];

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

extern s32 g_numParticlesCreatedThisFrame;
extern s8 g_particleGroupToggle;
void RandomNumberGenerator_GetRandomQuaternion(void *);
/* Resets the particle manager: sets the 0xC flag bits on every GX particle and
   sprite particle, clears the per-group counters and the frame creation count. */
void ParticleManager_Init(void) {
    u32 group;
    u32 i;
    ParticleManager *mgr = (ParticleManager *)g_particleManager;

    for (group = 0; group < 3; group++) {
        for (i = 0; i < 0x280; i++) {
            mgr->groups[group].particles[i].flags |= PARTICLE_STOPPED | PARTICLE_DEAD;
        }
        mgr->groups[group].count = 0;
        mgr->groups[group].cursor = 0;
    }

    for (i = 0; i < 0x200; i++) {
        mgr->sprites[i].flags |= PARTICLE_STOPPED | PARTICLE_DEAD;
    }

    mgr->spriteCursor = 0;
    g_numParticlesCreatedThisFrame = 0;
}

/* Limits lower-priority creature particles as the per-frame particle count rises. */
s8 ParticleManager_CanCreatureParticle(u8 *particleDef) {
    u32 particlesCreated = g_numParticlesCreatedThisFrame + 1;
    g_numParticlesCreatedThisFrame = particlesCreated;
    if (particlesCreated <= 11) {
        return 1;
    }
    if (particlesCreated <= 21) {
        return ((ParticleDef *)particleDef)->priority <= 8;
    }
    if (particlesCreated <= 31) {
        return ((ParticleDef *)particleDef)->priority <= 6;
    }
    if (particlesCreated <= 41) {
        return ((ParticleDef *)particleDef)->priority <= 4;
    }
    if (particlesCreated <= 51) {
        return ((ParticleDef *)particleDef)->priority <= 2;
    }
    if (particlesCreated <= 101) {
        return ((ParticleDef *)particleDef)->priority <= 1;
    }
    return 0;
}

/* Spawns an effect from a particle definition, dispatching on its type byte: 0 = GX particle, 1 = sprite particle, 2 = line, 3 = none. */
void CreateParticle(s32 pos, s32 vel, s32 acc, s32 unused, u8 *def, f32 param1, f32 param2) {
    void CreateParticleGX(void);
    void CreateParticleSprite(u32 *pos, u32 *vel, u32 *acc, s32 unused, ParticleDef *def, f32 f1, f32 f2);

    switch (*def) {
    case 0:
        CreateParticleGX();
        break;
    case 1:
        CreateParticleSprite((u32 *)pos, (u32 *)vel, (u32 *)acc, unused, (ParticleDef *)def, param1, param2);
        break;
    case 2:
        LineManager_Add(def, (u8 *)pos, (u8 *)vel, (u8 *)acc);
        break;
    case 3:
        break;
    }
}

/* Spawns one particle from an emitter definition: picks a ring-buffer slot (one of three pools),
   and initialises position, velocity, acceleration, lifetime, colour/scale keys, rotation and spin. */
void CreateParticleGX(u32 *pos, u32 *vel, u32 *acc, u32 *rot, ParticleDef *def, f32 f1, f32 f2)
{
    s32 life = RandomAdd_s32(def->life, def->lifeRandom);
    f32 flife = (f32)life;
    ParticleGX *p;
    ParticleMacro *d = def->u.macro;
    u32 elapsed = (u32)(f2 * flife);
    s32 idx;
    u32 *counter;
    ParticleGroupGX *pool;
    f32 one;
    if (d == NULL) return;
    if (d->collision & 3) {
        pool = &((ParticleManager *)g_particleManager)->groups[0];
    } else if (g_particleGroupToggle++ & 1) {
        pool = &((ParticleManager *)g_particleManager)->groups[1];
    } else {
        pool = &((ParticleManager *)g_particleManager)->groups[2];
    }
    counter = (u32 *)&pool->cursor;
    idx = *counter;
    *counter = idx + 1;
    if (*counter >= PARTICLE_GX_PER_GROUP) *counter = 0;
    p = &pool->particles[idx];
    if (d->animated != 0) {
        p->frame = 0;
        p->frameTimer = d->frameTime;
    } else {
        p->frame = RandomAdd_s32(0, d->frameCount);
    }
    p->texture = d->frames[p->frame];
    if (p->texture == 0) return;
    p->timeScale = f1;
    *(Vec4Words *)p->pos = *(Vec4Words *)pos;
    *(Vec4Words *)p->vel = *(Vec4Words *)vel;
    *(Vec4Words *)p->acc = *(Vec4Words *)acc;
    p->def = def;
    one = 1.0f;
    p->size = one;
    p->lifeTime = life - elapsed;
    p->stepTimer = g_iDeltaTimeMS;
    *(Vec4Words *)p->step = *(Vec4Words *)g_zeroVector;
    *(Vec4Words *)p->nextPos = *(Vec4Words *)pos;
    p->keyScale = one;
    if (def->lifeRandom != 0 && def->life != 0)
        p->keyScale = one / (flife / (f32)def->life);
    p->scaleKey.reset = 1;
    p->colorKey.reset = 1;
    ExtractColorKey(&p->def->colorKeys, &p->colorKey, (f32)elapsed);
    p->sizeScale = RandomAdd(d->sizeScale, d->sizeScaleRandom);
    ExtractScaleKey(&d->scaleKeys, &p->scaleKey, (f32)elapsed);
    p->hasColor = 1;
    {
        ParticleDef *k = p->def;
        u32 n = k->colorKeys.count;
        if (n == 0) p->hasColor = 0;
        else if (n == 1) {
            CoronaColor c = *(CoronaColor *)k->colorKeys.keys;
            if (c.r == 0xff && c.b == 0xff && c.g == 0xff) p->hasColor = 0;
        }
    }
    p->flags = (d->collision != 0);
    if (d->collision > 1) p->flags |= PARTICLE_BOUNCE;
    p->flags &= ~(PARTICLE_STOPPED | PARTICLE_DEAD);
    if (d->collision == 3) p->bounce = Zero;
    else p->bounce = 0.75f;
    if (d->rotationMode == 0) {
        *(Vec4Words *)p->rotation = *(Vec4Words *)rot;
    } else if (d->rotationMode == 1) {
        RandomNumberGenerator_GetRandomQuaternion(p->rotation);
    } else {
        ((f32 *)rot)[0] = 0.0f;
        p->rotation[0] = 0.0f;
        ((f32 *)rot)[1] = 0.0f;
        p->rotation[1] = 0.0f;
        ((f32 *)rot)[2] = 0.0f;
        p->rotation[2] = 0.0f;
        ((f32 *)rot)[3] = 1.0f;
        p->rotation[3] = 1.0f;
    }
    if (d->spin != Zero || d->spinRandom != Zero) {
        switch (d->spinAxisMode) {
        case 0:
            RandomNumberGenerator_GetRandomVector(p->spinAxis);
            break;
        case 1:
            p->spinAxis[0] = 1.0f;
            p->spinAxis[1] = 0.0f;
            p->spinAxis[2] = 0.0f;
            break;
        case 2:
            p->spinAxis[0] = 0.0f;
            p->spinAxis[1] = 1.0f;
            p->spinAxis[2] = 0.0f;
            break;
        case 3:
            p->spinAxis[0] = 0.0f;
            p->spinAxis[1] = 0.0f;
            p->spinAxis[2] = 1.0f;
            break;
        }
        p->spin = 0.1f * (0.017453292f * RandomAdd(d->spin, d->spinRandom));
    } else {
        p->spin = Zero;
        p->spinAxis[0] = 1.0f;
        p->spinAxis[1] = Zero;
        p->spinAxis[2] = Zero;
    }
}

extern u8 g_particleManager[];
extern f32 RandomDirVar(f32, f32);
/* Spawns a sprite particle from an emitter definition into the particle manager's ring buffer, initializing position, velocity, acceleration, lifetime, color/size keys and random parameters. */
void CreateParticleSprite(u32 *pos, u32 *vel, u32 *acc, s32 unused, ParticleDef *def, f32 scale, f32 timeScale)
{
  s32 life = RandomAdd_s32(def->life, def->lifeRandom);
  f32 lifeF = (f32)life;
  u32 keyTime = (u32)(timeScale * lifeF);
  ParticleSprite *particles;
  ParticleSprite *p;
  s32 idx;
  s32 *nextIdx;
  ParticleSpriteParams *spriteDef = def->u.sprite;
  f32 one;
  if (spriteDef == NULL) return;
  particles = ((ParticleManager *)g_particleManager)->sprites;
  nextIdx = (s32 *)&particles[PARTICLE_SPRITES];  /* ParticleManager.spriteCursor */
  idx = *nextIdx;
  *nextIdx = idx + 1;
  if ((u32)(idx + 1) >= PARTICLE_SPRITES) *nextIdx = 0;
  p = &particles[idx];
  *(Vec4Words *)p->pos = *(Vec4Words *)pos;
  *(Vec4Words *)p->vel = *(Vec4Words *)vel;
  *(Vec4Words *)p->acc = *(Vec4Words *)acc;
  p->def = def;
  p->flags &= ~(PARTICLE_STOPPED | PARTICLE_DEAD);
  if (spriteDef->animated != 0) {
    p->frame = 0;
    p->frameTimer = spriteDef->frameTime;
  } else {
    p->frame = RandomAdd_s32(0, spriteDef->frameCount);
  }
  p->lifeTime = life;
  one = 1.0f;
  p->timeScale = scale;
  p->keyScale = one;
  if (def->lifeRandom != 0 && def->life != 0)
    p->keyScale = one / (lifeF / (f32)def->life);
  p->blendMode = spriteDef->blendMode;
  p->scaleKey.reset = 1;
  p->colorKey.reset = 1;
  ExtractColorKey(&p->def->colorKeys, &p->colorKey, (f32)keyTime);
  p->sizeScale = RandomAdd(spriteDef->sizeScale, spriteDef->sizeScaleRandom);
  ExtractF32Key(&spriteDef->scaleKeys, &p->scaleKey, (f32)keyTime);
  p->rotation = RandomDirVar(spriteDef->rotation, spriteDef->rotationRandom);
  p->spin = RandomAdd(spriteDef->spin, spriteDef->spinRandom);
  p->hasColor = 1;
  {
    ParticleDef *keys = p->def;
    u32 numColors = keys->colorKeys.count;
    if (numColors == 0) p->hasColor = 0;
    else if (numColors == 1) {
      CoronaColor c = *(CoronaColor *)keys->colorKeys.keys;
      if (c.r == 0xff && c.b == 0xff && c.g == 0xff) p->hasColor = 0;
    }
  }
}

void ParticleSprite_Move();
void ParticleGX_Move(ParticleGX *p);
static inline void ParticleManager_HeartbeatRun(u32 j, u8 *base) {
    u8 *g;
    u8 *p;
    u32 i;
    u8 *s;
    f32 dt;
    for (g = base; j < PARTICLE_GX_GROUPS; j++) {
        i = 0;
        for (p = g; i < PARTICLE_GX_PER_GROUP; i++) {
            if (!(((ParticleGX *)p)->flags & PARTICLE_DEAD)) ParticleGX_Move((ParticleGX *)p);
            p += sizeof(ParticleGX);
        }
        g += sizeof(ParticleGroupGX);
    }
    dt = g_fDeltaTimeMS;
    p = base + 0x78030 /* ParticleManager.sprites */;
    j = 0;
    g = base;
    s = base + 0x78030 /* ParticleManager.sprites */;
    for (; j < PARTICLE_SPRITES; j++) {
        if (!(((ParticleManager *)g)->sprites[0].flags & PARTICLE_DEAD)) ParticleSprite_Move(p, s);
        g += sizeof(ParticleSprite);
        p += sizeof(ParticleSprite);
    }
    g = base;
    j = 0;
    for (p = base + 0x78030 /* ParticleManager.sprites */; j < PARTICLE_SPRITES; j++) {
        if (!(((ParticleManager *)g)->sprites[0].flags & PARTICLE_DEAD)) {
            AccumulateVector((f32 *)(p + 0x20), (f32 *)(p + 0x10), (f32 *)(p + 0x10), dt); /* acc -> vel */
            AccumulateVector((f32 *)(p + 0x10), (f32 *)p, (f32 *)p, dt);               /* vel -> pos */
        }
        g += sizeof(ParticleSprite);
        p += sizeof(ParticleSprite);
    }
}
static inline void ParticleManager_MoveAllGX(u8 *g) {
    u32 j;
    u8 *p;
    u32 i;
    for (j = 0; j < PARTICLE_GX_GROUPS; j++) {
        for (i = 0, p = g; i < PARTICLE_GX_PER_GROUP; i++) {
            if (!(((ParticleGX *)p)->flags & PARTICLE_DEAD)) ParticleGX_Move((ParticleGX *)p);
            p += sizeof(ParticleGX);
        }
        g += sizeof(ParticleGroupGX);
    }
}
static inline void ParticleManager_MoveAllSprites(u8 *base) {
    u32 j;
    u8 *g;
    u8 *p;
    u8 *s;
    f32 dt;
    dt = g_fDeltaTimeMS;
    p = base + 0x78030 /* ParticleManager.sprites */;
    j = 0;
    g = base;
    s = base + 0x78030 /* ParticleManager.sprites */;
    for (; j < PARTICLE_SPRITES; j++) {
        if (!(((ParticleManager *)g)->sprites[0].flags & PARTICLE_DEAD)) ParticleSprite_Move(p, s);
        g += sizeof(ParticleSprite);
        p += sizeof(ParticleSprite);
    }
    g = base;
    j = 0;
    for (p = base + 0x78030 /* ParticleManager.sprites */; j < PARTICLE_SPRITES; j++) {
        if (!(((ParticleManager *)g)->sprites[0].flags & PARTICLE_DEAD)) {
            AccumulateVector((f32 *)(p + 0x20), (f32 *)(p + 0x10), (f32 *)(p + 0x10), dt); /* acc -> vel */
            AccumulateVector((f32 *)(p + 0x10), (f32 *)p, (f32 *)p, dt);               /* vel -> pos */
        }
        g += sizeof(ParticleSprite);
        p += sizeof(ParticleSprite);
    }
}
void ParticleManager_Heartbeat(void) {
    u8 *base;
    if (*(s8 *)&g_bFreezeWorld) return;
    base = g_particleManager;
    ParticleManager_HeartbeatRun(0, base);
}
void ParticleGX_MicroStep(u8 *self);
void ParticleGX_MacroStep(ParticleGX *p);
/* Per-frame update for one GX particle. When its macro-step timer (stepTimer) runs out, it copies the
   pending position from nextPos into pos, re-arms the timer from the distance to the nearest camera
   (far particles get a fixed 700 ms, near ones a distance-scaled interval, never less than one frame),
   then runs the macro step. Every frame it runs the micro step and counts the timer down. */
void ParticleGX_Move(ParticleGX *p) {
    f32 d;
    f32 t;
    if (p->stepTimer <= 0) {
        *(Vec4Words *)p->pos = *(Vec4Words *)p->nextPos;
        d = Gfx_GetMinCameraDistSquared(p);
        if (ViewManager_GetViewFormat() > 1U) {
            d *= 4.0f;
        }
        if (d > 1.0e6f) {
            p->stepTimer = 0x2BC;
        } else {
            t = (Sqrt(d) - 1.0f) / 999.0f;
            t *= 700.0f;
            *(u32 *)&p->stepTimer = (u32)t;
        }
        if (p->stepTimer < (s32)g_iDeltaTimeMS) {
            p->stepTimer = g_iDeltaTimeMS;
        }
        ParticleGX_MacroStep(p);
    }
    ParticleGX_MicroStep((u8 *)p);
    p->stepTimer = p->stepTimer - g_iDeltaTimeMS;
}

/* Integrates a particle's position by its per-tick displacement and, if it is
   spinning, rotates its orientation quaternion by the spin amount. */
void ParticleGX_MicroStep(u8 *self) {
    extern f32 ParticleRotationScale;
    typedef struct { u32 w[4]; } __attribute__((aligned(16))) V4A;
    V4A v;
    V4A q1;
    V4A q2;
    ParticleGX *p = (ParticleGX *)self;
    f32 spin;
    AccumulateVector(p->step, p->pos, (f32 *)&v, g_fDeltaTimeMS);
    *(Vec4Words *)p->pos = *(Vec4Words *)&v;
    spin = p->spin;
    if (spin) {
        GenerateQuaternion((u8 *)p->spinAxis, &q1, ParticleRotationScale * (g_fDeltaTimeMS * (p->timeScale * spin)));
        QuaternionMult((u8 *)p->rotation, &q1, &q2);
        *(Vec4Words *)p->rotation = *(Vec4Words *)&q2;
    }
}

/* Advances one particle's macro: ticks its lifetime and loop counters, updates colour/scale keys,
   integrates velocity and position, handles terrain collision (bounce, stop or spawn a follow-up
   thing) and stores the per-tick displacement. */
void ParticleGX_MacroStep(ParticleGX *p) {
    struct SpawnParams { Vec4Words a, b, c, z; u32 type, col; f32 f0, f1; };
    struct SpawnParams spawn __attribute__((aligned(16)));
    f32 hit[20];
    struct SpawnParams spawnOnHit __attribute__((aligned(16)));
    f32 nextPos[4] __attribute__((aligned(16)));
    f32 hitT;
    s32 collided;
    s32 idx;
    f32 dt;
    ParticleMacro *macro;

    macro = p->def->u.macro;
    idx = RandomAdd_s32(0, p->def->spawnCount);
    dt = (f32)p->stepTimer;

    if (p->lifeTime < 0) {
        if (p->def->spawnCount != 0) {
            u32 id = p->def->spawnTypes[idx];
            if (id != 0) {
                spawn.type = id;
                spawn.a = *(Vec4Words *)p->pos;
                spawn.c = *(Vec4Words *)p->vel;
                spawn.b = *(Vec4Words *)p->rotation;
                spawn.col = 0;
                spawn.f0 = Zero;
                spawn.f1 = Zero;
                spawn.z = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(1, &spawn);
            }
        }
        p->flags |= 8;
        return;
    }

    p->lifeTime = p->lifeTime - p->stepTimer;
    if (macro->animated) {
        if (p->frameTimer < 0) {
            p->frameTimer = macro->frameTime;
            p->frame++;
            if ((u32)p->frame >= (u32)macro->frameCount) {
                p->frame = 0;
            }
        } else {
            p->frameTimer = p->frameTimer - p->stepTimer;
        }
    }

    ExtractColorKey(&p->def->colorKeys, &p->colorKey, dt * p->keyScale);
    ExtractScaleKey(&macro->scaleKeys, &p->scaleKey, dt * p->keyScale);

    if (!(macro->collision & 4)) {
        AccumulateVector(p->acc, p->vel, p->vel, dt);
        AccumulateVector(p->vel, p->pos, nextPos, dt);

        if (p->flags & 1) {
            hitT = 1.0f;
            collided = 0;
            if (((s8 (*)(void *, f32 *, f32 *, f32 *))RayHitsTerrain)(p, nextPos, &hitT, hit) != 0) {
                AccumulateVector(p->vel, p->pos, p->pos, hitT * dt);
                if (macro->collision == 1) {
                    if (p->def->spawnCount != 0) {
                        u32 id = p->def->spawnTypes[idx];
                        if (id != 0) {
                            spawnOnHit.type = id;
                            spawnOnHit.a = *(Vec4Words *)p->pos;
                            spawnOnHit.c = *(Vec4Words *)p->vel;
                            spawnOnHit.b = *(Vec4Words *)p->rotation;
                            spawnOnHit.col = 0;
                            spawnOnHit.f0 = Zero;
                            spawnOnHit.f1 = Zero;
                            spawnOnHit.z = *(Vec4Words *)g_zeroVector;
                            ThingManager_DARYL_CreateThing(1, &spawnOnHit);
                        }
                    }
                    p->flags |= 8;
                    return;
                }
                if (macro->collision == 3) {
                    collided = 1;
                } else {
                    f32 bounce;
                    f32 rem;
                    u32 snd;
                    collided = 1;
                    snd = macro->sound;
                    rem = 1.0f - hitT;
                    bounce = 2.0f * (p->vel[0] * hit[4] + p->vel[1] * hit[5] + p->vel[2] * hit[6]);
                    p->vel[0] -= bounce * hit[4];
                    p->vel[1] -= bounce * hit[5];
                    p->vel[2] -= bounce * hit[6];
                    p->vel[0] *= p->bounce;
                    p->vel[1] *= p->bounce;
                    p->vel[2] *= p->bounce;
                    AccumulateVector(p->vel, p->pos, nextPos, rem * dt);
                    if (snd != 0 && (bounce * bounce) > 0.002) {
                        SoundSequence_Play(snd, p);
                    }
                }
            }
            if ((u8)collided) {
                f32 speedsq;
                if (!(p->flags & 2) || (speedsq = p->vel[0] * p->vel[0] + p->vel[1] * p->vel[1] + p->vel[2] * p->vel[2]) < 0.0001f || macro->collision == 3) {
                    f32 z = Zero;
                    p->vel[0] = p->vel[1] = p->vel[2] = p->spin = z;
                    p->flags |= 4;
                    if (macro->collision == 3) {
                        p->acc[0] = p->acc[1] = p->acc[0] = z;
                    }
                } else if (p->vel[0] * p->vel[0] + p->vel[2] * p->vel[2] > 2.0e-5f) {
                    if (p->bounce < 0.7f) {
                        p->spin = p->spin * (0.3f + p->bounce);
                    }
                    RandomNumberGenerator_GetRandomVector(p->spinAxis);
                } else {
                    p->spin = Zero;
                }
            }
        }

        *(Vec4Words *)p->nextPos = *(Vec4Words *)nextPos;
        p->step[0] = (p->nextPos[0] - p->pos[0]) / (f32)p->stepTimer;
        p->step[1] = (p->nextPos[1] - p->pos[1]) / (f32)p->stepTimer;
        p->step[2] = (p->nextPos[2] - p->pos[2]) / (f32)p->stepTimer;
    }
}

/* Advances a sprite particle by one frame: counts down its lifetime, steps its
   animation frame, updates colour/scale keys, and applies growth. On expiry it
   spawns the follow-up thing (if any) and flags the particle as dead. */
void ParticleSprite_Move(u8 *particleArg) {
    ParticleSprite *particle = (ParticleSprite *)particleArg;
    f32 scaledDt;
    ParticleSpriteParams *anim;
    s32 spawnIdx;
    u32 spawnType;
    struct { Vec4Words pos; f32 scale[4]; Vec4Words vel, zero; u32 type, color; f32 extra0, extra1; } spawn __attribute__((aligned(16)));

    scaledDt = g_fDeltaTimeMS * particle->timeScale;
    anim = particle->def->u.sprite;
    spawnIdx = RandomAdd_s32(0, particle->def->spawnCount);
    if (particle->lifeTime < 0) {
        /* lifetime expired: spawn a follow-up thing */
        if (particle->def->spawnCount != 0) {
            spawnType = particle->def->spawnTypes[spawnIdx];
            if (spawnType != 0) {
                spawn.type = spawnType;
                spawn.pos = *(Vec4Words *)particle->pos;
                spawn.vel = *(Vec4Words *)particle->vel;
                spawn.scale[0] = Zero; spawn.scale[1] = Zero; spawn.scale[2] = Zero;
                spawn.scale[3] = 1.0f;
                spawn.color = 0;
                spawn.extra0 = Zero; spawn.extra1 = Zero;
                spawn.zero = *(Vec4Words *)g_zeroVector;
                ThingManager_DARYL_CreateThing(1, &spawn);
            }
        }
        particle->flags |= 8;
    } else {
        particle->lifeTime -= (s32)scaledDt;
        if (anim != 0 && anim->animated != 0) {
            if (particle->frameTimer < 0) {
                particle->frameTimer = anim->frameTime;
                particle->frame++;
                if (particle->frame >= anim->frameCount) {
                    particle->frame = 0;
                }
            } else {
                particle->frameTimer -= (s32)scaledDt;
            }
        }
        ExtractColorKey(&particle->def->colorKeys, &particle->colorKey, scaledDt * particle->keyScale);
        ExtractF32Key(&anim->scaleKeys, &particle->scaleKey, scaledDt * particle->keyScale);
        if (particle->spin != Zero) {
            particle->rotation = particle->timeScale * (particle->spin * g_fDeltaTimeSec) + particle->rotation;
        }
    }
}

static inline void ParticleManager_RenderGXGroup(u8 *group) {
    u32 i;
    for (i = 0; i < PARTICLE_GX_PER_GROUP; i++) {
        if (!(group[i * sizeof(ParticleGX) + 0xb4] & PARTICLE_DEAD)) ParticleGX_Render((ParticleGX *)(group + i * sizeof(ParticleGX)));
    }
}

#pragma push
static inline void ParticleManager_RenderSprites(u8 *base) {
    u8 *flags;
    u8 *p;
    u32 i;
    p = base + 0x78030 /* ParticleManager.sprites */;
    flags = base;
    i = 0;
    for (; i < PARTICLE_SPRITES; i++) {
        if (!(((ParticleManager *)flags)->sprites[0].flags & PARTICLE_DEAD)) ParticleSprite_Render(p);
        flags += sizeof(ParticleSprite);
        p += sizeof(ParticleSprite);
    }
}

static inline void ParticleManager_RenderAllGX(u32 j, u8 *g) {
    u8 *p;
    u32 i;
    for (; j < PARTICLE_GX_GROUPS; j++) {
        for (i = 0, p = g; i < PARTICLE_GX_PER_GROUP; i++) {
            if (!(((ParticleGX *)p)->flags & PARTICLE_DEAD)) ParticleGX_Render((ParticleGX *)p);
            p += sizeof(ParticleGX);
        }
        g += sizeof(ParticleGroupGX);
    }
}

void ParticleManager_Render(void) {
    u8 *base = g_particleManager;
    u32 j;
    for (j = 0; j < PARTICLE_GX_GROUPS; j++) {
        ParticleManager_RenderGXGroup(base + j * sizeof(ParticleGroupGX));
    }
    {
        u32 i;
        u8 *p = base + 0x78030 /* ParticleManager.sprites */;
        u8 *flags = base;
        for (i = 0; i < PARTICLE_SPRITES; i++, p += sizeof(ParticleSprite), flags += sizeof(ParticleSprite)) {
            if (!(((ParticleManager *)flags)->sprites[0].flags & PARTICLE_DEAD)) ParticleSprite_Render(p);
        }
    }
    g_numParticlesCreatedThisFrame = 0;
}
/* Draws one particle's sprite: picks its texture from the macro's frame table, applies the particle colour if it has one, and draws the quad scaled by its size and scale key. */
int ParticleGX_Render(ParticleGX *p) {
    s32 color;
    struct { f32 x, y, z, w; } __attribute__((aligned(16))) vec;
    f32 z;
    p->texture = p->def->u.macro->frames[p->frame];
    if (p->hasColor != 0) {
        color = *(s32 *)p->colorKey.color;
        Gfx_SetBaseColor(&color);
        Gfx_EnableState(0x10);
    }
    z = 1.0f;
    p->pos[3] = z;
    vec.x = p->sizeScale * (p->scaleKey.scale[0] * p->size);
    vec.y = p->sizeScale * (p->scaleKey.scale[1] * p->size);
    vec.z = p->sizeScale * (p->scaleKey.scale[2] * p->size);
    vec.w = z;
    Gfx_DrawGeometry_QuaternionScalePos((void *)p->texture, p->rotation, &vec, p);
    if (p->hasColor != 0) {
        Gfx_DisableState(0x10);
    }
}


/* Submits a sprite particle to the billboard renderer: picks the texture for its current frame and copies position, size, colour and flags into the new billboard entry. */
void ParticleSprite_Render(u8 *particleArg) {
    ParticleSprite *particle = (ParticleSprite *)particleArg;
    BillboardSprite *spr;
    u16 texture = particle->def->u.sprite->frameTextures[particle->frame];
    spr = (BillboardSprite *)Gfx_AddBillBoardSprite(texture);
    spr->blendMode = particle->blendMode;
    spr->rgba = *(s32 *)particle->colorKey.color;
    spr->rotation = 360.0f - particle->rotation;
    spr->size = particle->scaleKey.out * particle->sizeScale;
    spr->pos[0] = particle->pos[0];
    spr->pos[1] = particle->pos[1];
    spr->pos[2] = particle->pos[2];
}

/* Only the fields Mover_GetTrackPos needs; full layout is Mover below. */
typedef struct MoverTrackSource {
    u8 pad_00[0xD4];
    void *anim;
} MoverTrackSource;
