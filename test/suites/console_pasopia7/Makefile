COMPILER = 80cc

include ../make.config

# The Pasopia 7 console's graphics mode (mode 2: fine graph, wide), run on ticks'
# Lua model of the machine (lib/ticks/memory/pasopia7.lua): the video planes
# mapped over $8000-$BFFF by port $3C, the plane register at $0C.

CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
CONSOLE = ../../../libsrc/target/pasopia7/stdio/generic_console.asm \
	../../../libsrc/target/pasopia7/stdio/generic_console_ioctl.asm \
	../../../libsrc/target/pasopia7/stdio/printc_MODE2.asm \
	../../../libsrc/target/pasopia7/stdio/conio_map_colour.asm

all: pasopia7.bin

pasopia7.bin: ../../framework/test.c main.c mock_pasopia7.asm $(CONSOLE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-I../../../libsrc -Ca-I../../../lib $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting Pasopia 7 console test $(RESET)"
	@z88dk-ticks -w 30 -b lua -lua pasopia7.lua $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *.txt *.ppm *~
