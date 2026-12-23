# c89 - a strict C89 compiler and library for x86-64 Linux
#
# HOSTCC, any C89 compiler, builds the first compiler.  Everything after that
# is built by c89 itself, with its own assembler, linker and library, so that
# nothing outside this directory is used but make and sh.
HOSTCC = gcc
HOSTCFLAGS = -std=c89 -pedantic -Wall -Wextra -Wno-missing-field-initializers -O2 -g
SRCS = main util lex pp type expr parse gen ir opt x86 as ld
DEFS = -DINCLUDE_DIR='"$(CURDIR)/src/include"' -DLIBRARY_DIR='"$(CURDIR)/build/lib"'
# for code that c89 compiles, to be linked with its own library
OWN = $(DEFS) -DC89_LIBRARY
HDRS = src/cc.h src/ir.h src/elf.h $(wildcard src/include/*.h)
LIBHDRS = $(wildcard src/lib/*.h) $(wildcard src/include/*.h)
LIBOBJS = $(patsubst src/lib/%.c,%.o,$(wildcard src/lib/*.c)) \
	$(patsubst src/lib/%.s,%.o,$(filter-out src/lib/start.s,$(wildcard src/lib/*.s)))

all: build/c89 build/c89-ar

# ---- stage 0: built by the host compiler, with the host's library ----

build/stage0/c89: $(SRCS:%=src/%.c) $(HDRS) Makefile
	@mkdir -p build/stage0
	$(HOSTCC) $(HOSTCFLAGS) $(DEFS) -o $@ $(SRCS:%=src/%.c)

build/stage0/c89-ar: src/ar.c
	@mkdir -p build/stage0
	$(HOSTCC) $(HOSTCFLAGS) -o $@ src/ar.c

# ---- the library ----

build/lib/%.o: src/lib/%.c build/stage0/c89 $(LIBHDRS)
	@mkdir -p build/lib
	build/stage0/c89 -c -o $@ $<

build/lib/%.o: src/lib/%.s build/stage0/c89
	@mkdir -p build/lib
	build/stage0/c89 -c -o $@ $<

build/lib/libc89.a: $(LIBOBJS:%=build/lib/%) build/lib/start.o build/stage0/c89-ar
	build/stage0/c89-ar $@ $(LIBOBJS:%=build/lib/%)

# ---- the compiler built by stage 0 ----

build/stage1/%.o: src/%.c build/lib/libc89.a $(HDRS)
	@mkdir -p build/stage1
	build/stage0/c89 $(OWN) -c -o $@ $<

build/c89: $(SRCS:%=build/stage1/%.o)
	build/stage0/c89 -o $@ $^

build/c89-ar: build/stage1/ar.o
	build/stage0/c89 -o $@ $^

# ---- bootstrap: c89 rebuilds itself and its library; compare ----

build/stage2/%.o: src/%.c build/c89
	@mkdir -p build/stage2
	build/c89 $(OWN) -c -o $@ $<

build/stage2/lib/%.o: src/lib/%.c build/c89
	@mkdir -p build/stage2/lib
	build/c89 -c -o $@ $<

build/stage2/lib/%.o: src/lib/%.s build/c89
	@mkdir -p build/stage2/lib
	build/c89 -c -o $@ $<

build/stage2/c89: $(SRCS:%=build/stage2/%.o)
	build/c89 -o $@ $^

bootstrap: build/stage2/c89 $(LIBOBJS:%=build/stage2/lib/%) build/c89-ar
	build/c89-ar build/stage2/lib/libc89.a $(LIBOBJS:%=build/stage2/lib/%)
	cmp build/stage2/lib/libc89.a build/lib/libc89.a
	cmp build/stage2/c89 build/c89
	@echo "bootstrap: the compiler and library reproduce themselves"

check: all
	tests/run.sh build/c89
	tests/run.sh --flags -O0 build/c89 run/ lib/ abi/
	tests/tools.sh build/c89

clean:
	rm -rf build

.PHONY: all bootstrap check clean
.SECONDARY:
