# Build OVERDRIVE 2 in user mode with the deterministic guest check as init.
# No sound process or worker forks are started, so music, films, and replay
# ghosts stay off the test disk.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s
GAME = ../../../root/overdrive2
CRT = ../../../root/crt
CRT_ASMS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s)) \
	$(patsubst $(CRT)/%.c,build/crt_%.s,$(wildcard $(CRT)/*.c))
C_SRCS := $(filter-out $(GAME)/main.c $(GAME)/play.c,$(wildcard $(GAME)/*.c))
GAME_ASMS := $(wildcard $(GAME)/*.s) $(patsubst $(GAME)/%.c,build/%.s,$(C_SRCS))
HEADERS := $(wildcard $(GAME)/*.h $(CRT)/*.h)
REGIONS := coast city harbour flats pass tide ring
TRACKS := gp_test gp_signal
DATA := pictures.tex icons.dat lines.txt $(addsuffix .road,$(REGIONS) $(TRACKS))

.PHONY: all clean data
all: init data

data:
	mkdir -p ../overdrive2/data
	cp $(addprefix $(GAME)/data/,$(DATA)) $(GAME)/data/*.fig $(GAME)/data/film*.flm ../overdrive2/data/

init: $(CRT_ASMS) $(GAME_ASMS) build/init.s
	$(BASM) -bin -o $@ $^

build/init.s: init.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build/crt_%.s: $(CRT)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build/%.s: $(GAME)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build:
	mkdir -p $@

clean:
	rm -f init
	rm -rf build ../overdrive2
