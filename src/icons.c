#include "icons.h"

#include <stdbool.h>
#include <stddef.h>

static const char *const names[FF_ICN_COUNT] = {
    "folder", "file", "file-text", "file-image", "file-audio", "file-video",
    "file-archive", "file-link", "home", "back", "forward", "up",
    "view-grid", "view-list", "view-detail",
};

#define SIZE_COUNT 4
static const int sizes[SIZE_COUNT] = {16, 24, 32, 48};

static FastImage *cache[FF_ICN_COUNT][SIZE_COUNT];
static bool tried[FF_ICN_COUNT][SIZE_COUNT];

static int size_index(int px)
{
    for (int i = 0; i < SIZE_COUNT; i++) {
        if (sizes[i] == px) {
            return i;
        }
    }
    return -1;
}

const FastImage *ff_icon(ff_icon_t id, int px)
{
    int si = size_index(px);
    if (si < 0 || (int)id < 0 || id >= FF_ICN_COUNT) {
        return NULL;
    }
    if (!tried[id][si]) {
        tried[id][si] = true;
        cache[id][si] = fast_icon_load(names[id], px);
    }
    return cache[id][si];
}

void ff_icons_free(void)
{
    for (int i = 0; i < FF_ICN_COUNT; i++) {
        for (int s = 0; s < SIZE_COUNT; s++) {
            fast_image_free(cache[i][s]);
            cache[i][s] = NULL;
            tried[i][s] = false;
        }
    }
}
