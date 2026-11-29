/* Playback: reading and writing recorded playback elements. */

#include "common.h"

/* .sbss comes out in reverse definition order. */
s32 g_playbackPos;
s32 g_playbackFinish;
s32 g_playbackStatus;
s32 g_pauseState;
s32 g_fileIOHandle = -1;
s32 g_playbackCache[4096];
extern u32 File_Read(s32, s32, void *);
s32 File_Write();
void File_Close();


/* Returns the next element from the playback cache. Refills the cache from the file in 0x4000-byte reads; when the last element is reached it closes the file, stops playback and pauses. */
s32 Playback_GetElement(void) {
    s32 result;

    if ((u32)g_playbackPos == (u32)g_playbackFinish) {
        File_Close(g_fileIOHandle);
        g_fileIOHandle = -1;
        g_playbackStatus = 0;
        g_pauseState = 1;
        result = g_playbackCache[g_playbackPos];
    } else {
        result = g_playbackCache[g_playbackPos++];
        if (g_playbackPos == 0x1000U) {
            u32 n = File_Read(g_fileIOHandle, 0x4000, (void *)g_playbackCache);
            g_playbackPos = 0;
            if (n != 0x4000) {
                g_playbackFinish = n - 1;
            }
        }
    }
    return result;
}

/* Appends one word to the playback cache and flushes the full 0x4000-byte cache to the file when it fills up. */
void Playback_PutElement(s32 element) {
    g_playbackCache[g_playbackPos++] = element;
    if (g_playbackPos == 0x1000U) {
        File_Write(g_fileIOHandle, 0x4000, g_playbackCache);
        g_playbackPos = 0;
    }
}
