COMPILER = 80cc

include ../make.config

# The MZ-800 planes backend against ticks' Lua model of the machine
# (lib/ticks/memory/mz800.lua): IN ($E0) pages the video RAM in at $8000-$9FFF, IN
# ($E1) takes it out, and the write format register ($CC) chooses the plane. The
# model starts with the monitor ROM mapped, so mz800_test.lua maps RAM first.

# the program is at $2000 as the crt puts it: IN ($E0) also maps the character generator over $1000-$1FFF
CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include -pragma-define:CRT_ORG_CODE=0x2000
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
# (the 1 bit art backend, mz800_tile_*_1bpp.asm, exports the same names)
MZTILE = $(filter-out %_1bpp.asm,$(wildcard ../../../libsrc/target/mz800/tile/*.asm))

all: mz800.bin

mz800.bin: ../../framework/test.c main.c mock_mz800.asm $(ENGINE) $(MZTILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting MZ-800 tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua $(CURDIR)/mz800_test.lua -l 0x2000 -pc 0x2000 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *.ppm *~
