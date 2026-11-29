#ifndef STATEMOVIE_H
#define STATEMOVIE_H

#include "common.h"

void StateMovie_SetMovieToPlay(char *movies);
s32 StateMovie_Init(s32 returnState);
s32 StateMovie_Shutdown(void);
s32 StateMovie_Heartbeat(void);

#endif
