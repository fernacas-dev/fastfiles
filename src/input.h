#ifndef FF_INPUT_H
#define FF_INPUT_H

#include <stdint.h>

#include "app.h"

/* Evento de entrada independiente de la plataforma (traducido desde X11 en main.c). */
typedef enum {
    FF_EV_NONE = 0,
    FF_EV_QUIT,
    FF_EV_RESIZE,   /* w, h */
    FF_EV_EXPOSE,
    FF_EV_KEY,      /* key (keysym), mod */
    FF_EV_TEXT,     /* text (UTF-8) */
    FF_EV_BUTTON,   /* x, y, button (1 izq, 3 der), clicks */
    FF_EV_WHEEL     /* x, y, wheel (+1 arriba, -1 abajo) */
} FfEventType;

typedef struct {
    FfEventType type;
    int x;
    int y;
    int w;
    int h;
    int button;
    int clicks;
    int wheel;
    uint32_t key;
    uint16_t mod;
    char text[16];
} FfEvent;

/* Keysyms X11 (minúsculas para letras). */
#define FF_KS_ESCAPE    0xff1bu
#define FF_KS_RETURN    0xff0du
#define FF_KS_KP_ENTER  0xff8du
#define FF_KS_BACKSPACE 0xff08u
#define FF_KS_DELETE    0xffffu
#define FF_KS_LEFT      0xff51u
#define FF_KS_UP        0xff52u
#define FF_KS_RIGHT     0xff53u
#define FF_KS_DOWN      0xff54u
#define FF_KS_HOME      0xff50u
#define FF_KS_END       0xff57u
#define FF_KS_F2        0xffbfu
#define FF_KS_F5        0xffc2u

/* Modificadores (bits de X11). */
#define FF_MOD_SHIFT 0x0001u
#define FF_MOD_CTRL  0x0004u
#define FF_MOD_ALT   0x0008u

void ff_input_handle_event(struct ff_app *app, const FfEvent *e);
void ff_input_clamp_scroll(struct ff_app *app);

#endif
