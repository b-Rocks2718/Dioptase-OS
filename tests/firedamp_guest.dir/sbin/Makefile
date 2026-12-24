# Default to the repo-local toolchain so direct `make` in this directory does
# not depend on env.sh or a runner-global PATH setup.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build

GAME = ../../../root/firedamp
OWN_ASMS := $(BUILD_DIR)/init.s $(BUILD_DIR)/refs.s $(BUILD_DIR)/worlds.s

.PHONY: all clean game

all: init

game:
	$(MAKE) -C $(GAME) CC="$(abspath $(CC))" BASM="$(abspath $(BASM))" \
	  OS_BCC_DEFINES="$(OS_BCC_DEFINES)"
	mkdir -p ../firedamp
	rm -rf ../firedamp/data
	cp -r $(GAME)/data ../firedamp/data

# The game's own modules, as they ship and in their order, but for its main.
init: game $(OWN_ASMS)
	files="$$($(MAKE) -s --no-print-directory -C $(GAME) files)"; \
	$(BASM) -bin -o $@ $$(for f in $$files; do [ $$f = build/main.s ] || echo $(GAME)/$$f; done) $(OWN_ASMS)

GAME_SRCS := $(wildcard $(GAME)/*.h $(GAME)/*.c $(GAME)/tools/host/loops_host.c $(GAME)/tools/host/worlds.*)
$(BUILD_DIR)/%.s: %.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -f init
	rm -rf $(BUILD_DIR) ../firedamp
