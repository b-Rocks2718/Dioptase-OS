# Default to the repo-local toolchain so direct `make` in this directory does
# not depend on env.sh or a runner-global PATH setup.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build

GAME = ../../../root/cleave2
CRT = ../../../root/crt
CRT_ASM_SRCS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
CRT_C_ASMS := $(patsubst $(CRT)/%.c,$(BUILD_DIR)/crt_%.s,$(wildcard $(CRT)/*.c))
# The game's simulation and renderer, as they ship.
PARTS := raster fx tables plat level surf scene clefts body world player beam \
  models shape things figure props crystal tool
GAME_ASMS := $(patsubst %,$(BUILD_DIR)/%.s,$(PARTS) restless)
OWN_ASMS := $(BUILD_DIR)/init.s $(BUILD_DIR)/refs.s $(BUILD_DIR)/ref_raster.s
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -s

# Regions it runs through, with their recordings, and what the renderer reads.
REGIONS := lab_size lab_carry lab_down lab_still lab_fork lab_sight
DATA := walls.dat decals.dat things.dat tool.dat props.dat sky0.dat $(addsuffix .lvl,$(REGIONS)) $(addsuffix .dem,$(REGIONS))

.PHONY: all clean data

all: init data

data:
	mkdir -p ../cleave2/data
	cp $(addprefix $(GAME)/data/,$(DATA)) ../cleave2/data/

init: $(CRT_C_ASMS) $(GAME_ASMS) $(OWN_ASMS) $(wildcard $(GAME)/*.s)
	$(BASM) -bin -o $@ $(CRT_ASM_SRCS) $(CRT_C_ASMS) $(wildcard $(GAME)/*.s) $(GAME_ASMS) $(OWN_ASMS)

GAME_SRCS := $(wildcard $(GAME)/*.h $(GAME)/*.c $(GAME)/tools/restless.* $(GAME)/tools/host/*_ref.c)
$(BUILD_DIR)/%.s: %.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/crt_%.s: $(CRT)/%.c Makefile $(CC) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/restless.s: $(GAME)/tools/restless.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR)/%.s: $(GAME)/%.c Makefile $(CC) $(GAME_SRCS) | $(BUILD_DIR)
	$(CC) $(FLAGS) -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -f init
	rm -rf $(BUILD_DIR) ../cleave2
