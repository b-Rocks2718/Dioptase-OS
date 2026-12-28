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
# The seldom used half of the game stands in front, as in its own Makefile.
include $(GAME)/far.mk
FAR_SRCS := $(filter $(C_SRCS),$(wildcard $(addprefix $(GAME)/,$(FAR_WILD))) $(addprefix $(GAME)/,$(FAR_NAMES)))
FAR_ASMS := $(patsubst $(GAME)/%.c,build/%.s,$(FAR_SRCS))
GAME_ASMS := $(wildcard $(GAME)/*.s) $(filter-out $(FAR_ASMS),$(patsubst $(GAME)/%.c,build/%.s,$(C_SRCS)))
HEADERS := $(wildcard $(GAME)/*.h $(CRT)/*.h)
WORLDS := $(patsubst ../records/%.rep,%.geo,$(wildcard ../records/*.rep))
DATA := textures.dat models.dat icons.dat held.dat sand.dat sandicons.dat $(WORLDS)

.PHONY: all clean data
all: init data

data:
	mkdir -p ../geode2/data
	cp $(addprefix $(GAME)/data/,$(DATA)) ../geode2/data/

init: $(CRT)/crt0.s $(FAR_ASMS) build/init.s $(filter-out $(CRT)/crt0.s,$(CRT_ASMS)) $(GAME_ASMS)
	$(BASM) -bin -o $@ $^

build/init.s: init.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -far-data -o $@ $<

build/crt_%.s: $(CRT)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

$(FAR_ASMS): FAR_FLAG = -far-data
build/%.s: $(GAME)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) $(FAR_FLAG) -o $@ $<

build:
	mkdir -p $@

clean:
	rm -f init
	rm -rf build ../geode2
