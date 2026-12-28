# Inner loops of the sky, of reflections and of corners, in user mode. The
# caller owns these rows until the crew barrier. Textures and tables are
# read-only here.
  .text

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
  # Four tints as words: lamps scaled by the style, sky, dusk, dawn. The
  # two last are often black, and then the corners need not ask for them.
  add sp, sp, -56
  lda r10, [r4, 64]
  sxtd r10, r10
  mul r10, r10, r6
  swa r10, [sp, 0]
  lda r10, [r4, 66]
  sxtd r10, r10
  mul r10, r10, r6
  swa r10, [sp, 4]
  lda r10, [r4, 68]
  sxtd r10, r10
  mul r10, r10, r6
  swa r10, [sp, 8]
  lda r10, [r4, 40]
  sxtd r10, r10
  swa r10, [sp, 12]
  lda r11, [r4, 42]
  sxtd r11, r11
  swa r11, [sp, 16]
  lda r12, [r4, 44]
  sxtd r12, r12
  swa r12, [sp, 20]
  lda r10, [r4, 48]
  sxtd r10, r10
  swa r10, [sp, 24]
  lda r11, [r4, 50]
  sxtd r11, r11
  swa r11, [sp, 28]
  lda r12, [r4, 52]
  sxtd r12, r12
  swa r12, [sp, 32]
  or r10, r10, r11
  or r10, r10, r12
  swa r10, [sp, 48]
  lda r10, [r4, 56]
  sxtd r10, r10
  swa r10, [sp, 36]
  lda r11, [r4, 58]
  sxtd r11, r11
  swa r11, [sp, 40]
  lda r12, [r4, 60]
  sxtd r12, r12
  swa r12, [sp, 44]
  or r10, r10, r11
  or r10, r10, r12
  swa r10, [sp, 52]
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
  # The corner stores the light of lamps, r g b, then how much of the sky,
  # the evening and the morning sun falls on it.
  lba r14, [r2, 9]
  lwa r10, [sp, 12]
  mul r10, r10, r14
  lwa r11, [sp, 16]
  mul r11, r11, r14
  lwa r12, [sp, 20]
  mul r12, r12, r14
  lwa r14, [sp, 48]
  cmp r14, r0
  bz project.dusk
  lba r14, [r2, 10]
  lwa r13, [sp, 24]
  mul r13, r13, r14
  add r10, r10, r13
  lwa r13, [sp, 28]
  mul r13, r13, r14
  add r11, r11, r13
  lwa r13, [sp, 32]
  mul r13, r13, r14
  add r12, r12, r13
project.dusk:
  lwa r14, [sp, 52]
  cmp r14, r0
  bz project.dawn
  lba r14, [r2, 11]
  lwa r13, [sp, 36]
  mul r13, r13, r14
  add r10, r10, r13
  lwa r13, [sp, 40]
  mul r13, r13, r14
  add r11, r11, r13
  lwa r13, [sp, 44]
  mul r13, r13, r14
  add r12, r12, r13
project.dawn:
  lba r14, [r2, 6]
  lwa r13, [sp, 0]
  mul r13, r13, r14
  asr r13, r13, 3
  add r13, r13, r10
  asr r13, r13, 8
  cmp r13, ra
  cmovg r13, ra
  swa r13, [r1, 12]
  lba r14, [r2, 7]
  lwa r13, [sp, 4]
  mul r13, r13, r14
  asr r13, r13, 3
  add r13, r13, r11
  asr r13, r13, 8
  cmp r13, ra
  cmovg r13, ra
  swa r13, [r1, 16]
  lba r14, [r2, 8]
  lwa r13, [sp, 8]
  mul r13, r13, r14
  asr r13, r13, 3
  add r13, r13, r12
  asr r13, r13, 8
  cmp r13, ra
  cmovg r13, ra
  swa r13, [r1, 20]
  add r2, r2, 12
  add r1, r1, 40
  add r3, r3, -1
  bnz project.next
  add sp, sp, 56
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

# The C code begins on a page of its own, so that what lies together there
# does not depend on the length of this file.
  .align 4096
