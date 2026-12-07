#!/bin/bash
# Fetch the shareware DOOM1.WAD and make the trimmed copy the firmware embeds.
#
#   tools/get_wad.sh
#
# Uses `apt download doom-wad-shareware` (Debian/Ubuntu, "multiverse"/"non-free",
# no root needed). Not on Debian/Ubuntu? Put a shareware DOOM1.WAD in wad/ yourself
# and run this again.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT/wad"
SIZE=4196020

if [ ! -f DOOM1.WAD ]; then
    mkdir -p dl ex
    if ! ls dl/doom-wad-shareware_*.deb >/dev/null 2>&1; then
        (cd dl && apt download doom-wad-shareware)
    fi
    dpkg -x dl/doom-wad-shareware_*.deb ex
    cp ex/usr/share/games/doom/doom1.wad DOOM1.WAD
fi

[ "$(stat -c %s DOOM1.WAD)" = "$SIZE" ] || { echo "DOOM1.WAD is not the $SIZE-byte shareware IWAD"; exit 1; }
[ "$(head -c 4 DOOM1.WAD)" = "IWAD" ] || { echo "DOOM1.WAD is not an IWAD"; exit 1; }
echo "DOOM1.WAD ok ($(sha256sum DOOM1.WAD | cut -c1-16)...)"

[ -f "$ROOT/doomgeneric/doomgeneric/info.c" ] || { echo "run 'make setup' first (needs the doomgeneric sources)"; exit 1; }
mkdir -p stage2
python3 "$ROOT/tools/trim_wad.py" DOOM1.WAD stage2/DOOM1.WAD --maps E1M1 --prune "$ROOT/doomgeneric/doomgeneric"
ls -l stage2/DOOM1.WAD
