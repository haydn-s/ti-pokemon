# ti-pokemon
#
#   make test     host unit tests -- needs only clang, no CE toolchain
#   make syntax   compile the calculator sources against stub headers
#   make data     regenerate packed data from tools/data/
#   make          data + the .8xp (needs the CE toolchain; see docs/SETUP.md)
#   make clean

CC_HOST    ?= clang
HOST_FLAGS  = -std=c99 -Wall -Wextra -O1
BUILD       = build

CORE_SRC = src/core/rng.c src/core/typechart.c src/core/pokemon.c src/core/battle.c
GAME_SRC = src/game/map.c src/game/overworld.c
CE_SRC   = src/main.c src/plat/render.c src/plat/palette.c src/plat/input.c \
           src/plat/assets.c $(GAME_SRC) $(CORE_SRC)

# On-calculator appvar names. Eight characters max, uppercase.
APPVAR_MAP     = PKMTWIN
APPVAR_SPECIES = PKMSPEC
APPVAR_MOVES   = PKMMOVE

PREVIEW_SRC = tests/render_preview.c tests/hostgfx/gfx_host.c \
              src/plat/render.c src/plat/palette.c $(GAME_SRC)

.PHONY: all ce data appvars test syntax preview clean check-toolchain

all: data ce appvars

data:
	@python3 tools/gen_data.py

ce: check-toolchain data
	@$(MAKE) --no-print-directory -f makefile.ce

check-toolchain:
	@command -v ez80-clang >/dev/null 2>&1 || { \
	  printf 'error: CE toolchain not found (ez80-clang is not on PATH).\n'; \
	  printf '       See docs/SETUP.md. "make test" and "make syntax" work without it.\n'; \
	  exit 1; }

# Packs the generated binaries into archived appvars for transfer. Archived is
# the point: the program reads them in place from flash rather than spending
# any of its 61 KB of bss+heap on them.
appvars: check-toolchain data
	@mkdir -p bin
	@convbin -l 1 -j bin -k 8xv -r -n $(APPVAR_MAP) \
	    -i build/data/map_twinleaf.bin -o bin/$(APPVAR_MAP).8xv
	@convbin -l 1 -j bin -k 8xv -r -n $(APPVAR_SPECIES) \
	    -i build/data/species.bin -o bin/$(APPVAR_SPECIES).8xv
	@convbin -l 1 -j bin -k 8xv -r -n $(APPVAR_MOVES) \
	    -i build/data/moves.bin -o bin/$(APPVAR_MOVES).8xv
	@printf 'appvars:\n'
	@ls -l bin/*.8xv | awk '{ printf "  %-28s %6s bytes\n", $$9, $$5 }'

test: data
	@mkdir -p $(BUILD)
	@$(CC_HOST) $(HOST_FLAGS) -Isrc/core -o $(BUILD)/test_core \
	    tests/test_core.c $(CORE_SRC)
	@$(CC_HOST) $(HOST_FLAGS) -Isrc/core -o $(BUILD)/test_data \
	    tests/test_data.c $(CORE_SRC)
	@$(CC_HOST) $(HOST_FLAGS) -Isrc/core -Isrc/game -o $(BUILD)/test_map \
	    tests/test_map.c $(CORE_SRC) $(GAME_SRC)
	@./$(BUILD)/test_core
	@./$(BUILD)/test_data
	@./$(BUILD)/test_map

# Catches ordinary C mistakes in the calculator-only sources without the
# toolchain installed. It does NOT validate the graphx/keypadc/fileioc APIs --
# the stubs are our best understanding of them, so a real build is still the
# authority on that.
syntax: data
	@$(CC_HOST) -std=c99 -Wall -Wextra -Wno-unused-parameter -fsyntax-only \
	    -include tests/stubs/ce_compat.h -Itests/stubs -Isrc $(CE_SRC)
	@echo "syntax OK (stub headers -- a real build still needs the toolchain)"

# Renders real frames through src/plat/render.c against a host implementation
# of graphx, so the overworld can be looked at without a calculator or an
# emulator. It proves our tile art, palette, camera and sprite placement --
# not graphx itself, which only running on-device can confirm.
preview: data
	@mkdir -p $(BUILD)/preview
	@$(CC_HOST) -std=c99 -Wall -Wextra -O1 -include tests/stubs/ce_compat.h \
	    -Itests/stubs -Itests -Isrc -Isrc/plat -Isrc/game -Isrc/core \
	    -o $(BUILD)/render_preview $(PREVIEW_SRC) 2>&1 \
	    | grep -v 'reducing alignment' || true
	@./$(BUILD)/render_preview
	@python3 tools/ppm_contact.py

clean:
	rm -rf $(BUILD) src/gen bin obj
