/* SoundSeq: sound sequence things and the sound sequence queues. */

#include "common.h"

s32 Thing_Init();
extern u8 g_zeroVector[];
s32 RandomAdd_s32(s32, s32);
extern u32 g_iDeltaTimeMS;
void Thing_Release();
extern f32 g_fDeltaTimeMS;
extern u8 g_zeroVector[32];
typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
typedef struct SoundSeqCreateParams {
    Vec4Words pos;
    void *owner;
    u8 flag;
} SoundSeqCreateParams;
typedef struct SoundSeqOwner {
    char pad_00[4];
    u8 isPlayerSound; /* 0 = not owned by the player: suppressed in multiplayer */
} SoundSeqOwner;
extern u8 g_bFreezeWorld;
void *ThingManager_DARYL_CreateThing(s32, void *);
u32 SoundSequence_Play();
s32 ThingManager_GetActiveSoundSequences(void **, s32);
s32 PlayerManager_PlayerHumanCount(void);
void *SoundSequence_PlayQueued(void *owner, Vec4Words *pos);
void SoundSource_Stop(s32 sourceIndex);
s8 SoundSource_IsActive(s32 sourceIndex);
s8 SoundSource_IsLooping(s32 sourceIndex);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void SoundSource_Set(s32, s32, void *);
s32 ExtractSoundKey(void *seq, void *state, void *pos, f32 dt);
void SoundSequence_Stop(void *);
typedef struct SeqPair8 { s32 a, b; } SeqPair8;
typedef struct SoundSeqDef {
    u32 baseDelay;
    u8 pad_04;
    u8 maxInstances;
    u16 randomRange;
} SoundSeqDef;
typedef struct SoundSeqParams {
    SeqPair8 pairA;
    SeqPair8 pairB;
    SoundSeqDef *def;
    s8 flag;
} SoundSeqParams;
/* A sound sequence thing (things of the sound sequence type). */
typedef struct SoundSeqThing {
    u8 pad_00[0x10];        /* 0x10..0x50: the thing's transform, set to identity by Init */
    u8 pad_10[0x40 - 0x10];
    SeqPair8 pairA;         /* 0x40: the position (passed to SoundSource_Set) */
    SeqPair8 pairB;         /* 0x48 */
    u8 pad_50[0x74 - 0x50];
    u32 flags;              /* 0x74: SOUNDSEQ_FLAG_* */
    u8 pad_78[0xB0 - 0x78];
    SoundSeqDef *def;       /* 0xB0: the sequence data (its sound keys start at +8) */
    u8 keyState[0xC];       /* 0xB4: state for ExtractSoundKey (up to 0xC4, active included) */
    u8 active;              /* 0xC0 */
    u8 pad_C1[3];
    s32 delay;              /* 0xC4: ms left before the sequence times out */
    struct SoundSeqThing *nextSeq; /* 0xC8: next sequence in the queue (held until this one ends) */
    f32 delayScale;         /* 0xCC: playback speed */
    s32 handles[4];         /* 0xD0: sound source handles, -1 = free */
} SoundSeqThing;
#define SEQ(p) ((SoundSeqThing *)(p))
#define SOUNDSEQ_FLAG_POSITIONAL 0x10
#define SOUNDSEQ_FLAG_SOUND_ENDED 0x20
#define SOUNDSEQ_FLAG_LOOPING 0x4000
#define SOUNDSEQ_FLAG_NO_TIMEOUT 0x10000000
#define SOUNDSEQ_FLAG_QUEUED 0x40000000
#define SOUNDSEQ_FLAG_HELD 0x80000000

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on
#pragma opt_propagation off

/* Initialises a sound sequence thing from its creation params: copies position pairs, picks a (randomised) delay, limits concurrent instances of the same def. */
s32 SoundSeq_Init(void *selfArg, void *paramsArg)
{
    SoundSeqThing *self = selfArg;
    SoundSeqParams *params = paramsArg;
    void *list[128];
    s16 n;
    u32 count;
    f32 one;

    Thing_Init(selfArg, 0);
    /* the identity covers 0x10..0x50, the position included (copied in next) */
    *(Struct64 *)((u8 *)self + 0x10) = g_identity;
    self->pairA = params->pairA;
    self->pairB = params->pairB;
    self->def = params->def;
    self->nextSeq = 0;
    if (self->def->maxInstances != 0) {
        n = 0;
        count = ThingManager_GetActiveSoundSequences(list, 0x80);
        while (count != 0) {
            SoundSeqThing *other = list[count - 1];
            count--;
            if (other != self && other->def == self->def) {
                n++;
            }
        }
        if (n >= self->def->maxInstances) {
            self->delay = -1;
        } else {
            SoundSeqDef *d = self->def;
            self->delay = RandomAdd_s32(d->baseDelay, d->randomRange);
        }
    } else {
        SoundSeqDef *d = self->def;
        self->delay = RandomAdd_s32(d->baseDelay, d->randomRange);
    }
    if (self->def->baseDelay == 0) {
        self->flags |= 0x10000000;
    }
    one = 1.0f;
    self->delayScale = one;
    {
        SoundSeqDef *d = self->def;
        if (d->baseDelay != 0 && d->randomRange != 0) {
            self->delayScale = one / ((f32)self->delay / (f32)d->baseDelay);
        }
    }
    self->active = 1;
    self->flags |= 0xE0202;
    if (params->flag != 0) {
        self->flags |= 0x10;
    }
    self->handles[0] = -1;
    self->handles[1] = -1;
    self->handles[2] = -1;
    self->handles[3] = -1;
    return 1;
}


/* Releases a sound sequence: clears its queued link (or notifies the trigger),
   stops its looping sound sources, then releases the underlying thing. */
void SoundSeq_Release(void *seqArg) {
    s8 SoundSource_IsLooping(s32);
    void SoundSource_Stop(s32);
    void Thing_Release(void *);
    void Trigger_SoundSequenceQueueEmptied(void);
    u8 *p = seqArg;
    u32 i;
    if (((SoundSeqThing *)seqArg)->flags & SOUNDSEQ_FLAG_QUEUED) {
        SoundSeqThing *linked = ((SoundSeqThing *)p)->nextSeq;
        if (linked != NULL) {
            linked->flags &= ~SOUNDSEQ_FLAG_HELD;
            ((SoundSeqThing *)p)->nextSeq = NULL;
        } else {
            Trigger_SoundSequenceQueueEmptied();
        }
    }
    for (i = 0; i < 4; i++) {
        s32 *handle = &((SoundSeqThing *)p)->handles[0];
        if (*handle >= 0 && SoundSource_IsLooping(*handle)) {
            SoundSource_Stop(*handle);
        }
        *handle = -1;
        p += 4;
    }
    Thing_Release(seqArg);
}

void Trigger_SoundSequenceQueueEmptied(void);
static inline void SoundSeq_ReleaseInline(void *seqArg) {
    u8 *p = seqArg;
    u32 i;
    if (SEQ(seqArg)->flags & SOUNDSEQ_FLAG_QUEUED) {
        SoundSeqThing *q = SEQ(p)->nextSeq;
        if (q != NULL) {
            q->flags &= ~SOUNDSEQ_FLAG_HELD;
            SEQ(p)->nextSeq = NULL;
        } else {
            Trigger_SoundSequenceQueueEmptied();
        }
    }
    for (i = 0; i < 4; i++) {
        if (SEQ(p)->handles[0] >= 0 && SoundSource_IsLooping(SEQ(p)->handles[0])) {
            SoundSource_Stop(SEQ(p)->handles[0]);
        }
        SEQ(p)->handles[0] = -1;
        p += 4;
    }
    Thing_Release(seqArg);
}
/* Per-frame update of a sound sequence object: counts down its lifetime, pulls the
   next sound key from the sequence into a free voice slot (handles,
   -1 = free), keeps active voices positioned, and releases the object once all
   voices have finished. Returns 0 if the object was released on timeout. */
s32 SoundSeq_Move(void *selfArg) {
    u8 *self = selfArg;
    u8 *slot;
    s32 key;
    u32 i;
    s8 found;
    char active = 0;
    if (SEQ(self)->flags & SOUNDSEQ_FLAG_HELD) return 1;
    if (!(SEQ(self)->flags & SOUNDSEQ_FLAG_NO_TIMEOUT)) {
        if (SEQ(self)->delay < 0) {
            SoundSeq_ReleaseInline(selfArg);
            return 0;
        }
        SEQ(self)->delay -= g_iDeltaTimeMS;
    }
    key = ExtractSoundKey((u8 *)SEQ(self)->def + 8, SEQ(self)->keyState, &SEQ(self)->pairA, g_fDeltaTimeMS * SEQ(self)->delayScale);
    if (key >= 0) {
        found = 0;
        slot = self;
        for (i = 0; i < 4; slot += 4, i++) {
            if (SEQ(slot)->handles[0] == -1) {
                found = 1;
                ((s32 *)(self + 0xd0))[i] = key; /* handles[i], as a byte offset: the field form changes register allocation */
                if (SoundSource_IsLooping(key))
                    SEQ(self)->flags |= SOUNDSEQ_FLAG_LOOPING;
                break;
            }
        }
        if (!found) SoundSource_Stop(key);
    } else if (key == -2 && !(SEQ(self)->flags & SOUNDSEQ_FLAG_QUEUED)) {
        SEQ(self)->flags |= SOUNDSEQ_FLAG_SOUND_ENDED;
    }
    if (SEQ(self)->flags & SOUNDSEQ_FLAG_POSITIONAL) {
        slot = self;
        for (i = 0; i < 4; i++, slot += 4) {
            if (SEQ(slot)->handles[0] != -1) {
                if (SoundSource_IsLooping(SEQ(slot)->handles[0]) || SoundSource_IsActive(SEQ(slot)->handles[0])) {
                    SoundSource_Set(SEQ(slot)->handles[0], 5, self + 0x40); /* &pairA; the field address changes the code */
                    active = 1;
                } else {
                    SoundSource_Stop(SEQ(slot)->handles[0]);
                    SEQ(slot)->handles[0] = -1;
                }
            }
        }
    }
    if (!active && (SEQ(self)->flags & SOUNDSEQ_FLAG_SOUND_ENDED) && !(SEQ(self)->flags & SOUNDSEQ_FLAG_QUEUED))
        Thing_Release(selfArg);
    return 1;
}
/* Returns 1 if the sequence's data (def, 0xB0) lies in [rangeStart, rangeEnd), else 0. */
s32 SoundSeq_Invalidate(u32 *seq, u32 rangeStart, u32 rangeEnd) {
    u32 value = seq[0xB0 / 4];
    if (value >= rangeStart && value < rangeEnd) {
        return 1;
    }
    return 0;
}

/* Creates and plays a sound sequence for `owner` at `pos` (or the zero vector).
 * Skips non-player sounds in multiplayer; returns the new sequence pointer, or -1 on failure. */
u32 SoundSequence_Play(void *owner, Vec4Words *pos) {
    SoundSeqCreateParams params __attribute__((aligned(16)));
    Vec4Words position __attribute__((aligned(16)));
    SoundSeqThing *created;

    if (((s8)((SoundSeqOwner *)owner)->isPlayerSound) == 0 && (u8)PlayerManager_PlayerHumanCount() > 1) {
        return -1;
    }
    if (pos != NULL) {
        position = *pos;
    } else {
        position = *(Vec4Words *)g_zeroVector;
    }
    params.pos = position;
    params.owner = owner;
    params.flag = 0;
    created = ThingManager_DARYL_CreateThing(0x10, &params);
    if (created != NULL) {
        if ((s8)g_bFreezeWorld != 0) {
            created->flags |= 0x100000;
        }
        return (u32)created;
    }
    return -1;
}

/* Creates a sound sequence for `owner` at `pos` (or the zero vector) and chains it
 * into the queue: the newest active sequence that is a queue tail with no successor
 * gets this one as its successor, and this one becomes the new tail.
 * Returns the new sequence, or -1 if it could not be created. */
void *SoundSequence_PlayQueued(void *owner, Vec4Words *pos) {
    SoundSeqCreateParams params __attribute__((aligned(16)));
    SoundSeqThing *activeSeqs[128];
    Vec4Words position __attribute__((aligned(16)));
    SoundSeqThing *newSeq;
    SoundSeqThing *created;
    u32 count;
    s8 foundTail;
    SoundSeqThing *seq;

    if (((s8)((SoundSeqOwner *)owner)->isPlayerSound) == 0 && (u8)PlayerManager_PlayerHumanCount() > 1) {
        newSeq = (SoundSeqThing *)-1;
    } else {
        if (pos != NULL) {
            position = *pos;
        } else {
            position = *(Vec4Words *)g_zeroVector;
        }
        params.pos = position;
        params.owner = owner;
        params.flag = 0;
        created = ThingManager_DARYL_CreateThing(0x10, &params);
        if (created != NULL) {
            if ((s8)g_bFreezeWorld != 0) {
                created->flags |= 0x100000;
            }
            newSeq = created;
        } else {
            newSeq = (SoundSeqThing *)-1;
        }
    }
    if (newSeq != (SoundSeqThing *)-1) {
        foundTail = 0;
        count = ThingManager_GetActiveSoundSequences((void **)activeSeqs, 0x80);
        while (count != 0) {
            seq = activeSeqs[count - 1];
            count--;
            if ((seq->flags & 0x40000000) && seq->nextSeq == NULL) {
                foundTail = 1;
                break;
            }
        }
        if (foundTail) {
            activeSeqs[count]->nextSeq = newSeq;
            newSeq->flags |= 0x80000000;
        }
        newSeq->flags |= 0x40000000;
        newSeq->nextSeq = NULL;
    }
    return newSeq;
}

void SoundSequence_ClearQueue(void)
{
    SoundSequence *sequences[128];
    u32 handleIndex;
    SoundSequence *sequence;
    SoundSequence *currentSequence;
    SoundSequence *queuedSequence;
    SoundSequence *sequenceCursor;
    SoundSequence **sequenceCursorPtr;
    u32 sequenceCount;

    /* Clears queued sequences and stops their looping sound sources. */
    sequenceCount = ThingManager_GetActiveSoundSequences((void **)sequences, 128);
    sequenceCursorPtr = &sequences[sequenceCount];
    while (sequenceCount != 0) {
        sequenceCount--;
        sequence = *--sequenceCursorPtr;
        if (sequence->flags & 0x40000000) {
            sequence->flags &= ~0x40000000;
            (*sequenceCursorPtr)->queuedSequence = 0;
            currentSequence = *sequenceCursorPtr;
            if (currentSequence->flags & 0x40000000) {
                queuedSequence = currentSequence->queuedSequence;
                if (queuedSequence) {
                    queuedSequence->flags &= ~0x80000000;
                    currentSequence->queuedSequence = 0;
                } else {
                    Trigger_SoundSequenceQueueEmptied();
                }
            }
            sequenceCursor = currentSequence;
            for (handleIndex = 0; handleIndex < 4; handleIndex++) {
                if (sequenceCursor->soundHandles[0] >= 0 && SoundSource_IsLooping(sequenceCursor->soundHandles[0]))
                    SoundSource_Stop(sequenceCursor->soundHandles[0]);
                sequenceCursor->soundHandles[0] = -1;
                sequenceCursor = (SoundSequence *)((u8 *)sequenceCursor + 4);
            }
            Thing_Release(currentSequence);
        }
    }
}

/* Counts the active sound sequences that are currently queued. */
s32 SoundSequence_GetTotalElementsInQueue(void) {
    SoundSequence *sequences[0x80];
    s32 total = 0;
    u32 count;

    count = ThingManager_GetActiveSoundSequences((void **)sequences, 0x80);
    while (count != 0) {
        count--;
        if (sequences[count]->flags & SOUNDSEQ_FLAG_QUEUED) {
            total++;
        }
    }
    return total;
}

static inline void SoundSequence_ReleaseInline(void *seq) {
    s8 SoundSource_IsLooping(s32);
    void SoundSource_Stop(s32);
    void Thing_Release(void *);
    void Trigger_SoundSequenceQueueEmptied(void);
    u8 *p;
    u32 i;
    if (seq == NULL) {
        return;
    }
    p = seq;
    if (SEQ(seq)->flags & SOUNDSEQ_FLAG_QUEUED) {
        SoundSeqThing *q = SEQ(p)->nextSeq;
        if (q != NULL) {
            q->flags &= ~SOUNDSEQ_FLAG_HELD;
            SEQ(p)->nextSeq = NULL;
        } else {
            Trigger_SoundSequenceQueueEmptied();
        }
    }
    for (i = 0; i < 4; i++) {
        if (SEQ(p)->handles[0] >= 0 && SoundSource_IsLooping(SEQ(p)->handles[0])) {
            SoundSource_Stop(SEQ(p)->handles[0]);
        }
        SEQ(p)->handles[0] = -1;
        p += 4;
    }
    Thing_Release(seq);
}

void SoundSequence_Stop(void *arg) {
    s8 SoundSource_IsLooping(s32);
    void SoundSource_Stop(s32);
    void Thing_Release(void *);
    void Trigger_SoundSequenceQueueEmptied(void);
    u32 i;
    u8 *p;
    void *seq = arg;
    if ((u32)arg + 0x10000 == 0xFFFF || seq == NULL) {
        return;
    }
    p = seq;
    if (SEQ(seq)->flags & SOUNDSEQ_FLAG_QUEUED) {
        SoundSeqThing *q = SEQ(p)->nextSeq;
        if (q != NULL) {
            q->flags &= ~SOUNDSEQ_FLAG_HELD;
            SEQ(p)->nextSeq = NULL;
        } else {
            Trigger_SoundSequenceQueueEmptied();
        }
    }
    for (i = 0; i < 4; i++) {
        if (SEQ(p)->handles[0] >= 0 && SoundSource_IsLooping(SEQ(p)->handles[0])) {
            SoundSource_Stop(SEQ(p)->handles[0]);
        }
        SEQ(p)->handles[0] = -1;
        p += 4;
    }
    Thing_Release(seq);
}

void Thing_PreMove();
void Thing_Draw();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransformQuaternionOnly();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* SoundSeq method table (Thing vtable layout). */
void *g_soundSeqVTable[18] = {
    SoundSeq_Init, SoundSeq_Release, Thing_PreMove, SoundSeq_Move, Thing_Draw, Thing_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransformQuaternionOnly, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
