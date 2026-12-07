// Host "virtual board" for doomchip: an X11 window standing in for the 280x240
// ST7789, fed by the same crop-and-stretch code the firmware uses (dc_present.h).
//
// Four virtual buttons, as on the board (see dc_input.h for what they do):
//   Z = A (left)   X = B (right)   C = C (forward)   V = D (fire)    Q quits
// Set DC_FULLKB=1 in the environment to use the whole keyboard instead.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/time.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/XKBlib.h>

#include "doomkeys.h"
#include "doomgeneric.h"
#include "dc_present.h"
#include "dc_input.h"
#include "doomstat.h"

extern int key_nextweapon;

#define SCALE 2
#define WIN_W (DC_LCD_W * SCALE)
#define WIN_H (DC_LCD_H * SCALE)

static Display *dpy;
static Window win;
static GC gc;
static XImage *img;
static uint32_t fb[WIN_W * WIN_H];

#define KEYQ 32
static unsigned short keyq[KEYQ];
static unsigned rd, wr;

static int full_kb;
static uint8_t buttons;
static dc_input_t input;

static unsigned char to_doom_key(KeySym k) {
    switch (k) {
    case XK_Return: return KEY_ENTER;
    case XK_Escape: return KEY_ESCAPE;
    case XK_Left: return KEY_LEFTARROW;
    case XK_Right: return KEY_RIGHTARROW;
    case XK_Up: return KEY_UPARROW;
    case XK_Down: return KEY_DOWNARROW;
    case XK_Control_L: case XK_Control_R: return KEY_FIRE;
    case XK_space: return KEY_USE;
    case XK_Shift_L: case XK_Shift_R: return KEY_RSHIFT;
    default: return (unsigned char)tolower((int)k);
    }
}

static void keyq_push(unsigned short d) {
    keyq[wr] = d;
    wr = (wr + 1) % KEYQ;
}

static void push_key(int pressed, KeySym k) {
    keyq_push((unsigned short)((pressed << 8) | to_doom_key(k)));
}

void DG_Init(void) {
    full_kb = getenv("DC_FULLKB") != NULL;
    dc_input_init(&input);
    dpy = XOpenDisplay(NULL);
    if (!dpy) { fprintf(stderr, "emu: cannot open X display\n"); _exit(1); }
    int scr = DefaultScreen(dpy);
    win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, WIN_W, WIN_H, 0,
                              BlackPixel(dpy, scr), BlackPixel(dpy, scr));
    XSelectInput(dpy, win, StructureNotifyMask | KeyPressMask | KeyReleaseMask);
    XMapWindow(dpy, win);
    gc = XCreateGC(dpy, win, 0, NULL);
    XkbSetDetectableAutoRepeat(dpy, 1, 0);
    for (;;) {
        XEvent e;
        XNextEvent(dpy, &e);
        if (e.type == MapNotify) break;
    }
    img = XCreateImage(dpy, DefaultVisual(dpy, scr), DefaultDepth(dpy, scr), ZPixmap, 0,
                       (char *)fb, WIN_W, WIN_H, 32, 0);
}

static void pump_events(void) {
    while (XPending(dpy) > 0) {
        XEvent e;
        XNextEvent(dpy, &e);
        if (e.type != KeyPress && e.type != KeyRelease) continue;
        int down = e.type == KeyPress;
        if (getenv("DC_DEBUG")) fprintf(stderr, "x11 key %s keycode=%u\n", down ? "down" : "up", e.xkey.keycode);
        KeySym k = XkbKeycodeToKeysym(dpy, e.xkey.keycode, 0, 0);
        if (full_kb) { push_key(down, k); continue; }
        uint8_t bit = 0;
        switch (k) {
        case XK_z: bit = DC_BTN_A; break;
        case XK_x: bit = DC_BTN_B; break;
        case XK_c: bit = DC_BTN_C; break;
        case XK_v: bit = DC_BTN_D; break;
        case XK_q: if (down) _exit(0); break;
        }
        if (down) buttons |= bit; else buttons &= (uint8_t)~bit;
    }
    if (!full_kb) {
        dc_event_t ev[DC_MAX_EVENTS];
        int n = dc_input_update(&input, buttons, DG_GetTicksMs(), menuactive, ev);
        for (int i = 0; i < n; i++) {
            if (getenv("DC_DEBUG")) fprintf(stderr, "dc event %s key=0x%02x menu=%d\n", ev[i].pressed ? "down" : "up", ev[i].key, (int)menuactive);
            keyq_push((unsigned short)((ev[i].pressed << 8) | ev[i].key));
        }
    }
}

// Called from I_FinishUpdate (see the DOOMCHIP hook in i_video.c).
void DC_Present(const uint8_t *frame, const uint32_t *argb_palette) {
    static uint16_t pal[256];
    static uint16_t row[DC_LCD_W];
    if (!dpy) return;
    dc_build_pal565(argb_palette, pal);
    for (int y = 0; y < DC_LCD_H; y++) {
        dc_row(frame, pal, y, row);
        for (int x = 0; x < DC_LCD_W; x++) {
            // expand RGB565 back to 8-bit so the preview shows the panel's colour depth
            uint32_t p = row[x];
            uint32_t r = ((p >> 11) & 0x1F) << 3, g = ((p >> 5) & 0x3F) << 2, b = (p & 0x1F) << 3;
            uint32_t px = (r << 16) | (g << 8) | b;
            for (int dy = 0; dy < SCALE; dy++)
                for (int dx = 0; dx < SCALE; dx++)
                    fb[(y * SCALE + dy) * WIN_W + x * SCALE + dx] = px;
        }
    }
    XPutImage(dpy, win, gc, img, 0, 0, 0, 0, WIN_W, WIN_H);
    XFlush(dpy);
    // I_FinishUpdate returns right after this hook, so input is polled here
    // (DG_DrawFrame is never reached in the DOOMCHIP build).
    pump_events();
}

void DG_DrawFrame(void) { if (dpy) pump_events(); }

void DG_SleepMs(uint32_t ms) { usleep(ms * 1000); }

uint32_t DG_GetTicksMs(void) {
    struct timeval tp;
    gettimeofday(&tp, NULL);
    return (uint32_t)(tp.tv_sec * 1000 + tp.tv_usec / 1000);
}

int DG_GetKey(int *pressed, unsigned char *key) {
    key_nextweapon = DC_KEY_NEXTWEAPON;
    if (rd == wr) return 0;
    unsigned short d = keyq[rd];
    rd = (rd + 1) % KEYQ;
    *pressed = d >> 8;
    *key = d & 0xFF;
    return 1;
}

void DG_SetWindowTitle(const char *title) {
    if (win)
        XChangeProperty(dpy, win, XA_WM_NAME, XA_STRING, 8, PropModeReplace,
                        (const unsigned char *)title, strlen(title));
}

int main(int argc, char **argv) {
    doomgeneric_Create(argc, argv);
    for (;;) doomgeneric_Tick();
}
