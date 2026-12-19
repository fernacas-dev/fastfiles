#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include <fast/theme.h>
#include <fast/x11.h>

#include "icons.h"

#define HDR_H 48
#define STATUS_H 28
#define VIEW_BTN_W 36
#define VIEW_BTN_GAP 4
#define VIEWS_W (3 * VIEW_BTN_W + 2 * VIEW_BTN_GAP)
#define DETAIL_HEAD_H 26
#define LIST_ROW_H 22
#define LIST_COL_W 240
#define COL_PAD 12
#define SIDEBAR_W 200

/* Colores del tema Catppuccin Mocha de libfast (sin valores propios). */
#define COL_BG (fast_theme()->bg)
#define COL_SURFACE (fast_theme()->panel)
#define COL_SURFACE2 (fast_theme()->surface)
#define COL_TEXT (fast_theme()->text)
#define COL_MUTED (fast_theme()->text_muted)
#define COL_SEL (fast_theme()->surface_hover)
#define COL_BORDER (fast_theme()->separator)
#define COL_ACCENT (fast_theme()->accent)

void ui_header_rects(const struct ff_app *app, FfRect *back, FfRect *fwd,
                     FfRect *up, FfRect *path, FfRect *search)
{
    int w = app->win_w;
    if (back) {
        back->x = 8;
        back->y = 8;
        back->w = 36;
        back->h = 32;
    }
    if (fwd) {
        fwd->x = 48;
        fwd->y = 8;
        fwd->w = 36;
        fwd->h = 32;
    }
    if (up) {
        up->x = 88;
        up->y = 8;
        up->w = 36;
        up->h = 32;
    }
    int search_w = 180;
    if (w < 500) {
        search_w = 110;
    }
    if (search) {
        search->x = w - search_w - 8;
        search->y = 8;
        search->w = search_w;
        search->h = 32;
    }
    if (path) {
        path->x = 132;
        path->y = 8;
        path->w = w - 132 - search_w - 16 - VIEWS_W - 8;
        if (path->w < 40) {
            path->w = 40;
        }
        path->h = 32;
    }
}

void ui_file_view_rect(const struct ff_app *app, FfRect *r)
{
    int sx = (app->cfg.sidebar && app->sidebar_count > 0) ? SIDEBAR_W : 0;
    r->x = sx;
    r->y = HDR_H;
    r->w = app->win_w - sx;
    r->h = app->win_h - HDR_H - STATUS_H;
    if (r->w < 0) {
        r->w = 0;
    }
    if (r->h < 0) {
        r->h = 0;
    }
}

int ui_content_rows(const struct ff_app *app, int *cols_out, int *cell_w, int *cell_h)
{
    FfRect v;
    ui_file_view_rect(app, &v);
    int cw = 112;
    int ch = app->cfg.icon_size + 40;
    if (ch < 80) {
        ch = 80;
    }
    if (app->view == FF_VIEW_LIST) {
        cw = LIST_COL_W;
        ch = LIST_ROW_H;
    } else if (app->view == FF_VIEW_DETAIL) {
        cw = v.w > 24 ? v.w - 24 : 1;
        ch = LIST_ROW_H;
    }
    int cols = v.w > 24 ? (v.w - 24) / cw : 1;
    if (cols < 1) {
        cols = 1;
    }
    if (cols_out) {
        *cols_out = cols;
    }
    if (cell_w) {
        *cell_w = cw;
    }
    if (cell_h) {
        *cell_h = ch;
    }
    size_t n = app->entry_count;
    int rows = (int)((n + (size_t)cols - 1UL) / (size_t)cols);
    return rows;
}

int ui_sidebar_index_at(const struct ff_app *app, int mx, int my)
{
    if (!app->cfg.sidebar) {
        return -1;
    }
    if (mx < 0 || mx >= SIDEBAR_W) {
        return -1;
    }
    int y0 = HDR_H + 8;
    int ih = 32;
    int idx = (my - y0) / ih;
    if (idx < 0 || (size_t)idx >= app->sidebar_count) {
        return -1;
    }
    int top = y0 + idx * ih;
    if (my < top || my >= top + ih) {
        return -1;
    }
    return idx;
}

void ui_view_button_rect(const struct ff_app *app, int i, FfRect *r)
{
    FfRect search;
    ui_header_rects(app, NULL, NULL, NULL, NULL, &search);
    r->x = search.x - 8 - VIEWS_W + i * (VIEW_BTN_W + VIEW_BTN_GAP);
    r->y = 8;
    r->w = VIEW_BTN_W;
    r->h = 32;
}

/* Arriba del contenido: en Detalle, debajo de la cabecera de columnas. */
static int list_top(const struct ff_app *app)
{
    return app->view == FF_VIEW_DETAIL ? DETAIL_HEAD_H + 4 : 12;
}

/* Columnas de Detalle, a partir de la vista. Compartido por dibujo y clics. */
struct det_cols {
    int name_x, name_w, size_x, size_w, date_x, date_w, kind_x, kind_w;
};

static void detail_cols(const FfRect *v, struct det_cols *d)
{
    int right = v->x + v->w - 12;
    d->kind_w = 110;
    d->date_w = 150;
    d->size_w = 90;
    d->kind_x = right - d->kind_w;
    d->date_x = d->kind_x - d->date_w;
    d->size_x = d->date_x - d->size_w;
    d->name_x = v->x + 12;
    d->name_w = d->size_x - d->name_x - 12;
    if (d->name_w < 40) {
        d->name_w = 40;
    }
}

int ui_detail_column_at(const struct ff_app *app, int mx, int my)
{
    FfRect v;
    ui_file_view_rect(app, &v);
    if (app->view != FF_VIEW_DETAIL || my < v.y || my >= v.y + DETAIL_HEAD_H) {
        return -1;
    }
    struct det_cols d;
    detail_cols(&v, &d);
    if (mx >= d.name_x && mx < d.name_x + d.name_w) {
        return 0;
    }
    if (mx >= d.size_x && mx < d.size_x + d.size_w) {
        return 1;
    }
    if (mx >= d.date_x && mx < d.date_x + d.date_w) {
        return 2;
    }
    if (mx >= d.kind_x && mx < d.kind_x + d.kind_w) {
        return 3;
    }
    return -1;
}

int ui_file_index_at(const struct ff_app *app, int mx, int my)
{
    FfRect v;
    ui_file_view_rect(app, &v);
    if (mx < v.x || mx >= v.x + v.w || my < v.y || my >= v.y + v.h) {
        return -1;
    }
    int cols = 1, cw = 112, ch = 100;
    ui_content_rows(app, &cols, &cw, &ch);
    int x0 = v.x + 12;
    int y0 = v.y + list_top(app) - (int)app->scroll_offset;
    int lx = mx - x0;
    int ly = my - y0;
    if (lx < 0 || ly < 0) {
        return -1;
    }
    int col = lx / cw;
    int row = ly / ch;
    if (col >= cols) {
        return -1;
    }
    int fx = lx - col * cw;
    int fy = ly - row * ch;
    if (fx < 0 || fx >= cw || fy < 0 || fy >= ch) {
        return -1;
    }
    long idx = (long)row * (long)cols + (long)col;
    if (idx < 0 || (size_t)idx >= app->entry_count) {
        return -1;
    }
    return (int)idx;
}

/* ---------- drawing helpers ---------- */

static void draw_rect(FastCanvas *c, const FfRect *rc, FfColor col)
{
    ff_fill(c, *rc, col);
}

static bool point_in(const FfRect *r, int x, int y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

/* Tarjetas, botones y campos: esquinas de FAST_UI_RADIUS. */
static void draw_round(FastCanvas *c, const FfRect *rc, FfColor col)
{
    ff_fill_round(c, *rc, col);
}

static void draw_round_outline(FastCanvas *c, const FfRect *rc, FfColor col)
{
    ff_frame_round(c, *rc, col);
}

static void draw_icon(FastCanvas *c, enum ff_file_kind kind, int x, int y, int s)
{
    FfColor folder = {232, 184, 90, 255};
    FfColor folder_d = {190, 145, 60, 255};
    FfColor file = {180, 190, 205, 255};
    FfColor txt = {130, 200, 140, 255};
    FfColor img = {140, 180, 230, 255};
    FfColor aud = {200, 150, 220, 255};
    FfColor vid = {230, 140, 140, 255};
    FfColor arc = {220, 200, 130, 255};
    FfColor lnk = {140, 220, 220, 255};
    FfColor spc = {120, 120, 130, 255};

    if (kind == FF_KIND_DIR) {
        FfRect tab = {x, y, (int)((float)s * 0.4f), (int)((float)s * 0.16f)};
        FfRect body = {x, y + (int)((float)s * 0.12f), s, (int)((float)s * 0.72f)};
        ff_fill(c, tab, folder_d);
        ff_fill(c, body, folder);
        return;
    }
    FfColor col = file;
    switch (kind) {
    case FF_KIND_TEXT:
        col = txt;
        break;
    case FF_KIND_IMAGE:
        col = img;
        break;
    case FF_KIND_AUDIO:
        col = aud;
        break;
    case FF_KIND_VIDEO:
        col = vid;
        break;
    case FF_KIND_ARCHIVE:
        col = arc;
        break;
    case FF_KIND_LINK:
        col = lnk;
        break;
    case FF_KIND_SPECIAL:
        col = spc;
        break;
    default:
        break;
    }
    int bw = (int)((float)s * 0.7f);
    FfRect body = {x, y, bw, s};
    ff_fill(c, body, col);
    /* esquina doblada */
    FfColor bgc = {28, 28, 34, 255};
    ff_line(c, x + bw - 10, y, x + bw, y + 10, bgc);
    /* líneas de "texto" */
    if (kind == FF_KIND_TEXT) {
        FfColor ln = {40, 60, 45, 255};
        for (int i = 0; i < 3; i++) {
            int ly = y + s / 3 + i * 8;
            ff_line(c, x + 6, ly, x + bw - 6, ly, ln);
        }
    }
}

/* Tamaño de icono de la biblioteca más cercano por debajo de s. */
static int icon_px_for(int s)
{
    if (s >= 48) {
        return 48;
    }
    if (s >= 32) {
        return 32;
    }
    if (s >= 24) {
        return 24;
    }
    return 16;
}

static ff_icon_t icon_for_kind(enum ff_file_kind kind)
{
    switch (kind) {
    case FF_KIND_DIR:
        return FF_ICN_FOLDER;
    case FF_KIND_TEXT:
        return FF_ICN_FILE_TEXT;
    case FF_KIND_IMAGE:
        return FF_ICN_FILE_IMAGE;
    case FF_KIND_AUDIO:
        return FF_ICN_FILE_AUDIO;
    case FF_KIND_VIDEO:
        return FF_ICN_FILE_VIDEO;
    case FF_KIND_ARCHIVE:
        return FF_ICN_FILE_ARCHIVE;
    case FF_KIND_LINK:
        return FF_ICN_FILE_LINK;
    default:
        return FF_ICN_FILE;
    }
}

/* Icono de archivo centrado en el cuadro s x s. Sin PNG, dibujo por formas. */
static void draw_entry_icon(FastCanvas *c, enum ff_file_kind kind, int x, int y, int s)
{
    const FastImage *img = ff_icon(icon_for_kind(kind), icon_px_for(s));
    if (img == NULL) {
        draw_icon(c, kind, x, y, s);
        return;
    }
    fast_canvas_draw_image(c, img, x + (s - img->width) / 2, y + (s - img->height) / 2);
}

static void draw_text_btn(struct ff_app *app, const FfRect *rc, const char *label,
                          bool active);

/* Botón con icono de 24 px; sin icono instalado, usa el texto. */
static void draw_icon_btn(struct ff_app *app, const FfRect *rc, ff_icon_t id,
                          const char *fallback)
{
    const FastImage *img = ff_icon(id, 24);
    if (img == NULL) {
        draw_text_btn(app, rc, fallback, false);
        return;
    }
    draw_round(app->canvas, rc, COL_SURFACE2);
    draw_round_outline(app->canvas, rc, COL_BORDER);
    fast_canvas_draw_image(app->canvas, img, rc->x + (rc->w - img->width) / 2,
                           rc->y + (rc->h - img->height) / 2);
}

static void draw_text_btn(struct ff_app *app, const FfRect *rc, const char *label,
                          bool active)
{
    FfColor bg = active ? COL_SEL : COL_SURFACE2;
    draw_round(app->canvas, rc, bg);
    draw_round_outline(app->canvas, rc, COL_BORDER);
    int tw = 0, th = 0;
    ff_font_measure(app->font, label, &tw, &th);
    float tx = (float)rc->x + ((float)rc->w - (float)tw) / 2.0f;
    float ty = (float)rc->y + ((float)rc->h - (float)ff_font_height(app->font)) / 2.0f;
    ff_font_draw(app->font, app->canvas, label, tx, ty, COL_TEXT, rc);
}


/* Migas de la ruta: cada carpeta de current_path es un segmento clicable. Si no caben,
   se ocultan los primeros y aparece "…". */
#define CRUMB_MAX 128
#define CRUMB_SEP " \xe2\x80\xba "   /* " › " */

typedef struct {
    float x;
    int w;
    size_t begin, end; /* current_path[0..end) es la ruta de este segmento */
    bool dots;         /* marcador "…" de los segmentos ocultos */
} Crumb;

/* Rellena los segmentos visibles. Devuelve cuántos son; *first_visible indica el primero. */
static int crumbs_layout(const struct ff_app *app, const FfRect *path, Crumb *cr, int *first_visible)
{
    const char *p = app->current_path ? app->current_path : "/";
    size_t len = strlen(p);
    int n = 0;
    cr[n].begin = 0;
    cr[n].end = 1;
    cr[n].dots = false;
    n++;
    size_t i = 1;
    while (i < len && n < CRUMB_MAX) {
        size_t j = i;
        while (j < len && p[j] != '/') {
            j++;
        }
        if (j > i) {
            cr[n].begin = i;
            cr[n].end = j;
            cr[n].dots = false;
            n++;
        }
        i = j + 1;
    }
    int sepw = 0, sh = 0, dotw = 0;
    ff_font_measure(app->font, CRUMB_SEP, &sepw, &sh);
    ff_font_measure(app->font, "\xe2\x80\xa6", &dotw, &sh);
    int avail = path->w - 16;
    int widths[CRUMB_MAX];
    int total = 0;
    for (int k = 0; k < n; k++) {
        char lab[512];
        if (cr[k].begin == 0 && cr[k].end == 1) {
            snprintf(lab, sizeof lab, "/");
        } else {
            size_t l = cr[k].end - cr[k].begin;
            if (l >= sizeof lab) {
                l = sizeof lab - 1;
            }
            memcpy(lab, p + cr[k].begin, l);
            lab[l] = '\0';
        }
        ff_font_measure(app->font, lab, &widths[k], &sh);
        total += widths[k] + (k > 0 ? sepw : 0);
    }
    /* Si no caben, se ocultan los primeros segmentos y se pone "…" delante. */
    int start = 0;
    while (total > avail && start < n - 1) {
        total -= widths[start] + (start > 0 ? sepw : 0);
        start++;
    }
    if (start > 0) {
        total += dotw + sepw;
    }
    int out = 0;
    float x = (float)path->x + 8.0f;
    if (start > 0) {
        cr[0].dots = true;
        cr[0].begin = cr[0].end = 0;
        cr[0].x = x;
        cr[0].w = dotw;
        x += (float)(dotw + sepw);
        out = 1;
    }
    for (int k = start; k < n; k++) {
        Crumb c2 = cr[k];
        c2.x = x;
        c2.w = widths[k];
        cr[out] = c2;
        x += (float)(widths[k] + sepw);
        out++;
    }
    /* Los primeros segmentos se reescriben; "out" es el total visible. */
    if (first_visible) {
        *first_visible = start;
    }
    return out;
}

/* Hace clic en un segmento de la ruta: copia su ruta en out. */
int ui_crumb_hit(const struct ff_app *app, int mx, int my, char *out, size_t cap)
{
    FfRect path, back, fwd, up, search;
    ui_header_rects(app, &back, &fwd, &up, &path, &search);
    if (mx < path.x || mx >= path.x + path.w || my < path.y || my >= path.y + path.h) {
        return 0;
    }
    Crumb cr[CRUMB_MAX];
    int n = crumbs_layout(app, &path, cr, NULL);
    const char *p = app->current_path ? app->current_path : "/";
    for (int k = 0; k < n; k++) {
        if (cr[k].dots || mx < cr[k].x || mx >= cr[k].x + (float)cr[k].w) {
            continue;
        }
        size_t l = cr[k].end;
        if (l == 0) {
            return 0;
        }
        if (l >= cap) {
            l = cap - 1;
        }
        memcpy(out, p, l);
        out[l] = '\0';
        return 1;
    }
    return 0;
}

static void draw_crumbs(struct ff_app *app, FastCanvas *c, const FfRect *path, const FfRect *clip)
{
    Crumb cr[CRUMB_MAX];
    int n = crumbs_layout(app, path, cr, NULL);
    const char *p = app->current_path ? app->current_path : "/";
    int sepw = 0, sh = 0;
    ff_font_measure(app->font, CRUMB_SEP, &sepw, &sh);
    float ty = (float)(path->y + 7);
    for (int k = 0; k < n; k++) {
        if (cr[k].dots) {
            ff_font_draw(app->font, c, "\xe2\x80\xa6", cr[k].x, ty, COL_MUTED, clip);
        } else {
            char lab[512];
            if (cr[k].begin == 0 && cr[k].end == 1) {
                snprintf(lab, sizeof lab, "/");
            } else {
                size_t l = cr[k].end - cr[k].begin;
                if (l >= sizeof lab) {
                    l = sizeof lab - 1;
                }
                memcpy(lab, p + cr[k].begin, l);
                lab[l] = '\0';
            }
            bool last = (k == n - 1);
            ff_font_draw(app->font, c, lab, cr[k].x, ty, last ? COL_TEXT : COL_MUTED, clip);
        }
        if (k < n - 1) {
            ff_font_draw(app->font, c, CRUMB_SEP, cr[k].x + (float)cr[k].w, ty, COL_MUTED, clip);
        }
    }
    (void)sepw;
}

static void draw_header(struct ff_app *app)
{
    FastCanvas *c = app->canvas;
    FfRect hdr = {0, 0, app->win_w, HDR_H};
    draw_rect(c, &hdr, COL_SURFACE);
    FfRect line = {0, HDR_H - 1, app->win_w, 1};
    draw_rect(c, &line, COL_BORDER);

    FfRect back, fwd, up, path, search;
    ui_header_rects(app, &back, &fwd, &up, &path, &search);
    draw_icon_btn(app, &back, FF_ICN_BACK, "<");
    draw_icon_btn(app, &fwd, FF_ICN_FORWARD, ">");
    draw_icon_btn(app, &up, FF_ICN_UP, "^");

    /* selector de vista: cuadrícula, lista, detalle */
    static const ff_icon_t view_icons[3] = {FF_ICN_VIEW_GRID, FF_ICN_VIEW_LIST, FF_ICN_VIEW_DETAIL};
    static const char *const view_fallback[3] = {"#", "=", "%"};
    for (int i = 0; i < 3; i++) {
        FfRect vb;
        ui_view_button_rect(app, i, &vb);
        bool active = (int)app->view == i;
        const FastImage *img = ff_icon(view_icons[i], 24);
        if (img == NULL) {
            draw_text_btn(app, &vb, view_fallback[i], active);
            continue;
        }
        draw_round(app->canvas, &vb, active ? COL_SEL : COL_SURFACE2);
        draw_round_outline(app->canvas, &vb, COL_BORDER);
        fast_canvas_draw_image(app->canvas, img, vb.x + (vb.w - img->width) / 2,
                               vb.y + (vb.h - img->height) / 2);
    }

    /* campo de ruta */
    bool path_focus = app->focus == FF_FOCUS_PATH;
    draw_round(c, &path, COL_BG);
    draw_round_outline(c, &path, path_focus ? COL_ACCENT : COL_BORDER);
    FfRect clip = {path.x + 6, path.y + 4, path.w - 12, path.h - 8};
    if (path_focus || app->path_editing) {
        char disp[4096];
        snprintf(disp, sizeof(disp), "%s", app->path_edit);
        if (path_focus && ((ff_ticks_ms() / 500) % 2 == 0)) {
            size_t l = strlen(disp);
            if (l + 2 < sizeof(disp)) {
                disp[l] = '|';
                disp[l + 1] = '\0';
            }
        }
        ff_font_draw_fit(app->font, c, disp, (float)(path.x + 8), (float)(path.y + 7), COL_TEXT,
                         path.w - 16, &clip);
    } else {
        draw_crumbs(app, c, &path, &clip);
    }

    /* campo de búsqueda */
    bool s_focus = app->focus == FF_FOCUS_SEARCH;
    draw_round(c, &search, COL_BG);
    draw_round_outline(c, &search, s_focus ? COL_ACCENT : COL_BORDER);
    FfRect sc = {search.x + 6, search.y + 4, search.w - 12, search.h - 8};
    char sbuf[300];
    if (app->search[0]) {
        snprintf(sbuf, sizeof(sbuf), "%s", app->search);
    } else {
        snprintf(sbuf, sizeof(sbuf), "Search");
    }
    FfColor sc_col = app->search[0] ? COL_TEXT : COL_MUTED;
    if (s_focus && ((ff_ticks_ms() / 500) % 2 == 0) && app->search[0]) {
        size_t l = strlen(sbuf);
        if (l + 2 < sizeof(sbuf)) {
            sbuf[l] = '|';
            sbuf[l + 1] = '\0';
        }
    }
    ff_font_draw_fit(app->font, c, sbuf, (float)(search.x + 8), (float)(search.y + 7), sc_col,
                     search.w - 16, &sc);
}

static void draw_sidebar(struct ff_app *app)
{
    if (!app->cfg.sidebar) {
        return;
    }
    FastCanvas *c = app->canvas;
    FfRect sb = {0, HDR_H, SIDEBAR_W, app->win_h - HDR_H - STATUS_H};
    draw_rect(c, &sb, COL_SURFACE);
    FfRect line = {SIDEBAR_W - 1, HDR_H, 1, app->win_h - HDR_H - STATUS_H};
    draw_rect(c, &line, COL_BORDER);
    int y0 = HDR_H + 8;
    for (size_t i = 0; i < app->sidebar_count; i++) {
        FfRect rc = {8, y0 + (int)i * 32, SIDEBAR_W - 16, 28};
        bool cur = app->current_path &&
                   strcmp(app->current_path, app->sidebar[i].path) == 0;
        bool hot = app->ptr_in && point_in(&rc, app->ptr_x, app->ptr_y);
        if (cur) {
            /* Neutral fill + accent bar: keeps blue icons readable on the active row. */
            draw_round(c, &rc, COL_SURFACE2);
            FfRect bar = {rc.x, rc.y + 4, 3, rc.h - 8};
            draw_rect(c, &bar, COL_ACCENT);
        } else {
            draw_round(c, &rc, hot ? COL_SURFACE2 : COL_SURFACE);
        }
        bool is_home = strcmp(app->sidebar[i].label, "Home") == 0;
        const FastImage *sic = ff_icon(is_home ? FF_ICN_HOME : FF_ICN_FOLDER, 16);
        int tx = rc.x + 10;
        if (sic != NULL) {
            fast_canvas_draw_image(c, sic, rc.x + 8, rc.y + (rc.h - sic->height) / 2);
            tx = rc.x + 30;
        }
        ff_font_draw_fit(app->font, c, app->sidebar[i].label, (float)tx,
                         (float)(rc.y + 5), cur ? COL_TEXT : COL_MUTED, rc.x + rc.w - 10 - tx,
                         &rc);
    }
}

static void format_size(uint64_t bytes, char *buf, size_t cap);

static void draw_status(struct ff_app *app)
{
    FastCanvas *c = app->canvas;
    FfRect st = {0, app->win_h - STATUS_H, app->win_w, STATUS_H};
    draw_rect(c, &st, COL_SURFACE);
    FfRect line = {0, app->win_h - STATUS_H, app->win_w, 1};
    draw_rect(c, &line, COL_BORDER);

    /* Izquierda: elementos; con selección, cuántos y el tamaño de los archivos. */
    char left[300];
    if (app->sel_count > 0) {
        uint64_t total = 0;
        for (size_t i = 0; i < app->sel_count; i++) {
            const struct ff_entry *e = &app->entries[app->selected[i]];
            if (!e->is_dir) {
                total += e->size;
            }
        }
        char size[48];
        format_size(total, size, sizeof(size));
        snprintf(left, sizeof(left), "%lu items · %lu selected (%s)",
                 (unsigned long)app->entry_count, (unsigned long)app->sel_count, size);
    } else {
        snprintf(left, sizeof(left), "%lu items", (unsigned long)app->entry_count);
    }
    ff_font_draw(app->font_small, c, left, 10.0f, (float)(app->win_h - STATUS_H + 6), COL_MUTED,
                 &st);

    /* centro: mensaje de estado */
    const char *stxt = fast_status_text(&app->status);
    if (stxt != NULL) {
        int sw = 0, sh = 0;
        ff_font_measure(app->font_small, stxt, &sw, &sh);
        float sx = (float)app->win_w / 2.0f - (float)sw / 2.0f;
        ff_font_draw(app->font_small, c, stxt, sx, (float)(app->win_h - STATUS_H + 6), COL_ACCENT,
                     &st);
    }

    /* derecha: espacio libre */
    uint64_t fb = 0;
    if (app->current_path) {
        fb = ff_free_bytes(app->current_path);
    }
    char right[128];
    double gb = (double)fb / 1e9;
    if (gb >= 1.0) {
        snprintf(right, sizeof(right), "%.1f GB free", gb);
    } else {
        snprintf(right, sizeof(right), "%.0f MB free", (double)fb / 1e6);
    }
    int rw = 0, rh = 0;
    ff_font_measure(app->font_small, right, &rw, &rh);
    ff_font_draw(app->font_small, c, right, (float)(app->win_w - rw - 10),
                 (float)(app->win_h - STATUS_H + 6), COL_MUTED, &st);
}

/* Vistas Lista y Detalle: una fila por elemento. */
static const char *kind_label(const struct ff_entry *e)
{
    if (e->is_dir) {
        return "Folder";
    }
    switch (e->kind) {
    case FF_KIND_TEXT:
        return "Text";
    case FF_KIND_IMAGE:
        return "Image";
    case FF_KIND_AUDIO:
        return "Audio";
    case FF_KIND_VIDEO:
        return "Video";
    case FF_KIND_ARCHIVE:
        return "Archive";
    case FF_KIND_LINK:
        return "Link";
    case FF_KIND_SPECIAL:
        return "Special";
    default:
        return "File";
    }
}

static void format_size(uint64_t bytes, char *buf, size_t cap)
{
    if (bytes < 1024u) {
        snprintf(buf, cap, "%lu B", (unsigned long)bytes);
    } else if (bytes < 1024u * 1024u) {
        snprintf(buf, cap, "%.1f KB", (double)bytes / 1024.0);
    } else if (bytes < 1024ull * 1024ull * 1024ull) {
        snprintf(buf, cap, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    } else {
        snprintf(buf, cap, "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    }
}

static void format_date(time_t t, char *buf, size_t cap)
{
    buf[0] = '\0';
    struct tm *tmv = t == 0 ? NULL : localtime(&t);
    if (tmv != NULL) {
        strftime(buf, cap, "%Y-%m-%d %H:%M", tmv);
    }
}

static void draw_detail_header(struct ff_app *app, FfRect *v)
{
    FastCanvas *c = app->canvas;
    FfRect h = {v->x, v->y, v->w, DETAIL_HEAD_H};
    draw_rect(c, &h, COL_SURFACE);
    FfRect line = {v->x, v->y + DETAIL_HEAD_H - 1, v->w, 1};
    draw_rect(c, &line, COL_BORDER);

    struct det_cols d;
    detail_cols(v, &d);
    static const char *const titles[4] = {"Name", "Size", "Modified", "Type"};
    static const enum ff_sort by[4] = {FF_SORT_NAME, FF_SORT_SIZE, FF_SORT_MODIFIED, FF_SORT_KIND};
    const int xs[4] = {d.name_x, d.size_x, d.date_x, d.kind_x};
    const int ws[4] = {d.name_w, d.size_w, d.date_w, d.kind_w};
    float ty = (float)v->y + ((float)DETAIL_HEAD_H - (float)ff_font_height(app->font_small)) / 2.0f;
    for (int i = 0; i < 4; i++) {
        bool on = app->sort_by == by[i];
        char label[32];
        snprintf(label, sizeof(label), "%s%s", titles[i],
                 on ? (app->sort_desc ? " ▼" : " ▲") : "");
        int tw = 0, th = 0;
        ff_font_measure(app->font_small, label, &tw, &th);
        /* La columna de tamaño va alineada a la derecha, como sus valores. */
        float tx = i == 1 ? (float)(xs[i] + ws[i] - COL_PAD - tw) : (float)(xs[i] + (i == 0 ? 6 : COL_PAD));
        ff_font_draw(app->font_small, c, label, tx, ty, on ? COL_TEXT : COL_MUTED, &h);
    }
}

static void draw_rows(struct ff_app *app, FfRect *v)
{
    FastCanvas *c = app->canvas;
    bool detail = app->view == FF_VIEW_DETAIL;
    int cols = 1, cw = 0, ch = LIST_ROW_H;
    ui_content_rows(app, &cols, &cw, &ch);

    FfClipSave saved = ff_clip_push(c, v);
    if (detail) {
        draw_detail_header(app, v);
    }
    struct det_cols d;
    detail_cols(v, &d);
    int x0 = v->x + 12;
    int y0 = v->y + list_top(app) - (int)app->scroll_offset;
    const int icon_s = 16;
    for (size_t i = 0; i < app->entry_count; i++) {
        int row = (int)(i / (size_t)cols);
        int col = (int)(i % (size_t)cols);
        int cx = x0 + col * cw;
        int cy = y0 + row * ch;
        if (cy + ch < v->y || cy > v->y + v->h) {
            continue;
        }
        FfRect rc = {cx, cy, detail ? cw : cw - 8, ch - 2};
        bool selected = ff_app_is_selected(app, i) || (app->sel_count == 0 && app->cursor == i);
        bool hot = app->ptr_in && point_in(&rc, app->ptr_x, app->ptr_y);
        if (selected) {
            draw_round(c, &rc, COL_SEL);
        } else if (hot) {
            draw_round(c, &rc, COL_SURFACE);
        }

        const struct ff_entry *e = &app->entries[i];
        int ix = detail ? d.name_x + 6 : cx + 8;
        draw_entry_icon(c, e->kind, ix, rc.y + (rc.h - icon_s) / 2, icon_s);
        int nx = ix + icon_s + 8;
        int nmax = detail ? d.name_w - (nx - d.name_x) - 4 : cw - (nx - cx) - 8;
        float ty = (float)rc.y + ((float)rc.h - (float)ff_font_height(app->font_small)) / 2.0f;
        if (nmax > 0) {
            ff_font_draw_fit(app->font_small, c, e->name, (float)nx, ty, COL_TEXT, nmax, v);
        }
        if (detail) {
            char buf[48];
            int tw = 0, th = 0;
            buf[0] = '\0';
            if (!e->is_dir) {
                format_size(e->size, buf, sizeof(buf));
            }
            ff_font_measure(app->font_small, buf, &tw, &th);
            ff_font_draw(app->font_small, c, buf, (float)(d.size_x + d.size_w - COL_PAD - tw), ty, COL_MUTED, &rc);

            format_date(e->modified, buf, sizeof(buf));
            ff_font_draw(app->font_small, c, buf, (float)(d.date_x + COL_PAD), ty, COL_MUTED, &rc);
            ff_font_draw(app->font_small, c, kind_label(e), (float)(d.kind_x + COL_PAD), ty, COL_MUTED, &rc);
        }
    }
    if (app->entry_count == 0) {
        ff_font_draw(app->font, c, "(empty)", (float)(v->x + 20), (float)(v->y + list_top(app) + 8),
                     COL_MUTED, v);
    }
    ff_clip_pop(c, saved);
}

static void draw_files(struct ff_app *app)
{
    FastCanvas *c = app->canvas;
    FfRect v;
    ui_file_view_rect(app, &v);
    if (app->view != FF_VIEW_GRID) {
        draw_rows(app, &v);
        return;
    }
    FfRect bg = v;
    draw_rect(c, &bg, COL_BG);

    int cols = 1, cw = 112, ch = 100;
    int rows = ui_content_rows(app, &cols, &cw, &ch);
    int x0 = v.x + 12;
    int y0 = v.y + list_top(app) - (int)app->scroll_offset;

    FfClipSave saved = ff_clip_push(c, &v);
    int icon_s = app->cfg.icon_size;
    if (icon_s > ch - 36) {
        icon_s = ch - 36;
    }
    for (size_t i = 0; i < app->entry_count; i++) {
        int row = (int)(i / (size_t)cols);
        int col = (int)(i % (size_t)cols);
        int cx = x0 + col * cw;
        int cy = y0 + row * ch;
        if (cy + ch < v.y || cy > v.y + v.h) {
            continue; /* solo las visibles */
        }
        bool sel = ff_app_is_selected(app, i) || (app->sel_count == 0 && app->cursor == i);
        bool cursor_only = !ff_app_is_selected(app, i) && app->cursor == i;
        FfRect cell = {cx, cy, cw - 8, ch - 6};
        if (sel) {
            FfColor col_sel = cursor_only ? COL_SURFACE2 : COL_SEL;
            draw_round(c, &cell, col_sel);
        } else if (app->ptr_in && point_in(&cell, app->ptr_x, app->ptr_y)) {
            draw_round(c, &cell, COL_SURFACE);
        }
        const struct ff_entry *e = &app->entries[i];
        int iy = cy + 6;
        draw_entry_icon(c, e->kind, cx + (cw - 8 - icon_s) / 2, iy, icon_s);
        /* nombre: una línea centrada, truncada con puntos suspensivos */
        int text_y = cy + 6 + icon_s + 2;
        int text_h = ch - (6 + icon_s + 4);
        if (text_h > 0) {
            int tw = 0, th = 0;
            ff_font_measure(app->font_small, e->name, &tw, &th);
            int maxw = cw - 16;
            float tx = (float)cx + ((float)(cw - 8) - (float)(tw > maxw ? maxw : tw)) / 2.0f;
            ff_font_draw_fit(app->font_small, c, e->name, tx, (float)text_y, COL_TEXT, maxw,
                             &v);
        }
    }
    if (app->entry_count == 0) {
        ff_font_draw(app->font, c, "(empty)", (float)(v.x + 20), (float)(v.y + 20), COL_MUTED,
                     &v);
    }
    ff_clip_pop(c, saved);
    (void)rows;
}

/* ---------- context menu ---------- */
int ui_menu_count(const struct ff_app *app)
{
    if (!app->menu_open) {
        return 0;
    }
    if (app->menu_target >= 0) {
        return ff_app_is_archive(app, (size_t)app->menu_target) ? 7 : 6;
    }
    return 3;
}

static const char *menu_label(const struct ff_app *app, int i)
{
    if (app->menu_target >= 0 && i == 6) {
        return "Extract to folder";
    }
    if (app->menu_target >= 0) {
        static const char *labels[] = {"Open",  "Copy",   "Cut",
                                       "Rename", "Delete", "Properties"};
        if (i >= 0 && i < 6) {
            return labels[i];
        }
        return "";
    }
    static const char *labels2[] = {"New Folder", "Paste", "Refresh"};
    if (i >= 0 && i < 3) {
        return labels2[i];
    }
    return "";
}

void ui_menu_rect(const struct ff_app *app, FfRect *r)
{
    int n = ui_menu_count(app);
    int w = 180;
    int h = n * 30 + 8;
    int x = app->menu_x;
    int y = app->menu_y;
    if (x + w > app->win_w - 8) {
        x = app->win_w - w - 8;
    }
    if (y + h > app->win_h - STATUS_H - 8) {
        y = app->win_h - STATUS_H - h - 8;
    }
    if (x < 0) {
        x = 0;
    }
    if (y < HDR_H) {
        y = HDR_H;
    }
    r->x = x;
    r->y = y;
    r->w = w;
    r->h = h;
}

int ui_menu_action_at(const struct ff_app *app, int mx, int my)
{
    if (!app->menu_open) {
        return FF_MENU_NONE;
    }
    FfRect mr;
    ui_menu_rect(app, &mr);
    if (mx < mr.x || mx >= mr.x + mr.w || my < mr.y || my >= mr.y + mr.h) {
        return FF_MENU_NONE;
    }
    int i = (my - mr.y - 4) / 30;
    int n = ui_menu_count(app);
    if (i < 0 || i >= n) {
        return FF_MENU_NONE;
    }
    if (app->menu_target >= 0) {
        static const int map[] = {FF_MENU_OPEN, FF_MENU_COPY, FF_MENU_CUT,
                                  FF_MENU_RENAME, FF_MENU_DELETE, FF_MENU_PROPERTIES,
                                  FF_MENU_EXTRACT};
        return map[i];
    }
    static const int map2[] = {FF_MENU_NEW_FOLDER, FF_MENU_PASTE, FF_MENU_REFRESH};
    return map2[i];
}

static void draw_menu(struct ff_app *app)
{
    if (!app->menu_open) {
        return;
    }
    FastCanvas *c = app->canvas;
    FfRect mr;
    ui_menu_rect(app, &mr);
    draw_round(c, &mr, COL_SURFACE2);
    draw_round_outline(c, &mr, COL_BORDER);
    int n = ui_menu_count(app);
    for (int i = 0; i < n; i++) {
        FfRect rc = {mr.x + 4, mr.y + 4 + i * 30, mr.w - 8, 28};
        draw_round(c, &rc, COL_SURFACE2);
        ff_font_draw(app->font, c, menu_label(app, i), (float)(rc.x + 10), (float)(rc.y + 5),
                     COL_TEXT, &rc);
    }
}

/* ---------- dialogs ---------- */
void ui_dialog_rect(const struct ff_app *app, FfRect *r)
{
    (void)app;
    r->w = 440;
    r->h = app->dialog == FF_DLG_PROPERTIES ? 260 : 190;
    r->x = (app->win_w - r->w) / 2;
    r->y = (app->win_h - r->h) / 2;
    if (r->x < 0) {
        r->x = 0;
    }
    if (r->y < HDR_H) {
        r->y = HDR_H;
    }
}

int ui_dialog_button_at(const struct ff_app *app, int mx, int my)
{
    if (app->dialog == FF_DLG_NONE) {
        return -1;
    }
    FfRect dr;
    ui_dialog_rect(app, &dr);
    FfRect b0 = {dr.x + dr.w - 220, dr.y + dr.h - 44, 100, 32};
    FfRect b1 = {dr.x + dr.w - 110, dr.y + dr.h - 44, 100, 32};
    bool in_b1 = mx >= b1.x && mx < b1.x + b1.w && my >= b1.y && my < b1.y + b1.h;
    if (app->dialog == FF_DLG_ERROR || app->dialog == FF_DLG_PROPERTIES) {
        return in_b1 ? 1 : -1; /* un solo botón */
    }
    if (mx >= b0.x && mx < b0.x + b0.w && my >= b0.y && my < b0.y + b0.h) {
        return 0;
    }
    if (in_b1) {
        return 1;
    }
    return -1;
}

static void draw_dialog(struct ff_app *app)
{
    if (app->dialog == FF_DLG_NONE) {
        return;
    }
    FastCanvas *c = app->canvas;
    /* velo: negro semitransparente sobre toda la ventana */
    FfRect full = {0, 0, app->win_w, app->win_h};
    FfColor veil = {0, 0, 0, 120};
    ff_fill(c, full, veil);

    FfRect dr;
    ui_dialog_rect(app, &dr);
    draw_round(c, &dr, COL_SURFACE);
    draw_round_outline(c, &dr, COL_BORDER);

    const char *title = "";
    switch (app->dialog) {
    case FF_DLG_NEW_FOLDER:
        title = "New folder name:";
        break;
    case FF_DLG_RENAME:
        title = "Rename to:";
        break;
    case FF_DLG_CONFIRM_DELETE:
        title = "Delete?";
        break;
    case FF_DLG_ERROR:
        title = "Error";
        break;
    case FF_DLG_PROPERTIES:
        title = "Properties";
        break;
    default:
        break;
    }
    ff_font_draw(app->font, c, title, (float)(dr.x + 16), (float)(dr.y + 12), COL_TEXT, &dr);

    if (app->dialog == FF_DLG_NEW_FOLDER || app->dialog == FF_DLG_RENAME) {
        FfRect inp = {dr.x + 16, dr.y + 44, dr.w - 32, 32};
        draw_round(c, &inp, COL_BG);
        draw_round_outline(c, &inp, COL_ACCENT);
        FfRect clip = {inp.x + 6, inp.y + 4, inp.w - 12, inp.h - 8};
        char tmp[600];
        snprintf(tmp, sizeof(tmp), "%s", app->dialog_input);
        if (((ff_ticks_ms() / 500) % 2) == 0) {
            size_t l = strlen(tmp);
            if (l + 2 < sizeof(tmp)) {
                tmp[l] = '|';
                tmp[l + 1] = '\0';
            }
        }
        ff_font_draw_fit(app->font, c, tmp, (float)(inp.x + 8), (float)(inp.y + 6), COL_TEXT,
                         inp.w - 16, &clip);
    } else {
        /* líneas del mensaje, separadas por \n */
        char buf[1024];
        snprintf(buf, sizeof(buf), "%s", app->dialog_msg);
        char *cur = buf;
        int ly = dr.y + 44;
        while (cur && ly < dr.y + dr.h - 56) {
            char *nl = strchr(cur, '\n');
            char tmpc = '\0';
            if (nl) {
                tmpc = *nl;
                *nl = '\0';
            }
            FfRect clip = {dr.x + 16, ly, dr.w - 32, 24};
            ff_font_draw_fit(app->font_small, c, cur, (float)(dr.x + 16), (float)ly, COL_TEXT,
                             dr.w - 32, &clip);
            ly += 22;
            if (!nl) {
                break;
            }
            *nl = tmpc;
            cur = nl + 1;
        }
    }

    FfRect b0 = {dr.x + dr.w - 220, dr.y + dr.h - 44, 100, 32};
    FfRect b1 = {dr.x + dr.w - 110, dr.y + dr.h - 44, 100, 32};
    if (app->dialog == FF_DLG_ERROR || app->dialog == FF_DLG_PROPERTIES) {
        draw_text_btn(app, &b1, "OK", false);
    } else if (app->dialog == FF_DLG_CONFIRM_DELETE) {
        draw_text_btn(app, &b0, "Cancel", false);
        draw_text_btn(app, &b1, "Delete", false);
    } else {
        draw_text_btn(app, &b0, "Cancel", false);
        draw_text_btn(app, &b1, "OK", false);
    }
}

void ui_draw(struct ff_app *app)
{
    app->canvas = fast_xwin_canvas(app->win);
    fast_canvas_clear(app->canvas, (FfColor){28, 28, 34, 255});
    draw_header(app);
    draw_sidebar(app);
    draw_files(app);
    draw_status(app);
    draw_menu(app);
    draw_dialog(app);
    fast_canvas_reset_clip(app->canvas);
    fast_xwin_present(app->win, NULL, 0);
    app->dirty = false;
}
