#!/usr/bin/env python3
"""Pack human-editable CSV/JSON game data into fixed-stride binary appvars.

Fixed stride is the whole point: on the calculator a lookup is
`base + index * stride` with no parsing and no RAM cost, because the data is
read straight out of an archived appvar in flash. The C structs in
src/core/types.h mirror these layouts byte for byte -- if you change one, change
both, and `make test` will tell you if they drift apart.

Outputs into build/data/:
    species.bin   32-byte records
    moves.bin     24-byte records
    gamedata.h    generated id constants for the C side
"""

import csv
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "tools", "data")
OUT = os.path.join(ROOT, "build", "data")

SPECIES_STRIDE = 32
MOVE_STRIDE = 24
SPECIES_NAME_LEN = 11
MOVE_NAME_LEN = 13

# Must match the PkType enum ordering in src/core/types.h.
TYPES = [
    "normal", "fighting", "flying", "poison", "ground", "rock", "bug",
    "ghost", "steel", "fire", "water", "grass", "electric", "psychic",
    "ice", "dragon", "dark",
]

# Must match GrowthCurve in src/core/types.h.
GROWTH = [
    "medium_fast", "erratic", "fluctuating", "medium_slow", "fast", "slow",
]

CATEGORY = ["physical", "special", "status"]


class DataError(Exception):
    pass


def read_csv(path):
    """Read a CSV, skipping # comment lines and blank lines."""
    with open(path, newline="", encoding="utf-8") as fh:
        lines = [ln for ln in fh if ln.strip() and not ln.lstrip().startswith("#")]
    return list(csv.DictReader(lines))


def enum_index(table, value, what, where):
    key = value.strip().lower()
    if key not in table:
        raise DataError(
            f"{where}: unknown {what} {value!r}. Expected one of: {', '.join(table)}"
        )
    return table.index(key)


def fixed_name(name, length, where):
    raw = name.strip().upper().encode("ascii", "replace")
    if len(raw) >= length:
        raise DataError(
            f"{where}: name {name!r} is {len(raw)} bytes, max {length - 1} "
            f"(one byte is reserved for the terminator)"
        )
    return raw + b"\0" * (length - len(raw))


def int_field(row, key, where, lo=0, hi=255):
    try:
        v = int(row[key])
    except (KeyError, TypeError, ValueError):
        raise DataError(f"{where}: field {key!r} is missing or not an integer")
    if not lo <= v <= hi:
        raise DataError(f"{where}: {key}={v} out of range {lo}..{hi}")
    return v


def build_species():
    rows = read_csv(os.path.join(DATA, "species.csv"))
    if not rows:
        raise DataError("species.csv has no rows")

    blob = bytearray()
    consts = []

    for i, row in enumerate(rows):
        where = f"species.csv row {i + 1} ({row.get('name', '?')})"
        dex = int_field(row, "id", where, 1, 65535)

        rec = struct.pack(
            "<6B2B8BH11s3x",
            int_field(row, "hp", where, 1),
            int_field(row, "atk", where, 1),
            int_field(row, "def", where, 1),
            int_field(row, "spa", where, 1),
            int_field(row, "spd", where, 1),
            int_field(row, "spe", where, 1),
            enum_index(TYPES, row["type1"], "type", where),
            enum_index(TYPES, row["type2"], "type", where),
            int_field(row, "catch_rate", where),
            int_field(row, "base_exp", where),
            enum_index(GROWTH, row["growth"], "growth curve", where),
            int_field(row, "gender_ratio", where),
            0,                                      # egg_groups, not yet authored
            int_field(row, "base_friendship", where),
            0, 0,                                   # ability1/2, not yet authored
            dex,
            fixed_name(row["name"], SPECIES_NAME_LEN, where),
        )
        if len(rec) != SPECIES_STRIDE:
            raise DataError(
                f"internal: species record is {len(rec)} bytes, expected {SPECIES_STRIDE}"
            )
        blob += rec
        consts.append((f"SPECIES_{row['name'].strip().upper()}", i, dex))

    return bytes(blob), consts, len(rows)


def build_moves():
    rows = read_csv(os.path.join(DATA, "moves.csv"))
    if not rows:
        raise DataError("moves.csv has no rows")

    blob = bytearray()
    consts = []

    for i, row in enumerate(rows):
        where = f"moves.csv row {i + 1} ({row.get('name', '?')})"
        category = enum_index(CATEGORY, row["category"], "category", where)
        power = int_field(row, "power", where)

        # A damaging move with no power is almost always a data-entry slip, but
        # variable-power moves (Return, Bide) are legitimately 0, so warn only.
        if power == 0 and category != CATEGORY.index("status"):
            print(f"  note: {where} is {row['category']} with 0 power "
                  f"(fine for variable-power moves)", file=sys.stderr)

        rec = struct.pack(
            "<5Bb3B13s2x",
            enum_index(TYPES, row["type"], "type", where),
            category,
            power,
            int_field(row, "accuracy", where),
            int_field(row, "pp", where, 1),
            int_field(row, "priority", where, -7, 7),
            int_field(row, "effect", where),
            int_field(row, "effect_chance", where, 0, 100),
            0,                                      # target, not yet authored
            fixed_name(row["name"], MOVE_NAME_LEN, where),
        )
        if len(rec) != MOVE_STRIDE:
            raise DataError(
                f"internal: move record is {len(rec)} bytes, expected {MOVE_STRIDE}"
            )
        blob += rec
        consts.append((f"MOVE_{row['name'].strip().upper()}", i, int(row["id"])))

    return bytes(blob), consts, len(rows)


# ---------------------------------------------------------------- maps ----
# Tile ids. Must match the TileId enum in src/game/map.h.
TILE_CHARS = {
    ".": 0,   # grass
    ",": 1,   # tall grass -- wild encounters
    "P": 2,   # path
    "~": 3,   # flowers
    "#": 4,   # tree
    "H": 5,   # building wall
    "D": 6,   # door -- warp
    "W": 7,   # water
    "S": 8,   # sign
    "L": 9,   # ledge
}

MAP_HEADER = 8          # see MapHeader in src/game/map.h
WARP_STRIDE = 5


def build_map(path):
    """Pack one ASCII .map file. The grid is read as drawn, so the authoring
    format stays something you can edit by eye."""
    name = os.path.splitext(os.path.basename(path))[0]
    grid, warps, meta = [], [], {}

    with open(path, encoding="utf-8") as fh:
        for lineno, raw in enumerate(fh, 1):
            line = raw.rstrip()
            stripped = line.strip()
            if not stripped:
                continue

            if stripped.startswith("warp"):
                parts = stripped.split()
                if len(parts) != 6:
                    raise DataError(
                        f"{path}:{lineno}: warp needs 5 numbers "
                        f"(x y dest_map dest_x dest_y), got {len(parts) - 1}")
                try:
                    warps.append([int(x) for x in parts[1:]])
                except ValueError:
                    raise DataError(f"{path}:{lineno}: warp values must be integers")
                continue

            # "# name: Twinleaf Town" style metadata.
            if stripped.startswith("#") and ":" in stripped:
                k, _, v = stripped.lstrip("#").strip().partition(":")
                if k.strip() in ("name", "tileset"):
                    meta[k.strip()] = v.strip()
                continue

            # A grid row is a line made up ENTIRELY of legend characters.
            # Anything else is a comment -- which matters because '#' is both
            # the comment marker and the tree tile, so "starts with #" cannot
            # tell them apart.
            if all(c in TILE_CHARS for c in line):
                grid.append(line)
                continue

            # Everything else is prose; ignore it.

    if not grid:
        raise DataError(f"{path}: no map rows found")

    width = max(len(r) for r in grid)
    height = len(grid)
    if width > 255 or height > 255:
        raise DataError(f"{path}: {width}x{height} exceeds the 255 tile limit")

    tiles = bytearray()
    for y, row in enumerate(grid):
        padded = row.ljust(width, ".")     # ragged rows become open grass
        for x, ch in enumerate(padded):
            if ch not in TILE_CHARS:
                raise DataError(
                    f"{path}: unknown tile {ch!r} at ({x},{y}). "
                    f"Known: {' '.join(sorted(TILE_CHARS))}")
            tiles.append(TILE_CHARS[ch])

    for w in warps:
        if not (0 <= w[0] < width and 0 <= w[1] < height):
            raise DataError(f"{path}: warp at ({w[0]},{w[1]}) is outside the "
                            f"{width}x{height} grid")

    blob = struct.pack("<4B4x", width, height, 0, len(warps))
    blob += bytes(tiles)
    for w in warps:
        blob += struct.pack("<5B", w[0], w[1], w[2], w[3], w[4])

    expect = MAP_HEADER + width * height + len(warps) * WARP_STRIDE
    if len(blob) != expect:
        raise DataError(f"internal: map blob is {len(blob)}, expected {expect}")

    return meta.get("name", name), name, blob, width, height, len(warps)


def build_maps():
    mapdir = os.path.join(DATA, "maps")
    if not os.path.isdir(mapdir):
        return [], []
    out, summary = [], []
    for fn in sorted(os.listdir(mapdir)):
        if not fn.endswith(".map"):
            continue
        label, stem, blob, w, h, nw = build_map(os.path.join(mapdir, fn))
        out.append((stem, blob))
        summary.append((stem, w, h, nw))
    return out, summary


def write_header(species_consts, species_n, move_consts, move_n, maps):
    gen_dir = os.path.join(ROOT, "src", "gen")
    os.makedirs(gen_dir, exist_ok=True)
    path = os.path.join(gen_dir, "gamedata.h")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("/* Generated by tools/gen_data.py -- do not edit.\n"
                 " * Indices are into the packed tables, not national dex numbers;\n"
                 " * the dex number travels inside each species record. */\n"
                 "#ifndef GENERATED_GAMEDATA_H\n#define GENERATED_GAMEDATA_H\n\n")
        fh.write(f"#define SPECIES_COUNT {species_n}\n")
        fh.write(f"#define MOVE_COUNT    {move_n}\n\n")
        for name, idx, dex in species_consts:
            fh.write(f"#define {name:<24} {idx:<4} /* dex {dex} */\n")
        fh.write("\n")
        for name, idx, mid in move_consts:
            fh.write(f"#define {name:<24} {idx:<4} /* move {mid} */\n")
        fh.write("\n")
        fh.write(f"#define MAP_COUNT     {len(maps)}\n")
        for i, (mname, w, h, nwarp) in enumerate(maps):
            sym = "MAP_" + mname.upper().replace(" ", "_").replace("-", "_")
            fh.write(f"#define {sym:<24} {i:<4} /* {w}x{h}, {nwarp} warps */\n")
        fh.write("\n#endif\n")
    return path


def write_fallback_map(stem, blob):
    """Embed the first map as a C array.

    It costs half a kilobyte of program space and means the .8xp runs and is
    walkable before any appvar has been transferred -- which is exactly when
    you most want to know whether the build works."""
    gen_dir = os.path.join(ROOT, "src", "gen")
    os.makedirs(gen_dir, exist_ok=True)
    path = os.path.join(gen_dir, "map_fallback.h")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("/* Generated by tools/gen_data.py -- do not edit.\n"
                 " * Embedded copy of the first map so the program is playable\n"
                 " * before the map appvar is transferred to the calculator. */\n"
                 "#ifndef GENERATED_MAP_FALLBACK_H\n"
                 "#define GENERATED_MAP_FALLBACK_H\n\n"
                 "#include <stdint.h>\n\n")
        fh.write(f"#define FALLBACK_MAP_NAME \"{stem}\"\n")
        fh.write(f"#define FALLBACK_MAP_SIZE {len(blob)}\n\n")
        fh.write("static const uint8_t k_fallback_map[FALLBACK_MAP_SIZE] = {\n")
        for i in range(0, len(blob), 16):
            chunk = ", ".join(f"0x{b:02X}" for b in blob[i:i + 16])
            fh.write(f"    {chunk},\n")
        fh.write("};\n\n#endif\n")
    return path


def main():
    os.makedirs(OUT, exist_ok=True)
    try:
        species, sconsts, sn = build_species()
        moves, mconsts, mn = build_moves()
        maps, map_summary = build_maps()
    except DataError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1

    # Duplicate names would collide in the generated header.
    for label, consts in (("species", sconsts), ("move", mconsts)):
        seen = {}
        for name, idx, _ in consts:
            if name in seen:
                print(f"error: duplicate {label} name {name!r} at indices "
                      f"{seen[name]} and {idx}", file=sys.stderr)
                return 1
            seen[name] = idx

    with open(os.path.join(OUT, "species.bin"), "wb") as fh:
        fh.write(species)
    with open(os.path.join(OUT, "moves.bin"), "wb") as fh:
        fh.write(moves)
    for stem, blob in maps:
        with open(os.path.join(OUT, f"map_{stem}.bin"), "wb") as fh:
            fh.write(blob)
    if maps:
        write_fallback_map(maps[0][0], maps[0][1])
    header = write_header(sconsts, sn, mconsts, mn, map_summary)

    print(f"species.bin  {sn:4d} records  {len(species):6d} bytes")
    print(f"moves.bin    {mn:4d} records  {len(moves):6d} bytes")
    for (stem, w, h, nw), (_, blob) in zip(map_summary, maps):
        print(f"map_{stem}.bin  {w:3d}x{h:<3d}  {nw} warps  {len(blob):6d} bytes")
    print(f"gamedata.h   {os.path.relpath(header, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
