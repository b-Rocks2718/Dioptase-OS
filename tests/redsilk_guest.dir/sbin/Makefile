VERSION ?= release
STACK := $(abspath ../../../..)
CC = $(STACK)/Dioptase-Languages/Dioptase-C-Compiler/build/$(VERSION)/bcc
BASM = $(STACK)/Dioptase-Assembler/build/$(VERSION)/basm
GAME := ../../../root/redsilk
CRT := ../../../root/crt
START := $(CRT)/crt0.s $(filter-out $(CRT)/crt0.s,$(wildcard $(CRT)/*.s))

.PHONY: all clean
all:
	$(MAKE) -C $(GAME) CC="$(CC)" BASM="$(BASM)" OS_BCC_DEFINES="$(OS_BCC_DEFINES)"
	mkdir -p build ../redsilk
	$(CC) $(OS_BCC_DEFINES) -s -o build/init.s init.c
	$(BASM) -bin -o init $(START) $(GAME)/build/crt_*.s $(GAME)/build/records.s build/init.s
	cp ../../../root/sbin/redsilk redsilk
	cp $(GAME)/silk.dat ../redsilk/

clean:
	rm -rf build
	rm -f init redsilk ../redsilk/silk.dat
