# User-mode rows for draw.c. span.c defines the rounding, including both
# truncations in the red/blue interpolation and the last short interval.
# A process owns its rows until picture_draw returns. Tables are read only
# while drawing. No TLS, traps or stack arguments. Public entry points may
# overwrite r1..r19 and flags, preserving r20..r27, r28, ra, bp and sp.
#
# Byte offsets of struct Paint in span.h (four-byte words and pointers).
  .define A 0
  .define B 4
  .define C 8
  .define DEEP 12
  .define AX 16
  .define BX 20
  .define CX 24
  .define DEEPX 28
  .define DIST 32
  .define SHIFT 36
  .define U 40
  .define V 44
  .define NET 48
  .define WIDTH 52
  .define HEIGHT 56
  .define NET_U 60
  .define NET_V 64
  .define NET_SHIFT 68
  .define PALETTE 72
  .define LEVEL 76
  .define LOG_SIZE 92
  .define NEAR0 96
  .define NEAR1 100
  .define NEAR2 104
  .define ROW_BYTES 640      # VIEW_W halfwords
  .define LIGHT_BITS 0x7C1F07C0
  .define RB 0x7FE007FE      # packed ten-bit light fields, separated by green
  .define GREEN 0x1FF800
  .define NET_RB 0x1FF001FF  # nine bits each after removing the low zero
  .define NET_GREEN 0xFF800
  .define SHADE_MASK 0x7FE0  # ten-bit index times 32 bytes per colour
  .text
  # Keep the 16-slot loop, endpoints and depth tester in one code page.
  .align 4096
  .global span_nearer
# r1 Paint, r2 y, r3 x0, r4 x1, r5 output pairs, r6 capacity.
# Return the number of runs in r1. Alternate between skipping and taking
# pixels, consuming the pixel at each transition just once. A decal wins a tie.
span_nearer:
  lw r7, [draw_reference]
  cmp r7, r0
  bnz span_nearer_c
  # The public query never writes colour or depth. The private
  # opaque sweep enters with r13 nonzero to commit each winner.
  mov r13, r0
nearer.begin:
  lwa r8, [r1, DEEPX]
  lwa r9, [r1, DEEP]
  mul r10, r3, r8
  add r9, r9, r10
  mul r2, r2, ROW_BYTES
  lw r7, [g_deep]
  add r7, r7, r2
  lsl r10, r3, 1
  add r7, r7, r10
  mov r1, r0
  cmp r3, r4
  bge nearer.done
nearer.skip:
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bae nearer.open
  add r3, r3, 1
  cmp r3, r4
  bl nearer.skip
nearer.done:
  ret
nearer.open:
  cmp r1, r6
  bz nearer.done
  sda r3, [r5], 2
  add r1, r1, 1
  # A visible run often lasts many pixels. Check four before testing
  # the end again. At entry r3 is the last accepted x. On the first
  # loss close at that exact x, having consumed its depth once.
  add r12, r4, -4
  cmp r13, r0
  bnz nearer.mark
nearer.group:
  cmp r3, r12
  bge nearer.take
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost1
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost2
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost3
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost4
  add r3, r3, 4
  br nearer.group
nearer.lost4:
  add r3, r3, 1
nearer.lost3:
  add r3, r3, 1
nearer.lost2:
  add r3, r3, 1
nearer.lost1:
  add r3, r3, 1
  br nearer.close
nearer.take:
  add r3, r3, 1
  cmp r3, r4
  bge nearer.end
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bae nearer.take
nearer.close:
  sda r3, [r5], 2
  add r3, r3, 1
  cmp r3, r4
  bl nearer.skip
  ret
nearer.end:
  sda r3, [r5]
  ret

# Private leaf. r1 Paint, r2 x -> r2 u, r3 v, r4 light. Uses r5..r14.
# Normalize the denominator before unsigned division. Both numerators
# then use the signed high product, as in span_place.
span_sample:
  lwa r3, [r1, AX]
  lwa r4, [r1, A]
  mul r3, r3, r2
  add r3, r3, r4
  bps sample.front
  add r3, r0, 1
sample.front:
  clz r4, r3
  lsl r3, r3, r4
  lsr r3, r3, 16
  lui r5, 0x80000000
  divu r5, r5, r3
  lwa r6, [r1, DIST]
  mul r5, r5, r6
  lwa r6, [r1, SHIFT]
  sub r6, r6, r4
  cmovs r6, r0
  lwa r3, [r1, CX]
  lwa r4, [r1, C]
  mul r3, r3, r2
  add r3, r3, r4
  mulh r3, r5, r3
  asr r3, r3, r6
  lwa r4, [r1, V]
  add r3, r3, r4
  lwa r7, [r1, BX]
  lwa r4, [r1, B]
  mul r2, r2, r7
  add r2, r2, r4
  mulh r2, r5, r2
  asr r2, r2, r6
  lwa r4, [r1, U]
  add r2, r2, r4

  # Clamp in eighths of a cell so the largest fraction is seven,
  # even when the projected point lies beyond the last column or row.
  lwa r4, [r1, NET_SHIFT]
  add r4, r4, -3
  lwa r5, [r1, NET_U]
  lwa r6, [r1, NET_V]
  sub r5, r2, r5
  sub r6, r3, r6
  asr r5, r5, r4
  cmovs r5, r0
  asr r6, r6, r4
  cmovs r6, r0
  lwa r7, [r1, WIDTH]
  lwa r8, [r1, HEIGHT]
  lsl r9, r7, 3
  add r9, r9, -9
  cmp r5, r9
  cmovg r5, r9
  lsl r8, r8, 3
  add r8, r8, -9
  cmp r6, r8
  cmovg r6, r8
  lsr r8, r6, 3
  mul r8, r8, r7
  lsr r9, r5, 3
  add r8, r8, r9
  lwa r9, [r1, NET]
  lsl r8, r8, 2
  add r8, r8, r9
  lsl r7, r7, 2
  add r7, r8, r7
  lwa r9, [r8]
  lwa r10, [r8, 4]
  lwa r11, [r7]
  lwa r12, [r7, 4]
  # A flat patch needs no interpolation. The two weights on each
  # axis sum to eight, so each nine-bit component is simply doubled.
  cmp r9, r10
  bnz sample.vary
  cmp r9, r11
  bnz sample.vary
  cmp r9, r12
  bnz sample.vary
  lsl r4, r9, 1
  ret
sample.vary:
  and r5, r5, 7
  and r6, r6, 7
  sub r7, r5, 8
  sub r8, r6, 8

  # Green stays in place through both weighted sums. Moving it down
  # five bits at the end combines the two shifts and the repacking.
  movi r13, NET_GREEN
  and r4, r9, r13
  mul r4, r4, r7
  and r14, r10, r13
  mul r14, r14, r5
  add r4, r4, r14
  mul r4, r4, r8
  and r14, r11, r13
  mul r14, r14, r7
  and r13, r12, r13
  mul r13, r13, r5
  add r14, r14, r13
  mul r14, r14, r6
  add r4, r4, r14
  lsr r4, r4, 5
  movi r13, GREEN
  and r4, r4, r13
  movi r13, NET_RB
  lsr r9, r9, 1
  lsr r10, r10, 1
  lsr r11, r11, 1
  lsr r12, r12, 1
  and r9, r9, r13
  and r10, r10, r13
  and r11, r11, r13
  and r12, r12, r13
  mul r9, r9, r7
  mul r10, r10, r5
  mul r11, r11, r7
  mul r12, r12, r5
  add r9, r9, r10
  add r11, r11, r12
  lsr r9, r9, 3
  lsr r11, r11, 3
  and r9, r9, r13
  and r11, r11, r13
  mul r9, r9, r8
  mul r11, r11, r6
  add r9, r9, r11
  lsr r9, r9, 1
  movi r13, RB
  and r9, r9, r13
  or r4, r4, r9
  ret

  .define CLEAR 32             # FACE_CLEAR
  .define MODES 100            # FACE_WATER | FACE_CLEAR | FACE_ADD
  .define CUT_MASK 0x2000      # the same flags above an eight-bit count
  .define MIX_MASK 0x4400      # FACE_WATER | FACE_ADD, shifted by eight
  .define ADD_MASK 0x4000      # FACE_ADD, shifted by eight
  .global span_blend
# r1 Paint, r2 y, r3 x0, r4 exclusive x1, r5 Face.flags. Blend into
# colour without writing depth. A cutout may mask either blend mode.
span_blend:
  lw r6, [draw_reference]
  cmp r6, r0
  bnz span_blend_c
  and r5, r5, MODES
  br run.begin
  .define DELAYED 2           # private flag, outside MODES
  .define PENDING_BIT 0x200   # DELAYED after moving flags above count
  .define LONG_RUN 6          # at least four for mark.four, tuned on dense bands
  .global span_run_holes
# r1 Paint, r2 y, r3 x0, r4 exclusive x1. Leave both outputs alone for
# transparent texels. The unrolled opaque case shares all interval setup.
span_run_holes:
  lw r5, [draw_reference]
  cmp r5, r0
  bnz span_run_holes_c
  add r5, r0, CLEAR
  br run.begin
  .global span_run
# Same arguments, opaque. No return value. Keep the exact right sample
# across the inner loop so each interval needs just one more division.
span_run:
  lw r5, [draw_reference]
  cmp r5, r0
  bnz span_run_c
run.begin:
  cmp r3, r4
  bge run.empty
  push ra
  push bp
  mov bp, sp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  push r2                     # y at bp - 36
  mov r27, r5
  mov r19, r4
  mov r18, r3
  lwa r21, [r1, DEEPX]
  lwa r20, [r1, DEEP]
  mul r5, r3, r21
  add r20, r20, r5
  mul r5, r2, ROW_BYTES
  lsl r6, r3, 1
  add r5, r5, r6
  lw r22, [g_pic]
  lw r23, [g_deep]
  add r22, r22, r5
  add r23, r23, r5
  cmp r27, DELAYED
  bz replay.first
run.sample:
  mov r2, r18
  adpc ra, 4
  br span_sample
run.interval:
  mov r15, r2
  mov r16, r3
  mov r17, r4
  or r24, r18, 15
  add r24, r24, 1
  cmp r24, r19
  cmovg r24, r19
  setge r5
  sub r2, r24, r5             # at x1 sample the last pixel, never past it
  sub r25, r2, r18
  bz run.single
  adpc ra, 4
  br span_sample
  sub r6, r2, r15
  sub r7, r3, r16
  cmp r25, 16
  bnz run.short
  asr r6, r6, 4
  asr r7, r7, 4
  cmp r4, r17
  bz run.uniform
  # light_step16: each subtraction borrows from its own guard bit.
  movi r8, RB
  and r9, r4, r8
  and r8, r17, r8
  sub r9, r9, r8
  movi r8, 0x81000810         # red/blue guards plus half a step
  add r9, r9, r8
  lsr r9, r9, 4
  movi r8, 0x0FE000FE
  and r9, r9, r8
  movi r8, GREEN
  and r10, r4, r8
  and r8, r17, r8
  sub r10, r10, r8
  lui r8, 0x204000            # green guard and rounding
  add r10, r10, r8
  lsr r10, r10, 4
  lui r8, 0x3F800
  and r10, r10, r8
  add r9, r9, r10
  movi r8, 0x08020080         # remove all three shifted guards
  sub r8, r9, r8
  br run.mip
run.single:
  mov r2, r15
  mov r6, r0
  mov r7, r0
run.uniform:
  mov r8, r0
  br run.mip
run.short:
  # The same reciprocal tables as C, including the special case of
  # two steps whose signed high product uses 0x7fffffff.
  lsl r9, r25, 2
  adpc r10, span_recip16
  add r10, r10, r9
  lwa r10, [r10]
  cmp r25, 1
  bz run.light
  adpc r11, span_recip32
  add r11, r11, r9
  lwa r11, [r11]
  mulh r6, r6, r11
  mulh r7, r7, r11
run.light:
  cmp r4, r17
  bz run.uniform
  add r11, r0, 1023
  lui r12, 32768
  lsr r8, r4, 1
  lsr r9, r17, 1
  and r8, r8, r11
  and r9, r9, r11
  sub r8, r8, r9
  mul r8, r8, r10
  add r8, r8, r12
  asr r8, r8, 16
  lsl r8, r8, 1
  lsr r13, r4, 11
  lsr r9, r17, 11
  and r13, r13, r11
  and r9, r9, r11
  sub r13, r13, r9
  mul r13, r13, r10
  add r13, r13, r12
  asr r13, r13, 16
  lsl r13, r13, 11
  add r8, r8, r13
  lsr r13, r4, 21
  lsr r9, r17, 21
  and r13, r13, r11
  and r9, r9, r11
  sub r13, r13, r9
  mul r13, r13, r10
  add r13, r13, r12
  asr r13, r13, 16
  lsl r13, r13, 21
  add r8, r8, r13
run.mip:
  # Choose the copy by the depth at the middle pixel. Keep a 16x16
  # floor even when the largest copy has only 64 texels to a side.
  sub r25, r24, r18
  lsr r9, r25, 1
  mul r9, r9, r21
  add r9, r9, r20
  lsr r9, r9, 16
  lwa r10, [r1, NEAR0]
  lwa r11, [r1, NEAR1]
  lwa r12, [r1, NEAR2]
  cmp r9, r10
  setl r5
  cmp r9, r11
  setl r13
  add r5, r5, r13
  cmp r9, r12
  setl r13
  add r5, r5, r13
  lwa r11, [r1, LOG_SIZE]
  add r12, r11, -4
  cmp r5, r12
  cmovg r5, r12
  # The dither phase is relative to the *end* since we enter a suffix
  # of sixteen slots. At close range alternate two sub-texel offsets.
  lwa r26, [bp, -36]
  and r26, r26, 3
  lsl r14, r26, 6
  adpc r12, span_dither
  add r14, r14, r12
  and r12, r24, 3
  lsl r12, r12, 3
  add r14, r14, r12
  mov r13, r0
  mov ra, r0
  mul r10, r10, 3
  asr r10, r10, 1
  cmp r9, r10
  bl run.pack
  cmp r5, r0
  bnz run.pack
  add r12, r11, -6
  lsl r12, r12, 4
  and r9, r26, 1
  lsl r9, r9, 3
  add r12, r12, r9
  adpc r9, g_beside
  add r12, r12, r9
  lwa r13, [r12]
  lwa ra, [r12, 4]
  and r9, r24, 1
  bz run.pack
  mov r9, r13
  mov r13, ra
  mov ra, r9
run.pack:
  # High bits of u and the masked row of v already form a byte
  # subscript. All four sizes take the same instructions: the mask
  # and register shift change, so there is only one copy in the TLB.
  lsl r9, r5, 2
  add r9, r1, r9
  lwa r9, [r9, LEVEL]
  lwa r10, [r1, PALETTE]
  sub r12, r11, r5
  sub r11, r11, 22            # 32 - UV_FRAC - log2
  lsl r15, r15, r11
  lsl r6, r6, r11
  add r5, r5, 10
  sub r5, r5, r12             # v shift
  add r11, r0, 1
  lsl r26, r11, r5
  lsr r26, r26, 1
  add r16, r16, r26
  add r7, r7, r26
  asr r7, r7, r5
  add r6, r6, r7
  lsr r16, r16, r5
  lsl r11, r11, r12
  lsl r26, r11, r12
  sub r11, r26, r11           # (size in texels - 1) * size in texels
  add r26, r26, -1
  and r16, r16, r26
  add r5, r15, r16
  sub r12, r12, 32
  mov r7, r17
  mov r17, ra
  movi r15, SHADE_MASK
  movi r16, LIGHT_BITS
  cmp r27, DELAYED
  bl run.holes               # immediate compares DELAYED - flags
  # Dispatch by length, avoiding assumptions about encoded block sizes.
  adpc r18, run.entries
  lsl r25, r25, 2
  add r18, r18, r25
  jmp r18

run.entries:
  br run.next
  br run.p1
  br run.p2
  br run.p3
  br run.p4
  br run.p5
  br run.p6
  br run.p7
  br run.p8
  br run.p9
  br run.p10
  br run.p11
  br run.p12
  br run.p13
  br run.p14
  br run.p15
  br run.p16

  # r5/r6 packed UV and step, r7/r8 light and step, r9/r10 texels
  # and palette, r11/r12 mask and shift, r13/r17 side offsets.
  # r14 points at four grain/shade pairs. Convert each colour field
  # directly to a byte offset. r20/r21 track depth, r22/r23 outputs.
run.p16:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 0]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 4]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p15:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 8]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 12]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p14:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 16]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 20]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p13:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 24]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 28]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p12:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 0]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 4]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p11:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 8]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 12]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p10:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 16]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 20]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p9:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 24]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 28]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p8:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 0]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 4]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p7:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 8]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 12]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p6:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 16]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 20]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p5:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 24]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 28]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p4:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 0]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 4]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p3:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 8]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 12]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p2:
  add r25, r5, r13
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 16]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 20]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
run.p1:
  add r25, r5, r17
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [r14, 24]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [r14, 28]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21

run.next:
  mov r18, r24
  cmp r18, r19
  bge run.done
  and r5, r27, DELAYED
  bz run.interval
  mov r13, r0                  # r2..r4 still hold the left sample
  br replay.check
run.done:
  add sp, sp, 4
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
run.empty:
  ret

  # Walk the four phases in one slot. The low byte of r27 counts up
  # from -length to zero. The next holds the face flags until the last
  # increment carries into it. Both pointers advance even for holes.
run.holes:
  add r27, r27, 1
  lsl r27, r27, 8
  sub r27, r27, r25
run.hole:
  and r18, r27, PENDING_BIT
  bz run.texel
  lda r18, [r22]
  lsr r18, r18, 12
  bz run.skip
run.texel:
  and r18, r27, 3
  lsl r18, r18, 3
  add ra, r14, r18
  mov r25, r13
  and r18, r27, 1
  cmovnz r25, r17
  add r25, r25, r5
  and r18, r25, r11
  lsr r25, r25, r12
  add r18, r18, r25
  add r18, r9, r18
  lba r18, [r18]
  cmp r18, r0
  bnz run.lit
  and r25, r27, CUT_MASK
  bnz run.skip
run.lit:
  lsl r18, r18, 2
  add r18, r10, r18
  lwa r18, [r18]
  lwa r25, [ra, 0]
  add r25, r25, r7
  and r25, r25, r16
  or r18, r18, r25
  lwa ra, [ra, 4]
  lsl r25, r18, 4
  and r25, r25, r15
  add r25, ra, r25
  lda r26, [r25]
  lsr r25, r18, 6
  and r25, r25, r15
  add r25, ra, r25
  lda r25, [r25, 2]
  or r26, r26, r25
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, ra, r18
  lda r18, [r18, 4]
  or r26, r26, r18
  and r18, r27, MIX_MASK
  bnz run.blend
  sda r26, [r22], 2
  lsr r25, r20, 16
  sda r25, [r23], 2
  br run.advance
run.blend:
  lda r25, [r22]
  and r18, r27, ADD_MASK
  bnz run.add
  # Half the sum in each nibble. Drop the bit that would cross a
  # channel boundary while shifting the differing bits to the right.
  xor r18, r25, r26
  movi ra, 0xEEE
  and r18, r18, ra
  lsr r18, r18, 1
  and r26, r26, r25
  add r26, r26, r18
  br run.store
run.add:
  # Separate green from red and blue. Subtract each carry shifted
  # down one nibble from itself to saturate just that channel.
  movi ra, 0xF0F
  and r18, r25, ra
  and r25, r25, 0xF0
  and ra, r26, ra
  and r26, r26, 0xF0
  add r18, r18, ra
  add r26, r26, r25
  movi ra, 0x1010
  and r25, r18, ra
  and ra, r26, 0x100
  or r25, r25, ra
  movi ra, 0xF0F
  and r18, r18, ra
  and r26, r26, 0xF0
  or r26, r26, r18
  lsr ra, r25, 4
  sub r25, r25, ra
  or r26, r26, r25
run.store:
  sda r26, [r22]
run.skip:
  add r22, r22, 2
  add r23, r23, 2
run.advance:
  add r5, r5, r6
  add r7, r7, r8
  add r20, r20, r21
  add r27, r27, 1
  and r18, r27, 255
  bnz run.hole
  lsr r27, r27, 8
  add r27, r27, -1
  br run.next

# Continue nearer.open for an opaque piece in a deferred band. r2
# is the row byte offset, r3 the first winning column, r7 already
# points one past its depth, r11 holds that depth. r14 is the pending
# colour (outside RGB444) and r15 walks the colour halfwords.
# Each test consumes one depth. On a loss the ordinary close path
# records the same exclusive end and resumes at the next column.
# A short run or queue overflow shades immediately over its markers.
nearer.mark:
  lw r15, [g_pic]
  add r15, r15, r2
  lsl r14, r3, 1
  add r15, r15, r14
  add r14, r0, -1
  sda r11, [r7, -2]
  sda r14, [r15], 2
nearer.four:
  cmp r3, r12
  bge nearer.tail
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost1
  sda r11, [r7, -2]
  sda r14, [r15], 2
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost2
  sda r11, [r7, -2]
  sda r14, [r15], 2
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost3
  sda r11, [r7, -2]
  sda r14, [r15], 2
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.lost4
  sda r11, [r7, -2]
  sda r14, [r15], 2
  add r3, r3, 4
  br nearer.four
nearer.tail:
  add r3, r3, 1
  cmp r3, r4
  bge nearer.end
  lda r10, [r7], 2
  lsr r11, r9, 16
  add r9, r9, r8
  cmp r11, r10
  bb nearer.close
  sda r11, [r7, -2]
  sda r14, [r15], 2
  br nearer.tail

  .global span_mark
# r1 Paint, r2 y, r3..r4 [left,right). Leave depth as for an immediate
# run and a sentinel outside RGB444. Leaf, no return value. Unroll by four.
span_mark:
  lwa r5, [r1, DEEPX]
  lwa r6, [r1, DEEP]
  mul r7, r3, r5
  add r6, r6, r7
  mul r7, r2, ROW_BYTES
  lsl r8, r3, 1
  add r7, r7, r8
  lw r8, [g_pic]
  lw r9, [g_deep]
  add r8, r8, r7
  add r9, r9, r7
  add r10, r0, -1
  sub r4, r4, r3
  add r4, r4, -4
mark.four:
  lsr r11, r6, 16
  sda r10, [r8], 2
  sda r11, [r9], 2
  add r6, r6, r5
  lsr r11, r6, 16
  sda r10, [r8], 2
  sda r11, [r9], 2
  add r6, r6, r5
  lsr r11, r6, 16
  sda r10, [r8], 2
  sda r11, [r9], 2
  add r6, r6, r5
  lsr r11, r6, 16
  sda r10, [r8], 2
  sda r11, [r9], 2
  add r6, r6, r5
  add r4, r4, -4
  bns mark.four
  add r4, r4, 4
  bz mark.done
mark.tail:
  lsr r11, r6, 16
  sda r10, [r8], 2
  sda r11, [r9], 2
  add r6, r6, r5
  add r4, r4, -1
  bnz mark.tail
mark.done:
  ret

  .global span_replay
# Same arguments as span_mark. Reconstruct only unclaimed pixels, keeping
# the original right endpoint even for a partly hidden final interval.
span_replay:
  add r5, r0, DELAYED
  br run.begin

# Before computing either endpoint, classify the original interval. A
# full, aligned interval takes eight word reads. OR detects a marker in
# either half, AND tells whether both halves of every word are markers.
# r13 is nonzero if skipping a whole interval invalidated the left sample.
replay.first:
  add r13, r0, 1
replay.check:
  or r24, r18, 15
  add r24, r24, 1
  cmp r24, r19
  cmovg r24, r19
  sub r25, r24, r18
  cmp r25, 16
  bnz replay.edge
  lwa r5, [r22]
  mov r6, r5
  lwa r7, [r22, 4]
  or r5, r5, r7
  and r6, r6, r7
  lwa r7, [r22, 8]
  or r5, r5, r7
  and r6, r6, r7
  lwa r7, [r22, 12]
  or r5, r5, r7
  and r6, r6, r7
  lwa r7, [r22, 16]
  or r5, r5, r7
  and r6, r6, r7
  lwa r7, [r22, 20]
  or r5, r5, r7
  and r6, r6, r7
  lwa r7, [r22, 24]
  or r5, r5, r7
  and r6, r6, r7
  lwa r7, [r22, 28]
  or r5, r5, r7
  and r6, r6, r7
replay.bits:
  movi r7, 0x80008000
  and r5, r5, r7
  bz replay.skip
  add r6, r6, 1              # zero only when every halfword was 0xffff
  br replay.mode
replay.edge:
  # A short head or tail still contains whole aligned pairs.
  # Fold a lone halfword into both halves before classifying.
  mov r5, r0
  add r6, r0, -1
  mov r7, r22
  mov r8, r25
  and r9, r18, 1
  bz replay.pairs
  lda r5, [r7], 2
  lsl r6, r5, 16
  or r5, r5, r6
  mov r6, r5
  add r8, r8, -1
replay.pairs:
  and r10, r8, 1
  lsr r8, r8, 1
  bz replay.last
replay.pair:
  lwa r9, [r7], 4
  or r5, r5, r9
  and r6, r6, r9
  add r8, r8, -1
  bnz replay.pair
replay.last:
  cmp r10, r0
  bz replay.bits
  lda r9, [r7]
  lsl r10, r9, 16
  or r9, r9, r10
  or r5, r5, r9
  and r6, r6, r9
  br replay.bits
replay.mode:
  setnz r27                    # bit zero selects the masked loop on mixed intervals
  add r27, r27, DELAYED
  cmp r13, r0
  bz run.interval
  br run.sample
replay.skip:
  mov r18, r24
  cmp r18, r19
  bge run.done
  mul r5, r25, r21
  add r20, r20, r5
  lsl r25, r25, 1
  add r22, r22, r25
  add r23, r23, r25
  br replay.first

# A sweep across one convex face. draw.c has advanced the edge equations
# to the first row. Plane setup for pieces is also ready (for the z test).
# Inputs r1 Paint, r2 Window, r3 first row, r4 past last row, r5 Face,
# r6 Eye, r7 normal, r8 facing. No result. The ABI frame saves r20..r27,
# then r5..r8 for lazy lighting, then 160 pairs of halfwords. No row of
# VIEW_W pixels can have more than VIEW_W/2 disjoint visible runs.
  .define RUN_LIMIT 160
  .define RESERVE_RUNS -640
  .define WINDOW_HI 472        # VIEW_H shorts of lo before hi
  .define FACE_FLAGS 23
  .define COUNT_ROWS 16        # DrawCount.rows and .runs
  .define COUNT_RUNS 20
  .define AY 108
  .define BY 112
  .define CY 116
  .define DEEPY 120
  .global span_piece_rows
# Inputs: r1 Paint*, r2 Window*, r3 start row, r4 exclusive end row,
# r5 Face*, r6 Eye*, r7 int* n (2.14 normal), r8 facing. Outputs: none.
# Sweep depth-tested piece rows into g_pic/g_deep, preserving r20..r27, bp, ra.
span_piece_rows:
  lba r9, [r5, FACE_FLAGS]
  and r9, r9, MODES
  or r9, r9, 1                # bit zero marks a depth-tested sweep
  br rows.begin
  .global span_face_rows
# Inputs: r1..r8 as span_piece_rows. Outputs: none. Preserves r20..r27, bp, ra.
# A zone face has no depth test and can defer its plane setup as well.
span_face_rows:
  mov r9, r0
rows.begin:
  push ra
  push bp
  mov bp, sp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  push r5
  push r6
  push r7
  push r8
  add sp, sp, RESERVE_RUNS
  mov r20, r1
  lsl r21, r3, 1
  add r21, r2, r21
  mov r22, r3
  mov r23, r4
  mov r24, r9
  mov r25, r3
  swa r0, [r20, NET]
rows.scan:
  # Advance even the lines that did not constrain this row. Endpoints
  # stay signed and in 20.12 until clipped by the current window.
  lda r3, [r21]
  lda r4, [r21, WINDOW_HI]
  sxtd r3, r3
  sxtd r4, r4
  lsl r3, r3, 12
  lsl r4, r4, 12
  adpc r5, span_left
  lw r6, [span_nleft]
  cmp r6, r0
  bz rows.right
rows.lo:
  lwa r7, [r5]
  lwa r8, [r5, 4]
  cmp r7, r3
  cmovg r3, r7
  add r7, r7, r8
  swa r7, [r5], 8
  add r6, r6, -1
  bnz rows.lo
rows.right:
  adpc r5, span_right
  lw r6, [span_nright]
  cmp r6, r0
  bz rows.clip
rows.hi:
  lwa r7, [r5]
  lwa r8, [r5, 4]
  cmp r7, r4
  cmovl r4, r7
  add r7, r7, r8
  swa r7, [r5], 8
  add r6, r6, -1
  bnz rows.hi
rows.clip:
  asr r3, r3, 12
  asr r4, r4, 12
  cmp r3, r4
  bge rows.next
  mov r5, sp
  mov r2, r22
  cmp r24, r0
  bz rows.zone
  # A piece needs its depth before visibility is known. Skip all
  # intervening empty rows in one multiply per equation.
  adpc ra, 4
  br rows.step
  mov r1, r20
  add r6, r0, RUN_LIMIT
  # Only an opaque piece has the sweep bit alone. Cutouts and
  # blends must still read the previous colour or preserve depth.
  mov r13, r0
  cmp r24, 1
  bnz rows.query
  sub r7, r4, r3
  cmp r7, LONG_RUN
  bg rows.query
  lw r13, [span_delay]
rows.query:
  adpc ra, 4
  br nearer.begin
  cmp r1, r0
  bz rows.next
  br rows.visible
rows.zone:
  adpc ra, 4
  br span_take
  cmp r1, r0
  bz rows.next
  adpc r9, g_count
  lwa r6, [r9, COUNT_ROWS]
  add r6, r6, 1
  swa r6, [r9, COUNT_ROWS]
  adpc ra, 4
  br rows.step
rows.visible:
  mov r27, r1
  adpc r9, g_count
  lwa r6, [r9, COUNT_RUNS]
  add r6, r6, r27
  swa r6, [r9, COUNT_RUNS]
  lwa r6, [r20, NET]
  cmp r6, r0
  bnz rows.ready
  lwa r1, [bp, -36]
  mov r2, r20
  lwa r3, [bp, -40]
  lwa r4, [bp, -44]
  lwa r5, [bp, -48]
  mov r6, r22
  mov r7, r24
  adpc ra, 4
  br span_prepare
rows.ready:
  # The first pair follows the last saved argument. Each call consumes
  # one run and preserves the sweep registers r20..r27.
  mov r26, sp
rows.paint:
  mov r1, r20
  mov r2, r22
  lda r3, [r26], 2
  lda r4, [r26], 2
  and r5, r24, MODES
  bnz rows.now
  sub r6, r4, r3
  cmp r24, r0
  bz rows.consider
  lw r7, [span_extra]
  add r7, r7, r6
  sw r7, [span_extra]
rows.consider:
  cmp r6, LONG_RUN
  bg rows.now               # immediate compares LONG_RUN - length
  lw r7, [span_delay]
  cmp r7, r0
  bz rows.now
  # Any deferred piece run implies a row at least LONG_RUN wide
  # and span_delay set for this band. Its depth was already stored.
  mov r5, r24
  adpc ra, 4
  br span_hold
  br rows.painted
rows.now:
  adpc ra, 4
  br run.begin
rows.painted:
  add r27, r27, -1
  bnz rows.paint
rows.next:
  add r21, r21, 2
  add r22, r22, 1
  cmp r22, r23
  bl rows.scan
  add sp, bp, -32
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

# Advance Paint from row r25 to row r22. Only r6..r8 and r25 change.
# A zone's first visible row will be initialized directly by span_prepare.
rows.step:
  sub r6, r22, r25
  bz rows.stepped
  mov r25, r22
  cmp r24, r0
  bnz rows.advance
  lwa r7, [r20, NET]
  cmp r7, r0
  bz rows.stepped
rows.advance:
  lwa r7, [r20, AY]
  lwa r8, [r20, A]
  mul r7, r7, r6
  add r8, r8, r7
  swa r8, [r20, A]
  lwa r7, [r20, BY]
  lwa r8, [r20, B]
  mul r7, r7, r6
  add r8, r8, r7
  swa r8, [r20, B]
  lwa r7, [r20, CY]
  lwa r8, [r20, C]
  mul r7, r7, r6
  add r8, r8, r7
  swa r8, [r20, C]
  lwa r7, [r20, DEEPY]
  lwa r8, [r20, DEEP]
  mul r7, r7, r6
  add r8, r8, r7
  swa r8, [r20, DEEP]
rows.stepped:
  ret

# Private leaf. r2 y, r3 x0, r4 x1 (nonempty), r5 pairs -> r1 count.
# Claim one coverage word at a time. Scan only newly claimed bits,
# merging a run with its predecessor when it crosses a word boundary.
# Uses r1..r17. The map and free count belong to this process alone.
  .define COVER_BYTES 40       # ten words per row
span_take:
  mul r2, r2, COVER_BYTES
  adpc r6, span_cover
  add r6, r6, r2
  lsr r7, r3, 5
  lsl r8, r7, 2
  add r6, r6, r8
  lsl r7, r7, 5
  add r8, r0, -1
  and r9, r3, 31
  lsl r9, r8, r9
  add r10, r4, -1
  and r10, r10, 31
  sub r10, r10, 31
  lsr r10, r8, r10
  mov r1, r0
  add r11, r0, -1              # end of previous run
  lw r12, [span_free]
take.word:
  add r13, r7, 32
  and r14, r9, r10
  cmp r13, r4
  cmovge r9, r14
  lwa r14, [r6]
  or r15, r14, r9
  swa r15, [r6], 4
  xor r15, r15, r14
  bz take.next
  popc r14, r15
  sub r12, r12, r14
take.run:
  ctz r14, r15
  add r16, r7, r14
  cmp r16, r11
  bz take.extend
  sda r16, [r5], 4
  add r1, r1, 1
take.extend:
  # Adding the lowest set bit carries through every one in this run.
  # The first following one of the sum marks its end (ctz(0) is 32).
  sub r14, r15, 0
  and r14, r14, r15
  add r14, r14, r15
  ctz r11, r14
  add r11, r11, r7
  sda r11, [r5, -2]
  and r15, r15, r14
  bnz take.run
take.next:
  mov r7, r13
  mov r9, r8
  cmp r7, r4
  bl take.word
  sw r12, [span_free]
  ret

# The net stays private to the sweep that first needs it. These three
# leaves change only r1..r19 and flags. Nonempty nets have at least two
# points in either direction. Each channel occupies nine bits with one
# spare bit for saturation (region_format.h and draw.c).
  .define FULL_LIGHT 0x3FEFFBFE
  .define OVER_LIGHT 0x40100400
  .define FIELDS 0x200802
  .define LIGHT_FLOOR 0xA0280A  # FIELDS * LIGHT_LEAST (5)
  .define DARKER 26
  .define FOG_CAP 480
  .global span_layer
# r1 destination, r2 baked layer, r3 count, r4 scale 1..16, r5 whether
# there is already light. Separate the common full-strength copy and
# add loops so neither spends instructions on scaling or mode checks.
span_layer:
  movi r6, FULL_LIGHT
  lui r7, OVER_LIGHT
  cmp r4, 16
  bnz layer.scale
  cmp r5, r0
  bnz layer.add
layer.copy:
  lwa r8, [r2], 4
  swa r8, [r1], 4
  add r3, r3, -1
  bnz layer.copy
  ret
layer.add:
  lwa r8, [r2], 4
  lwa r9, [r1]
  add r8, r8, r9
  and r9, r8, r7
  lsr r10, r9, 9
  sub r9, r9, r10
  or r8, r8, r9
  and r8, r8, r6
  swa r8, [r1], 4
  add r3, r3, -1
  bnz layer.add
  ret
layer.scale:
  # A scaled field takes thirteen bits, so move blue down before
  # multiplying. Red and green also need separate roundings.
  add r11, r0, 511
  movi r12, NET_GREEN
layer.next:
  lwa r8, [r2], 4
  lsr r9, r8, 1
  and r9, r9, r11
  mul r9, r9, r4
  lsr r9, r9, 4
  lsl r9, r9, 1
  lsr r10, r8, 21
  mul r10, r10, r4
  lsr r10, r10, 4
  lsl r10, r10, 21
  or r9, r9, r10
  and r8, r8, r12
  mul r8, r8, r4
  lsr r8, r8, 4
  and r8, r8, r12
  or r8, r8, r9
  cmp r5, r0
  bz layer.store
  lwa r9, [r1]
  add r8, r8, r9
  and r9, r8, r7
  lsr r10, r9, 9
  sub r9, r9, r10
  or r8, r8, r9
  and r8, r8, r6
layer.store:
  swa r8, [r1], 4
  add r3, r3, -1
  bnz layer.next
  ret

  .global span_glim
# r1 Paint, r2 falloff table, r3 reciprocal squared radius, r4 step,
# r5 lu, r6 lv, r7 h*h. Advance the two in-plane distances separately.
# Ignore points beyond the table and saturate each channel independently.
span_glim:
  lwa r8, [r1, WIDTH]
  lwa r9, [r1, HEIGHT]
  lwa r1, [r1, NET]
  movi r10, FULL_LIGHT
  lui r11, OVER_LIGHT
  sub r6, r6, 0
  sub r5, r5, 0
glim.row:
  mul r12, r6, r6
  add r12, r12, r7
  mov r13, r5
  mov r14, r8
glim.col:
  mul r15, r13, r13
  add r15, r15, r12
  mulhu r15, r15, r3
  cmp r15, 64
  bbe glim.skip
  lsl r15, r15, 2
  add r15, r2, r15
  lwa r15, [r15]
  lwa r16, [r1]
  add r15, r15, r16
  and r16, r15, r11
  lsr r17, r16, 9
  sub r16, r16, r17
  or r15, r15, r16
  and r15, r15, r10
  swa r15, [r1]
glim.skip:
  add r1, r1, 4
  add r13, r13, r4
  add r14, r14, -1
  bnz glim.col
  add r6, r6, r4
  add r9, r9, -1
  bnz glim.row
  ret

  .global span_fog
# r1 Paint, r2 initial z in sixteenths, r3 su, r4 sv, r5 fog >> 2.
# At each point subtract fog from all three biased fields. The surviving
# guard bits expand into masks, flooring dark channels before the final add.
span_fog:
  lwa r6, [r1, WIDTH]
  lwa r7, [r1, HEIGHT]
  lwa r1, [r1, NET]
  lui r8, OVER_LIGHT
  movi r9, FIELDS
  movi r10, LIGHT_FLOOR
  add r11, r0, FOG_CAP
fog.row:
  mov r12, r2
  mov r13, r6
fog.col:
  mov r14, r12
  cmovs r14, r0
  mul r14, r14, r5
  asr r14, r14, 14
  cmp r14, r11
  cmovg r14, r11
  add r14, r14, DARKER
  mul r14, r14, r9
  lwa r15, [r1]
  or r15, r15, r8
  sub r15, r15, r14
  and r16, r15, r8
  lsr r17, r16, 9
  sub r16, r16, r17
  and r15, r15, r16
  add r15, r15, r10
  swa r15, [r1], 4
  add r12, r12, r3
  add r13, r13, -1
  bnz fog.col
  add r2, r2, r4
  add r7, r7, -1
  bnz fog.row
  ret

# Non-ghost triangles in user mode. Inputs r1..r3 Corner pointers, r4
# FigTri, r5 Picture, r6 first band row, r7 exclusive last row. No result.
# After the trivial rejects, save ra, bp and r20..r27. Below these are
# the six pairs of gradients and the constants shared by all the rows.
# The only external writes are to this process's band of colour and depth.
  .define CORNER_Y 4
  .define CORNER_Z 8
  .define CORNER_LIGHT 12
  .define TRI_FLAGS 6
  .define TRI_BOTH 1
  .define TRI_CLEAR 2
  .define TRI_UA 8
  .define TRI_VA 9
  .define TRI_UB 10
  .define TRI_VB 11
  .define TRI_UC 12
  .define TRI_VC 13
  .define SKIN_LOG 20
  .define SKIN_LEVEL 4
  .define VIEW_W 320
  .define TRI_LIMIT 990       # figure.c, room for dither
  .define UX -36
  .define UY -40
  .define VX -44
  .define VY -48
  .define ZX -52
  .define ZY -56
  .define RX -60
  .define RY -64
  .define GX -68
  .define GY -72
  .define BLUE_X -76
  .define BLUE_Y -80
  .define FIRST -84
  .define TRI -88
  .define TEXELS -92
  .define PAL -96
  .define MASK -100
  .define COL_SHIFT -104
  .define U_SHIFT -108
  .define V_SHIFT -112
  .define V_MASK -116
  .define DUV -120
  .define DL -124
  .define LOWER_X -132
  .define LOWER_STEP -136
  .define TRI_LOCALS -104      # 136 bytes less 32 for saved registers
  .global span_triangle
# Inputs: r1..r3 Corner* a, b, c (1/16 px), r4 FigTri*, r5 Picture* skin,
# r6 top row, r7 exclusive end row. Outputs: none. Preserves r20..r27, bp, ra.
# Rasterize a depth-tested solid or cutout figure triangle into g_pic/g_deep.
span_triangle:
  lwa r8, [r2]
  lwa r9, [r2, CORNER_Y]
  lwa r10, [r3]
  lwa r11, [r3, CORNER_Y]
  lwa r12, [r1]
  lwa r13, [r1, CORNER_Y]
  sub r8, r8, r12
  sub r9, r9, r13
  sub r10, r10, r12
  sub r11, r11, r13
  mul r14, r8, r11
  mul r15, r10, r9
  sub r14, r14, r15
  bz tri.reject
  bns tri.bounds
  lda r15, [r4, TRI_FLAGS]
  and r15, r15, TRI_BOTH
  bz tri.reject
tri.bounds:
  # Only rows whose centres are in [top,bottom) belong to the triangle.
  add r15, r13, r9
  add r16, r13, r11
  mov r17, r13
  cmp r15, r13
  cmovl r13, r15
  cmovg r17, r15
  cmp r16, r13
  cmovl r13, r16
  cmp r16, r17
  cmovg r17, r16
  add r13, r13, 7
  add r17, r17, 7
  asr r13, r13, 4
  asr r17, r17, 4
  cmp r6, r13
  cmovl r6, r13
  cmp r7, r17
  cmovg r7, r17
  cmp r6, r7
  bge tri.reject
  add r15, r12, r8
  add r16, r12, r10
  and r17, r12, r15
  and r17, r17, r16
  bs tri.reject
  cmp r12, r15
  cmovg r12, r15
  cmp r12, r16
  cmovg r12, r16
  lui r15, 5120               # VIEW_W in sixteenths
  cmp r12, r15
  ble tri.setup
tri.reject:
  ret
tri.setup:
  push ra
  push bp
  mov bp, sp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  add sp, sp, TRI_LOCALS
  mov r20, r6
  mov r21, r7
  mov r22, r1
  mov r23, r2
  mov r24, r3
  mov r25, r4
  mov r26, r5
  swa r1, [bp, FIRST]
  swa r4, [bp, TRI]
  # Fold winding into the four sides once, instead of into the
  # differences of all six attributes in the C gradient calculation.
  mov r27, r14
  cmp r14, r0
  bg tri.inverse
  sub r8, r8, 0
  sub r9, r9, 0
  sub r10, r10, 0
  sub r11, r11, 0
  sub r14, r14, 0
tri.inverse:
  clz r12, r14
  lsl r13, r14, r12
  lsr r13, r13, 16
  lui r15, 0x80000000
  divu r13, r15, r13
  lsl r13, r13, 14
  lba r1, [r25, TRI_UA]
  lba r2, [r25, TRI_VA]
  lba r16, [r25, TRI_UB]
  lba r17, [r25, TRI_UC]
  lba r6, [r25, TRI_VB]
  lba r7, [r25, TRI_VC]
  sub r16, r16, r1
  sub r17, r17, r1
  sub r6, r6, r2
  sub r7, r7, r2
  mul r1, r16, r7
  mul r2, r17, r6
  sub r1, r1, r2
  sub r2, r1, 0
  cmovns r1, r2
  lsl r1, r1, 7
  mul r14, r14, 3
  lwa r2, [r26, SKIN_LOG]
  sub r3, r2, 22
  swa r3, [bp, U_SHIFT]
  mov r3, r0
  add r4, r0, 2
tri.mip:
  # Match C's signed truncation even for a wrapped area product.
  cmp r2, 4
  bz tri.texture
  div r5, r14, r4
  cmp r1, r5
  ble tri.texture
  lsl r14, r14, 2
  add r3, r3, 1
  add r2, r2, -1
  br tri.mip
tri.texture:
  lsl r4, r3, 2
  add r4, r26, r4
  lwa r4, [r4, SKIN_LEVEL]
  swa r4, [bp, TEXELS]
  lwa r4, [r26]
  swa r4, [bp, PAL]
  sub r4, r2, 32
  swa r4, [bp, COL_SHIFT]
  add r3, r3, 10
  sub r3, r3, r2
  swa r3, [bp, V_SHIFT]
  add r4, r0, 1
  lsl r4, r4, r2
  lsl r5, r4, r2
  sub r4, r5, r4
  swa r4, [bp, MASK]
  add r5, r5, -1
  swa r5, [bp, V_MASK]

  # Gradients in the same units as slope and slope_deep. r18 is
  # the shift after mulh, r19 the extra precision before it.
  add r18, r12, -20
  add r19, r0, 5
  adpc ra, 4
  br tri.gradient
  swa r1, [bp, UX]
  swa r2, [bp, UY]
  lwa r3, [bp, U_SHIFT]
  lsl r14, r1, r3
  mov r16, r6
  mov r17, r7
  adpc ra, 4
  br tri.gradient
  swa r1, [bp, VX]
  swa r2, [bp, VY]
  lwa r3, [bp, V_SHIFT]
  asr r1, r1, r3
  add r14, r14, r1
  swa r14, [bp, DUV]
  lwa r1, [r22, CORNER_Z]
  lwa r16, [r23, CORNER_Z]
  lwa r17, [r24, CORNER_Z]
  sub r16, r16, r1
  sub r17, r17, r1
  add r18, r12, -9
  mov r19, r0
  adpc ra, 4
  br tri.gradient
  swa r1, [bp, ZX]
  swa r2, [bp, ZY]
  add r18, r12, -22
  add r19, r0, 5
  lwa r5, [r22, CORNER_LIGHT]
  lwa r6, [r23, CORNER_LIGHT]
  lwa r7, [r24, CORNER_LIGHT]
  add r14, r0, 1023
  add r12, bp, RX
  mov r15, r0
  add r26, r0, 1
tri.channels:
  lsr r1, r5, r26
  lsr r16, r6, r26
  lsr r17, r7, r26
  and r1, r1, r14
  and r16, r16, r14
  and r17, r17, r14
  sub r16, r16, r1
  sub r17, r17, r1
  adpc ra, 4
  br tri.gradient
  swa r1, [r12], -4
  swa r2, [r12], -4
  asr r1, r1, 8
  lsl r1, r1, r26
  add r15, r15, r1
  add r26, r26, 10
  cmp r26, 31
  bnz tri.channels
  swa r15, [bp, DL]

  # Sort the three pointers by y. Each exchange reverses winding.
  # The long edge is on the left iff the sorted area is positive.
  lwa r1, [r22, CORNER_Y]
  lwa r2, [r23, CORNER_Y]
  lwa r3, [r24, CORNER_Y]
  cmp r1, r2
  ble tri.sort2
  mov r4, r22
  mov r22, r23
  mov r23, r4
  mov r4, r1
  mov r1, r2
  mov r2, r4
  sub r27, r27, 0
tri.sort2:
  cmp r2, r3
  ble tri.sorted
  mov r4, r23
  mov r23, r24
  mov r24, r4
  mov r2, r3
  sub r27, r27, 0
  cmp r1, r2
  ble tri.sorted
  mov r4, r22
  mov r22, r23
  mov r23, r4
  mov r2, r1
  sub r27, r27, 0
tri.sorted:
  add r26, r2, 7
  asr r26, r26, 4
  mov r1, r23
  mov r2, r24
  mov r3, r26
  cmp r3, r20
  cmovl r3, r20
  adpc ra, 4
  br tri.edge
  swa r1, [bp, LOWER_X]
  swa r2, [bp, LOWER_STEP]
  mov r1, r22
  mov r2, r24
  mov r3, r20
  adpc ra, 4
  br tri.edge
  mov r8, r1
  mov r9, r2
  mov r1, r22
  mov r2, r23
  mov r3, r20
  adpc ra, 4
  br tri.edge
  mov r22, r8
  mov r23, r9
  mov r24, r1
  mov r25, r2
  cmp r20, r26
  bl tri.row
tri.lower:
  lwa r24, [bp, LOWER_X]
  lwa r25, [bp, LOWER_STEP]
tri.row:
  # Clip the pair of active edges to the screen. Step both even for
  # an empty row. The short edge changes just once, at the middle y.
  asr r1, r22, 16
  asr r2, r24, 16
  add r22, r22, r23
  add r24, r24, r25
  mov r3, r1
  cmp r27, r0
  cmovs r1, r2
  cmovs r2, r3
  add r3, r0, VIEW_W
  cmp r1, r0
  cmovs r1, r0
  cmp r2, r3
  cmovg r2, r3
  sub r2, r2, r1
  bnps tri.next
  adpc ra, 4
  br span_fill
tri.next:
  add r20, r20, 1
  cmp r20, r21
  bge tri.end
  cmp r20, r26
  bz tri.lower
  br tri.row
tri.end:
  add sp, bp, -32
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

# r16,r17 attribute differences, r8..r11 signed sides, r13 inverse,
# r18 final shift, r19 preshift. Return dx,dy in r1,r2. Uses r3,r4.
tri.gradient:
  mul r1, r16, r11
  mul r3, r17, r9
  sub r1, r1, r3
  mul r2, r16, r10
  mul r3, r17, r8
  sub r2, r2, r3
  lsl r1, r1, r19
  lsl r2, r2, r19
  mulh r1, r1, r13
  mulh r2, r2, r13
  cmp r18, r0
  bs tri.right
  lsl r1, r1, r18
  lsl r2, r2, r18
  sub r2, r2, 0
  ret
tri.right:
  sub r3, r18, 0
  asr r1, r1, r3
  asr r2, r2, r3
  sub r2, r2, 0
  ret

# r1,r2 ordered corners, r3 first active row -> r1 x and r2 step
# in 16.16 pixels. A level short edge has no active rows. Uses r3..r7.
tri.edge:
  lwa r4, [r1]
  lwa r5, [r1, CORNER_Y]
  lwa r6, [r2]
  lwa r7, [r2, CORNER_Y]
  sub r2, r7, r5
  bz tri.flat
  sub r6, r6, r4
  lsl r6, r6, 12
  div r2, r6, r2
  lsl r3, r3, 4
  add r3, r3, 8
  sub r3, r3, r5
  mul r3, r3, r2
  lsl r1, r4, 12
  add r1, r1, r3
  movi r3, 32767              # half a pixel minus one, as in triangle
  add r1, r1, r3
  lsl r2, r2, 4
tri.flat:
  ret

# Private leaf in span_triangle's frame. r1 x, r2 count, r20 y.
# Computes the first pixel from corner A, then steps UV, depth and
# light in registers. Changes r1..r19, no result.
span_fill:
  lwa r3, [bp, FIRST]
  lwa r4, [r3]
  lwa r5, [r3, CORNER_Y]
  lsl r6, r1, 4
  add r6, r6, 8
  sub r6, r6, r4
  lsl r7, r20, 4
  add r7, r7, 8
  sub r7, r7, r5
  lwa r4, [r3, CORNER_Z]
  lsl r4, r4, 16
  lwa r8, [bp, ZX]
  lwa r9, [bp, ZY]
  asr r8, r8, 4
  asr r9, r9, 4
  mul r8, r8, r6
  mul r9, r9, r7
  add r4, r4, r8
  add r4, r4, r9
  lwa r5, [bp, TRI]
  lba r8, [r5, TRI_UA]
  lba r9, [r5, TRI_VA]
  lsl r8, r8, 10
  lsl r9, r9, 10
  lwa r10, [bp, UX]
  lwa r11, [bp, UY]
  mul r10, r10, r6
  mul r11, r11, r7
  add r10, r10, r11
  asr r10, r10, 4
  add r8, r8, r10
  lwa r10, [bp, VX]
  lwa r11, [bp, VY]
  mul r10, r10, r6
  mul r11, r11, r7
  add r10, r10, r11
  asr r10, r10, 4
  add r9, r9, r10
  lwa r10, [bp, U_SHIFT]
  lwa r11, [bp, V_SHIFT]
  lwa r12, [bp, V_MASK]
  lsl r8, r8, r10
  lsr r9, r9, r11
  and r9, r9, r12
  add r8, r8, r9
  lwa r3, [r3, CORNER_LIGHT]
  mov r9, r0
  add r10, bp, RX
  add r11, r0, 1
  add r12, r0, TRI_LIMIT
  add r13, r0, 1023
  add r14, r2, -1
fill.channel:
  # Clamp each channel first at the start and then for the distance
  # to the last pixel. Preserve fx_clamp's low-first rule when the
  # magnitude of the step exceeds the entire available range.
  lwa r15, [r10], -4
  lwa r16, [r10], -4
  mul r17, r15, r6
  mul r16, r16, r7
  add r17, r17, r16
  asr r17, r17, 12
  lsr r16, r3, r11
  and r16, r16, r13
  add r17, r17, r16
  cmovs r17, r0
  cmp r17, r12
  cmovg r17, r12
  asr r15, r15, 8
  mul r15, r15, r14
  sub r16, r15, 0
  cmovs r16, r0
  cmp r15, r0
  cmovs r15, r0
  sub r15, r12, r15
  cmovs r15, r0
  cmp r17, r15
  cmovg r17, r15
  cmp r17, r16
  cmovl r17, r16
  lsl r17, r17, r11
  or r9, r9, r17
  add r11, r11, 10
  cmp r11, 31
  bnz fill.channel
  mul r6, r20, ROW_BYTES
  lsl r7, r1, 1
  add r6, r6, r7
  lw r7, [g_pic]
  add r7, r7, r6
  lw r3, [g_deep]
  add r3, r3, r6
  and r6, r20, 3
  lsl r6, r6, 6
  adpc r10, span_dither
  add r6, r6, r10
  lda r5, [r5, TRI_FLAGS]
  and r5, r5, TRI_CLEAR
  lwa r10, [bp, ZX]
  lwa r11, [bp, DUV]
  lwa r12, [bp, DL]
  lwa r13, [bp, MASK]
  lwa r14, [bp, COL_SHIFT]
  movi r15, SHADE_MASK
  movi r16, LIGHT_BITS
  push ra                       # fourth scratch register for the three lookups
fill.pixel:
  lsr r17, r4, 16
  lda r18, [r3]
  cmp r17, r18
  bb fill.next
  and r18, r8, r13
  lsr r19, r8, r14
  add r18, r18, r19
  lwa r19, [bp, TEXELS]
  add r18, r18, r19
  lba r18, [r18]
  cmp r18, r0
  bnz fill.paint
  cmp r5, r0
  bnz fill.next
fill.paint:
  sda r17, [r3]
  and r17, r1, 3
  lsl r17, r17, 3
  add r17, r6, r17
  lwa r19, [bp, PAL]
  lsl r18, r18, 2
  add r18, r19, r18
  lwa r18, [r18]
  lwa r19, [r17]
  add r19, r9, r19
  and r19, r19, r16
  or r18, r18, r19
  lwa r17, [r17, 4]
  lsl r19, r18, 4
  and r19, r19, r15
  add r19, r17, r19
  lda ra, [r19]
  lsr r19, r18, 6
  and r19, r19, r15
  add r19, r17, r19
  lda r19, [r19, 2]
  lsr r18, r18, 16
  and r18, r18, r15
  add r18, r17, r18
  lda r18, [r18, 4]
  or r18, r18, r19
  or r18, r18, ra
  sda r18, [r7]
fill.next:
  add r7, r7, 2
  add r3, r3, 2
  add r1, r1, 1
  add r8, r8, r11
  add r9, r9, r12
  add r4, r4, r10
  add r2, r2, -1
  bnz fill.pixel
  pop ra
  ret

# Project a convex polygon. r1 Eye, r2 corner indices, r3 count (3..24),
# r4 reversed winding, r5 focal length, r6 vertex array, r7/r8 pointers
# to first and past-last rows. Return the base row of the equations, or
# -1 when rejected. As in draw.c, a near or rear vertex disables only
# the bound from projected heights. Edge planes still clip every row.
# The frame saves r20..r27 and holds 24 direction triples and a copy of
# the first for the closing edge. No pointers into it escape the call.
  .define DIR_SPACE -300
  .define EYE_FX 12
  .define EYE_FY 16
  .define EYE_FZ 20
  .define EYE_UP 36
  .define EYE_FW 48
  .define EDGE_NEAR 20000
  .define ROW_CENTRE 30080      # (VIEW_H - 1) * 128
  .define X_LIMIT 1073741824
  .define Q_LIMIT 262000
  .define LAST_Y 235
  .define LEFT_BIAS 657151      # 159.5 * 4096 + 4095 - 256
  .define RIGHT_BIAS 657664     # 159.5 * 4096 + 4096 + 256
  .global span_outline
# Inputs: r1 Eye*, r2 unsigned short* corners, r3 count, r4 turned, r5 focal,
# r6 Vert* verts, r7 int* first, r8 int* end. Outputs: r1 row base (or -1 if
# clipped), writes [first, end) and fills span_left/span_right. Preserves r20..r27, bp, ra.
span_outline:
  push ra
  push bp
  mov bp, sp
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  add sp, sp, DIR_SPACE
  mov r20, r1
  mov r21, r3
  mov r22, r4
  mov r23, r5
  mov r24, r7
  mov r25, r8
  lwa r7, [r1]
  lwa r8, [r1, 4]
  lwa r9, [r1, 8]
  lwa r10, [r1, EYE_FX]
  lwa r11, [r1, EYE_FY]
  lwa r12, [r1, EYE_FZ]
  lsl r7, r7, 4
  lsl r8, r8, 4
  lsl r9, r9, 4
  add r7, r7, r10
  add r8, r8, r11
  add r9, r9, r12
  lui r26, X_LIMIT
  sub r27, r26, 0
  mov r4, sp
  mov r5, r0                    # number at or ahead of the eye
  mov r19, r0                   # any vertex nearer than EDGE_NEAR
  movi r18, EDGE_NEAR
outline.vertex:
  # Normalize the largest component to thirteen bits, shifting negative
  # coordinates arithmetically. Four fractional bits precede this shift.
  lda r10, [r2], 2
  lsl r10, r10, 3
  add r10, r6, r10
  lda r11, [r10]
  lda r12, [r10, 2]
  lda r13, [r10, 4]
  sxtd r11, r11
  sxtd r12, r12
  sxtd r13, r13
  lsl r11, r11, 4
  lsl r12, r12, 4
  lsl r13, r13, 4
  sub r11, r11, r7
  sub r12, r12, r8
  sub r13, r13, r9
  sub r14, r11, 0
  cmovs r14, r11
  sub r15, r12, 0
  cmovs r15, r12
  sub r16, r13, 0
  cmovs r16, r13
  or r14, r14, r15
  or r14, r14, r16
  clz r14, r14
  sub r14, r14, 19
  bs outline.expand
  asr r11, r11, r14
  asr r12, r12, r14
  asr r13, r13, r14
  br outline.store
outline.expand:
  sub r14, r14, 0
  lsl r11, r11, r14
  lsl r12, r12, r14
  lsl r13, r13, r14
outline.store:
  swa r11, [r4], 4
  swa r12, [r4], 4
  swa r13, [r4], 4
  lwa r14, [r20, EYE_FW]
  lwa r15, [r20, 52]
  lwa r16, [r20, 56]
  mul r14, r14, r11
  mul r15, r15, r12
  mul r16, r16, r13
  add r14, r14, r15
  add r14, r14, r16
  asr r14, r14, 7
  cmp r14, r18
  cmovl r19, r18
  cmp r14, r0
  bs outline.more
  add r5, r5, 1
  cmp r19, r0
  bnz outline.more
  # Only positive distances >= EDGE_NEAR reach this point. Their
  # height quotient cannot reach the C clamp (INT_MAX / 20000).
  lwa r15, [r20, EYE_UP]
  lwa r16, [r20, 40]
  lwa r17, [r20, 44]
  mul r11, r11, r15
  mul r12, r12, r16
  mul r13, r13, r17
  add r11, r11, r12
  add r11, r11, r13
  asr r11, r11, 7
  mul r11, r11, r23
  div r12, r11, r14
  mod r13, r11, r14
  lsl r12, r12, 8
  lsl r13, r13, 8
  div r13, r13, r14
  movi r15, ROW_CENTRE
  sub r15, r15, r12
  sub r15, r15, r13
  cmp r15, r26
  cmovl r26, r15
  cmp r15, r27
  cmovg r27, r15
outline.more:
  add r3, r3, -1
  bnz outline.vertex
  cmp r5, r0
  bz outline.reject
  lwa r1, [r24]
  lwa r2, [r25]
  cmp r19, r0
  bnz outline.edges
  add r26, r26, -24
  add r27, r27, 24
  asr r26, r26, 8
  asr r27, r27, 8
  add r27, r27, 1
  cmp r1, r26
  cmovl r1, r26
  cmp r2, r27
  cmovg r2, r27
  cmp r1, r2
  bge outline.reject
outline.edges:
  # The caller publishes Window.left and Window.right for this call.
  # Compare rounded screen columns to those half-open bounds.
  lw r19, [span_bounds]
  lwa r18, [r19]
  lwa r19, [r19, 4]
  lwa r5, [sp]
  lwa r6, [sp, 4]
  lwa r7, [sp, 8]
  swa r5, [r4]
  swa r6, [r4, 4]
  swa r7, [r4, 8]
  mov r26, r1                  # base row, unchanged for all edge planes
  mov r27, sp
  lsl r23, r23, 1
  lsl r3, r1, 1
  sub r3, r3, LAST_Y
  adpc r4, span_left
  adpc r5, span_right
outline.edge:
  # The cross product must be reversed before mulh: negating the
  # rounded high products instead would change edge pixels.
  lwa r6, [r27], 4
  lwa r7, [r27], 4
  lwa r8, [r27], 4
  lwa r9, [r27]
  lwa r10, [r27, 4]
  lwa r11, [r27, 8]
  mul r12, r7, r11
  mul r13, r8, r10
  sub r12, r12, r13
  mul r13, r8, r9
  mul r14, r6, r11
  sub r13, r13, r14
  mul r14, r6, r10
  mul r15, r7, r9
  sub r14, r14, r15
  lsl r12, r12, 3
  lsl r13, r13, 3
  lsl r14, r14, 3
  cmp r22, r0
  bz outline.axes
  sub r12, r12, 0
  sub r13, r13, 0
  sub r14, r14, 0
outline.axes:
  lwa r15, [r20, 24]
  lsl r15, r15, 16
  mulh r15, r15, r12
  lwa r16, [r20, 28]
  lsl r16, r16, 16
  mulh r16, r16, r13
  lwa r17, [r20, 32]
  lsl r17, r17, 16
  mulh r17, r17, r14
  add r15, r15, r16
  add r15, r15, r17
  asr r6, r15, 8
  lwa r15, [r20, 36]
  lsl r15, r15, 16
  mulh r15, r15, r12
  lwa r16, [r20, 40]
  lsl r16, r16, 16
  mulh r16, r16, r13
  lwa r17, [r20, 44]
  lsl r17, r17, 16
  mulh r17, r17, r14
  add r15, r15, r16
  add r15, r15, r17
  asr r7, r15, 8
  lwa r15, [r20, 48]
  lsl r15, r15, 16
  mulh r15, r15, r12
  lwa r16, [r20, 52]
  lsl r16, r16, 16
  mulh r16, r16, r13
  lwa r17, [r20, 56]
  lsl r17, r17, 16
  mulh r17, r17, r14
  add r15, r15, r16
  add r15, r15, r17
  asr r8, r15, 8
  # r6..r8 are the products with right, up and forward. r9 is
  # the edge equation at screen centre x on the initial row.
  mul r9, r8, r23
  mul r10, r7, r3
  add r9, r9, r10
  sub r10, r7, 0
  cmovs r10, r7
  sub r11, r6, 0
  cmovs r11, r6
  lsl r11, r11, 10
  cmp r10, r11
  bg outline.level
  cmp r6, r0
  bz outline.constant
  mov r10, r9
  lsl r11, r6, 1
  adpc ra, 4
  br outline.quot
  mov r8, r10
  lui r11, X_LIMIT
  cmp r8, r11
  bz outline.remote
  sub r11, r11, 0
  cmp r8, r11
  bz outline.remote
  mov r10, r7
  mov r11, r6
  adpc ra, 4
  br outline.quot
  # A line is monotone from the base row through the last candidate.
  # Its start fits within X_LIMIT plus the bias, and 235 increments
  # of at most 1024 pixels (steeper edges went to outline.level) still
  # fit in a signed word. Reject only when both ends exclude the window.
  # Omit an edge if it cannot tighten even the widest possible row.
  # Keep the original base and first row for identical depth rounding.
  sub r12, r2, r26
  add r12, r12, -1
  mul r12, r12, r10
  cmp r6, r0
  bs outline.right
  movi r11, LEFT_BIAS
  sub r11, r11, r8
  add r12, r11, r12
  asr r13, r11, 12
  asr r12, r12, 12
  mov r14, r13
  cmp r13, r12
  cmovg r13, r12
  cmovl r14, r12
  cmp r13, r19
  bge outline.reject
  cmp r14, r18
  ble outline.next
  swa r11, [r4], 4
  swa r10, [r4], 4
  br outline.next
outline.right:
  movi r11, RIGHT_BIAS
  sub r11, r11, r8
  add r12, r11, r12
  asr r13, r11, 12
  asr r12, r12, 12
  mov r14, r13
  cmp r13, r12
  cmovg r13, r12
  cmovl r14, r12
  cmp r13, r19
  bge outline.next
  cmp r14, r18
  ble outline.reject
  swa r11, [r5], 4
  swa r10, [r5], 4
  br outline.next
outline.remote:
  xor r11, r8, r6
  bs outline.reject
  br outline.next
outline.constant:
  cmp r9, r0
  bs outline.reject
  br outline.next
outline.level:
  # Nearly horizontal edges constrain the row interval itself. The
  # two signs round in opposite directions at a shared boundary.
  asr r10, r7, 3
  lsl r11, r7, 1
  bs outline.top
  add r9, r9, r10
  bs outline.reject
  div r9, r9, r11
  add r9, r9, r26
  add r9, r9, 1
  cmp r2, r9
  cmovg r2, r9
  br outline.check
outline.top:
  sub r9, r9, r10
  bns outline.next
  sub r9, r9, 0
  sub r9, r9, r11
  add r9, r9, -1
  sub r11, r11, 0
  div r9, r9, r11
  add r9, r9, r26
  cmp r1, r9
  cmovl r1, r9
outline.check:
  cmp r1, r2
  bge outline.reject
outline.next:
  add r21, r21, -1
  bnz outline.edge
  # Each corner emits at most one line, so the 24-corner limit
  # cannot overflow either 32-entry list. Publish only on success.
  adpc r6, span_left
  adpc r7, span_right
  sub r4, r4, r6
  sub r5, r5, r7
  lsr r4, r4, 3
  lsr r5, r5, 3
  sw r4, [span_nleft]
  sw r5, [span_nright]
  swa r1, [r24]
  swa r2, [r25]
  mov r1, r26
  br outline.return
outline.reject:
  add r1, r0, -1
outline.return:
  add sp, bp, -32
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

# Private signed quot12. r10 numerator, r11 nonzero denominator ->
# r10 rounded quotient. Uses r12..r16. Split the remainder into eight
# and five fractional bits so the shifts never lose a significant bit.
outline.quot:
  div r12, r10, r11
  movi r13, Q_LIMIT
  cmp r12, r13
  bg outline.positive
  sub r13, r13, 0
  cmp r12, r13
  bl outline.negative
  mod r13, r10, r11
  lsl r13, r13, 8
  div r14, r13, r11
  mod r15, r13, r11
  lsl r15, r15, 5
  div r15, r15, r11
  lsl r14, r14, 5
  add r14, r14, r15
  add r14, r14, 1
  asr r14, r14, 1
  lsl r12, r12, 12
  add r10, r12, r14
  ret
outline.positive:
  lui r10, X_LIMIT
  ret
outline.negative:
  lui r10, X_LIMIT
  sub r10, r10, 0
  ret

  .global span_outside
# r1,r2 signed halfword corners, r3 four inward normals, r4 Eye (ux,uy,uz
# are its first three words). Return 1 in r1 if wholly outside. Leaf, no
# stack. Subtract the eye once, then select the corner furthest inward
# on each plane. Keep the same one-unit tolerance as outside in draw.c.
span_outside:
  lda r5, [r1]
  lda r6, [r1, 2]
  lda r7, [r1, 4]
  lda r8, [r2]
  lda r9, [r2, 2]
  lda r10, [r2, 4]
  lwa r11, [r4]
  lwa r12, [r4, 4]
  lwa r13, [r4, 8]
  sxtd r5, r5
  sxtd r6, r6
  sxtd r7, r7
  sxtd r8, r8
  sxtd r9, r9
  sxtd r10, r10
  sub r5, r5, r11
  sub r6, r6, r12
  sub r7, r7, r13
  sub r8, r8, r11
  sub r9, r9, r12
  sub r10, r10, r13
  movi r14, -16384
  add r15, r0, 4
  add r1, r0, 1
outside.plane:
  lwa r11, [r3], 4
  lwa r12, [r3], 4
  lwa r13, [r3], 4
  mov r16, r8
  mov r17, r9
  mov r18, r10
  cmp r11, r0
  cmovs r16, r5
  cmp r12, r0
  cmovs r17, r6
  cmp r13, r0
  cmovs r18, r7
  mul r16, r16, r11
  mul r17, r17, r12
  mul r18, r18, r13
  add r16, r16, r17
  add r16, r16, r18
  cmp r16, r14
  bl outside.done
  add r15, r15, -1
  bnz outside.plane
  mov r1, r0
outside.done:
  ret

# Soft shadow on a level floor. Byte offsets in figure.c's ShadeRow.
  .define SHADE_SLOPE 0
  .define SHADE_WINDOW 4
  .define SHADE_OFF 8
  .define SHADE_LESS 12
  .define SHADE_PART 16
  .define SHADE_DOTS 20
  .define SHADE_LEFT 24

# User-mode leaf. r1 colour and r2 depth point at the first sample,
# r3..r4 inclusive screen columns, r5 horizontal distance and r6 step
# in 1/256 units, r7 lower depth limit times 256, r8 row parameters.
# The caller owns a nonempty clipped interval. Writes colour only.
# Clobbers caller-saved r1..r19 and flags. No stack, TLS or traps.
  .global span_shade
span_shade:
  lwa r9, [r8, SHADE_SLOPE]
  movi r10, 0xF0F
  lwa r11, [r8, SHADE_WINDOW]
  lwa r12, [r8, SHADE_OFF]
  lwa r13, [r8, SHADE_LESS]
  lwa r14, [r8, SHADE_PART]
  lwa r15, [r8, SHADE_DOTS]
  lwa r8, [r8, SHADE_LEFT]
shadow.pixel:
  # Subtract the lower edge of the depth window. A sample below
  # it wraps above the window width in the unsigned comparison.
  lda r16, [r2], 2
  asr r17, r7, 8
  sub r16, r16, r17
  cmp r16, r11
  ba shadow.next

  # Retain both truncations of the squared radius calculation.
  # Bin 15 and anything beyond the disk leave the pixel alone.
  asr r16, r5, 8
  mul r16, r16, r16
  add r16, r16, r12
  asr r16, r16, r13
  mul r16, r16, r14
  asr r16, r16, 16
  cmp r16, 14
  bl shadow.next             # immediate compare sets flags for 14 - bin
  add r16, r8, r16
  lba r16, [r16]
  and r17, r3, 3
  add r17, r15, r17
  lba r17, [r17]

  # Green is already scaled by sixteen. The red and blue products
  # each fit in a byte even after adding the same dither to both.
  lda r18, [r1]
  and r19, r18, 0xF0
  mul r19, r19, r16
  lsr r19, r19, 4
  add r19, r19, r17
  and r19, r19, 0xF0
  and r18, r18, r10
  mul r18, r18, r16
  mul r17, r17, 0x101
  add r18, r18, r17
  lsr r18, r18, 4
  and r18, r18, r10
  or r18, r18, r19
  sda r18, [r1]
shadow.next:
  add r1, r1, 2
  add r5, r5, r6
  add r7, r7, r9
  add r3, r3, 1
  cmp r3, r4
  ble shadow.pixel
  ret

# Group the two edge arrays and the grain/shade pairs to reduce pressure
# on the sixteen-entry TLB. Each array has 32 pairs of four-byte words
# (LINES_MAX Lines, or four dither rows of eight pairs). User mode, no
# TLS. The parent initializes span_dither before forking. No worker writes
# that table, and each process owns both of its mutable edge arrays.
  .define PAIR_BYTES 256
  .bss
  .align 1024
  .global span_left
span_left:
  .space PAIR_BYTES
  .global span_right
span_right:
  .space PAIR_BYTES
  .global span_dither
span_dither:
  .space PAIR_BYTES
