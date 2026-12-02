COMPILER = 80cc

include ../make.config

# The Pasopia 7 planes backend against ticks' Lua model of the machine
# (lib/ticks/memory/pasopia7.lua): port $3C bit 2 maps the video planes over
# $8000-$BFFF and the plane register ($0C) chooses the one a write goes to.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
P7TILE = $(wildcard ../../../libsrc/target/pasopia7/tile/*.asm)

all: pasopia7.bin

pasopia7.bin: ../../framework/test.c main.c mock_pasopia7.asm $(ENGINE) $(P7TILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-I../../../libsrc -Ca-I../../../lib $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting Pasopia 7 tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua $(CURDIR)/pasopia7_attr.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *.ppm *~
