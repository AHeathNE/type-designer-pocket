# Super Type Designer: the SNES version.
#   make -C snes       build/snes/spike.sfc (the S0 spike) and build/snes/liblakesnes.so (the test emulator)
#
# PVSnesLib's own rules (vendor/pvsneslib/devkitsnes/snes_rules) build next to the sources; these do the same
# steps into build/snes: 816-tcc (C to 65816 assembly), 816-opt (peephole optimiser), constify (moves const
# data to ROM), wla-65816 (assemble), wlalink (link with the library's crt0, libc, libm and libtcc).
PVSNESLIB ?= ../vendor/pvsneslib
DEVKIT    := $(PVSNESLIB)/devkitsnes
CC816     := $(DEVKIT)/bin/816-tcc
AS816     := $(DEVKIT)/bin/wla-65816
LD816     := $(DEVKIT)/bin/wlalink
OPT816    := $(DEVKIT)/tools/816-opt
CONSTIFY  := $(DEVKIT)/tools/constify
LIBDIR    := $(PVSNESLIB)/pvsneslib/lib/LoROM_SlowROM
OUT       := ../build/snes
CFLAGS816 := -I$(PVSNESLIB)/pvsneslib/include -I$(DEVKIT)/include -Wall

all: $(OUT)/spike.sfc $(OUT)/liblakesnes.so

# The cartridge header. LoROM, SlowROM; type $02 = ROM + RAM + battery; SRAM size $05 = 1 KB << 5 = 32 KB;
# ROM size $08 = 256 KB (8 banks of 32 KB); country $01 = USA (NTSC).
$(OUT)/spike/hdr.asm: $(DEVKIT)/include/hdr.asm.in Makefile $(PVSNESLIB)/.version
	@mkdir -p $(@D)
	sed -e 's/@HIROMDEF@//' -e 's/@FASTROMDEF@//' -e 's/@ROMTITLE@/SUPER TYPE DESIGNER/' \
	    -e 's/@CARTRIDGETYPE@/02/' -e 's/@ROMSIZE@/08/' -e 's/@SRAMSIZE@/05/' -e 's/@COUNTRY@/01/' \
	    -e 's/@LICENSEECODE@/00/' -e 's/@VERSION@/00/' -e 's/@ROMBANKS@/8/' -e 's/@ROMBANKSIZE@/8000/' \
	    -e 's/@ROMMODE@/LOROM/' -e 's/@ROMSPEED@/SLOWROM/' $< > $@

# C -> .ps (816-tcc) -> .asp (816-opt) -> .asm (constify) -> .obj (wla-65816)
$(OUT)/spike/%.asm: spike/%.c $(PVSNESLIB)/.version
	@mkdir -p $(@D)
	$(CC816) $(CFLAGS816) -c $< -o $(OUT)/spike/$*.ps
	$(OPT816) -i $(OUT)/spike/$*.ps -o $(OUT)/spike/$*.asp
	$(CONSTIFY) $< $(OUT)/spike/$*.asp $@

# (run in the build folder: the compiler's output does `.include "hdr.asm"`)
$(OUT)/spike/%.obj: $(OUT)/spike/%.asm $(OUT)/spike/hdr.asm
	cd $(@D) && $(abspath $(AS816)) -d -s -x -o $(@F) $(<F)

SPIKE_OBJS := $(OUT)/spike/hdr.obj $(OUT)/spike/spike.obj

# -s writes spike.sym beside the ROM: the tests find the spike's variables there
$(OUT)/spike.sfc: $(SPIKE_OBJS)
	@echo "[objects]" > $(OUT)/spike/linkfile
	@for o in $(SPIKE_OBJS); do echo $$o >> $(OUT)/spike/linkfile; done
	@for o in $(LIBDIR)/*.obj; do echo $$o >> $(OUT)/spike/linkfile; done
	$(LD816) -d -s -A -c -L $(LIBDIR) $(OUT)/spike/linkfile $@

# LakeSnes (lakesnes/, MIT): the emulator the tests drive through ctypes (tests/lakesnes.py)
LAKE_SRC := $(wildcard lakesnes/*.c)
LAKE_HDR := $(wildcard lakesnes/*.h)
$(OUT)/liblakesnes.so: $(LAKE_SRC) $(LAKE_HDR)
	@mkdir -p $(OUT)
	gcc -O2 -fPIC -shared -DLAKESNES_QUIET -o $@ $(LAKE_SRC)

$(PVSNESLIB)/.version: ../tools/get-pvsneslib.sh
	../tools/get-pvsneslib.sh
	@touch $@

.PHONY: all
.SECONDARY:
