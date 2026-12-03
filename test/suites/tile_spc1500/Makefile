COMPILER = 80cc

include ../make.config

# The SPC-1500 backend (the same planes behind the ports as the X1) against ticks' Lua model of the machine (lib/ticks/memory/x1.lua):
# three planes of graphics RAM behind the I/O ports.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -DSPC1500 -Ca-DSPC1500 -I../../../include
# the backend choice is the mock's, as a target's tile_backend_select is in a library link
ENGINE = $(filter-out %/tile_backend_select.asm %/tile_rowmul.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
SPCTILE = $(wildcard ../../../libsrc/target/spc1500/tile/*.asm)

all: spc1500.bin

spc1500.bin: ../../framework/test.c ../tile_x1/main.c ../tile_x1/mock_x1.asm $(ENGINE) $(SPCTILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting SPC-1500 tile test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua x1.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
