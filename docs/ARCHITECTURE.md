# Architecture

## The hardware we're targeting

| | TI-84 Plus CE | Nintendo DS (Platinum's host) |
|---|---|---|
| CPU | eZ80 @ 48 MHz, 8-bit ALU, 24-bit addressing | 2× ARM (67 MHz + 33 MHz) |
| RAM | 256 KB total, ~150 KB usable | 4 MB |
| Storage | 3 MB user archive (flash) | ~128 MB ROM |
| Display | one 320×240 LCD | two 256×192 screens, 3D hardware |
| Math | no FPU, no hardware multiply/divide beyond 8-bit | hardware div/sqrt, 3D GPU |

Platinum's ROM is roughly **40× larger than our entire flash chip**, and it assumes
two screens plus a 3D camera. So this is not a port and cannot be one.

## What we're actually building

A **demake**: an original top-down engine that reproduces Platinum's *systems*
faithfully, with original art and from-scratch data.

The good news is that the part of Platinum that actually matters — the battle
system — is pure integer arithmetic. It ports *perfectly*. The Gen IV damage
formula, stat calculation, EXP curves, type chart, turn ordering, status effects
and AI are all exactly expressible on an eZ80, and we implement them to the
letter rather than approximating.

What gets reinterpreted instead of reproduced:
- **Overworld**: top-down 16×16 tiles, four-way movement. Not Platinum's 3D camera.
- **One screen**: battle HUD and menus are laid out for a single 320×240 panel.
- **Scope**: the engine is general, but content ships route by route (see ROADMAP).

## Memory budget

This is the constraint that drives everything, so here are the real numbers.

The CE's address space:

```
0xD00000 ─ 0xD1A880   OS statics & system use      (~106 KB, not ours)
0xD1A881 ─ 0xD3FFFF   userMem: code + data + heap  ( 150 KB, ALL we get)
0xD40000 ─ 0xD65800   VRAM                         ( 153,600 bytes)
```

Two useful consequences:

**1. Double buffering is free.** VRAM is 153,600 bytes and one 8bpp 320×240
framebuffer is exactly 76,800 bytes. Two fit precisely, so `gfx_SetDrawBuffer()`
/ `gfx_SwapDraw()` cost us *zero* user RAM. We render flicker-free without paying
for it.

**2. We have ~150 KB for everything else**, and a single `.8xp` is copied into
that space whole, which caps the executable near 64 KB. A Pokémon game's *data*
is far bigger than 64 KB, which forces the central design decision:

> **All game data lives in archived appvars and is read directly out of flash,
> never copied into RAM.**

Archived appvars are memory-mapped — `ti_GetDataPtr()` on an archived variable
returns a pointer straight into flash that we can read like any array. Species
stats, movesets, learnsets, type chart, map data, text and sprites are all
indexed in place. RAM then only holds live game state:

| Item | Size |
|---|---|
| Party (6 × 64 B) | 384 B |
| Battle state (2 active + volatile) | ~512 B |
| Current map chunk + collision | ~4 KB |
| Loaded sprite cache | ~16 KB |
| Flags / progression bitfield | ~512 B |
| Text + menu scratch | ~2 KB |
| **Live state total** | **~24 KB** |

That leaves comfortable headroom under 150 KB. The PC boxes (18 × 30 = 540
Pokémon) are deliberately *not* in RAM — at 64 B each they'd be 34 KB — they
live in a save appvar and are paged in a box at a time.

## Sprite budget

493 species × 2 faces (front/back) × 48×48 @ 8bpp = **2.27 MB** uncompressed
against 3 MB of flash. That technically fits but leaves nothing for maps or the
OS's own needs. The pipeline therefore compresses with `zx0` (supported by
`convbin`), which on indexed pixel art typically lands near 45%, bringing the
full dex to roughly **1 MB**. Workable — but we prove the pipeline on a small
set first and scale up (see ROADMAP).

## Code layout

The single most important structural decision: **the game logic is portable C
that compiles and tests on your Mac.** Only I/O is calculator-specific.

```
src/
  core/     Pure, portable, no CE headers. Host-testable.
            rng, typechart, species/move tables, stat math,
            EXP curves, damage formula, battle state machine.
  plat/     CE-specific I/O: render, input, save, appvar access.
  game/     Glue: overworld, map streaming, textbox, menus.
  main.c    Top-level state machine.
tools/      Python: human-editable CSV/JSON -> packed binary appvars.
tests/      Host-compiled unit tests for everything in core/.
```

Why this matters: iterating on battle math through an emulator is miserably
slow. With `core/` host-testable, we verify the damage formula against known
Gen IV values in milliseconds, and the calculator only ever runs code that
already passed. `make test` runs on the Mac with no toolchain at all.

## Data pipeline

Game data is authored as CSV/JSON in `tools/data/`, and `tools/gen_data.py`
packs it into fixed-stride binary appvars. Fixed stride means lookup on-device
is `base + index * stride` — no parsing, no search, no RAM cost.

```
tools/data/species.csv ──┐
tools/data/moves.csv ────┼─> gen_data.py ─> build/*.bin ─> convbin ─> *.8xv
tools/data/maps/*.json ──┘
```

So the data stays diffable and editable in a text editor, while the calculator
gets an O(1) indexed binary blob.

## On assets and copyright

The mechanics we're reimplementing — damage formulas, the type chart, stat math
— are not copyrightable, and reimplementing a game engine is well-trodden
ground. Nintendo's *expression* is a different matter: sprites, music, map
layouts and script text are theirs.

So this repo holds original art and from-scratch data, and the asset pipeline
keeps them swappable. That keeps the project clean if it's ever shared, which
ripped-ROM assets would not.
