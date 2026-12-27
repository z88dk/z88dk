COMPILER = 80cc

include ../make.config

# The ZX bit_beep() leaves interrupts as it found them. The ROM's BEEPER is a mock.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
SRCS = ../../../libsrc/target/zx/classic/games/beeper.asm ../../../libsrc/target/zx/classic/games/bit_open_di.asm \
	../../../libsrc/target/zx/classic/games/bit_close_ei.asm ../../../libsrc/classic/games/bit_beep.asm

all: zx.bin

zx.bin: ../../framework/test.c main.c mock_zx.asm $(SRCS)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-I../../../libsrc -Ca-I../../../lib $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting ZX beeper test $(RESET)"
	@z88dk-ticks -w 30 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
