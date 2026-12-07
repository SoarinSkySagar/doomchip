# doomchip

Doom on the **Baochip-1x** ([Dabao](https://www.crowdsupply.com/baochip/dabao) board): a 350 MHz
RISC-V microcontroller with 2 MiB of RAM, driving a 240x280 ST7789 display, played with four
buttons. It runs at about **21 fps** with no speaker, no keyboard and no filesystem.

Shareware Doom, trimmed to fit: E1M1 only, no sound.

It also happens to be the proving ground for [**baogfx**](https://github.com/SoarinSkySagar/baogfx),
the display driver and graphics library this project uses (a git submodule here).

## What you need

**Hardware**

| | |
|---|---|
| Dabao board | USB-C, direct into the computer |
| ST7789 240x280 SPI display (1.69") | 3.3 V |
| 4 push buttons | momentary, each between a pin and GND (the chip's pull-ups are used) |

**Wiring** (all 3.3 V logic; never 5 V)

| Dabao pin | Goes to |
|---|---|
| PC0 | display SCL / SCK |
| PC1 | display SDA / MOSI |
| PC2 | display DC |
| PC3 | display CS |
| PB4 | display RES |
| PB5 | display BLK (backlight) |
| 3V3, GND | display VCC, GND |
| PB1 | button **A** (turn left) |
| PB2 | button **B** (turn right) |
| PB3 | button **C** (forward) |
| PB11 | button **D** (fire) |

The display pins are the ones proven on this board (any port B/C pin works for DC, RES and BLK;
SCK, MOSI and CS are fixed by the chip). **Buttons C and D (PB3, PB11) are defaults I picked and have
not been wired or tried on real hardware**; I have not checked that both pins are brought out on
your header. Change them in `firmware/doom/board.h` (avoid PB13/PB14, the UART, and PB4/PB5).

Turn the board 90 degrees clockwise from portrait to play (the picture is landscape).

**Software**, on Debian/Ubuntu:

```sh
sudo apt install gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf picolibc-riscv64-unknown-elf \
                 python3 libsodium23 libx11-dev gcc make git
rustup target add riscv32imac-unknown-none-elf      # the SDK's drivers are Rust
```

(`libx11-dev` is only for the emulator.) The firmware signing step in `baochip-sdk` loads
`libsodium`; the Makefile looks for it under `/usr/lib/x86_64-linux-gnu/`.

## Build

```sh
git clone --recurse-submodules <this repo> doomchip && cd doomchip
make setup      # fetch submodules, apply our engine patch to doomgeneric
make wad        # download the shareware WAD (apt download, no root) and trim it
make test       # host tests: baogfx (106 checks) + the button scheme (25 checks)
make doom       # -> firmware/doom/build/doom.uf2
```

`make wad` uses `apt download doom-wad-shareware`. On another distro, put a shareware `DOOM1.WAD`
(4,196,020 bytes) in `wad/` and run `make wad` again. WAD files are never committed
(see `wad/README.md`).

## Flash and run

```sh
make flash
```

Hold **PROG while plugging the Dabao in** so it shows up as a USB drive named `BAOCHIP`.
`tools/flash.sh` waits for it, writes the image in small synchronous chunks, checks the kernel log
for USB resets, then unmounts the drive. If the board doesn't start by itself the script tells you
to **press PROG once** (leave it plugged in). Afterwards a normal plug-in starts Doom directly,
because boot wait is off:

```
bootwait disable      # on the bootloader's serial console, one-time; "bootwait check" shows the state
```

(That console only answers right after a fresh plug-in, and it is a one-way hardware counter rated
for about 10,000 changes.)

Things that went wrong while bringing this up, and what the script does about them:

* The host sometimes resets the board a few seconds after the drive appears. A write that gets cut
  off makes the bootloader boot a half-written image (blank screen). The script waits 6 s before
  writing, detects the reset and asks you to replug with PROG held; it retries up to 3 times.
* After the write, the bootloader sometimes boots after the unmount and sometimes waits for PROG.

Boot-time options, held while powering on:

| Hold | Effect |
|---|---|
| **B** | slower, safer SPI clock (12.5 MHz, about 11 fps) if your wiring gets flaky |
| **A** | draw with bit-banged GPIO instead of DMA (slow, but always works) |

If the DMA display path reports an error while running, the firmware falls back to the GPIO path
by itself and prints the reason. Boot text and errors appear on the display (white / red), since
there is no UART adapter involved.

## Controls

| Input | In game | In menu |
|---|---|---|
| **A** hold | turn left | up |
| **B** hold | turn right | down |
| **C** hold | forward (and run) | select |
| **D** hold | fire | back |
| **A+B** together | backward | |
| **C** double-tap | use (doors, switches) | |
| **D** double-tap | next weapon | |
| **A+B+C+D** held 0.6 s | open the menu | close it |

Because forward and fire are separate buttons, you can run, turn and shoot at once. The scheme is a
pure state machine in `dc/dc_input.c`, covered by unit tests and tried in the emulator; it is
**not yet tried on the board** (only buttons A and B are wired there). Doom's "quit?" prompt
looks for a `y` key as far as I can tell from the code, which no button sends.

The game starts straight in E1M1 (skill 2, `-warp 1 1`); the frame rate shows in yellow at the top.

## Emulator

No board needed to try the controls or the picture:

```sh
make emu && make -C emu run        # X11 window: the same 280x240 RGB565 frames the board shows
```

Keys: **Z X C V** are buttons A B C D, **Q** quits. `DC_FULLKB=1` uses the whole keyboard instead,
`DC_DEBUG=1` prints the generated key events. It runs the real engine and the real
`dc_input` and `dc_present` code; it does not emulate the chip, the SPI or the memory limits.

## How it fits

* **Picture.** Doom renders 320x200 with pixels 1.2x taller than wide (meant for 4:3). The panel is
  280x240 (7:6) with square pixels. Cropping the middle 280 columns and stretching the 200 rows to
  240 (exactly x1.2) gives the right proportions with no engine changes and no horizontal scaling.
  Cost: 20 columns lost on each side (about 8 degrees of field of view). The status bar is
  clipped at its edges. (`dc/dc_present.h`)
* **Storage.** The app region is 2 MiB (`0x60060300`, 2,096,384 bytes). The firmware image is
  **1,948,976 bytes**: about 344 KB of code and tables plus the 1.6 MB WAD, embedded in the image and read
  in place from RRAM (`firmware/doom/w_file_rram.c`), so lumps cost no RAM. 147 KB spare.
* **WAD.** The shareware `DOOM1.WAD` is 4.2 MB. `tools/trim_wad.py` cuts it to **1.6 MB**: all audio
  removed (no speaker), maps other than E1M1 removed, and textures, flats and sprites that E1M1
  cannot show dropped (sprites are found by following Doom's own state tables). Finishing E1M1 would
  ask for E1M2, which isn't there; that path is untested.
* **RAM.** 1.78 MB of 2 MiB statically: a 1,400 KiB zone for Doom's heap, 48 KiB for libc, and
  Doom's own tables.
* **Display.** `baogfx` converts each frame to RGB565 in IFRAM and streams it by DMA while Doom
  renders the next one. The SPI link is the limit: a full frame is 134,400 bytes, which took 86 ms
on the wire at 12.5 MHz (measured), so 43 ms at 25 MHz.

| SPI clock | Doom |
|---|---|
| 12.5 MHz | 11 fps |
| 25 MHz (default) | 21 fps |

* **Engine changes.** Five small patches to [doomgeneric](https://github.com/ozkl/doomgeneric)
  (`patches/doomgeneric-doomchip.patch`, applied by `make setup`): a frame hook in `I_FinishUpdate`,
  music lookup switched off, missing sprites skipped instead of fatal, and, for the board only
  (`DOOMCHIP_BOARD`), a fixed memory zone and a file-exists check that knows only the WAD.

## Repository layout

| Path | What |
|---|---|
| `baogfx/` | **submodule**: the display driver and graphics library |
| `baochip-sdk/` | **submodule**: [samblenny's bare-metal SDK](https://github.com/samblenny/baochip-sdk) (startup, timers, linker script, firmware signing) |
| `doomgeneric/` | **submodule**: [doomgeneric](https://github.com/ozkl/doomgeneric), the portable Doom engine |
| `patches/` | our changes to doomgeneric |
| `firmware/doom/` | the board build: platform glue, WAD reader, buttons, Makefile |
| `firmware/st7789_test/` | the first bring-up test (colour bars, buttons) |
| `dc/` | code shared by the board and the emulator: the button scheme and the frame conversion |
| `emu/` | the host emulator |
| `tools/` | `flash.sh`, `get_wad.sh`, `trim_wad.py` |
| `wad/` | Doom data, never committed |

Update the library with `git -C baogfx pull origin main`, then commit the new submodule pointer.

## Status

| | |
|---|---|
| Display (ST7789 240x280, DMA, 25 MHz), Doom running, fps counter, boot text | **verified on the board** |
| Buttons A and B | wired; used for the boot options, not yet checked in play |
| Buttons C and D, the control scheme, the menu | emulator and unit tests only |
| Sound | none |
| Maps other than E1M1 | not in the WAD |

## Licences

This repository has no licence file yet. The parts it builds on: doomgeneric is GPL-2.0
(derived from id Software's GPL Doom source), so firmware built from it carries GPL obligations;
baochip-sdk is MIT; baogfx has its own repository. The shareware `DOOM1.WAD` is **not** included
here and is not redistributed (id Software has stated it is freely distributable; this project
fetches it from Ubuntu's package archive instead). A built `doom.uf2` embeds it.
