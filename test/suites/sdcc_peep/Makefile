include ../make.config

# zsdcc only: these are -SO3 peephole rules in lib/sdcc/sdcc_peeph.3 and
# sdcc_peeph_cs.3, so the suite ignores COMPILER and builds with zsdcc.

SOURCES += $(wildcard *.c)
CFLAGS = -I$(FRAMEWORK_DIR) -compiler=sdcc -SO3 -DNO_LOG_RUNNING -DNO_LOG_PASSED

# Some CI builds (cygwin) have no zsdcc. Skip there rather than fail.
ZSDCC := $(shell command -v z88dk-zsdcc$(EXESUFFIX) 2>/dev/null)

ifeq ($(ZSDCC),)
all:
	@echo "$(MAGENTA)sdcc_peep: z88dk-zsdcc not found, skipping$(RESET)"
else
all: test.bin test_cs.bin
endif

test.bin: $(SOURCES)
	$(compile)
	$(runtest)

test_cs.bin: $(SOURCES)
	$(call compile,--opt-code-size)
	$(runtest)

clean:
	rm -f test*.bin *.map zcc_opt.def *~
