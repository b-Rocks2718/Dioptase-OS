# SKYFORGE 2 drawing kernels. User mode in the game, also called from
# the single-core bare test without MMIO. Each hand owns its tile, ray
# or screen band until the crew barrier. All entries are leaf routines,
# with caller-saved r1-r19 and flags, no TLS, no stack arguments. Where
# used, r20-r27 are saved on the four-byte aligned descending stack.
.bss
  .align 4096
.global g_view
g_view:
  .space 16384                       # struct View (march.c), 13 KiB
.global g_palette
g_palette:
  .space 4096                        # struct Palette (relief.c)

.text
  .align 4096

# A sixteen-wide strip of up to sixteen rows. r1 ring, r2 picture, r3
# depth, r4 four 16.16 edge values then their four increments, r5 dither
# pairs, r6 height, r7 screen y, r8 one if the ring holds one column for
# two directions. The C caller proves all corners in range. 320 two-byte
# pixels per row. Dither repeats every four columns and rows.
# The column runs as an address in the page aligned ring, its fraction in
# the eleven bits of the row, so that one mask makes a column of it.
.global warp_square
warp_square:
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  push bp
  mov bp, r1
  mov r20, r4
  mov r21, r5
  mov r22, r6
  mov r27, r7
  lwa r23, [r20]
  lwa r24, [r20, 4]
  lwa r25, [r20, 8]
  lwa r26, [r20, 12]
  push r8                   # read back in every row, on the page of the edges
  movi r9, 0xfffff800
  movi r10, 0x000007fc
  movi r11, 0x0f000f00
  movi r12, 0x00f000f0
  movi r13, 0x000f000f
  movi r1, 0xffff0000
warp.row:
  lwa r8, [sp]
  add r8, r8, 5
  lsr r4, r23, r8
  add r4, r4, bp
  mov r5, r24
  sub r6, r25, r23
  sub r7, r26, r24
  add r15, r0, 16
  div r6, r6, r15
  asr r6, r6, r8
  div r7, r7, r15
  and r8, r27, 3
  lsl r8, r8, 3
  add r8, r8, r21
  lwa r14, [r8]
  lwa r19, [r8, 4]
  add r8, r2, 32
warp.four:
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r17, [r15]
  add r4, r4, r6
  add r5, r5, r7
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r18, [r15]
  add r4, r4, r6
  add r5, r5, r7
  lsr r15, r17, 16
  and r16, r18, r1
  or r15, r15, r16
  swa r15, [r3], 4
  tncd r17, r17
  lsl r18, r18, 16
  or r17, r17, r18
  add r17, r17, r14
  lsr r15, r17, 4
  and r15, r15, r11
  lsr r16, r17, 3
  and r16, r16, r12
  or r15, r15, r16
  lsr r16, r17, 1
  and r16, r16, r13
  or r15, r15, r16
  swa r15, [r2], 4
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r17, [r15]
  add r4, r4, r6
  add r5, r5, r7
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r18, [r15]
  add r4, r4, r6
  add r5, r5, r7
  lsr r15, r17, 16
  and r16, r18, r1
  or r15, r15, r16
  swa r15, [r3], 4
  tncd r17, r17
  lsl r18, r18, 16
  or r17, r17, r18
  add r17, r17, r19
  lsr r15, r17, 4
  and r15, r15, r11
  lsr r16, r17, 3
  and r16, r16, r12
  or r15, r15, r16
  lsr r16, r17, 1
  and r16, r16, r13
  or r15, r15, r16
  swa r15, [r2], 4
  cmp r2, r8
  bnz warp.four
  add r2, r2, 608
  add r3, r3, 608
  lwa r4, [r20, 16]
  lwa r5, [r20, 20]
  lwa r6, [r20, 24]
  lwa r7, [r20, 28]
  add r23, r23, r4
  add r24, r24, r5
  add r25, r25, r6
  add r26, r26, r7
  add r27, r27, 1
  add r22, r22, -1
  bnz warp.row
  add sp, sp, 4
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

# The same square, first its left half in all rows, then the right one.
# Sixteen pixels of a row cross twelve pages of a ring with a column for
# each direction, eight only six, and those are still at hand in the next
# row. r1 to r7 as for warp_square. The stack keeps for each row where the
# left half has ended and its steps, sixteen bytes, below them the count.
.global warp_halves
warp_halves:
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
  mov bp, r1
  mov r20, r4
  mov r21, r5
  mov r22, r6
  mov r27, r7
  add sp, sp, -272
  swa r6, [sp, 256]
  swa r2, [sp, 260]
  swa r3, [sp, 264]
  swa r7, [sp, 268]
  mov ra, sp
  lwa r23, [r20]
  lwa r24, [r20, 4]
  lwa r25, [r20, 8]
  lwa r26, [r20, 12]
  movi r9, 0xfffff800
  movi r10, 0x000007fc
  movi r11, 0x0f000f00
  movi r12, 0x00f000f0
  movi r13, 0x000f000f
  movi r1, 0xffff0000
halves.row:
  lsr r4, r23, 5
  add r4, r4, bp
  mov r5, r24
  sub r6, r25, r23
  sub r7, r26, r24
  add r8, r0, 16
  div r6, r6, r8
  asr r6, r6, 5
  div r7, r7, r8
  and r8, r27, 3
  lsl r8, r8, 3
  add r8, r8, r21
  lwa r14, [r8]
  lwa r19, [r8, 4]
  add r8, r2, 16
halves.left:
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r17, [r15]
  add r4, r4, r6
  add r5, r5, r7
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r18, [r15]
  add r4, r4, r6
  add r5, r5, r7
  lsr r15, r17, 16
  and r16, r18, r1
  or r15, r15, r16
  swa r15, [r3], 4
  tncd r17, r17
  lsl r18, r18, 16
  or r17, r17, r18
  add r17, r17, r14
  lsr r15, r17, 4
  and r15, r15, r11
  lsr r16, r17, 3
  and r16, r16, r12
  or r15, r15, r16
  lsr r16, r17, 1
  and r16, r16, r13
  or r15, r15, r16
  swa r15, [r2], 4
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r17, [r15]
  add r4, r4, r6
  add r5, r5, r7
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r18, [r15]
  add r4, r4, r6
  add r5, r5, r7
  lsr r15, r17, 16
  and r16, r18, r1
  or r15, r15, r16
  swa r15, [r3], 4
  tncd r17, r17
  lsl r18, r18, 16
  or r17, r17, r18
  add r17, r17, r19
  lsr r15, r17, 4
  and r15, r15, r11
  lsr r16, r17, 3
  and r16, r16, r12
  or r15, r15, r16
  lsr r16, r17, 1
  and r16, r16, r13
  or r15, r15, r16
  swa r15, [r2], 4
  cmp r2, r8
  bnz halves.left
  swa r4, [ra], 4
  swa r5, [ra], 4
  swa r6, [ra], 4
  swa r7, [ra], 4
  add r2, r2, 624
  add r3, r3, 624
  lwa r4, [r20, 16]
  lwa r5, [r20, 20]
  lwa r6, [r20, 24]
  lwa r7, [r20, 28]
  add r23, r23, r4
  add r24, r24, r5
  add r25, r25, r6
  add r26, r26, r7
  add r27, r27, 1
  add r22, r22, -1
  bnz halves.row
  lwa r22, [sp, 256]
  lwa r2, [sp, 260]
  lwa r3, [sp, 264]
  lwa r27, [sp, 268]
  add r2, r2, 16
  add r3, r3, 16
  mov ra, sp
halves.next:
  lwa r4, [ra], 4
  lwa r5, [ra], 4
  lwa r6, [ra], 4
  lwa r7, [ra], 4
  and r8, r27, 3
  lsl r8, r8, 3
  add r8, r8, r21
  lwa r14, [r8]
  lwa r19, [r8, 4]
  add r8, r2, 16
halves.right:
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r17, [r15]
  add r4, r4, r6
  add r5, r5, r7
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r18, [r15]
  add r4, r4, r6
  add r5, r5, r7
  lsr r15, r17, 16
  and r16, r18, r1
  or r15, r15, r16
  swa r15, [r3], 4
  tncd r17, r17
  lsl r18, r18, 16
  or r17, r17, r18
  add r17, r17, r14
  lsr r15, r17, 4
  and r15, r15, r11
  lsr r16, r17, 3
  and r16, r16, r12
  or r15, r15, r16
  lsr r16, r17, 1
  and r16, r16, r13
  or r15, r15, r16
  swa r15, [r2], 4
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r17, [r15]
  add r4, r4, r6
  add r5, r5, r7
  and r15, r4, r9
  lsr r16, r5, 14
  and r16, r16, r10
  add r15, r15, r16
  lwa r18, [r15]
  add r4, r4, r6
  add r5, r5, r7
  lsr r15, r17, 16
  and r16, r18, r1
  or r15, r15, r16
  swa r15, [r3], 4
  tncd r17, r17
  lsl r18, r18, 16
  or r17, r17, r18
  add r17, r17, r19
  lsr r15, r17, 4
  and r15, r15, r11
  lsr r16, r17, 3
  and r16, r16, r12
  or r15, r15, r16
  lsr r16, r17, 1
  and r16, r16, r13
  or r15, r15, r16
  swa r15, [r2], 4
  cmp r2, r8
  bnz halves.right
  add r2, r2, 624
  add r3, r3, 624
  add r27, r27, 1
  add r22, r22, -1
  bnz halves.next
  add sp, sp, 272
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

# Walk one level. r1 Ray (march.c), r2 window, r3 address tables, r4 first
# sample, r5 exclusive end, r6 level, r7 step. Preserve the eight callee saves.
# r7/r8 positions and r9/r10 velocities are 16.16 cells, wrapping in
# 512 cells. r11 eye height, r12 highest slope, r13 first filled row.
.global walk_level
walk_level:
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  mov r20, r7
  lwa r7, [r1, 16]
  lwa r8, [r1, 20]
  lsr r7, r7, r6
  lsr r8, r8, r6
  lwa r9, [r1, 24]
  lwa r10, [r1, 28]
  mul r16, r9, r4
  add r7, r7, r16
  mul r16, r10, r4
  add r8, r8, r16
  lwa r11, [r1, 32]
  lwa r12, [r1, 56]
  lwa r13, [r1, 52]
  lwa r25, [r1, 4]
  movi r26, 0x07e0f81f
  lwa r27, [r1, 48]

# Fold the low five bits into the page and the next four into its
# base. The two tables are adjacent in one translation. Keep strides
# scaled outside the loop and the run in quarter metres in r4.
  mul r9, r9, r20
  mul r10, r10, r20
  lsl r4, r4, r6
  lsl r5, r5, r6
  lsl r20, r20, r6
  add r14, r3, 1024
  add r14, r14, 1024
  movi r19, 2044
  movi r15, 16383
walk.sample:
  lsr r16, r7, 14
  and r16, r16, r19
  add r16, r16, r3
  lwa r16, [r16]
  lsr r17, r8, 14
  and r17, r17, r19
  add r17, r17, r14
  lwa r17, [r17]
  add r16, r16, r17
  add r16, r16, r2
  lwa r22, [r16]
  lsr r23, r22, 18
  lsl r23, r23, 4
  sub r23, r23, r11
  lsl r24, r23, 6
  div r24, r24, r4
  cmp r24, r12
  ble walk.step
  mov r12, r24
  cmp r24, r15
  cmovg r12, r15
  asr r16, r12, 2
  lsl r16, r16, 1
  add r16, r25, r16
  lda r24, [r16]
  cmp r24, r13
  bge walk.step
  cmp r24, r27
  cmovl r24, r27

# Depth along the camera axis. Products use lengths in sixteenths
# to fit a signed word at the outer edge of the last window.
  lsl r21, r4, 2
  lwa r16, [r1, 36]
  mul r16, r16, r21
  lwa r17, [r1, 40]
  asr r23, r23, 4
  mul r17, r17, r23
  add r16, r16, r17
  asr r16, r16, 14
  movi r23, 0xffff0000
  cmp r16, 128
  bge walk.near
  movi r23, 8388608
  div r23, r23, r16
  lsl r23, r23, 16
walk.near:
  lsr r16, r22, 16
  and r16, r16, 3
  add r16, r16, -1
  cmp r16, 1
  bae walk.wet
# Normal haze plus the distance buildup times the density by altitude.
# The second table starts at 256 and the third at 512, as in march.c.
  lsr r16, r21, 8
  lwa r17, [r1, 8]
  add r16, r16, r17
  lsr r18, r22, 25
  add r18, r18, r17
  lba r18, [r18, 512]
  lba r17, [r16, 256]
  mul r18, r18, r17
  lsr r18, r18, 12
  lba r16, [r16]
  add r16, r16, r18
  tncd r22, r22
  lsl r17, r22, 16
  or r17, r17, r22
  and r17, r17, r26
  sub r18, r16, 32
  mul r17, r17, r18
  lwa r18, [r1, 44]
  mul r18, r18, r16
  add r17, r17, r18
  lsr r17, r17, 5
  and r17, r17, r26
  lsr r22, r17, 16
  or r22, r22, r17
# Long dry faces are shaded after the walk and before reflections.
# Ray offsets 64 and 68 hold the Wall array and its length.
  sub r16, r13, r24
  cmp r16, 4
  bae walk.draw
  lwa r16, [r1, 68]
  lwa r17, [r1, 64]
  lsl r18, r16, 4
  add r17, r17, r18
  swa r24, [r17]
  swa r13, [r17, 4]
  swa r6, [r17, 8]
  swa r21, [r17, 12]
  add r16, r16, 1
  swa r16, [r1, 68]
  br walk.draw
walk.wet:
# KIND_SHEEN with the reserved all-one colour reflects even offscreen
# terrain. Open the top clip before the next sample and level.
  lsl r16, r22, 14
  movi r17, 0xbfffc000
  cmp r16, r17
  bnz walk.record
  mov r27, r0
  swa r27, [r1, 48]
walk.record:
  lwa r16, [r1, 60]
  lwa r17, [r1, 12]
  lsl r18, r16, 4
  add r17, r17, r18
  swa r24, [r17]
  swa r13, [r17, 4]
  swa r22, [r17, 8]
  swa r21, [r17, 12]
  add r16, r16, 1
  swa r16, [r1, 60]
walk.draw:
  tncd r22, r22
  or r22, r22, r23
  lwa r16, [r1]
  lsl r17, r13, 2
  add r16, r16, r17
walk.span:
  swa r22, [r16, -4]!
  add r13, r13, -1
  cmp r13, r24
  bg walk.span
  cmp r13, r27
  ble walk.end
walk.step:
  add r7, r7, r9
  add r8, r8, r10
  add r4, r4, r20
  cmp r4, r5
  bl walk.sample
walk.end:
  swa r13, [r1, 52]
  swa r12, [r1, 56]
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  ret

# Fill the horizontal spline for 16 contiguous cells in a fine window.
# r1 points to the first of the three adjacent Knot records, r2 to the
# Ground output, r3 log2(cells per knot). The fraction starts at half
# a cell. After the last cell advance one knot, wrapping that fraction.
.global spline_row
spline_row:
  add r4, r0, 256
  lsr r4, r4, r3
  lsr r5, r4, 1
  add r6, r2, 576
spline.next:
  sub r7, r5, 256
  mul r8, r7, r7
  lsr r8, r8, 7
  mul r9, r5, r5
  lsr r9, r9, 7
  add r10, r8, r9
  sub r10, r10, 1024
  lwa r11, [r1]
  lwa r12, [r1, 16]
  lwa r13, [r1, 32]
  mul r14, r8, r11
  mul r15, r10, r12
  mul r16, r9, r13
  add r14, r14, r15
  add r14, r14, r16
  lsr r14, r14, 16
  swa r14, [r2]
  sub r11, r12, r11
  sub r13, r13, r12
  mul r11, r11, r7
  mul r13, r13, r5
  add r11, r11, r13
  asr r11, r11, 13
  swa r11, [r2, 4]
  lwa r11, [r1, 4]
  lwa r12, [r1, 20]
  lwa r13, [r1, 36]
  mul r14, r8, r11
  mul r15, r10, r12
  mul r16, r9, r13
  add r14, r14, r15
  add r14, r14, r16
  asr r14, r14, 13
  swa r14, [r2, 8]
  add r17, r1, 32
  cmp r5, 128
  cmovg r17, r1
  lwa r14, [r1, 24]
  lwa r15, [r17, 8]
  cmp r14, r15
  cmovl r14, r15
  swa r14, [r2, 12]
  lwa r14, [r1, 28]
  lwa r15, [r17, 12]
  mul r14, r14, 3
  add r14, r14, r15
  asr r14, r14, 2
  swa r14, [r2, 16]
  add r5, r5, r4
  add r17, r1, 16
  cmp r5, 256
  cmovle r1, r17
  tncb r5, r5
  add r2, r2, 36
  cmp r2, r6
  bl spline.next
  ret

# Light a row of sixteen samples as lit() in relief.c does one: slope
# towards the sun, shadow, clouds, the sky from above, two colours of the
# cover, and what the front adds. r1 the row of struct Ground (36 bytes),
# r2 struct Palette. A negative cover is left alone. The low half of a
# product holds two channels, as there. Offsets behind the tables count
# from the first of the four colour tables, 1284 bytes into the palette.
.global light_row
light_row:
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
  add r3, r1, 576
  add r12, r2, 1284
  lwa r6, [r12, 768]        # towards the sun
  lwa r7, [r12, 772]
  lwa r8, [r12, 776]
  lsl r8, r8, 8
  lwa r4, [r12, 780]        # cloud shade and its step
  lwa r5, [r12, 784]
  lwa r13, [r12, 788]       # glow of lava and its step
  lwa ra, [r12, 792]
  lwa r9, [r12, 796]        # canopy
# Only four fronts add anything: r10 is their number plus one, or zero.
  lwa r10, [r12, 804]
  add r10, r10, 1
  cmp r10, 3
  cmovz r10, r0
  cmp r10, 5
  cmovz r10, r0
  add r11, r0, 1023
  add r14, r0, 247
  add r20, r0, 150
  add r21, r0, 290
  add r23, r0, 127
  add r24, r0, 144
light.next:
  lwa r15, [r1, 20]
  cmp r15, r0
  bl light.skip
  lwa r16, [r1, 4]
  lwa r17, [r1, 8]
# Beyond 1023 either way the tilt table is at its end, and the squares might not fit.
  add r18, r16, r11
  cmp r18, 2046
  bb light.steep
  add r18, r17, r11
  cmp r18, 2046
  bb light.steep
  mul r18, r16, r16
  mul r19, r17, r17
  add r18, r18, r19
  lsr r18, r18, 10
  cmp r18, r11
  cmovg r18, r11
  br light.tilt
light.steep:
  mov r18, r11
light.tilt:
  add r18, r18, r2
  lba r18, [r18]
  mul r16, r16, r6
  mul r17, r17, r7
  sub r19, r8, r16
  sub r19, r19, r17
  asr r19, r19, 14
  mul r19, r19, r18
  asr r19, r19, 8
  cmp r19, r0
  cmovl r19, r0
  cmp r19, 256
  bl light.full
  add r19, r19, r2
  lba r19, [r19, 1024]
  br light.crown
light.full:
  add r19, r0, 255
light.crown:
  cmp r9, r0
  bl light.shadow
  lsl r16, r15, 3
  add r16, r16, r12
  lba r16, [r16, 516]
  cmp r16, 5                # GRAIN_WEED
  bnz light.shadow
  add r19, r19, r9
  asr r19, r19, 1
light.shadow:
  lwa r16, [r1]
  lwa r17, [r1, 16]
  sub r17, r17, r16
  ble light.cloud
  lsl r17, r17, 3
  sub r17, r17, 256
  cmovle r17, r0
  mul r19, r19, r17
  lsr r19, r19, 8
light.cloud:
  mul r19, r19, r4
  asr r19, r19, 18
# The sky: less on a slope, less in a hollow.
  lwa r17, [r1, 28]
  asr r17, r17, 2
  sub r17, r17, 256
  cmp r17, r20
  cmovl r17, r20
  cmp r17, r21
  cmovg r17, r21
  add r18, r18, 256
  lsr r22, r18, 1
  mul r22, r22, r17
  lsr r22, r22, 8
  lwa r17, [r1, 24]
  mul r19, r19, r17
  asr r19, r19, 9
  mul r22, r22, r17
  asr r22, r22, 9
  cmp r19, r23
  cmovg r19, r23
  cmp r22, r24
  cmovg r22, r24
  lsl r25, r15, 2
  add r25, r25, r12
  lwa r26, [r25]
  mul r26, r26, r19
  lwa r27, [r25, 256]
  mul r27, r27, r22
  add r26, r26, r27
  lwa r27, [r25, 128]
  mul r27, r27, r19
  lwa bp, [r25, 384]
  mul bp, bp, r22
  add r27, r27, bp
# r19 red, r26 blue, r27 green, with the noise.
  lwa bp, [r1, 32]
  lsr r19, r26, 23
  add r19, r19, bp
  lsl r26, r26, 16
  lsr r26, r26, 23
  add r26, r26, bp
  lsr r27, r27, 7
  lsr bp, bp, 1
  add r27, r27, bp
  cmp r10, r0
  bnz light.front
light.clamp:
  cmp r19, r14
  cmovg r19, r14
  cmp r26, r14
  cmovg r26, r14
  add r16, r0, 243
  cmp r27, r16
  cmovg r27, r16
  lsr r26, r26, 3
  lsl r26, r26, 11
  lsr r27, r27, 2
  lsl r27, r27, 5
  or r26, r26, r27
  lsr r19, r19, 3
  or r26, r26, r19
  swa r26, [r1, 32]
light.skip:
  add r4, r4, r5
  add r13, r13, ra
  add r1, r1, 36
  cmp r1, r3
  bnz light.next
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
# r15 cover, r16 height, r17 tone, r18 the tilt plus 256.
light.front:
  cmp r10, 2
  bz light.citadel
  cmp r10, 4
  bz light.caldera
  cmp r10, 6
  bz light.taken
# Crystal, COVER_GLASS or COVER_PEBBLES: edges flash.
  cmp r15, 22
  bz light.crystal
  cmp r15, 4
  bnz light.clamp
light.crystal:
  sub r16, r18, 512
  asr r16, r16, 1
  cmp r17, 272
  bge light.edge
  add r16, r16, 40
light.edge:
  add r27, r27, r16
  add r26, r26, r16
  asr r16, r16, 1
  add r19, r19, r16
  br light.clamp
# COVER_SAND or COVER_OLD turns redder up the hills.
light.citadel:
  cmp r15, r0
  bz light.hill
  cmp r15, 28
  bnz light.clamp
light.hill:
  lwa r17, [r12, 808]
  sub r16, r16, r17
  asr r16, r16, 6
  cmp r16, r0
  ble light.clamp
  add r17, r0, 32
  cmp r16, r17
  cmovg r16, r17
  add r19, r19, r16
  mul r16, r16, r26
  asr r16, r16, 7
  sub r26, r26, r16
  br light.clamp
light.caldera:
  asr r16, r13, 11
  add r19, r19, r16
  asr r16, r16, 2
  add r27, r27, r16
  sub r17, r17, 222
  ble light.clamp
  lsl r16, r15, 3
  add r16, r16, r12
  lba r16, [r16, 516]
  cmp r16, 3                # GRAIN_CRACKS
  bnz light.clamp
  lsl r16, r17, 3
  sub r16, r16, r17
  add r19, r19, r16
  lsl r17, r17, 1
  add r27, r27, r17
  br light.clamp
# A luminous stratum every eight metres.
light.taken:
  add r16, r16, 13
  and r16, r16, 255
  sub r17, r16, 22
  bg light.vein
  add r17, r16, -244
  ble light.clamp
  lsl r17, r17, 1
light.vein:
  lwa r16, [r12, 800]
  mul r17, r17, r16
  asr r17, r17, 5
  lsl r16, r17, 1
  add r27, r27, r16
  lsl r17, r17, 2
  add r26, r26, r17
  add r16, r16, r17
  add r16, r16, r17
  add r19, r19, r16
  lsl r17, r17, 1
  add r26, r26, r17
  br light.clamp

# The largest unsigned window word also has the highest surface.
# r1 is the tile origin in a page of stride 32, r2 receives all bits
# that vary within the tile for the sea tag check. r1 returns the largest word.
.global tile_peak
tile_peak:
  mov r9, r2
  mov r10, r0
  lwa r13, [r1]
  mov r2, r1
  mov r1, r0
  add r3, r2, 2047
peak.row:
  add r4, r2, 64
peak.four:
  lwa r5, [r2], 4
  lwa r6, [r2], 4
  lwa r7, [r2], 4
  lwa r8, [r2], 4
  xor r11, r5, r13
  xor r12, r6, r13
  or r10, r10, r11
  or r10, r10, r12
  xor r11, r7, r13
  xor r12, r8, r13
  or r10, r10, r11
  or r10, r10, r12
  cmp r5, r1
  cmova r1, r5
  cmp r6, r1
  cmova r1, r6
  cmp r7, r1
  cmova r1, r7
  cmp r8, r1
  cmova r1, r8
  cmp r2, r4
  bb peak.four
  add r2, r2, 64
  cmp r2, r3
  bb peak.row
  swa r10, [r9]
  ret
