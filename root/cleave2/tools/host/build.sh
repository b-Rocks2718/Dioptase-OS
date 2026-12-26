#!/bin/sh
# Build a test program from the game's own sources for the development machine:
#   tools/host/build.sh OUTPUT SOURCE...      (sources relative to root/cleave)
# 32 bit code against the bare 32 bit C library; see host.h.
out=$1; shift
exec gcc -m32 -O2 -g -DCLEAVE_HOST -fwrapv -fno-strict-aliasing -ffreestanding -fno-builtin-printf \
  -Wall -Wextra -Wno-pointer-to-int-cast -Wno-builtin-declaration-mismatch -Wno-main \
  -fno-pie -no-pie -fno-stack-protector -nostartfiles -nostdlib -o "$out" "$@" /usr/lib32/libc.so.6 \
  -Wl,-dynamic-linker,/usr/lib32/ld-linux.so.2
