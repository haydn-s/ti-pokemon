# ti-pokemon

A Pokémon Platinum demake for the TI-84 Plus CE, in C.

## What this is

Platinum's ROM is about 40× larger than the CE's entire flash chip, and it
assumes two screens and a 3D camera. A port is not possible. What *is* possible
is a faithful demake, because the part of Platinum that matters most — the
battle system — is pure integer arithmetic that ports exactly.

So the approach is: reproduce the **systems** to the letter, reinterpret the
**presentation**.

- Gen IV damage formula, with its exact truncation order
- Gen III+ stat calculation, natures, IVs and EVs
- All six EXP growth curves
- The 17-type Gen IV type chart (Steel still resists Ghost and Dark; no Fairy)
- Top-down 16×16 tile overworld on one screen

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the memory budget that
drives the design, and [docs/ROADMAP.md](docs/ROADMAP.md) for what's next.

## Current state

**M0 complete, M1 mostly there.** The engine core is verified, and the program
builds for the calculator — but has not yet *run* on one.

```
294 assertions passing across 3 host test suites
bin/POKEPLAT.8xp — 4,841 bytes (zx7, from 12,260 uncompressed)
```

| Module | State |
|---|---|
| Battle math, stats, EXP, types | done, tested |
| Map format, collision, warps | done, tested |
| Overworld movement, camera | done, tested |
| Data pipeline (CSV/ASCII maps → appvars) | done, tested |
| Renderer, input, appvar loading | **builds clean**, never executed |
| Battle screen, menus, save | not started (M2/M3) |

The honest gap: nothing has run on hardware or in an emulator yet. The
overworld *has* been rendered frame by frame through a host implementation of
graphx (`make preview`), which proves the tile art, palette, camera and sprite
placement — but not graphx itself. Running it needs either a USB transfer to
the calculator or a ROM dump for CEmu; see [docs/SETUP.md](docs/SETUP.md).

Measured against the real limits: code is 11% of the 64 KB program ceiling,
globals are 6% of the 60,690-byte bss+heap window.

## Getting started

The test suite needs nothing but `clang`:

```bash
make test
```

You can also render the overworld to images without a calculator or emulator
in the loop — useful for checking tile art and camera behaviour:

```bash
make preview        # writes build/preview/contact.png
```

Building the actual `.8xp` needs the CE toolchain — see
[docs/SETUP.md](docs/SETUP.md) for the install, which is a download and one
`PATH` line. Then:

```bash
make
```

## How it's laid out

```
src/core/   Portable C: battle math, stats, EXP, types, RNG. Host-testable.
src/game/   Map and overworld logic. Also CE-free, also host-testable.
src/plat/   The only CE-specific code: graphx, keypadc, fileioc.
tools/      CSV and ASCII-art map sources, plus the packer.
tests/      Host test suites and stub CE headers.
```

The split is the most important structural decision in the project: iterating
on battle math through an emulator is miserably slow, so everything that *can*
be tested on a laptop is kept free of calculator headers and tested there. The
calculator only ever runs logic that already passed.

## Editing game data

Data is authored as text and packed into fixed-stride binaries that the
calculator reads **directly out of flash**, never copying into its 61 KB of
RAM.

- `tools/data/species.csv` — base stats, types, growth curves
- `tools/data/moves.csv` — power, accuracy, PP, priority
- `tools/data/maps/*.map` — ASCII art, one character per tile

Maps really are just drawings:

```
################
#..............#
#...HHHH...,,,,#
#...HDHH...,,,,#
#...PP.........#
################
```

Then `make data` repacks everything and regenerates the id constants in
`src/gen/gamedata.h`.

## Assets and copyright

Game mechanics — formulas, the type chart, stat math — aren't copyrightable,
and reimplementing an engine is well-trodden ground. Nintendo's *expression*
is theirs: sprites, music, map layouts, script text.

This repo therefore contains original art and from-scratch data, and the asset
pipeline keeps them swappable. Tiles and the player sprite are currently
generated procedurally in code, which is why the first milestone needs no art
at all.
