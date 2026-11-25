# Super Type Designer: the NES version (working title). For now, the feasibility spike only.
#   make -C nes        build/nes/spike.nes
GBDK  ?= ../vendor/gbdk
LCC   := $(GBDK)/bin/lcc
OUT   := ../build/nes

all: $(OUT)/spike.nes

$(OUT)/spike-raw.nes: spike/spike.c $(GBDK)/.version
	@mkdir -p $(OUT)
	$(LCC) -mmos6502:nes -Wm-yoA -Wl-j -o $@ $<

# GBDK makes a mapper 30 ROM; mark it mapper 2 with battery RAM (see ../tools/nes_header.py)
$(OUT)/spike.nes: $(OUT)/spike-raw.nes ../tools/nes_header.py
	python3 ../tools/nes_header.py $< $@

$(GBDK)/.version:
	$(MAKE) -C .. vendor/gbdk/.version

.PHONY: all
