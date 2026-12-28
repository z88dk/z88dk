# Classic AES. One object per entry, same split as classic/crc.
#
# Each round helper is its own file in the CPU directory and is called
# through EXTERN. <name>.asm is the smallc caller-cleanup preamble and
# <name>_callee.asm is the smallc callee. Classic SDCC uses those
# entries. _name is a second label on the same preamble, and ___name
# is the classic clang alias. There is no right-to-left object.
#
# The _tab objects are the same body assembled with -DAES_TAB, so the
# substitution calls asm_aes_sbox_tab or asm_aes_invsbox_tab. A program
# links one of the two modules.

AES_OBJECTS = \
	asm_aes_addkey.o \
	asm_aes_gf_inv.o \
	asm_aes_gf_mul.o \
	asm_aes_invmix.o \
	asm_aes_invsbox.o \
	asm_aes_invshift.o \
	asm_aes_invsub.o \
	asm_aes_mix.o \
	asm_aes_mixcol.o \
	asm_aes_sbox.o \
	asm_aes_shiftrows.o \
	asm_aes_subbytes.o \
	asm_aes_xtime.o \
	asm_aes128_decrypt.o \
	asm_aes128_encrypt.o \
	asm_aes128_setkey.o \
	asm_aes256_decrypt.o \
	asm_aes256_encrypt.o \
	asm_aes256_setkey.o \
	aes128_decrypt.o \
	aes128_decrypt_callee.o \
	aes128_encrypt.o \
	aes128_encrypt_callee.o \
	aes128_setkey.o \
	aes128_setkey_callee.o \
	aes256_decrypt.o \
	aes256_decrypt_callee.o \
	aes256_encrypt.o \
	aes256_encrypt_callee.o \
	aes256_setkey.o \
	aes256_setkey_callee.o \
	aes_init_sbox.o \
	aes_init_invsbox.o \
	asm_aes_sbox_tab.o \
	asm_aes_invsbox_tab.o \
	$(AES_TAB_OBJECTS)

# out-stem=src-stem. One body, two modules.
AES_TAB_PAIRS := \
	asm_aes_subbytes_tab=asm_aes_subbytes \
	asm_aes_invsub_tab=asm_aes_invsub \
	asm_aes128_decrypt_tab=asm_aes128_decrypt \
	asm_aes128_encrypt_tab=asm_aes128_encrypt \
	asm_aes128_setkey_tab=asm_aes128_setkey \
	asm_aes256_decrypt_tab=asm_aes256_decrypt \
	asm_aes256_encrypt_tab=asm_aes256_encrypt \
	asm_aes256_setkey_tab=asm_aes256_setkey \
	aes128_decrypt_tab=aes128_decrypt \
	aes128_decrypt_tab_callee=aes128_decrypt_callee \
	aes128_encrypt_tab=aes128_encrypt \
	aes128_encrypt_tab_callee=aes128_encrypt_callee \
	aes128_setkey_tab=aes128_setkey \
	aes128_setkey_tab_callee=aes128_setkey_callee \
	aes256_decrypt_tab=aes256_decrypt \
	aes256_decrypt_tab_callee=aes256_decrypt_callee \
	aes256_encrypt_tab=aes256_encrypt \
	aes256_encrypt_tab_callee=aes256_encrypt_callee \
	aes256_setkey_tab=aes256_setkey \
	aes256_setkey_tab_callee=aes256_setkey_callee

AES_TAB_OBJECTS := $(foreach pair,$(AES_TAB_PAIRS),$(word 1,$(subst =, ,$(pair))).o)

AES_CPUS := z80 ixiy r2ka r4k z80n z180 ez80_z80 kc160 8080 8085 vm1 gbz80

AES_OBJS := $(foreach cpu,$(AES_CPUS),$(addprefix classic/aes/obj/$(cpu)/,$(AES_OBJECTS)))

OBJS += $(AES_OBJS)
CLEAN += classic-aes-clean

# $(1) object cpu, $(2) assembler flags, $(3) source directory.
# Defined before buildbit. Equal stems would otherwise assemble
# classic/aes/%.asm, and these sources live in the CPU directory.
define aes_cpu_rule
classic/aes/obj/$(1)/%.o: classic/aes/$(3)/%.asm | classic/aes/obj/$(1)
	$$(Q)mkdir -p $$(dir $$@)
	$$(Q)$$(ASSEMBLER) $(2) -I$$(Z88DK_LIB) -Iclassic/aes -D__CLASSIC $$(AFLAGS) -o=$$@ $$<
endef

# $(1) cpu, $(2) flags, $(3) source directory, $(4) output stem, $(5) source stem.
define aes_tab_rule
classic/aes/obj/$(1)/$(4).o: classic/aes/$(3)/$(5).asm | classic/aes/obj/$(1)
	$$(Q)mkdir -p $$(dir $$@)
	$$(Q)$$(ASSEMBLER) $(2) -I$$(Z88DK_LIB) -Iclassic/aes -D__CLASSIC -DAES_TAB $$(AFLAGS) -o=$$@ $$<
endef

define aes_cpu_tabs
$(foreach pair,$(AES_TAB_PAIRS),$(eval $(call aes_tab_rule,$(1),$(2),$(3),$(word 1,$(subst =, ,$(pair))),$(word 2,$(subst =, ,$(pair))))))
endef

$(eval $(call aes_cpu_rule,z80,,z80))
$(eval $(call aes_cpu_rule,ixiy,-IXIY,z80))
$(eval $(call aes_cpu_rule,r2ka,-mr2ka,z80))
$(eval $(call aes_cpu_rule,r4k,-mr4k,z80))
$(eval $(call aes_cpu_rule,z80n,-mz80n,z80))
$(eval $(call aes_cpu_rule,z180,-mz180,z80))
$(eval $(call aes_cpu_rule,ez80_z80,-mez80_z80,z80))
$(eval $(call aes_cpu_rule,kc160,-mkc160,z80))
$(eval $(call aes_cpu_rule,8080,-m8080,8080))
$(eval $(call aes_cpu_rule,8085,-m8085,8085))
$(eval $(call aes_cpu_rule,vm1,-mvm1,vm1))
$(eval $(call aes_cpu_rule,gbz80,-mgbz80,gbz80))
$(eval $(call aes_cpu_tabs,z80,,z80))
$(eval $(call aes_cpu_tabs,ixiy,-IXIY,z80))
$(eval $(call aes_cpu_tabs,r2ka,-mr2ka,z80))
$(eval $(call aes_cpu_tabs,r4k,-mr4k,z80))
$(eval $(call aes_cpu_tabs,z80n,-mz80n,z80))
$(eval $(call aes_cpu_tabs,z180,-mz180,z80))
$(eval $(call aes_cpu_tabs,ez80_z80,-mez80_z80,z80))
$(eval $(call aes_cpu_tabs,kc160,-mkc160,z80))
$(eval $(call aes_cpu_tabs,8080,-m8080,8080))
$(eval $(call aes_cpu_tabs,8085,-m8085,8085))
$(eval $(call aes_cpu_tabs,vm1,-mvm1,vm1))
$(eval $(call aes_cpu_tabs,gbz80,-mgbz80,gbz80))

$(eval $(call buildbit,classic/aes,z80,test))
$(eval $(call buildbit,classic/aes,ixiy,test,-Ca-IXIY,-IXIY))
$(eval $(call buildbit,classic/aes,r2ka,test,-clib=rabbit,-mr2ka))
$(eval $(call buildbit,classic/aes,r4k,test,-clib=rabbit4k,-mr4k))
$(eval $(call buildbit,classic/aes,z80n,test,-clib=z80n,-mz80n))
$(eval $(call buildbit,classic/aes,z180,test,-clib=z180,-mz180))
$(eval $(call buildbit,classic/aes,ez80_z80,test,-clib=ez80_z80,-mez80_z80))
$(eval $(call buildbit,classic/aes,kc160,test,-clib=kc160,-mkc160))
$(eval $(call buildbit,classic/aes,8080,test,-clib=8080,-m8080))
$(eval $(call buildbit,classic/aes,8085,test,-clib=8085,-m8085))
$(eval $(call buildbit,classic/aes,vm1,test,-clib=vm1,-mvm1))
$(eval $(call buildbit,classic/aes,gbz80,test,-clib=gbz80,-mgbz80))

classic-aes: $(AES_OBJS)

.PHONY: classic-aes classic-aes-clean

classic-aes-clean:
	$(RM) -fr classic/aes/obj
