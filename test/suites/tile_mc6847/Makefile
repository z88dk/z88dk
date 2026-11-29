COMPILER = 80cc

include ../make.config

# The MC6847 hires (256 x 192, 1bpp) backend, built once for each machine whose
# hardware details it takes from classic/video/mc6847/mc6847.inc. A small Lua
# model (mc6847.lua) gives them a flat 64K, the MC-1000's video RAM switch
# (port $80) and the SPC-1000's video in I/O space.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
TILE = $(wildcard ../../../libsrc/classic/video/mc6847/tile/*.asm)
COMMON = ../../framework/test.c main.c mock_mc6847.asm $(ENGINE) $(TILE)
ASMFLAGS = -Ca-I../../../libsrc -Ca-I../../../lib

TARGETS = phc25 mc1000 sv8000 pc6001 spc1000
all: $(addsuffix .bin,$(TARGETS))

define variant
$(1).bin: $(COMMON)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $(ASMFLAGS) -DFOR$(1) -Ca-DFOR$(1) $$^ -o $$@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting MC6847 tile test: $(1) $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua $(CURDIR)/$(if $(filter spc1000,$(1)),mc6847_io,mc6847).lua $$@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"
endef
$(foreach t,$(TARGETS),$(eval $(call variant,$(t))))

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *~
