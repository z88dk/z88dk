CRC_AFILES := crc32_update.asm crc16_ccitt.asm crc8.asm

CRC_OBJECTS := $(CRC_AFILES:.asm=.o)

CRC_OBJS := \
	$(addprefix classic/crc/obj/z80/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/ixiy/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/r2ka/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/r4k/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/z80n/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/z180/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/ez80_z80/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/kc160/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/8080/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/8085/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/vm1/,$(CRC_OBJECTS)) \
	$(addprefix classic/crc/obj/gbz80/,$(CRC_OBJECTS))

OBJS += $(CRC_OBJS)
CLEAN += classic-crc-clean

# CPU directories win over classic/crc/%.asm when the stem length ties.
# These rules have to be expanded before buildbit's generic pattern.
# z80-family objects assemble classic/crc/z80.
define crc_z80_rule
classic/crc/obj/$(1)/%.o: classic/crc/z80/%.asm | classic/crc/obj/$(1)
	$$(Q)$$(ASSEMBLER) $(2) -I$$(Z88DK_LIB) -Iclassic/crc -D__CLASSIC $$(AFLAGS) -o=$$@ $$<
endef

$(eval $(call crc_z80_rule,z80,))
$(eval $(call crc_z80_rule,ixiy,-IXIY))
$(eval $(call crc_z80_rule,r2ka,-mr2ka))
$(eval $(call crc_z80_rule,r4k,-mr4k))
$(eval $(call crc_z80_rule,z80n,-mz80n))
$(eval $(call crc_z80_rule,z180,-mz180))
$(eval $(call crc_z80_rule,ez80_z80,-mez80_z80))
$(eval $(call crc_z80_rule,kc160,-mkc160))

classic/crc/obj/8080/%.o: classic/crc/8080/%.asm | classic/crc/obj/8080
	$(Q)$(ASSEMBLER) -m8080 -I$(Z88DK_LIB) -Iclassic/crc -D__CLASSIC $(AFLAGS) -o=$@ $<

classic/crc/obj/8085/%.o: classic/crc/8085/%.asm | classic/crc/obj/8085
	$(Q)$(ASSEMBLER) -m8085 -I$(Z88DK_LIB) -Iclassic/crc -D__CLASSIC $(AFLAGS) -o=$@ $<

classic/crc/obj/vm1/%.o: classic/crc/vm1/%.asm | classic/crc/obj/vm1
	$(Q)$(ASSEMBLER) -mvm1 -I$(Z88DK_LIB) -Iclassic/crc -D__CLASSIC $(AFLAGS) -o=$@ $<

classic/crc/obj/gbz80/%.o: classic/crc/gbz80/%.asm | classic/crc/obj/gbz80
	$(Q)$(ASSEMBLER) -mgbz80 -I$(Z88DK_LIB) -Iclassic/crc -D__CLASSIC $(AFLAGS) -o=$@ $<

$(eval $(call buildbit,classic/crc,z80,test))
$(eval $(call buildbit,classic/crc,ixiy,test,-Ca-IXIY,-IXIY))
$(eval $(call buildbit,classic/crc,8080,test,-clib=8080,-m8080))
$(eval $(call buildbit,classic/crc,8085,test,-clib=8085,-m8085))
$(eval $(call buildbit,classic/crc,vm1,test,-clib=vm1,-mvm1))
$(eval $(call buildbit,classic/crc,gbz80,test,-clib=gbz80,-mgbz80))
$(eval $(call buildbit,classic/crc,r2ka,test,-clib=rabbit,-mr2ka))
$(eval $(call buildbit,classic/crc,r4k,test,-clib=rabbit4k,-mr4k))
$(eval $(call buildbit,classic/crc,z80n,test,-clib=z80n,-mz80n))
$(eval $(call buildbit,classic/crc,z180,test,-clib=z180,-mz180))
$(eval $(call buildbit,classic/crc,ez80_z80,test,-clib=ez80_z80,-mez80_z80))
$(eval $(call buildbit,classic/crc,kc160,test,-clib=kc160,-mkc160))

classic-crc: $(CRC_OBJS)

.PHONY: classic-crc classic-crc-clean

classic-crc-clean:
	$(RM) -fr classic/crc/obj
