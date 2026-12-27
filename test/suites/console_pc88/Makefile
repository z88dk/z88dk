COMPILER = 80cc

include ../make.config

# The PC-8801 console's mode change keeps ix, with the ROM and without it.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
SRCS = ../../../libsrc/target/pc88/stdio/generic_console_ioctl.asm

all: pc88.bin

pc88.bin: ../../framework/test.c main.c mock_pc88.asm $(SRCS)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-I../../../libsrc -Ca-I../../../lib $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting PC-8801 console test $(RESET)"
	@z88dk-ticks -w 30 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
