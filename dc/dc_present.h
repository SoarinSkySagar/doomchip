// Shared by the host emulator and the Dabao firmware.
//
// Doom renders 320x200 (8-bit indexed), meant to be shown at 4:3, i.e. with
// pixels 1.2x taller than wide. The panel is 280x240 (7:6) with square pixels.
// Cropping the middle 280 columns and stretching 200 rows to 240 (x1.2) gives
// exactly the right proportions with no horizontal scaling and no engine
// changes. Cost: 20 columns lost on each side (about 8 degrees of FOV).

#ifndef DC_PRESENT_H
#define DC_PRESENT_H

#include <stdint.h>

#define DC_SRC_W 320
#define DC_SRC_H 200
#define DC_LCD_W 280
#define DC_LCD_H 240
#define DC_CROP_X ((DC_SRC_W - DC_LCD_W) / 2)

static inline uint16_t dc_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Doom's 'struct color' is a packed 0xAARRGGBB word per palette entry.
static inline void dc_build_pal565(const uint32_t *argb, uint16_t *pal565) {
    for (int i = 0; i < 256; i++) {
        uint32_t c = argb[i];
        pal565[i] = dc_rgb565((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
    }
}

// Source row (0..199) shown on panel row y (0..239).
static inline int dc_src_row(int y) { return y * DC_SRC_H / DC_LCD_H; }

// Fill one panel row (DC_LCD_W pixels, RGB565) from the 320x200 indexed frame.
static inline void dc_row(const uint8_t *frame, const uint16_t *pal565, int y, uint16_t *out) {
    const uint8_t *src = frame + dc_src_row(y) * DC_SRC_W + DC_CROP_X;
    for (int x = 0; x < DC_LCD_W; x++) out[x] = pal565[src[x]];
}

#endif
