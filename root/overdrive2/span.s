# Opaque pixels in user mode. The caller owns these contiguous rows until
# the crew barrier. Texture, dither and haze tables are read-only here.
# Inputs: r1 points at Run (word offsets below), r2 count 1..128, r3 colour,
# r4 depth, r5 surface flags, r6 dither pairs starting at this pixel.
# Output: r1 rejected count. Clobbers r1..r19 and flags. No TLS or stack
# arguments. Save r20..r27, bp and ra on the aligned descending stack.
  .text
  # Complete user-mode scanline. r1/r2 are ordered Point edges, r3 x,
  # r4 width, r5 y, r6 Picture, r7 face flags, r8 LineTables. Return
  # rejected pixels. This private entry uses two more words at r1+80
  # and r1+84 in span_edges' stack frame for the row limit and length
  # consumed. Only span_edges calls it, and it never writes past +87.
  # Same clobbers as span_opaque. Both entries reserve three extra
  # stack words for haze, material and vertical shift and share a return.
span_line:
  # Assembler immediate comparisons set flags for literal minus register.
  lwa r9, [r1]
  lwa r10, [r2]
  sub r10, r10, r9
  movi r11, 0x40000000
  div r10, r11, r10
  lsl r11, r3, 10
  add r11, r11, 512
  sub r11, r11, r9
  mul r14, r11, r10
  lsl r10, r10, 10
  lwa r15, [r1, 8]
  lwa r16, [r2, 8]
  sub r17, r16, r15
  add r13, r4, -1
  cmp r4, 16
  bge line.depth
  lwa r11, [r1, 80]
  cmp r11, r0
  bnz line.limit
  # Select the largest safe interval once per row, matching span_row.
  mulh r18, r17, r10
  lsl r18, r18, 2
  sub r19, r0, r18
  cmovns r18, r19
  # The far interval rule in span_row needs both endpoints beyond
  # LineTables.far_q. A zero limit always uses the original gradient.
  lwa r19, [r8, 28]
  cmp r15, r19
  bge line.normal
  cmp r16, r19
  bge line.normal
  lsr r18, r18, 2
line.normal:
  cmp r16, r15
  cmovg r16, r15
  movi r11, 16
  lsr r19, r16, 8
  cmp r18, r19
  bg line.cache
  movi r11, 32
  lsr r19, r16, 10
  cmp r18, r19
  bg line.cache
  movi r11, 64
  lsr r19, r16, 12
  cmp r18, r19
  bg line.cache
  movi r11, 128
line.cache:
  swa r11, [r1, 80]
line.limit:
  # For a nonterminal interval, sample one beyond the last pixel.
  cmp r4, r11
  cmovg r4, r11
  cmovg r13, r11
line.depth:
  mul r11, r10, r13
  add r11, r11, r14
  mulh r9, r17, r14
  lsl r9, r9, 2
  add r9, r15, r9
  mulh r12, r17, r11
  lsl r12, r12, 2
  add r12, r15, r12
  # LineTables.limit is 8 in dense fog, 128 otherwise. Look at the
  # shades of both endpoints before shortening a constant-colour chord.
  lwa r16, [r8, 24]
  cmp r4, r16
  ble line.gradient
  lwa r18, [r8, 16]
  lsr r19, r9, 20
  bnz line.near0
  lsr r19, r9, 8
  lsl r19, r19, 2
  add r19, r18, r19
  lwa r19, [r19]
  br line.other
line.near0:
  mov r19, r0
line.other:
  lsr r16, r12, 20
  bnz line.near1
  lsr r16, r12, 8
  lsl r16, r16, 2
  add r16, r18, r16
  lwa r16, [r16]
  br line.steps
line.near1:
  mov r16, r0
line.steps:
  cmp r16, r19
  bz line.gradient
  movi r4, 8
  mov r13, r4
  br line.depth
line.gradient:
  cmp r13, 2
  bge line.setup
  sub r16, r9, r12
  sub r18, r0, r16
  cmovns r16, r18
  mov r18, r9
  cmp r9, r12
  cmovg r18, r12
  lsr r18, r18, 1
  cmp r16, r18
  ble line.setup
  # A grazing surface can need shorter chords near its nearer end.
  lsr r13, r13, 1
  mov r4, r13
  br line.depth
line.setup:
  swa r4, [r1, 84]
  push ra
  push bp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  add sp, sp, -12
  # r20/r21 are the two 2.30 interpolation fractions, r22 the
  # distance between samples. Single-pixel rows get a zero step.
  mov r20, r14
  mov r21, r11
  mov r22, r13
  cmp r22, r0
  cmovz r22, r4
  mov r23, r1
  mov r24, r2
  mov r2, r4
  mov r1, r6
  and r25, r5, 3
  mul r25, r25, 1056
  and r26, r3, 3
  lsl r26, r26, 3
  add r25, r25, r26
  lwa r6, [r8, 12]
  add r6, r6, r25
  mul r5, r5, 320
  add r5, r5, r3
  lsl r25, r5, 1
  lwa r3, [r8]
  lwa r3, [r3]
  add r3, r3, r25
  lwa r4, [r8, 4]
  lwa r4, [r4]
  add r4, r4, r25
  lwa r25, [r8, 8]
  add r5, r5, r25
  # Distance table and surface byte. Picture.flags is separate from
  # the face flags. Water and thin poles use different haze ramps.
  lwa r25, [r1, 24]
  add r26, r9, r12
  lsr r26, r26, 9
  and r27, r25, 512
  bz line.water
  mul r26, r26, 5
  lsr r26, r26, 3
line.water:
  and r27, r7, 24
  and r7, r7, 1
  lsl r7, r7, 8
  or r7, r7, r27
  # PICTURE_MIRROR (bit 10) becomes MIRROR_PIXEL (bit 1).
  lsr r27, r25, 9
  and r27, r27, 2
  or r7, r7, r27
  and r25, r25, 256
  bz line.fog
  lsl r26, r26, 2
  movi r7, 1
line.fog:
  swa r7, [sp, 4]
  lwa r25, [r8, 20]
  lsr r27, r26, 12
  bnz line.clear
  lwa r27, [r8, 16]
  lsl r26, r26, 2
  add r27, r27, r26
  lwa r27, [r27]
  lsl r27, r27, 1
  add r25, r25, r27
line.clear:
  swa r25, [sp]
  # Normalize and invert the two depths exactly as sample_at does.
  movi r27, 0x80000000
  clz r13, r9
  add r13, r13, -8
  lsl r14, r9, r13
  lsr r14, r14, 9
  divu r14, r27, r14
  lsl r14, r14, 6
  clz r15, r12
  add r15, r15, -8
  lsl r16, r12, r15
  lsr r16, r16, 9
  divu r16, r27, r16
  lsl r16, r16, 6
  # U at the first sample and delta per pixel.
  lwa r25, [r23, 12]
  lwa r26, [r24, 12]
  sub r26, r26, r25
  mulh r27, r26, r20
  lsl r27, r27, 2
  add r7, r25, r27
  mulh r27, r26, r21
  lsl r27, r27, 2
  add r27, r25, r27
  lsl r7, r7, r13
  mulh r7, r7, r14
  lsl r27, r27, r15
  mulh r27, r27, r16
  sub r27, r27, r7
  div r10, r27, r22
  # V at the first sample and delta per pixel.
  lwa r25, [r23, 16]
  lwa r26, [r24, 16]
  sub r26, r26, r25
  mulh r27, r26, r20
  lsl r27, r27, 2
  add r8, r25, r27
  mulh r27, r26, r21
  lsl r27, r27, 2
  add r27, r25, r27
  lsl r8, r8, r13
  mulh r8, r8, r14
  lsl r27, r27, r15
  mulh r27, r27, r16
  sub r27, r27, r8
  div r11, r27, r22
  lsr r19, r9, 3
  lsr bp, r12, 3
  # Red at the first sample and delta per pixel.
  lwa r25, [r23, 20]
  lwa r26, [r24, 20]
  sub r26, r26, r25
  mulh r27, r26, r20
  lsl r27, r27, 2
  add r13, r25, r27
  mulh r27, r26, r21
  lsl r27, r27, 2
  add r27, r25, r27
  div r13, r13, r19
  div r27, r27, bp
  lsl r13, r13, 8
  lsl r27, r27, 8
  sub r27, r27, r13
  div r16, r27, r22
  # Green at the first sample and delta per pixel.
  lwa r25, [r23, 24]
  lwa r26, [r24, 24]
  sub r26, r26, r25
  mulh r27, r26, r20
  lsl r27, r27, 2
  add r14, r25, r27
  mulh r27, r26, r21
  lsl r27, r27, 2
  add r27, r25, r27
  div r14, r14, r19
  div r27, r27, bp
  lsl r14, r14, 8
  lsl r27, r27, 8
  sub r27, r27, r14
  div r17, r27, r22
  # Blue at the first sample and delta per pixel.
  lwa r25, [r23, 28]
  lwa r26, [r24, 28]
  sub r26, r26, r25
  mulh r27, r26, r20
  lsl r27, r27, 2
  add r15, r25, r27
  mulh r27, r26, r21
  lsl r27, r27, 2
  add r27, r25, r27
  div r15, r15, r19
  div r27, r27, bp
  lsl r15, r15, 8
  lsl r27, r27, 8
  sub r27, r27, r15
  div r18, r27, r22
  sub r12, r12, r9
  lsl r12, r12, 6
  div r12, r12, r22
  lsl r9, r9, 6
  # Select the mip level and align the horizontal texture accumulator.
  sub r25, r0, r10
  cmovs r25, r10
  sub r26, r0, r11
  cmovs r26, r11
  cmp r26, r25
  cmovg r25, r26
  lwa r24, [r1]
  lwa r20, [r1, 20]
  sub r26, r20, 22
  lsl r7, r7, r26
  lsl r10, r10, r26
  add r23, r1, 4
  sub r26, r20, 10
line.mip:
  cmp r25, 1600
  bge line.ready
  cmp r20, 4
  bge line.ready
  add r20, r20, -1
  add r23, r23, 4
  add r26, r26, 2
  lsr r25, r25, 1
  br line.mip
line.ready:
  swa r26, [sp, 8]
  lwa r23, [r23]
  movi r19, 1
  lsl r19, r19, r20
  add r19, r19, -1
  lsl r19, r19, r20
  sub r20, r20, 32
  movi r21, 1023
  movi r22, 0x7c1f07c0
  mov bp, r0
  add r1, sp, -64
  br opaque.pack

  .global span_opaque
span_opaque:
  push ra
  push bp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  add sp, sp, -12
  mov bp, r0
  lwa r7, [r1]
  lwa r8, [r1, 4]
  lwa r9, [r1, 8]
  lwa r10, [r1, 12]
  lwa r11, [r1, 16]
  lwa r12, [r1, 20]
  lwa r13, [r1, 24]
  lwa r14, [r1, 28]
  lwa r15, [r1, 32]
  lwa r16, [r1, 36]
  lwa r17, [r1, 40]
  lwa r18, [r1, 44]
  lwa r19, [r1, 48]
  lwa r20, [r1, 52]
  movi r21, 1023
  movi r22, 0x7c1f07c0
  lwa r23, [r1, 56]
  lwa r24, [r1, 60]
opaque.pack:
  # Uniform lighting and single-pixel intervals need neither division
  # nor residual centring. Preserve the half bit for dither carries.
  or r25, r16, r17
  or r25, r25, r18
  bnz opaque.gradient
  asr r13, r13, 7
  asr r14, r14, 7
  asr r15, r15, 7
  lsl r13, r13, 1
  lsl r14, r14, 11
  lsl r15, r15, 21
  br opaque.combine
opaque.gradient:
  # Round the step toward zero to stay inside the two endpoint colours.
  # Centre the residual over the interval, including negative gradients.
  add r25, r2, -1
  movi r26, 128
  div r27, r16, r26
  lsl ra, r27, 7
  sub ra, r16, ra
  mul ra, ra, r25
  asr ra, ra, 1
  add r13, r13, ra
  asr r13, r13, 7
  lsl r16, r27, 1
  lsl r13, r13, 1
  div r27, r17, r26
  lsl ra, r27, 7
  sub ra, r17, ra
  mul ra, ra, r25
  asr ra, ra, 1
  add r14, r14, ra
  asr r14, r14, 7
  lsl r17, r27, 11
  lsl r14, r14, 11
  div r27, r18, r26
  lsl ra, r27, 7
  sub ra, r18, ra
  mul ra, ra, r25
  asr ra, ra, 1
  add r15, r15, ra
  asr r15, r15, 7
  lsl r18, r27, 21
  lsl r15, r15, 21
opaque.combine:
  add r13, r13, r14
  add r13, r13, r15
  add r16, r16, r17
  add r16, r16, r18
  lwa r14, [r1, 64]
  lwa r15, [r1, 68]
  lwa r17, [r1, 72]
opaque.next:
  lda r25, [r4], 2
  lsr r26, r9, 14
  cmp r26, r25
  ble opaque.hidden
  lsr r25, r7, r20
  asr r27, r8, r17
  and r27, r27, r19
  add r25, r25, r27
  add r25, r23, r25
  lba r25, [r25]
  lsl r25, r25, 2
  bz opaque.zero
opaque.solid:
  sda r26, [r4, -2]
  sba r15, [r5], 1
  add r25, r24, r25
  lwa r25, [r25]
  # The packed lights carry one fractional bit in each ten-bit field.
  lwa r27, [r6], 4
  add r26, r13, r27
  and r26, r26, r22
  or r25, r25, r26
  # Each ten-bit channel selects one doubled nibble on the same
  # 1 KiB dither slice. Assemble in blue, green, red order to obtain
  # the haze byte offset directly. The DTEX fields stop at bit 30.
  lwa ra, [r6], 4
  lsr r26, r25, 21
  and r26, r26, r21
  add r26, ra, r26
  lba r27, [r26]
  lsl r27, r27, 8
  lsr r26, r25, 11
  and r26, r26, r21
  add r26, ra, r26
  lba r26, [r26]
  lsl r26, r26, 4
  or r27, r27, r26
  lsr r25, r25, 1
  and r25, r25, r21
  add r25, ra, r25
  lba r25, [r25]
  or r27, r27, r25
  add r27, r14, r27
  lda r27, [r27]
  sda r27, [r3], 2
opaque.advance:
  add r7, r7, r10
  add r8, r8, r11
  add r9, r9, r12
  add r13, r13, r16
  add r2, r2, -1
  bnz opaque.next
  mov r1, bp
opaque.return:
  add sp, sp, 12
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  pop bp
  pop ra
  ret

opaque.zero:
  and r27, r15, 256
  bnz opaque.hidden
  br opaque.solid
opaque.hidden:
  add r6, r6, 8
  add bp, bp, 1
  add r3, r3, 2
  add r5, r5, 1
  br opaque.advance

# A user-mode 16-column tile can be skipped when, on every row,
# all even depths share at least one set bit and so do all odd ones.
# r1 first depth in the worker's band, r2 rows (1..16). Return the
# uncertain tiles in bits 0..19 of r1. No stack, TLS or callee saves.
# Only caller-saved r1..r10 and flags change. All accesses are local
# to the band until the next crew barrier.
  .global span_holes
span_holes:
  mov r3, r0
  movi r4, 1
  movi r10, 0x100000
holes.tile:
  mov r5, r1
  mov r6, r2
holes.row:
  lwa r7, [r5]
  lwa r8, [r5, 4]
  and r7, r7, r8
  bz holes.open
  lwa r8, [r5, 8]
  and r7, r7, r8
  lwa r8, [r5, 12]
  and r7, r7, r8
  lwa r8, [r5, 16]
  and r7, r7, r8
  lwa r8, [r5, 20]
  and r7, r7, r8
  lwa r8, [r5, 24]
  and r7, r7, r8
  lwa r8, [r5, 28]
  and r7, r7, r8
  lsl r9, r7, 16
  bz holes.open
  lsr r9, r7, 16
  bz holes.open
  add r5, r5, 640
  add r6, r6, -1
  bnz holes.row
  br holes.advance
holes.open:
  or r3, r3, r4
holes.advance:
  add r1, r1, 32
  lsl r4, r4, 1
  cmp r4, r10
  bl holes.tile
  mov r1, r3
  ret

# User-mode sky strip, r1 colour and r2 depth aligned on 16 pixels
# in this worker's row. r3/r4 longitude and elevation, r5/r6 increments,
# r7 cached panorama. Leaf without stack or TLS. Clobbers r1..r19 and flags.
  .global span_sky
span_sky:
  # One bit in common across all even and all odd depths suffices to
  # prove a fully covered interval. A zero union means unobstructed sky.
  lwa r8, [r2]
  lwa r9, [r2, 4]
  and r10, r8, r9
  or r11, r8, r9
  lwa r9, [r2, 8]
  and r10, r10, r9
  or r11, r11, r9
  lwa r9, [r2, 12]
  and r10, r10, r9
  or r11, r11, r9
  lwa r9, [r2, 16]
  and r10, r10, r9
  or r11, r11, r9
  lwa r9, [r2, 20]
  and r10, r10, r9
  or r11, r11, r9
  lwa r9, [r2, 24]
  and r10, r10, r9
  or r11, r11, r9
  lwa r9, [r2, 28]
  and r10, r10, r9
  or r11, r11, r9
  lsl r3, r3, 6
  lsl r5, r5, 6
  movi r12, 0x3fc00
  movi r13, 0xfff
  movi r14, 16
  cmp r11, r0
  bz sky.open
  lsr r8, r10, 16
  bz sky.mixed
  lsl r8, r10, 16
  bnz sky.done
sky.mixed:
  lda r8, [r2], 2
  cmp r8, r0
  bnz sky.advance
  lsr r8, r3, 22
  lsr r9, r4, 6
  and r9, r9, r12
  or r8, r8, r9
  lsl r8, r8, 1
  add r8, r7, r8
  lda r8, [r8]
  and r8, r8, r13
  sda r8, [r1]
sky.advance:
  add r1, r1, 2
  add r3, r3, r5
  add r4, r4, r6
  add r14, r14, -1
  bnz sky.mixed
sky.done:
  ret
sky.open:
  lsr r8, r3, 22
  lsr r9, r4, 6
  and r9, r9, r12
  or r8, r8, r9
  lsl r8, r8, 1
  add r8, r7, r8
  lda r8, [r8]
  and r8, r8, r13
  sda r8, [r1], 2
  add r3, r3, r5
  add r4, r4, r6
  lsr r8, r3, 22
  lsr r9, r4, 6
  and r9, r9, r12
  or r8, r8, r9
  lsl r8, r8, 1
  add r8, r7, r8
  lda r8, [r8]
  and r8, r8, r13
  sda r8, [r1], 2
  add r3, r3, r5
  add r4, r4, r6
  lsr r8, r3, 22
  lsr r9, r4, 6
  and r9, r9, r12
  or r8, r8, r9
  lsl r8, r8, 1
  add r8, r7, r8
  lda r8, [r8]
  and r8, r8, r13
  sda r8, [r1], 2
  add r3, r3, r5
  add r4, r4, r6
  lsr r8, r3, 22
  lsr r9, r4, 6
  and r9, r9, r12
  or r8, r8, r9
  lsl r8, r8, 1
  add r8, r7, r8
  lda r8, [r8]
  and r8, r8, r13
  sda r8, [r1], 2
  add r3, r3, r5
  add r4, r4, r6
  add r14, r14, -4
  bnz sky.open
  ret

# Fully polished salt in one private user-mode row. r1 is the output,
# r2 points at 16 surface bytes, r3..r6 step the reflected sky as in
# span_sky, r7 is the panorama and r8 maps display colours to darker ink.
# No stack, TLS or calls. Clobbers caller-saved r1..r16 and flags.
  .global span_lake
span_lake:
  # Skip spans with no salt. A dry salt pillar still fails the wet
  # check inside the loop. The two bits must belong to the same pixel.
  lwa r9, [r2]
  lwa r10, [r2, 4]
  or r9, r9, r10
  lwa r10, [r2, 8]
  or r9, r9, r10
  lwa r10, [r2, 12]
  or r9, r9, r10
  movi r11, 0x02020202
  and r9, r9, r11
  bz lake.done
  lsl r3, r3, 6
  lsl r5, r5, 6
  movi r12, 0x3fc00
  movi r13, 0x1ffe
  movi r14, 16
  movi r15, 10
lake.next:
  lba r9, [r2], 1
  and r9, r9, r15
  cmp r9, r15
  bnz lake.advance
  lsr r9, r3, 22
  lsr r10, r4, 6
  and r10, r10, r12
  or r9, r9, r10
  lsl r9, r9, 1
  add r9, r7, r9
  lda r9, [r9]
  lsl r9, r9, 1
  and r9, r9, r13
  add r9, r8, r9
  lda r9, [r9]
  sda r9, [r1]
lake.advance:
  add r1, r1, 2
  add r3, r3, r5
  add r4, r4, r6
  add r14, r14, -1
  bnz lake.next
lake.done:
  ret

# Projected light or shadow over an owned user-mode row. The first six
# words of Run (r1) step u, v and depth for r2 pixels. r3, r4 and r5 are
# colour, depth and surface, r6 a 64 x 64 mask. A nonzero r7 supplies a
# beam palette, zero selects a shadow. No stack or TLS. This leaf clobbers
# caller-saved r1..r19 and flags only. Depth and surface stay unchanged.
  .global span_patch
span_patch:
  lwa r8, [r1]
  lwa r9, [r1, 4]
  lwa r10, [r1, 8]
  lwa r11, [r1, 12]
  lwa r12, [r1, 16]
  lwa r13, [r1, 20]
  movi r14, 0xf0f
  movi r15, 63
patch.next:
  # Projected coordinates run from 0 to 63 texels. Only interpolation
  # roundoff near a rim should require either clamp. Most of the wide
  # end of the cone is unlit, so check the mask before touching depth.
  or r16, r8, r9
  lsr r16, r16, 16
  bnz patch.rim
  lsr r16, r8, 10
  lsr r17, r9, 10
  lsl r17, r17, 6
patch.sample:
  add r16, r16, r17
  add r16, r6, r16
  lba r17, [r16]
  cmp r17, r0
  bz patch.advance
  lba r16, [r5]
  and r16, r16, 16
  bz patch.advance
  # The road mesh can differ from the lamp strip by an eighth of
  # depth plus three quantization steps, as in the reference row.
  lsr r16, r10, 14
  lda r18, [r4]
  sub r18, r16, r18
  sub r1, r0, r18
  cmovns r18, r1
  lsr r16, r16, 3
  add r16, r16, 3
  cmp r18, r16
  bg patch.advance
  lda r16, [r3]
  and r18, r16, r14
  and r19, r16, 240
  cmp r7, r0
  bz patch.shade
  # Saturating BGR addition. Each overflowing nibble leaves a carry
  # at its high boundary. Subtract the low boundary to fill it.
  lsl r17, r17, 2
  add r17, r7, r17
  lwa r16, [r17]
  and r17, r16, r14
  and r16, r16, 240
  add r18, r18, r17
  add r19, r19, r16
  movi r1, 0x1010
  and r1, r18, r1
  and r16, r19, 256
  or r1, r1, r16
  lsr r16, r1, 4
  sub r1, r1, r16
  br patch.combine
patch.shade:
  sub r17, r17, 16
  mul r18, r18, r17
  mul r19, r19, r17
  lsr r18, r18, 4
  lsr r19, r19, 4
  mov r1, r0
patch.combine:
  and r18, r18, r14
  and r19, r19, 240
  or r18, r18, r19
  or r18, r18, r1
  sda r18, [r3]
patch.advance:
  add r3, r3, 2
  add r4, r4, 2
  add r5, r5, 1
  add r8, r8, r11
  add r9, r9, r12
  add r10, r10, r13
  add r2, r2, -1
  bnz patch.next
  ret
patch.rim:
  asr r16, r8, 10
  cmovs r16, r0
  cmp r16, r15
  cmovg r16, r15
  asr r17, r9, 10
  cmovs r17, r0
  cmp r17, r15
  cmovg r17, r15
  lsl r17, r17, 6
  br patch.sample

# User-mode triangle walker. The C caller has already clipped, sorted
# and checked winding. r1..r3 are Point pointers, r4..r5 the half-open
# row range, r6 Picture, r7 flags and r8 the side of the long edge.
# r1 returns visible samples. Caller-saved r1..r19 and flags clobbered.
# Save ra, bp and r20..r27, no TLS or stack arguments. The aligned 88
# bytes beneath the saves hold two Point records and loop state. Only
# this worker accesses its depth and colour rows until the crew barrier.
  .define PATCH_FLAGS 1792    # CAST_BEAM | CAST_GLASS | CAST_SHADOW
  .define SPECIAL_FLAGS 1888  # PATCH_FLAGS | FACE_FILM | FACE_OLD
  .global span_edges
span_edges:
  push ra
  push bp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  add sp, sp, -88
  mov r20, r1
  mov r21, r2
  mov r22, r3
  mov r23, r4
  mov r24, r5
  mov r25, r6
  mov r26, r7
  mov r27, r8
  mov bp, r0
  # Prepare the long edge once.
  lwa r9, [r20, 4]
  lwa r10, [r22, 4]
  sub r10, r10, r9
  movi r11, 0x40000000
  div r10, r11, r10
  swa r10, [sp, 64]
  lwa r11, [r20]
  lwa r12, [r22]
  sub r12, r12, r11
  lsl r12, r12, 8
  swa r12, [sp, 68]
edges.next:
  # r9..r10 delimit the short edge. r11 and r12 hold the two 2.30
  # fractions. Project to 1/1024 pixel before rounding towards centres.
  lsl r13, r23, 4
  add r13, r13, 8
  lwa r14, [r21, 4]
  mov r9, r20
  mov r10, r21
  cmp r13, r14
  cmovge r9, r21
  cmovge r10, r22
  lwa r14, [r9, 4]
  lwa r15, [r10, 4]
  sub r15, r15, r14
  movi r16, 0x40000000
  div r15, r16, r15
  sub r14, r13, r14
  mul r12, r14, r15
  lwa r14, [r20, 4]
  lwa r15, [sp, 64]
  sub r13, r13, r14
  mul r11, r13, r15
  lwa r14, [r20]
  lsl r14, r14, 6
  lwa r15, [sp, 68]
  mulh r15, r15, r11
  add r14, r14, r15
  lwa r15, [r9]
  lwa r16, [r10]
  sub r16, r16, r15
  lsl r16, r16, 8
  mulh r16, r16, r12
  lsl r15, r15, 6
  add r15, r15, r16
  mov r1, sp
  add r2, sp, 32
  cmp r27, r0
  bz edges.ordered
  mov r1, r2
  mov r2, sp
  mov r16, r14
  mov r14, r15
  mov r15, r16
edges.ordered:
  add r3, r14, 511
  asr r3, r3, 10
  cmovs r3, r0
  add r4, r15, 511
  asr r4, r4, 10
  movi r16, 320
  cmp r4, r16
  cmovg r4, r16
  sub r4, r4, r3
  ble edges.advance
  # The two interpolated endpoint depths bound even the longest
  # perspective span. This is tighter than the depth at the nearest
  # corner, particularly when that corner touches the near plane.
  swa r14, [sp]
  swa r15, [sp, 32]
  lwa r13, [r20, 8]
  lwa r14, [r22, 8]
  sub r14, r14, r13
  mulh r14, r14, r11
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r1, 8]
  mov r17, r13
  lwa r13, [r9, 8]
  lwa r14, [r10, 8]
  sub r14, r14, r13
  mulh r14, r14, r12
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r2, 8]
  # Skip spans wholly hidden by the existing surface. Transparent
  # windows and light patches obey different depth rules.
  and r16, r26, PATCH_FLAGS
  bnz edges.attributes
  mul r16, r23, 320
  add r16, r16, r3
  lsl r16, r16, 1
  lw r15, [g_deep]
  add r16, r16, r15
  cmp r17, r13
  cmovl r17, r13
  lsr r17, r17, 8
  # Test the first depth alone. The common uncovered case then
  # leaves immediately. For long hidden runs, align to an even x and
  # compare four whole pairs at once without crossing the interval.
  lda r19, [r16], 2
  cmp r19, r17
  bl edges.attributes
  add r18, r4, -1
  bz edges.covered
  cmp r18, 8
  bg edges.check
  and r19, r16, 2
  bz edges.pairs
  lda r19, [r16], 2
  cmp r19, r17
  bl edges.attributes
  add r18, r18, -1
  cmp r18, 8
  bg edges.check
edges.pairs:
  # Comparing the full word to limit << 16 tests its high half.
  # Shift away that half to check the other sample, both unsigned.
  lsl r14, r17, 16
edges.block:
  lwa r19, [r16], 4
  cmp r19, r14
  bb edges.attributes
  lsl r19, r19, 16
  cmp r19, r14
  bb edges.attributes
  lwa r19, [r16], 4
  cmp r19, r14
  bb edges.attributes
  lsl r19, r19, 16
  cmp r19, r14
  bb edges.attributes
  lwa r19, [r16], 4
  cmp r19, r14
  bb edges.attributes
  lsl r19, r19, 16
  cmp r19, r14
  bb edges.attributes
  lwa r19, [r16], 4
  cmp r19, r14
  bb edges.attributes
  lsl r19, r19, 16
  cmp r19, r14
  bb edges.attributes
  add r18, r18, -8
  bz edges.covered
  cmp r18, 8
  ble edges.block
edges.check:
  lda r19, [r16], 2
  cmp r19, r17
  bl edges.attributes
  add r18, r18, -1
  bnz edges.check
edges.covered:
  mov r1, r4
  br edges.lost
edges.attributes:
  # Each attribute on each edge uses the same high-word interpolation
  # as between(). r1 and r2 select the long and short destination.
  lwa r13, [r20, 12]
  lwa r14, [r22, 12]
  sub r14, r14, r13
  mulh r14, r14, r11
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r1, 12]
  lwa r13, [r9, 12]
  lwa r14, [r10, 12]
  sub r14, r14, r13
  mulh r14, r14, r12
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r2, 12]
  lwa r13, [r20, 16]
  lwa r14, [r22, 16]
  sub r14, r14, r13
  mulh r14, r14, r11
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r1, 16]
  lwa r13, [r9, 16]
  lwa r14, [r10, 16]
  sub r14, r14, r13
  mulh r14, r14, r12
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r2, 16]
  lwa r13, [r20, 20]
  lwa r14, [r22, 20]
  sub r14, r14, r13
  mulh r14, r14, r11
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r1, 20]
  lwa r13, [r9, 20]
  lwa r14, [r10, 20]
  sub r14, r14, r13
  mulh r14, r14, r12
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r2, 20]
  lwa r13, [r20, 24]
  lwa r14, [r22, 24]
  sub r14, r14, r13
  mulh r14, r14, r11
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r1, 24]
  lwa r13, [r9, 24]
  lwa r14, [r10, 24]
  sub r14, r14, r13
  mulh r14, r14, r12
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r2, 24]
  lwa r13, [r20, 28]
  lwa r14, [r22, 28]
  sub r14, r14, r13
  mulh r14, r14, r11
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r1, 28]
  lwa r13, [r9, 28]
  lwa r14, [r10, 28]
  sub r14, r14, r13
  mulh r14, r14, r12
  lsl r14, r14, 2
  add r13, r13, r14
  swa r13, [r2, 28]
  swa r3, [sp, 72]
  swa r4, [sp, 76]
  movi r9, SPECIAL_FLAGS
  and r9, r26, r9
  bnz edges.slow
  swa r0, [sp, 80]
edges.interval:
  mov r1, sp
  add r2, sp, 32
  mov r5, r23
  mov r6, r25
  mov r7, r26
  adpc r8, span_tables
  call span_line
  lwa r4, [sp, 76]
  lwa r9, [sp, 84]
  add bp, bp, r9
  sub bp, bp, r1
  sub r4, r4, r9
  bz edges.lost
  lw r10, [g_count + 24]
  add r10, r10, r1
  sw r10, [g_count + 24]
  lwa r3, [sp, 72]
  add r3, r3, r9
  swa r3, [sp, 72]
  swa r4, [sp, 76]
  br edges.interval
edges.lost:
  lw r9, [g_count + 24]
  add r9, r9, r1
  sw r9, [g_count + 24]
  br edges.advance
edges.slow:
  mov r1, sp
  add r2, sp, 32
  lwa r3, [sp, 72]
  lwa r4, [sp, 76]
  add r4, r3, r4
  mov r5, r23
  mov r6, r25
  mov r7, r26
  call span_row
  add bp, bp, r1
edges.advance:
  add r23, r23, 1
  cmp r23, r24
  bl edges.next
  mov r1, bp
  add sp, sp, 88
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  pop bp
  pop ra
  ret

# Project one claimed road chunk in user mode. r1 Vertex output,
# r2 Corner input, r3 count > 0, r4 Scene, r5 offset shift, r6 lamp
# gain, r7 three-word origin in eye space. The worker is the only
# writer until the crew preparation barrier. Clobber r1..r19 and flags,
# preserve r20..r27, bp and ra on the aligned stack. No TLS or stack
# arguments. Positions retain eight extra bits through the rotation.
  .global span_project
span_project:
  push ra
  push bp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  lwa r9, [r7, 8]
  lwa r8, [r7, 4]
  lwa r7, [r7]
  # Camera right, up and forward are the nine signed halfwords
  # after x,y,z. The focal length converts to sixteenths of a pixel.
  lda r15, [r4, 12]
  sxtd r15, r15
  lda r16, [r4, 14]
  sxtd r16, r16
  lda r17, [r4, 16]
  sxtd r17, r17
  lda r18, [r4, 18]
  sxtd r18, r18
  lda r19, [r4, 20]
  sxtd r19, r19
  lda r20, [r4, 22]
  sxtd r20, r20
  lda r21, [r4, 24]
  sxtd r21, r21
  lda r22, [r4, 26]
  sxtd r22, r22
  lda r23, [r4, 28]
  sxtd r23, r23
  movi r24, 0x80000000
  lda r25, [r4, 30]
  lsl r25, r25, 4
  lw r26, [top_row]
  lsl r26, r26, 4
  lw r27, [end_row]
  lsl r27, r27, 4
  movi ra, 495
project.next:
  lda r10, [r2]
  sxtd r10, r10
  lda r11, [r2, 2]
  sxtd r11, r11
  lda r12, [r2, 4]
  sxtd r12, r12
  mul r13, r10, r15
  mul r14, r11, r16
  add r13, r13, r14
  mul r14, r12, r17
  add r13, r13, r14
  asr r13, r13, r5
  add r13, r7, r13
  asr r13, r13, 8
  swa r13, [r1]
  mul bp, r13, r25
  mul r13, r10, r18
  mul r14, r11, r19
  add r13, r13, r14
  mul r14, r12, r20
  add r13, r13, r14
  asr r13, r13, r5
  sub r13, r8, r13
  asr r13, r13, 8
  swa r13, [r1, 4]
  mul r13, r13, r25
  mul r10, r10, r21
  mul r11, r11, r22
  add r10, r10, r11
  mul r12, r12, r23
  add r10, r10, r12
  asr r10, r10, r5
  add r10, r9, r10
  asr r10, r10, 8
  swa r10, [r1, 8]
  # At the half-metre plane clamp q to the last 24-bit value.
  # An immediate cmp computes the literal minus the register.
  cmp r10, 128
  bg project.behind
  divu r11, r24, r10
  lsr r12, r11, 24
  sub r11, r11, r12
  swa r11, [r1, 32]
  div r11, bp, r10
  movi bp, 2560
  add r11, r11, bp
  swa r11, [r1, 24]
  div r13, r13, r10
  add r13, r13, 1888
  swa r13, [r1, 28]
  cmp r11, r0
  setl r12
  lsl bp, bp, 1
  cmp bp, r11
  setle r14
  lsl r14, r14, 1
  or r12, r12, r14
  cmp r13, r26
  setl r14
  lsl r14, r14, 2
  or r12, r12, r14
  cmp r13, r27
  setge r14
  lsl r14, r14, 3
  or r12, r12, r14
  br project.light
project.behind:
  movi r12, 16
project.light:
  swa r12, [r1, 36]
  # Hour starts after Camera at +40. Its first four Tints are sky,
  # dusk, dawn and lamp. The corner stores lamp RGB then those three
  # daylight factors. Scale lamp alone, then limit the total light.
  lba r10, [r2, 9]
  lba r11, [r2, 10]
  lba r12, [r2, 11]
  lda r13, [r4, 64]
  sxtd r13, r13
  lba r14, [r2, 6]
  mul r13, r13, r14
  mul r13, r13, r6
  asr r13, r13, 3
  lda r14, [r4, 40]
  sxtd r14, r14
  mul r14, r14, r10
  add r13, r13, r14
  lda r14, [r4, 48]
  sxtd r14, r14
  mul r14, r14, r11
  add r13, r13, r14
  lda r14, [r4, 56]
  sxtd r14, r14
  mul r14, r14, r12
  add r13, r13, r14
  asr r13, r13, 8
  cmp r13, ra
  cmovg r13, ra
  swa r13, [r1, 12]
  lda r13, [r4, 66]
  sxtd r13, r13
  lba r14, [r2, 7]
  mul r13, r13, r14
  mul r13, r13, r6
  asr r13, r13, 3
  lda r14, [r4, 42]
  sxtd r14, r14
  mul r14, r14, r10
  add r13, r13, r14
  lda r14, [r4, 50]
  sxtd r14, r14
  mul r14, r14, r11
  add r13, r13, r14
  lda r14, [r4, 58]
  sxtd r14, r14
  mul r14, r14, r12
  add r13, r13, r14
  asr r13, r13, 8
  cmp r13, ra
  cmovg r13, ra
  swa r13, [r1, 16]
  lda r13, [r4, 68]
  sxtd r13, r13
  lba r14, [r2, 8]
  mul r13, r13, r14
  mul r13, r13, r6
  asr r13, r13, 3
  lda r14, [r4, 44]
  sxtd r14, r14
  mul r14, r14, r10
  add r13, r13, r14
  lda r14, [r4, 52]
  sxtd r14, r14
  mul r14, r14, r11
  add r13, r13, r14
  lda r14, [r4, 60]
  sxtd r14, r14
  mul r14, r14, r12
  add r13, r13, r14
  asr r13, r13, 8
  cmp r13, ra
  cmovg r13, ra
  swa r13, [r1, 20]
  add r2, r2, 12
  add r1, r1, 40
  add r3, r3, -1
  bnz project.next
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  pop bp
  pop ra
  ret

# Upright wet-road reflection in the calling worker's user-mode rows.
# r1 colour, r2 depth, r3 surface, r4 Streak (nine words in glow.c).
# first..last is clipped to the band, but each row must still intersect
# the screen. No TLS, calls or stack arguments. Clobbers r1..r19 and
# flags, saving the callee registers used on the aligned descending stack.
  .global span_wet
span_wet:
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  lwa r5, [r4, 4]
  lwa r6, [r4, 8]
  lwa r7, [r4, 12]
  lwa r8, [r4, 16]
  lwa r9, [r4, 20]
  lwa r10, [r4, 24]
  lwa r11, [r4, 28]
  lwa r12, [r4, 32]
  lwa r4, [r4]
  movi r18, 0x9e3779b1
  movi r19, 0xf0f
  mul r20, r8, 24
  and r26, r12, 240
  and r12, r12, r19
  movi r27, 0x1010
wet.row:
  # Centre projected along the road normal. Clip the half-open offsets
  # [1-rad,rad) before forming any pointer into the colour plane.
  mul r21, r4, r6
  asr r21, r21, 8
  add r21, r21, r9
  sub r14, r8, 1
  sub r22, r0, r21
  cmp r14, r22
  cmovl r14, r22
  sub r15, r21, 320
  cmp r15, r8
  cmovg r15, r8
  cmp r14, r15
  bge wet.next
  add r21, r21, r14
  add r22, r10, r4
  mul r16, r22, 320
  add r16, r16, r21
  mul r17, r22, 151
  mul r21, r21, 31
  add r17, r17, r21
  sub r13, r0, r4
  cmovs r13, r4
  lsl r13, r13, 4
  div r13, r13, r7
  sub r13, r13, 16
wet.pixel:
  add r21, r3, r16
  lba r21, [r21]
  and r21, r21, 8
  bz wet.skip
  lsl r21, r16, 1
  add r22, r2, r21
  lda r22, [r22]
  cmp r22, r11
  bl wet.skip
  add r21, r1, r21
  lda r22, [r21]
  # Hash the existing pixel, including light already added by earlier
  # lamps. The low product word wraps before taking its top nibble.
  add r23, r22, r17
  mul r23, r23, r18
  lsr r23, r23, 28
  add r23, r23, 6
  sub r24, r0, r14
  cmovs r24, r14
  sub r24, r8, r24
  mul r24, r24, r13
  mul r23, r23, r24
  div r23, r23, r20
  bz wet.skip
  # Dim and saturate the separated red/blue and green nibbles.
  mul r24, r12, r23
  lsr r24, r24, 4
  and r24, r24, r19
  mul r23, r26, r23
  lsr r23, r23, 4
  and r23, r23, 240
  and r25, r22, r19
  add r24, r24, r25
  and r22, r22, 240
  add r23, r23, r22
  and r25, r24, r27
  and r22, r23, 256
  or r25, r25, r22
  lsr r22, r25, 4
  sub r25, r25, r22
  and r24, r24, r19
  and r23, r23, 240
  or r24, r24, r23
  or r24, r24, r25
  sda r24, [r21]
wet.skip:
  add r16, r16, 1
  add r17, r17, 31
  add r14, r14, 1
  cmp r14, r15
  bl wet.pixel
wet.next:
  add r4, r4, 1
  cmp r4, r5
  bl wet.row
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  ret
