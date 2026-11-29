COMPILER = 80cc

include ../make.config

# The native backends against a flat 64K (no -b msx: this needs RAM up at
# SCREEN_BASE). zx.bin is the ZX Spectrum build (screen at 0x4000); sam.bin
# the SAM one (screen at 0x8000, modes chosen by __zx_screenmode).

CFLAGS += -DNO_LOG_RUNNING -DNO_LOG_PASSED -I../../../include
# the target's tile_backend_select replaces the generic one, as it does in a library link
ENGINE = $(filter-out %/tile_backend_select.asm,$(wildcard ../../../libsrc/classic/tile/*.asm))
ZXTILE = $(wildcard ../../../libsrc/target/zx/classic/tile/*.asm)
SAMTILE = $(wildcard ../../../libsrc/target/sam/tile/*.asm)
COMMON = ../../framework/test.c main.c mock_native.asm $(ENGINE)
TMSTILE = $(wildcard ../../../libsrc/classic/video/tms9918/tile/*.asm)

all: zx.bin sam.bin tms.bin

zx.bin: $(COMMON) $(ZXTILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-DFORzx $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting ZX native tile test $(RESET)"
	@z88dk-ticks -w 30 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

sam.bin: $(COMMON) $(ZXTILE) $(SAMTILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -DFORsam -Ca-DFORsam $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting SAM native tile test $(RESET)"
	@z88dk-ticks -w 30 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

# the backend's vdp.inc comes from mock_vdp, whose VDPOUT stores into the VRAM array
tms.bin: ../../framework/test.c main_tms.c mock_tms.asm $(ENGINE) $(TMSTILE)
	zcc +test -vn -compiler=$(COMPILER) -I$(FRAMEWORK_DIR) $(CFLAGS) -Ca-Imock_vdp $^ -o $@ -m
	@echo "$(GREEN)" `date +%H:%M:%S` " Starting TMS9918 tile test $(RESET)"
	@z88dk-ticks -w 30 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

clean:
	rm -f *.bin *.map *.lis *.o zcc_opt.def *~
