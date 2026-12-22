# Default to the repo-local toolchain so direct `make` in this directory does
# not depend on env.sh or a runner-global PATH setup.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build

GAME = ../../../root/cleave
CRT = ../../../root/crt
CRT_ASM_SRCS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
CRT_C_ASMS := $(patsubst $(CRT)/%.c,$(GAME)/build/crt_%.gen.s,$(wildcard $(CRT)/*.c))
# The game's own modules, as they ship, without its start-up.
GAME_ASMS := $(patsubst $(GAME)/%.c,$(GAME)/build/%.s,$(filter-out $(GAME)/main.c,$(wildcard $(GAME)/*.c)))
OWN_ASMS := $(BUILD_DIR)/init.s $(BUILD_DIR)/refs.s $(BUILD_DIR)/ref_raster.s $(BUILD_DIR)/restless.s

.PHONY: all clean game

all: init

game:
	$(MAKE) -C $(GAME) CC="$(abspath $(CC))" BASM="$(abspath $(BASM))" \
	  OS_BCC_DEFINES="$(OS_BCC_DEFINES)"
	mkdir -p ../cleave
	rm -rf ../cleave/data
	cp -r $(GAME)/data ../cleave/data

init: game $(OWN_ASMS)
	$(BASM) -bin -o $@ $(CRT_ASM_SRCS) $(CRT_C_ASMS) $(wildcard $(GAME)/*.s) $(GAME_ASMS) $(OWN_ASMS)

GAME_SRCS := $(wildcard $(GAME)/*.h $(GAME)/*.c $(GAME)/tools/restless.* $(GAME)/tools/host/*_ref.c)
$(BUILD_DIR)/%.s: %.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s -o $@ $<

$(BUILD_DIR)/restless.s: $(GAME)/tools/restless.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -f init
	rm -rf $(BUILD_DIR) ../cleave
