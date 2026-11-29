#include "common.h"

/* Stub: movie manager teardown; intentionally does nothing in the release build. */
void MovieManager_Destroy(void) {

}

/* Stub: movie textures are not indexed in this build; always returns 0. */
s32 MovieManager_GetTextureIndex(void) {
    return 0;
}
