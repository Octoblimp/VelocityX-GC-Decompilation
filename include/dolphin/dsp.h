#ifndef DOLPHIN_DSP_H
#define DOLPHIN_DSP_H

/* The parts of the Dolphin SDK's <dolphin/dsp.h> (DSP task interface) used so far. */

#include <dolphin/os.h>

typedef void (*DSPCallback)(void *task);

typedef struct DSPTaskInfo DSPTaskInfo;
struct DSPTaskInfo {
    u32 state;              /* 0x00 */
    u32 priority;           /* 0x04 */
    u32 flags;              /* 0x08 */
    u16 *iram_mmem_addr;    /* 0x0C: physical address of the IRAM image */
    u32 iram_length;        /* 0x10 */
    u32 iram_addr;          /* 0x14 */
    u16 *dram_mmem_addr;    /* 0x18 */
    u32 dram_length;        /* 0x1C */
    u32 dram_addr;          /* 0x20 */
    u16 dsp_init_vector;    /* 0x24 */
    u16 dsp_resume_vector;  /* 0x26 */
    DSPCallback init_cb;    /* 0x28 */
    DSPCallback res_cb;     /* 0x2C */
    DSPCallback done_cb;    /* 0x30 */
    DSPCallback req_cb;     /* 0x34 */
    DSPTaskInfo *next;      /* 0x38 */
    DSPTaskInfo *prev;      /* 0x3C */
    OSTime t_context;       /* 0x40 */
    OSTime t_task;          /* 0x48 */
};

void DSPInit(void);
u32 DSPCheckMailToDSP(void);
void DSPSendMailToDSP(u32 mail);
DSPTaskInfo *DSPAddTask(DSPTaskInfo *task);

#endif
