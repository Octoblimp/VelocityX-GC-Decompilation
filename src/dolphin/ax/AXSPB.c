/* Dolphin SDK AX library: the studio parameter block (mixer bus state and depop totals). */

#include "common.h"

void __AXSPBInit(void);
void *__AXGetStudio(void);
extern u8 __AXStudio[1616];
extern s32 __AXSpbAL;
extern s32 __AXSpbAR;
extern s32 __AXSpbAS;
extern s32 __AXSpbAAL;
extern s32 __AXSpbAAR;
extern s32 __AXSpbAAS;
extern s32 __AXSpbABL;
extern s32 __AXSpbABR;
extern s32 __AXSpbABS;

/* Returns the AX studio (mixer output bus) structure pointer. */
void *__AXGetStudio(void) {
    return __AXStudio;
}

/* Resets the AX sample-position-buffer accumulators (aux B/A/main, S/R/L) to zero. */
void __AXSPBInit(void) {
    __AXSpbABS = 0;
    __AXSpbABR = 0;
    __AXSpbABL = 0;
    __AXSpbAAS = 0;
    __AXSpbAAR = 0;
    __AXSpbAAL = 0;
    __AXSpbAS = 0;
    __AXSpbAR = 0;
    __AXSpbAL = 0;
}

/* Dolphin SDK AX: shutdown hook for the sample-playback buffer; intentionally empty. */
void __AXSPBQuit(void) {
}

/* AX voice parameter block: the depop (click-removal) mix levels start at 0x52 */
typedef struct AXVoiceDepop {
    u8 pad_00[0x52];
    s16 aL, aAuxAL, aAuxBL;
    s16 aR, aAuxAR, aAuxBR;
    s16 aS, aAuxAS, aAuxBS;
} AXVoiceDepop;
/* Accumulates a voice's depop levels into the SPB's running depop totals. */
void __AXDepopVoice(void *voice) {
    __AXSpbAL += ((AXVoiceDepop *)voice)->aL;
    __AXSpbAAL += ((AXVoiceDepop *)voice)->aAuxAL;
    __AXSpbABL += ((AXVoiceDepop *)voice)->aAuxBL;
    __AXSpbAR += ((AXVoiceDepop *)voice)->aR;
    __AXSpbAAR += ((AXVoiceDepop *)voice)->aAuxAR;
    __AXSpbABR += ((AXVoiceDepop *)voice)->aAuxBR;
    __AXSpbAS += ((AXVoiceDepop *)voice)->aS;
    __AXSpbAAS += ((AXVoiceDepop *)voice)->aAuxAS;
    __AXSpbABS += ((AXVoiceDepop *)voice)->aAuxBS;
}
