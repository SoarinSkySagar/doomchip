// Host unit tests for the four-button scheme.  Build and run: make -C dc test
#include <stdio.h>
#include <string.h>
#include "dc_input.h"
#include "doomkeys.h"

static dc_input_t S;
static dc_event_t ev[DC_MAX_EVENTS];
static int fails, checks;

#define CHECK(cond, msg) do { checks++; if (!(cond)) { fails++; printf("FAIL line %d: %s\n", __LINE__, msg); } } while (0)

static int step(uint8_t btn, uint32_t t, int menu) { return dc_input_update(&S, btn, t, menu, ev); }

static int has(int pressed, uint8_t key, int n) {
    for (int i = 0; i < n; i++)
        if (ev[i].pressed == pressed && ev[i].key == key) return 1;
    return 0;
}

int main(void) {
    int n;

    // forward + run, then release
    dc_input_init(&S);
    n = step(0, 0, 0);
    CHECK(n == 0, "idle emits nothing");
    n = step(DC_BTN_C, 10, 0);
    CHECK(n == 2 && has(1, KEY_UPARROW, n) && has(1, KEY_RSHIFT, n), "C down: forward + run");
    n = step(DC_BTN_C, 20, 0);
    CHECK(n == 0, "holding C repeats nothing");
    n = step(0, 30, 0);
    CHECK(n == 2 && has(0, KEY_UPARROW, n) && has(0, KEY_RSHIFT, n), "C up releases both");

    // turning and the A+B backward chord
    dc_input_init(&S);
    n = step(DC_BTN_A, 0, 0);
    CHECK(n == 1 && has(1, KEY_LEFTARROW, n), "A = turn left");
    n = step(DC_BTN_A | DC_BTN_B, 10, 0);
    CHECK(n == 2 && has(0, KEY_LEFTARROW, n) && has(1, KEY_DOWNARROW, n), "A+B = backward, turn released");
    n = step(DC_BTN_A, 20, 0);
    CHECK(n == 2 && has(0, KEY_DOWNARROW, n) && has(1, KEY_LEFTARROW, n), "release B: back to turning left");
    n = step(DC_BTN_B, 30, 0);
    CHECK(has(1, KEY_RIGHTARROW, n) && has(0, KEY_LEFTARROW, n), "swap to B: turn right");

    // fire is independent of movement
    dc_input_init(&S);
    n = step(DC_BTN_C | DC_BTN_D | DC_BTN_B, 0, 0);
    CHECK(has(1, KEY_UPARROW, n) && has(1, KEY_FIRE, n) && has(1, KEY_RIGHTARROW, n),
          "run, gun and turn at the same time");

    // C double-tap = use; slow second tap = no use
    dc_input_init(&S);
    step(DC_BTN_C, 0, 0);
    step(0, 50, 0);
    n = step(DC_BTN_C, 150, 0);
    CHECK(has(1, KEY_USE, n), "C double-tap presses use");
    n = step(DC_BTN_C, 150 + DC_TAP_MS, 0);
    CHECK(has(0, KEY_USE, n), "use is released after a short tap");
    step(0, 400, 0);
    dc_input_init(&S);
    step(DC_BTN_C, 0, 0);
    step(0, 50, 0);
    n = step(DC_BTN_C, 50 + DC_DOUBLE_TAP_MS + 100, 0);
    CHECK(!has(1, KEY_USE, n), "slow second press is not a double-tap");

    // a double-tap is consumed: a third quick press is a fresh first press
    dc_input_init(&S);
    step(DC_BTN_C, 0, 0); step(0, 30, 0);
    step(DC_BTN_C, 60, 0); step(0, 90, 0);
    n = step(DC_BTN_C, 120, 0);
    CHECK(!has(1, KEY_USE, n), "third press does not re-trigger use");

    // D double-tap = next weapon
    dc_input_init(&S);
    step(DC_BTN_D, 0, 0);
    step(0, 40, 0);
    n = step(DC_BTN_D, 120, 0);
    CHECK(has(1, DC_KEY_NEXTWEAPON, n), "D double-tap = next weapon");

    // all four held = Esc, once, and no game keys meanwhile
    dc_input_init(&S);
    n = step(DC_BTN_ALL, 0, 0);
    CHECK(!has(1, KEY_ESCAPE, n), "no Esc immediately");
    n = step(DC_BTN_ALL, DC_MENU_HOLD_MS - 1, 0);
    CHECK(!has(1, KEY_ESCAPE, n), "no Esc just before the hold time");
    n = step(DC_BTN_ALL, DC_MENU_HOLD_MS, 0);
    CHECK(has(1, KEY_ESCAPE, n), "Esc after the hold time");
    n = step(DC_BTN_ALL, DC_MENU_HOLD_MS + 500, 0);
    CHECK(!has(1, KEY_ESCAPE, n), "Esc does not repeat while still held");
    n = step(0, DC_MENU_HOLD_MS + 600, 0);
    CHECK(!has(1, KEY_FIRE, n) && !has(1, KEY_UPARROW, n), "no game keys from the chord");

    // menu mode: single taps
    dc_input_init(&S);
    n = step(DC_BTN_A, 0, 1);
    CHECK(has(1, KEY_UPARROW, n), "menu: A = up");
    n = step(0, 100, 1);
    CHECK(has(0, KEY_UPARROW, n), "menu: tap released");
    n = step(DC_BTN_B, 200, 1);
    CHECK(has(1, KEY_DOWNARROW, n), "menu: B = down");
    step(0, 300, 1);
    n = step(DC_BTN_C, 400, 1);
    CHECK(has(1, KEY_ENTER, n), "menu: C = Enter");
    step(0, 500, 1);
    n = step(DC_BTN_D, 600, 1);
    CHECK(has(1, KEY_ESCAPE, n), "menu: D = Esc");

    // opening the menu while moving lets go of held keys
    dc_input_init(&S);
    step(DC_BTN_C | DC_BTN_D, 0, 0);
    n = step(DC_BTN_C | DC_BTN_D, 10, 1);
    CHECK(has(0, KEY_UPARROW, n) && has(0, KEY_FIRE, n) && has(0, KEY_RSHIFT, n),
          "menu open releases held game keys");

    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
