#ifndef DOLPHIN_BASE_PPCARCH_H
#define DOLPHIN_BASE_PPCARCH_H

/* Gekko special-purpose register access (the parts of the SDK's <dolphin/base/PPCArch.h> used here). */

#include <dolphin/types.h>

#define HID0_DCE 0x00004000 /* data cache enable */
#define HID0_ICE 0x00008000 /* instruction cache enable */
#define HID0_SPD 0x00000200 /* speculative cache access disable */

#define HID2_LSQE   0x80000000 /* paired-single load/store quantization enable */
#define HID2_LCE    0x10000000 /* locked cache enable */
#define HID2_PSE    0x20000000 /* paired-single enable */
#define HID2_WPE    0x40000000 /* write-gather pipe enable */
#define HID2_DMAQL  0x0F000000 /* DMA queue length */
#define HID2_DCHERR 0x00800000 /* dcbz_l hit a locked-cache tag already in the cache */
#define HID2_DNCERR 0x00400000 /* DMA accessed the normal cache */
#define HID2_DCMERR 0x00200000 /* DMA missed in the data cache */
#define HID2_DQOERR 0x00100000 /* DMA queue overflow */

#define L2CR_L2E  0x80000000 /* L2 enable */
#define L2CR_L2I  0x00200000 /* L2 global invalidate */
#define L2CR_L2IP 0x00000001 /* L2 invalidate in progress */

#define SRR1_DMA_BIT 0x00200000 /* machine check caused by a DMA error */

u32 PPCMfmsr(void);
void PPCMtmsr(u32 newMSR);
u32 PPCMfhid0(void);
void PPCMthid0(u32 newHID0);
u32 PPCMfl2cr(void);
void PPCMtl2cr(u32 newL2cr);
void PPCMtdec(u32 newDec);
void PPCSync(void);
void PPCHalt(void);
u32 PPCMfhid2(void);
void PPCMthid2(u32 newhid2);
void PPCMtwpar(u32 newwpar);
void PPCDisableSpeculation(void);
void PPCSetFpNonIEEEMode(void);

#endif
