# Default to the repo-local toolchain so direct `make` in this directory does
# not depend on env.sh or a runner-global PATH setup.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build

GAME = ../../../root/firedamp
# For a recipe's shell: the C runtime's and the game's own modules, as they ship and
# in the order the game links them, but for its main. The order decides how far the
# code at the start of the program lies from the statics at its end, which lw and sw
# reach only within 1 MiB: in any other order this program does not fit.
LINK_ASMS = $$(for f in $$($(MAKE) -s --no-print-directory -C $(GAME) files); do [ $$f = build/main.s ] || echo $(GAME)/$$f; done)
GAME_SRCS := $(wildcard $(GAME)/*.h $(GAME)/*.c $(GAME)/tools/host/mix_host.c)
OWN_ASMS := $(BUILD_DIR)/init.s $(BUILD_DIR)/refs.s
# The same program built with -DSOUND_COST, which only plays, for the
# emulator's profile (root/firedamp/tools/sound/cost.sh); cost.hex names its
# functions for --user-symbols. COST_DEFINES may choose the piece
# (-DCOST_MUSIC=n); cost.sh removes build/cost.s when it changes them.
COST_ASMS := $(BUILD_DIR)/cost.s $(BUILD_DIR)/refs.s
COST_DEFINES ?=
# And built with -DSOUND_MINUTE, which plays /firedamp/minute.txt while the
# emulator records the device (root/firedamp/tools/sound/minute.sh).
MINUTE_ASMS := $(BUILD_DIR)/minute.s $(BUILD_DIR)/refs.s

.PHONY: all clean game cost minute

all: init

# The game is built as it ships; its data goes where synth_init looks for it
# (/firedamp/data on the guest's disk).
game:
	$(MAKE) -C $(GAME) CC="$(abspath $(CC))" BASM="$(abspath $(BASM))" \
	  OS_BCC_DEFINES="$(OS_BCC_DEFINES)"
	mkdir -p ../firedamp
	rm -rf ../firedamp/data
	cp -r $(GAME)/data ../firedamp/data

init: game $(OWN_ASMS)
	$(BASM) -bin -o $@ $(LINK_ASMS) $(OWN_ASMS)

cost: game $(COST_ASMS)
	$(BASM) -bin -o $(BUILD_DIR)/cost $(LINK_ASMS) $(COST_ASMS)
	$(BASM) -g -o $(BUILD_DIR)/cost.hex $(LINK_ASMS) $(COST_ASMS)

$(BUILD_DIR)/cost.s: init.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(filter-out -opt,$(OS_BCC_DEFINES)) -DSOUND_COST $(COST_DEFINES) -opt -s -o $@ $<

minute: game $(MINUTE_ASMS)
	$(BASM) -bin -o $(BUILD_DIR)/minute $(LINK_ASMS) $(MINUTE_ASMS)

$(BUILD_DIR)/minute.s: init.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(filter-out -opt,$(OS_BCC_DEFINES)) -DSOUND_MINUTE -opt -s -o $@ $<

$(BUILD_DIR)/%.s: %.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -f init
	rm -rf $(BUILD_DIR) ../firedamp
