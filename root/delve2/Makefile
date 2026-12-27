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

# What draws comes first, next to the assembly: the workers run little else, and the
# fewer pages of code that is, the more of the 16 TLB entries are left for data.
DRAWS := span.c draw.c sky.c figure.c glow.c flat.c picture.c
C_SRCS := $(DRAWS) $(filter-out $(DRAWS) $(LEAVE_OUT),$(wildcard *.c))
HEADERS := $(wildcard *.h)
C_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(C_SRCS))
LOCAL_ASM_SRCS := $(filter-out $(LEAVE_OUT),$(wildcard *.s))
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

# Programs for the development machine: view draws a place of a region.
HOST_DIR := $(BUILD_DIR)/host
HOST_VIEW := fx.c region.c $(DRAWS) figure_names.c tools/host/plat_host.c tools/host/view.c
HOST_DEPS := Makefile $(HEADERS) tools/host/build.sh $(wildcard tools/host/*.h)

.PHONY: host names
host: names $(HOST_DIR)/view

$(HOST_DIR)/view: $(HOST_VIEW) $(HOST_DEPS)
	mkdir -p $(@D)
	tools/host/build.sh $@ $(HOST_VIEW)

# bcc takes the last of two definitions of a name without a word. gcc complains.
names:
	@! for f in *.c; do gcc -m32 -fsyntax-only -ffreestanding -fno-builtin $$f 2>&1; done | grep "redefined"

clean:
	rm -f $(PROGRAM_OUTPUT)
	rm -rf $(BUILD_DIR)

# The host player uses the same beats and collision code, with local files
# and the sound stand-in. Each tour gets its own pair of save slots.
MACHINE := main.c play.c menu.c crew.c screen.c plat.c input.c audio.c synth.c mix.c bench.c span_c.c
HOST_PLAY := $(filter-out $(MACHINE),$(wildcard *.c)) tools/host/stand_in.c tools/host/plat_host.c tools/host/play.c

$(HOST_DIR)/play: $(HOST_PLAY) $(HOST_DEPS)
	mkdir -p $(@D)
	tools/host/build.sh $@ $(HOST_PLAY)

.PHONY: host-test host-replay
host: $(HOST_DIR)/play
host-replay: $(HOST_DIR)/play
	$(HOST_DIR)/play -replay $(addprefix ../../tests/delve2_guest.dir/records/,$(addsuffix .rep,home mine halls sea wood house small))

host-test: $(HOST_DIR)/play
	@set -e; for script in tools/tours/*.txt; do \
		name=$$(basename "$$script" .txt); out=$(HOST_DIR)/tours/$$name; \
		mkdir -p "$$out"; echo "Tour $$name"; \
		case $$name in dash) start="-region halls";; scenes|nightmare) start="-region mine";; \
			home|whole*) start=-new;; *) start="-region $$name";; esac; \
		$(HOST_DIR)/play -save "$$out" -pics "$$out" $$start "$$script"; \
	done
