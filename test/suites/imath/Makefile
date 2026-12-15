include ../make.config



SOURCES += $(wildcard *.c)
OBJECTS := $(SOURCES:.c=.o)
CFLAGS +=  -DNO_LOG_RUNNING -DNO_LOG_PASSED


test_8080.bin test_8085.bin test_vm1.bin test_gbz80.bin: CFLAGS += -DNO_ULTOA

all:	test.bin test_r2ka.bin test_8080.bin test_8085.bin test_vm1.bin test_gbz80.bin test_z180.bin test_ez80_z80.bin test_r4k.bin test_r6k.bin test_kc160.bin test_z80n.bin



test.bin: $(SOURCES)
	$(compile)
	$(runtest)

test_z80n.bin: $(SOURCES)
	$(compile_z80n)
	$(runtest_z80n)

test_r2ka.bin: $(SOURCES)
	$(compile_r2ka)
	$(runtest_r2ka)

test_r4k.bin: $(SOURCES)
	$(compile_r4k)
	$(runtest_r4k)

test_r6k.bin: $(SOURCES)
	$(compile_r6k)
	$(runtest_r6k)

test_z180.bin: $(SOURCES)
	$(compile_z180)
	$(runtest_z180)

test_8080.bin: $(SOURCES)
	$(compile_8080)
	$(runtest_8080)

test_8085.bin: $(SOURCES)
	$(compile_8085)
	$(runtest_8085)

test_vm1.bin: $(SOURCES)
	$(compile_vm1)
	$(runtest_vm1)

test_gbz80.bin: $(SOURCES)
	$(compile_gbz80)
	$(runtest_gbz80)

test_ez80_z80.bin: $(SOURCES)
	$(compile_ez80_z80)
	$(runtest_ez80_z80)

test_kc160.bin: $(SOURCES)
	$(compile_kc160)
	$(runtest_kc160)


clean:
	rm -f test*.bin *.map $(OBJECTS) zcc_opt.def *~
