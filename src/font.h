#ifndef FF_FONT_H
#define FF_FONT_H

#include <fast/canvas.h>
#include <fast/font.h>

#include "gfx.h"

/* Fuente de FastFiles: envuelve FastFont de libfast. */
typedef struct ff_font ff_font_t;

/* path: ruta absoluta del TTF (o nombre que libfast sabe resolver). */
ff_font_t *ff_font_open(const char *path, int px_size);
void ff_font_close(ff_font_t *f);
int ff_font_height(const ff_font_t *f);
/* Mide texto UTF-8. */
void ff_font_measure(const ff_font_t *f, const char *text, int *w, int *h);
/* Dibuja con la esquina superior izquierda en (x,y). clip puede ser NULL.
 * Devuelve el ancho dibujado. */
int ff_font_draw(ff_font_t *f, FastCanvas *c, const char *text, float x, float y,
                 FfColor color, const FfRect *clip);
/* Igual, pero recortado con "..." para que quepa en max_w. */
int ff_font_draw_fit(ff_font_t *f, FastCanvas *c, const char *text, float x, float y,
                     FfColor color, int max_w, const FfRect *clip);

#endif
