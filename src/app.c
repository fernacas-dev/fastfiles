#include "app.h"
#include "fs.h"
#include "icons.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

const char *ff_find_font(void)
{
    static const char *candidates[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        NULL,
    };
    for (size_t i = 0; candidates[i]; i++) {
        struct stat st;
        if (stat(candidates[i], &st) == 0) {
            return candidates[i];
        }
    }
    return NULL;
}

static void history_push(struct ff_app *app, const char *path)
{
    /* drop forward history */
    if (app->history.count > 0 && app->history.pos + 1 < app->history.count) {
        for (size_t i = app->history.pos + 1; i < app->history.count; i++) {
            free(app->history.items[i]);
        }
        app->history.count = app->history.pos + 1;
    }
    if (app->history.count > 0) {
        const char *cur = app->history.items[app->history.pos];
        if (cur && strcmp(cur, path) == 0) {
            return;
        }
    }
    if (app->history.count == app->history.cap) {
        size_t ncap = app->history.cap == 0 ? 16 : app->history.cap * 2;
        char **tmp = (char **)realloc(app->history.items, ncap * sizeof(*tmp));
        if (!tmp) {
            return;
        }
        app->history.items = tmp;
        app->history.cap = ncap;
    }
    char *dup = strdup(path);
    if (!dup) {
        return;
    }
    app->history.items[app->history.count++] = dup;
    app->history.pos = app->history.count - 1;
}

void ff_app_mark_dirty(struct ff_app *app)
{
    app->dirty = true;
}

void ff_app_set_status(struct ff_app *app, const char *msg)
{
    fast_status_set(&app->status, msg ? msg : "", 0);
    ff_app_mark_dirty(app);
}

void ff_app_set_error(struct ff_app *app, const char *title, const char *detail)
{
    app->dialog = FF_DLG_ERROR;
    app->prev_focus = app->focus;
    app->focus = FF_FOCUS_DIALOG;
    snprintf(app->dialog_msg, sizeof(app->dialog_msg), "%.200s\n\n%.700s",
             title ? title : "Error", detail ? detail : "");
    ff_app_mark_dirty(app);
}

static char *resolve_start(const char *start)
{
    char real[PATH_MAX];
    struct stat st;
    if (!start || !start[0]) {
        const char *home = getenv("HOME");
        if (!home || !home[0]) {
            home = "/";
        }
        return strdup(home);
    }
    if (stat(start, &st) != 0) {
        return strdup(start);
    }
    if (S_ISDIR(st.st_mode)) {
        if (realpath(start, real)) {
            return strdup(real);
        }
        return strdup(start);
    }
    /* file: open externally later; start in its dir */
    char *dup = strdup(start);
    if (!dup) {
        return strdup("/");
    }
    char *slash = strrchr(dup, '/');
    if (slash) {
        if (slash == dup) {
            dup[1] = '\0';
        } else {
            *slash = '\0';
        }
        char *out = strdup(dup);
        free(dup);
        return out ? out : strdup("/");
    }
    free(dup);
    const char *home = getenv("HOME");
    return strdup(home && home[0] ? home : "/");
}

/* Carpeta recordada: solo si sigue existiendo y es un directorio. */
static bool last_dir_ok(const char *path)
{
    struct stat st;
    return path[0] != '\0' && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

int ff_app_init(struct ff_app *app, const char *config_path_override, const char *start_path)
{
    memset(app, 0, sizeof(*app));
    char cfgpath[1024];
    const char *cfg_to_load = NULL;
    if (config_path_override) {
        cfg_to_load = config_path_override;
    } else if (ff_config_default_path(cfgpath, sizeof(cfgpath)) == 0) {
        cfg_to_load = cfgpath;
    }
    ff_config_load(&app->cfg, cfg_to_load);
    if (cfg_to_load) {
        snprintf(app->config_path, sizeof(app->config_path), "%s", cfg_to_load);
    }
    app->show_hidden = app->cfg.show_hidden;
    app->view = strcmp(app->cfg.view, "list") == 0     ? FF_VIEW_LIST
                : strcmp(app->cfg.view, "detail") == 0 ? FF_VIEW_DETAIL
                                                        : FF_VIEW_GRID;
    app->sort_by = FF_SORT_NAME;

    if ((!start_path || !start_path[0]) && last_dir_ok(app->cfg.last_path)) {
        start_path = app->cfg.last_path;
    }
    app->current_path = resolve_start(start_path);
    if (!app->current_path) {
        return -1;
    }

    app->x = fast_x11_open(NULL);
    if (!app->x) {
        fprintf(stderr, "FastFiles: no se puede abrir la pantalla X11 (defina DISPLAY)\n");
        free(app->current_path);
        return -1;
    }
    app->win = fast_xwin_create(app->x, 120, 120, FF_WIN_W, FF_WIN_H, false);
    if (!app->win) {
        fprintf(stderr, "FastFiles: no se puede crear la ventana\n");
        fast_x11_close(app->x);
        app->x = NULL;
        free(app->current_path);
        return -1;
    }
    xcb_connection_t *conn = fast_x11_conn(app->x);
    xcb_window_t wid = fast_xwin_id(app->win);
    uint32_t mask = XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_KEY_PRESS |
                    XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE |
                    XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_POINTER_MOTION |
                    XCB_EVENT_MASK_LEAVE_WINDOW;
    xcb_change_window_attributes(conn, wid, XCB_CW_EVENT_MASK, &mask);
    /* Identidad para el panel de FastWM y cierre por WM_DELETE_WINDOW. */
    static const char cls[] = "fastfiles\0FastFiles\0";
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, wid, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 8,
                        (uint32_t)sizeof cls, cls);
    static const char title[] = "FastFiles";
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, wid, fast_x11_atom(app->x, "_NET_WM_NAME"),
                        fast_x11_atom(app->x, "UTF8_STRING"), 8, (uint32_t)(sizeof title - 1),
                        title);
    app->wm_delete = fast_x11_atom(app->x, "WM_DELETE_WINDOW");
    xcb_atom_t proto = fast_x11_atom(app->x, "WM_PROTOCOLS");
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, wid, proto, XCB_ATOM_ATOM, 32, 1,
                        &app->wm_delete);
    app->canvas = fast_xwin_canvas(app->win);

    const char *fpath = app->cfg.font_path[0] ? app->cfg.font_path : ff_find_font();
    if (!fpath) {
        fprintf(stderr, "No font found. Install DejaVuSans.\n");
        fast_xwin_destroy(app->win);
        fast_x11_close(app->x);
        app->win = NULL;
        app->x = NULL;
        free(app->current_path);
        return -1;
    }
    app->font = ff_font_open(fpath, app->cfg.font_size);
    int small_px = app->cfg.font_size > 3 ? app->cfg.font_size - 2 : app->cfg.font_size;
    app->font_small = ff_font_open(fpath, small_px);
    if (!app->font || !app->font_small) {
        fprintf(stderr, "Failed to load font %s\n", fpath);
        if (app->font) {
            ff_font_close(app->font);
        }
        if (app->font_small) {
            ff_font_close(app->font_small);
        }
        fast_xwin_destroy(app->win);
        fast_x11_close(app->x);
        app->win = NULL;
        app->x = NULL;
        free(app->current_path);
        return -1;
    }

    app->win_w = app->canvas->width;
    app->win_h = app->canvas->height;
    ff_app_sidebar_init(app);
    snprintf(app->path_edit, sizeof(app->path_edit), "%s", app->current_path);
    history_push(app, app->current_path);
    app->focus = FF_FOCUS_FILES;
    app->dirty = true;
    if (ff_app_refresh(app) != 0) {
        /* fall back to HOME */
        const char *home = getenv("HOME");
        if (home && strcmp(app->current_path, home) != 0) {
            free(app->current_path);
            app->current_path = strdup(home);
            history_push(app, app->current_path);
            ff_app_refresh(app);
        }
    }
    return 0;
}

/* Guarda la carpeta actual para la próxima vez que se abra la aplicación. */
void ff_app_remember_dir(struct ff_app *app)
{
    if (app->config_path[0] && app->current_path && app->current_path[0]) {
        (void)ff_config_save_key(app->config_path, "last_path", app->current_path);
    }
}

void ff_app_destroy(struct ff_app *app)
{
    ff_free_entries(app->entries, app->entry_count);
    free(app->current_path);
    free(app->selected);
    for (size_t i = 0; i < app->history.count; i++) {
        free(app->history.items[i]);
    }
    free(app->history.items);
    for (size_t i = 0; i < app->clipboard.count; i++) {
        free(app->clipboard.paths[i]);
    }
    free(app->clipboard.paths);
    if (app->font) {
        ff_font_close(app->font);
    }
    if (app->font_small) {
        ff_font_close(app->font_small);
    }
    ff_icons_free();
    if (app->win) {
        fast_xwin_destroy(app->win);
    }
    if (app->x) {
        fast_x11_close(app->x);
    }
}

void ff_app_sidebar_init(struct ff_app *app)
{
    app->sidebar_count = 0;
    const char *home = getenv("HOME");
    if (!home || !home[0]) {
        home = "/";
    }
    struct {
        const char *label;
        const char *env;
        const char *fallback;
    } defs[] = {
        {"Home", NULL, NULL},
        {"Desktop", "XDG_DESKTOP_DIR", "Desktop"},
        {"Documents", "XDG_DOCUMENTS_DIR", "Documents"},
        {"Downloads", "XDG_DOWNLOAD_DIR", "Downloads"},
        {"Pictures", "XDG_PICTURES_DIR", "Pictures"},
        {"Music", "XDG_MUSIC_DIR", "Music"},
        {"Videos", "XDG_VIDEOS_DIR", "Videos"},
    };
    size_t n = sizeof(defs) / sizeof(defs[0]);
    for (size_t i = 0; i < n && app->sidebar_count < 8; i++) {
        char path[1024];
        if (defs[i].env == NULL) {
            snprintf(path, sizeof(path), "%s", home);
        } else {
            const char *e = getenv(defs[i].env);
            if (e && e[0] == '/') {
                snprintf(path, sizeof(path), "%s", e);
            } else {
                snprintf(path, sizeof(path), "%s/%s", home, defs[i].fallback);
            }
        }
        /* Solo carpetas que existen: un enlace a una carpeta ausente daría error. */
        struct stat st;
        if (defs[i].env != NULL && (stat(path, &st) != 0 || !S_ISDIR(st.st_mode))) {
            continue;
        }
        struct ff_sidebar_item *it = &app->sidebar[app->sidebar_count++];
        snprintf(it->label, sizeof(it->label), "%s", defs[i].label);
        snprintf(it->path, sizeof(it->path), "%s", path);
    }
}

/* ---------- Orden de los elementos ---------- */

/* El comparador de qsort no recibe contexto: el orden activo va en estas variables
 * y solo se leen dentro de sort_entries. */
static enum ff_sort g_sort_by = FF_SORT_NAME;
static bool g_sort_desc = false;

static int cmp_entries(const void *pa, const void *pb)
{
    const struct ff_entry *a = pa;
    const struct ff_entry *b = pb;
    if (a->is_dir != b->is_dir) {
        return a->is_dir ? -1 : 1; /* las carpetas van siempre primero */
    }
    int r = 0;
    switch (g_sort_by) {
    case FF_SORT_SIZE:
        r = a->size < b->size ? -1 : (a->size > b->size);
        break;
    case FF_SORT_MODIFIED:
        r = a->modified < b->modified ? -1 : (a->modified > b->modified);
        break;
    case FF_SORT_KIND:
        r = (int)a->kind - (int)b->kind;
        break;
    default:
        break;
    }
    if (r == 0) {
        r = strcasecmp(a->name, b->name);
        if (r == 0) {
            r = strcmp(a->name, b->name);
        }
    }
    return g_sort_desc ? -r : r;
}

static void sort_entries(struct ff_app *app)
{
    g_sort_by = app->sort_by;
    g_sort_desc = app->sort_desc;
    if (app->entry_count > 1) {
        qsort(app->entries, app->entry_count, sizeof(*app->entries), cmp_entries);
    }
}

void ff_app_set_view(struct ff_app *app, enum ff_view view)
{
    if (app->view == view) {
        return;
    }
    app->view = view;
    app->scroll_offset = 0.0f;
    static const char *const names[] = {"grid", "list", "detail"};
    if (app->config_path[0] != '\0') {
        (void)ff_config_save_key(app->config_path, "view", names[view]);
    }
    ff_app_mark_dirty(app);
}

static void select_add(struct ff_app *app, size_t idx)
{
    if (app->sel_count == app->sel_cap) {
        size_t ncap = app->sel_cap ? app->sel_cap * 2 : 8;
        size_t *nsel = (size_t *)realloc(app->selected, ncap * sizeof(*nsel));
        if (!nsel) {
            return;
        }
        app->selected = nsel;
        app->sel_cap = ncap;
    }
    app->selected[app->sel_count++] = idx;
}

/* Pulsar la misma columna invierte el orden. La selección se recuerda por ruta,
 * porque el orden cambia las posiciones de los elementos. */
void ff_app_sort_by(struct ff_app *app, enum ff_sort by)
{
    size_t n = app->sel_count;
    char **paths = n ? (char **)calloc(n, sizeof(*paths)) : NULL;
    for (size_t i = 0; paths && i < n; i++) {
        const char *p = app->entries[app->selected[i]].path;
        size_t len = strlen(p);
        paths[i] = (char *)malloc(len + 1);
        if (paths[i]) {
            memcpy(paths[i], p, len + 1);
        }
    }

    if (app->sort_by == by) {
        app->sort_desc = !app->sort_desc;
    } else {
        app->sort_by = by;
        app->sort_desc = false;
    }
    sort_entries(app);

    ff_app_clear_selection(app);
    app->cursor = 0;
    bool first = true;
    for (size_t i = 0; paths && i < app->entry_count; i++) {
        for (size_t k = 0; k < n; k++) {
            if (paths[k] && strcmp(app->entries[i].path, paths[k]) == 0) {
                select_add(app, i);
                if (first) {
                    app->cursor = i;
                    first = false;
                }
                break;
            }
        }
    }
    for (size_t k = 0; k < n; k++) {
        free(paths ? paths[k] : NULL);
    }
    free(paths);
    ff_app_mark_dirty(app);
}

int ff_app_refresh(struct ff_app *app)
{
    ff_free_entries(app->entries, app->entry_count);
    app->entries = NULL;
    app->entry_count = 0;
    const char *filter = app->search[0] ? app->search : NULL;
    if (ff_list_directory(app->current_path, &app->entries, &app->entry_count,
                          app->show_hidden, filter) != 0) {
        int e = errno;
        char detail[512];
        snprintf(detail, sizeof(detail), "%.400s: %s", app->current_path, ff_strerror(e));
        ff_app_clear_selection(app);
        app->cursor = 0;
        ff_app_set_error(app, "Unable to open directory", detail);
        ff_app_set_status(app, detail);
        ff_app_mark_dirty(app);
        return -1;
    }
    sort_entries(app);
    ff_app_clear_selection(app);
    app->cursor = 0;
    app->scroll_offset = 0.0f;
    snprintf(app->path_edit, sizeof(app->path_edit), "%s", app->current_path);
    ff_app_mark_dirty(app);
    return 0;
}

int ff_app_navigate(struct ff_app *app, const char *path)
{
    char real[PATH_MAX];
    const char *target = path;
    if (realpath(path, real)) {
        target = real;
    }
    struct stat st;
    if (stat(target, &st) != 0) {
        char detail[1024];
        snprintf(detail, sizeof(detail), "%s: %s", path, ff_strerror(errno));
        ff_app_set_error(app, "Unable to open path", detail);
        return -1;
    }
    if (!S_ISDIR(st.st_mode)) {
        return ff_app_open_file_external(target);
    }
    char *dup = strdup(target);
    if (!dup) {
        return -1;
    }
    free(app->current_path);
    app->current_path = dup;
    app->search[0] = '\0';
    fast_status_clear(&app->status);
    history_push(app, app->current_path);
    app->menu_open = false;
    return ff_app_refresh(app);
}

int ff_app_back(struct ff_app *app)
{
    if (app->history.pos == 0 || app->history.count == 0) {
        return -1;
    }
    app->history.pos--;
    free(app->current_path);
    app->current_path = strdup(app->history.items[app->history.pos]);
    if (!app->current_path) {
        return -1;
    }
    app->search[0] = '\0';
    app->menu_open = false;
    return ff_app_refresh(app);
}

int ff_app_forward(struct ff_app *app)
{
    if (app->history.count == 0 || app->history.pos + 1 >= app->history.count) {
        return -1;
    }
    app->history.pos++;
    free(app->current_path);
    app->current_path = strdup(app->history.items[app->history.pos]);
    if (!app->current_path) {
        return -1;
    }
    app->search[0] = '\0';
    app->menu_open = false;
    return ff_app_refresh(app);
}

int ff_app_up(struct ff_app *app)
{
    if (strcmp(app->current_path, "/") == 0) {
        return -1;
    }
    char *dup = strdup(app->current_path);
    if (!dup) {
        return -1;
    }
    /* strip trailing slashes */
    size_t len = strlen(dup);
    while (len > 1 && dup[len - 1] == '/') {
        dup[--len] = '\0';
    }
    char *slash = strrchr(dup, '/');
    if (!slash) {
        free(dup);
        return -1;
    }
    if (slash == dup) {
        dup[1] = '\0';
    } else {
        *slash = '\0';
    }
    int r = ff_app_navigate(app, dup);
    free(dup);
    return r;
}

int ff_app_home(struct ff_app *app)
{
    const char *home = getenv("HOME");
    if (!home || !home[0]) {
        home = "/";
    }
    return ff_app_navigate(app, home);
}

void ff_app_clear_selection(struct ff_app *app)
{
    app->sel_count = 0;
}

void ff_app_select_only(struct ff_app *app, size_t idx)
{
    if (app->sel_cap == 0) {
        app->sel_cap = 8;
        app->selected = (size_t *)malloc(app->sel_cap * sizeof(*app->selected));
        if (!app->selected) {
            app->sel_cap = 0;
            return;
        }
    }
    app->sel_count = 1;
    app->selected[0] = idx;
    app->cursor = idx;
}

void ff_app_select_all(struct ff_app *app)
{
    if (app->entry_count == 0) {
        return;
    }
    if (app->sel_cap < app->entry_count) {
        size_t *tmp =
            (size_t *)realloc(app->selected, app->entry_count * sizeof(*tmp));
        if (!tmp) {
            return;
        }
        app->selected = tmp;
        app->sel_cap = app->entry_count;
    }
    for (size_t i = 0; i < app->entry_count; i++) {
        app->selected[i] = i;
    }
    app->sel_count = app->entry_count;
}

bool ff_app_is_selected(const struct ff_app *app, size_t idx)
{
    for (size_t i = 0; i < app->sel_count; i++) {
        if (app->selected[i] == idx) {
            return true;
        }
    }
    return false;
}

const struct ff_entry *ff_app_cursor_entry(const struct ff_app *app)
{
    if (app->entry_count == 0 || app->cursor >= app->entry_count) {
        return NULL;
    }
    return &app->entries[app->cursor];
}

static void clipboard_clear(struct ff_app *app)
{
    for (size_t i = 0; i < app->clipboard.count; i++) {
        free(app->clipboard.paths[i]);
    }
    free(app->clipboard.paths);
    app->clipboard.paths = NULL;
    app->clipboard.count = 0;
}

static int clipboard_set(struct ff_app *app, bool cut)
{
    if (app->sel_count == 0 && app->entry_count > 0) {
        ff_app_select_only(app, app->cursor);
    }
    if (app->sel_count == 0) {
        return -1;
    }
    clipboard_clear(app);
    app->clipboard.paths =
        (char **)malloc(app->sel_count * sizeof(*app->clipboard.paths));
    if (!app->clipboard.paths) {
        return -1;
    }
    for (size_t i = 0; i < app->sel_count; i++) {
        size_t idx = app->selected[i];
        if (idx >= app->entry_count) {
            continue;
        }
        app->clipboard.paths[app->clipboard.count] = strdup(app->entries[idx].path);
        if (!app->clipboard.paths[app->clipboard.count]) {
            continue;
        }
        app->clipboard.count++;
    }
    app->clipboard.cut = cut;
    ff_app_set_status(app, cut ? "Cut to clipboard" : "Copied to clipboard");
    return 0;
}

void ff_app_clipboard_copy(struct ff_app *app)
{
    (void)clipboard_set(app, false);
}

void ff_app_clipboard_cut(struct ff_app *app)
{
    (void)clipboard_set(app, true);
}

static const char *basename_of(const char *p)
{
    const char *b = strrchr(p, '/');
    return b ? b + 1 : p;
}

int ff_app_clipboard_paste(struct ff_app *app)
{
    if (app->clipboard.count == 0) {
        ff_app_set_status(app, "Clipboard is empty");
        return -1;
    }
    char msg[512];
    snprintf(msg, sizeof(msg), "%s %lu item(s)...", app->clipboard.cut ? "Moving" : "Copying",
             (unsigned long)app->clipboard.count);
    ff_app_set_status(app, msg);
    ff_app_mark_dirty(app);
    int failures = 0;
    for (size_t i = 0; i < app->clipboard.count; i++) {
        const char *src = app->clipboard.paths[i];
        char *dst = ff_join_path(app->current_path, basename_of(src));
        if (!dst) {
            failures++;
            continue;
        }
        if (strcmp(src, dst) == 0) {
            free(dst);
            continue;
        }
        if (ff_exists(dst)) {
            /* avoid silent overwrite: append " (copy)" */
            char alt[4096];
            snprintf(alt, sizeof(alt), "%s (copy)", dst);
            free(dst);
            dst = strdup(alt);
            if (!dst) {
                failures++;
                continue;
            }
            if (ff_exists(dst)) {
                free(dst);
                failures++;
                continue;
            }
        }
        int r = app->clipboard.cut ? ff_move_path(src, dst) : ff_copy_path(src, dst);
        free(dst);
        if (r != 0) {
            failures++;
        }
    }
    if (app->clipboard.cut && failures == 0) {
        clipboard_clear(app);
    }
    ff_app_refresh(app);
    if (failures > 0) {
        char detail[256];
        snprintf(detail, sizeof(detail), "%d item(s) failed: %s", failures,
                 ff_strerror(errno));
        ff_app_set_error(app, "Paste failed", detail);
        return -1;
    }
    ff_app_set_status(app, "Paste complete");
    return 0;
}

int ff_app_create_folder(struct ff_app *app, const char *name)
{
    if (!name || !name[0] || strchr(name, '/') || strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0) {
        ff_app_set_error(app, "Unable to create folder", "Invalid folder name");
        return -1;
    }
    char *full = ff_join_path(app->current_path, name);
    if (!full) {
        return -1;
    }
    int r = ff_create_directory(full);
    if (r != 0) {
        char detail[1024];
        snprintf(detail, sizeof(detail), "%s: %s", full, ff_strerror(errno));
        ff_app_set_error(app, "Unable to create folder", detail);
        free(full);
        return -1;
    }
    free(full);
    ff_app_refresh(app);
    ff_app_set_status(app, "Folder created");
    return 0;
}

int ff_app_rename_index(struct ff_app *app, size_t idx, const char *new_name)
{
    if (idx >= app->entry_count || !new_name || !new_name[0] ||
        strchr(new_name, '/')) {
        ff_app_set_error(app, "Unable to rename", "Invalid name");
        return -1;
    }
    char *dst = ff_join_path(app->current_path, new_name);
    if (!dst) {
        return -1;
    }
    if (ff_exists(dst)) {
        ff_app_set_error(app, "Unable to rename", "Destination already exists");
        free(dst);
        return -1;
    }
    int r = ff_rename_path(app->entries[idx].path, dst);
    if (r != 0) {
        char detail[1024];
        snprintf(detail, sizeof(detail), "%s", ff_strerror(errno));
        ff_app_set_error(app, "Unable to rename file", detail);
        free(dst);
        return -1;
    }
    free(dst);
    ff_app_refresh(app);
    ff_app_set_status(app, "Renamed");
    return 0;
}

int ff_app_delete_selected(struct ff_app *app)
{
    if (app->sel_count == 0) {
        return -1;
    }
    int failures = 0;
    /* delete in descending index order to keep indices valid */
    for (size_t k = app->sel_count; k > 0; k--) {
        size_t idx = app->selected[k - 1];
        if (idx >= app->entry_count) {
            continue;
        }
        if (ff_delete_path(app->entries[idx].path, true) != 0) {
            failures++;
        }
    }
    ff_app_refresh(app);
    if (failures > 0) {
        char detail[256];
        snprintf(detail, sizeof(detail), "%d item(s) could not be deleted: %s", failures,
                 ff_strerror(errno));
        ff_app_set_error(app, "Delete failed", detail);
        return -1;
    }
    ff_app_set_status(app, "Deleted");
    return 0;
}

int ff_app_open_file_external(const char *path)
{
    pid_t pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        /* child: detach and exec xdg-open (no system()/shell) */
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            (void)dup2(devnull, STDIN_FILENO);
            close(devnull);
        }
        /* close stdout/stderr? keep for debugging but redirect */
        pid_t g = fork();
        if (g < 0) {
            _exit(127);
        }
        if (g > 0) {
            _exit(0);
        }
        (void)setsid();
        execlp("xdg-open", "xdg-open", path, (char *)NULL);
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return 0;
}

static bool name_ends(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return b <= a && strcasecmp(s + a - b, suffix) == 0;
}

/* Sufijo de comprimido reconocido en el nombre, o NULL. */
static const char *archive_suffix(const char *name)
{
    static const char *const suffixes[] = {".tar.gz", ".tar.xz", ".tar.bz2", ".tgz", ".txz",
                                           ".tbz2",   ".zip",    ".tar"};
    for (size_t i = 0; i < sizeof suffixes / sizeof suffixes[0]; i++) {
        if (name_ends(name, suffixes[i])) {
            return suffixes[i];
        }
    }
    return NULL;
}

bool ff_app_is_archive(const struct ff_app *app, size_t idx)
{
    if (idx >= app->entry_count || app->entries[idx].is_dir) {
        return false;
    }
    return archive_suffix(app->entries[idx].name) != NULL;
}

int ff_app_extract_archive(struct ff_app *app, size_t idx)
{
    if (!ff_app_is_archive(app, idx)) {
        return -1;
    }
    const struct ff_entry *e = &app->entries[idx];
    const char *suffix = archive_suffix(e->name);
    size_t base_len = strlen(e->name) - strlen(suffix);
    char base[256];
    if (base_len == 0 || base_len >= sizeof base) {
        ff_app_set_error(app, "Cannot extract", "Name too long");
        return -1;
    }
    memcpy(base, e->name, base_len);
    base[base_len] = '\0';

    char dest[PATH_MAX];
    int n = snprintf(dest, sizeof dest, "%s/%s", app->current_path, base);
    if (n <= 0 || (size_t)n >= sizeof dest) {
        ff_app_set_error(app, "Cannot extract", "Path too long");
        return -1;
    }
    /* Nunca se sobrescribe: el destino debe ser nuevo. */
    if (ff_exists(dest)) {
        ff_app_set_error(app, "Cannot extract", "A file or folder with that name already exists");
        return -1;
    }
    if (ff_create_directory(dest) != 0) {
        ff_app_set_error(app, "Cannot extract", ff_strerror(errno));
        return -1;
    }

    /* Sin shell: los argumentos van separados. Doble fork para no dejar zombis. */
    char *argv_zip[] = {"unzip", "-q", "-n", e->path, "-d", dest, NULL};
    char *argv_tar[] = {"tar", "-xf", e->path, "-C", dest, NULL};
    bool zip = name_ends(e->name, ".zip");
    pid_t pid = fork();
    if (pid < 0) {
        ff_app_set_error(app, "Cannot extract", ff_strerror(errno));
        return -1;
    }
    if (pid == 0) {
        pid_t g = fork();
        if (g < 0) {
            _exit(127);
        }
        if (g > 0) {
            _exit(0);
        }
        (void)setsid();
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            (void)dup2(devnull, STDIN_FILENO);
            (void)dup2(devnull, STDOUT_FILENO);
            (void)dup2(devnull, STDERR_FILENO);
            if (devnull > 2) {
                close(devnull);
            }
        }
        if (zip) {
            execvp("unzip", argv_zip);
        } else {
            execvp("tar", argv_tar);
        }
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    ff_app_set_status(app, "Extracting in the background...");
    return 0;
}

int ff_app_open_index(struct ff_app *app, size_t idx)
{
    if (idx >= app->entry_count) {
        return -1;
    }
    const struct ff_entry *e = &app->entries[idx];
    if (e->is_dir) {
        return ff_app_navigate(app, e->path);
    }
    if (e->kind == FF_KIND_SPECIAL) {
        ff_app_set_error(app, "Unable to open file", "Unsupported file type");
        return -1;
    }
    ff_app_set_status(app, "Opening...");
    return ff_app_open_file_external(e->path);
}
