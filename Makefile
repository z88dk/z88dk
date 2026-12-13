#
#
#	The impromptu compilation makefile for z88dk
#
#	$Id: Makefile,v 1.57 2016-09-09 09:06:07 dom Exp $
#

# ---> Configurable parameters are below his point

# EXESUFFIX is passed when cross-compiling Win32 on Linux
ifeq ($(OS),Windows_NT)
  EXESUFFIX 	:= .exe
  EXTRA_ALL     := bin/m4$(EXESUFFIX)
else
  EXESUFFIX 	?=
  EXTRA_ALL     :=
endif

PREFIX ?= /usr/local

prefix_share = $(PREFIX)/share/z88dk
bin_dir = $(PREFIX)/bin
git_rev ?= $(shell git rev-parse --short HEAD)
git_count ?= $(shell git rev-list --count HEAD)
version ?= $(shell date +%Y%m%d)

INSTALL ?= install
CFLAGS ?= -O2
CC ?= gcc
# Prefix for executables (eg z88dk-, hence z88dk-z80asm, z88dk-copt etc)
CROSS ?= 0

# OCC keeps the unwrapped compiler: sdcc's configure is invoked as
# `CC=$(OCC) ./configure`, and a two-word value there would be parsed by the
# shell as an assignment followed by a command.
OCC := $(CC)
ifneq (, $(shell which ccache))
   CC := ccache $(CC)
   CXX := ccache $(CXX)
endif

Z88DK_PATH	= $(shell pwd)
SDCC_PATH	= $(Z88DK_PATH)/src/sdcc-build
SDCC_VERSION	= 16639
SDCC_TARBALL	= zsdcc_r$(SDCC_VERSION)_src.tar.gz
SDCC_SHAFILE	= src/zsdcc/$(SDCC_TARBALL).sha256
SDCC_URL	= http://nightly.z88dk.org/zsdcc/$(SDCC_TARBALL)

ifdef BUILD_SDCC
ifdef BUILD_SDCC_HTTP
SDCC_DEPS	= $(SDCC_TARBALL)
endif
endif

# --> End of Configurable Options

export CC CXX INSTALL CFLAGS CROSS

BINS = bin/z88dk-appmake$(EXESUFFIX) bin/z88dk-copt$(EXESUFFIX) \
	bin/z88dk-ucpp$(EXESUFFIX) bin/z88dk-sccz80$(EXESUFFIX) \
	bin/z88dk-z80asm$(EXESUFFIX) bin/z88dk-z80asm2$(EXESUFFIX) \
	bin/z88dk-80cc$(EXESUFFIX) bin/z88dk-zcc-multi$(EXESUFFIX) \
	bin/zcc$(EXESUFFIX) bin/z88dk-zpragma$(EXESUFFIX) bin/z88dk-zx7$(EXESUFFIX) \
	bin/z88dk-z80nm$(EXESUFFIX) bin/z88dk-zobjcopy$(EXESUFFIX)  \
	bin/z88dk-ticks$(EXESUFFIX) bin/z88dk-z80svg$(EXESUFFIX) \
	bin/z88dk-font2pv1000$(EXESUFFIX) bin/z88dk-basck$(EXESUFFIX) \
	bin/z88dk-lib$(EXESUFFIX) bin/z88dk-zx0$(EXESUFFIX) bin/z88dk-zx81bas$(EXESUFFIX) \
	bin/z88dk-asm7801$(EXESUFFIX)

ALL = $(EXTRA_ALL) $(BINS) testsuite

ALL_EXT = bin/z88dk-zsdcc$(EXESUFFIX)

.PHONY: all
all: 	$(ALL) $(ALL_EXT)

src/config.h: | bin
	$(shell if [ "${git_count}" != "" ]; then \
		echo '#define PREFIX "${prefix_share}"' > src/config.h; \
		echo '#define BINDIR "${bin_dir}"' >> src/config.h; \
		echo '#define UNIX 1' >> src/config.h; \
		echo '#define Z88DK_VERSION "${git_count}-${git_rev}-${version}"' >> src/config.h; \
	fi)
	$(shell if [ ! -f src/config.h ]; then \
		echo '#define PREFIX "${prefix_share}"' > src/config.h; \
		echo '#define BINDIR "${bin_dir}"' >> src/config.h; \
		echo '#define UNIX 1' >> src/config.h; \
		echo '#define Z88DK_VERSION "unknown-unknown-${version}"' >> src/config.h; \
		fi)

bin:
	@mkdir -p bin

# This rule is for windows/msys etc. We need to copy the
# m4 binary into bin/ when building from source.
bin/m4$(EXESUFFIX): | bin
	@cp -f `which m4` bin/m4$(EXESUFFIX)

$(SDCC_PATH)/configure: $(SDCC_DEPS)
ifdef BUILD_SDCC
ifdef BUILD_SDCC_HTTP
	sh $(Z88DK_PATH)/src/zsdcc/ensure-src-tarball.sh $(SDCC_TARBALL) $(SDCC_SHAFILE) $(SDCC_URL)
	tar xzf $(SDCC_TARBALL)
	touch $@
else
	svn checkout -r $(SDCC_VERSION) https://svn.code.sf.net/p/sdcc/code/trunk/sdcc -q $(SDCC_PATH)
	patch -d $(SDCC_PATH) -p0 < $(Z88DK_PATH)/src/zsdcc/sdcc-z88dk.patch
endif
endif

$(SDCC_TARBALL):
	sh $(Z88DK_PATH)/src/zsdcc/ensure-src-tarball.sh $(SDCC_TARBALL) $(SDCC_SHAFILE) $(SDCC_URL)

# Helper rule to build the zsdcc tarball for ci builds
zsdcc-tarball: $(SDCC_PATH)/configure
	@mkdir -p dist
	tar --exclude=.svn -cvzf dist/zsdcc_r$(SDCC_VERSION)_src.tar.gz src/sdcc-build

$(SDCC_PATH)/Makefile: $(SDCC_PATH)/configure
ifdef BUILD_SDCC
	cd $(SDCC_PATH) && CC=$(OCC) ./configure \
		--disable-ds390-port --disable-ds400-port \
		--disable-hc08-port --disable-s08-port --disable-mcs51-port \
		--disable-pic-port --disable-pic14-port --disable-pic16-port \
		--disable-tlcs90-port --disable-xa51-port --disable-stm8-port \
		--disable-pdk13-port --disable-pdk14-port \
		--disable-pdk15-port --disable-pdk16-port \
		--disable-mos6502-port --disable-mos65c02-port \
		--disable-r2k-port --disable-f8-port --disable-f8l-port\
		--disable-non-free --disable-device-lib \
		--disable-ucsim --disable-packihx \
		--disable-sdcpp --disable-sdcdb --disable-sdbinutils
endif


$(SDCC_PATH)/bin/sdcc$(EXESUFFIX): $(SDCC_PATH)/Makefile
ifdef BUILD_SDCC
	$(MAKE) -C $(SDCC_PATH) all
endif


bin/z88dk-zsdcc$(EXESUFFIX): $(SDCC_PATH)/bin/sdcc$(EXESUFFIX)
ifdef BUILD_SDCC
	cp $(SDCC_PATH)/src/sdcc$(EXESUFFIX)  $(Z88DK_PATH)/bin/z88dk-zsdcc$(EXESUFFIX)
endif


bin/z88dk-appmake$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/appmake PREFIX=`pwd` install

bin/z88dk-copt$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/copt PREFIX=`pwd` install

bin/z88dk-ucpp$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/ucpp PREFIX=`pwd` install

bin/z88dk-sccz80$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/sccz80 PREFIX=`pwd` install

bin/z88dk-80cc$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/80cc PREFIX=`pwd` install

bin/z88dk-zcc-multi$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zcc-multi PREFIX=`pwd` install

bin/z88dk-z80asm$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/z80asm PREFIX=`pwd` PREFIX_SHARE=`pwd` install

bin/z88dk-z80asm2$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/z80asm2 PREFIX=`pwd` PREFIX_SHARE=`pwd` install

bin/zcc$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zcc PREFIX=`pwd` install

bin/z88dk-zpragma$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zpragma PREFIX=`pwd` install

bin/z88dk-zx7$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zx7 PREFIX=`pwd` install

bin/z88dk-zx0$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zx0 PREFIX=`pwd` install

bin/z88dk-asm7801$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/asm7801 PREFIX=`pwd` install

bin/z88dk-z80nm$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/z80nm PREFIX=`pwd` install

bin/z88dk-zobjcopy$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zobjcopy PREFIX=`pwd` install

bin/z88dk-z80svg$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C support/graphics PREFIX=`pwd` install

bin/z88dk-basck$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C support/basck PREFIX=`pwd` install

bin/z88dk-font2pv1000$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C support/pv1000 PREFIX=`pwd` install

bin/z88dk-ticks$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/ticks PREFIX=`pwd` install

bin/z88dk-lib$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/z88dk-lib PREFIX=`pwd` install

bin/z88dk-zx81bas$(EXESUFFIX): src/config.h | bin
	$(MAKE) -C src/zx81bas PREFIX=`pwd` PREFIX_SHARE=`pwd` install


libs: $(BINS)
	$(MAKE) -C libsrc
	$(MAKE) -C libsrc  install
	$(MAKE) -C libsrc/newlib

install: install-clean
	mkdir -p $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(prefix_share)/lib $(DESTDIR)$(prefix_share)/src
	$(MAKE) -C src/appmake PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/copt PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/ucpp PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/sccz80 PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/80cc PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/zcc-multi PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/z80asm  PREFIX=$(DESTDIR)$(PREFIX) PREFIX_SHARE=$(DESTDIR)$(prefix_share) install
	$(MAKE) -C src/z80asm2  PREFIX=$(DESTDIR)$(PREFIX) PREFIX_SHARE=$(DESTDIR)$(prefix_share) install
	$(MAKE) -C src/zcc PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/zpragma PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/zx7 PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/zx0 PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/asm7801 PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/z80nm PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/zobjcopy PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/ticks PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/z88dk-lib PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C src/zx81bas PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C support/graphics PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C support/basck PREFIX=$(DESTDIR)$(PREFIX) install
	$(MAKE) -C support/pv1000 PREFIX=$(DESTDIR)$(PREFIX) install
	cp -r support/cmake $(DESTDIR)$(prefix_share)/
	if [ -f bin/z88dk-zsdcpp$(EXESUFFIX) ]; then cp bin/z88dk-zsdcpp$(EXESUFFIX) $(DESTDIR)$(PREFIX)/bin/; fi
	if [ -f bin/z88dk-zsdcc$(EXESUFFIX) ]; then cp bin/z88dk-zsdcc$(EXESUFFIX) $(DESTDIR)$(PREFIX)/bin/; fi
	cp -r include $(DESTDIR)$(prefix_share)/
	cp -r lib $(DESTDIR)$(prefix_share)/
	cp -r libsrc $(DESTDIR)$(prefix_share)/
	cp -r src/m4 $(DESTDIR)$(prefix_share)/src/

install-clean:
	$(MAKE) -C libsrc install-clean
	$(RM) lib/z80asm*.lib

	# BSD install syntax below
	#find include -type d -exec $(INSTALL) -d -m 755 {,$(prefix_share)/}{}  \;
	#find include -type f -exec $(INSTALL) -m 664 {,$(prefix_share)/}{}  \;
	#find lib -type d -exec $(INSTALL) -d -m 755 {,$(prefix_share)/}{} \;
	#find lib -type f -exec $(INSTALL) -m 664 {,$(prefix_share)/}{} \;
	#find libsrc -type d -exec $(INSTALL) -d -m 755 {,$(prefix_share)/}{} \;
	#find libsrc -type f -exec $(INSTALL) -m 664 {,$(prefix_share)/}{} \;


# The suites link both the classic and the newlib target libraries, so a
# fresh tree must build both before the tests.
test: $(ALL) libs
	$(MAKE) -C test

testsuite: $(BINS)
ifeq ($(CROSS),0)
	$(MAKE) -C testsuite
endif

clean: bins-clean
	$(MAKE) -C libsrc clean
	$(RM) lib/clibs/*.lib
	$(RM) lib/z80asm*.lib

bins-clean:
	$(MAKE) -C src/appmake clean
	$(MAKE) -C src/common clean
	$(MAKE) -C src/copt clean
	$(MAKE) -C src/sccz80 clean
	$(MAKE) -C src/80cc clean
	$(MAKE) -C src/zcc-multi clean
	$(MAKE) -C src/ticks clean
	$(MAKE) -C src/ucpp clean
	$(MAKE) -C src/z80asm clean
	$(MAKE) -C src/z80asm2 clean
	$(MAKE) -C src/z80nm clean
	$(MAKE) -C src/z88dk-lib clean
	$(MAKE) -C src/zcc clean
	$(MAKE) -C src/zobjcopy clean
	$(MAKE) -C src/zpragma clean
	$(MAKE) -C src/zx7 clean
	$(MAKE) -C src/zx0 clean
	$(MAKE) -C src/asm7801 clean
	$(MAKE) -C src/zx81bas clean
	$(MAKE) -C examples clean
	$(MAKE) -C support clean
	$(MAKE) -C test clean
	$(MAKE) -C testsuite clean
	$(MAKE) -C src/z88dk-lib clean
	$(RM) -r $(SDCC_PATH)
	#if [ -d bin ]; then find bin -type f -exec rm -f {} ';' ; fi

test-clean:
	$(MAKE) -C test clean

testsuite-clean:
	$(MAKE) -C testsuite clean

examples-clean:
	$(MAKE) -C examples clean

.PHONY: test testsuite libs


.PHONY: snap

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
	SNAP_OPTS=
else
	SNAP_OPTS= --use-lxd
endif

snap: snap/snapcraft.yaml
	snapcraft $(SNAP_OPTS)
