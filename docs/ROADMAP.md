# Roadmap

Ordered so that something is *playable* as early as possible, and so the
riskiest unknowns (memory ceiling, sprite budget) get hit early rather than
after months of content work.

## M0 — Foundation ✅
- [x] Project layout, dual build (CE target + host tests)
- [x] Gen IV type chart, 17 types
- [x] Stat calculation (Gen III+ formula, natures, IVs, EVs)
- [x] All six EXP growth curves
- [x] Gen IV damage formula with exact truncation order
- [x] Host unit tests pinning the above to known values

## M1 — Walk around
- [x] Tilemap renderer + scrolling camera
- [x] Player movement, 4-way, grid-locked with smooth interpolation
- [x] Collision from map attribute layer
- [x] **Measure actual RAM/flash headroom** — done from the linker map, and it
      corrected a wrong assumption: bss+heap is a fixed 60,690-byte window,
      not the ~150 KB first assumed. See ARCHITECTURE.md.
- [x] Builds for the target: `bin/POKEPLAT.8xp`, 4,841 bytes
- [x] Host render preview (`make preview`) — frames verified by eye, which
      caught trees rendering as separated lollipops (a solid border looked
      walkable) and grass dither forming diagonal stripes across the screen
- [ ] **Run it for real** — needs a ROM dump for CEmu, or a USB transfer
- [ ] Warps actually move between maps (detected now, but not acted on)
- [ ] Multiple maps loaded from appvars rather than one

## M2 — First battle
- [ ] Battle screen layout + HP bars
- [ ] Turn loop: move select → order → damage → faint
- [ ] Wild encounters from per-map encounter tables
- [ ] EXP gain, level up, stat recalc
- [ ] Status conditions (slp/psn/par/brn/frz) + volatile (confusion, flinch)

## M3 — A game
- [ ] Party menu, bag, item use
- [ ] Capture mechanics (Gen IV catch rate formula)
- [ ] Save/load to appvar
- [ ] Trainer battles + AI
- [ ] Dialogue + script engine (events, flags, NPC movement)

## M4 — Sinnoh, incrementally
- [ ] Asset pipeline at scale: zx0-compressed sprite packs
- [ ] Twinleaf → Sandgem → Jubilife vertical slice
- [ ] Gym 1 (Roark), badge flags, HM gating
- [ ] Then route by route

## M5 — Depth
- [ ] PC boxes (paged from flash)
- [ ] Evolution, held items, abilities
- [ ] Day/night via the RTC the CE actually has
- [ ] Full 493-species dex data

## Deliberately out of scope
Audio (the CE has no sound hardware beyond the link port), online trading,
wi-fi, Pokétch, 3D anything, the Distortion World's geometry gimmick.
