# One core, kernel mode, reset PC per docs/mem_map.md. Bare RAM, no
# interrupts, TLS, OS calls or MMIO. The stack grows down from 16 MiB,
# above the image and below the first asset. The call may clobber
# r1-r19 and ra, and r20-r27 are callee-saved per docs/abi.md.
.origin 0x400
.global _start
# Leave main's one-word checksum in r1 for the full emulator at halt.
_start:
  movi sp, 0x01000000
  call main
  mode halt

# Empty leaf calls delimit just the measured frames for --profile.
# No stack, register or flag changes, return via the caller's ra.
.global measure_begin
measure_begin:
  ret
.global measure_end
measure_end:
  ret
