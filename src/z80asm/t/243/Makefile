#------------------------------------------------------------------------------
# z80asm
# test linking of Microsoft .rel files
# Copyright (C) Paulo Custodio, 2011-2026
# License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
#------------------------------------------------------------------------------

ifeq ($(shell perl -e 'print $$^O'),MSWin32)
  EXEPREFIX := 
else
  EXEPREFIX := ./
endif

ifeq ($(OS),Windows_NT)
  EXESUFFIX := .exe
else
  EXESUFFIX ?=
endif

#------------------------------------------------------------------------------
# UNIXem is needed in Windows_NT, MinGW and when cross-compiling with ningw
# but not in Unix or Cygwin installation
ifeq ('$(findstring ;,$(PATH))',';')
  detected_OS := Windows
else
  detected_OS := $(shell uname 2>/dev/null || echo Unknown)
  detected_OS := $(patsubst CYGWIN%,Cygwin,$(detected_OS))
  detected_OS := $(patsubst MSYS%,MSYS,$(detected_OS))
  detected_OS := $(patsubst MINGW%,MSYS,$(detected_OS))
endif

# needed when including glob.h
ifeq ($(detected_OS),Cygwin)
  CFLAGS += -D_CYGWIN
endif

NEED_UNIXEM := 0

# cross-compiling with mingw32 in Linux
ifeq ('$(findstring mingw32-gcc,$(CC))','mingw32-gcc')
  NEED_UNIXEM := 1
endif  

# compiling in windows except in Cygwin
ifeq ($(OS),Windows_NT)
  ifneq ($(detected_OS),Cygwin)
    NEED_UNIXEM := 1
  endif
endif  

# set UNIXem flags
ifeq ($(NEED_UNIXEM),1)    
  UNIXem_CFLAGS	:= -I../../../../ext/UNIXem/include
  UNIXem_OBJS	:= ../../../../ext/UNIXem/src/glob.o \
  				   ../../../../ext/UNIXem/src/dirent.o \
  				   ../../../../ext/UNIXem/src/time.o
endif
#------------------------------------------------------------------------------

COMMON_DIR = ../../../common
UTHASH_DIR = ../../../../ext/uthash/src
Z80ASM_DIR = ../../src/c

CC      = gcc
CFLAGS  = -MMD -Wall -DUNIT_TESTS \
		  -I$(Z80ASM_DIR) \
		  -I$(COMMON_DIR) \
		  -I$(UTHASH_DIR) \
		  $(UNIXem_CFLAGS)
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
# generate .asm and .mac files from .in files
#------------------------------------------------------------------------------
RELTEST_SRCS = $(wildcard input/*.in)
RELTEST_MACS = $(patsubst input/%.in,%.mac,$(RELTEST_SRCS))
RELTEST_ASMS = $(patsubst input/%.in,%.asm,$(RELTEST_SRCS))

all: $(RELTEST_MACS) $(RELTEST_ASMS)

%.mac: input/%.in
	$(FILEPP) -DM80 -DEXTERN=EXTRN $< > $@
	unix2dos $@

%.asm: input/%.in
	$(FILEPP) $< > $@
	dos2unix $@

clean::
	$(RM) $(RELTEST_MACS) $(RELTEST_ASMS)

#------------------------------------------------------------------------------
# build and run example CPM program with M80 and L80
#------------------------------------------------------------------------------
M80 = $(CPM_EXE) m80
L80 = $(CPM_EXE) l80
RELTEST_RELS = $(patsubst input/%.in,%.rel,$(RELTEST_SRCS))
RELTEST_STEM = $(patsubst input/%.in,%,$(RELTEST_SRCS))

all: m80.com l80.com relmain.com relmain.out

# need to break the 64 chars limit of the command line for L88
link.in: $(RELTEST_RELS) Makefile
	echo l80 > $@
	echo relmain, >> $@
	for x in $(RELTEST_STEM); do \
		echo $$x, >> $@; \
	done
	echo relmain/n/e >> $@
	echo bye >> $@

relmain.com: relmain.rel link.in $(RELTEST_RELS) $(CPM_EXE) l80.com
	$(CPM_EXE) < link.in

%.rel: %.mac $(CPM_EXE) m80.com
	$(M80) $*=$*

relmain.out: relmain.com tools/filter_cpm.pl $(CPM_EXE)
	$(CPM_EXE) relmain > relmain.out1
	$(PERL) tools/filter_cpm.pl relmain.out1 relmain.out2
	$(DOS2UNIX) relmain.out2
	diff expected/result.txt relmain.out2
	touch relmain.out

clean::
	$(RM) $(RELTEST_RELS) relmain.out relmain.out1 relmain.out2 relmain.com relmain.rel link.in

#------------------------------------------------------------------------------
# build the same example CPM program with z80asm & zcc
#------------------------------------------------------------------------------
RELTEST_OBJS = $(patsubst input/%.in,%.o,$(RELTEST_SRCS))

all: z88dkm.com z88dkm.out
	
z88dkm.com: z88dkm.c $(RELTEST_OBJS)
	$(ZCC) +cpm -lndos -create-app -oZ88DKM.COM z88dkm.c $(RELTEST_OBJS)
	mv Z88DKM.COM z88dkm.com

%.o: %.asm
	$(Z80ASM) $<

z88dkm.out: z88dkm.com tools/filter_cpm.pl $(CPM_EXE)
	$(CPM_EXE) z88dkm > z88dkm.out1
	$(PERL) tools/filter_cpm.pl z88dkm.out1 z88dkm.out2
	$(DOS2UNIX) z88dkm.out2
	diff expected/result.txt z88dkm.out2
	touch z88dkm.out

clean::
	$(RM) $(RELTEST_OBJS) z88dkm.out z88dkm.out1 z88dkm.out2 z88dkm.o z88dkm.com

#------------------------------------------------------------------------------
# build the same example CPM program with z80asm only
#------------------------------------------------------------------------------
all: z88dkm1.com z88dkm1.out

z88dkm1.com: relmain.asm $(RELTEST_OBJS)
	$(Z80ASM) -r0x100 -b -oz88dkm1.com relmain.asm $(RELTEST_OBJS)

z88dkm1.out: z88dkm1.com tools/filter_cpm.pl $(CPM_EXE)
	$(CPM_EXE) z88dkm1 > z88dkm1.out1
	$(PERL) tools/filter_cpm.pl z88dkm1.out1 z88dkm1.out2
	$(DOS2UNIX) z88dkm1.out2
	diff expected/result.txt z88dkm1.out2
	touch z88dkm1.out

clean::
	$(RM) $(RELTEST_OBJS) z88dkm1.out z88dkm1.out1 z88dkm1.out2 z88dkm1.o z88dkm1.com

#------------------------------------------------------------------------------
# build the same example CPM program with z80asm and rel files
#------------------------------------------------------------------------------
all: z88dkm2.com z88dkm2.out

z88dkm2.com: relmain.asm $(RELTEST_RELS)
	$(Z80ASM) -r0x100 -b -oz88dkm2.com relmain.asm $(RELTEST_RELS) 

z88dkm2.out: z88dkm2.com tools/filter_cpm.pl $(CPM_EXE)
	$(CPM_EXE) z88dkm2 > z88dkm2.out1
	$(PERL) tools/filter_cpm.pl z88dkm2.out1 z88dkm2.out2
	$(DOS2UNIX) z88dkm2.out2
	diff expected/result.txt z88dkm2.out2
	touch z88dkm2.out

clean::
	$(RM) $(RELTEST_OBJS) z88dkm2.out z88dkm2.out1 z88dkm2.out2 z88dkm2.o z88dkm2.com

#------------------------------------------------------------------------------
# build the same example CPM program with zcc and rel files
#------------------------------------------------------------------------------
all: z88dkm3.com z88dkm3.out

z88dkm3.com: z88dkm.c $(RELTEST_RELS)
	$(ZCC) +cpm -lndos -create-app -oZ88DKM3.COM z88dkm.c $(RELTEST_RELS) 
	mv Z88DKM3.COM z88dkm3.com

z88dkm3.out: z88dkm3.com tools/filter_cpm.pl $(CPM_EXE)
	$(CPM_EXE) z88dkm3 > z88dkm3.out1
	$(PERL) tools/filter_cpm.pl z88dkm3.out1 z88dkm3.out2
	$(DOS2UNIX) z88dkm3.out2
	diff expected/result.txt z88dkm3.out2
	touch z88dkm3.out

clean::
	$(RM) $(RELTEST_OBJS) z88dkm3.out z88dkm3.out1 z88dkm3.out2 z88dkm3.o z88dkm3.com

#------------------------------------------------------------------------------
# build the REL parser
#------------------------------------------------------------------------------
Z80ASM_SRCS 	= $(Z80ASM_DIR)/relmodule.c
Z80ASM_OBJS		= $(patsubst $(Z80ASM_DIR)/%.c,build/%.o,$(Z80ASM_SRCS))
Z80ASM_DEPS 	= $(Z80ASM_OBJS:.o=.d)

COMMON_SRCS 	= $(COMMON_DIR)/die.c $(COMMON_DIR)/xassert.c $(COMMON_DIR)/xmalloc.c
COMMON_OBJS		= $(patsubst $(COMMON_DIR)/%.c,build/%.o,$(COMMON_SRCS))
COMMON_DEPS 	= $(COMMON_OBJS:.o=.d)

RELMODULE_OBJS 	= $(Z80ASM_OBJS) $(COMMON_OBJS) $(UNIXem_OBJS)
RELMODULE_DEPS 	= $(Z80ASM_DEPS) $(COMMON_DEPS) $(UNIXem_OBJS:.o=.d)

all: relmodule$(EXESUFFIX)

relmodule$(EXESUFFIX): $(RELMODULE_OBJS)
	$(CC) -o $@ $(RELMODULE_OBJS)

build/%.o: $(Z80ASM_DIR)/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: $(COMMON_DIR)/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build:
	mkdir build

clean:: 
	$(RM) relmodule$(EXESUFFIX) $(RELMODULE_OBJS) $(RELMODULE_DEPS)
	$(RM) -r build

-include $(RELMODULE_DEPS)

#------------------------------------------------------------------------------
# dump the .rel files
#------------------------------------------------------------------------------
RELTEST_DUMP1 = $(patsubst %.rel,%.1.txt,$(RELTEST_RELS) relmain.rel)
RELTEST_GOLD1 = $(patsubst %,expected/%,$(RELTEST_DUMP1))
RELTEST_DIFF1 = $(patsubst %.1.txt,%.1.out,$(RELTEST_DUMP1))

all: $(RELTEST_DUMP1) $(RELTEST_GOLD1) $(RELTEST_DIFF1)

%.1.txt: %.rel
	$(DUMP_REL) $< > $@
	$(DOS2UNIX) $@

%.1.out: expected/%.1.txt %.1.txt
	diff expected/$*.1.txt $*.1.txt
	touch $*.1.out

clean::
	$(RM) $(RELTEST_DUMP1) $(RELTEST_DIFF1)

#------------------------------------------------------------------------------
# parse the .rel files
#------------------------------------------------------------------------------
RELTEST_DUMP2 = $(patsubst %.rel,%.2.txt,$(RELTEST_RELS) relmain.rel)
RELTEST_GOLD2 = $(patsubst %,expected/%,$(RELTEST_DUMP2))
RELTEST_DIFF2 = $(patsubst %.2.txt,%.2.out,$(RELTEST_DUMP2))

all: relmodule$(EXESUFFIX) $(RELTEST_DUMP2) $(RELTEST_GOLD2) $(RELTEST_DIFF2)

%.2.txt: %.rel relmodule$(EXESUFFIX)
	$(EXEPREFIX)relmodule$(EXESUFFIX) $< > $@
	$(DOS2UNIX) $@

%.2.out: expected/%.2.txt %.2.txt
	diff expected/$*.2.txt $*.2.txt
	touch $*.2.out

clean::
	$(RM) $(RELTEST_DUMP2) $(RELTEST_DIFF2)
