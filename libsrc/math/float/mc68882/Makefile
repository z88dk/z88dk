# Copyright (c) 2026 John Scherer
# SPDX-License-Identifier: MIT

include ../../../Make.config

SOURCES = $(wildcard asm/*.asm) $(wildcard c/sccz80/*.asm) $(wildcard stdlib/*.asm) asm/mc68882.inc mc68882.lst

LIBS = $(addprefix $(OUTPUT_DIRECTORY)/, mc68882.lib mc68882_ixiy.lib mc68882_z180.lib)

all: $(LIBS)

$(OUTPUT_DIRECTORY)/mc68882.lib: $(SOURCES) | dirs
	$(Q)$(ASSEMBLER) -d -Iasm -O=obj/z80/x/x/x -mz80 -D__CLASSIC @mc68882.lst
	TYPE=z80 $(LIBLINKER) -mz80 -x$(OUTPUT_DIRECTORY)/mc68882 @objects.lst

$(OUTPUT_DIRECTORY)/mc68882_ixiy.lib: $(SOURCES) | dirs
	$(Q)$(ASSEMBLER) -d -Iasm -O=obj/ixiy/x/x/x -IXIY -mz80 -D__CLASSIC @mc68882.lst
	TYPE=ixiy $(LIBLINKER) -IXIY -mz80 -x$(OUTPUT_DIRECTORY)/mc68882_ixiy @objects.lst

$(OUTPUT_DIRECTORY)/mc68882_z180.lib: $(SOURCES) | dirs
	$(Q)$(ASSEMBLER) -d -Iasm -O=obj/z180/x/x/x -mz180 -D__CLASSIC @mc68882.lst
	TYPE=z180 $(LIBLINKER) -mz180 -x$(OUTPUT_DIRECTORY)/mc68882_z180 @objects.lst

dirs:
	$(Q)mkdir -p obj/z80 obj/ixiy obj/z180

clean:
	$(RM) -r obj $(LIBS)

.PHONY: all dirs clean
