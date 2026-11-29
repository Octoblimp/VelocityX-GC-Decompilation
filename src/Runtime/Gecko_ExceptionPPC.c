/* C++ runtime: exception throwing, stack unwinding and exception-table lookup for PowerPC
 * (Gecko_ExceptionPPC.cp in the original runtime). Most functions here are partial. */

#include "common.h"

void terminate__3stdFv(void);
void unexpected__3stdFv(); /* called with the exception-specification info */
void __dl__FPv(void *ptr);

/* Called unprototyped: the callers pass different argument lists than the definitions take. */
static void ExPPC_ThrowHandler__FP12ThrowContext();
static s32 ExPPC_PopStackFrame__FP12ThrowContextP15MWExceptionInfo();

/* Register state saved by __throw and updated while unwinding. */
typedef struct ThrowContext {
    struct { f64 fpr; f64 ps1; } FPR[32]; /* 0x000: each FPR with its paired-single half */
    u32 GPR[32];        /* 0x200 */
    u32 unk280;
    char *SP;           /* 0x284: stack pointer of the frame being unwound */
    char *FP;           /* 0x288: its frame pointer (r31 or SP) */
    u32 unk28C;
    char *returnaddr;   /* 0x290: code address searched in the exception tables */
    u8 unk294[0x14];
} ThrowContext;

extern u8 lbl_800CD850[]; /* "!bad_exception!!" ... (one 0x54 .rodata blob in symbols.txt) */
extern u8 str_bad_exception[];
extern u8 __vt__Q23std13bad_exception[16];
extern u8 __vt__Q23std9exception[16];

/* Jumps to the catch handler (not decompiled). */
static void ExPPC_LongJump__FP12ThrowContextPvPv(void *context, void *newRTOC, void *newPC) {
}

/* Throws an exception: saves the registers into a ThrowContext and starts the handler search.
 * NONMATCHING: the register save is missing. */
void __throw(s32 throwtype, s32 location, s32 dtor) {
    ThrowContext ctx;
    ExPPC_ThrowHandler__FP12ThrowContext(&ctx, throwtype);
}

#pragma exceptions on

typedef struct CatchInfo {
    void *object;
    void *typeInfo;
    void (*destructor)(void *, int);
} CatchInfo;

/* At the end of a catch block, destroys the caught exception object (if it has a destructor). */
void __end__catch(void **catchinfo) {
    CatchInfo *info = (CatchInfo *)catchinfo;
    if (info->object != 0) {
        void (*destructor)(void *, int) = info->destructor;
        if (destructor != 0) {
            destructor(info->object, -1);
        }
    }
}

#pragma exceptions reset

/* Finds the handler for the thrown exception, unwinding frames until one catches it.
 * NONMATCHING: only the start is written. */
static void ExPPC_ThrowHandler__FP12ThrowContext(ThrowContext *ctx) {
    u32 ExPPC_FindExceptionRecord__FPcP15MWExceptionInfo(); /* really returns nothing */
    u8 *info[6];
    u32 found;
    found = ExPPC_FindExceptionRecord__FPcP15MWExceptionInfo(ctx->returnaddr, (void *)info);
    if (found == 0) {
        terminate__3stdFv();
    }
    if ((*(u16 *)info[0] & 0x10) != 0) {
        ctx->FP = ctx->SP;
    }
}

static void ExPPC_FindExceptionRecord__FPcP15MWExceptionInfo();

/* Called when a function throws something its exception specification does not allow.
 * NONMATCHING: the bad_exception rethrow path is missing. */
void __unexpected(void *catchinfo) {
    unexpected__3stdFv(lbl_800CD850);
    terminate__3stdFv();
}

#pragma exceptions on

/* std::bad_exception::~bad_exception(): resets the vtable to bad_exception then exception,
 * and frees the object when deleteFlag > 0. */
void *__dt__Q23std13bad_exceptionFv(void **self, s16 deleteFlag) {
    if (self != 0) {
        *self = __vt__Q23std13bad_exception;
        if (self != 0) {
            *self = __vt__Q23std9exception;
        }
        if (deleteFlag > 0) {
            __dl__FPv(self);
        }
    }
    return self;
}

#pragma exceptions reset

/* Runs the unwind actions of the frames between the throw and the catch.
 * NONMATCHING: most action types are missing. */
static void ExPPC_UnwindStack__FP12ThrowContextP15MWExceptionInfoPv(ThrowContext *ctx, void *info, void *target) {
    u8 *p;
    u8 op;

    p = *(u8 **)((u8 *)info + 8);
    for (;;) {
        if (p == NULL) {
            ExPPC_PopStackFrame__FP12ThrowContextP15MWExceptionInfo(ctx, info);
            ExPPC_FindExceptionRecord__FPcP15MWExceptionInfo(NULL, info);
            if (*(void **)info == NULL) {
                terminate__3stdFv();
            }
            p = *(u8 **)info;
            if (*(u16 *)p & 0x10) {
                ctx->FP = (char *)ctx->GPR[31];
            } else {
                ctx->FP = ctx->SP;
            }
            break;
        }
        op = p[0];
        switch (op & 0x7F) {
        case 0:
            *(u32 *)((u8 *)info + 8) = *(u32 *)((u8 *)info + 8) + *(s16 *)(p + 2);
            break;
        default:
            terminate__3stdFv();
            break;
        }
        if (op & 0x80) {
            terminate__3stdFv();
        }
    }
}

/* Restores the saved FPRs/GPRs of the current frame and steps to its caller.
 * NONMATCHING: the register restore is approximate. */
static s32 ExPPC_PopStackFrame__FP12ThrowContextP15MWExceptionInfo(ThrowContext *context, u16 **info, u8 *unused) {
    u8 *callerSP;
    u16 etFlags;
    u32 fprsDouble;
    u32 savedFPRs;
    u8 *fprSaveArea;
    u8 *dst;
    u32 n;
    u32 i;

    etFlags = **info;
    callerSP = (u8 *)context->SP;
    fprsDouble = (etFlags >> 1) & 1;
    savedFPRs = (etFlags >> 6) & 0x1F;
    if (fprsDouble != 0) {
        dst = callerSP - savedFPRs * 0x10;
        fprSaveArea = dst;
    } else {
        fprSaveArea = callerSP - savedFPRs * 8;
    }
    if (fprsDouble != 0) {
        n = 0x20 - savedFPRs;
        dst = (u8 *)&context->FPR[n];
        for (i = 0; i < 0x20 - n; i++) {
            ((f64 *)dst)[i] = ((f64 *)fprSaveArea)[i];
        }
    } else {
        n = 0x20 - savedFPRs;
        dst = (u8 *)&context->FPR[n];
        for (i = 0; i < 0x20 - n; i++) {
            ((f64 *)dst)[i] = ((f64 *)fprSaveArea)[i];
        }
    }
    context->SP = (char *)callerSP;
    return *(s32 *)(callerSP + 4);
}

/* Walks the exception-action list of the current frame. */
typedef struct ActionIterator {
    s32 *unk0;
    u8 *unk4;
    u8 *cur;
    void *unkC;
    void *tracer;
    u8 *unk14;
    void *unk18;
    s32 unk1C;
    s32 unk20;
} ActionIterator;

typedef struct ExSpecAction {
    u8 action;
    u8 unk1;
    u16 specs;
    s32 unk4;
    s32 unk8;
    void *spec[1];
} ExSpecAction;

/* Advances to the next action, moving to the caller's frame at the end of a list; returns its type.
 * NONMATCHING: register allocation differs. */
static int ExPPC_NextAction__FP14ActionIterator(ActionIterator *it) {
    u32 *sp;
    int flags;
    u8 *cur;
    u32 type;
    u32 n;

    for (;;) {
        cur = it->cur;
        if (cur == NULL || ((type = cur[0]) & 0x80)) {
            sp = *(u32 **)it->unk18;
            flags = *(u16 *)it->unk0;
            if (flags >> 11) {
                it->unk20 = *(s32 *)((u8 *)sp - ((flags >> 3) & 0xF8) - 4);
            }
            ExPPC_FindExceptionRecord__FPcP15MWExceptionInfo((char *)sp[1], it);
            if (it->unk0 == NULL) terminate__3stdFv();
            it->unk18 = sp;
            it->unk1C = ((*(u16 *)it->unk0 >> 4) & 1) ? it->unk20 : (s32)it->unk18;
            if (it->cur == NULL) continue;
        } else {
            switch (type) {
            case 2: it->cur = cur + 8; break;
            case 3: it->cur = cur + 0xC; break;
            case 4: it->cur = cur + 8; break;
            case 5: it->cur = cur + 0xC; break;
            case 6:
            case 7: it->cur += 0xC; break;
            case 8: it->cur = cur + 0x10; break;
            case 9: it->cur = cur + 0x14; break;
            case 10: it->cur = cur + 8; break;
            case 11: it->cur = cur + 0xC; break;
            case 12: it->cur = cur + 0xC; break;
            case 16: it->cur = cur + 0x10; break;
            case 13: it->cur = cur + 4; break;
            case 15:
                n = ((ExSpecAction *)cur)->specs << 2;
                it->cur = (u8 *)((u32)(cur + 0xC) + n);
                break;
            default: terminate__3stdFv();
            }
        }
        break;
    }
    cur = it->cur;
    if ((type = cur[0] & 0x7F) == 1) {
        it->cur = (u8 *)it->unk0 + *(u16 *)(cur + 2);
        cur = it->cur;
        type = cur[0] & 0x7F;
    }
    return type;
}

typedef struct MWExceptionInfo {
    void *unk0;
    u32 unk4;
    u32 unk8;
    u32 unkC;
    u32 unk10;
    u32 unk14;
} MWExceptionInfo;

typedef struct ExExecInfo {
    u32 exc_start;
    u32 exc_end;
    u32 code_start;
    u32 code_size;
} ExExecInfo;

/* The one registered fragment: its exception-table index, TOC (r2), and whether it is in use. */
typedef struct FragmentInfo {
    ExExecInfo *exceptionInfo;
    char *TOC;
    s32 active;
} FragmentInfo;

static FragmentInfo fragmentinfo;

typedef struct ExLocalFrag {
    u32 exc_start;
    u32 exc_end;
    u32 text_base;
    u32 pad14;
    u32 data_base;
    u32 pad1c;
    u32 toc;
    u32 flag;
} ExLocalFrag;

typedef struct ExIndex {
    u32 addr;
    u32 size;
    u32 off;
} ExIndex;

/* Finds the registered fragment whose code contains addr. */
static int ExPPC_FindExceptionFragment(u32 addr, ExLocalFrag *frag) {
    ExExecInfo *e;
    ExLocalFrag t;

    if ((u32)fragmentinfo.active != 0) {
        e = fragmentinfo.exceptionInfo;
        while (e->code_size != 0) {
            if (addr >= e->code_start && addr < e->code_start + e->code_size) {
                t.exc_start = e->exc_start;
                t.exc_end = e->exc_end;
                t.text_base = 0;
                t.pad14 = 0;
                t.data_base = 0;
                t.pad1c = 0;
                t.toc = (u32)fragmentinfo.TOC;
                t.flag = fragmentinfo.active;
                *frag = t;
                return 1;
            }
            e++;
        }
    }
    return 0;
}

/* Looks up the exception-table record for a return address (binary search of the index),
 * and the action list for the PC within it. Returns nothing; it is declared int only because
 * the partial ThrowHandler above tests its result. */
static void ExPPC_FindExceptionRecord__FPcP15MWExceptionInfo(char *returnaddr, MWExceptionInfo *info) {
    u32 addr = (u32)returnaddr;
    ExLocalFrag frag;

    info->unk0 = NULL;
    info->unk8 = 0;
    if (ExPPC_FindExceptionFragment(addr, &frag)) {
        int lo, hi, mid;
        u32 off;
        ExIndex *base = (ExIndex *)frag.exc_start;

        off = addr - frag.text_base;
        info->unkC = frag.text_base;
        info->unk10 = frag.data_base;
        info->unk14 = frag.toc;
        lo = 0;
        hi = (int)(frag.exc_end - frag.exc_start) / 12;
        while (lo <= hi) {
            ExIndex *rec;
            mid = (lo + hi) / 2;
            rec = &base[mid];
            if (off < rec->addr) {
                hi = mid - 1;
            } else if (off > rec->addr + (rec->size & 0x7FFFFFFF)) {
                lo = mid + 1;
            } else {
                u8 *tbl;
                u32 pc;
                info->unk4 = frag.text_base + rec->addr;
                if (rec->size >> 31) {
                    tbl = (u8 *)&rec->off;
                } else {
                    tbl = (u8 *)(frag.data_base + rec->off);
                }
                info->unk0 = tbl;
                pc = off - rec->addr;
                if (*(u16 *)tbl & 0x0008) {
                    u32 *p = (u32 *)(tbl + 4);
                    while (p[0] != 0) {
                        if (!(p[0] > pc) && !(p[0] + ((u16 *)p)[2] * 4 < pc)) {
                            info->unk8 = (u32)(tbl + ((u16 *)p)[3]);
                            break;
                        }
                        p += 2;
                    }
                } else {
                    u16 *p = (u16 *)(tbl + 2);
                    while (p[0] != 0) {
                        if (!(p[0] > pc) && !(p[1] < pc)) {
                            info->unk8 = (u32)(tbl + p[2]);
                            break;
                        }
                        p += 3;
                    }
                }
                break;
            }
        }
    }
}

/* Clears the registered exception-table fragment fragmentID (only one slot exists). */
void __unregister_fragment(s32 fragmentID) {
    if (fragmentID >= 0 && fragmentID < 1) {
        FragmentInfo *info = &(&fragmentinfo)[fragmentID];
        info->exceptionInfo = 0;
        info->TOC = 0;
        info->active = 0;
    }
}

s32 __register_fragment(void *info, char *toc) {
    s32 ret = -1;
    if (fragmentinfo.active == 0) {
        fragmentinfo.exceptionInfo = info;
        fragmentinfo.TOC = toc;
        fragmentinfo.active = 1;
        return 0;
    }
    return ret;
}

/* std::bad_exception::what() const */
void *what__Q23std13bad_exceptionCFv(void) {
    return str_bad_exception;
}
