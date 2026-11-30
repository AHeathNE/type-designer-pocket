# Type Designer Deluxe: the NES version.
#   make -C nes        build/nes/type-designer-deluxe.nes (and the spike, build/nes/spike.nes)
GBDK  ?= ../vendor/gbdk
LCC   := $(GBDK)/bin/lcc
OUT   := ../build/nes
OBJ   := $(OUT)/obj
ROM   := $(OUT)/type-designer-deluxe.nes
HDR   := $(wildcard src/*.h) ../src/save.h ../src/from.h
FONTS := ../fonts/pocket-sans.txt ../fonts/pocket-serif.txt ../fonts/classic-8x8.txt
# Banks (see README.md, "Banks"): the fixed bank at $C000 holds main.c, ui.c, nsave.c and sound.c; switchable
# bank 0 at $8000 the template fonts and the editor, bank 1 the other screens (`#pragma bank N`, BANKED entry
# points). Only one switchable bank is mapped at a time: the fonts are read through ui.c's template_rows().
NESFLAGS := -mmos6502:nes -Wm-yoA -Wl-j
# Memory: SDCC keeps its temporaries ("spills") in the 6502's zero page, 224 bytes of which GBDK uses about 40.
# Those of the fixed bank and the editor stay there (they're fast); the bank-1 screens' go in ordinary RAM
# (--no-zp-spill), as there isn't room in the zero page for everyone's. nes_header.py checks both still fit.
ZP_SRC   := main ui nsave sound editor
RAM_SRC  := title slots twop duo
OBJS     := $(addprefix $(OBJ)/,$(addsuffix .o,$(ZP_SRC) $(RAM_SRC) fonts))

all: $(ROM) $(OUT)/spike.nes

$(OUT)/fonts.c: $(FONTS) ../tools/font2c.py
	@mkdir -p $(OUT)
	python3 ../tools/font2c.py --bank=0 $@ pocket_sans=../fonts/pocket-sans.txt pocket_serif=../fonts/pocket-serif.txt classic_8x8=../fonts/classic-8x8.txt

$(addprefix $(OBJ)/,$(addsuffix .o,$(ZP_SRC))): $(OBJ)/%.o: src/%.c $(HDR) $(GBDK)/.version
	@mkdir -p $(OBJ)
	$(LCC) $(NESFLAGS) -Isrc -c -o $@ $<

$(addprefix $(OBJ)/,$(addsuffix .o,$(RAM_SRC))): $(OBJ)/%.o: src/%.c $(HDR) $(GBDK)/.version
	@mkdir -p $(OBJ)
	$(LCC) $(NESFLAGS) -Wf--no-zp-spill -Isrc -c -o $@ $<

$(OBJ)/fonts.o: $(OUT)/fonts.c $(GBDK)/.version
	@mkdir -p $(OBJ)
	$(LCC) $(NESFLAGS) -c -o $@ $<

$(OUT)/type-designer-deluxe-raw.nes: $(OBJS)
	$(LCC) $(NESFLAGS) -o $@ $(OBJS)

$(OUT)/spike-raw.nes: spike/spike.c $(GBDK)/.version
	@mkdir -p $(OUT)
	$(LCC) $(NESFLAGS) -o $@ $<

# GBDK makes mapper 30 ROMs; mark them mapper 2 with battery RAM (see ../tools/nes_header.py)
$(OUT)/%.nes: $(OUT)/%-raw.nes ../tools/nes_header.py
	python3 ../tools/nes_header.py $< $@

$(GBDK)/.version:
	$(MAKE) -C .. vendor/gbdk/.version

.PHONY: all
