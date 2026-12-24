#!/bin/sh
# What FIREDAMP's sound costs on core 0, measured in the emulator.
#
# Builds the guest test firedamp_sound with -DSOUND_COST: it plays ten seconds
# of the heaviest load the game is to make (a piece at full danger, Marl
# speaking, a fight and three loops) beside a stand-in for the game's main
# process that lets go of core 0 only in sound_turn. MUSIC chooses the piece
# by its number in sound.h (default 2, the first stratum; 7, the Salt
# Cathedral, has the most notes at once). One run with the
# emulator's profile follows, its window open from the moment the process of
# the sound takes the device until it ends.
#
# Prints what the guest measured itself (what the sound took from the
# stand-in: its work, the kernel's on its behalf, and the waits it causes) and,
# from the profile, what core 0 did in the window and what the process of the
# sound did in user mode, by function. Everything stays in OUT (default
# root/firedamp/build/cost).
#
# Usage: [MUSIC=n] tools/sound/cost.sh [OUT]
# CORES (default 2) is the number of emulated cores: each is a thread on the
# host. Only one emulator should run at a time.
set -e
here=$(cd "$(dirname "$0")" && pwd)
game=$(cd "$here/../.." && pwd)
os=$(cd "$game/../.." && pwd)
out=${1:-$game/build/cost}
cores=${CORES:-2}
music=${MUSIC:-2}
emulator="$os/../Dioptase-Emulators/Dioptase-Emulator-Full/target/release/Dioptase-Emulator-Full"
sbin="$os/tests/firedamp_sound.dir/sbin"
mkdir -p "$out"

# The kernel image and the game as the OS builds them for its checked tests
# (no VGA: a VGA kernel prints nothing here and waits for a key at shutdown),
# then the variant with the defines that the OS gives guest programs by default.
nice -n 10 make -s -C "$os" test-sbin-firedamp_sound build/firedamp_sound.bin build/bios.hex \
  NUM_CORES="$cores" EMU_VGA=no EMU_AUDIO=no EMU_AUDIO_FAST=no
rm -f "$sbin/build/cost.s"
nice -n 10 make -s -C "$sbin" cost OS_BCC_DEFINES="-DOS_RELEASE=1 -opt" COST_DEFINES="-DCOST_MUSIC=$music"

# Its disk: the program as /sbin/init, and the data where synth_init looks.
disk="$out/disk"
rm -rf "$disk" "$out/disk.ext2"
mkdir -p "$disk/sbin" "$disk/firedamp"
cp "$sbin/build/cost" "$disk/sbin/init"
cp -r "$game/data" "$disk/firedamp/data"
kib=$(du -sk "$disk" | cut -f1)
blocks=$(( (kib * 1024 + 2047) / 2048 * 105 / 100 + 256 ))
if [ "$blocks" -lt 2048 ]; then blocks=2048; fi
mkfs.ext2 -q -d "$disk" -b 2048 -m 0 -r 0 -O none "$out/disk.ext2" "$blocks"

# Headless, so that no window opens, with an exit frame (30 minutes of
# frames, as long as the timeout) in case the guest never halts.
nice -n 10 timeout 1800 "$emulator" "$os/build/bios.hex" --sd0 "$os/build/firedamp_sound.bin" \
  --sd-dma-ticks 1 --sd1 "$out/disk.ext2" --cores "$cores" --sched free \
  --headless --exit-frame 108000 \
  --profile "$out/profile.txt" --symbols "$os/build/firedamp_sound.hex" \
  --user-symbols "$sbin/build/cost.hex" \
  --profile-start handle_audio_open --profile-stop stop > "$out/run.txt" 2>&1
python3 "$here/cost.py" "$out/run.txt" "$out/profile.txt"
