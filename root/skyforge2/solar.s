# Filtered figure and painted shadows on a single ring column. Same projection as cast.c.
# In user mode a worker has sole ownership of the column until the end
# of the march stage. Also linked into the single-core bare image tests.
# No TLS, MMIO or synchronization. Leaf, clobbers r1-r19 and flags.
# Preserve r20-r27, ra and bp on the descending four-byte aligned stack.
.text

# r1..r3 first output, end, slope pointer. r4/r5 forward and climb.
# r6 Beam, r7/r8 across and along. The caller's four stack arguments
# are the inclusive radial limits and half-open vertical limits. No calls.
# Two temporary words save the hard shadow colours during filtering.
.global figure_ray
figure_ray:
  lwa r9, [sp]
  lwa r10, [sp, 4]
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  push bp
  push ra
  # Convert the far end of a short beam to a conservative minimum
  # nearness. Forward depth per radial metre is largest at either
  # the top or bottom, even when the camera points down. Reject
  # farther samples without reconstructing the radial distance.
  movi r22, 8388608         # DEEP_AT_1M times 16
  movi ra, 1
  movi r23, 8192            # beyond 512 m the product may need 33 bits
  cmp r10, r23
  bg beam.setup
  sub r23, r2, r1
  add r23, r3, r23
  add r23, r23, -4
  cmp r5, r0
  cmovge r23, r3
  lwa r23, [r23]
  mul r23, r23, r5
  asr r23, r23, 12
  add r23, r23, r4
  ble beam.done
  add r24, r10, 1
  mul r23, r23, r24
  lsr r23, r23, 14
  add r23, r23, 1
  divu ra, r22, r23
beam.setup:
  sub r10, r10, r9
  lwa r11, [r6]             # transverse origin, biased by one radius
  lwa r12, [r6, 4]
  lwa r13, [r6, 12]
  add r11, r11, r13
  lwa r14, [r6, 56]         # binary silhouette or 128-square painted sheet
  lwa r15, [sp, 48]
  lwa r16, [sp, 52]
  sub r16, r16, r15
  lw r19, [shadows]
  lwa r17, [r19, 12]
  lwa r18, [r19, 16]
  mul r19, r8, r17
  asr r19, r19, 16          # solar inclination along this column
  lwa r20, [r6, 32]
  mul r20, r20, 255
  asr r20, r20, 12
  bz beam.done
  asr r21, r20, 1
  movi r23, 32
  sub r20, r23, r20
  sub r21, r23, r21
beam.row:
  lwa r27, [r1]
  lsr r23, r27, 16
  cmp r23, ra
  bb beam.next
  lwa r24, [r3]
  mul r25, r5, r24
  asr r25, r25, 12
  add r25, r4, r25
  ble beam.next
  divu r26, r22, r23
  lsl r26, r26, 14
  divu r26, r26, r25
  sub r25, r26, r9
  cmp r25, r10
  ba beam.next
  # Reject the empty rows of the silhouette before the texture lookup.
  mul r25, r24, r18
  asr r25, r25, 14
  sub r25, r25, r19
  mul r25, r25, r26
  asr r25, r25, 12
  add r25, r25, r12
  sub r24, r25, r15
  cmp r24, r16
  bae beam.next
  mul r24, r7, r26
  asr r24, r24, 14
  add r24, r24, r11
  lsl r23, r13, 1
  cmp r24, r23
  bae beam.next
  lwa bp, [r6, 52]
  cmp bp, r0
  bnz beam.sheet
  # Convert from sixteenths of a metre to texels.
  add r23, r25, r13
  lsl r23, r23, 5
  divu r23, r23, r13
  lsl r23, r23, 6
  lsl r24, r24, 5
  divu r24, r24, r13
  add r23, r23, r24
  add r23, r23, r14
  # Keep only hits on the side away from the sun.
  mul r25, r25, r17
  asr r25, r25, 14
  lwa bp, [r6, 8]
  sub r25, r25, bp
  mul r26, r26, r8
  asr r26, r26, 14
  sub r25, r25, r26
  bl beam.next
  lsl r26, r13, 2
  cmp r25, r26
  bge beam.filter
beam.centre:
  lba r23, [r23]
  cmp r23, r0
  bz beam.next
beam.ink:
  # Cool shade on BGR565. Only the low half of the ring word changes.
  and r23, r27, 31
  mul r23, r23, r20
  lsr r23, r23, 5
  movi r25, 2016
  and r24, r27, r25
  mul r24, r24, r20
  lsr r24, r24, 5
  and r24, r24, r25
  or r23, r23, r24
  tncd r27, r27
  lsr r27, r27, 11
  mul r27, r27, r21
  lsr r27, r27, 5
  lsl r27, r27, 11
  or r23, r23, r27
  sda r23, [r1]
  cmp r26, r0
  bnz beam.next
  pop r21
  pop r20
beam.next:
  add r3, r3, 4
  add r1, r1, 4
  cmp r1, r2
  bl beam.row
  br beam.done
# Outside four radii take the centre twice and four axial taps.
# Fall back to the centre alone in the border where any tap would
# leave the mask. r26 = 0 denotes a saved pair of colour factors.
beam.filter:
  divu r25, r25, r26
  movi bp, 3
  cmp r25, bp
  cmovg r25, bp
  sub bp, r23, r14
  lsr bp, bp, 6
  sub bp, bp, r25
  sub r24, r24, r25
  movi r26, 32
  sub r26, r26, r25
  lsl r26, r26, 1
  cmp r24, r26
  bae beam.centre
  cmp bp, r26
  bae beam.centre
  lba r24, [r23]
  lsl r24, r24, 1
  add bp, r23, r25
  lba bp, [bp]
  add r24, r24, bp
  sub bp, r23, r25
  lba bp, [bp]
  add r24, r24, bp
  lsl r25, r25, 6
  add bp, r23, r25
  lba bp, [bp]
  add r24, r24, bp
  sub bp, r23, r25
  lba bp, [bp]
  add r24, r24, bp
  movi r26, 6
  divu r24, r24, r26
beam.tint:
  lwa r26, [r6, 32]
  mul r24, r24, r26
  lsr r24, r24, 12
  bz beam.next
  push r20
  push r21
  movi r23, 32
  sub r20, r23, r24
  asr r24, r24, 1
  sub r21, r23, r24
  mov r26, r0
  br beam.ink
# Painted sheets facing the solar axes require no rotation. The
# ground-facing y axis is reversed and both quotients round toward
# zero. Match the radial softening term in cast.c's sample().
beam.sheet:
  mul r23, r25, r17
  asr r23, r23, 14
  lwa bp, [r6, 8]
  sub r23, r23, bp
  mul r26, r26, r8
  asr r26, r26, 14
  sub r23, r23, r26
  bl beam.next
  sub r24, r24, r13
  lsl r24, r24, 6
  div r24, r24, r13
  lsl r25, r25, 6
  div r25, r25, r13
  movi r23, 64
  sub r26, r23, r25
  cmp r26, 128
  bz beam.next
  lsl r26, r26, 7
  add r26, r26, r24
  add r26, r26, 64
  add r26, r26, r14
  lba r26, [r26]
  mul r24, r24, r24
  mul r25, r25, r25
  add r24, r24, r25
  lsr r24, r24, 4
  movi r23, 255
  sub r24, r23, r24
  cmovs r24, r0
  sub r24, r24, r26
  lwa r23, [r6, 36]
  mul r24, r24, r23
  asr r24, r24, 8
  add r24, r24, r26
  br beam.tint
beam.done:
  pop ra
  pop bp
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  ret

# Remap twelve BGR565 samples at a time using a shared low-density tone
# table. r1 column, r2/r3 half-open row bounds, r4 phase pointers.
# As above, this worker alone owns the land interval. Leaf, clobbers
# caller-saved r1-r10 and flags. No stack arguments, TLS or stack use.
.global wash_column
wash_column:
  lsl r5, r2, 2
  add r1, r1, r5
  movi r8, 12
  divu r5, r2, r8
  lsl r5, r5, 2
  add r4, r4, r5
  modu r5, r2, r8
  bnz wash.part
wash.block:
  add r5, r2, 12
  cmp r5, r3
  bg wash.part
  mov r2, r5
  lwa r6, [r4], 4
  cmp r6, r0
  bz wash.skip
  lda r7, [r1, 0]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 0]
  lda r7, [r1, 4]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 4]
  lda r7, [r1, 8]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 8]
  lda r7, [r1, 12]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 12]
  lda r7, [r1, 16]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 16]
  lda r7, [r1, 20]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 20]
  lda r7, [r1, 24]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 24]
  lda r7, [r1, 28]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 28]
  lda r7, [r1, 32]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 32]
  lda r7, [r1, 36]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 36]
  lda r7, [r1, 40]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 40]
  lda r7, [r1, 44]
  lsl r7, r7, 1
  add r7, r7, r6
  lda r7, [r7]
  sda r7, [r1, 44]
wash.skip:
  add r1, r1, 48
  cmp r2, r3
  bl wash.block
  ret
# Enter the unrolled run at its last n pixels for either clipped end.
# Each pixel above is five one-word instructions. Bias the base back
# so the first load still addresses this ray's first owned pixel, and
# wash.skip advances to precisely its end. Absolute branch, no link.
wash.part:
  modu r5, r2, r8
  sub r5, r8, r5
  sub r9, r3, r2
  cmp r5, r9
  cmovg r5, r9
  add r2, r2, r5
  lsl r9, r5, 2
  add r1, r1, r9
  add r1, r1, -48
  lwa r6, [r4], 4
  cmp r6, r0
  bz wash.skip
  adpc r9, wash.skip
  mul r10, r5, 20
  sub r9, r9, r10
  bra r0, r9
