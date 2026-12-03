COMPILER = 80cc

include ../make.config

# The X1 backend against ticks' Lua model of the machine (lib/ticks/memory/x1.lua):
# three planes of graphics RAM behind the I/O ports.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the backend choice is the mock's, as a target's tile_backend_select is in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
X1TILE = $(wildcard ../../../libsrc/target/x1/tile/*.asm)

all: x1.bin

x1.bin: ../../framework/test.c main.c mock_x1.asm $(ENGINE) $(X1TILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting X1 tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua x1.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
