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
# The loops in assembly are followed by what else runs for every cell of a picture: the
# fewer pages of code that is, the more of the 16 TLB entries are left for data.
FIRST_SRCS := shade.c light.c world.c sim.c state.c skin.c scene.c
C_SRCS := $(FIRST_SRCS) $(filter-out $(FIRST_SRCS),$(wildcard *.c))
HEADERS := $(wildcard *.h)
C_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(C_SRCS))
LOCAL_ASM_SRCS := $(wildcard *.s)
# A program reads and writes its numbers with instructions that reach 1 MiB, and those
# numbers lie behind all of its code, in the order of the files: whatever comes first
# has them farthest away. The code of seven strata is longer than that. So the files at
# the front are built with -far-data, which takes one instruction more for each number and
# reaches 2 MiB: files that name few numbers for their length, most of them creatures.
# The C runtime's come first of all, those of them that have no numbers.
FAR_SRCS := look.c ui.c hero.c crucible_sets.c voice.c $(wildcard stratum*_beasts.c stratum*_foes.c) \
  stratum3.c stratum3_works.c stratum6_choir.c
NUMBERLESS := $(filter $(patsubst %,$(BUILD_DIR)/crt_%.gen.s,atomic ctype debug print stdio string sys),$(CRT_C_ASMS))
FRONT := $(NUMBERLESS) $(patsubst %.c,$(BUILD_DIR)/%.s,$(FAR_SRCS))
LINK_ASM_SRCS := $(CRT_STARTUP_SRC) $(FRONT) $(LOCAL_ASM_SRCS) $(filter-out $(FRONT),$(C_ASMS) $(filter-out $(CRT_STARTUP_SRC),$(CRT_ASM_SRCS)) $(CRT_C_ASMS))

# All that does not run for every creature or cell of a picture is optimized as well, but
# keeps its small functions in one place each: that takes 3 % off the whole program.
SMALL_SRCS := $(wildcard stratum*.c deep*.c crucible*.c) screens.c save.c rival.c wager.c
SMALL_FLAGS = $(filter-out -opt,$(BCC_FLAGS)) -constant-fold -dead-code -copy-prop -common-subexpr -dead-store -loop-rotate -tail-call -reg-alloc -if-convert

.PHONY: all clean files $(PROGRAM)

all: $(PROGRAM)

# The same files in the same order, for a test that has a beginning of its own.
files:
	@echo $(LINK_ASM_SRCS)

$(PROGRAM): $(PROGRAM_OUTPUT)
	@:

# Compile each C source to assembly under build/ and place the final binary in
# ../sbin/ so the root filesystem keeps executables separate from sources.
# Two tests link these files too and may have them made at the same time (make -j): so
# everything is written under a name of its own ($$$$ is the number of the shell) and
# moved into place when it is complete.
$(PROGRAM_OUTPUT): $(LINK_ASM_SRCS) Makefile | $(BUILD_DIR) $(SBIN_DIR)
	$(BASM) -bin -o $@.$$$$ $(LINK_ASM_SRCS) && mv $@.$$$$ $@

$(patsubst %.c,$(BUILD_DIR)/%.s,$(SMALL_SRCS)): FILE_FLAGS = $(SMALL_FLAGS)
$(patsubst %.c,$(BUILD_DIR)/%.s,$(FAR_SRCS)): FAR_FLAG = -far-data

$(BUILD_DIR)/%.s: %.c $(HEADERS) Makefile $(CC) $(BCC_STAMP) | $(BUILD_DIR)
	$(CC) $(or $(FILE_FLAGS),$(BCC_FLAGS)) $(FAR_FLAG) -s -o $@.$$$$ $< && mv $@.$$$$ $@

$(BUILD_DIR)/crt_%.gen.s: $(CRT_DIR)/%.c Makefile $(CC) $(BCC_STAMP) | $(BUILD_DIR)
	$(CC) $(BCC_FLAGS) -s -o $@.$$$$ $< && mv $@.$$$$ $@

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

clean:
	rm -f $(PROGRAM) $(PROGRAM_OUTPUT)
	rm -rf $(BUILD_DIR)
