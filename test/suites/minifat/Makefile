include ../make.config

# One image per binary. The five CPU runs may overlap under -j.
# TMPDIR defaults to /tmp. IDEIMG is the prefix; the target is appended
# so the five CPUs do not share a file.

TMPDIR ?= /tmp
IDEIMG ?= $(TMPDIR)/minifat-ide-$(COMPILER)

SRC = test_minifat.c ide_ticks.asm bss_ram.asm redteam_wipe.asm
GPTINC = ../../../libsrc/classic/minifat/gpt.inc

# The four shared-walker cores include ../gpt.inc from fat_mount.asm. It is
# a prerequisite of their test binaries, so a gpt.inc edit forces a rebuild.
# The gbz80 core keeps its own GPT block and does not list it.
SRCZ = $(SRC) $(GPTINC) $(wildcard ../../../libsrc/classic/minifat/z80/*.asm)
SRC85 = $(SRC) $(GPTINC) $(wildcard ../../../libsrc/classic/minifat/8085/*.asm)
SRC80 = $(SRC) $(GPTINC) $(wildcard ../../../libsrc/classic/minifat/8080/*.asm)
SRCGB = $(SRC) $(wildcard ../../../libsrc/classic/minifat/gbz80/*.asm)
SRCVM = $(SRC) $(GPTINC) $(wildcard ../../../libsrc/classic/minifat/vm1/*.asm)

all: minifat.bin minifat85.bin minifat80.bin minifatgb.bin minifatvm.bin

# $^ is the source list, so gpt.inc rides along as a prerequisite for the
# rebuild check. These local compile overrides filter non-sources out of the
# zcc line. The shared ../make.config rules pass $^ unchanged.
define compile
	zcc +test -vn $(1) $(CFLAGS) $(filter-out %.inc,$^) -o $@ $(2) -m
endef

define compile_8085
	zcc +test -vn -clib=8085 $(1) $(CFLAGS) $(filter-out %.inc,$^) -o $@ $(2) -m
endef

define compile_8080
	zcc +test -vn -clib=8080 $(1) $(CFLAGS) $(filter-out %.inc,$^) -o $@ $(2) -m
endef

define compile_gbz80
	zcc +test -vn -clib=gbz80 $(1) $(CFLAGS) $(filter-out %.inc,$^) -o $@ $(2) -m
endef

define compile_vm1
	zcc +test -vn -clib=vm1 $(1) $(CFLAGS) $(filter-out %.inc,$^) -o $@ $(2) -m
endef

define run_ide
	dd if=/dev/zero of=$(IDEIMG)-$@ bs=512 count=48 status=none
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting test $(RESET)"
	@$(MACHINE) -b msx $(1) -ide0 $(IDEIMG)-$@ $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"
endef

minifat.bin: $(SRCZ)
	$(call compile,-Ca-I../../../libsrc/classic/minifat/z80 -DMINIFAT_API=1,)
	$(call run_ide,-mz80)

minifat85.bin: $(SRC85)
	$(call compile_8085,-Ca-I../../../libsrc/classic/minifat/8085 -DMINIFAT_API=1)
	$(call run_ide,-m8085)

minifat80.bin: $(SRC80)
	$(call compile_8080,-Ca-I../../../libsrc/classic/minifat/8080 -DMINIFAT_API=1)
	$(call run_ide,-m8080)

minifatgb.bin: $(SRCGB)
	$(call compile_gbz80,-Ca-I../../../libsrc/classic/minifat/gbz80 -DMINIFAT_API=1)
	$(call run_ide,-mgbz80)

minifatvm.bin: $(SRCVM)
	$(call compile_vm1,-Ca-I../../../libsrc/classic/minifat/vm1 -DMINIFAT_API=1)
	$(call run_ide,-mvm1)

clean:
	rm -f minifat.bin minifat85.bin minifat80.bin minifatgb.bin minifatvm.bin \
		*.map zcc_opt.def *~
