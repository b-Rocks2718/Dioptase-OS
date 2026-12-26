# Default to the repo-local toolchain so direct `make` in this directory does
# not depend on env.sh or a runner-global PATH setup.
VERSION ?= release
# Optional -D flags from the top-level OS Makefile (e.g. -DOS_RELEASE=1).
OS_BCC_DEFINES ?=
# Root programs are always compiled with bcc's optimizer, whether built here
# or through the top-level root-sbin target (which may pass -opt in
# OS_BCC_DEFINES as well). Compiled assembly depends on the bcc binary and on
# these flags (BCC_STAMP below), so a compiler or flag change rebuilds it.
BCC_FLAGS := $(filter-out -opt,$(OS_BCC_DEFINES)) -opt
TOOLCHAIN_ROOT ?= ../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
BUILD_DIR = build
BCC_STAMP := $(BUILD_DIR)/bcc_flags
PROGRAM ?= $(notdir $(CURDIR))
SBIN_DIR := ../sbin
PROGRAM_OUTPUT := $(SBIN_DIR)/$(PROGRAM)

# root/<program> is one level shallower than tests/<name>.dir/sbin.
CRT_DIR = ../crt
CRT_STARTUP_SRC := $(CRT_DIR)/crt0.s
CRT_ASM_SRCS := $(wildcard $(CRT_DIR)/*.s)
CRT_C_SRCS := $(wildcard $(CRT_DIR)/*.c)
CRT_C_ASMS := $(patsubst $(CRT_DIR)/%.c,$(BUILD_DIR)/crt_%.gen.s,$(CRT_C_SRCS))
# Keep crt0.s first so _start becomes the entry point in the flat binary.
CRT_ASM_SRCS_ORDERED := $(CRT_STARTUP_SRC) \
	$(filter-out $(CRT_STARTUP_SRC),$(CRT_ASM_SRCS))

# raster.c comes first, next to span.s and walk.s: the workers run little else,
# and the fewer pages of code that is, the more of the 16 TLB entries are left
# for data.
C_SRCS := raster.c $(filter-out raster.c,$(wildcard *.c))
HEADERS := $(wildcard *.h)
C_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(C_SRCS))
LOCAL_ASM_SRCS := $(wildcard *.s)
LINK_ASM_SRCS := $(CRT_ASM_SRCS_ORDERED) $(CRT_C_ASMS) $(LOCAL_ASM_SRCS) $(C_ASMS)

.PHONY: all clean $(PROGRAM)

all: $(PROGRAM)

$(PROGRAM): $(PROGRAM_OUTPUT)
	@:

# Compile each C source to assembly under build/ and place the final binary in
# ../sbin/ so the root filesystem keeps executables separate from sources.
$(PROGRAM_OUTPUT): $(LINK_ASM_SRCS) Makefile | $(BUILD_DIR) $(SBIN_DIR)
	$(BASM) -bin -o $@ $(LINK_ASM_SRCS)

$(BUILD_DIR)/%.s: %.c $(HEADERS) Makefile $(CC) $(BCC_STAMP) | $(BUILD_DIR)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD_DIR)/crt_%.gen.s: $(CRT_DIR)/%.c Makefile $(CC) $(BCC_STAMP) | $(BUILD_DIR)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

# The bcc flags the generated assembly was built with. make compares only
# timestamps, so assembly from an earlier build with other flags (say, without
# -opt) would otherwise be reused silently; this file changes, and the
# assembly that depends on it is rebuilt, only when BCC_FLAGS changes.
$(BCC_STAMP): FORCE | $(BUILD_DIR)
	@echo '$(BCC_FLAGS)' | cmp -s - $@ || echo '$(BCC_FLAGS)' > $@

.PHONY: FORCE
FORCE:

$(BUILD_DIR):
	mkdir -p $@

$(SBIN_DIR):
	mkdir -p $@

# On the development machine: the program that builds regions and bakes their
# light, one that plays them without a guest (tools/host/play.c), one that does
# so at random, looking for trouble (tools/host/roam.c), and one that looks for
# ways to the end nobody intended (tools/host/seek.c). `make regions`
# makes data/*.lvl anew from tools/realms/*.py, solves each from its script and
# records that as data/*.dem; with full light it takes minutes.
HOST_DIR := $(BUILD_DIR)/host
HOST_SRCS := fx.c tables.c level.c surf.c scene.c raster.c clefts.c body.c world.c \
	player.c beam.c models.c shape.c things.c figure.c props.c crystal.c tool.c \
	tools/host/span_ref.c tools/host/walk_ref.c tools/host/plat_host.c tools/host/stage.c
SEEK_SRCS := $(addprefix tools/host/,seek_state.c seek_act.c seek_map.c seek_plan.c seek_tell.c seek.c)
.PHONY: host regions names
host: names
	mkdir -p $(HOST_DIR)
	gcc -O2 -fopenmp -Wall -o $(HOST_DIR)/mklevel tools/mklevel.c -lm
	tools/host/build.sh $(HOST_DIR)/play $(HOST_SRCS) tools/host/play.c
	tools/host/build.sh $(HOST_DIR)/roam $(HOST_SRCS) tools/restless.c tools/host/roam.c
	tools/host/build.sh $(HOST_DIR)/seek $(HOST_SRCS) tools/restless.c $(SEEK_SRCS)
	tools/host/build.sh $(HOST_DIR)/cross $(HOST_SRCS) regions.c tools/host/cross.c
	tools/host/build.sh $(HOST_DIR)/tour $(HOST_SRCS) regions.c tools/host/tour.c

# bcc takes the last of two definitions of a name without a word. gcc complains.
names:
	@! for f in *.c; do gcc -m32 -fsyntax-only -ffreestanding -fno-builtin $$f 2>&1; done | grep "redefined"

regions: host
	python3 tools/regions.py

clean:
	rm -f $(PROGRAM) $(PROGRAM_OUTPUT)
	rm -rf $(BUILD_DIR)
