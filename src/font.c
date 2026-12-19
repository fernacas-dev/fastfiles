#include "font.h"

#include <stdlib.h>
#include <string.h>

struct ff_font {
    FastFont *f;
};

ff_font_t *ff_font_open(const char *path, int px_size)
{
    FastFont *f = fast_font_open(path, px_size);
    if (!f) {
        return NULL;
    }
    ff_font_t *w = calloc(1, sizeof *w);
    if (!w) {
        fast_font_close(f);
        return NULL;
    }
    w->f = f;
    return w;
}

void ff_font_close(ff_font_t *f)
{
    if (!f) {
        return;
    }
    fast_font_close(f->f);
    free(f);
}

int ff_font_height(const ff_font_t *f)
{
    return fast_font_line_height(f->f);
}

void ff_font_measure(const ff_font_t *f, const char *text, int *w, int *h)
{
    if (w) {
        *w = fast_font_text_width(f->f, text);
    }
    if (h) {
        *h = fast_font_line_height(f->f);
    }
}

int ff_font_draw(ff_font_t *f, FastCanvas *c, const char *text, float x, float y,
                 FfColor color, const FfRect *clip)
{
    FfClipSave saved = {0, 0, 0, 0};
    if (clip) {
        saved = ff_clip_push(c, clip);
    }
    fast_font_draw(f->f, c, text, x, y, 0.0f, FAST_ALIGN_LEFT, color);
    if (clip) {
        ff_clip_pop(c, saved);
    }
    return fast_font_text_width(f->f, text);
}

static int cont_byte(unsigned char b)
{
    return (b & 0xC0u) == 0x80u;
}

int ff_font_draw_fit(ff_font_t *f, FastCanvas *c, const char *text, float x, float y,
                     FfColor color, int max_w, const FfRect *clip)
{
    if (fast_font_text_width(f->f, text) <= max_w) {
        return ff_font_draw(f, c, text, x, y, color, clip);
    }
    /* Busca el prefijo más largo (en límites de carácter) + "..." que quepa. */
    char buf[1024];
    buf[0] = '\0';
    size_t len = strlen(text);
    size_t cut = len;
    while (cut > 0) {
        cut--;
        while (cut > 0 && cont_byte((unsigned char)text[cut])) {
            cut--;
        }
        if (cut + 4 > sizeof buf) {
            continue;
        }
        memcpy(buf, text, cut);
        memcpy(buf + cut, "...", 4);
        if (fast_font_text_width(f->f, buf) <= max_w) {
            break;
        }
        buf[0] = '\0';
    }
    return ff_font_draw(f, c, buf, x, y, color, clip);
}
