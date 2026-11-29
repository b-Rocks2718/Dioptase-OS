# User-mode row transfer for the HADAL cabinet. Both operands are word aligned.
# The destination is private RAM or the pixel mapping of physical addresses
# 0x7FC0000..0x7FE4FFF. Only complete rows 0..235 are drawn. Stores replace
# consecutive little-endian 0x0BGR pixels; reading the device is unnecessary.
# The foreground process owns the borrowing and drawing of this surface.
.text
.align 4
.global glass_blit
# Copy a rectangle in units of 16 pixels, preserving the 320-pixel pitch.
# Inputs: r1 destination, r2 source, r3 positive blocks per row, r4 positive rows.
# Outputs: none. Leaf, caller-saved r1-r10 only; no stack or TLS access (docs/abi.md).
glass_blit:
  lsl r5, r3, 5
  sub r5, r5, 640       # immediate sub is 640 - r5 (remaining bytes in the row)
glass_blit_row:
  mov r6, r3
glass_blit_block:
  lwa r7, [r2], 4
  lwa r8, [r2], 4
  lwa r9, [r2], 4
  lwa r10, [r2], 4
  swa r7, [r1], 4
  swa r8, [r1], 4
  swa r9, [r1], 4
  swa r10, [r1], 4
  lwa r7, [r2], 4
  lwa r8, [r2], 4
  lwa r9, [r2], 4
  lwa r10, [r2], 4
  swa r7, [r1], 4
  swa r8, [r1], 4
  swa r9, [r1], 4
  swa r10, [r1], 4
  add r6, r6, -1
  bnz glass_blit_block
  add r1, r1, r5
  add r2, r2, r5
  add r4, r4, -1
  bnz glass_blit_row
  ret
