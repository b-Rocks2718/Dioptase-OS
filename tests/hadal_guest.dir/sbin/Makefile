VERSION ?= release
STACK := $(abspath ../../../..)
CC = $(STACK)/Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(STACK)/Dioptase-Assembler/build/$(VERSION)/basm
GAME := ../../../root/hadal
CRT := ../../../root/crt
CRT_START := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))

.PHONY: all
all:
	$(MAKE) -C $(GAME) CC="$(CC)" BASM="$(BASM)" OS_BCC_DEFINES="$(OS_BCC_DEFINES)"
	mkdir -p build
	$(CC) $(OS_BCC_DEFINES) -s -o build/init.s init.c
	$(BASM) -bin -o init $(CRT_START) $(GAME)/build/crt_*.s $(GAME)/build/log.s build/init.s
	cp ../../../root/sbin/hadal hadal
