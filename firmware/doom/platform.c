// Doom on the Baochip Dabao: platform glue on top of the baogfx graphics driver.
//
// baogfx does the panel, the DMA and the text console. This file is only what
// is Doom-specific: memory for the engine, libc stubs, the four buttons, and
// turning Doom's 320x200 indexed frame into the 280x240 RGB565 screen.

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "baochip_sdk.h"
#include "baogfx.h"
#include "board.h"
#include "doomgeneric.h"
#include "doomstat.h"
#include "dc_present.h"
#include "dc_input.h"

// ---- memory handed to the engine and to libc ---------------------------------
byte dc_zone[DC_ZONE_BYTES] __attribute__((aligned(16)));
const int dc_zone_size = DC_ZONE_BYTES;
static uint8_t dc_heap[DC_HEAP_BYTES] __attribute__((aligned(16)));
static size_t heap_used;

void *sbrk(ptrdiff_t inc) {
    if (inc < 0 || heap_used + (size_t)inc > sizeof dc_heap) {
        errno = ENOMEM;
        return (void *)-1;
    }
    void *p = dc_heap + heap_used;
    heap_used += (size_t)inc;
    return p;
}

// ---- stdout / stderr go to the baogfx console until the game draws -----------------
static int con_on = 1;
static bg_display_t *lcd;  // the display instance

static int out_putc(char c, FILE *f) {
    (void)f;
    if (con_on && lcd) { bg_console_color(lcd, BG_WHITE, BG_BLACK); bg_console_putc(lcd, c); }
    return (unsigned char)c;
}
static int err_putc(char c, FILE *f) {
    (void)f;
    if (!lcd) return (unsigned char)c;
    bg_console_color(lcd, BG_RED, BG_BLACK);
    bg_console_putc(lcd, c);
    return (unsigned char)c;
}
static FILE out_file = FDEV_SETUP_STREAM(out_putc, NULL, NULL, _FDEV_SETUP_WRITE);
static FILE err_file = FDEV_SETUP_STREAM(err_putc, NULL, NULL, _FDEV_SETUP_WRITE);
FILE *const stdin = &out_file;
FILE *const stdout = &out_file;
FILE *const stderr = &err_file;

// ---- libc pieces the engine expects ------------------------------------------------
static void halt(void) { for (;;) dbs_timer_sleep_ms(1000); }
void _exit(int code) { (void)code; halt(); }
void exit(int code) { (void)code; halt(); }
void abort(void) { halt(); }
int system(const char *cmd) { (void)cmd; return -1; }  // no zenity here
char *getenv(const char *name) { (void)name; return NULL; }

// the engine only ever opens the WAD (via w_file_rram.c); everything else fails
FILE *fopen(const char *path, const char *mode) { (void)path; (void)mode; errno = ENOENT; return NULL; }
int fclose(FILE *f) { (void)f; return 0; }
int remove(const char *path) { (void)path; return -1; }
int rename(const char *a, const char *b) { (void)a; (void)b; return -1; }
int mkdir(const char *path, unsigned mode) { (void)path; (void)mode; return -1; }

// ---- buttons: port B, to GND, internal pull-ups --------------------------------------
#define GPIOOE_B (*(volatile uint16_t *)0x5012f14c)
#define GPIOPU_B (*(volatile uint16_t *)0x5012f164)
#define GPIOIN_B (*(volatile uint16_t *)0x5012f17c)
#define AFSEL_B(pin) (*(volatile uint16_t *)(0x5012f008u + ((pin) >= 8 ? 4u : 0u)))

static const uint8_t btn_pin[4] = { BTN_A_PIN, BTN_B_PIN, BTN_C_PIN, BTN_D_PIN };
static const uint8_t btn_bit[4] = { DC_BTN_A, DC_BTN_B, DC_BTN_C, DC_BTN_D };

static void buttons_init(void) {
    for (int i = 0; i < 4; i++) {
        uint8_t p = btn_pin[i];
        AFSEL_B(p) &= (uint16_t)~(3u << ((p % 8) * 2));
        GPIOOE_B &= (uint16_t)~(1u << p);
        GPIOPU_B |= (uint16_t)(1u << p);
    }
}

static uint8_t read_buttons(void) {
    uint16_t in = GPIOIN_B;
    uint8_t b = 0;
    for (int i = 0; i < 4; i++)
        if (!(in & (1u << btn_pin[i]))) b |= btn_bit[i];
    return b;
}

static dc_input_t input;
#define KEYQ 32
static unsigned short keyq[KEYQ];
static unsigned rd, wr;
static void keyq_push(unsigned short d) { keyq[wr] = d; wr = (wr + 1) % KEYQ; }

extern int key_nextweapon;

static void poll_input(void) {
    if (lcd) bg_display_poll(lcd);  // keep a background frame moving
    static uint32_t last;
    uint32_t now = DG_GetTicksMs();
    if (now == last) return;
    last = now;
    dc_event_t ev[DC_MAX_EVENTS];
    int n = dc_input_update(&input, read_buttons(), now, menuactive, ev);
    for (int i = 0; i < n; i++) keyq_push((unsigned short)((ev[i].pressed << 8) | ev[i].key));
}

// ---- doomgeneric platform hooks -------------------------------------------------------
void DG_Init(void) {}
void DG_DrawFrame(void) {}
void DG_SleepMs(uint32_t ms) { dbs_timer_sleep_ms(ms); }
uint32_t DG_GetTicksMs(void) { return (uint32_t)dbs_timer_millis(); }
void DG_SetWindowTitle(const char *title) { (void)title; }

int DG_GetKey(int *pressed, unsigned char *key) {
    key_nextweapon = DC_KEY_NEXTWEAPON;
    if (rd == wr) poll_input();
    if (rd == wr) return 0;
    unsigned short d = keyq[rd];
    rd = (rd + 1) % KEYQ;
    *pressed = d >> 8;
    *key = d & 0xFF;
    return 1;
}

// ---- frames ------------------------------------------------------------------------------
static bg_config_t gfx;

static void draw_fps(bg_canvas_t *c) {
    bg_info_t info;
    bg_display_info(lcd, &info);  // the driver measures presents per second
    char txt[12];
    snprintf(txt, sizeof txt, "%d fps", info.fps);
    // double size, centred along the top edge (the panel's rounded corners clip the sides)
    bg_text(c, (DC_LCD_W - bg_text_width(txt, 2)) / 2, 6, txt, BG_YELLOW, BG_BLACK, 2);
}

// Called from I_FinishUpdate (DOOMCHIP hook): crop + stretch + send to the panel.
void DC_Present(const uint8_t *frame, const uint32_t *argb_palette) {
    static uint16_t pal[256];
    con_on = 0;
    dc_build_pal565(argb_palette, pal);
    bg_canvas_t *c = bg_display_canvas(lcd);
    bg_display_wait(lcd);  // the previous frame must be out of IFRAM before we overwrite it
    for (int y = 0; y < DC_LCD_H; y++) dc_row(frame, pal, y, bg_canvas_row(c, y));
#if DC_SHOW_FPS
    draw_fps(c);
#endif
    bg_display_present_async(lcd);  // sent while Doom renders the next frame
#if DC_DMA_SYNC
    bg_display_wait(lcd);
#endif
    if (bg_display_error(lcd) && gfx.use_dma) {  // DMA misbehaved: carry on over GPIO
        int err = bg_display_error(lcd);
        bg_display_destroy(lcd);
        gfx.use_dma = 0;
        lcd = bg_display_create(&gfx);
        fprintf(stderr, "display DMA error %d, using slow path\n", err);
        dbs_timer_sleep_ms(2000);
    }
}

// ---- entry point ----------------------------------------------------------------------------
int main(void) {
    buttons_init();
    uint8_t held = read_buttons();
    // 1. describe the display, 2. create the instance, 3. use it
    gfx = bg_config_defaults(&bg_panel_st7789_240x280);
    gfx.rotation = BG_ROTATE_90;                               // landscape, board turned clockwise
    gfx.spi_hz = (held & DC_BTN_B) ? SPI_HZ_SAFE : SPI_HZ;     // hold B: slower, safer SPI clock
    gfx.use_dma = !(held & DC_BTN_A);                          // hold A: slow GPIO display
    lcd = bg_display_create(&gfx);
    if (!lcd) halt();

    bg_console_clear(lcd, BG_RGB(0, 0, 128));  // dark blue: this build is running
    bg_console_color(lcd, BG_WHITE, BG_RGB(0, 0, 128));
    printf("doomchip build %s %s\n", __DATE__, __TIME__);
    dbs_timer_sleep_ms(1500);
    bg_console_clear(lcd, BG_BLACK);
    dc_input_init(&input);

    char *argv[] = { "doom", "-iwad", "doom1.wad", "-nosound", "-nomusic",
                     "-warp", "1", "1", "-skill", "2", NULL };
    doomgeneric_Create(10, argv);
    for (;;) doomgeneric_Tick();
}
