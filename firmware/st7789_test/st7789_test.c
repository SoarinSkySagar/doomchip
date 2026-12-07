// Bare-metal ST7789 + two-button bring-up for the Baochip Dabao.
//
// Bit-banged SPI over plain GPIO: far too slow for Doom, but it proves the
// wiring, the panel init, the landscape orientation and the two buttons
// before we write the fast uDMA/BIO path.
//
// Wiring (proven on this board):
//   PC0 SCK  PC1 MOSI  PC2 DC  PC3 CS   PB4 RES  PB5 BLK
//   PB1 left button -> GND   PB2 right button -> GND   (internal pull-ups)

#include <stdint.h>
#include "baochip_sdk.h"

// GPIO registers (16-bit), from baochip-sdk/src/gpio.rs.
#define GPIOOUT_B (*(volatile uint16_t *)0x5012f134)
#define GPIOOUT_C (*(volatile uint16_t *)0x5012f138)
#define GPIOOE_B  (*(volatile uint16_t *)0x5012f14c)
#define GPIOOE_C  (*(volatile uint16_t *)0x5012f150)
#define GPIOPU_B  (*(volatile uint16_t *)0x5012f164)
#define GPIOIN_B  (*(volatile uint16_t *)0x5012f17c)
// Alternate-function select, 2 bits per pin, 0 = plain GPIO.
#define AFSELBL   (*(volatile uint16_t *)0x5012f008)
#define AFSELCL   (*(volatile uint16_t *)0x5012f010)

#define C_SCK  (1u << 0)
#define C_MOSI (1u << 1)
#define C_DC   (1u << 2)
#define C_CS   (1u << 3)
#define B_BTN_L (1u << 1)
#define B_BTN_R (1u << 2)
#define B_RES  (1u << 4)
#define B_BLK  (1u << 5)

// Panel geometry, landscape, with the board turned 90 degrees clockwise from
// portrait (panel top edge on the right). The 1.69" panel is 240x280 in a
// 240x320 controller with the visible area starting 20 lines in; with MV set
// that offset is on the X axis, and it is the same under the MX mirror.
#define LCD_W 280
#define LCD_H 240
#define GRAM_X_OFFSET 20
#define GRAM_Y_OFFSET 0
#define MADCTL_LANDSCAPE_CW 0x60  // MV | MX

static uint16_t c_out;  // shadow of port C output: one store per signal edge

static inline void c_write(uint16_t v) {
    c_out = v;
    GPIOOUT_C = v;
}

static void spi_byte(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
        uint16_t base = c_out & ~(C_SCK | C_MOSI);
        if (b & (1u << i)) base |= C_MOSI;
        c_write(base);
        c_write(base | C_SCK);
    }
    c_write(c_out & ~C_SCK);
}

static void cmd(uint8_t c) {
    c_write(c_out & ~(C_DC | C_CS));
    spi_byte(c);
    c_write(c_out | C_CS);
}

static void data(const uint8_t *d, int n) {
    c_write((c_out | C_DC) & ~C_CS);
    for (int i = 0; i < n; i++) spi_byte(d[i]);
    c_write(c_out | C_CS);
}

static void cmd_args(uint8_t c, const uint8_t *d, int n) {
    cmd(c);
    if (n) data(d, n);
}

static void set_window(int x0, int y0, int x1, int y1) {
    x0 += GRAM_X_OFFSET; x1 += GRAM_X_OFFSET;
    y0 += GRAM_Y_OFFSET; y1 += GRAM_Y_OFFSET;
    uint8_t ca[4] = { x0 >> 8, x0, x1 >> 8, x1 };
    uint8_t ra[4] = { y0 >> 8, y0, y1 >> 8, y1 };
    cmd_args(0x2A, ca, 4);  // CASET
    cmd_args(0x2B, ra, 4);  // RASET
    cmd(0x2C);              // RAMWR
}

static void lcd_init(void) {
    GPIOOUT_B |= B_RES | B_BLK;
    dbs_timer_sleep_ms(5);
    GPIOOUT_B &= ~B_RES;
    dbs_timer_sleep_ms(20);
    GPIOOUT_B |= B_RES;
    dbs_timer_sleep_ms(150);

    cmd(0x01); dbs_timer_sleep_ms(150);       // SWRESET
    cmd(0x11); dbs_timer_sleep_ms(120);       // SLPOUT
    uint8_t colmod = 0x55; cmd_args(0x3A, &colmod, 1);   // 16 bits per pixel
    uint8_t madctl = MADCTL_LANDSCAPE_CW; cmd_args(0x36, &madctl, 1);
    cmd(0x21);                                // INVON (IPS panels)
    cmd(0x13);                                // NORON
    cmd(0x29);                                // DISPON
    GPIOOUT_B |= B_BLK;
}

// RGB565 helpers.
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

// Test image: four colour bars, with a white 1-pixel border so any
// offset or cropping is obvious.
static uint16_t pixel(int x, int y, int mode) {
    if (x == 0 || y == 0 || x == LCD_W - 1 || y == LCD_H - 1) return 0xFFFF;
    switch (mode) {
    case 0: {
        int bar = x * 4 / LCD_W;
        return bar == 0 ? RGB565(255, 0, 0) : bar == 1 ? RGB565(0, 255, 0)
             : bar == 2 ? RGB565(0, 0, 255) : RGB565(255, 255, 255);
    }
    case 1: return RGB565(255, 0, 0);
    case 2: return RGB565(0, 255, 0);
    case 3: return RGB565(0, 0, 255);
    default: return (x / 20 + y / 20) & 1 ? 0xFFFF : 0x0000;
    }
}

static void draw(int mode) {
    set_window(0, 0, LCD_W - 1, LCD_H - 1);
    c_write((c_out | C_DC) & ~C_CS);
    for (int y = 0; y < LCD_H; y++)
        for (int x = 0; x < LCD_W; x++) {
            uint16_t p = pixel(x, y, mode);
            spi_byte(p >> 8);
            spi_byte(p & 0xFF);
        }
    c_write(c_out | C_CS);
}

int main(void) {
    // Pins B1, B2, B4, B5 and C0..C3 as plain GPIO.
    AFSELBL &= ~((3u << 2) | (3u << 4) | (3u << 8) | (3u << 10));
    AFSELCL &= ~((3u << 0) | (3u << 2) | (3u << 4) | (3u << 6));
    GPIOOE_C |= C_SCK | C_MOSI | C_DC | C_CS;
    GPIOOE_B |= B_RES | B_BLK;
    GPIOOE_B &= ~(B_BTN_L | B_BTN_R);
    GPIOPU_B |= B_BTN_L | B_BTN_R;
    c_write(C_CS);  // idle: CS high, SCK low

    lcd_init();
    int mode = 0;
    draw(mode);

    int prev_l = 0, prev_r = 0;
    for (;;) {
        uint16_t in = GPIOIN_B;
        int l = !(in & B_BTN_L);  // pressed = low
        int r = !(in & B_BTN_R);
        if (l && !prev_l) { mode = (mode + 4) % 5; draw(mode); }
        if (r && !prev_r) { mode = (mode + 1) % 5; draw(mode); }
        prev_l = l; prev_r = r;
        dbs_timer_sleep_ms(10);
    }
}
