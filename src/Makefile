# Generated automatically from Makefile.in by configure.
# tbaMUD Makefile.in - Makefile template used by 'configure'
# Clean-up provided by seqwith.

# C compiler to use
CC = gcc

# Any special flags you want to pass to the compiler
MYFLAGS = -Wall -Wno-char-subscripts -Wno-unused-but-set-variable -Wno-format-truncation

# Parallel jobs used by default when -j is not passed on the command line
JOBS ?= $(shell nproc 2>/dev/null || echo 1)
SUBMAKE_JOBS = $(if $(filter 0,$(MAKELEVEL)),$(if $(filter -j%,$(MAKEFLAGS)),,-j$(JOBS)))

# Link-Time Optimization (set to empty for fastest incremental debug links, e.g. make LTO=)
LTO = -flto=auto

# Target CPU architecture (override with e.g. make ARCH= for a portable binary)
ARCH = -march=native

# Flags for profiling (see hacker.doc for more information; set LTO= when profiling)
PROFILE = 

##############################################################################
# Do Not Modify Anything Below This Line (unless you know what you're doing) #
##############################################################################

BINDIR = ../bin

DEPFLAGS = -MMD -MP
OPTFLAGS = -g -O2 $(ARCH)
CFLAGS = $(OPTFLAGS) -pipe $(MYFLAGS) $(LTO) $(PROFILE)
LDFLAGS = $(OPTFLAGS) $(LTO) $(PROFILE)

LIBS = -lcrypt

SRCFILES := $(wildcard *.c)
OBJFILES := $(patsubst %.c,%.o,$(SRCFILES))
DEPFILES := $(OBJFILES:.o=.d)

.PHONY: default all utils circle clean

default: all

all: .accepted
	$(MAKE) $(SUBMAKE_JOBS) $(BINDIR)/omgmud
	$(MAKE) $(SUBMAKE_JOBS) utils

.accepted:
	@./licheck less

utils: .accepted
	$(MAKE) $(SUBMAKE_JOBS) -C util all

circle:
	$(MAKE) $(SUBMAKE_JOBS) $(BINDIR)/omgmud

$(BINDIR)/omgmud: $(OBJFILES)
	$(CC) -o $@ $(LDFLAGS) $(OBJFILES) $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

clean:
	rm -f *.o *.d depend

-include $(DEPFILES)


