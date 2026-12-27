include ../make.config

SOURCES += $(wildcard *.c)
OBJECTS := $(SOURCES:.c=.o)
CFLAGS += -DNO_LOG_RUNNING -DNO_LOG_PASSED

all: test.bin test_z180.bin test_8080.bin test_8085.bin test_vm1.bin test_gbz80.bin

test.bin: $(SOURCES)
	$(compile)
	$(runtest)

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

clean:
	rm -f test*.bin *.map $(OBJECTS) zcc_opt.def *~
