#------------------------------------------------------------------------------
# Z80 assembler
# Copyright (C) Paulo Custodio, 2011-2026
# License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
#------------------------------------------------------------------------------

ifeq ($(OS),Windows_NT)
  EXESUFFIX := .exe
else
  EXESUFFIX ?=
endif

BARE_PROJ	= z80asm2
PROJ		= z88dk-$(BARE_PROJ)
TARGET_EXE	= $(PROJ)$(EXESUFFIX)

#------------------------------------------------------------------------------
# Configuration
#------------------------------------------------------------------------------
CC 			?= gcc
INSTALL 	?= install
OPT 		= -O3
LOCAL_CFLAGS= -std=gnu11 -MMD -Wall -Wextra -Werror -I.. $(OPT)
LDFLAGS		=
LDLIBS		= -lm
STYLE_WIDTH = 80
ASTYLE		= astyle --style=attach --pad-oper --align-pointer=type \
		  	  --break-closing-braces --add-braces --attach-return-type \
		  	  --max-code-length=$(STYLE_WIDTH) --lineend=linux --formatted 
PERLTIDY 	= perltidy --indent-columns=4 --continuation-indentation=4 \
		  	  --maximum-line-length=$(STYLE_WIDTH) -b
TIDY_STAMP 	= .tidy-stamp
TASKS 		?= 16

#------------------------------------------------------------------------------
# Object files
#------------------------------------------------------------------------------
SRCS		= $(wildcard *.c)
OBJS		= $(patsubst %.c,build/%.o,$(SRCS))
DEPS		= $(patsubst %.c,build/%.d,$(SRCS))

#------------------------------------------------------------------------------
# main
#------------------------------------------------------------------------------
all: $(TARGET_EXE)

$(TARGET_EXE): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/float_eval$(EXESUFFIX): t/float_eval.c $(filter-out build/main.o,$(OBJS))
	$(CC) $(LOCAL_CFLAGS) $(LDFLAGS) -I. -o $@ $^ $(LDLIBS)

build/%.o: %.c | build
	$(CC) $(LOCAL_CFLAGS) -c $< -o $@

../config.h:
ifeq ($(OS),Windows_NT)
	..\..\win32\config\make_config.cmd
else
	$(MAKE) -C ../.. src/config.h
endif

build:
	@mkdir -p build

#------------------------------------------------------------------------------
# generated files
#------------------------------------------------------------------------------

ifeq ($(DEVELOPER),1)
all: dev/cpu/opcodes.txt

dev/cpu/opcodes.txt: \
			$(wildcard dev/cpu/*.pl dev/cpu/*.pm dev/cpu/*.dat) \
			dev/cpu/Makefile Makefile
	$(MAKE) -C dev/cpu
endif

#------------------------------------------------------------------------------
# test
#------------------------------------------------------------------------------
test: $(TARGET_EXE)
	grep TODO *.c *.h || true
	perl -S prove --state=slow,save -j$(TASKS) t/*.t

valgrind: 
	$(CC) $(LOCAL_CFLAGS) -O1 -g -fsanitize=address,undefined \
		-fno-omit-frame-pointer -o $(TARGET_EXE) $(SRCS) $(LDLIBS)
	perl -S prove --state=slow,save -j$(TASKS) t/*.t
	TARGET_EXE='valgrind --leak-check=full --track-origins=yes ./$(TARGET_EXE)' \
		perl -S prove --state=slow,save -j$(TASKS) t/*.t
	
#------------------------------------------------------------------------------
# tidy
#------------------------------------------------------------------------------
tidy:
	@[ -f $(TIDY_STAMP) ] || touch -t 197001010000 $(TIDY_STAMP)
	find . \( -name '*.c' -o -name '*.h' \) \
		-newer $(TIDY_STAMP) -exec $(ASTYLE) {} +
	find . \( -name '*.pl' -o -name '*.pm' -o -name '*.t' \) \
		   -newer $(TIDY_STAMP) -exec $(PERLTIDY) {} +
	touch $(TIDY_STAMP)

#------------------------------------------------------------------------------
# install
#------------------------------------------------------------------------------
install: $(TARGET_EXE)
	$(INSTALL) $(TARGET_EXE) $(PREFIX)/bin/$(TARGET_EXE)

#------------------------------------------------------------------------------
# clean
#------------------------------------------------------------------------------
clean::
	$(RM) -r build
	$(RM) $(TARGET_EXE) $(OBJS) $(DEPS)
	$(RM) -f *.bak *.orig $(TIDY_STAMP) .prove

#------------------------------------------------------------------------------
# Dependencies
#------------------------------------------------------------------------------
-include $(DEPS)
