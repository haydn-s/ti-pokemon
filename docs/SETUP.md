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

## 2. CEmu emulator (strongly recommended)

Testing on hardware means a USB transfer every iteration. CEmu is far faster.

```bash
brew install --cask cemu
```

**CEmu needs a ROM image, and it has to come from your own calculator** — it is
not distributable and we can't bundle one. You dump it with CEmu's own wizard:

1. Open CEmu → it offers to create a ROM image.
2. It walks you through sending a small dumper program to your CE over USB
   (TI Connect CE or `tilp`) and reading the result back.

This is a one-time step, and it's the only part of setup that needs the physical
calculator in hand.

## 3. Building

```bash
make test     # host unit tests — no toolchain needed
make          # builds bin/POKEPLAT.8xp
make clean
```

## 4. Getting it onto the calculator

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
