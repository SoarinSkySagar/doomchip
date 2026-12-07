#!/usr/bin/env python3
"""Cut DOOM1.WAD down so it fits in the Dabao's RRAM next to the firmware.

Stage 1 (this file): drop all audio, drop demos if asked, keep only chosen maps.
Later stages prune textures, flats and sprites the kept maps never use.

  trim_wad.py DOOM1.WAD out.wad --maps E1M1 [--drop-demos]
"""
import argparse
import re
import struct
import sys

MAP_RE = re.compile(r"^E\dM\d$|^MAP\d\d$")
AUDIO_PREFIXES = ("DS", "DP", "D_")
AUDIO_NAMES = {"GENMIDI", "DMXGUS", "DMXGUSC"}
# the 10 lumps that follow a map marker
MAP_LUMPS = {"THINGS", "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS", "SSECTORS",
             "NODES", "SECTORS", "REJECT", "BLOCKMAP"}


def read_wad(path):
    d = open(path, "rb").read()
    magic, n, off = struct.unpack("<4sii", d[:12])
    if magic != b"IWAD":
        sys.exit("not an IWAD")
    lumps = []
    for i in range(n):
        p, s, name = struct.unpack("<ii8s", d[off + 16 * i: off + 16 * i + 16])
        lumps.append([name.rstrip(b"\0").decode("ascii"), d[p:p + s]])
    return lumps


def write_wad(path, lumps):
    body = bytearray(b"\0" * 12)
    directory = bytearray()
    for name, data in lumps:
        pos = len(body)
        body += data
        directory += struct.pack("<ii8s", pos if data else 0, len(data), name.encode("ascii"))
        while len(body) % 4:  # keep lumps 4-byte aligned in the file
            body += b"\0"
    dir_off = len(body)
    body[:12] = struct.pack("<4sii", b"IWAD", len(lumps), dir_off)
    open(path, "wb").write(bytes(body) + bytes(directory))


def is_audio(name):
    return name in AUDIO_NAMES or name.startswith(AUDIO_PREFIXES)



# --------------------------------------------------------------------------
# Stage 2: prune textures, patches, flats and sprites the kept maps never use.
# --------------------------------------------------------------------------

WEAPON_SPRITES = {"PUNG", "PISG", "PISF", "SHTG", "SHTF", "SHT2", "CHGG", "CHGF",
                  "MISG", "MISF", "SAWG", "PLSG", "PLSF", "BFGG", "BFGF"}
# things that can appear without being placed in the map: monster projectiles,
# bullet puffs, blood, teleport fog, and what shot monsters drop
EXTRA_TYPES = {"MT_PLAYER", "MT_PUFF", "MT_BLOOD", "MT_TFOG", "MT_IFOG", "MT_TROOPSHOT",
               "MT_BRUISERSHOT", "MT_HEADSHOT", "MT_CLIP", "MT_SHOTGUN", "MT_CHAINGUN"}
# lumps no code path needs on a board with no keyboard, no speaker, no endoom screen
DROP_MISC = {"HELP1", "HELP2", "CREDIT", "ENDOOM", "HELP"}


def parse_info(info_c):
    """states: name -> (sprite, next).  mobjs: name -> (doomednum, [state names])."""
    text = open(info_c).read()
    states = {}
    for m in re.finditer(r"\{SPR_(\w+),\s*[^,]+,\s*[^,]+,\s*\{[^}]*\},\s*(S_\w+),[^}]*\},\s*//\s*(S_\w+)", text):
        states[m.group(3)] = (m.group(1), m.group(2))
    mobjs = {}
    for m in re.finditer(r"\{\s*//\s*(MT_\w+)\s*\n\s*(-?\d+),.*?\n\s*\},", text, re.S):
        block = m.group(0)
        refs = [r for r in re.findall(r"\bS_\w+", block) if r != "S_NULL"]
        mobjs[m.group(1)] = (int(m.group(2)), refs)
    return states, mobjs


def sprites_for(states, mobjs, thing_types):
    wanted = [n for n, (ed, _) in mobjs.items() if ed in thing_types or n in EXTRA_TYPES]
    seen, todo, sprites = set(), [r for n in wanted for r in mobjs[n][1]], set()
    while todo:
        st = todo.pop()
        if st in seen or st not in states:
            continue
        seen.add(st)
        spr, nxt = states[st]
        sprites.add(spr)
        if nxt != "S_NULL":
            todo.append(nxt)
    return sprites | WEAPON_SPRITES


def switch_textures(p_switch_c):
    text = open(p_switch_c).read()
    names = set()
    for m in re.finditer(r'\{\s*"(\w+)"\s*,\s*"(\w+)"\s*,\s*(\d+)\s*\}', text):
        if int(m.group(3)) == 1:  # episode 1 (shareware) switches
            names.update([m.group(1), m.group(2)])
    return names


def anim_groups(p_spec_c):
    text = open(p_spec_c).read()
    return [(m.group(1) == "true", m.group(3), m.group(2))  # (is_texture, start, end)
            for m in re.finditer(r'\{\s*(true|false)\s*,\s*"(\w+)"\s*,\s*"(\w+)"\s*,\s*\d+\s*\}', text)]


def cstr(b):
    return b.rstrip(b"\0").decode("ascii").upper()


def parse_texture1(data):
    n = struct.unpack("<i", data[:4])[0]
    offs = struct.unpack("<%di" % n, data[4:4 + 4 * n])
    texs = []
    for o in offs:
        name = cstr(data[o:o + 8])
        pc = struct.unpack("<h", data[o + 20:o + 22])[0]
        raw = data[o:o + 22 + 10 * pc]
        patches = [struct.unpack("<hhhhh", raw[22 + 10 * i:32 + 10 * i])[2] for i in range(pc)]
        texs.append((name, raw, patches))
    return texs


def build_texture1(texs):
    n = len(texs)
    out = bytearray(struct.pack("<i", n))
    pos = 4 + 4 * n
    offs = []
    for _, raw, _ in texs:
        offs.append(pos)
        pos += len(raw)
    out += struct.pack("<%di" % n, *offs)
    for _, raw, _ in texs:
        out += raw
    return bytes(out)


def prune(lumps, keep_maps, src_dir):
    byname = {}
    for i, (n, d) in enumerate(lumps):
        byname.setdefault(n, i)

    # what the kept maps use
    tex_used, flat_used, thing_types = set(), set(), set()
    cur = None
    for n, d in lumps:
        if MAP_RE.match(n):
            cur = n
            continue
        if cur not in keep_maps:
            continue
        if n == "SIDEDEFS":
            for i in range(0, len(d), 30):
                for off in (4, 12, 20):
                    t = cstr(d[i + off:i + off + 8])
                    if t and t != "-":
                        tex_used.add(t)
        elif n == "SECTORS":
            for i in range(0, len(d), 26):
                flat_used.add(cstr(d[i + 4:i + 12]))
                flat_used.add(cstr(d[i + 12:i + 20]))
        elif n == "THINGS":
            for i in range(0, len(d), 10):
                thing_types.add(struct.unpack("<h", d[i + 6:i + 8])[0])

    tex_used |= switch_textures(f"{src_dir}/p_switch.c") | {"SKY1"}
    flat_used |= {"F_SKY1"}

    # keep whole animation groups whose first frame is used (frames must stay consecutive)
    p1 = parse_texture1(lumps[byname["TEXTURE1"]][1])
    tex_names = [t[0] for t in p1]
    flat_start = byname["F_START"] if "F_START" in byname else byname["FF_START"]
    flat_end = byname["F_END"] if "F_END" in byname else byname["FF_END"]
    flat_names = [lumps[i][0] for i in range(flat_start + 1, flat_end)]
    for is_tex, start, end in anim_groups(f"{src_dir}/p_spec.c"):
        pool = tex_names if is_tex else flat_names
        used = tex_used if is_tex else flat_used
        if start in pool and end in pool:
            a, b = pool.index(start), pool.index(end)
            if any(x in used for x in pool[a:b + 1]):
                used.update(pool[a:b + 1])

    # TEXTURE1: keep used textures, original order
    kept_tex = [t for t in p1 if t[0] in tex_used]
    pnames = lumps[byname["PNAMES"]][1]
    npn = struct.unpack("<i", pnames[:4])[0]
    pn = [cstr(pnames[4 + 8 * i:12 + 8 * i]) for i in range(npn)]
    patch_used = {pn[p] for _, _, ps in kept_tex for p in ps}

    states, mobjs = parse_info(f"{src_dir}/info.c")
    spr_used = sprites_for(states, mobjs, thing_types)

    out, stats = [], {"textures": 0, "patches": 0, "flats": 0, "sprites": 0, "misc": 0}
    region = None
    for n, d in lumps:
        if n in ("P_START", "PP_START"): region = "patch"
        elif n in ("F_START", "FF_START"): region = "flat"
        elif n in ("S_START", "SS_START"): region = "sprite"
        elif n in ("P_END", "PP_END", "F_END", "FF_END", "S_END", "SS_END"):
            region = None
        elif n == "TEXTURE1":
            new = build_texture1(kept_tex)
            stats["textures"] += len(d) - len(new)
            d = new
        elif region == "patch" and n not in patch_used:
            stats["patches"] += len(d); continue
        elif region == "flat" and n not in flat_used:
            stats["flats"] += len(d); continue
        elif region == "sprite" and n[:4] not in spr_used:
            stats["sprites"] += len(d); continue
        elif n in DROP_MISC:
            stats["misc"] += len(d); continue
        out.append([n, d])
    print(f"prune: {len(kept_tex)}/{len(p1)} textures, {len(patch_used)} patches, "
          f"{sum(1 for f in flat_names if f in flat_used)}/{len(flat_names)} flats, "
          f"{len(spr_used)} sprite prefixes, thing types {sorted(thing_types)}")
    for k, v in stats.items():
        print(f"  pruned {k}: {v} bytes")
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("dst")
    ap.add_argument("--maps", default="E1M1", help="comma-separated maps to keep")
    ap.add_argument("--drop-demos", action="store_true")
    ap.add_argument("--prune", metavar="ENGINE_SRC_DIR", help="also drop unused textures/flats/sprites (needs doomgeneric source dir)")
    a = ap.parse_args()
    keep_maps = set(a.maps.split(","))

    lumps = read_wad(a.src)
    out = []
    skipping = False
    dropped = {"audio": 0, "maps": 0, "demos": 0}
    for name, data in lumps:
        if MAP_RE.match(name):
            skipping = name not in keep_maps
            if skipping:
                dropped["maps"] += len(data)
                continue
        elif skipping and name in MAP_LUMPS:
            dropped["maps"] += len(data)
            continue
        else:
            skipping = False
        if is_audio(name):
            dropped["audio"] += len(data)
            continue
        if a.drop_demos and name.startswith("DEMO"):
            dropped["demos"] += len(data)
            continue
        out.append([name, data])

    if a.prune:
        out = prune(out, keep_maps, a.prune)
    write_wad(a.dst, out)
    total = sum(len(d) for _, d in out)
    print(f"kept {len(out)} of {len(lumps)} lumps, {total} lump bytes")
    for k, v in dropped.items():
        print(f"  dropped {k}: {v} bytes")


if __name__ == "__main__":
    main()
