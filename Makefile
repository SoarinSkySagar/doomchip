# doomchip: Doom on the Baochip Dabao. See README.md.
.PHONY: setup submodules patch wad test doom emu flash

# one-time: fetch the submodules and apply our engine patch
setup: submodules patch

submodules:
	git submodule update --init --recursive

# our changes to doomgeneric live in patches/, since that repo is not ours
patch:
	@if git -C doomgeneric apply --reverse --check ../patches/doomgeneric-doomchip.patch 2>/dev/null; then \
		echo "doomgeneric patch already applied"; \
	else \
		git -C doomgeneric apply ../patches/doomgeneric-doomchip.patch && echo "applied the doomgeneric patch"; \
	fi

wad:
	tools/get_wad.sh

test:
	$(MAKE) -C baogfx test
	$(MAKE) -C dc test

doom:
	$(MAKE) -C firmware/doom

emu:
	$(MAKE) -C emu

flash: doom
	tools/flash.sh firmware/doom/build/doom.uf2
