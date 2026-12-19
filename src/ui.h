#ifndef FF_UI_H
#define FF_UI_H

#include "app.h"
#include "gfx.h"

void ui_draw(struct ff_app *app);

/* Hit testing helpers for input.c */
void ui_header_rects(const struct ff_app *app, FfRect *back, FfRect *fwd,
                     FfRect *up, FfRect *path, FfRect *search);
int ui_sidebar_index_at(const struct ff_app *app, int mx, int my);
/* Clic en un segmento de la ruta (migas): copia la ruta de ese segmento en out. */
int ui_crumb_hit(const struct ff_app *app, int mx, int my, char *out, size_t cap);
int ui_file_index_at(const struct ff_app *app, int mx, int my);
/* Botón i (0 cuadrícula, 1 lista, 2 detalle) del selector de vista. */
void ui_view_button_rect(const struct ff_app *app, int i, FfRect *r);
/* Columna de la cabecera de Detalle bajo el puntero (0 nombre, 1 tamaño, 2 fecha,
   3 tipo), o -1. */
int ui_detail_column_at(const struct ff_app *app, int mx, int my);
void ui_file_view_rect(const struct ff_app *app, FfRect *r);

/* Context menu: returns action id (>=0) at point, or -1. Actions: */
enum ff_menu_action {
    FF_MENU_NONE = -1,
    FF_MENU_OPEN = 0,
    FF_MENU_COPY,
    FF_MENU_CUT,
    FF_MENU_PASTE,
    FF_MENU_RENAME,
    FF_MENU_DELETE,
    FF_MENU_PROPERTIES,
    FF_MENU_NEW_FOLDER,
    FF_MENU_REFRESH,
    FF_MENU_EXTRACT
};
int ui_menu_action_at(const struct ff_app *app, int mx, int my);
void ui_menu_rect(const struct ff_app *app, FfRect *r);
int ui_menu_count(const struct ff_app *app);

/* Dialog buttons: 0 = cancel/OK-left, 1 = confirm-right, -1 none */
int ui_dialog_button_at(const struct ff_app *app, int mx, int my);
void ui_dialog_rect(const struct ff_app *app, FfRect *r);

int ui_content_rows(const struct ff_app *app, int *cols_out, int *cell_w, int *cell_h);

#endif
