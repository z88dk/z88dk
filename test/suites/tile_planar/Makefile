COMPILER = 80cc

include ../make.config

# The Multi 8 planes backend against ticks' Lua model of the machine
# (lib/ticks/memory/multi8.lua): port $2A really selects planes over $8000-$BFFF,
# so the test draws, then pages each plane in and reads the window back.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
M8TILE = $(wildcard ../../../libsrc/target/multi8/tile/*.asm)

all: multi8.bin

multi8.bin: ../../framework/test.c main.c mock_multi8.asm $(ENGINE) $(M8TILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting Multi 8 tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua multi8.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
