#------------------------------------------------------------------------------
# z80asm
# test linking of Microsoft .rel files
# Copyright (C) Paulo Custodio, 2011-2026
# License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
#------------------------------------------------------------------------------

ifeq ($(OS),Windows_NT)
  EXESUFFIX := .exe
  EXEPREFIX := 
else
  EXESUFFIX ?=
  EXEPREFIX := ./
endif

PERL 	= perl
Z80ASM 	= z88dk-z80asm
ZCC 	= zcc
DOS2UNIX = dos2unix
FILEPP  = $(PERL) ../../../../ext/filepp-1.8.0/filepp 
DUMP_REL= $(PERL) ../../../../support/rel/dump_rel.pl

#------------------------------------------------------------------------------
# build CPM emulator
# NOTE: cpm is hasdcoded little endian
#------------------------------------------------------------------------------
CPM_DIR = ../../../../ext/cpm
CPM_EXE = $(EXEPREFIX)cpm$(EXESUFFIX)

all: $(CPM_EXE)

$(CPM_EXE): $(CPM_DIR)/cpm$(EXESUFFIX)
	cp $< $@

$(CPM_DIR)/cpm$(EXESUFFIX): \
		$(wildcard $(CPM_DIR)/*.c) \
		$(wildcard $(CPM_DIR)/*.h)
	$(MAKE) -C $(CPM_DIR)

clean::
	$(MAKE) -C $(CPM_DIR) clean
	$(RM) $(CPM_EXE)

#------------------------------------------------------------------------------
# copy CPM tools to current directory
#------------------------------------------------------------------------------
CPM_UTILS_DIR = ../../../../ext/cpm_utils

all: m80.com l80.com

m80.com: $(CPM_UTILS_DIR)/m80.com
	cp $< $@

l80.com: $(CPM_UTILS_DIR)/l80.com
	cp $< $@

clean::
	$(RM) m80.com l80.com

#------------------------------------------------------------------------------
# build and run example CPM program with M80 and L80
#------------------------------------------------------------------------------
M80 = $(CPM_EXE) m80
L80 = $(CPM_EXE) l80

all: m80.com l80.com relmain.out

relmain.com: relmain.rel reltesta.rel reltestb.rel relputch.rel
	$(L80) relmain,reltesta,reltestb,relputch,relmain/n/e

relmain.rel: relmain.mac
	$(M80) relmain=relmain

reltesta.rel: reltesta.mac
	$(M80) reltesta=reltesta

reltestb.rel: reltestb.mac
	$(M80) reltestb=reltestb

relputch.rel: relputch.mac
	$(M80) relputch=relputch

relmain.out: relmain.com filter_cpm.pl test_file.pl
	$(CPM_EXE) relmain > relmain.out1
	$(PERL) filter_cpm.pl relmain.out1 relmain.out
	$(RM) relmain.out1
	$(PERL) test_file.pl relmain.out "HELLO WORLD! .......HELLO WORLD! ......."

reltesta.mac: reltesta.in
	$(FILEPP) -DM80 $< > $@
	unix2dos $@

reltestb.mac: reltestb.in
	$(FILEPP) -DM80 $< > $@
	unix2dos $@

relputch.mac: relputch.in
	$(FILEPP) -DM80 $< > $@
	unix2dos $@

clean::
	$(RM) relmain.out relmain.com relmain.rel
	$(RM) reltesta.rel reltesta.mac
	$(RM) reltestb.rel reltestb.mac
	$(RM) relputch.rel relputch.mac

#------------------------------------------------------------------------------
# build the same example CPM program with z80asm/zcc
#------------------------------------------------------------------------------
all: z88dkm.out

reltesta.o: reltesta.asm
	$(Z80ASM) $<

reltestb.o: reltestb.asm
	$(Z80ASM) $<

reltesta.asm: reltesta.in
	$(FILEPP) $< > $@
	dos2unix $@

reltestb.asm: reltestb.in
	$(FILEPP) $< > $@
	dos2unix $@

Z88DKM.COM: z88dkm.c reltesta.o reltestb.o
	$(ZCC) +cpm -lndos -create-app -oZ88DKM.COM z88dkm.c reltesta.o reltestb.o

z88dkm.out: Z88DKM.COM filter_cpm.pl test_file.pl
	$(CPM_EXE) Z88DKM > z88dkm.out1
	$(PERL) filter_cpm.pl z88dkm.out1 z88dkm.out
	$(RM) z88dkm.out1
	$(PERL) test_file.pl z88dkm.out "HELLO WORLD! .......HELLO WORLD! ......."

clean::
	$(RM) z88dkm.out Z88DKM.COM reltesta.o reltestb.o reltesta.asm reltestb.asm

#------------------------------------------------------------------------------
# dump the .rel files
#------------------------------------------------------------------------------
all: relmain.txt reltesta.txt reltestb.txt relputch.txt

relmain.txt: relmain.rel
	$(DUMP_REL) $< > $@
	$(DOS2UNIX) $@

reltesta.txt: reltesta.rel
	$(DUMP_REL) $< > $@
	$(DOS2UNIX) $@

reltestb.txt: reltestb.rel
	$(DUMP_REL) $< > $@
	$(DOS2UNIX) $@

relputch.txt: relputch.rel
	$(DUMP_REL) $< > $@
	$(DOS2UNIX) $@

clean::
	$(RM) relmain.txt reltesta.txt reltestb.txt relputch.txt
