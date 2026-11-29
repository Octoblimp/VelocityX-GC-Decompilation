/* Dolphin SDK AX library: voice parameter blocks (per-voice DSP state and updates). */

#include "common.h"
#include <dolphin/ax.h>

void __AXVPBInit(void);
void __AXPushFreeStack(void *);
void *__AXGetPBs(void);
void DCFlushRange(void *, u32);
extern u32 __AXRecDspCycles;
extern u32 __AXMaxDspCycles;
extern s32 __AXNumVoices;
extern u8 __AXPB[70656];
s32 __AXGetNumVoices(void);

/* Returns the number of AX voices in use. */
s32 __AXGetNumVoices(void) {
    return __AXNumVoices;
}

void __AXServiceVPB(AXVPB *pvpb) {
    AXPB *dsp;
    AXPB *user;
    u32 *p;
    u32 *q;
    u32 flags;
    u32 count;
    u32 n;
    u32 *upd;
    u32 *out;

    __AXNumVoices++;
    user = &pvpb->pb;
    flags = pvpb->sync;
    dsp = (AXPB *)__AXPB + pvpb->index;
    if (flags == 0) {
        user->state = dsp->state;
        user->ve.currentVolume = dsp->ve.currentVolume;
        user->addr.currentAddressHi = dsp->addr.currentAddressHi;
        user->addr.currentAddressLo = dsp->addr.currentAddressLo;
        return;
    }
    if (flags & 0x80000000) {
        ((u32 *)dsp)[0] = ((u32 *)user)[0];
        ((u32 *)dsp)[1] = ((u32 *)user)[1];
        ((u32 *)dsp)[2] = ((u32 *)user)[2];
        ((u32 *)dsp)[3] = ((u32 *)user)[3];
        ((u32 *)dsp)[4] = ((u32 *)user)[4];
        ((u32 *)dsp)[5] = ((u32 *)user)[5];
        ((u32 *)dsp)[6] = ((u32 *)user)[6];
        ((u32 *)dsp)[7] = ((u32 *)user)[7];
        ((u32 *)dsp)[8] = ((u32 *)user)[8];
        ((u32 *)dsp)[9] = ((u32 *)user)[9];
        ((u32 *)dsp)[10] = ((u32 *)user)[10];
        ((u32 *)dsp)[11] = ((u32 *)user)[11];
        ((u32 *)dsp)[12] = ((u32 *)user)[12];
        ((u32 *)dsp)[13] = ((u32 *)user)[13];
        ((u32 *)dsp)[14] = ((u32 *)user)[14];
        ((u32 *)dsp)[15] = ((u32 *)user)[15];
        ((u32 *)dsp)[16] = ((u32 *)user)[16];
        ((u32 *)dsp)[17] = ((u32 *)user)[17];
        ((u32 *)dsp)[18] = ((u32 *)user)[18];
        ((u32 *)dsp)[19] = ((u32 *)user)[19];
        ((u32 *)dsp)[20] = ((u32 *)user)[20];
        ((u32 *)dsp)[21] = ((u32 *)user)[21];
        ((u32 *)dsp)[22] = ((u32 *)user)[22];
        ((u32 *)dsp)[23] = ((u32 *)user)[23];
        ((u32 *)dsp)[24] = ((u32 *)user)[24];
        ((u32 *)dsp)[25] = ((u32 *)user)[25];
        ((u32 *)dsp)[26] = ((u32 *)user)[26];
        ((u32 *)dsp)[27] = ((u32 *)user)[27];
        ((u32 *)dsp)[28] = ((u32 *)user)[28];
        ((u32 *)dsp)[29] = ((u32 *)user)[29];
        ((u32 *)dsp)[30] = ((u32 *)user)[30];
        ((u32 *)dsp)[31] = ((u32 *)user)[31];
        ((u32 *)dsp)[32] = ((u32 *)user)[32];
        ((u32 *)dsp)[33] = ((u32 *)user)[33];
        ((u32 *)dsp)[34] = ((u32 *)user)[34];
        ((u32 *)dsp)[35] = ((u32 *)user)[35];
        ((u32 *)dsp)[36] = ((u32 *)user)[36];
        ((u32 *)dsp)[37] = ((u32 *)user)[37];
        ((u32 *)dsp)[38] = ((u32 *)user)[38];
        ((u32 *)dsp)[39] = ((u32 *)user)[39];
        ((u32 *)dsp)[40] = ((u32 *)user)[40];
        ((u32 *)dsp)[41] = ((u32 *)user)[41];
        ((u32 *)dsp)[42] = ((u32 *)user)[42];
        ((u32 *)dsp)[43] = ((u32 *)user)[43];
        ((u32 *)dsp)[44] = ((u32 *)user)[44];
        ((u32 *)dsp)[45] = ((u32 *)user)[45];
        ((u32 *)dsp)[46] = ((u32 *)user)[46];
        ((u32 *)dsp)[47] = ((u32 *)user)[47];
        ((u32 *)dsp)[48] = ((u32 *)user)[48];
        ((u32 *)dsp)[49] = ((u32 *)user)[49];
        ((u32 *)dsp)[50] = ((u32 *)user)[50];
        ((u32 *)dsp)[51] = ((u32 *)user)[51];
        flags = pvpb->updateCounter;
        if (flags == 0) {
            return;
        }
        upd = (u32 *)(__AXPB + (pvpb->index << 8) + 0x4B00);
        out = (u32 *)pvpb->updateData;
        if (flags >> 3 != 0) {
            n = flags >> 3;
            do {
                out[0] = upd[0];
                out[1] = upd[1];
                out[2] = upd[2];
                out[3] = upd[3];
                out[4] = upd[4];
                out[5] = upd[5];
                out[6] = upd[6];
                out[7] = upd[7];
                upd += 8;
                out += 8;
                n--;
            } while (n != 0);
        }
        flags &= 7;
        if (flags != 0) {
            n = flags;
            do {
                *out = *upd;
                upd += 1;
                out += 1;
                n--;
            } while (n != 0);
        }
        return;
    }
    if (flags & 1) {
        dsp->srcSelect = user->srcSelect;
        dsp->coefSelect = user->coefSelect;
    }
    if (flags & 2) {
        dsp->mixerCtrl = user->mixerCtrl;
    }
    if (flags & 4) {
        dsp->state = user->state;
    } else {
        user->state = dsp->state;
    }
    if (flags & 8) {
        dsp->type = user->type;
    }
    if (flags & 0x10) {
        dsp->mix.vL = user->mix.vL;
        dsp->mix.vDeltaL = user->mix.vDeltaL;
        dsp->mix.vR = user->mix.vR;
        dsp->mix.vDeltaR = user->mix.vDeltaR;
        dsp->mix.vAuxAL = user->mix.vAuxAL;
        dsp->mix.vDeltaAuxAL = user->mix.vDeltaAuxAL;
        dsp->mix.vAuxAR = user->mix.vAuxAR;
        dsp->mix.vDeltaAuxAR = user->mix.vDeltaAuxAR;
        dsp->mix.vAuxBL = user->mix.vAuxBL;
        dsp->mix.vDeltaAuxBL = user->mix.vDeltaAuxBL;
        dsp->mix.vAuxBR = user->mix.vAuxBR;
        dsp->mix.vDeltaAuxBR = user->mix.vDeltaAuxBR;
        dsp->mix.vAuxBS = user->mix.vAuxBS;
        dsp->mix.vDeltaAuxBS = user->mix.vDeltaAuxBS;
        dsp->mix.vS = user->mix.vS;
        dsp->mix.vDeltaS = user->mix.vDeltaS;
        dsp->mix.vAuxAS = user->mix.vAuxAS;
        dsp->mix.vDeltaAuxAS = user->mix.vDeltaAuxAS;
    }
    if (flags & 0x40) {
        dsp->itd.targetShiftL = user->itd.targetShiftL;
        dsp->itd.targetShiftR = user->itd.targetShiftR;
    } else if (flags & 0x20) {
        dsp->itd.flag = user->itd.flag;
        dsp->itd.bufferHi = user->itd.bufferHi;
        dsp->itd.bufferLo = user->itd.bufferLo;
        dsp->itd.shiftL = user->itd.shiftL;
        dsp->itd.shiftR = user->itd.shiftR;
        dsp->itd.targetShiftL = user->itd.targetShiftL;
        dsp->itd.targetShiftR = user->itd.targetShiftR;
        p = pvpb->itdBuffer;
        p[0] = 0;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
        p[4] = 0;
        p[5] = 0;
        p[6] = 0;
        p[7] = 0;
        p[8] = 0;
        p[9] = 0;
        p[10] = 0;
        p[11] = 0;
        p[12] = 0;
        p[13] = 0;
        p[14] = 0;
        p[15] = 0;
    }
    if (flags & 0x80) {
        dsp->update.updNum[0] = user->update.updNum[0];
        dsp->update.updNum[1] = user->update.updNum[1];
        dsp->update.updNum[2] = user->update.updNum[2];
        dsp->update.updNum[3] = user->update.updNum[3];
        dsp->update.updNum[4] = user->update.updNum[4];
        count = pvpb->updateCounter;
        if (count != 0) {
            p = (u32 *)pvpb->updateData;
            q = (u32 *)(__AXPB + (pvpb->index << 8) + 0x4B00);
            n = count >> 3;
            if (n != 0) {
                do {
                    q[0] = p[0];
                    q[1] = p[1];
                    q[2] = p[2];
                    q[3] = p[3];
                    q[4] = p[4];
                    q[5] = p[5];
                    q[6] = p[6];
                    q[7] = p[7];
                    p += 8;
                    q += 8;
                    n--;
                } while (n != 0);
                count &= 7;
            }
            n = count;
            while (n != 0) {
                *q = *p;
                p += 1;
                q += 1;
                n--;
            }
        }
    }
    if (flags & 0x100) {
        dsp->dpop.aL = user->dpop.aL;
        dsp->dpop.aAuxAL = user->dpop.aAuxAL;
        dsp->dpop.aAuxBL = user->dpop.aAuxBL;
        dsp->dpop.aR = user->dpop.aR;
        dsp->dpop.aAuxAR = user->dpop.aAuxAR;
        dsp->dpop.aAuxBR = user->dpop.aAuxBR;
        dsp->dpop.aS = user->dpop.aS;
        dsp->dpop.aAuxAS = user->dpop.aAuxAS;
        dsp->dpop.aAuxBS = user->dpop.aAuxBS;
    }
    if (flags & 0x400) {
        user->ve.currentVolume = dsp->ve.currentVolume;
        dsp->ve.currentDelta = user->ve.currentDelta;
    } else if (flags & 0x200) {
        dsp->ve.currentVolume = user->ve.currentVolume;
        dsp->ve.currentDelta = user->ve.currentDelta;
    }
    if (flags & 0x800) {
        dsp->fir.numCoefs = user->fir.numCoefs;
        dsp->fir.coefsHi = user->fir.coefsHi;
        dsp->fir.coefsLo = user->fir.coefsLo;
    }
    /* the Hi/Lo halves of each address (and pairs of ADPCM words) are copied as one u32 */
    if (flags & 0x1E000) {
        if (flags & 0x2000) {
            dsp->addr.loopFlag = user->addr.loopFlag;
        }
        if (flags & 0x4000) {
            *(u32 *)&dsp->addr.loopAddressHi = *(u32 *)&user->addr.loopAddressHi;
        }
        if (flags & 0x8000) {
            *(u32 *)&dsp->addr.endAddressHi = *(u32 *)&user->addr.endAddressHi;
        }
        if (flags & 0x10000) {
            *(u32 *)&dsp->addr.currentAddressHi = *(u32 *)&user->addr.currentAddressHi;
        }
    } else if (flags & 0x1000) {
        *(u32 *)&dsp->addr.loopFlag = *(u32 *)&user->addr.loopFlag;
        *(u32 *)&dsp->addr.loopAddressHi = *(u32 *)&user->addr.loopAddressHi;
        *(u32 *)&dsp->addr.endAddressHi = *(u32 *)&user->addr.endAddressHi;
        *(u32 *)&dsp->addr.currentAddressHi = *(u32 *)&user->addr.currentAddressHi;
    } else {
        user->addr.currentAddressHi = dsp->addr.currentAddressHi;
        user->addr.currentAddressLo = dsp->addr.currentAddressLo;
    }
    if (flags & 0x20000) {
        *(u32 *)&dsp->adpcm.a[0][0] = *(u32 *)&user->adpcm.a[0][0];
        *(u32 *)&dsp->adpcm.a[1][0] = *(u32 *)&user->adpcm.a[1][0];
        *(u32 *)&dsp->adpcm.a[2][0] = *(u32 *)&user->adpcm.a[2][0];
        *(u32 *)&dsp->adpcm.a[3][0] = *(u32 *)&user->adpcm.a[3][0];
        *(u32 *)&dsp->adpcm.a[4][0] = *(u32 *)&user->adpcm.a[4][0];
        *(u32 *)&dsp->adpcm.a[5][0] = *(u32 *)&user->adpcm.a[5][0];
        *(u32 *)&dsp->adpcm.a[6][0] = *(u32 *)&user->adpcm.a[6][0];
        *(u32 *)&dsp->adpcm.a[7][0] = *(u32 *)&user->adpcm.a[7][0];
        *(u32 *)&dsp->adpcm.gain = *(u32 *)&user->adpcm.gain;
        *(u32 *)&dsp->adpcm.yn1 = *(u32 *)&user->adpcm.yn1;
    }
    if (flags & 0x80000) {
        dsp->src.ratioHi = user->src.ratioHi;
        dsp->src.ratioLo = user->src.ratioLo;
    } else if (flags & 0x40000) {
        dsp->src.ratioHi = user->src.ratioHi;
        dsp->src.ratioLo = user->src.ratioLo;
        dsp->src.currentAddressFrac = user->src.currentAddressFrac;
        dsp->src.last_samples[0] = user->src.last_samples[0];
        dsp->src.last_samples[1] = user->src.last_samples[1];
        dsp->src.last_samples[2] = user->src.last_samples[2];
        dsp->src.last_samples[3] = user->src.last_samples[3];
    }
    if (flags & 0x100000) {
        dsp->adpcmLoop.loop_pred_scale = user->adpcmLoop.loop_pred_scale;
        dsp->adpcmLoop.loop_yn1 = user->adpcmLoop.loop_yn1;
        dsp->adpcmLoop.loop_yn2 = user->adpcmLoop.loop_yn2;
    }
}

/* Returns the base of the AX voice parameter block array. */
void *__AXGetPBs(void) {
    return __AXPB;
}

/* Resets a voice parameter block's fields to their default values. */
void __AXSetPBDefault(AXVPB *voice) {
    voice->pb.state = 0;
    voice->pb.itd.flag = 0;
    voice->sync = 0xA4; /* AX_SYNC_USER_ITD | AX_SYNC_USER_STATE | AX_SYNC_USER_UPDATE */
    voice->updateCounter = 0;
    voice->updateMS = 0;
    voice->updateWrite = voice->updateData;
    voice->pb.update.updNum[4] = 0;
    voice->pb.update.updNum[3] = 0;
    voice->pb.update.updNum[2] = 0;
    voice->pb.update.updNum[1] = 0;
    voice->pb.update.updNum[0] = 0;
}

extern u8 __AXPB[];
void __AXVPBInit(void) {
    u32 pad[2]; /* frame filler: the original frame is 8 bytes larger than these locals need */
    u8 *base;
    AXPB *pb;
    u8 *itd;
    u8 *upd;
    u8 *out;
    AXVPB *vpb;
    u32 i;
    u32 j;
    u32 *p;

    __AXMaxDspCycles = *(u32 *)0x800000F8 / 400;
    base = __AXPB;
    __AXRecDspCycles = 0;
    p = (u32 *)base;
    for (j = 0; j < 0x3B00; j += 4) {
        *p++ = 0;
    }
    p = (u32 *)(base + 0x3B00);
    for (j = 0; j < 0x1000; j += 4) {
        *p++ = 0;
    }
    p = (u32 *)(base + 0x8B00);
    for (j = 0; j < 0x8900; j += 4) {
        *p++ = 0;
    }
    pb = (AXPB *)base;
    itd = base + 0x3B00;
    upd = base + 0x4B00;
    vpb = (AXVPB *)(base + 0x8B00);
    for (i = 0; i < 64; i++) {
        vpb->index = i;
        vpb->updateWrite = vpb->updateData;
        vpb->itdBuffer = itd;
        __AXSetPBDefault(vpb);
        if (i == 63) {
            pb->nextLo = 0;
            pb->nextHi = 0;
            vpb->pb.nextLo = 0;
            vpb->pb.nextHi = 0;
        } else {
            vpb->pb.nextHi = (u32)(pb + 1) >> 16;
            vpb->pb.nextLo = (u32)(pb + 1);
            pb->nextHi = (u32)(pb + 1) >> 16;
            pb->nextLo = (u32)(pb + 1);
        }
        vpb->pb.currHi = (u32)pb >> 16;
        vpb->pb.currLo = (u32)pb;
        pb->currHi = (u32)pb >> 16;
        pb->currLo = (u32)pb;
        vpb->pb.itd.bufferHi = (u32)itd >> 16;
        vpb->pb.itd.bufferLo = (u32)itd;
        pb->itd.bufferHi = (u32)itd >> 16;
        pb->itd.bufferLo = (u32)itd;
        vpb->pb.update.dataHi = (u32)upd >> 16;
        vpb->pb.update.dataLo = (u32)upd;
        pb->update.dataHi = (u32)upd >> 16;
        pb->update.dataLo = (u32)upd;
        vpb->priority = 1;
        __AXPushFreeStack(vpb);
        pb++;
        itd += 0x40;
        upd += 0x100;
        vpb++;
    }
    DCFlushRange(base, 0x3B00);
}
/* AX voice parameter block shutdown: nothing to release in this build. */
void __AXVPBQuit(void) {
}
