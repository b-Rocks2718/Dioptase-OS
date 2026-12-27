#!/bin/sh
# Build a test program from the game's own sources for the development machine:
#   tools/host/build.sh OUTPUT SOURCE...      (sources relative to root/overdrive2)
# 32-bit code against the bare 32-bit C library; see host.h.
cd "$(dirname "$0")/../.." || exit 1
out=$1; shift
# Some standalone viewers supply a fixed list of the original drawing files.
case " $* " in
  *" weather.c "*) ;;
  *" picture.c "*) set -- "$@" weather.c ;;
esac
case " $* " in
  *" mirror.c "*) ;;
  *" picture.c "*) set -- "$@" mirror.c ;;
esac
exec gcc -m32 -O2 -g -DHOST_BUILD -fwrapv -fno-strict-aliasing -ffreestanding -fno-builtin-printf $CHECKS \
  -Wall -Wextra -Wno-pointer-to-int-cast -Wno-builtin-declaration-mismatch -Wno-main -Wno-parentheses \
  -fno-pie -no-pie -fno-stack-protector -nostartfiles -nostdlib -o "$out" "$@" /usr/lib32/libc.so.6 \
  -Wl,-dynamic-linker,/usr/lib32/ld-linux.so.2
