COMPILER = 80cc

include ../make.config

# The X1 console's clear, against ticks' Lua model of the machine (lib/ticks/memory/x1.lua).

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
SRCS = ../../../libsrc/target/x1/stdio/generic_console_cls.asm

all: x1.bin

x1.bin: ../../framework/test.c main.c mock_x1.asm $(SRCS)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-I../../../libsrc -Ca-I../../../lib $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting X1 console test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua x1.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *~
