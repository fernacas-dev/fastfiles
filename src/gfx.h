#ifndef FF_GFX_H
#define FF_GFX_H

/* Pequeña capa de dibujo sobre libfast (FastCanvas). Sustituye a los
 * primitivas de dibujo que necesitaba FastFiles. */

#include <stdint.h>

#include <fast/canvas.h>
#include <fast/color.h>

typedef struct {
    int x;
    int y;
    int w;
    int h;
} FfRect;

typedef FastColor FfColor;

/* Recorte guardado para poder anidar clips. */
typedef struct {
    int x0;
    int y0;
    int x1;
    int y1;
} FfClipSave;

/* Intersecta el recorte con r y devuelve el anterior. */
FfClipSave ff_clip_push(FastCanvas *c, const FfRect *r);
void ff_clip_pop(FastCanvas *c, FfClipSave saved);

void ff_fill(FastCanvas *c, FfRect r, FfColor col);
/* Contorno de 1 px dentro de r. */
void ff_frame(FastCanvas *c, FfRect r, FfColor col);
/* Versiones con esquinas redondeadas (FAST_UI_RADIUS, de libfast). */
void ff_fill_round(FastCanvas *c, FfRect r, FfColor col);
void ff_frame_round(FastCanvas *c, FfRect r, FfColor col);
/* Línea entre dos puntos (Bresenham). */
void ff_line(FastCanvas *c, int x0, int y0, int x1, int y1, FfColor col);

/* Milisegundos desde un origen monótono (para el parpadeo del cursor). */
uint32_t ff_ticks_ms(void);

#endif
