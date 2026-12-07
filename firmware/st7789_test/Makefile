# Build a signed UF2 for a bare-metal C app linked against baochip-sdk.
# Usage: make            (builds st7789_test.uf2)
#        make APP=other  (builds other.c)

APP ?= st7789_test
SDK := ../../baochip-sdk
OUT := build
CC  := riscv64-unknown-elf-gcc
OBJCOPY := riscv64-unknown-elf-objcopy
LIBC_DIR := /usr/lib/picolibc/riscv64-unknown-elf/lib/release/rv32imac/ilp32
CFLAGS := -I/usr/lib/picolibc/riscv64-unknown-elf/include \
	-march=rv32imac -mabi=ilp32 -Os -Wall -I$(SDK)
SDKLIB := $(SDK)/target/riscv32imac-unknown-none-elf/release/libbaochip_sdk.a

.PHONY: all clean
all: $(OUT)/$(APP).uf2

$(SDKLIB):
	cd $(SDK) && cargo build --lib --release

$(OUT)/$(APP).o: $(APP).c
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(APP).elf: $(OUT)/$(APP).o $(SDKLIB)
	$(CC) -march=rv32imac -mabi=ilp32 -nostartfiles -nostdlib \
		-T$(SDK)/link.x -Wl,--gc-sections -o $@ \
		$(SDKLIB) $(OUT)/$(APP).o $(LIBC_DIR)/libc.a -lgcc

$(OUT)/$(APP).bin: $(OUT)/$(APP).elf
	$(OBJCOPY) -O binary $< $@

# signer.py loads "libsodium.so"; Ubuntu ships only libsodium.so.23, so link it locally.
$(OUT)/lib/libsodium.so:
	mkdir -p $(OUT)/lib
	ln -sf $$(ls /usr/lib/x86_64-linux-gnu/libsodium.so.* | head -1) $@

$(OUT)/$(APP).img: $(OUT)/$(APP).bin $(OUT)/lib/libsodium.so
	LD_LIBRARY_PATH=$(OUT)/lib python3 $(SDK)/signer.py $< $@

$(OUT)/$(APP).uf2: $(OUT)/$(APP).img
	python3 $(SDK)/uf2ify.py $< $@

clean:
	rm -rf $(OUT)
