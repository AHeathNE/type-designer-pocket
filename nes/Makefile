# Type Designer Deluxe: the NES version.
#   make -C nes        build/nes/type-designer-deluxe.nes (and the spike, build/nes/spike.nes)
GBDK  ?= ../vendor/gbdk
LCC   := $(GBDK)/bin/lcc
OUT   := ../build/nes
ROM   := $(OUT)/type-designer-deluxe.nes
SRC   := $(wildcard src/*.c) $(OUT)/fonts.c
HDR   := $(wildcard src/*.h) ../src/save.h
FONTS := ../fonts/pocket-sans.txt ../fonts/pocket-serif.txt ../fonts/classic-8x8.txt
NESFLAGS := -mmos6502:nes -Wm-yoA -Wl-j

all: $(ROM) $(OUT)/spike.nes

$(OUT)/fonts.c: $(FONTS) ../tools/font2c.py
	@mkdir -p $(OUT)
	python3 ../tools/font2c.py --bank=none $@ pocket_sans=../fonts/pocket-sans.txt pocket_serif=../fonts/pocket-serif.txt classic_8x8=../fonts/classic-8x8.txt

$(OUT)/type-designer-deluxe-raw.nes: $(SRC) $(HDR) $(GBDK)/.version
	@mkdir -p $(OUT)
	$(LCC) $(NESFLAGS) -Isrc -o $@ $(SRC)

$(OUT)/spike-raw.nes: spike/spike.c $(GBDK)/.version
	@mkdir -p $(OUT)
	$(LCC) $(NESFLAGS) -o $@ $<

# GBDK makes mapper 30 ROMs; mark them mapper 2 with battery RAM (see ../tools/nes_header.py)
$(OUT)/%.nes: $(OUT)/%-raw.nes ../tools/nes_header.py
	python3 ../tools/nes_header.py $< $@

$(GBDK)/.version:
	$(MAKE) -C .. vendor/gbdk/.version

.PHONY: all
