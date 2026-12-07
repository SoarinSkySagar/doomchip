# wad/

Doom data files. **Nothing in here is committed**; `make wad` (see `tools/get_wad.sh`)
recreates it:

| File | What |
|---|---|
| `DOOM1.WAD` | the shareware IWAD, 4,196,020 bytes, from Ubuntu's `doom-wad-shareware` package |
| `stage2/DOOM1.WAD` | the trimmed WAD that goes into the firmware (about 1.6 MB: no audio, E1M1 only, unused textures/flats/sprites pruned) |

To use your own copy, put a shareware `DOOM1.WAD` here before running `make wad`.
The trimmed file must keep the name `DOOM1.WAD`: Doom identifies the game by file name.
