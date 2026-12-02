COMPILER = 80cc

include ../make.config

# The PC-8001mkII backend against ticks' Lua model of the machine
# (lib/ticks/memory/pc8001.lua): port $5C pages the plane over $8000-$BFFF, $5F gives
# the RAM back. The test's own stack would be inside that window, so the suite is run
# on a stack below it (mock_pc8001.asm).

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the backend choice is the mock's, as a target's tile_backend_select is in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
PC8001TILE = $(wildcard ../../../libsrc/target/pc8001/tile/*.asm)

all: pc8001.bin

pc8001.bin: ../../framework/test.c main.c mock_pc8001.asm $(ENGINE) $(PC8001TILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting PC-8001mkII tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua pc8001.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
