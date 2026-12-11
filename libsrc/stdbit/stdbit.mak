STDBIT_GLOBS := "stdbit/c/sccz80/*.asm" "stdbit/z80/*.asm"
STDBIT_GLOBS_ex := stdbit/c/sccz80/*.asm stdbit/z80/*.asm

STDBIT_TARGETS := stdbit/obj/newlib-z80-stdbit \
		stdbit/obj/newlib-z80n-stdbit \
		stdbit/obj/newlib-r2ka-stdbit \
		stdbit/obj/newlib-ixiy-stdbit \
		stdbit/obj/newlib-8080-stdbit \
		stdbit/obj/newlib-8085-stdbit \
		stdbit/obj/newlib-vm1-stdbit \
		stdbit/obj/newlib-gbz80-stdbit \
		stdbit/obj/newlib-z180-stdbit \
		stdbit/obj/newlib-r4k-stdbit \
		stdbit/obj/newlib-kc160-stdbit \
		stdbit/obj/newlib-ez80_z80-stdbit 
		

OBJS += $(STDBIT_TARGETS)
CLEAN += stdbit-clean

$(eval $(call buildnew,stdbit,z80,-mz80,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,r2ka,-mr2ka,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,r4k,-mr4k,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,z80n,-mz80n,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,ixiy,-mz80 -IXIY,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,8080,-m8080,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,8085,-m8085,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,vm1,-mvm1,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,gbz80,-mgbz80,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,z180,-mz180,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,ez80_z80,-mez80_z80,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))
$(eval $(call buildnew,stdbit,kc160,-mkc160,$(STDBIT_GLOBS),$(STDBIT_GLOBS_ex)))

stdbit: $(STDBIT_TARGETS)

.PHONY: stdbit stdbit-clean


stdbit-clean:
	$(RM) -fr stdbit/obj
