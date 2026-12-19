#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <fast/x11.h>

#include "app.h"
#include "gfx.h"
#include "input.h"
#include "ui.h"

#define FF_VERSION "1.0.0"

static void print_help(const char *prog)
{
    printf("Usage: %s [OPTIONS] [PATH]\n", prog);
    printf("\nMinimalist Linux file explorer.\n\n");
    printf("Arguments:\n");
    printf("  PATH                 Directory to open (or file to open externally)\n");
    printf("Options:\n");
    printf("  --help               Show this help\n");
    printf("  --version            Show version\n");
    printf("  --config PATH        Use custom config file\n");
}

/* Estado para detectar dobles clics. */
static uint32_t g_click_ms;
static int g_click_x;
static int g_click_y;
static int g_click_n;

static void dispatch(struct ff_app *app, const FfEvent *fe)
{
    ff_input_handle_event(app, fe);
}

/* Traduce un evento de X11 a FfEvent y lo entrega a la capa de entrada. */
static void handle_x_event(struct ff_app *app, xcb_generic_event_t *ev)
{
    switch (ev->response_type & 0x7fu) {
    case XCB_KEY_PRESS: {
        const xcb_key_press_event_t *k = (const xcb_key_press_event_t *)ev;
        FfEvent fe = {0};
        fe.type = FF_EV_KEY;
        fe.mod = (uint16_t)(k->state & (FF_MOD_SHIFT | FF_MOD_CTRL | FF_MOD_ALT));
        uint32_t sym = fast_x11_keysym(app->x, k->detail, k->state);
        if (sym >= 'A' && sym <= 'Z') {
            sym += 'a' - 'A';
        }
        fe.key = sym;
        dispatch(app, &fe);

        FfEvent te = {0};
        te.type = FF_EV_TEXT;
        size_t n = fast_x11_key_text(app->x, k->detail, k->state, te.text, sizeof te.text);
        if (n > 0 && n < sizeof te.text) {
            dispatch(app, &te);
        }
        break;
    }
    case XCB_BUTTON_PRESS: {
        const xcb_button_press_event_t *b = (const xcb_button_press_event_t *)ev;
        FfEvent fe = {0};
        fe.x = b->event_x;
        fe.y = b->event_y;
        if (b->detail == 4 || b->detail == 5) {
            fe.type = FF_EV_WHEEL;
            fe.wheel = b->detail == 4 ? 1 : -1;
            dispatch(app, &fe);
            break;
        }
        if (b->detail != 1 && b->detail != 3) {
            break;
        }
        uint32_t now = ff_ticks_ms();
        int dx = fe.x - g_click_x;
        int dy = fe.y - g_click_y;
        bool near = dx <= 4 && dx >= -4 && dy <= 4 && dy >= -4;
        if (b->detail == 1 && near && now - g_click_ms <= 400u) {
            g_click_n++;
        } else {
            g_click_n = 1;
        }
        g_click_ms = now;
        g_click_x = fe.x;
        g_click_y = fe.y;
        fe.type = FF_EV_BUTTON;
        fe.button = b->detail;
        fe.clicks = g_click_n;
        dispatch(app, &fe);
        break;
    }
    case XCB_MOTION_NOTIFY: {
        const xcb_motion_notify_event_t *m = (const xcb_motion_notify_event_t *)ev;
        app->ptr_x = m->event_x;
        app->ptr_y = m->event_y;
        app->ptr_in = true;
        app->dirty = true;
        break;
    }
    case XCB_LEAVE_NOTIFY:
        app->ptr_in = false;
        app->dirty = true;
        break;
    case XCB_CONFIGURE_NOTIFY: {
        const xcb_configure_notify_event_t *c = (const xcb_configure_notify_event_t *)ev;
        if (c->width != app->win_w || c->height != app->win_h) {
            (void)fast_xwin_resize(app->win, c->width, c->height);
            FfEvent fe = {0};
            fe.type = FF_EV_RESIZE;
            fe.w = c->width;
            fe.h = c->height;
            dispatch(app, &fe);
        }
        break;
    }
    case XCB_EXPOSE: {
        FfEvent fe = {0};
        fe.type = FF_EV_EXPOSE;
        dispatch(app, &fe);
        break;
    }
    case XCB_CLIENT_MESSAGE: {
        const xcb_client_message_event_t *cm = (const xcb_client_message_event_t *)ev;
        if (cm->data.data32[0] == app->wm_delete) {
            FfEvent fe = {0};
            fe.type = FF_EV_QUIT;
            dispatch(app, &fe);
        }
        break;
    }
    default:
        break;
    }
}

int main(int argc, char **argv)
{
    const char *start_path = NULL;
    const char *config_override = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_help(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-V") == 0) {
            printf("fastfiles %s\n", FF_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--config") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "fastfiles: --config requires a path\n");
                return 1;
            }
            config_override = argv[++i];
            continue;
        }
        if (strncmp(argv[i], "--", 2) == 0) {
            fprintf(stderr, "fastfiles: unknown option %s\n", argv[i]);
            return 1;
        }
        if (!start_path) {
            start_path = argv[i];
        } else {
            fprintf(stderr, "fastfiles: unexpected argument %s\n", argv[i]);
            return 1;
        }
    }

    /* If start path is a file, open it externally and use its dir */
    const char *open_file = NULL;
    if (start_path) {
        struct stat st;
        if (stat(start_path, &st) == 0 && !S_ISDIR(st.st_mode)) {
            open_file = start_path;
        }
    }

    struct ff_app app;
    memset(&app, 0, sizeof(app));
    if (ff_app_init(&app, config_override, start_path) != 0) {
        return 1;
    }

    if (open_file) {
        (void)ff_app_open_file_external(open_file);
    }

    /* Bucle dirigido por eventos: espera a X11 y redibuja solo si hace falta.
       Un timeout corto mantiene vivo el parpadeo del cursor sin girar en vacío. */
    struct pollfd pfd = {.fd = fast_x11_fd(app.x), .events = POLLIN};
    app.dirty = true;
    while (!app.quit) {
        int pr = poll(&pfd, 1, 250);
        if (pr < 0 && errno != EINTR) {
            break;
        }
        xcb_generic_event_t *ev;
        while (!app.quit && (ev = fast_x11_poll(app.x)) != NULL) {
            handle_x_event(&app, ev);
            free(ev);
        }
        if (xcb_connection_has_error(fast_x11_conn(app.x))) {
            break;
        }
        if (pr == 0 && (app.focus == FF_FOCUS_PATH || app.focus == FF_FOCUS_SEARCH ||
                        app.dialog != FF_DLG_NONE)) {
            app.dirty = true;
        }
        /* El mensaje de estado acaba de caducar: quitarlo de la barra. */
        if (fast_status_remaining_ms(&app.status) == 0) {
            app.dirty = true;
        }
        if (app.dirty) {
            ff_input_clamp_scroll(&app);
            ui_draw(&app);
        }
    }

    ff_app_remember_dir(&app);
    ff_app_destroy(&app);
    return 0;
}
