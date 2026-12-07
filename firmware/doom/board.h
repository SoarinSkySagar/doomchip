// Board configuration for Doom on the Dabao. The display wiring lives in
// baogfx (BG_CONFIG_ST7789_240x280); this file has the buttons and memory.

#ifndef BOARD_H
#define BOARD_H

// Buttons, all port B, to GND with the internal pull-up (pressed = low).
// Avoid PB13/PB14 (UART2) and PB4/PB5 (display reset/backlight).
#define BTN_A_PIN 1   // PB1  left
#define BTN_B_PIN 2   // PB2  right
#define BTN_C_PIN 3   // PB3  forward
#define BTN_D_PIN 11  // PB11 fire

// SPI clock. 25 MHz: 21 fps on the board, clean picture. Hold B at power-up for
// SPI_HZ_SAFE (12.5 MHz, 11 fps) if the wiring gets flaky.
#define SPI_HZ 25000000
#define SPI_HZ_SAFE 12500000

#define DC_SHOW_FPS 1  // frame rate, centred along the top edge
#define DC_DMA_SYNC 0  // 1: wait for each frame to be sent (no overlap with rendering)

// RAM: 2 MiB at 0x61000000. Zone = Doom's own heap.
#define DC_ZONE_BYTES (1400 * 1024)
#define DC_HEAP_BYTES (48 * 1024)

#endif
