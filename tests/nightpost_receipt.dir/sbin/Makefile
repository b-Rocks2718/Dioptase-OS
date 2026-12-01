VERSION ?= release
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
OS_BCC_DEFINES ?=
BCC_FLAGS := $(filter-out -opt,$(OS_BCC_DEFINES)) -opt

CRT := ../../../root/crt
GAME := ../../../root/nightpost
BUILD := build
FLAGS := $(BUILD)/flags
CRT_START := $(CRT)/crt0.s
CRT_ASM := $(CRT_START) $(filter-out $(CRT_START),$(wildcard $(CRT)/*.s))
CRT_BUILT := $(patsubst $(CRT)/%.c,$(BUILD)/crt_%.s,$(wildcard $(CRT)/*.c))
GAME_BUILT := $(addprefix $(BUILD)/,rail.s run.s records.s)

.PHONY: all clean FORCE
all: init

init: $(CRT_ASM) $(CRT_BUILT) $(GAME_BUILT) $(BUILD)/init.s Makefile
	$(BASM) -bin -o $@ $(filter %.s,$^)

$(BUILD)/init.s: init.c $(GAME)/records.h $(CC) Makefile $(FLAGS) | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/%.s: $(GAME)/%.c $(wildcard $(GAME)/*.h) $(CC) Makefile $(FLAGS) | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/crt_%.s: $(CRT)/%.c $(wildcard $(CRT)/*.h) $(CC) Makefile $(FLAGS) | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD):
	mkdir -p $@

$(FLAGS): FORCE | $(BUILD)
	@echo '$(BCC_FLAGS)' | cmp -s - $@ || echo '$(BCC_FLAGS)' > $@

clean:
	rm -rf $(BUILD) init
