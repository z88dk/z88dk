# The tile engine is built and tested with 80cc. A command-line COMPILER= still wins.
COMPILER = 80cc

include ../make.config

SOURCES += $(wildcard *.c)
SOURCES += $(wildcard *.asm)
LIBTILE = $(wildcard ../../../libsrc/classic/tile/*.asm)
CFLAGS += -DMAX_TESTS=80 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include

# Z80 family only for now; 8080/8085/gbz80 need a port of the asm
all:	test.bin test_z180.bin test_z80n.bin test_ez80_z80.bin

test.bin: $(SOURCES) $(LIBTILE)
	$(compile)
	$(runtest)

test_z180.bin: $(SOURCES) $(LIBTILE)
	$(compile_z180)
	$(runtest_z180)

test_z80n.bin: $(SOURCES) $(LIBTILE)
	$(compile_z80n)
	$(runtest_z80n)

test_ez80_z80.bin: $(SOURCES) $(LIBTILE)
	$(compile_ez80_z80)
	$(runtest_ez80_z80)

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *~
