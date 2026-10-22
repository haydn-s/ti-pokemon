# Setup

You need two things for the calculator target, and *neither* is needed to run
the test suite — `make test` works on a bare Mac.

## 1. CE C toolchain (required to build the .8xp)

Latest is **v15.0** (2026-05-02). Your Mac is Apple silicon, so you want the
`arm` build.

```bash
curl -L -o ~/Downloads/CEdev-macOS-arm.dmg \
  https://github.com/CE-Programming/toolchain/releases/download/v15.0/CEdev-macOS-arm.dmg
hdiutil attach -nobrowse ~/Downloads/CEdev-macOS-arm.dmg
cp -R "/Volumes/CE Programming Toolchain/CEdev" ~/CEdev
hdiutil detach "/Volumes/CE Programming Toolchain"
echo 'export PATH="$HOME/CEdev/bin:$PATH"' >> ~/.zshrc
```

Note the volume mounts as `CE Programming Toolchain`, not `CEdev` — the space
matters, hence the quotes.

Then open a new shell and check:

```bash
ez80-clang --version && cedev-config --version
```

Installed here already: v15.0, `ez80-clang` reporting clang 19.1.0 targeting
ez80. No Gatekeeper trouble — the binaries carry no quarantine attribute.

Install path must contain **no spaces** — `~/CEdev` is the conventional choice.

### Known macOS gotcha

Older toolchain bundles shipped an `fasmg` that fails with *"not enough memory
to complete the assembly"* on recent macOS, because of how it allocates memory.
v15.0 should be clear of this, but if you hit it, that error is the cause — the
fix is a rebuilt `fasmg` binary in `~/CEdev/bin`, not anything in this repo.

## 2. Can your calculator even run this?

**Check this before anything else.** It gates the whole project, not just the
emulator, because the same restriction that blocks a ROM dumper blocks
`POKEPLAT.8xp`.

On the calculator: `[2nd]` `[+]` → `1: About`. Read the OS version.

| OS version | What you need |
|---|---|
| 5.4 or earlier | Nothing. `Asm(` works; you're fine. |
| 5.5 – 5.8.4 | [arTIfiCE](https://yvantt.github.io/arTIfiCE/) v2 |
| 5.8.5 | arTIfiCE v3.0 (Sep 2026) |

TI removed assembly program support starting at OS 5.5.1 (5.5.5 on US models).
arTIfiCE restores it. **Do not update the OS** — there is no way back without
a downgrade, and each update has historically broken the current jailbreak for
a while.

If you loaded third-party programs years ago and haven't updated since, you
are almost certainly on 5.4 or earlier and none of this applies.

## 3. CEmu emulator (strongly recommended)

Testing on hardware means a USB transfer every iteration. CEmu is far faster.

```bash
brew install --cask cemu          # the TI emulator, not the Wii U one
brew install --cask ti-connect-ce # needed to move files to the calculator
```

**CEmu needs a ROM image, and it has to come from your own calculator** — it
is not distributable and we can't bundle one.

### Dumping the ROM

1. **Free up calculator memory first.** `[2nd]` `[+]` → `2: Mem Management`.
   The dumper writes several AppVars, and if there isn't room for all of them
   the resulting ROM is silently incomplete — a known cause of ROMs that
   "work" but misbehave. Archive or delete anything large first.
2. In CEmu: **Calculator → ROM setup wizard → Create a ROM image from your
   calculator**. It saves a dumper program.
3. Send that dumper to the calculator with TI Connect CE.
4. Run it on the calculator. On OS 5.4 and earlier that's `[prgm]` → the
   program name, or via `Asm(`. With arTIfiCE, launch AsmHook2 once from the
   Apps menu first — after that assembly programs run straight from `[prgm]`.
5. Send the AppVars it produced back to your Mac.
6. Point CEmu at them; it assembles the `.rom`.

This is one-time — CEmu remembers the image afterwards.

## 4. Building

```bash
make test     # host unit tests — no toolchain needed
make          # builds bin/POKEPLAT.8xp
make clean
```

## 5. Getting it onto the calculator

The program needs the **C libraries** (`clibs.8xg`) on the calculator once —
ship it alongside the first transfer. It's in `~/CEdev/examples/` after install,
or from the toolchain release page.

Transfer `bin/POKEPLAT.8xp`, `clibs.8xg`, and the generated `.8xv` data appvars
with TI Connect CE, then run from the calculator with:

```
[prgm] → Asm( → POKEPLAT
```

On OS 5.5+ you may need `Asm(` from the catalog. Newer OS versions removed
assembly program support entirely — if the program refuses to run, check your OS
version, as this is the usual cause and may require downgrading the OS.
