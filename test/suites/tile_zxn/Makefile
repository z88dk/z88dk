COMPILER = 80cc

include ../make.config

# The ZX Next tilemap backend against a flat 64K with next registers (nextreg.lua).
# The layout (the registers $6B, $6E, $6F) is read from them, so the tests move the
# tile map and the tile definitions where the test program is not.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the ZX target's tile_backend_select is the one that picks, as in a library link
ENGINE = $(filter-out %/tile_backend_select.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
ZXTILE = $(wildcard ../../../libsrc/target/zx/classic/tile/*.asm)
ZXNTILE = $(wildcard ../../../libsrc/target/zxn/classic/tile/*.asm)

all: zxn.bin

zxn.bin: ../../framework/test.c main.c mock_zxn.asm $(ENGINE) $(ZXTILE) $(ZXNTILE)
	zcc +test -vn -clib=z80n -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-DFORzxn $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting ZX Next tilemap test $(RESET)"
	@z88dk-ticks -w 30 -mz80n -b lua -lua $(CURDIR)/nextreg.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *~
