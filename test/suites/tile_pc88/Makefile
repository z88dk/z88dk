COMPILER = 80cc

include ../make.config

# The PC-8801 planes backend against ticks' Lua model of the machine
# (lib/ticks/memory/pc88.lua): ports $5C-$5E page a plane over $C000-$FFFF, $5F
# gives the RAM back. The test's own stack would be inside that window, so the
# suite is run on a stack below it (mock_pc88.asm).

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
PC88TILE = $(wildcard ../../../libsrc/target/pc88/tile/*.asm)

all: pc88.bin

pc88.bin: ../../framework/test.c main.c mock_pc88.asm $(ENGINE) $(PC88TILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting PC-8801 tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua pc88.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
