VERSION ?= release
STACK := $(abspath ../../..)
CC = $(STACK)/Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(STACK)/Dioptase-Assembler/build/$(VERSION)/basm
HOST_CC ?= cc
PYTHON ?= python3
FLAGS := $(filter-out -opt,$(OS_BCC_DEFINES)) -opt
CRT := ../crt
START := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
HEADERS := $(wildcard *.h $(CRT)/*.h $(CRT)/*/*.h)
OBJECTS := $(patsubst $(CRT)/%.c,build/crt_%.s,$(wildcard $(CRT)/*.c)) \
           $(patsubst %.c,build/%.s,$(wildcard *.c))
GAME := ../sbin/redsilk
CORE := duel.c music.c video.c game.c screens.c proof.c

.PHONY: all clean test art FORCE
all: $(GAME) silk.dat

$(GAME): $(START) $(OBJECTS) blit.s Makefile $(BASM) | ../sbin
	$(BASM) -bin -o $@ $(START) $(OBJECTS) blit.s

build/%.s: %.c $(HEADERS) $(CC) build/flags | build
	$(CC) $(FLAGS) -s -o $@ $<

build/crt_%.s: $(CRT)/%.c $(HEADERS) $(CC) build/flags | build
	$(CC) $(FLAGS) -s -o $@ $<

build/flags: FORCE | build
	@echo '$(FLAGS)' | cmp -s - $@ || echo '$(FLAGS)' > $@

$(CC):
	$(MAKE) -C $(STACK)/Dioptase-Languages/Dioptase-C-Compiler $(VERSION)

$(BASM):
	$(MAKE) -C $(STACK)/Dioptase-Assembler $(VERSION)

build ../sbin:
	mkdir -p $@

# Only regenerating the checked-in atlas requires Pillow.
art:
	$(PYTHON) tools/press.py

test: build/proof silk.dat
	./build/proof

build/proof: $(CORE) tests/host.c $(HEADERS) Makefile | build
	$(HOST_CC) -std=c11 -DHOST -Wall -Wextra -Werror -fno-strict-aliasing -O2 -I. $(CORE) tests/host.c -o $@

clean:
	rm -rf build
	rm -f $(GAME)
