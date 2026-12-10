# Z80-family only: the asm is not yet ported to 8080/8085/gbz80/vm1/Rabbit
tile_CFILES := $(notdir $(wildcard classic/tile/*.c))
tile_AFILES := $(notdir $(wildcard classic/tile/*.asm))

tile_OBJECTS := $(tile_CFILES:.c=.o) $(tile_AFILES:.asm=.o)

tile_OBJS := $(addprefix classic/tile/obj/z80/, $(tile_OBJECTS)) \
	$(addprefix classic/tile/obj/ixiy/,$(tile_OBJECTS)) \
	$(addprefix classic/tile/obj/z80n/,$(tile_OBJECTS)) \
	$(addprefix classic/tile/obj/ez80_z80/,$(tile_OBJECTS)) \
	$(addprefix classic/tile/obj/z180/,$(tile_OBJECTS)) \
	$(addprefix classic/tile/obj/kc160/,$(tile_OBJECTS))

OBJS += $(tile_OBJS)
CLEAN += classic-tile-clean

$(eval $(call buildbit,classic/tile,z80,test))
$(eval $(call buildbit,classic/tile,ixiy,test,-Ca-IXIY,-IXIY))
$(eval $(call buildbit,classic/tile,z80n,test,-clib=z80n,-mz80n))
$(eval $(call buildbit,classic/tile,z180,test,-clib=z180,-mz180))
$(eval $(call buildbit,classic/tile,ez80_z80,test,-clib=ez80_z80,-mez80_z80))
$(eval $(call buildbit,classic/tile,kc160,test,-clib=kc160,-mkc160))

classic-tile: $(tile_OBJS)

.PHONY: classic-tile classic-tile-clean

classic-tile-clean:
	$(RM) -fr classic/tile/obj classic/tile/*.o
