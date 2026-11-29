#ifndef MPEG_H
#define MPEG_H

#include "common.h"

void Mpeg_Create(void);
void Mpeg_Destroy(void);
u32 Mpeg_StartMovie(char *path, f32 volume);
void Mpeg_StopMovie(void);
s8 Mpeg_Heartbeat(void); /* 0 once the movie has finished */
void Mpeg_Render(void);

#endif
