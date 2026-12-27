include ../make.config

SOURCES += $(wildcard *.c)
OBJECTS := $(SOURCES:.c=.o)
CFLAGS += -DNO_LOG_RUNNING -DNO_LOG_PASSED

all: test.bin test_z180.bin test_8080.bin test_8085.bin test_vm1.bin test_gbz80.bin test_sdcc.bin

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

# zsdcc against the classic crt0. The headers mark the entries __smallc,
# so this build calls the same preambles as sccz80.
test_sdcc.bin: $(SOURCES)
	zcc +test -vn -I$(FRAMEWORK_DIR) -compiler=sdcc -DNO_LOG_RUNNING -DNO_LOG_PASSED $^ -o $@ -m
	$(runtest)

clean:
	rm -f test*.bin *.map $(OBJECTS) zcc_opt.def *~
