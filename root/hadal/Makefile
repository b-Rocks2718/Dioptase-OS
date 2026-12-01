VERSION ?= release
TOOLCHAIN_ROOT ?= $(abspath ../../..)
CC = $(TOOLCHAIN_ROOT)/Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)/Dioptase-Assembler/build/$(VERSION)/basm
HOST_CC ?= cc
PYTHON ?= python3
BCC_FLAGS := $(filter-out -opt,$(OS_BCC_DEFINES)) -opt
CRT := ../crt
BUILD := build
PROGRAM := ../sbin/hadal
CRT_HEADERS := $(wildcard $(CRT)/*.h $(CRT)/*/*.h)
CRT_SOURCES := $(wildcard $(CRT)/*.c)
START := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
PROOFS := $(BUILD)/proof.s $(BUILD)/lamps.s
OBJECTS := $(patsubst $(CRT)/%.c,$(BUILD)/crt_%.s,$(CRT_SOURCES)) \
           $(patsubst %.c,$(BUILD)/%.s,$(wildcard *.c)) $(PROOFS)
ROMS := art/backglass.rom art/playfield.rom art/vault.rom art/meridian.rom art/garden.rom art/postcards.rom art/flippers.rom art/groove.rom art/undertow.rom art/salvage.rom art/bellows.rom art/strikes.rom

.PHONY: all play test art FORCE clean
all: $(PROGRAM)

$(PROGRAM): $(START) $(OBJECTS) blit.s $(BUILD)/rom.s $(BASM) Makefile | ../sbin
	$(BASM) -bin -o $@ $(START) $(OBJECTS) blit.s $(BUILD)/rom.s

$(BUILD)/%.s: %.c $(wildcard *.h) $(CRT_HEADERS) $(BUILD)/flags $(CC) | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/screen.s: alphabet.inc
$(BUILD)/table.s: rails.inc
$(BUILD)/sites.s: $(wildcard *_rails.inc *pops.inc)

$(PROOFS): $(BUILD)/%.s: tests/%.c cabinet.h hadal.h $(BUILD)/flags $(CC) | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/crt_%.s: $(CRT)/%.c $(CRT_HEADERS) $(BUILD)/flags $(CC) | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/rom.s: $(ROMS) tools/pack.py Makefile | $(BUILD)
	$(PYTHON) tools/pack.py $(ROMS) > $@.tmp
	mv $@.tmp $@

$(BUILD)/flags: FORCE | $(BUILD)
	@echo '$(BCC_FLAGS)' | cmp -s - $@ || echo '$(BCC_FLAGS)' > $@

$(CC):
	$(MAKE) -C $(TOOLCHAIN_ROOT)/Dioptase-Languages/Dioptase-C-Compiler $(VERSION)

$(BASM):
	$(MAKE) -C $(TOOLCHAIN_ROOT)/Dioptase-Assembler $(VERSION)

$(BUILD) ../sbin:
	mkdir -p $@

# Boot just the cabinet and retain its own score volume between clean shutdowns.
play: $(PROGRAM)
	mkdir -p ../../build/hadal-cabinet/sbin ../../build/hadal-cabinet/hadal
	cp $(PROGRAM) ../../build/hadal-cabinet/sbin/init
	$(MAKE) -C ../.. run ROOTFS_DIR=build/hadal-cabinet ROOT_PROGRAM_DIRS=

test: | $(BUILD)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -o $(BUILD)/proof table.c sites.c pilot.c tests/proof.c tests/host.c
	./$(BUILD)/proof
	$(PYTHON) tests/lettering.py

# Normal builds use the checked-in ROMs. Only rebuilding the plates requires Pillow.
art:
	$(PYTHON) tools/engrave.py
	$(PYTHON) tools/score.py

clean:
	rm -rf $(BUILD)
	rm -f $(PROGRAM)
