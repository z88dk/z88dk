# Classic CRC. One object per entry so the linker pulls one preamble.
#
# The register core is asm_<fn>.asm. Each public entry is its own file
# in the CPU directory: <name>.asm is the smallc caller-cleanup
# preamble and <name>_callee.asm is the smallc callee. Classic SDCC
# uses those entries. _name is a second label on the same preamble,
# and ___name is the classic clang alias. There is no right-to-left
# object. math32 ships the two compilers as separate libraries. A
# classic crt0 library holds one object per entry.

CRC_OBJECTS := \
	asm_crc16_ccitt_update.o \
	asm_crc32_update.o \
	asm_crc8_update.o \
	crc16_ccitt.o \
	crc16_ccitt_callee.o \
	crc16_ccitt_update.o \
	crc16_ccitt_update_callee.o \
	crc32.o \
	crc32_callee.o \
	crc32_update.o \
	crc32_update_callee.o \
	crc8.o \
	crc8_callee.o \
	crc8_update.o \
	crc8_update_callee.o

CRC_CPUS := z80 ixiy r2ka r4k z80n z180 ez80_z80 kc160 8080 8085 vm1 gbz80

CRC_OBJS := $(foreach cpu,$(CRC_CPUS),$(addprefix classic/crc/obj/$(cpu)/,$(CRC_OBJECTS)))

OBJS += $(CRC_OBJS)
CLEAN += classic-crc-clean

# $(1) object cpu, $(2) assembler flags, $(3) source directory.
# Defined before buildbit. Equal stems would otherwise assemble
# classic/crc/%.asm, and these sources live in the CPU directory.
define crc_cpu_rule
classic/crc/obj/$(1)/%.o: classic/crc/$(3)/%.asm | classic/crc/obj/$(1)
	$$(Q)mkdir -p $$(dir $$@)
	$$(Q)$$(ASSEMBLER) $(2) -I$$(Z88DK_LIB) -Iclassic/crc -D__CLASSIC $$(AFLAGS) -o=$$@ $$<
endef

$(eval $(call crc_cpu_rule,z80,,z80))
$(eval $(call crc_cpu_rule,ixiy,-IXIY,z80))
$(eval $(call crc_cpu_rule,r2ka,-mr2ka,z80))
$(eval $(call crc_cpu_rule,r4k,-mr4k,z80))
$(eval $(call crc_cpu_rule,z80n,-mz80n,z80))
$(eval $(call crc_cpu_rule,z180,-mz180,z80))
$(eval $(call crc_cpu_rule,ez80_z80,-mez80_z80,z80))
$(eval $(call crc_cpu_rule,kc160,-mkc160,z80))
$(eval $(call crc_cpu_rule,8080,-m8080,8080))
$(eval $(call crc_cpu_rule,8085,-m8085,8085))
$(eval $(call crc_cpu_rule,vm1,-mvm1,vm1))
$(eval $(call crc_cpu_rule,gbz80,-mgbz80,gbz80))

$(eval $(call buildbit,classic/crc,z80,test))
$(eval $(call buildbit,classic/crc,ixiy,test,-Ca-IXIY,-IXIY))
$(eval $(call buildbit,classic/crc,r2ka,test,-clib=rabbit,-mr2ka))
$(eval $(call buildbit,classic/crc,r4k,test,-clib=rabbit4k,-mr4k))
$(eval $(call buildbit,classic/crc,z80n,test,-clib=z80n,-mz80n))
$(eval $(call buildbit,classic/crc,z180,test,-clib=z180,-mz180))
$(eval $(call buildbit,classic/crc,ez80_z80,test,-clib=ez80_z80,-mez80_z80))
$(eval $(call buildbit,classic/crc,kc160,test,-clib=kc160,-mkc160))
$(eval $(call buildbit,classic/crc,8080,test,-clib=8080,-m8080))
$(eval $(call buildbit,classic/crc,8085,test,-clib=8085,-m8085))
$(eval $(call buildbit,classic/crc,vm1,test,-clib=vm1,-mvm1))
$(eval $(call buildbit,classic/crc,gbz80,test,-clib=gbz80,-mgbz80))

classic-crc: $(CRC_OBJS)

.PHONY: classic-crc classic-crc-clean

classic-crc-clean:
	$(RM) -fr classic/crc/obj
