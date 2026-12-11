# Phalanx BB, a UCI chess engine: Stockfish 19's search with Phalanx XXV's evaluation
# Copyright (C) 2004-2026 The Stockfish developers (see AUTHORS file); Phalanx (C) 1997-2016 Dusan Dobes
#
# This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
# License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
# later version. It is distributed WITHOUT ANY WARRANTY; see the GNU General Public License (Copying.txt).
#
# A plain GNU Make file for Linux, macOS, Windows (MSYS2 / MinGW-w64) and the BSDs; it replaces Stockfish's, which
# mostly deals with NNUE networks and SIMD code that this engine does not have. Usage: `make help`.

### ---------------------------------------------------------------- what to build
EXE_NAME = phalanx-bb

# ARCH: native (default: this computer's CPU), x86-64 (any 64-bit x86), x86-64-popcnt (SSE4.2 + POPCNT, most PCs
# since 2009), x86-64-bmi2 (+ PEXT: Intel Haswell and later, AMD Zen 3 and later), armv8 (64-bit ARM, Linux /
# Android / Windows), apple-silicon (Apple M1 and later), general-64, general-32 (no CPU-specific code).
ARCH ?= native

### ---------------------------------------------------------------- operating system and compiler
# Windows: the OS variable of cmd/PowerShell, or uname in MSYS2 / MinGW / Cygwin shells
KERNEL := $(shell uname -s 2>/dev/null)
ifeq ($(OS),Windows_NT)
	target_windows = yes
endif
ifneq (,$(filter MINGW% MSYS% CYGWIN%,$(KERNEL)))
	target_windows = yes
endif
ifeq ($(target_windows),yes)
	KERNEL := Windows
endif
ifeq ($(COMP),mingw)
	target_windows = yes
endif

ifeq ($(target_windows),yes)
	EXE = $(EXE_NAME).exe
else
	EXE = $(EXE_NAME)
endif

# COMP: gcc, clang or mingw (cross-compiling for Windows); default: clang on macOS and the BSDs, else gcc
ifeq ($(COMP),)
	ifneq (,$(filter $(KERNEL),Darwin FreeBSD OpenBSD))
		COMP = clang
	else
		COMP = gcc
	endif
endif
ifeq ($(COMP),gcc)
	CXX ?= g++
	ifeq ($(CXX),c++)
		CXX = g++
	endif
endif
ifeq ($(COMP),clang)
	CXX = clang++
endif
ifeq ($(COMP),mingw)
	CXX = x86_64-w64-mingw32-g++
endif

### ---------------------------------------------------------------- sources
SRCS = benchmark.cpp bitboard.cpp evaluate.cpp main.cpp misc.cpp movegen.cpp movepick.cpp position.cpp \
	search.cpp thread.cpp timeman.cpp tt.cpp uci.cpp ucioption.cpp tune.cpp syzygy/tbprobe.cpp engine.cpp \
	score.cpp memory.cpp attacks.cpp phalanx/phalanx_eval.cpp
HEADERS = $(wildcard *.h) syzygy/tbprobe.h phalanx/phalanx_eval.h phalanx/phalanx_tables.inc
OBJS = $(notdir $(SRCS:.cpp=.o))
VPATH = syzygy:phalanx

### ---------------------------------------------------------------- flags
CXXFLAGS = -std=c++17 -O3 -DNDEBUG -Wall -Wcast-qual -fno-exceptions -funroll-loops $(EXTRACXXFLAGS)
LDFLAGS  = $(EXTRALDFLAGS)

ifeq ($(ARCH),native)
	ifeq ($(KERNEL),Darwin)
		ifeq ($(shell uname -m),arm64)
			ARCH_FLAGS = -mcpu=apple-m1
		else
			ARCH_FLAGS = -march=native
		endif
	else
		ARCH_FLAGS = -march=native
	endif
	ARCH_DEFS = -DIS_64BIT -DUSE_POPCNT
endif
ifeq ($(ARCH),x86-64)
	ARCH_FLAGS = -m64 -msse2
	ARCH_DEFS  = -DIS_64BIT
endif
ifeq ($(ARCH),x86-64-popcnt)
	ARCH_FLAGS = -m64 -msse4.2 -mpopcnt
	ARCH_DEFS  = -DIS_64BIT -DUSE_POPCNT
endif
ifeq ($(ARCH),x86-64-bmi2)
	ARCH_FLAGS = -m64 -msse4.2 -mpopcnt -mbmi -mbmi2
	ARCH_DEFS  = -DIS_64BIT -DUSE_POPCNT -DUSE_PEXT
endif
ifeq ($(ARCH),armv8)
	ARCH_FLAGS = -march=armv8-a
	ARCH_DEFS  = -DIS_64BIT -DUSE_POPCNT
endif
ifeq ($(ARCH),apple-silicon)
	ARCH_FLAGS = -arch arm64 -mcpu=apple-m1 -mmacosx-version-min=11.0
	ARCH_DEFS  = -DIS_64BIT -DUSE_POPCNT
	LDFLAGS   += -arch arm64 -mmacosx-version-min=11.0
endif
ifeq ($(ARCH),general-64)
	ARCH_DEFS = -DIS_64BIT
endif
ifeq ($(ARCH),general-32)
	ARCH_FLAGS = -m32
	ARCH_DEFS  = -DNO_PREFETCH
	LDFLAGS   += -m32
endif
ifeq ($(ARCH_DEFS)$(filter general-64 general-32,$(ARCH)),)
$(error Unknown ARCH '$(ARCH)': see `make help`)
endif
CXXFLAGS += $(ARCH_FLAGS) $(ARCH_DEFS) -DARCH=$(ARCH)

# link-time optimisation (clang outside macOS needs the lld linker for it; LTO=no switches it off)
LTO ?= yes
ifeq ($(LTO),yes)
	ifeq ($(COMP),clang)
		ifeq ($(KERNEL),Darwin)
			CXXFLAGS += -flto=full
		else ifneq ($(shell command -v ld.lld 2>/dev/null),)
			CXXFLAGS += -flto=full
			LDFLAGS  += -fuse-ld=lld
		endif
	else
		CXXFLAGS += -flto=auto
	endif
endif
LDFLAGS += $(CXXFLAGS)

# threads and system libraries (as Stockfish's Makefile: static on Windows, librt on Linux, libatomic for 32 bits)
ifeq ($(target_windows),yes)
	LDFLAGS += -static -lpthread
else
	LDFLAGS += -lpthread
	ifeq ($(KERNEL),Linux)
		LDFLAGS += -lrt
	endif
endif
ifeq ($(ARCH),general-32)
	ifneq ($(KERNEL),Darwin)
		LDFLAGS += -latomic
	endif
endif

# version shown by "uci": the git commit when built from a git checkout, else the build date
GIT_SHA := $(shell git rev-parse HEAD 2>/dev/null | cut -c 1-8)
ifneq ($(GIT_SHA),)
	CXXFLAGS += -DGIT_SHA=$(GIT_SHA)
endif
GIT_DATE := $(shell git log -1 --date=format:"%Y%m%d" --format="%ad" 2>/dev/null)
ifneq ($(GIT_DATE),)
	CXXFLAGS += -DGIT_DATE=$(GIT_DATE)
endif

### ---------------------------------------------------------------- targets
.PHONY: all build help clean strip install bench

all: build

build: $(EXE)

$(EXE): $(OBJS)
	$(CXX) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.cpp $(HEADERS) Makefile
	$(CXX) $(CXXFLAGS) -c -o $@ $<

# "bench" prints the node count; it must be the one in the README (Bench:) for an unchanged engine
bench: build
	./$(EXE) bench

strip: build
	strip $(EXE)

PREFIX ?= /usr/local
install: build
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp $(EXE) $(DESTDIR)$(PREFIX)/bin/

clean:
	rm -f $(EXE_NAME) $(EXE_NAME).exe *.o

help:
	@echo "make [build] [ARCH=...] [COMP=...]   build ./$(EXE)"
	@echo ""
	@echo "ARCH = native          this computer's CPU (default)"
	@echo "       x86-64          any 64-bit x86 CPU"
	@echo "       x86-64-popcnt   64-bit x86 with SSE4.2 and POPCNT (most PCs since 2009)"
	@echo "       x86-64-bmi2     + BMI2 / PEXT (Intel Haswell+, AMD Zen 3+)"
	@echo "       armv8           64-bit ARM (Linux, Android, Windows on ARM)"
	@echo "       apple-silicon   Apple M1 and later"
	@echo "       general-64      64-bit, no CPU-specific code"
	@echo "       general-32      32-bit, no CPU-specific code"
	@echo "COMP = gcc | clang | mingw (cross-compile for Windows); default clang on macOS/BSD, gcc elsewhere"
	@echo "LTO  = yes (default) | no"
	@echo "Other targets: bench (build, then print the bench node count), strip, install (PREFIX=/usr/local), clean"
	@echo "Examples: make -j build      make -j build ARCH=x86-64-bmi2      (Windows, MSYS2 MinGW64) mingw32-make -j build"
