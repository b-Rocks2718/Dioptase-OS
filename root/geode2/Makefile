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

# render.c comes first, next to gfx.s: the workers run little else, and the
# fewer pages of code that is, the more of the 16 TLB entries are left for data.
C_SRCS := render.c $(filter-out render.c $(LEAVE_OUT),$(wildcard *.c))
# What stands in front, built with -far-data (far.mk says why).
include far.mk
FAR_SRCS := $(filter $(C_SRCS),$(wildcard $(FAR_WILD)) $(FAR_NAMES))
FAR_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(FAR_SRCS))
HEADERS := $(wildcard *.h)
C_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(C_SRCS))
LOCAL_ASM_SRCS := $(filter-out $(LEAVE_OUT),$(wildcard *.s))
LINK_ASM_SRCS := $(CRT_STARTUP_SRC) $(FAR_ASMS) $(filter-out $(CRT_STARTUP_SRC),$(CRT_ASM_SRCS_ORDERED)) \
	$(CRT_C_ASMS) $(LOCAL_ASM_SRCS) $(filter-out $(FAR_ASMS),$(C_ASMS))

.PHONY: all clean $(PROGRAM)

all: $(PROGRAM)

$(PROGRAM): $(PROGRAM_OUTPUT)
	@:

# Compile each C source to assembly under build/ and place the final binary in
# ../sbin/ so the root filesystem keeps executables separate from sources.
$(PROGRAM_OUTPUT): $(LINK_ASM_SRCS) Makefile | $(BUILD_DIR) $(SBIN_DIR)
	$(BASM) -bin -o $@ $(LINK_ASM_SRCS)

$(FAR_ASMS): FAR_FLAG = -far-data
$(BUILD_DIR)/%.s: %.c $(HEADERS) Makefile far.mk $(CC) $(BCC_STAMP) | $(BUILD_DIR)
	$(CC) $(BCC_FLAGS) $(FAR_FLAG) -s -o $@ $<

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

# Both tools use the same 32-bit development runtime. Keep the machine-only
# front end, workers and audio in one exclusion list as the game grows.
HOST_DIR := $(BUILD_DIR)/host
MACHINE := main.c play.c menu.c crew.c screen.c plat.c input.c audio.c synth.c mix.c bench.c
HOST_CORE := fx.c blocks.c sand_blocks.c world.c light.c glow.c tables.c assets.c air.c lights.c \
	render.c model.c overlay.c tools/host/plat_host.c
HOST_VIEW := $(HOST_CORE) tools/host/no_bodies.c tools/host/view.c
HOST_PLAY := $(filter-out $(MACHINE),$(wildcard *.c)) tools/host/plat_host.c \
	tools/host/stand_in.c tools/host/wintest.c tools/host/play.c
HOST_DEPS := Makefile $(HEADERS) tools/host/build.sh $(wildcard tools/host/*.h)
PYTHON ?= python3

.PHONY: host tests sand-tests worlds names
host: names $(HOST_DIR)/view $(HOST_DIR)/play

$(HOST_DIR)/view: $(HOST_VIEW) $(HOST_DEPS)
	mkdir -p $(@D)
	tools/host/build.sh $@ $(HOST_VIEW)

$(HOST_DIR)/play: $(HOST_PLAY) $(HOST_DEPS)
	mkdir -p $(@D)
	tools/host/build.sh $@ $(HOST_PLAY)

# Give each tour its own save directory. The tour "life" changes worlds itself, and so do those of
# the endless world.
tests: host
	$(PYTHON) -m unittest discover -s tools
	@set -e; failed=0; for script in tools/tours/*.txt; do \
		name=$${script##*/}; name=$${name%.txt}; \
		out=$(HOST_DIR)/tours/$$name; mkdir -p "$$out"; \
		world=$$name; case $$name in life|sand_*) world=island;; esac; \
		echo "Tour $$script"; \
		$(HOST_DIR)/play -world "$$world" -save "$$out" -pics "$$out" "$$script" || failed=1; \
	done; exit $$failed

# The endless world: things, window, saves, all fights, and one world after the other.
sand-tests: host
	tools/host/sandtest.sh $(HOST_DIR)/play . $(HOST_DIR)/sand

worlds:
	cd tools && for w in island underwood; do python3 build_world.py $$w || exit 1; done

# bcc takes the last of two definitions of a name without a word. gcc complains.
names:
	@! for f in *.c; do gcc -m32 -fsyntax-only -ffreestanding -fno-builtin $$f 2>&1; done | grep "redefined"

clean:
	rm -f $(PROGRAM_OUTPUT)
	rm -rf $(BUILD_DIR)
