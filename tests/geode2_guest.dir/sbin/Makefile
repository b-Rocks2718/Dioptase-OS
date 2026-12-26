# Link the guest like root/geode2, with the test as init instead of main.c.
# The recordings live in the test image. Only their worlds need to be copied.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s
GAME = ../../../root/geode2
CRT = ../../../root/crt
CRT_ASMS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s)) \
	$(patsubst $(CRT)/%.c,build/crt_%.s,$(wildcard $(CRT)/*.c))
C_SRCS := $(GAME)/render.c $(filter-out $(GAME)/render.c $(GAME)/main.c,$(wildcard $(GAME)/*.c))
GAME_ASMS := $(wildcard $(GAME)/*.s) $(patsubst $(GAME)/%.c,build/%.s,$(C_SRCS))
HEADERS := $(wildcard $(GAME)/*.h $(CRT)/*.h)
WORLDS := $(patsubst ../records/%.rep,%.geo,$(wildcard ../records/*.rep))
DATA := textures.dat models.dat icons.dat held.dat $(WORLDS)

.PHONY: all clean data
all: init data

data:
	mkdir -p ../geode2/data
	cp $(addprefix $(GAME)/data/,$(DATA)) ../geode2/data/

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
	rm -rf build ../geode2
