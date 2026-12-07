// Four-button control scheme for Doom. Pure state machine: feed it the button
// bitmask and a millisecond clock, get Doom key events back. No hardware or
// engine dependencies, so it runs identically in the emulator, the firmware
// and the unit tests.
//
//   A (PB1)  B (PB2)  C  D          In game                   In menu
//   A hold                          turn left                 up
//   B hold                          turn right                down
//   C hold                          forward (and run)         select (Enter)
//   D hold                          fire                      back (Esc)
//   A+B together                    backward                  -
//   C double-tap                    use (doors, switches)     -
//   D double-tap                    next weapon               -
//   A+B+C+D held 0.6 s              open the menu (Esc)       close it

#ifndef DC_INPUT_H
#define DC_INPUT_H

#include <stdint.h>

#define DC_BTN_A 0x01  // left
#define DC_BTN_B 0x02  // right
#define DC_BTN_C 0x04  // forward
#define DC_BTN_D 0x08  // fire
#define DC_BTN_ALL 0x0F

#define DC_DOUBLE_TAP_MS 280  // max gap between presses for a double-tap
#define DC_MENU_HOLD_MS  600  // all four buttons held this long = Esc
#define DC_TAP_MS        60   // how long a synthetic tap key stays down

// Doom's next-weapon key is unbound by default; the platform binds it to this.
#define DC_KEY_NEXTWEAPON ']'

typedef struct {
    uint8_t pressed;  // 1 = key down, 0 = key up
    uint8_t key;      // Doom key code (doomkeys.h)
} dc_event_t;

#define DC_MAX_EVENTS 16
#define DC_HELD_KEYS 6
#define DC_TAPS 4

typedef struct {
    uint8_t prev_btn;
    int menu;
    uint8_t held[DC_HELD_KEYS];  // 1 if that key is currently down
    // synthetic taps waiting to be released
    uint8_t tap_key[DC_TAPS];
    uint8_t tap_on[DC_TAPS];
    uint32_t tap_release[DC_TAPS];
    // double-tap tracking
    uint32_t c_last, d_last;
    uint8_t c_seen, d_seen;
    // all-four-buttons hold
    uint32_t all_since;
    uint8_t all_active, esc_sent;
} dc_input_t;

void dc_input_init(dc_input_t *s);

// buttons: DC_BTN_* bitmask, 1 = pressed. menu: nonzero while Doom's menu is
// open. Writes up to DC_MAX_EVENTS events into out; returns how many.
int dc_input_update(dc_input_t *s, uint8_t buttons, uint32_t now_ms, int menu, dc_event_t *out);

#endif
