# Doom for the Baochip Dabao (bare metal, links against baochip-sdk).
#   make            build build/doom.uf2
#   make size       code/data/bss breakdown
SDK := ../../baochip-sdk
DG := ../../doomgeneric/doomgeneric
DC := ../../dc
BGFX := ../../baogfx
BGFXLIB := $(BGFX)/build/libbaogfx.a
OUT := build
CC := riscv64-unknown-elf-gcc
OBJCOPY := riscv64-unknown-elf-objcopy
LIBC_DIR := /usr/lib/picolibc/riscv64-unknown-elf/lib/release/rv32imac/ilp32
SDKLIB := $(SDK)/target/riscv32imac-unknown-none-elf/release/libbaochip_sdk.a
WAD ?= ../../wad/stage2/DOOM1.WAD

ENGINE := dummy am_map doomdef doomstat dstrings d_event d_items d_iwad d_loop d_main d_mode d_net \
	f_finale f_wipe g_game hu_lib hu_stuff info i_cdmus i_endoom i_joystick i_scale i_sound i_system \
	i_timer memio m_argv m_bbox m_cheat m_config m_controls m_fixed m_menu m_misc m_random p_ceilng \
	p_doors p_enemy p_floor p_inter p_lights p_map p_maputl p_mobj p_plats p_pspr p_saveg p_setup \
	p_sight p_spec p_switch p_telept p_tick p_user r_bsp r_data r_draw r_main r_plane r_segs r_sky \
	r_things sha1 sounds statdump st_lib st_stuff s_sound tables v_video wi_stuff w_checksum w_file \
	w_main w_wad z_zone i_input i_video doomgeneric

CFLAGS := -march=rv32imac -mabi=ilp32 -mstrict-align -Os -w -ffunction-sections -fdata-sections \
	-I/usr/lib/picolibc/riscv64-unknown-elf/include -I$(SDK) -I$(DG) -I$(DC) -I$(BGFX)/include \
	-DDOOMCHIP -DDOOMCHIP_BOARD -DNORMALUNIX -D_DEFAULT_SOURCE -DDOOMGENERIC_RESX=1 -DDOOMGENERIC_RESY=1

OBJS := $(addprefix $(OUT)/, $(addsuffix .o, $(ENGINE))) \
	$(OUT)/platform.o $(OUT)/w_file_rram.o $(OUT)/dc_input.o $(OUT)/wad.o

.PHONY: all size clean
all: $(OUT)/doom.uf2

$(SDKLIB):
	cd $(SDK) && cargo build --lib --release

$(OUT)/%.o: $(DG)/%.c
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/%.o: %.c board.h $(BGFX)/include/baogfx.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/dc_input.o: $(DC)/dc_input.c
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

# The WAD becomes a read-only section in the firmware image (lives in RRAM).
$(OUT)/wad.o: $(WAD)
	@mkdir -p $(OUT)
	cp $< $(OUT)/doom1.wad
	cd $(OUT) && $(OBJCOPY) -I binary -O elf32-littleriscv -B riscv:rv32 \
		--rename-section .data=.rodata.wad,alloc,load,readonly,data,contents doom1.wad wad.o

.PHONY: $(BGFXLIB)
$(BGFXLIB):
	$(MAKE) -C $(BGFX)

$(OUT)/doom.elf: $(OBJS) $(SDKLIB) $(BGFXLIB)
	$(CC) -march=rv32imac -mabi=ilp32 -nostartfiles -nostdlib -T$(SDK)/link.x -Wl,--gc-sections \
		-Wl,-Map,$(OUT)/doom.map -o $@ -Wl,--start-group $(OBJS) $(BGFXLIB) $(SDKLIB) \
		$(LIBC_DIR)/libc.a -lgcc -Wl,--end-group

$(OUT)/doom.bin: $(OUT)/doom.elf
	$(OBJCOPY) -O binary $< $@
$(OUT)/lib/libsodium.so:
	mkdir -p $(OUT)/lib
	ln -sf $$(ls /usr/lib/x86_64-linux-gnu/libsodium.so.* | head -1) $@
$(OUT)/doom.img: $(OUT)/doom.bin $(OUT)/lib/libsodium.so
	LD_LIBRARY_PATH=$(OUT)/lib python3 $(SDK)/signer.py $< $@
$(OUT)/doom.uf2: $(OUT)/doom.img
	python3 $(SDK)/uf2ify.py $< $@

size: $(OUT)/doom.elf
	riscv64-unknown-elf-size -A $< | head -20

clean:
	rm -f $(OUT)/*.o $(OUT)/doom.elf $(OUT)/doom.bin $(OUT)/doom.img $(OUT)/doom.uf2 $(OUT)/doom.map
