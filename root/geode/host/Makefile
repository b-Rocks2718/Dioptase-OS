# Host test harness: builds GEODE's portable C modules with the host compiler.
# Not part of the Dioptase build; run `make -C host` by hand.
CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Wno-unused-parameter -DGEODE_HOST
SRCS := $(wildcard *.c) ../world.c ../gen.c ../light.c ../tables.c ../render.c ../circuit.c \
	../player.c ../ui.c ../ui_data.c ../hud.c
OUT := build/geode_host

$(OUT): $(SRCS) ../geode.h ../game.h ../hud.h ../ui.h ../ui_data.h ../gfx_defs.h ../plat.h ../assets_gen.h
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ $(SRCS) -lm

clean:
	rm -rf build

.PHONY: clean
