COMPILER = 80cc

include ../make.config

# The Aquarius+ tilemap backend against a Lua model of its video RAM (aqplus.lua):
# page 20 is mapped into the bank at $8000 here, as the console's own page-in
# routines (linked, not mocked) would map it into $C000, which is where the test
# program's stack is.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
AQPTILE = $(wildcard ../../../libsrc/target/aquarius/tile/*.asm)
PAGING = ../../../libsrc/target/aquarius/stdio/get_video_base.asm

all: aqplus.bin

aqplus.bin: ../../framework/test.c main.c mock_aqplus.asm $(ENGINE) $(AQPTILE) $(PAGING)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting Aquarius+ tilemap test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua $(CURDIR)/aqplus.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *~
