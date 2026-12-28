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
DRAWS := span.c facet.c draw.c sky.c figure.c glow.c flat.c picture.c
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
DRAW_SOURCES := fx.c road.c texture.c hour.c $(DRAWS) weather.c mirror.c figure_names.c
HOST_VIEW := $(DRAW_SOURCES) tools/host/plat_host.c tools/host/view.c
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
MACHINE := main.c play.c crew.c screen.c plat.c input.c audio.c synth.c mix.c bench.c span_c.c
HOST_PLAY := $(filter-out $(MACHINE),$(wildcard *.c)) tools/host/stand_in.c $(wildcard tools/host/bot*.c) tools/host/way.c tools/host/plat_host.c tools/host/play.c

$(HOST_DIR)/play: $(HOST_PLAY) $(HOST_DEPS)
	mkdir -p $(@D)
	tools/host/build.sh $@ $(HOST_PLAY)

.PHONY: host-test
host: $(HOST_DIR)/play
host-test: $(HOST_DIR)/play
	@python3 tools/check_lines.py
	@$(MAKE) --no-print-directory names
	@set -e; out=$(HOST_DIR)/scripts; rm -rf "$$out"; mkdir -p "$$out"; \
	ls tools/host/scripts/*.txt | xargs -P 4 -I{} sh -c ' \
		n=$$(basename "$$1" .txt); d="'"$$out"'/$$n"; mkdir -p "$$d"; \
		nice -n 10 "$(HOST_DIR)/play" -root . -pics "$$d" "$$1" > "$$d.log" 2>&1; r=$$?; \
		if [ "$$r" = 0 ]; then echo "ok $$n"; \
		else echo "FAILED $$n ($$r)"; grep "NOT SO\|no road\|unknown" "$$d.log" | head -5; touch "'"$$out"'/.failed"; fi; \
		rm -rf "$$d"' _ {} | sort; \
	test ! -f "$$out/.failed"

# Compare direct, banded and machine rendering on the same fixed views.
DRAW_DIR := $(BUILD_DIR)/draw-test
DRAW_ASM := $(patsubst %.c,$(BUILD_DIR)/%.s,$(DRAW_SOURCES))
DRAW_EMU ?= $(TOOLCHAIN_ROOT)Dioptase-Emulators/Dioptase-Emulator-Full/target/$(VERSION)/Dioptase-Emulator-Full
.PHONY: overdrive2_draw.test
overdrive2_draw.test: $(DRAW_DIR)/check $(DRAW_DIR)/check.hex
	python3 tools/draw/check.py $(DRAW_DIR) $(DRAW_EMU)

$(DRAW_DIR)/check: tools/draw/check.c $(DRAW_SOURCES) tools/host/plat_host.c $(HOST_DEPS)
	mkdir -p $(@D)
	tools/host/build.sh $@ $(DRAW_SOURCES) tools/host/plat_host.c $<

$(DRAW_DIR)/check.s: tools/draw/check.c $(HEADERS) Makefile $(CC) $(BCC_STAMP)
	mkdir -p $(@D)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(DRAW_DIR)/check.hex: tools/draw/start.s $(DRAW_DIR)/check.s $(DRAW_ASM) span.s facet.s hot.s ink.s $(BASM)
	$(BASM) -kernel -o $@ $(filter %.s,$^)
