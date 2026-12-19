#ifndef FF_ICONS_H
#define FF_ICONS_H

#include <fast/image.h>

/* Iconos del tema (PNG de libfast). Se cargan al primer uso y se guardan. */
typedef enum {
    FF_ICN_FOLDER,
    FF_ICN_FILE,
    FF_ICN_FILE_TEXT,
    FF_ICN_FILE_IMAGE,
    FF_ICN_FILE_AUDIO,
    FF_ICN_FILE_VIDEO,
    FF_ICN_FILE_ARCHIVE,
    FF_ICN_FILE_LINK,
    FF_ICN_HOME,
    FF_ICN_BACK,
    FF_ICN_FORWARD,
    FF_ICN_UP,
    FF_ICN_VIEW_GRID,
    FF_ICN_VIEW_LIST,
    FF_ICN_VIEW_DETAIL,
    FF_ICN_COUNT
} ff_icon_t;

/* px debe ser 16, 24, 32 o 48. Devuelve NULL si el icono no está instalado. */
const FastImage *ff_icon(ff_icon_t id, int px);
void ff_icons_free(void);

#endif
