# Default to the repo-local toolchain so direct `make` in this directory does
# not depend on env.sh or a runner-global PATH setup.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build

GAME = ../../../root/cleave2
# The first game, whose song at its fullest is what the sound of this one may
# cost at most: /sbin/cleave1 plays it and says how much that was.
OLD = ../../../root/cleave
CRT = ../../../root/crt
CRT_ASM_SRCS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
CRT_C_ASMS := $(patsubst $(CRT)/%.c,$(BUILD_DIR)/crt_%.s,$(wildcard $(CRT)/*.c))
# The sound as it ships, and the modules it needs.
PARTS := fx tables plat mix synth voice audio
GAME_ASMS := $(patsubst %,$(BUILD_DIR)/%.s,$(PARTS))
OLD_ASMS := $(patsubst %,$(BUILD_DIR)/old_%.s,fx tables plat mix synth voice)
OWN_ASMS := $(BUILD_DIR)/init.s $(BUILD_DIR)/refs.s
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s

.PHONY: all clean data

all: init cleave1 data

# The files the sound is made from go where synth_init looks for them.
data:
	mkdir -p ../cleave2/data ../cleave/data
	cp $(GAME)/data/voice.dat $(GAME)/data/music.dat ../cleave2/data/
	cp $(OLD)/data/voice.dat $(OLD)/data/music.dat ../cleave/data/

init: $(CRT_C_ASMS) $(GAME_ASMS) $(OWN_ASMS) $(GAME)/mix.s
	$(BASM) -bin -o $@ $(CRT_ASM_SRCS) $(CRT_C_ASMS) $(GAME)/mix.s $(GAME_ASMS) $(OWN_ASMS)

cleave1: $(CRT_C_ASMS) $(OLD_ASMS) $(BUILD_DIR)/old.s $(OLD)/mix.s
	$(BASM) -bin -o $@ $(CRT_ASM_SRCS) $(CRT_C_ASMS) $(OLD)/mix.s $(OLD_ASMS) $(BUILD_DIR)/old.s

GAME_SRCS := $(wildcard $(GAME)/*.h $(GAME)/*.c $(GAME)/tools/host/mix_ref.c)
OLD_SRCS := $(wildcard $(OLD)/*.h $(OLD)/*.c)

$(BUILD_DIR)/%.s: %.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/old.s: old.c Makefile $(CC) $(OLD_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/crt_%.s: $(CRT)/%.c Makefile $(CC) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/old_%.s: $(OLD)/%.c Makefile $(CC) $(OLD_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/%.s: $(GAME)/%.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -f init cleave1
	rm -rf $(BUILD_DIR) ../cleave2 ../cleave
