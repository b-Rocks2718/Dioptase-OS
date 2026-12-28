# Build SKYFORGE 2 in user mode with the check in init.c in the place of its loop. `make host` prints the lines of
# tests/skyforge2_guest.ok on the development machine. They change with everything that changes a flight (a mission, a
# weapon, the land): `make ok` writes them anew, and then the machine must still agree.
VERSION ?= release
OS_BCC_DEFINES ?=
TOOLCHAIN_ROOT ?= ../../../../
CC = $(TOOLCHAIN_ROOT)Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(TOOLCHAIN_ROOT)Dioptase-Assembler/build/$(VERSION)/basm
FLAGS = $(filter-out -opt,$(OS_BCC_DEFINES)) -opt -far-data -s
GAME = ../../../root/skyforge2
CRT = ../../../root/crt
CRT_ASMS := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s)) \
	$(patsubst $(CRT)/%.c,build/crt_%.s,$(wildcard $(CRT)/*.c))
# The program itself, its workers and the display.
LOOP := main.c loop.c look.c crew.c screen.c input.c
C_SRCS := $(filter-out $(addprefix $(GAME)/,$(LOOP)),$(wildcard $(GAME)/*.c))
GAME_ASMS := $(wildcard $(GAME)/*.s) $(patsubst $(GAME)/%.c,build/%.s,$(C_SRCS))
HEADERS := $(wildcard $(GAME)/*.h $(CRT)/*.h)

.PHONY: all clean data host ok
all: init data

data:
	mkdir -p ../skyforge2/data
	cp $(addprefix $(GAME)/data/,land.dat grain.dat icons.dat casts.dat blast.dat) $(GAME)/data/*.fig ../skyforge2/data/

init: $(CRT_ASMS) build/init.s $(GAME_ASMS)
	$(BASM) -bin -o $@ $^

build/init.s: init.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build/crt_%.s: $(CRT)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

build/%.s: $(GAME)/%.c $(HEADERS) Makefile $(CC) | build
	$(CC) $(FLAGS) -o $@ $<

# The same with gcc, C in the place of the assembly, files read where they are.
HOST_SRCS := $(filter-out audio.c synth.c mix.c plat.c,$(notdir $(C_SRCS))) tools/host/stand_in.c tools/host/plat_host.c
HOST_CHECK := build/host_check
$(HOST_CHECK): $(addprefix $(GAME)/,$(HOST_SRCS)) $(HEADERS) init.c Makefile | build
	sh $(GAME)/tools/host/build.sh $(CURDIR)/$@ $(HOST_SRCS) $(CURDIR)/init.c

host: $(HOST_CHECK)
	@$(HOST_CHECK)

ok: $(HOST_CHECK)
	$(HOST_CHECK) > build/ok
	echo '***PASS skyforge2 guest' >> build/ok
	mv build/ok ../../skyforge2_guest.ok

build:
	mkdir -p $@

clean:
	rm -f init
	rm -rf build ../skyforge2
