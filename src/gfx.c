#include "gfx.h"

#include <time.h>

#include <fast/theme.h>

FfClipSave ff_clip_push(FastCanvas *c, const FfRect *r)
{
    FfClipSave s = {c->clip_x0, c->clip_y0, c->clip_x1, c->clip_y1};
    FastRect fr = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    fast_canvas_set_clip(c, fr);
    return s;
}

void ff_clip_pop(FastCanvas *c, FfClipSave saved)
{
    c->clip_x0 = saved.x0;
    c->clip_y0 = saved.y0;
    c->clip_x1 = saved.x1;
    c->clip_y1 = saved.y1;
}

void ff_fill(FastCanvas *c, FfRect r, FfColor col)
{
    if (r.w <= 0 || r.h <= 0) {
        return;
    }
    FastRect fr = {(float)r.x, (float)r.y, (float)r.w, (float)r.h};
    fast_canvas_fill_rect(c, fr, col);
}

void ff_frame(FastCanvas *c, FfRect r, FfColor col)
{
    if (r.w <= 0 || r.h <= 0) {
        return;
    }
    FastRect fr = {(float)r.x, (float)r.y, (float)r.w, (float)r.h};
    fast_canvas_stroke_rect(c, fr, col);
}

void ff_fill_round(FastCanvas *c, FfRect r, FfColor col)
{
    if (r.w <= 0 || r.h <= 0) {
        return;
    }
    FastRect fr = {(float)r.x, (float)r.y, (float)r.w, (float)r.h};
    fast_canvas_fill_round_rect(c, fr, FAST_UI_RADIUS, col);
}

void ff_frame_round(FastCanvas *c, FfRect r, FfColor col)
{
    if (r.w <= 0 || r.h <= 0) {
        return;
    }
    FastRect fr = {(float)r.x, (float)r.y, (float)r.w, (float)r.h};
    fast_canvas_stroke_round_rect(c, fr, FAST_UI_RADIUS, col);
}

void ff_line(FastCanvas *c, int x0, int y0, int x1, int y1, FfColor col)
{
    fast_canvas_line(c, x0, y0, x1, y1, col);
}

uint32_t ff_ticks_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}
