


SUBDIRS = string ixsave tile tile_native tile_pc8001 tile_aqplus tile_mc6847 tile_mz800 tile_pasopia7 tile_pc88 tile_planar tile_smc777 tile_spc1500 tile_x1 tile_zxn ctype stdio stdlib malloc target_io math imath md5 regex sccz80 zx far zcc-multi ticks_model rabbit_mmu minifat sdhl floppy256 ticks_page ticks_ide ticalc aescrc zx_beeper console_pc88 console_x1
# benchmark suites (also self-checking via host-verified assertEqual)
BENCH = charbench crcbench intbench ptrbench sieve rle \
           sortbench queenbench searchbench switchbench \
           structbench vecbench recordbench maskbench \
           strbench listbench interpbench matrixbench \
           hashbench fixedbench histbench lexbench \
           bitfieldbench widthbench predbench cmpbench \
           shiftbench lshiftbench localbench divbench callbench \
           m4gcd m4bitcount m4josephus m4kadane m4doors m4memory m4vcfe \
           m4pangram

ifeq ($(COMPILER),80cc)
SUBDIRS += long_ir debuginfo
endif


all: subdirs-all

bench: bench-all


subdirs-all: $(SUBDIRS)

bench-all: $(BENCH)


clean: subdirs-clean bench-clean

subdirs-clean:
	@for s in $(SUBDIRS); \
	do \
		$(MAKE) -C $$s clean ; \
	done

bench-clean:
	@for s in $(BENCH); \
	do \
		$(MAKE) -C $$s clean ; \
	done


.PHONY:	subdirs-all $(SUBDIRS) bench-all $(BENCH)

$(SUBDIRS):
	$(MAKE) -C $@ all

$(BENCH):
	$(MAKE) -C $@ all
