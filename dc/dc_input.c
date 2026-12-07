#include "dc_input.h"
#include "doomkeys.h"
#include <string.h>

enum { H_UP, H_DOWN, H_LEFT, H_RIGHT, H_FIRE, H_RUN };
static const uint8_t held_key[DC_HELD_KEYS] = {
    KEY_UPARROW, KEY_DOWNARROW, KEY_LEFTARROW, KEY_RIGHTARROW, KEY_FIRE, KEY_RSHIFT,
};

void dc_input_init(dc_input_t *s) { memset(s, 0, sizeof *s); }

static void emit(dc_event_t *out, int *n, int pressed, uint8_t key) {
    if (*n < DC_MAX_EVENTS) {
        out[*n].pressed = (uint8_t)pressed;
        out[*n].key = key;
        (*n)++;
    }
}

// Press now, release DC_TAP_MS later.
static void tap(dc_input_t *s, dc_event_t *out, int *n, uint32_t now, uint8_t key) {
    for (int i = 0; i < DC_TAPS; i++) {
        if (!s->tap_on[i]) {
            s->tap_on[i] = 1;
            s->tap_key[i] = key;
            s->tap_release[i] = now + DC_TAP_MS;
            emit(out, n, 1, key);
            return;
        }
    }
}

static void release_all_held(dc_input_t *s, dc_event_t *out, int *n) {
    for (int i = 0; i < DC_HELD_KEYS; i++) {
        if (s->held[i]) {
            s->held[i] = 0;
            emit(out, n, 0, held_key[i]);
        }
    }
}

int dc_input_update(dc_input_t *s, uint8_t btn, uint32_t now, int menu, dc_event_t *out) {
    int n = 0;
    btn &= DC_BTN_ALL;
    uint8_t rising = btn & (uint8_t)~s->prev_btn;
    menu = menu != 0;

    // 1. release synthetic taps that are due
    for (int i = 0; i < DC_TAPS; i++) {
        if (s->tap_on[i] && (int32_t)(now - s->tap_release[i]) >= 0) {
            s->tap_on[i] = 0;
            emit(out, &n, 0, s->tap_key[i]);
        }
    }

    // 2. entering or leaving the menu: let go of everything held
    if (menu != s->menu) {
        release_all_held(s, out, &n);
        s->menu = menu;
        s->c_seen = s->d_seen = 0;
    }

    // 3. all four buttons held: Esc (open or close the menu), once per hold
    if (btn == DC_BTN_ALL) {
        if (!s->all_active) {
            s->all_active = 1;
            s->all_since = now;
            s->esc_sent = 0;
        } else if (!s->esc_sent && (uint32_t)(now - s->all_since) >= DC_MENU_HOLD_MS) {
            s->esc_sent = 1;
            tap(s, out, &n, now, KEY_ESCAPE);
        }
    } else {
        s->all_active = 0;
    }
    int all_four = (btn == DC_BTN_ALL);

    uint8_t want[DC_HELD_KEYS] = {0};

    if (menu) {
        // Menu: every button is a single key tap on press, nothing is held.
        if (!all_four) {
            if (rising & DC_BTN_A) tap(s, out, &n, now, KEY_UPARROW);
            if (rising & DC_BTN_B) tap(s, out, &n, now, KEY_DOWNARROW);
            if (rising & DC_BTN_C) tap(s, out, &n, now, KEY_ENTER);
            if (rising & DC_BTN_D) tap(s, out, &n, now, KEY_ESCAPE);
        }
    } else if (!all_four) {
        int a = (btn & DC_BTN_A) != 0, b = (btn & DC_BTN_B) != 0;
        want[H_UP] = (btn & DC_BTN_C) != 0;
        want[H_RUN] = want[H_UP];
        want[H_FIRE] = (btn & DC_BTN_D) != 0;
        if (a && b) {
            want[H_DOWN] = 1;
        } else {
            want[H_LEFT] = (uint8_t)a;
            want[H_RIGHT] = (uint8_t)b;
        }
        // double-taps: the first press acts normally, the second adds an action
        if (rising & DC_BTN_C) {
            if (s->c_seen && (uint32_t)(now - s->c_last) <= DC_DOUBLE_TAP_MS) {
                tap(s, out, &n, now, KEY_USE);
                s->c_seen = 0;
            } else {
                s->c_seen = 1;
                s->c_last = now;
            }
        }
        if (rising & DC_BTN_D) {
            if (s->d_seen && (uint32_t)(now - s->d_last) <= DC_DOUBLE_TAP_MS) {
                tap(s, out, &n, now, DC_KEY_NEXTWEAPON);
                s->d_seen = 0;
            } else {
                s->d_seen = 1;
                s->d_last = now;
            }
        }
    }

    // 4. turn the wanted set into press/release events
    for (int i = 0; i < DC_HELD_KEYS; i++) {
        if (want[i] != s->held[i]) {
            s->held[i] = want[i];
            emit(out, &n, want[i], held_key[i]);
        }
    }

    s->prev_btn = btn;
    return n;
}
