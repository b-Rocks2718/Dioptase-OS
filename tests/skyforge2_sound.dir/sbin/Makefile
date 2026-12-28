# Build the SKYFORGE 2 guest sound verification program and stage music.dat and voice.dat.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build

GAME = ../../../root/skyforge2
CRT = ../../../root/crt
CRT_ASM_SRCS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
CRT_C_ASMS := $(patsubst $(CRT)/%.c,$(BUILD_DIR)/crt_%.s,$(wildcard $(CRT)/*.c))
PARTS := fx plat mix synth audio
GAME_ASMS := $(patsubst %,$(BUILD_DIR)/%.s,$(PARTS))
OWN_ASMS := $(BUILD_DIR)/init.s $(BUILD_DIR)/refs.s
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s

.PHONY: all clean data

all: init data

data:
	mkdir -p ../skyforge2/data
	cp $(GAME)/data/music.dat ../skyforge2/data/
	cp $(GAME)/data/voice.dat ../skyforge2/data/

init: $(CRT_C_ASMS) $(GAME_ASMS) $(OWN_ASMS) $(GAME)/mix.s
	$(BASM) -bin -o $@ $(CRT_ASM_SRCS) $(CRT_C_ASMS) $(GAME)/mix.s $(GAME_ASMS) $(OWN_ASMS)

GAME_SRCS := $(wildcard $(GAME)/mix.h $(GAME)/mix.c $(GAME)/audio.h $(GAME)/audio.c $(GAME)/synth.c $(GAME)/plat.h $(GAME)/plat.c $(GAME)/fx.h $(GAME)/fx.c)

$(BUILD_DIR)/%.s: %.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/crt_%.s: $(CRT)/%.c Makefile $(CC) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/%.s: $(GAME)/%.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -f init
	rm -rf $(BUILD_DIR) ../skyforge2
