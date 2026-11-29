#include "StateMovie.h"
#include "GameSettings.h"
#include "Mpeg.h"
#include "ProcessManager.h"
#include "StateGameManager.h"
#include "StateManager.h"
#include "TimeHandler.h"
#include "input.h"

u32 strlen(const char *s);

/* This file was built with string literals in the read-only sections. */
#pragma readonly_strings on

#define MOVIE_NAME_MAX 32
#define SKIP_DELAY_FRAMES 10

/* Only [0] of g_returnState and g_buttonUpCnt is used; see TimeHandler.c for why
   they stay arrays. */
s32 g_returnState[2] = {4};     /* state to queue once the movies end */
s8 g_buttonUpCnt[8];            /* frames since the skip buttons were last down */
char *g_moviePlaybackName;
u32 g_curMovieIndex;

/* Selects what the movie state plays next: a comma-separated list of movie files. */
void StateMovie_SetMovieToPlay(char *movies) {
    g_moviePlaybackName = movies;
}

/* Copies the next name out of the movie list, or returns NULL at the end of it. */
static inline char *StateMovie_GetNextMovie(void) {
    static char buffer[MOVIE_NAME_MAX];
    u32 count = 0;
    u32 len;
    char *src;
    char *dst;

    if (g_moviePlaybackName == NULL) {
        return NULL;
    }
    len = strlen(g_moviePlaybackName);
    if (g_curMovieIndex >= len) {
        return NULL;
    }
    dst = buffer;
    src = g_moviePlaybackName + g_curMovieIndex;
    while (g_curMovieIndex < len) {
        if (*src != ',') {
            *dst = *src;
            count++;
            dst++;
        } else {
            g_curMovieIndex++;
            break;
        }
        src++;
        g_curMovieIndex++;
    }
    buffer[count] = 0;
    return buffer;
}

/* Enters the movie state, starting the first movie in the list. */
s32 StateMovie_Init(s32 returnState) {
    AudioSettings *audio = GameSettings_GetAudioSettings();

    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", NULL, TimeHandler_Heartbeat, NULL, 0);
    ProcessManager_Add("Input", Input_Init, Input_Heartbeat, NULL, 0);
    g_curMovieIndex = 0;
    Mpeg_Create();
    Mpeg_StartMovie(StateMovie_GetNextMovie(), audio->musicVolume / 100.0f);
    g_returnState[0] = returnState;
    g_buttonUpCnt[0] = 0;
    return 1;
}

s32 StateMovie_Shutdown(void) {
    StateGameManager_RefreshMCPTextures();
    return 1;
}

/* Moves on to the next movie when the current one ends or is skipped (skipping needs
   the buttons to have been up for a few frames first), and returns to the previous
   state after the last one. */
s32 StateMovie_Heartbeat(void) {
    char *nextMovie;
    AudioSettings *audio;
    s8 skipPressed;

    ProcessManager_Heartbeat(0);
    skipPressed = (Input_KeyPress(0, 9) != 0 || Input_KeyPress(0, 0) != 0);
    if (Mpeg_Heartbeat() == 0 || (skipPressed && (u8)g_buttonUpCnt[0] > SKIP_DELAY_FRAMES)) {
        nextMovie = StateMovie_GetNextMovie();
        Mpeg_StopMovie();
        if (nextMovie != NULL) {
            audio = GameSettings_GetAudioSettings();
            Mpeg_Destroy();
            Mpeg_Create();
            Mpeg_StartMovie(nextMovie, audio->sfxVolume / 100.0f);
            g_buttonUpCnt[0] = 0;
        } else {
            g_moviePlaybackName = NULL;
            Mpeg_Destroy();
            StateManager_QueueChange(g_returnState[0]);
            return 1;
        }
    } else if (!skipPressed) {
        g_buttonUpCnt[0]++;
    } else {
        g_buttonUpCnt[0] = 0;
    }
    Mpeg_Render();
    return 1;
}
