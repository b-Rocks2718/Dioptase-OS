#!/bin/sh
# A minute of FIREDAMP's sound in the emulator, recorded from its device.
#
# Builds the guest test firedamp_sound with -DSOUND_MINUTE: beside a stand-in
# for the game's main process that lets go of core 0 only in sound_turn (and
# takes 40 ms over one picture in 23), it gives the orders of
# tools/sound/minute.txt, from the prologue to the dawn, when their second
# comes. The emulator runs headless and records what the device plays
# (--audio-capture: raw 16-bit samples at 25 kHz), taking the samples on the
# host's clock as a player's emulator does. The jiffies, by which the guest
# gives its orders, follow the host's clock too, but only roughly, so the
# minute may take a little more or less than 60 s of the recording. It stops
# at the guest's shutdown, or at the exit frame if something hangs.
#
# Then tools/sound/minute.py sets the recording beside the same minute
# rendered on this machine (tools/sound/render.py timeline): where it begins,
# its loudness part by part, clicks and gaps, and a picture of both.
# Everything stays in OUT (default root/firedamp/build/minute).
#
# What the guest prints of its cost is not the sound's alone here: a headless
# run that is not profiled drives the PIT, and with it the jiffies, from the
# host's clock (Dioptase-Emulator-Full, src/emulator/fast.rs, RealTimePit),
# so the stand-in's rounds a second also follow how busy the host is.
# tools/sound/cost.sh measures the cost, on emulated time.
#
# Usage: tools/sound/minute.sh [OUT]
# CORES (default 2) is the number of emulated cores: each is a thread on the
# host. Only one emulator should run at a time.
set -e
here=$(cd "$(dirname "$0")" && pwd)
game=$(cd "$here/../.." && pwd)
os=$(cd "$game/../.." && pwd)
out=${1:-$game/build/minute}
cores=${CORES:-2}
emulator="$os/../Dioptase-Emulators/Dioptase-Emulator-Full/target/release/Dioptase-Emulator-Full"
sbin="$os/tests/firedamp_sound.dir/sbin"
mkdir -p "$out"

# The kernel image as the OS builds it for its checked tests, then the
# program with the defines that the OS gives guest programs by default.
nice -n 10 make -s -C "$os" test-sbin-firedamp_sound build/firedamp_sound.bin build/bios.hex \
  NUM_CORES="$cores" EMU_VGA=no EMU_AUDIO=no EMU_AUDIO_FAST=no
nice -n 10 make -s -C "$sbin" minute OS_BCC_DEFINES="-DOS_RELEASE=1 -opt"

# Its disk: the program as /sbin/init, the data where synth_init looks, and
# the minute where the program looks.
disk="$out/disk"
rm -rf "$disk" "$out/disk.ext2"
mkdir -p "$disk/sbin" "$disk/firedamp"
cp "$sbin/build/minute" "$disk/sbin/init"
cp -r "$game/data" "$disk/firedamp/data"
cp "$here/minute.txt" "$disk/firedamp/minute.txt"
kib=$(du -sk "$disk" | cut -f1)
blocks=$(( (kib * 1024 + 2047) / 2048 * 105 / 100 + 256 ))
if [ "$blocks" -lt 2048 ]; then blocks=2048; fi
mkfs.ext2 -q -d "$disk" -b 2048 -m 0 -r 0 -O none "$out/disk.ext2" "$blocks"

# The guest halts when the minute is over. The exit frame (150 s of frames at
# 60 a second, on the host's clock) is there in case it hangs: the boot, the
# minute, and room for jiffies that run slower than the host's seconds.
rm -f "$out/minute.raw"
nice -n 10 timeout 600 "$emulator" "$os/build/bios.hex" --sd0 "$os/build/firedamp_sound.bin" \
  --sd-dma-ticks 1 --sd1 "$out/disk.ext2" --cores "$cores" --sched free \
  --headless --audio-capture "$out/minute.raw" --exit-frame 9000 > "$out/run.txt" 2>&1 || true
grep "firedamp sound" "$out/run.txt" || echo "minute: the guest printed nothing about the sound; see $out/run.txt"

OMP_NUM_THREADS=1 nice -n 10 python3 "$here/render.py" timeline "$here/minute.txt" > /dev/null
OMP_NUM_THREADS=1 nice -n 10 python3 "$here/minute.py" "$out/minute.raw" "$game/build/listen/timeline-minute.wav" "$out"
