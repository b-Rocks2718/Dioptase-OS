# Build the game in user mode with the test harness as init. No sound
# process is started, so music and the other demos stay off the test disk.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s
GAME = ../../../root/delve2
CRT = ../../../root/crt
CRT_ASMS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s)) \
	$(patsubst $(CRT)/%.c,build/crt_%.s,$(wildcard $(CRT)/*.c))
C_SRCS := $(filter-out $(GAME)/main.c,$(wildcard $(GAME)/*.c))
GAME_ASMS := $(wildcard $(GAME)/*.s) $(patsubst $(GAME)/%.c,build/%.s,$(C_SRCS))
HEADERS := $(wildcard $(GAME)/*.h $(CRT)/*.h)
REGIONS := home dawn shaft mine halls sea wood house small
DATA := pictures.tex icons.dat $(addsuffix .rgn,$(REGIONS))

.PHONY: all clean data FORCE
all: init data

data:
	mkdir -p ../delve2/data
	cp $(addprefix $(GAME)/data/,$(DATA)) $(GAME)/data/*.fig ../delve2/data/

init: $(CRT_ASMS) $(GAME_ASMS) build/init.s
	$(BASM) -bin -o $@ $^

# Recompile this one short file when switching between the smoke test and
# make delve2_guest.test DELVE2_ALL=1, which runs every recorded tour.
build/init.s: init.c $(HEADERS) Makefile $(CC) FORCE | build
	$(CC) $(FLAGS) $(if $(filter 1,$(DELVE2_ALL)),-DDELVE2_ALL=1) -o $@ $<

build/crt_%.s: $(CRT)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build/%.s: $(GAME)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build:
	mkdir -p $@

clean:
	rm -f init
	rm -rf build ../delve2
