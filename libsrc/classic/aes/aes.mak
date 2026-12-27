AES_AFILES := aes_xtime.asm aes128_setkey.asm aes128_encrypt.asm aes128_decrypt.asm

AES_OBJECTS := $(AES_AFILES:.asm=.o)

AES_OBJS := \
	$(addprefix classic/aes/obj/z80/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/ixiy/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/r2ka/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/r4k/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/z80n/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/z180/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/ez80_z80/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/kc160/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/8080/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/8085/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/vm1/,$(AES_OBJECTS)) \
	$(addprefix classic/aes/obj/gbz80/,$(AES_OBJECTS))

OBJS += $(AES_OBJS)
CLEAN += classic-aes-clean

$(eval $(call buildbit,classic/aes,z80,test))
$(eval $(call buildbit,classic/aes,ixiy,test,-Ca-IXIY,-IXIY))
$(eval $(call buildbit,classic/aes,8080,test,-clib=8080,-m8080))
$(eval $(call buildbit,classic/aes,8085,test,-clib=8085,-m8085))
$(eval $(call buildbit,classic/aes,vm1,test,-clib=vm1,-mvm1))
$(eval $(call buildbit,classic/aes,gbz80,test,-clib=gbz80,-mgbz80))
$(eval $(call buildbit,classic/aes,r2ka,test,-clib=rabbit,-mr2ka))
$(eval $(call buildbit,classic/aes,r4k,test,-clib=rabbit4k,-mr4k))
$(eval $(call buildbit,classic/aes,z80n,test,-clib=z80n,-mz80n))
$(eval $(call buildbit,classic/aes,z180,test,-clib=z180,-mz180))
$(eval $(call buildbit,classic/aes,ez80_z80,test,-clib=ez80_z80,-mez80_z80))
$(eval $(call buildbit,classic/aes,kc160,test,-clib=kc160,-mkc160))

classic-aes: $(AES_OBJS)

.PHONY: classic-aes classic-aes-clean

classic-aes-clean:
	$(RM) -fr classic/aes/obj
