

all: binaries 

include ../../support/multitarget_build/Makefile

# Hello world 
WORLD_TARGETS = abc80 abc800 ace adam alphatp2 alphatro altair8800 aquarius aqplus bee c128 c7420 coleco bit90 cpc cpm dai \
	eg2000 enterprise fp1100 g800 gal gamegear gl  gl4000 gl6000  \
	hector hectorhr hemc hgmc homelab homelab2 kc kramermc lambda laser500 lviv lynx m5 m100 mc1000 micro8085 mikro80 \
	map1010 msx msx2_rom mtx multi8 myvision mz mz2500 nascom nc newbrain ondra osca oz p2000 pacman pasopia7 pc6001 pc8001 \
	pencil2 phc25 pk8000 pps primo pv1000  \
	pv2000 rcmx000 rx78 sam sam_basic sam_highram sam_allram  sc3000 smc777 sms sol20 sos spc1000 special srr \
	super80 super80_vduem svi svi_rom svi_rom318 test ti82 ti83 ti85 ti86 ti83p \
	trs80 ts2068 vector06c vector06c_disk vg5k vz x07 x1 z1013 z9001 z88 zx zx80 zx81 zxn

WORLD_TARGETS += cpm_px8 cpm_px4 cpm_einstein cpm_einstein256 cpm_attache cpm_osborne1 cpm_kaypro83 cpm_kaypro84 \
	cpm_mz2500 cpm_microbee cpm_qc10 cpm_nascom cpm_tiki100 cpm_svi cpm_dmv cpm_adam \
	cpm_smc777 cpm_rc700 cpm_fp1100 cpm_x1 cpm_lynx cpm_bic cpm_excali64 cpm_vector06c \
	cpm_zxplus3 cpm_bondwell cpm_bondwell2 cpm_8080 cpm_corvette cpm_nabu cpm_x820 cpm_v1050

LDFLAGS_world = -lndos -pragma-define:CLIB_OPT_PRINTF=0x00000001
LDFLAGS_sam_basic_world = -pragma-redirect:fputc_cons=fputc_cons_native


OUTPUT_BINS += $(foreach target, $(WORLD_TARGETS),  build/$(target)/world.bin )
$(eval $(call build_app, $(WORLD_TARGETS), world.bin, world.c) )

# Hello world using conio features

CONIO_TARGETS = abc80 ace adam alphatp2 alphatro aquarius aqplus bee cpc coleco cpm fp1100 gb hector hectorhr  hemc hgmc homelab homelab2 \
	kramermc laser500 mc1000 mikro80 nabu \
	nascom ondra pmd85 pv1000 pps rx78 sam spc1000 srr super80 super80_vduem trs80 vg5k vz z1013 zx80 zx81 \
	map1010 msx msx2_rom pc8001 phc25 pk8000 pv2000 sc3000 smc777 svi m5 mtx multi8 z80tvgame z9001 vector06c zx \
	cpm_einstein cpm_einstein256 lviv cpm_x820

CFLAGS_world_conio = --generic-console
CFLAGS_cpm_world_conio = -pragma-define:CONSOLE_ROWS=25 -pragma-define:CONSOLE_COLUMNS=80

OUTPUT_BINS += $(foreach target, $(CONIO_TARGETS),  build/$(target)/world_conio.bin )
$(eval $(call build_app, $(CONIO_TARGETS), world_conio.bin, world_conio.c) )

# Testing the vt100 library

ANSI_TARGETS = abc80 ace aquarius bee cpc gal mc1000 msx msx2_rom mtx mz nascom osca p2000 pc6001 pc8001 \
	pps sam sam_basic sam_highram sam_allram sc3000 svi ti82 ti83 ti85 ti86 ti83p ts2068 vz x1 z1013 z88 zx z9001 \
	cpm_einstein cpm_einstein256 

CFLAGS_ansitest = -clib=ansi

LDFLAGS_ansitest = -lndos

OUTPUT_BINS += $(foreach target, $(ANSI_TARGETS),  build/$(target)/ansitest.bin )
$(eval $(call build_app, $(ANSI_TARGETS), ansitest.bin, ansitest.c) )


## Dstar (Gencon edition)

DSTAR_TARGETS = zx sv8000 coleco laser500

CFLAGS_zx_dstar = -DUSE_UDGS
CFLAGS_laser500_dstar = -DUSE_UDGS -DSWITCH_MODE=2
CFLAGS_sv8000_dstar = -DUSE_JOYSTICK -DUSE_UDGS -DSWITCH_MODE=1 -pragma-redirect:CRT_FONT=_font_8x8_bbc_system -pragma-define:CLIB_DISABLE_MODE2=1 -DMINMEMORY -pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CLIB_FOPEN_MAX=0 -pragma-redirect:generic_console_scrollup=noop
CFLAGS_coleco_dstar = -DUSE_JOYSTICK -DUSE_UDGS -DSWITCH_MODE=2

OUTPUT_BINS += $(foreach target, $(DSTAR_TARGETS),  build/$(target)/dstar.bin )
$(eval $(call build_app, $(DSTAR_TARGETS), dstar.bin, dstar_gencon.c) )

## Adventure A
ADVA_TARGETS = zx cpm msx
OUTPUT_BINS += $(foreach target, $(ADVA_TARGETS),  build/$(target)/adva.bin )
LDFLAGS_zx_adva = -lndos
CFLAGS_msx_adva = -subtype=rom

$(eval $(call build_app, $(ADVA_TARGETS), adva.bin, adv_a.c) )

## Tile engine demo (needs the Z80 family: the tile library is not built for 8080/8085/gbz80 yet)

TILEDEMO_TARGETS = abc80 ace adam aquarius aqplus bee cpc cpm fp1100 hector hectorhr hemc hgmc homelab homelab2 \
	kramermc laser500 mc1000 nabu nascom ondra pps rx78 sam spc1000 srr super80 super80_vduem trs80 vg5k vz \
	z1013 zx80 zx81 map1010 msx msx2_rom phc25 pv2000 sc3000 smc777 svi m5 mtx multi8 z9001 zx \
	x1 mz800 mz2500 pc6001 pasopia7 cpm_einstein cpm_einstein256 cpm_x820 zxn pc88

# 80cc is the compiler the tile library is tested with
CFLAGS_tiledemo = --generic-console -compiler=80cc
# the TMS9918 machines start in graphics II, which is a tilemap
CFLAGS_msx_tiledemo = -DTMS_MODE=2
# all RAM: the planes are paged over $8000-$BFFF, so the program has to live below it
# the PC-8801's planes are paged over $C000-$FFFF: the program has to live below it
CFLAGS_pc88_tiledemo = -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
# the Pasopia 7's planes are mapped over $8000-$BFFF: the program has to live outside it
CFLAGS_pasopia7_tiledemo = -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
# the Next's hardware tilemap, with the classic library
CFLAGS_zxn_tiledemo = -clib=classic -subtype=nex
# the Aquarius+ tile map shows whatever is in the video RAM: the engine covers all 25 rows
CFLAGS_aqplus_tiledemo = -DSHADOW_H=25
CFLAGS_multi8_tiledemo = -subtype=64k -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
# a ROM image is the easiest to run in an emulator
CFLAGS_pc6001_tiledemo = -subtype=rom -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
# the MC6847 library has no font (CRT_FONT is 0), so the status line needs one
CFLAGS_phc25_tiledemo = -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
CFLAGS_mc1000_tiledemo = -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
CFLAGS_spc1000_tiledemo = -pragma-redirect:CRT_FONT=_font_8x8_bbc_system
CFLAGS_msx2_rom_tiledemo = -DTMS_MODE=2
CFLAGS_svi_tiledemo = -DTMS_MODE=2
CFLAGS_adam_tiledemo = -DTMS_MODE=2
CFLAGS_sc3000_tiledemo = -DTMS_MODE=2
# 4K of RAM in all (the PV-2000's and the M5's start at 0x7000): a smaller screen and world
CFLAGS_m5_tiledemo = -DTMS_MODE=2 -DVIEW_W=32 -DWORLD_W=40 -DWORLD_H=24
CFLAGS_mtx_tiledemo = -DTMS_MODE=2
CFLAGS_pv2000_tiledemo = -DTMS_MODE=2 -DVIEW_W=32 -DWORLD_W=36 -DWORLD_H=24
LDFLAGS_tiledemo = -lndos

OUTPUT_BINS += $(foreach target, $(TILEDEMO_TARGETS),  build/$(target)/tiledemo.bin )
$(eval $(call build_app, $(TILEDEMO_TARGETS), tiledemo.bin, tiledemo.c) )

## AES-256 and CRC console demos. +test is the ticks target.
## aes256.c computes the S-box on the fly. aes256_tab.c uses the table.
AESCRC_TARGETS = test
LDFLAGS_aes256 = -lndos
LDFLAGS_aes256_tab = -lndos
LDFLAGS_crc = -lndos

OUTPUT_BINS += $(foreach target, $(AESCRC_TARGETS),  build/$(target)/aes256.bin )
$(eval $(call build_app, $(AESCRC_TARGETS), aes256.bin, aes256.c) )

OUTPUT_BINS += $(foreach target, $(AESCRC_TARGETS),  build/$(target)/aes256_tab.bin )
$(eval $(call build_app, $(AESCRC_TARGETS), aes256_tab.bin, aes256_tab.c) )

OUTPUT_BINS += $(foreach target, $(AESCRC_TARGETS),  build/$(target)/crc.bin )
$(eval $(call build_app, $(AESCRC_TARGETS), crc.bin, crc.c) )

binaries: $(OUTPUT_BINS)

