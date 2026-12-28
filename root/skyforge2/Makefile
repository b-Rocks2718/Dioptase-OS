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
DRAWS := march.c warp.c relief.c sky.c cast.c
PICTURE := figure.c figure_names.c span.c picture.c shadow.c glow.c flat.c blast.c
GAME_SRC ?= $(DRAWS) $(PICTURE) target.c shot.c $(filter-out target.c shot.c $(DRAWS) $(PICTURE),$(wildcard *.c))
C_SRCS := $(filter-out $(LEAVE_OUT),$(GAME_SRC))
# A program reads and writes its numbers with instructions that reach 1 MiB, and those numbers lie behind all of its code,
# in the order of the files. The code is longer than that. So what runs once a beat or less stands at the very front and is
# built with -far-data, which takes one instruction more for each number and reaches 2 MiB: missions, regions, giants, pages.
FAR_SRCS := $(filter $(C_SRCS),$(wildcard m_*.c r_*.c) menu.c hangar.c mission.c mission_table.c course.c free.c ending.c save.c mouth.c tower.c bell.c queen.c king.c gull.c \
  fleet.c waves.c race.c race_courses.c region.c giant.c folk.c harbour.c thing.c scene.c look.c loop.c main.c ground.c hud.c)
HEADERS := $(wildcard *.h)
C_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(C_SRCS))
LOCAL_ASM_SRCS := $(filter-out $(LEAVE_OUT) page.s,$(wildcard *.s))
# Their functions lie in the order in which they are called; page.s puts the first of them at the edge of a page.
PAGED := $(BUILD_DIR)/march.s $(BUILD_DIR)/relief.s
paged = $(foreach a,$(1),$(if $(filter $(a),$(PAGED)),page.s) $(a))
FAR_ASMS := $(patsubst %.c,$(BUILD_DIR)/%.s,$(FAR_SRCS))
LINK_ASM_SRCS := $(CRT_STARTUP_SRC) $(FAR_ASMS) $(filter-out $(CRT_STARTUP_SRC),$(CRT_ASM_SRCS_ORDERED)) $(CRT_C_ASMS) $(LOCAL_ASM_SRCS) $(call paged,$(filter-out $(FAR_ASMS),$(C_ASMS)))

.PHONY: all clean $(PROGRAM)

all: $(PROGRAM)

$(PROGRAM): $(PROGRAM_OUTPUT)
	@:

# Compile each C source to assembly under build/ and place the final binary in
# ../sbin/ so the root filesystem keeps executables separate from sources.
$(PROGRAM_OUTPUT): $(LINK_ASM_SRCS) Makefile | $(BUILD_DIR) $(SBIN_DIR)
	$(BASM) -bin -o $@ $(LINK_ASM_SRCS)

$(FAR_ASMS): FAR_FLAG = -far-data
$(BUILD_DIR)/%.s: %.c $(HEADERS) Makefile $(CC) $(BCC_STAMP) | $(BUILD_DIR)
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

# Both viewers exercise the same C source as the machine.
HOST_DIR := $(BUILD_DIR)/host
DRAW_SOURCES := fx.c cover.c land.c land_load.c stamp.c water.c $(DRAWS)
HOST_DEPS := Makefile $(HEADERS) tools/host/build.sh tools/host/host.h
HOST_DRAW := $(DRAW_SOURCES) $(PICTURE) tools/host/plat_host.c
.PHONY: host
host: $(HOST_DIR)/view $(HOST_DIR)/look $(HOST_DIR)/play

# The game itself with hands from a script: everything but the display, the processes and the sound.
MACHINE := main.c look.c crew.c screen.c plat.c input.c audio.c synth.c mix.c loop.c
HOST_PLAY := $(filter-out $(MACHINE),$(wildcard *.c)) tools/host/stand_in.c $(wildcard tools/host/bot*.c) tools/host/plat_host.c tools/host/play.c
$(HOST_DIR)/play: $(HOST_PLAY) $(HOST_DEPS) $(wildcard tools/host/*.h)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(HOST_PLAY)

# bcc takes the last value of a macro that is defined twice and says nothing.
.PHONY: names
names:
	@! for f in *.c; do gcc -m32 -fsyntax-only -ffreestanding -fno-builtin $$f 2>&1; done | grep "redefined"

# Every script of tools/host/scripts: the test pilots win each mission, races, water, saves, pages. SCRIPTS="m_ice water"
# runs only these, JOBS says how many at a time.
SCRIPTS ?= $(notdir $(basename $(wildcard tools/host/scripts/*.txt)))
JOBS ?= 4
.PHONY: host-test
host-test: $(HOST_DIR)/play names
	@out=$(HOST_DIR)/scripts; rm -rf "$$out"; mkdir -p "$$out"; \
	echo $(SCRIPTS) | tr ' ' '\n' | xargs -P $(JOBS) -I{} sh -c ' \
		d="'"$$out"'/$$1"; mkdir -p "$$d"; \
		nice -n 19 "$(HOST_DIR)/play" -root . -pics "$$d" -save "$$d" "tools/host/scripts/$$1.txt" > "$$d.log" 2>&1; r=$$?; \
		if [ "$$r" = 0 ]; then echo "ok $$1"; \
		else echo "FAILED $$1 ($$r)"; grep "NOT SO:\|unknown\|did not arrive\|cannot" "$$d.log" | head -5; touch "'"$$out"'/.failed"; fi; \
		rm -rf "$$d"' _ {}; \
	test ! -f "$$out/.failed"

$(HOST_DIR)/view: $(HOST_DRAW) tools/host/view.c $(HOST_DEPS)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(HOST_DRAW) tools/host/view.c

$(HOST_DIR)/look: $(HOST_DRAW) day.c wind.c crew.c look.c $(HOST_DEPS)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(HOST_DRAW) day.c wind.c crew.c look.c

$(HOST_DIR)/figure_view: $(HOST_DRAW) day.c wind.c tools/host/figure_view.c $(HOST_DEPS)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(HOST_DRAW) day.c wind.c tools/host/figure_view.c

clean:
	rm -f $(PROGRAM_OUTPUT)
	rm -rf $(BUILD_DIR)

.PHONY: windows.test
windows.test: $(HOST_DIR)/windows
	$<

$(HOST_DIR)/windows: $(HOST_DRAW) tools/draw/windows.c $(HOST_DEPS)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(HOST_DRAW) tools/draw/windows.c

# One bare core runs the production kernels against the same assets as C.
DRAW_DIR := $(BUILD_DIR)/draw-test
DRAW_EMU ?= $(TOOLCHAIN_ROOT)Dioptase-Emulators/Dioptase-Emulator-Full/target/$(VERSION)/Dioptase-Emulator-Full
DRAW_ASM := $(patsubst %.c,$(BUILD_DIR)/%.s,$(DRAW_SOURCES))

# Isolate the figure, effects and overlay costs from the terrain traversal.
ART_SRC := fx.c cast.c $(PICTURE) ui.c hud.c
ART_ASM := $(patsubst %.c,$(BUILD_DIR)/%.s,$(ART_SRC))
.PHONY: picture.test
picture.test: $(DRAW_DIR)/picture $(DRAW_DIR)/picture.hex
	python3 tools/draw/picture.py $(DRAW_DIR) $(DRAW_EMU)

$(DRAW_DIR)/picture: tools/draw/picture.c $(ART_SRC) $(HOST_DEPS)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(ART_SRC) tools/host/plat_host.c $<

$(DRAW_DIR)/picture.s: tools/draw/picture.c $(HEADERS) Makefile $(CC) $(BCC_STAMP)
	mkdir -p $(@D)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(DRAW_DIR)/picture.hex: tools/draw/start.s $(ART_ASM) $(DRAW_DIR)/picture.s solar.s brush.s embers.s facet.s $(BASM)
	$(BASM) -g -kernel -o $@ $(filter %.s,$^)

.PHONY: skyforge2_draw.test
skyforge2_draw.test: windows.test $(DRAW_DIR)/check $(DRAW_DIR)/check.hex
	python3 tools/draw/check.py $(DRAW_DIR) $(DRAW_EMU)

$(DRAW_DIR)/check: tools/draw/check.c $(HOST_DRAW) $(HOST_DEPS)
	mkdir -p $(@D)
	sh tools/host/build.sh $@ $(HOST_DRAW) $<

$(DRAW_DIR)/check.s: tools/draw/check.c $(HEADERS) Makefile $(CC) $(BCC_STAMP)
	mkdir -p $(@D)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(DRAW_DIR)/check.hex: tools/draw/start.s $(DRAW_DIR)/check.s $(DRAW_ASM) terrain.s solar.s $(BASM)
	$(BASM) -g -kernel -o $@ $(filter %.s,$^)
