VERSION ?= release
TOOLCHAIN_ROOT ?= ../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
HOST_CC ?= cc
HOST_TEST_FLAGS := -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all
OS_BCC_DEFINES ?=
BCC_FLAGS := $(filter-out -opt,$(OS_BCC_DEFINES)) -opt

CRT := ../crt
BUILD := build
PROGRAM := ../sbin/nightpost
SOURCES := $(wildcard *.c)
CRT_SOURCES := $(wildcard $(CRT)/*.c)
CRT_ASSEMBLY := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))
ASSEMBLY := $(CRT_ASSEMBLY) $(patsubst $(CRT)/%.c,$(BUILD)/crt_%.s,$(CRT_SOURCES)) \
    $(patsubst %.c,$(BUILD)/%.s,$(SOURCES))

.PHONY: all test test-codes clean FORCE
all: $(PROGRAM)

$(PROGRAM): $(ASSEMBLY) Makefile | ../sbin
	$(BASM) -bin -o $@ $(ASSEMBLY)

$(BUILD)/%.s: %.c $(wildcard *.h) Makefile $(CC) $(BUILD)/flags | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/main.s: $(CRT)/mouse.h

$(BUILD)/crt_%.s: $(CRT)/%.c $(wildcard $(CRT)/*.h) Makefile $(CC) $(BUILD)/flags | $(BUILD)
	$(CC) $(BCC_FLAGS) -s -o $@ $<

$(BUILD)/flags: FORCE | $(BUILD)
	@echo '$(BCC_FLAGS)' | cmp -s - $@ || echo '$(BCC_FLAGS)' > $@

$(BUILD) ../sbin:
	mkdir -p $@

test: | $(BUILD)
	$(HOST_CC) $(HOST_TEST_FLAGS) -o $(BUILD)/rail_test rail.c tests/rail_test.c
	./$(BUILD)/rail_test
	$(HOST_CC) $(HOST_TEST_FLAGS) -o $(BUILD)/run_test rail.c run.c dispatch.c tests/run_test.c
	./$(BUILD)/run_test
	$(HOST_CC) $(HOST_TEST_FLAGS) -o $(BUILD)/dispatch_test rail.c run.c dispatch.c records.c tutorial.c tests/dispatch_test.c
	./$(BUILD)/dispatch_test
	$(HOST_CC) $(HOST_TEST_FLAGS) -o $(BUILD)/cab_test rail.c dispatch.c cab.c tests/cab_test.c
	./$(BUILD)/cab_test

test-codes: test
	./$(BUILD)/run_test --all

clean:
	rm -rf $(BUILD) $(PROGRAM)
