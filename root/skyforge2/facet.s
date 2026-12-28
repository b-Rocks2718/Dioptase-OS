# Figures: corners, faces and pixels, and light. Written by
# tools/draw/facets.py; change it there. The C of the same steps is in
# span.c and, for light, in glow.c.
#
# User mode, or the single core of the bare test. The parent alone runs
# facet_project and facet_submit, before it publishes the bank, and each
# hand runs facet_paint for the rows that it has claimed. No calls, no
# atomics, no TLS. All of them keep r20 to r27, ra and bp on the word
# aligned descending stack and clobber r1 to r19 and the flags.
.text
# r1 struct Place, r2 words with the number of a corner in the pose and,
# from bit 16, its byte offset in the output, r3 how many, r4 the first
# struct Corner, r5 struct Tone for each normal. Every corner is in front
# of the near plane and within twice its depth of the axis.
# r2 list, r3 count, r4 out, r5 tones, r18 post, r19 focal, r20 a, r21 b,
# r22 normals, r23 mix, r24 x, r25 y, r26 z, r27 t, r1 u, ra w, bp item,
# r6 m0, r7 m1, r8 m2, r9 m3, r10 m4, r11 m5, r12 m6, r13 m7, r14 m8, r15 at0,
# r16 at1, r17 at2.
.global facet_project
facet_project:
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
  lwa r6, [r1, 0]
  lwa r7, [r1, 4]
  lwa r8, [r1, 8]
  lwa r9, [r1, 12]
  lwa r10, [r1, 16]
  lwa r11, [r1, 20]
  lwa r12, [r1, 24]
  lwa r13, [r1, 28]
  lwa r14, [r1, 32]
  lwa r15, [r1, 36]
  lwa r16, [r1, 40]
  lwa r17, [r1, 44]
  lwa r18, [r1, 48]
  lwa r19, [r1, 52]
  lwa r23, [r1, 56]
  lwa r20, [r1, 60]
  lwa r21, [r1, 64]
  lwa r22, [r1, 68]
project.corner:
  lwa bp, [r2], 4
  lsl r27, bp, 16
  lsr r27, r27, 14
  add r1, r27, r20
  lwa r1, [r1]
  lsl r24, r1, 22
  lsr r24, r24, 22
  lsl r25, r1, 12
  lsr r25, r25, 22
  lsr r26, r1, 20
  cmp r23, r0
  bz project.posed
  # Part of the way to the other pose, in 256ths.
  add r1, r27, r21
  lwa r1, [r1]
  lsl ra, r1, 22
  lsr ra, ra, 22
  sub ra, ra, r24
  mul ra, ra, r23
  asr ra, ra, 8
  add r24, r24, ra
  lsl ra, r1, 12
  lsr ra, ra, 22
  sub ra, ra, r25
  mul ra, ra, r23
  asr ra, ra, 8
  add r25, r25, ra
  lsr ra, r1, 20
  sub ra, ra, r26
  mul ra, ra, r23
  asr ra, ra, 8
  add r26, r26, ra
project.posed:
  # Both lights of the normal go into the corner as they are.
  lsr r27, r27, 2
  add r27, r27, r22
  lba r27, [r27]
  lsl r27, r27, 4
  add r27, r27, r5
  lsr bp, bp, 16
  add bp, bp, r4
  lwa r1, [r27]
  lwa ra, [r27, 4]
  swa r1, [bp, 8]
  swa ra, [bp, 12]
  # Where it is, in the eye's space.
  mul r27, r12, r24
  mul r1, r13, r25
  add r27, r27, r1
  mul r1, r14, r26
  add r27, r27, r1
  asr r27, r27, r18
  add r27, r27, r17
  asr r27, r27, 8
  lui ra, 0x80000000
  divu ra, ra, r27
  swa ra, [bp, 4]
  mul r1, r6, r24
  mul ra, r7, r25
  add r1, r1, ra
  mul ra, r8, r26
  add r1, r1, ra
  asr r1, r1, r18
  add r1, r1, r15
  asr r1, r1, 8
  mul r24, r9, r24
  mul r25, r10, r25
  add r24, r24, r25
  mul r26, r11, r26
  add r24, r24, r26
  asr r24, r24, r18
  add r24, r24, r16
  asr r24, r24, 8
  mul r1, r1, r19
  div r1, r1, r27
  add r1, r1, 1280
  add r1, r1, 1280
  mul r24, r24, r19
  div r24, r24, r27
  add r24, r24, 1888
  lsl r24, r24, 16
  tncd r1, r1
  or r1, r1, r24
  swa r1, [bp]
project.next:
  add r3, r3, -1
  bnz project.corner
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
# The same for a figure that comes near the eye: struct View for every
# corner too. Those behind the near plane or more than twice as far aside
# as ahead are not projected.
.global facet_project_near
facet_project_near:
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
  add sp, sp, -4
  lwa r6, [r1, 0]
  lwa r7, [r1, 4]
  lwa r8, [r1, 8]
  lwa r9, [r1, 12]
  lwa r10, [r1, 16]
  lwa r11, [r1, 20]
  lwa r12, [r1, 24]
  lwa r13, [r1, 28]
  lwa r14, [r1, 32]
  lwa r15, [r1, 36]
  lwa r16, [r1, 40]
  lwa r17, [r1, 44]
  lwa r18, [r1, 48]
  lwa r19, [r1, 52]
  lwa r23, [r1, 56]
  lwa r20, [r1, 60]
  lwa r21, [r1, 64]
  lwa r22, [r1, 68]
  lwa r27, [r1, 72]
  swa r27, [sp]
near.project.corner:
  lwa bp, [r2], 4
  lsl r27, bp, 16
  lsr r27, r27, 14
  add r1, r27, r20
  lwa r1, [r1]
  lsl r24, r1, 22
  lsr r24, r24, 22
  lsl r25, r1, 12
  lsr r25, r25, 22
  lsr r26, r1, 20
  cmp r23, r0
  bz near.project.posed
  # Part of the way to the other pose, in 256ths.
  add r1, r27, r21
  lwa r1, [r1]
  lsl ra, r1, 22
  lsr ra, ra, 22
  sub ra, ra, r24
  mul ra, ra, r23
  asr ra, ra, 8
  add r24, r24, ra
  lsl ra, r1, 12
  lsr ra, ra, 22
  sub ra, ra, r25
  mul ra, ra, r23
  asr ra, ra, 8
  add r25, r25, ra
  lsr ra, r1, 20
  sub ra, ra, r26
  mul ra, ra, r23
  asr ra, ra, 8
  add r26, r26, ra
near.project.posed:
  # Both lights of the normal go into the corner as they are.
  lsr r27, r27, 2
  add r27, r27, r22
  lba r27, [r27]
  lsl r27, r27, 4
  add r27, r27, r5
  lsr bp, bp, 16
  add bp, bp, r4
  lwa r1, [r27]
  lwa ra, [r27, 4]
  swa r1, [bp, 8]
  swa ra, [bp, 12]
  # Where it is, in the eye's space.
  mul r27, r12, r24
  mul r1, r13, r25
  add r27, r27, r1
  mul r1, r14, r26
  add r27, r27, r1
  asr r27, r27, r18
  add r27, r27, r17
  asr r27, r27, 8
  mul r1, r6, r24
  mul ra, r7, r25
  add r1, r1, ra
  mul ra, r8, r26
  add r1, r1, ra
  asr r1, r1, r18
  add r1, r1, r15
  asr r1, r1, 8
  mul r24, r9, r24
  mul r25, r10, r25
  add r24, r24, r25
  mul r26, r11, r26
  add r24, r24, r26
  asr r24, r24, r18
  add r24, r24, r16
  asr r24, r24, 8
  sub ra, bp, r4
  lwa r25, [sp]
  add ra, ra, r25
  swa r1, [ra]
  swa r24, [ra, 4]
  swa r27, [ra, 8]
  cmp r1, r27
  setg r25
  lsl r25, r25, 1
  cmp r24, r27
  setg r26
  lsl r26, r26, 3
  or r25, r25, r26
  add r26, r1, r27
  lsr r26, r26, 31
  lsl r26, r26, 2
  or r25, r25, r26
  add r26, r24, r27
  lsr r26, r26, 31
  lsl r26, r26, 4
  or r25, r25, r26
  cmp r27, 128
  bg near.project.behind
  swa r25, [ra, 12]
  # Farther out than twice the depth on any side: to be cut.
  sub r26, r0, r1
  cmovs r26, r1
  sub ra, r0, r24
  cmovs ra, r24
  cmp ra, r26
  cmovl ra, r26
  lsl r26, r27, 1
  cmp ra, r26
  ble near.project.inside
  or r25, r25, 32
  sub ra, bp, r4
  lwa r26, [sp]
  add ra, ra, r26
  swa r25, [ra, 12]
  br near.project.next
near.project.behind:
  or r25, r25, 33
  swa r25, [ra, 12]
  br near.project.next
near.project.inside:
  lui ra, 0x80000000
  divu ra, ra, r27
  movi r26, 0xffffff
  cmp ra, r26
  cmova ra, r26
  swa ra, [bp, 4]
  mul r1, r1, r19
  div r1, r1, r27
  add r1, r1, 1280
  add r1, r1, 1280
  mul r24, r24, r19
  div r24, r24, r27
  add r24, r24, 1888
  lsl r24, r24, 16
  tncd r1, r1
  or r1, r1, r24
  swa r1, [bp]
near.project.next:
  add r3, r3, -1
  bnz near.project.corner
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
  ret
# r1 struct Lighting, r2 the corners of a figure as for facet_project,
# r3 how many, r4 the number of each corner's normal, r5 the normals,
# three halfwords each, r6 struct Tone for each of them. A normal that
# this figure has not had yet gets its worn and its shining light.
# r1 light, r2 list, r3 count, r4 normals, r5 table, r6 tones, r16 direct,
# r17 serial, r18 tone, r19 x, r20 y, r21 z, r22 towards, r23 facing, r24 up,
# r25 sun, r26 sky, r27 bounce, r7 rim, ra t, bp u, r8 v, r9 w, r10 spot,
# r11 strength, r12 e0, r13 e1, r14 e2, r15 s.
.global facet_shade
facet_shade:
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
  lwa r16, [r1, 44]
  lwa r17, [r1, 80]
  lwa r15, [r1, 84]
shade.corner:
  lwa ra, [r2], 4
  tncd ra, ra
  add ra, ra, r4
  lba ra, [ra]
  lsl r18, ra, 4
  add r18, r18, r6
  lwa bp, [r18, 8]
  cmp bp, r17
  bz shade.next
  swa r17, [r18, 8]
  mul ra, ra, 6
  add ra, ra, r5
  lda r19, [ra]
  sxtd r19, r19
  lda r20, [ra, 2]
  sxtd r20, r20
  lda r21, [ra, 4]
  sxtd r21, r21
  lwa r22, [r1, 0]
  mul r22, r22, r19
  lwa ra, [r1, 4]
  mul ra, ra, r20
  add r22, r22, ra
  lwa ra, [r1, 8]
  mul ra, ra, r21
  add r22, r22, ra
  asr r22, r22, 14
  lwa r23, [r1, 12]
  mul r23, r23, r19
  lwa ra, [r1, 16]
  mul ra, ra, r20
  add r23, r23, ra
  lwa ra, [r1, 20]
  mul ra, ra, r21
  add r23, r23, ra
  asr r23, r23, 14
  lwa r24, [r1, 24]
  mul r24, r24, r19
  lwa ra, [r1, 28]
  mul ra, ra, r20
  add r24, r24, ra
  lwa ra, [r1, 32]
  mul ra, ra, r21
  add r24, r24, ra
  asr r24, r24, 14
  mul r25, r23, r16
  asr r25, r25, 14
  cmp r23, r0
  cmovl r25, r0
  asr r26, r24, 8
  add r26, r26, 208
  movi r27, 16384
  sub r27, r27, r24
  asr r27, r27, 8
  # Brighter towards the outline when the sun stands behind.
  sub ra, r0, r22
  cmovs ra, r22
  asr ra, ra, 6
  sub ra, ra, 256
  mul ra, ra, ra
  asr ra, ra, 8
  lwa bp, [r1, 48]
  mul ra, ra, bp
  asr ra, ra, 8
  mul ra, ra, r16
  asr r7, ra, 8
  asr ra, r7, 1
  add r25, r25, ra
  lwa r19, [r1, 56]
  mul r19, r19, r26
  lwa ra, [r1, 68]
  mul ra, ra, r25
  add r19, r19, ra
  mul ra, r27, 156
  add r19, r19, ra
  asr r19, r19, 8
  add r19, r19, 12
  lwa r20, [r1, 60]
  mul r20, r20, r26
  lwa ra, [r1, 72]
  mul ra, ra, r25
  add r20, r20, ra
  mul ra, r27, 99
  add r20, r20, ra
  asr r20, r20, 8
  add r20, r20, 10
  lwa r21, [r1, 64]
  mul r21, r21, r26
  lwa ra, [r1, 76]
  mul ra, ra, r25
  add r21, r21, ra
  mul ra, r27, 55
  add r21, r21, ra
  asr r21, r21, 8
  add r21, r21, 8
  lwa ra, [r1, 52]
  cmp ra, r0
  bz shade.cool
  cmp r24, r0
  bge shade.cool
  sub bp, r0, r24
  mul ra, ra, bp
  asr ra, ra, 14
  add r19, r19, ra
  asr ra, ra, 2
  add r20, r20, ra
shade.cool:
  add bp, r0, 8
  add r8, r0, 487
  cmp r19, bp
  cmovl r19, bp
  cmp r19, r8
  cmovg r19, r8
  cmp r20, bp
  cmovl r20, bp
  cmp r20, r8
  cmovg r20, r8
  cmp r21, bp
  cmovl r21, bp
  cmp r21, r8
  cmovg r21, r8
  lsl ra, r21, 10
  add ra, ra, r20
  lsl ra, ra, 10
  add ra, ra, r19
  swa ra, [r18]
  swa ra, [r18, 4]
  cmp r15, r0
  bz shade.next
  # What a mirror shows: sky or ground, dark along the horizon, and the
  # sun, which five squarings draw together.
  mul ra, r22, r24
  lsl ra, ra, 1
  asr ra, ra, 14
  lwa bp, [r1, 36]
  sub ra, ra, bp
  asr r9, ra, 6
  mul r10, r22, r23
  lsl r10, r10, 1
  asr r10, r10, 14
  lwa bp, [r1, 40]
  sub r10, r10, bp
  cmp r10, r0
  cmovl r10, r0
  movi bp, 16384
  cmp r10, bp
  cmovg r10, bp
  mul r10, r10, r10
  asr r10, r10, 14
  mul r10, r10, r10
  asr r10, r10, 14
  mul r10, r10, r10
  asr r10, r10, 14
  mul r10, r10, r10
  asr r10, r10, 14
  mul r10, r10, r10
  asr r10, r10, 14

  mul r10, r10, r16
  asr r10, r10, 14
  add r10, r10, r7
  sub r11, r0, r9
  cmovs r11, r9
  add r11, r11, -14
  mul r11, r11, 5
  cmp r11, r0
  cmovl r11, r0
  add bp, r0, 256
  cmp r11, bp
  cmovg r11, bp
  lwa bp, [r1, 88]
  mul r11, r11, bp
  asr r11, r11, 8
  asr ra, r9, 2
  sub r12, ra, 318
  asr ra, r9, 3
  sub r13, ra, 335
  add r14, r0, 346
  cmp r9, r0
  bge shade.above
  add r12, r0, 254
  add r13, r0, 178
  add r14, r0, 121
shade.above:
  mul ra, r11, r12
  asr ra, ra, 8
  add ra, ra, 20
  lwa bp, [r1, 68]
  mul bp, bp, r10
  asr bp, bp, 7
  add ra, ra, bp
  mul bp, r19, 3
  asr bp, bp, 2
  sub ra, ra, bp
  mul ra, ra, r15
  asr ra, ra, 8
  add r19, r19, ra
  mul ra, r11, r13
  asr ra, ra, 8
  add ra, ra, 25
  lwa bp, [r1, 72]
  mul bp, bp, r10
  asr bp, bp, 7
  add ra, ra, bp
  mul bp, r20, 3
  asr bp, bp, 2
  sub ra, ra, bp
  mul ra, ra, r15
  asr ra, ra, 8
  add r20, r20, ra
  mul ra, r11, r14
  asr ra, ra, 8
  add ra, ra, 33
  lwa bp, [r1, 76]
  mul bp, bp, r10
  asr bp, bp, 7
  add ra, ra, bp
  mul bp, r21, 3
  asr bp, bp, 2
  sub ra, ra, bp
  mul ra, ra, r15
  asr ra, ra, 8
  add r21, r21, ra
  add bp, r0, 8
  add r8, r0, 487
  cmp r19, bp
  cmovl r19, bp
  cmp r19, r8
  cmovg r19, r8
  cmp r20, bp
  cmovl r20, bp
  cmp r20, r8
  cmovg r20, r8
  cmp r21, bp
  cmovl r21, bp
  cmp r21, r8
  cmovg r21, r8
  lsl ra, r21, 10
  add ra, ra, r20
  lsl ra, ra, 10
  add ra, ra, r19
  swa ra, [r18, 4]
shade.next:
  add r3, r3, -1
  bnz shade.corner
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
# r1 struct Facets, r2 struct Batch: the triangles that can be seen go
# into the list and into the bin of their first band. The caller has
# made sure that there is room, and that all corners lie within 8192
# sixteenths of a pixel of the middle.
# r2 batch, r3 face, r4 count, r5 corner, r6 parts, r7 look, r8 owner,
# r9 levels, r10 lamps, r11 tri, r12 number, r14 a, r15 b, r16 c, r17 ua,
# r18 ub, r19 uc, r20 flags, r21 lo, r22 ay, r23 hi, r24 by, r25 wide, r26 cy,
# r27 t, r1 s, ra w, bp v, r13 area, r23 most.
# struct Batch: the count, bins of sixteen bytes, fifteen to a pass, the
# dither twice, for rows and for single pixels, and the triangles.
.define BATCH_BINS 16
.define BATCH_PHASES 496
.define BATCH_SPECKS 624
.define BATCH_FACES 2672
.global facet_submit
facet_submit:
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
  lwa r3, [r1]
  lwa r4, [r1, 4]
  lwa r5, [r1, 8]
  lwa r6, [r1, 12]
  lwa r10, [r1, 16]
  lwa r7, [r1, 20]
  lwa r8, [r1, 24]
  lsl r8, r8, 24
  lwa r9, [r1, 28]
  lwa r12, [r2]
  mul r11, r12, 24
  add r11, r11, r2
  movi r27, BATCH_FACES
  add r11, r11, r27

submit.face:
  lwa r17, [r3]
  lwa r18, [r3, 4]
  lsr r27, r18, 24
  bz submit.shown
  add r27, r27, -1
  lsr r27, r6, r27
  and r27, r27, 1
  bz submit.next
submit.shown:

  tncd r14, r17
  add r14, r14, r5
  lsr r15, r17, 16
  add r15, r15, r5
  tncd r16, r18
  add r16, r16, r5
  lwa r22, [r14]
  sxtd r21, r22
  asr r22, r22, 16
  lwa r24, [r15]
  sxtd r23, r24
  asr r24, r24, 16
  lwa r26, [r16]
  sxtd r25, r26
  asr r26, r26, 16
  # Twice the area, positive for a face seen from its front.
  sub r27, r23, r21
  sub r1, r26, r22
  mul r27, r27, r1
  sub r1, r24, r22
  sub ra, r25, r21
  mul r1, r1, ra
  sub r13, r27, r1
  bz submit.next
  lsr r20, r18, 16
  tncb r20, r20
  or r20, r20, r7
  cmp r13, r0
  bg submit.front
  and r27, r20, 1
  bz submit.next
submit.front:
  # The box from left to right. r21, r23 and r25 hold the three x.
  mov r27, r23
  cmp r23, r21
  cmovl r23, r21
  cmovl r21, r27
  cmp r25, r23
  cmovg r23, r25
  cmp r25, r21
  cmovl r21, r25
  add r27, r21, 7
  asr r27, r27, 4
  add r1, r23, 7
  asr r1, r1, 4
  cmp r27, r1
  bge submit.next
  cmp r1, r0
  ble submit.next
  cmp r27, 320               # the immediate form asks whether 320 <= t
  ble submit.next
  # Sort the three from top to bottom with their texels.
  lwa r18, [r3, 8]
  tncd r17, r18
  lsr r18, r18, 16
  lwa bp, [r3, 12]
  tncd r19, bp
  cmp r22, r24
  ble submit.first
  mov r27, r14
  mov r14, r15
  mov r15, r27
  mov r27, r22
  mov r22, r24
  mov r24, r27
  mov r27, r17
  mov r17, r18
  mov r18, r27
submit.first:
  cmp r24, r26
  ble submit.sorted
  mov r27, r15
  mov r15, r16
  mov r16, r27
  mov r27, r24
  mov r24, r26
  mov r26, r27
  mov r27, r18
  mov r18, r19
  mov r19, r27
  cmp r22, r24
  ble submit.sorted
  mov r27, r14
  mov r14, r15
  mov r15, r27
  mov r27, r22
  mov r22, r24
  mov r24, r27
  mov r27, r17
  mov r17, r18
  mov r18, r27
submit.sorted:
  sub r25, r23, r21
  # From here r13 is negative if a pixel of the box is off the screen.
  movi r13, 5128
  sub r13, r13, r23
  add r27, r21, 7
  or r13, r13, r27
  sub r27, r26, r22
  cmp r25, r27
  cmovl r25, r27
  add r22, r22, 7
  asr r22, r22, 4
  cmp r22, r0
  cmovl r22, r0
  add r26, r26, 7
  asr r26, r26, 4
  movi r27, 236
  cmp r26, r27
  cmovg r26, r27
  cmp r22, r26
  bge submit.next
  # A lens that burns has a light of its own.
  lsr r27, bp, 24
  bz submit.dark
  add r27, r27, -1
  lsr r27, r10, r27
  and r27, r27, 1
  lsl r27, r27, 4
  or r20, r20, r27
submit.dark:
  # The first mip with at least one pixel to eight sixteenths of a texel.
  lsr bp, bp, 16
  tncb bp, bp
  lsl r1, bp, 3
  mov ra, r25
  mov r27, r0
submit.mip:
  cmp r1, ra
  ble submit.level
  cmp r27, r9
  bge submit.level
  lsl ra, ra, 1
  add r27, r27, 1
  br submit.mip
submit.level:
  lsl r27, r27, 16
  or r19, r19, r27
  # r21 the least and r23 the most of the three depths.
  lwa r21, [r14, 4]
  lwa r27, [r15, 4]
  mov r23, r21
  cmp r27, r21
  cmovl r21, r27
  cmovg r23, r27
  lwa r27, [r16, 4]
  cmp r27, r21
  cmovl r21, r27
  cmp r27, r23
  cmovg r23, r27
  sub r1, r23, r21
  asr r27, r1, 6
  mul r27, r27, bp
  asr r21, r21, 5
  cmp r27, r21
  bg submit.steep
  cmp r25, 1024           # whether 1024 >= wide
  bl submit.steep
  # Small: ten pixels, all of them on the screen, solid, farther than
  # eight metres and nearly flat to the eye.
  and r20, r20, 250
  cmp r25, 160
  bl submit.even
  and r27, r20, 98
  bnz submit.even
  lsr r27, r23, 20
  lsr r1, r1, 15
  or r27, r27, r1
  bnz submit.even
  cmp r13, r0
  bl submit.even
  or r20, r20, 4
  br submit.even
submit.steep:
  and r20, r20, 250
  or r20, r20, 128
submit.even:
  # Six words of struct Triangle.
  lsl r27, r26, 8
  or r27, r27, r22
  lsl r1, r20, 16
  or r27, r27, r1
  or r27, r27, r8
  swa r27, [r11]
  lsl r18, r18, 16
  or r17, r17, r18
  swa r17, [r11, 4]
  swa r19, [r11, 8]
  swa r14, [r11, 12]
  swa r15, [r11, 16]
  swa r16, [r11, 20]
  # Sixteen bytes to a bin, fifteen bins to a pass.
  add r12, r12, 1
  lsr r22, r22, 4
  lsl r22, r22, 4
  add r27, r22, r2
  and r1, r20, 32
  bnz submit.pane
  lwa r1, [r27, BATCH_BINS + 12]
  cmp r23, r1
  bg submit.before
  lwa r1, [r27, BATCH_BINS + 4]
  lwa ra, [r1, 8]
  lsl bp, r12, 19
  or ra, ra, bp
  swa ra, [r1, 8]
  swa r11, [r27, BATCH_BINS + 4]
  br submit.hung
submit.pane:
  add r27, r27, 240
submit.before:
  swa r23, [r27, BATCH_BINS + 12]
  lwa r1, [r27, BATCH_BINS]
  swa r12, [r27, BATCH_BINS]
  cmp r1, r0
  bnz submit.linked
  swa r11, [r27, BATCH_BINS + 4]
submit.linked:
  lsl r1, r1, 19
  or r19, r19, r1
  swa r19, [r11, 8]
submit.hung:
  lwa r1, [r27, BATCH_BINS + 8]
  cmp r26, r1
  ble submit.deep
  swa r26, [r27, BATCH_BINS + 8]
submit.deep:
  add r11, r11, 24
submit.next:

  add r3, r3, 16
  add r4, r4, -1
  bnz submit.face
  swa r12, [r2]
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
# The same with struct View for every corner. The numbers of the faces
# that must be cut are left to the caller.
.global facet_submit_near
facet_submit_near:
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
  add sp, sp, -16
  lwa r3, [r1]
  lwa r4, [r1, 4]
  lwa r5, [r1, 8]
  lwa r6, [r1, 12]
  lwa r10, [r1, 16]
  lwa r7, [r1, 20]
  lwa r8, [r1, 24]
  lsl r8, r8, 24
  lwa r9, [r1, 28]
  lwa r12, [r2]
  mul r11, r12, 24
  add r11, r11, r2
  movi r27, BATCH_FACES
  add r11, r11, r27

  swa r1, [sp]
  lwa r27, [r1, 32]
  swa r27, [sp, 4]
  lwa r27, [r1, 36]
  swa r27, [sp, 8]
  swa r0, [sp, 12]

near.submit.face:
  lwa r17, [r3]
  lwa r18, [r3, 4]
  lsr r27, r18, 24
  bz near.submit.shown
  add r27, r27, -1
  lsr r27, r6, r27
  and r27, r27, 1
  bz near.submit.next
near.submit.shown:

  # Out of the picture, or to be cut, by the outcodes of its corners.
  lwa r27, [sp, 4]
  tncd r14, r17
  add r14, r14, r27
  lwa r14, [r14, 12]
  lsr r15, r17, 16
  add r15, r15, r27
  lwa r15, [r15, 12]
  tncd r16, r18
  add r16, r16, r27
  lwa r16, [r16, 12]
  and r27, r14, r15
  and r27, r27, r16
  and r27, r27, 31
  bnz near.submit.next
  or r27, r14, r15
  or r27, r27, r16
  and r27, r27, 32
  bz near.submit.clear
  lwa r27, [sp, 8]
  lwa r1, [sp, 12]
  sda r1, [r27]
  add r27, r27, 2
  swa r27, [sp, 8]
  br near.submit.next
near.submit.clear:

  tncd r14, r17
  add r14, r14, r5
  lsr r15, r17, 16
  add r15, r15, r5
  tncd r16, r18
  add r16, r16, r5
  lwa r22, [r14]
  sxtd r21, r22
  asr r22, r22, 16
  lwa r24, [r15]
  sxtd r23, r24
  asr r24, r24, 16
  lwa r26, [r16]
  sxtd r25, r26
  asr r26, r26, 16
  # Twice the area, positive for a face seen from its front.
  sub r27, r23, r21
  sub r1, r26, r22
  mul r27, r27, r1
  sub r1, r24, r22
  sub ra, r25, r21
  mul r1, r1, ra
  sub r13, r27, r1
  bz near.submit.next
  lsr r20, r18, 16
  tncb r20, r20
  or r20, r20, r7
  cmp r13, r0
  bg near.submit.front
  and r27, r20, 1
  bz near.submit.next
near.submit.front:
  # The box from left to right. r21, r23 and r25 hold the three x.
  mov r27, r23
  cmp r23, r21
  cmovl r23, r21
  cmovl r21, r27
  cmp r25, r23
  cmovg r23, r25
  cmp r25, r21
  cmovl r21, r25
  add r27, r21, 7
  asr r27, r27, 4
  add r1, r23, 7
  asr r1, r1, 4
  cmp r27, r1
  bge near.submit.next
  cmp r1, r0
  ble near.submit.next
  cmp r27, 320               # the immediate form asks whether 320 <= t
  ble near.submit.next
  # Sort the three from top to bottom with their texels.
  lwa r18, [r3, 8]
  tncd r17, r18
  lsr r18, r18, 16
  lwa bp, [r3, 12]
  tncd r19, bp
  cmp r22, r24
  ble near.submit.first
  mov r27, r14
  mov r14, r15
  mov r15, r27
  mov r27, r22
  mov r22, r24
  mov r24, r27
  mov r27, r17
  mov r17, r18
  mov r18, r27
near.submit.first:
  cmp r24, r26
  ble near.submit.sorted
  mov r27, r15
  mov r15, r16
  mov r16, r27
  mov r27, r24
  mov r24, r26
  mov r26, r27
  mov r27, r18
  mov r18, r19
  mov r19, r27
  cmp r22, r24
  ble near.submit.sorted
  mov r27, r14
  mov r14, r15
  mov r15, r27
  mov r27, r22
  mov r22, r24
  mov r24, r27
  mov r27, r17
  mov r17, r18
  mov r18, r27
near.submit.sorted:
  sub r25, r23, r21
  # From here r13 is negative if a pixel of the box is off the screen.
  movi r13, 5128
  sub r13, r13, r23
  add r27, r21, 7
  or r13, r13, r27
  sub r27, r26, r22
  cmp r25, r27
  cmovl r25, r27
  add r22, r22, 7
  asr r22, r22, 4
  cmp r22, r0
  cmovl r22, r0
  add r26, r26, 7
  asr r26, r26, 4
  movi r27, 236
  cmp r26, r27
  cmovg r26, r27
  cmp r22, r26
  bge near.submit.next
  # A lens that burns has a light of its own.
  lsr r27, bp, 24
  bz near.submit.dark
  add r27, r27, -1
  lsr r27, r10, r27
  and r27, r27, 1
  lsl r27, r27, 4
  or r20, r20, r27
near.submit.dark:
  # The first mip with at least one pixel to eight sixteenths of a texel.
  lsr bp, bp, 16
  tncb bp, bp
  lsl r1, bp, 3
  mov ra, r25
  mov r27, r0
near.submit.mip:
  cmp r1, ra
  ble near.submit.level
  cmp r27, r9
  bge near.submit.level
  lsl ra, ra, 1
  add r27, r27, 1
  br near.submit.mip
near.submit.level:
  lsl r27, r27, 16
  or r19, r19, r27
  # r21 the least and r23 the most of the three depths.
  lwa r21, [r14, 4]
  lwa r27, [r15, 4]
  mov r23, r21
  cmp r27, r21
  cmovl r21, r27
  cmovg r23, r27
  lwa r27, [r16, 4]
  cmp r27, r21
  cmovl r21, r27
  cmp r27, r23
  cmovg r23, r27
  sub r1, r23, r21
  asr r27, r1, 6
  mul r27, r27, bp
  asr r21, r21, 5
  cmp r27, r21
  bg near.submit.steep
  cmp r25, 1024           # whether 1024 >= wide
  bl near.submit.steep
  # Small: ten pixels, all of them on the screen, solid, farther than
  # eight metres and nearly flat to the eye.
  and r20, r20, 250
  cmp r25, 160
  bl near.submit.even
  and r27, r20, 98
  bnz near.submit.even
  lsr r27, r23, 20
  lsr r1, r1, 15
  or r27, r27, r1
  bnz near.submit.even
  cmp r13, r0
  bl near.submit.even
  or r20, r20, 4
  br near.submit.even
near.submit.steep:
  and r20, r20, 250
  or r20, r20, 128
near.submit.even:
  # Six words of struct Triangle.
  lsl r27, r26, 8
  or r27, r27, r22
  lsl r1, r20, 16
  or r27, r27, r1
  or r27, r27, r8
  swa r27, [r11]
  lsl r18, r18, 16
  or r17, r17, r18
  swa r17, [r11, 4]
  swa r19, [r11, 8]
  swa r14, [r11, 12]
  swa r15, [r11, 16]
  swa r16, [r11, 20]
  # Sixteen bytes to a bin, fifteen bins to a pass.
  add r12, r12, 1
  lsr r22, r22, 4
  lsl r22, r22, 4
  add r27, r22, r2
  and r1, r20, 32
  bnz near.submit.pane
  lwa r1, [r27, BATCH_BINS + 12]
  cmp r23, r1
  bg near.submit.before
  lwa r1, [r27, BATCH_BINS + 4]
  lwa ra, [r1, 8]
  lsl bp, r12, 19
  or ra, ra, bp
  swa ra, [r1, 8]
  swa r11, [r27, BATCH_BINS + 4]
  br near.submit.hung
near.submit.pane:
  add r27, r27, 240
near.submit.before:
  swa r23, [r27, BATCH_BINS + 12]
  lwa r1, [r27, BATCH_BINS]
  swa r12, [r27, BATCH_BINS]
  cmp r1, r0
  bnz near.submit.linked
  swa r11, [r27, BATCH_BINS + 4]
near.submit.linked:
  lsl r1, r1, 19
  or r19, r19, r1
  swa r19, [r11, 8]
near.submit.hung:
  lwa r1, [r27, BATCH_BINS + 8]
  cmp r26, r1
  ble near.submit.deep
  swa r26, [r27, BATCH_BINS + 8]
near.submit.deep:
  add r11, r11, 24
near.submit.next:

  lwa r27, [sp, 12]
  add r27, r27, 1
  swa r27, [sp, 12]

  add r3, r3, 16
  add r4, r4, -1
  bnz near.submit.face
  swa r12, [r2]

  # How many are to be cut.
  lwa r27, [sp]
  lwa r1, [r27, 36]
  lwa ra, [sp, 8]
  sub ra, ra, r1
  lsr ra, ra, 1
  swa ra, [r27, 40]
  add sp, sp, 16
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
# r1 struct Batch, r2 first row, r3 end, r4 pass, r5 struct Finish of
# owner 0, r6 a pointer to struct Skin for each owner: everything of this
# pass in these rows, bin by bin. Only these rows of the picture and of
# the depth are written.
# Along a row of a face that is not small:
# r1 pic, r2 deep, r3 left, r4 q, r5 dq, r6 uv, r7 duv, r8 rb, r9 drb, r10 g,
# r11 dg, r12 map, r13 ink, r14 su, r15 sv, r16 mv, r17 rbs, r18 gs, r19 n0,
# r20 n1, r21 n2, r22 n3, r23 t0, r24 t1, r25 keep, r26 air, r27 a, ra b,
# bp c.
.define FINISH_BYTES 1044
.define FINISH_OPACITY 1036
.define FINISH_FILTER 1040
.global facet_band
facet_band:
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
  add sp, sp, -316
  swa r2, [sp, 260]
  swa r3, [sp, 264]
  swa r5, [sp, 248]
  swa r6, [sp, 252]
  swa r4, [sp, 256]
  add r7, r1, BATCH_PHASES
  swa r7, [sp, 40]
  add r7, r1, BATCH_SPECKS
  swa r7, [sp, 268]
  movi r7, BATCH_FACES - 24
  add r7, r7, r1
  swa r7, [sp, 244]
  movi r7, 0x0f0f0f
  swa r7, [sp, 52]
  lw r7, [g_pic]
  swa r7, [sp, 32]
  lw r7, [g_deep]
  swa r7, [sp, 36]
  mul r7, r4, 240
  add r7, r7, r1
  add r7, r7, BATCH_BINS
  swa r7, [sp, 232]
  add r8, r3, 15
  lsr r8, r8, 4
  lsl r8, r8, 4
  add r8, r8, r7
  swa r8, [sp, 236]
  swa r0, [sp, 280]
band.bin:
  lwa r7, [sp, 232]
  lwa r8, [sp, 236]
  cmp r7, r8
  bge band.over
  add r8, r7, 16
  swa r8, [sp, 232]
  lwa r9, [r7]
  cmp r9, r0
  bz band.bin
  lwa r10, [r7, 8]
  lwa r7, [sp, 260]
  cmp r10, r7
  ble band.bin
band.face:
  # r9 counts triangles from one. Its rows within ours are r2 to r3.
  lwa r1, [sp, 244]
  mul r9, r9, 24
  add r1, r1, r9
  lwa r11, [r1, 8]
  lsr r9, r11, 19
  swa r9, [sp, 240]
  lwa r10, [r1]
  tncb r2, r10
  lsr r3, r10, 8
  tncb r3, r3
  lwa r7, [sp, 260]
  cmp r2, r7
  cmovl r2, r7
  lwa r7, [sp, 264]
  cmp r3, r7
  cmovg r3, r7
  cmp r2, r3
  bge band.next
  # Skin, palette and haze of its owner.
  lsr r5, r10, 24
  lwa r6, [sp, 252]
  lsl r7, r5, 2
  add r6, r6, r7
  lwa r6, [r6]
  mul r5, r5, FINISH_BYTES
  lwa r7, [sp, 248]
  add r5, r5, r7
  add r13, r5, 4
  lwa r8, [r5, FINISH_FILTER]
  lsr r11, r11, 16
  and r11, r11, 7
  lsl r7, r11, 2
  add r7, r7, r6
  lwa r12, [r7, 4]
  lwa r7, [r6, 20]
  sub r4, r7, 16
  swa r4, [sp, 172]
  sub r6, r7, r11            # log2 of the mip's side
  sub r14, r6, 32
  lsl r4, r6, 1
  sub r15, r4, 16
  add r4, r0, 1
  lsl r16, r4, r6
  add r16, r16, -1
  lsl r16, r16, r6
  lsr r25, r8, 24
  and r25, r25, 15
  lsl r26, r8, 8
  lsr r26, r26, 8
  tncb r9, r10               # its own first row, wherever ours begin
  lsr r10, r10, 16
  tncb r10, r10
  and r7, r10, 4
  bnz small.face
  swa r1, [sp, 200]
  swa r9, [sp, 196]
  swa r2, [sp, 20]
  swa r3, [sp, 28]
  swa r10, [sp, 204]
  movi r17, 0xf8000f80
  movi r18, 0x3e0000
  adpc r4, paint.full0
  adpc r9, paint.full1
  cmp r25, r0
  bz paint.kind
  adpc r4, paint.haze0
  adpc r9, paint.haze1
paint.kind:
  and r7, r10, 34
  bz paint.solid
  adpc r4, paint.soft0
  adpc r9, paint.soft1
  mov r7, r0
  lwa r8, [sp, 256]
  cmp r8, r0
  bz paint.opaque
  lwa r7, [r5, FINISH_OPACITY]
paint.opaque:
  swa r7, [sp, 56]
  sub r7, r7, 16
  swa r7, [sp, 60]
  and r7, r10, 2
  xor r7, r7, 2
  swa r7, [sp, 64]
  bz paint.solid
  cmp r25, r0
  bnz paint.solid
  adpc r4, paint.pane0
  adpc r9, paint.pane1
paint.solid:
  sub r9, r9, r4
  swa r4, [sp, 44]
  swa r9, [sp, 48]
  lwa r19, [r1, 12]
  lwa r20, [r1, 16]
  lwa r21, [r1, 20]
  lwa r3, [r19]
  sxtd r22, r3
  asr r23, r3, 16
  lwa r3, [r20]
  sxtd r24, r3
  asr r27, r3, 16
  sub r24, r24, r22
  sub r27, r27, r23
  lwa r3, [r21]
  sxtd ra, r3
  asr bp, r3, 16
  sub ra, ra, r22
  sub bp, bp, r23
  # Where the long side stands in the first row, and how far it goes in
  # each, in 65536ths of a pixel. A pixel is counted from its centre.
  lwa r7, [sp, 20]
  lwa r6, [sp, 28]
  lsl r10, r7, 4
  add r10, r10, 8
  sub r10, r10, r23
  movi r8, 32767
  lsl r3, ra, 16
  div r19, r3, bp
  mul r3, r10, r19
  asr r3, r3, 4
  lsl r20, r22, 12
  add r20, r20, r8
  add r20, r20, r3
  add r11, r23, r27
  add r11, r11, 7
  asr r11, r11, 4
  # The lower of the two short sides, if any row crosses it, from the
  # knee or from the first row.
  cmp r11, r6
  bge paint.upper
  sub r3, ra, r24
  lsl r3, r3, 16
  sub r4, bp, r27
  div r21, r3, r4
  mov r4, r7
  cmp r4, r11
  cmovl r4, r11
  lsl r4, r4, 4
  add r4, r4, 8
  sub r4, r4, r23
  sub r4, r4, r27
  mul r4, r4, r21
  asr r4, r4, 4
  add r3, r22, r24
  lsl r3, r3, 12
  add r3, r3, r8
  add r9, r3, r4
  cmp r7, r11
  bge paint.sides
  swa r9, [sp, 188]
  swa r21, [sp, 192]
  mov r6, r11
paint.upper:
  lsl r3, r24, 16
  div r21, r3, r27
  mul r3, r10, r21
  asr r3, r3, 4
  lsl r9, r22, 12
  add r9, r9, r8
  add r9, r9, r3
paint.sides:
  swa r6, [sp, 24]
  mul r2, r24, bp
  mul r3, ra, r27
  sub r2, r2, r3
  bs paint.leftward
  swa r20, [sp, 4]
  swa r19, [sp, 8]
  swa r9, [sp, 12]
  swa r21, [sp, 16]
  add r3, sp, 12
  br paint.edges
paint.leftward:
  swa r9, [sp, 4]
  swa r21, [sp, 8]
  swa r20, [sp, 12]
  swa r19, [sp, 16]
  add r3, sp, 4
paint.edges:
  swa r3, [sp, 184]
  # The inverse of the triangle in four numbers of fourteen bits.
  sub r3, r0, r24
  cmovs r3, r24
  sub r4, r0, ra
  cmovs r4, ra
  cmp r4, r3
  cmovg r3, r4
  cmp bp, r3
  cmovg r3, bp
  clz r3, r3
  sub r4, r0, r2
  cmovs r4, r2
  clz r5, r4
  lsl r4, r4, r5
  lsr r4, r4, 16
  sub r8, r0, r4
  cmp r2, r0
  cmovl r4, r8
  add r8, r3, -3
  sub r3, r3, r5
  add r3, r3, 9
  cmp r3, 11                # whether 11 > t: a splinter
  bg paint.splinter
  lsl bp, bp, r8
  div r19, bp, r4
  lsl r27, r27, r8
  div r20, r27, r4
  lsl ra, ra, r8
  div r21, ra, r4
  lsl r24, r24, r8
  div r4, r24, r4
  br paint.inverse
paint.splinter:
  add r3, r0, 11
  mov r19, r0
  mov r20, r0
  mov r21, r0
  mov r4, r0
paint.inverse:
  # The first pixel: column c0, whose centre is fx sixteenths right of
  # the upper corner, and rows and rest below it.
  and bp, r22, 15
  sub r24, bp, 8
  asr r6, r22, 4
  mov r22, r4
  mov r23, r3
  swa r23, [sp, 208]
  asr r2, r10, 4
  lwa bp, [sp, 196]
  add r2, r2, bp
  lwa bp, [sp, 20]
  sub r2, r2, bp
  and r3, r10, 15
  # Nearness, 1024 to one of the depth buffer, never above its range.
  lwa r4, [r1, 12]
  lwa r8, [r1, 16]
  lwa r10, [r1, 20]
  lwa r4, [r4, 4]
  lwa r8, [r8, 4]
  lwa r10, [r10, 4]
  movi bp, 0xfffff
  cmp r4, bp
  cmovg r4, bp
  cmp r8, bp
  cmovg r8, bp
  cmp r10, bp
  cmovg r10, bp
  lwa r27, [sp, 204]
  and r27, r27, 64
  bz paint.behind
  # What stands in front of everything keeps its own order in the
  # topmost sixty-fourth of the range.
  movi bp, 0xfc000
  lsr r4, r4, 6
  add r4, r4, bp
  lsr r8, r8, 6
  add r8, r8, bp
  lsr r10, r10, 6
  add r10, r10, bp
paint.behind:
  sub r8, r8, r4
  sub r10, r10, r4
  add r27, r23, -6
  asr bp, r8, 15
  add bp, bp, 1
  asr ra, r10, 15
  add ra, ra, 1
  or bp, bp, ra
  lsr bp, bp, 1
  bz paint.shallow
  asr r8, r8, 5
  asr r10, r10, 5
  add r27, r27, -5
paint.shallow:
  add ra, r0, 1
  lsl ra, ra, r27
  lsr ra, ra, 1
  mul r5, r8, r19
  mul bp, r10, r20
  sub r5, r5, bp
  add r5, r5, ra
  asr r5, r5, r27
  mul r10, r10, r22
  mul bp, r8, r21
  sub r10, r10, bp
  add r10, r10, ra
  asr r10, r10, r27
  lsl r4, r4, 6
  mul bp, r10, r2
  add r4, r4, bp
  asr bp, r10, 4
  mul bp, bp, r3
  add r4, r4, bp
  asr bp, r5, 4
  mul bp, bp, r24
  add r4, r4, bp
  swa r10, [sp, 72]
  lwa bp, [sp, 196]
  mul bp, bp, r10
  sub r4, r4, bp
  mul bp, r6, r5
  sub r4, r4, bp
  swa r4, [sp, 68]
  # The light of each corner: worn or shining, or that of a lens.
  lwa r8, [sp, 204]
  add r10, r0, 8
  add bp, r0, 12
  and r8, r8, 8
  cmovnz r10, bp
  lwa r4, [r1, 12]
  add r4, r4, r10
  lwa r4, [r4]
  lwa r8, [r1, 16]
  add r8, r8, r10
  lwa r8, [r8]
  lwa bp, [r1, 20]
  add r10, r10, bp
  lwa r10, [r10]
  lwa bp, [sp, 204]
  and bp, bp, 16
  bz paint.lit
  movi r4, 511155687
  mov r8, r4
  mov r10, r4
paint.lit:
  add r27, r23, -10
  add ra, r0, 1
  lsl ra, ra, r27
  lsr ra, ra, 1
  lsl r1, r4, 22
  lsr r1, r1, 22
  lsl bp, r8, 22
  lsr bp, bp, 22
  sub bp, bp, r1
  lsl r7, r10, 22
  lsr r7, r7, 22
  sub r7, r7, r1
  lsl r1, r1, 10
  mul r9, bp, r19
  mul r23, r7, r20
  sub r9, r9, r23
  add r9, r9, ra
  asr r9, r9, r27
  mul r11, r7, r22
  mul r23, bp, r21
  sub r11, r11, r23
  add r11, r11, ra
  asr r11, r11, r27
  mul r23, r11, r2
  add r1, r1, r23
  mul bp, r9, r24
  mul r23, r11, r3
  add r23, r23, bp
  asr r23, r23, 4
  add r1, r1, r23
  swa r9, [sp, 140]
  swa r11, [sp, 144]
  swa r1, [sp, 136]
  lsl r1, r4, 12
  lsr r1, r1, 22
  lsl bp, r8, 12
  lsr bp, bp, 22
  sub bp, bp, r1
  lsl r7, r10, 12
  lsr r7, r7, 22
  sub r7, r7, r1
  lsl r1, r1, 10
  mul r9, bp, r19
  mul r23, r7, r20
  sub r9, r9, r23
  add r9, r9, ra
  asr r9, r9, r27
  mul r11, r7, r22
  mul r23, bp, r21
  sub r11, r11, r23
  add r11, r11, ra
  asr r11, r11, r27
  mul r23, r11, r2
  add r1, r1, r23
  mul bp, r9, r24
  mul r23, r11, r3
  add r23, r23, bp
  asr r23, r23, 4
  add r1, r1, r23
  swa r9, [sp, 152]
  swa r11, [sp, 156]
  swa r1, [sp, 148]
  lsr r1, r4, 20
  lsr bp, r8, 20
  sub bp, bp, r1
  lsr r7, r10, 20
  sub r7, r7, r1
  lsl r1, r1, 10
  mul r9, bp, r19
  mul r23, r7, r20
  sub r9, r9, r23
  add r9, r9, ra
  asr r9, r9, r27
  mul r11, r7, r22
  mul r23, bp, r21
  sub r11, r11, r23
  add r11, r11, ra
  asr r11, r11, r27
  mul r23, r11, r2
  add r1, r1, r23
  mul bp, r9, r24
  mul r23, r11, r3
  add r23, r23, bp
  asr r23, r23, 4
  add r1, r1, r23
  # Texels: u, v differences, or both times the depth.
  lwa bp, [sp, 204]
  and bp, bp, 128
  bnz paint.steep
  # Red and blue go into one word with three bits below, green into
  # another with thirteen.
  lwa r7, [sp, 140]
  add r7, r7, 64
  asr r7, r7, 7
  add r9, r9, 64
  asr r9, r9, 7
  lsl r9, r9, 20
  add r9, r9, r7
  lwa r7, [sp, 144]
  add r7, r7, 64
  asr r7, r7, 7
  add r11, r11, 64
  asr r11, r11, 7
  lsl r11, r11, 20
  add r11, r11, r7
  lwa r7, [sp, 136]
  asr r7, r7, 7
  asr r1, r1, 7
  lsl r1, r1, 20
  add r1, r1, r7
  swa r11, [sp, 88]
  lwa r23, [sp, 196]
  mul r23, r23, r11
  sub r1, r1, r23
  mul r23, r6, r9
  sub r1, r1, r23
  swa r1, [sp, 84]
  lwa r11, [sp, 152]
  lsl r11, r11, 3
  lwa r4, [sp, 156]
  lsl r4, r4, 3
  lwa r8, [sp, 148]
  lsl r8, r8, 3
  swa r4, [sp, 96]
  lwa bp, [sp, 196]
  mul bp, bp, r4
  sub r8, r8, bp
  mul bp, r6, r11
  sub r8, r8, bp
  swa r8, [sp, 92]
  lwa r1, [sp, 172]
  lwa r27, [sp, 208]
  sub r27, r27, r1
  add r27, r27, 8
  add ra, r0, 1
  lsl ra, ra, r27
  lsr ra, ra, 1
  lwa r1, [sp, 200]
  lwa r23, [sp, 204]
  and r23, r23, 1
  bnz texels.even.u.cut
  lwa bp, [r1, 4]
  lwa r7, [r1, 8]

  tncb r10, bp
  lsl r10, r10, 8
  lsr bp, bp, 16
  tncb bp, bp
  lsl bp, bp, 8
  tncb r7, r7
  lsl r7, r7, 8

  br texels.even.u
texels.even.u.cut:
  lwa r10, [r1, 12]
  lwa r10, [r10, 12]
  lwa bp, [r1, 16]
  lwa bp, [bp, 12]
  lwa r7, [r1, 20]
  lwa r7, [r7, 12]
  tncd r10, r10
  tncd bp, bp
  tncd r7, r7

texels.even.u:
  sub bp, bp, r10
  sub r7, r7, r10
  add r10, r10, 128
  lwa r1, [sp, 172]
  add r1, r1, -8
  lsl r10, r10, r1
  mul r23, bp, r19
  mul r1, r7, r20
  sub r23, r23, r1
  add r23, r23, ra
  asr r23, r23, r27
  mul r4, r7, r22
  mul r1, bp, r21
  sub r4, r4, r1
  add r4, r4, ra
  asr r4, r4, r27
  mul r1, r4, r2
  add r10, r10, r1
  mul bp, r23, r24
  mul r1, r4, r3
  add r1, r1, bp
  asr r1, r1, 4
  add r10, r10, r1
  lsl r23, r23, 16
  swa r23, [sp, 116]
  lsl r4, r4, 16
  swa r4, [sp, 120]
  lsl r10, r10, 16
  swa r10, [sp, 112]
  lwa r1, [sp, 200]
  lwa r23, [sp, 204]
  and r23, r23, 1
  bnz texels.even.v.cut
  lwa bp, [r1, 4]
  lwa r7, [r1, 8]

  and r10, bp, 0xff00
  lsr bp, bp, 16
  and bp, bp, 0xff00
  and r7, r7, 0xff00

  br texels.even.v
texels.even.v.cut:
  lwa r10, [r1, 12]
  lwa r10, [r10, 12]
  lwa bp, [r1, 16]
  lwa bp, [bp, 12]
  lwa r7, [r1, 20]
  lwa r7, [r7, 12]
  lsr r10, r10, 16
  lsr bp, bp, 16
  lsr r7, r7, 16

texels.even.v:
  sub bp, bp, r10
  sub r7, r7, r10
  add r10, r10, 128
  lwa r1, [sp, 172]
  add r1, r1, -8
  lsl r10, r10, r1
  mul r23, bp, r19
  mul r1, r7, r20
  sub r23, r23, r1
  add r23, r23, ra
  asr r23, r23, r27
  mul r4, r7, r22
  mul r1, bp, r21
  sub r4, r4, r1
  add r4, r4, ra
  asr r4, r4, r27
  mul r1, r4, r2
  add r10, r10, r1
  mul bp, r23, r24
  mul r1, r4, r3
  add r1, r1, bp
  asr r1, r1, 4
  add r10, r10, r1
  lwa r1, [sp, 116]
  add r23, r23, r1
  lwa r1, [sp, 120]
  add r4, r4, r1
  lwa r1, [sp, 112]
  add r10, r10, r1
  swa r4, [sp, 80]
  lwa r1, [sp, 196]
  mul r1, r1, r4
  sub r10, r10, r1
  mul r1, r6, r23
  sub r10, r10, r1
  swa r10, [sp, 76]
  mov r7, r23
  adpc r27, paint.next
  swa r27, [sp, 0]
paint.row:
  lwa r19, [sp, 4]
  lwa r20, [sp, 8]
  add r20, r20, r19
  swa r20, [sp, 4]
  lwa r21, [sp, 12]
  lwa r22, [sp, 16]
  add r22, r22, r21
  swa r22, [sp, 12]
  asr r19, r19, 16
  cmp r19, r0
  cmovl r19, r0
  asr r21, r21, 16
  movi r22, 320
  cmp r21, r22
  cmovg r21, r22
  sub r3, r21, r19
  ble paint.next
  lwa ra, [sp, 20]
  lwa r4, [sp, 68]
  lwa r20, [sp, 72]
  mul r20, r20, ra
  add r4, r4, r20
  mul r20, r19, r5
  add r4, r4, r20
  lwa r6, [sp, 76]
  lwa r20, [sp, 80]
  mul r20, r20, ra
  add r6, r6, r20
  mul r20, r19, r7
  add r6, r6, r20
  lwa r8, [sp, 84]
  lwa r20, [sp, 88]
  mul r20, r20, ra
  add r8, r8, r20
  mul r20, r19, r9
  add r8, r8, r20
  lwa r10, [sp, 92]
  lwa r20, [sp, 96]
  mul r20, r20, ra
  add r10, r10, r20
  mul r20, r19, r11
  add r10, r10, r20
  mul r20, ra, 320
  lsr r22, r19, 2
  lsl r22, r22, 2
  add r20, r20, r22
  lsl r20, r20, 1
  lwa r1, [sp, 32]
  add r1, r1, r20
  lwa r2, [sp, 36]
  add r2, r2, r20
  and r27, r19, 3
  lwa r20, [sp, 48]
  mul r27, r27, r20
  lwa r20, [sp, 44]
  add r27, r27, r20
  and bp, ra, 3
  lsl bp, bp, 5
  lwa r20, [sp, 40]
  add bp, bp, r20
  lwa r19, [bp]
  lwa r20, [bp, 4]
  lwa r21, [bp, 8]
  lwa r22, [bp, 12]
  lwa r23, [bp, 16]
  lwa r24, [bp, 20]
  jmp r27
paint.next:
  lwa r19, [sp, 20]
  add r19, r19, 1
  swa r19, [sp, 20]
  lwa r20, [sp, 24]
  cmp r19, r20
  bl paint.row
  lwa r20, [sp, 28]
  cmp r19, r20
  bge paint.over
  swa r20, [sp, 24]
  lwa r22, [sp, 184]
  lwa r20, [sp, 188]
  swa r20, [r22]
  lwa r20, [sp, 192]
  swa r20, [r22, 4]
  br paint.row
paint.over:
band.next:
  lwa r9, [sp, 240]
  cmp r9, r0
  bnz band.face
  br band.bin
band.over:
  add sp, sp, 316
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
paint.steep:
  swa r11, [sp, 168]
  lwa r23, [sp, 196]
  mul r23, r23, r11
  sub r1, r1, r23
  mul r23, r6, r9
  sub r1, r1, r23
  swa r1, [sp, 160]
  lwa r1, [sp, 136]
  lwa r4, [sp, 140]
  lwa r7, [sp, 144]
  swa r7, [sp, 144]
  lwa r23, [sp, 196]
  mul r23, r23, r7
  sub r1, r1, r23
  mul r23, r6, r4
  sub r1, r1, r23
  swa r1, [sp, 136]
  lwa r1, [sp, 148]
  lwa r4, [sp, 152]
  lwa r7, [sp, 156]
  swa r7, [sp, 156]
  lwa r23, [sp, 196]
  mul r23, r23, r7
  sub r1, r1, r23
  mul r23, r6, r4
  sub r1, r1, r23
  swa r1, [sp, 148]
  swa r9, [sp, 164]
  lwa r23, [sp, 140]
  add r23, r23, 64
  asr r23, r23, 7
  add r9, r9, 64
  asr r9, r9, 7
  lsl r9, r9, 20
  add r9, r9, r23
  lsl r11, r4, 3
  # For how many columns a light may stand still: until it has moved by
  # eight units, 64 at most, and not at all if it moves too fast.
  lwa r23, [sp, 140]
  sub r27, r0, r23
  cmovs r27, r23
  lwa r23, [sp, 152]
  sub ra, r0, r23
  cmovs ra, r23
  cmp r27, ra
  cmovl r27, ra
  lwa r23, [sp, 164]
  sub ra, r0, r23
  cmovs ra, r23
  cmp r27, ra
  cmovl r27, ra
  add r23, r0, 128
  cmp r27, r23
  cmovl r27, r23
  movi r23, 8192
  div r23, r23, r27
  lwa ra, [sp, 204]
  and ra, ra, 2
  cmovnz r23, r0
  add ra, r0, 511
  cmp r27, ra
  cmovg r23, r0
  swa r23, [sp, 288]
  # Shifts to the left and right that make up for the wide products.
  lwa r27, [sp, 208]
  add r27, r27, -16
  sub ra, r0, r27
  cmp ra, r0
  cmovl ra, r0
  cmp r27, r0
  cmovl r27, r0
  lsl r19, r19, 16
  lsl r20, r20, 16
  lsl r21, r21, 16
  lsl r22, r22, 16
  lwa r23, [sp, 172]
  sub r23, r23, 10
  swa r23, [sp, 212]
  # The depths, made as large as twenty-two bits allow.
  lwa r23, [sp, 200]
  lwa r1, [r23, 12]
  lwa r4, [r23, 16]
  lwa r7, [r23, 20]
  lwa r1, [r1, 4]
  lwa r4, [r4, 4]
  lwa r7, [r7, 4]
  mov bp, r1
  cmp r4, bp
  cmovg bp, r4
  cmp r7, bp
  cmovg bp, r7
  clz bp, bp
  lsl r1, r1, bp
  lsr r1, r1, 10
  lsl r4, r4, bp
  lsr r4, r4, 10
  lsl r7, r7, bp
  lsr r7, r7, 10
  swa r1, [sp, 216]
  swa r4, [sp, 220]
  swa r7, [sp, 224]
  sub r4, r4, r1
  sub r7, r7, r1
  mulh r8, r4, r19
  mulh r23, r7, r20
  sub r8, r8, r23
  lsl r8, r8, ra
  asr r8, r8, r27
  mulh r10, r7, r22
  mulh r23, r4, r21
  sub r10, r10, r23
  lsl r10, r10, ra
  asr r10, r10, r27
  mul r23, r10, r2
  add r1, r1, r23
  asr r23, r8, 4
  mul r23, r23, r24
  add r1, r1, r23
  asr r23, r10, 4
  mul r23, r23, r3
  add r1, r1, r23
  swa r10, [sp, 108]
  lwa r23, [sp, 196]
  mul r23, r23, r10
  sub r1, r1, r23
  mul r23, r6, r8
  sub r1, r1, r23
  swa r1, [sp, 100]
  swa r8, [sp, 104]
  lwa r23, [sp, 216]
  lsr r23, r23, 7
  swa r23, [sp, 216]
  lwa r23, [sp, 220]
  lsr r23, r23, 7
  swa r23, [sp, 220]
  lwa r23, [sp, 224]
  lsr r23, r23, 7
  swa r23, [sp, 224]
  lwa r1, [sp, 200]
  lwa r23, [sp, 204]
  and r23, r23, 1
  bnz texels.steep.u.cut
  lwa bp, [r1, 4]
  lwa r7, [r1, 8]

  tncb r10, bp
  lsl r10, r10, 8
  lsr bp, bp, 16
  tncb bp, bp
  lsl bp, bp, 8
  tncb r7, r7
  lsl r7, r7, 8

  br texels.steep.u
texels.steep.u.cut:
  lwa r10, [r1, 12]
  lwa r10, [r10, 12]
  lwa bp, [r1, 16]
  lwa bp, [bp, 12]
  lwa r7, [r1, 20]
  lwa r7, [r7, 12]
  tncd r10, r10
  tncd bp, bp
  tncd r7, r7

texels.steep.u:
  add r1, r10, 128
  lwa r23, [sp, 216]
  mul r1, r1, r23
  add r4, bp, 128
  lwa r23, [sp, 220]
  mul r4, r4, r23
  sub r4, r4, r1
  add r7, r7, 128
  lwa r23, [sp, 224]
  mul r7, r7, r23
  sub r7, r7, r1
  mulh r8, r4, r19
  mulh r23, r7, r20
  sub r8, r8, r23
  lsl r8, r8, ra
  asr r8, r8, r27
  mulh r10, r7, r22
  mulh r23, r4, r21
  sub r10, r10, r23
  lsl r10, r10, ra
  asr r10, r10, r27
  mul r23, r10, r2
  add r1, r1, r23
  asr r23, r8, 4
  mul r23, r23, r24
  add r1, r1, r23
  asr r23, r10, 4
  mul r23, r23, r3
  add r1, r1, r23
  swa r10, [sp, 120]
  lwa r23, [sp, 196]
  mul r23, r23, r10
  sub r1, r1, r23
  mul r23, r6, r8
  sub r1, r1, r23
  swa r1, [sp, 112]
  swa r8, [sp, 116]
  lwa r1, [sp, 200]
  lwa r23, [sp, 204]
  and r23, r23, 1
  bnz texels.steep.v.cut
  lwa bp, [r1, 4]
  lwa r7, [r1, 8]

  and r10, bp, 0xff00
  lsr bp, bp, 16
  and bp, bp, 0xff00
  and r7, r7, 0xff00

  br texels.steep.v
texels.steep.v.cut:
  lwa r10, [r1, 12]
  lwa r10, [r10, 12]
  lwa bp, [r1, 16]
  lwa bp, [bp, 12]
  lwa r7, [r1, 20]
  lwa r7, [r7, 12]
  lsr r10, r10, 16
  lsr bp, bp, 16
  lsr r7, r7, 16

texels.steep.v:
  add r1, r10, 128
  lwa r23, [sp, 216]
  mul r1, r1, r23
  add r4, bp, 128
  lwa r23, [sp, 220]
  mul r4, r4, r23
  sub r4, r4, r1
  add r7, r7, 128
  lwa r23, [sp, 224]
  mul r7, r7, r23
  sub r7, r7, r1
  mulh r8, r4, r19
  mulh r23, r7, r20
  sub r8, r8, r23
  lsl r8, r8, ra
  asr r8, r8, r27
  mulh r10, r7, r22
  mulh r23, r4, r21
  sub r10, r10, r23
  lsl r10, r10, ra
  asr r10, r10, r27
  mul r23, r10, r2
  add r1, r1, r23
  asr r23, r8, 4
  mul r23, r23, r24
  add r1, r1, r23
  asr r23, r10, 4
  mul r23, r23, r3
  add r1, r1, r23
  swa r10, [sp, 132]
  lwa r23, [sp, 196]
  mul r23, r23, r10
  sub r1, r1, r23
  mul r23, r6, r8
  sub r1, r1, r23
  swa r1, [sp, 124]
  swa r8, [sp, 128]
  adpc r27, paint.ran
  swa r27, [sp, 0]
paint.slope:
  lwa r19, [sp, 4]
  lwa r20, [sp, 8]
  add r20, r20, r19
  swa r20, [sp, 4]
  lwa r21, [sp, 12]
  lwa r22, [sp, 16]
  add r22, r22, r21
  swa r22, [sp, 12]
  asr r19, r19, 16
  cmp r19, r0
  cmovl r19, r0
  asr r21, r21, 16
  movi r22, 320
  cmp r21, r22
  cmovg r21, r22
  sub r3, r21, r19
  ble paint.after
  lwa ra, [sp, 20]
  swa r21, [sp, 180]
  lwa r4, [sp, 68]
  lwa r20, [sp, 72]
  mul r20, r20, ra
  add r4, r4, r20
  mul r20, r19, r5
  add r4, r4, r20
  # Pass over what is hidden before any texel is looked for.
  mul r2, ra, 320
  add r2, r2, r19
  lsl r2, r2, 1
  lwa r20, [sp, 36]
  add r2, r2, r20
  lwa r20, [sp, 204]
  and r20, r20, 32
  lsl r20, r20, 5
  add r4, r4, r20
paint.scan:
  lsr r20, r4, 10
  lda r22, [r2]
  cmp r20, r22
  bg paint.seen
  add r4, r4, r5
  add r2, r2, 2
  add r19, r19, 1
  add r3, r3, -1
  bnz paint.scan
  br paint.after
paint.seen:
  swa r0, [sp, 292]
  lwa r23, [sp, 100]
  lwa r20, [sp, 108]
  mul r20, r20, ra
  add r23, r23, r20
  lwa r20, [sp, 104]
  mul r20, r20, r19
  add r23, r23, r20
  asr r23, r23, 9
  or r23, r23, 1
  add r20, r0, -1
  divu r23, r20, r23
  lwa r6, [sp, 112]
  lwa r20, [sp, 120]
  mul r20, r20, ra
  add r6, r6, r20
  lwa r20, [sp, 116]
  mul r20, r20, r19
  add r6, r6, r20
  lwa r24, [sp, 124]
  lwa r20, [sp, 132]
  mul r20, r20, ra
  add r24, r24, r20
  lwa r20, [sp, 128]
  mul r20, r20, r19
  add r24, r24, r20
  lwa r20, [sp, 212]
  mulhu r6, r6, r23
  lsr r6, r6, r20
  lsl r6, r6, 16
  mulhu r24, r24, r23
  lsr r24, r24, r20
  add r6, r6, r24
paint.run:
  # Up to sixteen pixels from x. A last, shorter piece takes its texels
  # from its last pixel, so that nothing outside the face is asked for.
  add r27, r0, 16
  add bp, r19, r27
  cmp r3, r27
  bg paint.long
  add r27, r3, -1
  mov bp, r21
paint.long:
  swa bp, [sp, 176]
  mov r7, r0
  add bp, r19, r27
  cmp r27, r0
  bz paint.single
  lwa r23, [sp, 100]
  lwa r20, [sp, 108]
  mul r20, r20, ra
  add r23, r23, r20
  lwa r20, [sp, 104]
  mul r20, r20, bp
  add r23, r23, r20
  asr r23, r23, 9
  or r23, r23, 1
  add r20, r0, -1
  divu r23, r20, r23
  lwa r22, [sp, 112]
  lwa r20, [sp, 120]
  mul r20, r20, ra
  add r22, r22, r20
  lwa r20, [sp, 116]
  mul r20, r20, bp
  add r22, r22, r20
  lwa r24, [sp, 124]
  lwa r20, [sp, 132]
  mul r20, r20, ra
  add r24, r24, r20
  lwa r20, [sp, 128]
  mul r20, r20, bp
  add r24, r24, r20
  lwa r20, [sp, 212]
  mulhu r22, r22, r23
  lsr r22, r22, r20
  lsl r22, r22, 16
  mulhu r24, r24, r23
  lsr r24, r24, r20
  add r22, r22, r24
  swa r22, [sp, 228]
  # The same texel at both ends, and a light that hardly moves?
  lwa r20, [sp, 288]
  cmp r20, r0
  bz paint.moving
  cmp r27, 6
  bg paint.moving
  lsr r23, r6, r14
  lsr r20, r6, r15
  and r20, r20, r16
  or r23, r23, r20
  lsr r20, r22, r14
  lsr bp, r22, r15
  and bp, bp, r16
  or r20, r20, bp
  cmp r20, r23
  bz still.run
paint.moving:
  lsr r20, r22, 16
  lsr bp, r6, 16
  sub r20, r20, bp
  div r20, r20, r27
  lsl r20, r20, 16
  tncd r22, r22
  tncd bp, r6
  sub r22, r22, bp
  div r22, r22, r27
  add r7, r20, r22
paint.single:
  add r27, r0, 16
  cmp r3, r27
  cmovg r3, r27
  lwa r4, [sp, 68]
  lwa r20, [sp, 72]
  mul r20, r20, ra
  add r4, r4, r20
  mul r20, r19, r5
  add r4, r4, r20
  lwa r8, [sp, 160]
  lwa r20, [sp, 168]
  mul r20, r20, ra
  add r8, r8, r20
  lwa r20, [sp, 164]
  mul r20, r20, r19
  add r8, r8, r20
  lwa r22, [sp, 136]
  lwa r20, [sp, 144]
  mul r20, r20, ra
  add r22, r22, r20
  lwa r20, [sp, 140]
  mul r20, r20, r19
  add r22, r22, r20
  lwa r10, [sp, 148]
  lwa r20, [sp, 156]
  mul r20, r20, ra
  add r10, r10, r20
  lwa r20, [sp, 152]
  mul r20, r20, r19
  add r10, r10, r20
  asr r8, r8, 7
  lsl r8, r8, 20
  asr r22, r22, 7
  add r8, r8, r22
  lsl r10, r10, 3
  mul r20, ra, 320
  lsr r22, r19, 2
  lsl r22, r22, 2
  add r20, r20, r22
  lsl r20, r20, 1
  lwa r1, [sp, 32]
  add r1, r1, r20
  lwa r2, [sp, 36]
  add r2, r2, r20
  and r27, r19, 3
  lwa r20, [sp, 48]
  mul r27, r27, r20
  lwa r20, [sp, 44]
  add r27, r27, r20
  and bp, ra, 3
  lsl bp, bp, 5
  lwa r20, [sp, 40]
  add bp, bp, r20
  lwa r19, [bp]
  lwa r20, [bp, 4]
  lwa r21, [bp, 8]
  lwa r22, [bp, 12]
  lwa r23, [bp, 16]
  lwa r24, [bp, 20]
  jmp r27
paint.ran:
  lwa r19, [sp, 176]
  lwa r21, [sp, 180]
  sub r3, r21, r19
  ble paint.after
  lwa r6, [sp, 228]
  lwa ra, [sp, 20]
  br paint.run
paint.after:
  lwa r19, [sp, 20]
  add r19, r19, 1
  swa r19, [sp, 20]
  lwa r20, [sp, 24]
  cmp r19, r20
  bl paint.slope
  lwa r20, [sp, 28]
  cmp r19, r20
  bge paint.over
  swa r20, [sp, 24]
  lwa r22, [sp, 184]
  lwa r20, [sp, 188]
  swa r20, [r22]
  lwa r20, [sp, 192]
  swa r20, [r22, 4]
  br paint.slope
still.run:
  lwa r20, [sp, 292]
  cmp r19, r20
  bge still.mix
  lwa r20, [sp, 296]
  cmp r23, r20
  bz still.mixed
still.mix:
  # Its four colours, as they are half way to where they end.
  swa r23, [sp, 296]
  lwa r20, [sp, 288]
  add r22, r19, r20
  swa r22, [sp, 292]
  lsr r20, r20, 1
  add r2, r19, r20
  add r22, r21, -1
  cmp r2, r22
  cmovg r2, r22
  add r23, r23, r12
  lba r23, [r23]
  lsl r23, r23, 2
  add r23, r23, r13
  lwa r23, [r23]
  lwa r4, [sp, 160]
  lwa r20, [sp, 168]
  mul r20, r20, ra
  add r4, r4, r20
  lwa r20, [sp, 164]
  mul r20, r20, r2
  add r4, r4, r20
  lwa r8, [sp, 136]
  lwa r20, [sp, 144]
  mul r20, r20, ra
  add r8, r8, r20
  lwa r20, [sp, 140]
  mul r20, r20, r2
  add r8, r8, r20
  lwa r10, [sp, 148]
  lwa r20, [sp, 156]
  mul r20, r20, ra
  add r10, r10, r20
  lwa r20, [sp, 152]
  mul r20, r20, r2
  add r10, r10, r20
  asr r4, r4, 7
  lsl r4, r4, 20
  asr r8, r8, 7
  add r4, r4, r8
  lsl r10, r10, 3
  and r24, ra, 3
  lsl r24, r24, 5
  lwa r20, [sp, 40]
  add r24, r24, r20
  lwa r20, [r24, 0]
  lwa r1, [r24, 16]
  add r22, r4, r20
  and r22, r22, r17
  or r22, r22, r23
  add r20, r10, r20
  and r20, r20, r18
  or r22, r22, r20
  lsl r27, r22, 20
  lsr r27, r27, 22
  add r27, r27, r1
  lba r27, [r27]
  lsl bp, r22, 10
  lsr bp, bp, 22
  add bp, bp, r1
  lba bp, [bp]
  lsl bp, bp, 16
  or r27, r27, bp
  lsr r22, r22, 22
  add r22, r22, r1
  lba r22, [r22]
  lsl r22, r22, 8
  or r27, r27, r22
  cmp r25, r0
  bz still.clear0
  mul r27, r27, r25
  add r27, r27, r26
  lsr r27, r27, 4
  lwa bp, [sp, 52]
  and r27, r27, bp
still.clear0:
  lwa bp, [sp, 204]
  and bp, bp, 32
  bnz still.tint0
  lsr bp, r27, 12
  or r27, r27, bp
  br still.keep0
still.tint0:
  lwa bp, [sp, 56]
  mul r27, r27, bp
  movi bp, 0x080808
  add r27, r27, bp
still.keep0:
  swa r27, [sp, 300]
  lwa r20, [r24, 4]
  lwa r1, [r24, 20]
  add r22, r4, r20
  and r22, r22, r17
  or r22, r22, r23
  add r20, r10, r20
  and r20, r20, r18
  or r22, r22, r20
  lsl r27, r22, 20
  lsr r27, r27, 22
  add r27, r27, r1
  lba r27, [r27]
  lsl bp, r22, 10
  lsr bp, bp, 22
  add bp, bp, r1
  lba bp, [bp]
  lsl bp, bp, 16
  or r27, r27, bp
  lsr r22, r22, 22
  add r22, r22, r1
  lba r22, [r22]
  lsl r22, r22, 8
  or r27, r27, r22
  cmp r25, r0
  bz still.clear1
  mul r27, r27, r25
  add r27, r27, r26
  lsr r27, r27, 4
  lwa bp, [sp, 52]
  and r27, r27, bp
still.clear1:
  lwa bp, [sp, 204]
  and bp, bp, 32
  bnz still.tint1
  lsr bp, r27, 12
  or r27, r27, bp
  br still.keep1
still.tint1:
  lwa bp, [sp, 56]
  mul r27, r27, bp
  movi bp, 0x080808
  add r27, r27, bp
still.keep1:
  swa r27, [sp, 304]
  lwa r20, [r24, 8]
  lwa r1, [r24, 16]
  add r22, r4, r20
  and r22, r22, r17
  or r22, r22, r23
  add r20, r10, r20
  and r20, r20, r18
  or r22, r22, r20
  lsl r27, r22, 20
  lsr r27, r27, 22
  add r27, r27, r1
  lba r27, [r27]
  lsl bp, r22, 10
  lsr bp, bp, 22
  add bp, bp, r1
  lba bp, [bp]
  lsl bp, bp, 16
  or r27, r27, bp
  lsr r22, r22, 22
  add r22, r22, r1
  lba r22, [r22]
  lsl r22, r22, 8
  or r27, r27, r22
  cmp r25, r0
  bz still.clear2
  mul r27, r27, r25
  add r27, r27, r26
  lsr r27, r27, 4
  lwa bp, [sp, 52]
  and r27, r27, bp
still.clear2:
  lwa bp, [sp, 204]
  and bp, bp, 32
  bnz still.tint2
  lsr bp, r27, 12
  or r27, r27, bp
  br still.keep2
still.tint2:
  lwa bp, [sp, 56]
  mul r27, r27, bp
  movi bp, 0x080808
  add r27, r27, bp
still.keep2:
  swa r27, [sp, 308]
  lwa r20, [r24, 12]
  lwa r1, [r24, 20]
  add r22, r4, r20
  and r22, r22, r17
  or r22, r22, r23
  add r20, r10, r20
  and r20, r20, r18
  or r22, r22, r20
  lsl r27, r22, 20
  lsr r27, r27, 22
  add r27, r27, r1
  lba r27, [r27]
  lsl bp, r22, 10
  lsr bp, bp, 22
  add bp, bp, r1
  lba bp, [bp]
  lsl bp, bp, 16
  or r27, r27, bp
  lsr r22, r22, 22
  add r22, r22, r1
  lba r22, [r22]
  lsl r22, r22, 8
  or r27, r27, r22
  cmp r25, r0
  bz still.clear3
  mul r27, r27, r25
  add r27, r27, r26
  lsr r27, r27, 4
  lwa bp, [sp, 52]
  and r27, r27, bp
still.clear3:
  lwa bp, [sp, 204]
  and bp, bp, 32
  bnz still.tint3
  lsr bp, r27, 12
  or r27, r27, bp
  br still.keep3
still.tint3:
  lwa bp, [sp, 56]
  mul r27, r27, bp
  movi bp, 0x080808
  add r27, r27, bp
still.keep3:
  swa r27, [sp, 312]
still.mixed:
  add r20, r0, 16
  cmp r3, r20
  cmovg r3, r20
  lwa r4, [sp, 68]
  lwa r20, [sp, 72]
  mul r20, r20, ra
  add r4, r4, r20
  mul r20, r19, r5
  add r4, r4, r20
  mul r20, ra, 320
  lsr r22, r19, 2
  lsl r22, r22, 2
  add r20, r20, r22
  lsl r20, r20, 1
  lwa r1, [sp, 32]
  add r1, r1, r20
  lwa r2, [sp, 36]
  add r2, r2, r20
  and r27, r19, 3
  adpc bp, still.pixel0
  adpc r20, still.pixel1
  lwa ra, [sp, 204]
  and ra, ra, 32
  bz still.solid
  # Glass: one more in the depth lets it lie flush with a solid.
  adpc bp, still.pane0
  adpc r20, still.pane1
  add r4, r4, 1024
  lwa r6, [sp, 52]
  lwa r7, [sp, 60]
still.solid:
  sub r20, r20, bp
  mul r27, r27, r20
  add r27, r27, bp
  lwa r19, [sp, 300]
  lwa r20, [sp, 304]
  lwa r21, [sp, 308]
  lwa r22, [sp, 312]
  jmp r27
still.pixel0:
  lsr r27, r4, 10
  lda ra, [r2, 0]
  cmp r27, ra
  ble still.next0
  sda r27, [r2, 0]
  sda r19, [r1, 0]
still.next0:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
still.pixel1:
  lsr r27, r4, 10
  lda ra, [r2, 2]
  cmp r27, ra
  ble still.next1
  sda r27, [r2, 2]
  sda r20, [r1, 2]
still.next1:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
still.pixel2:
  lsr r27, r4, 10
  lda ra, [r2, 4]
  cmp r27, ra
  ble still.next2
  sda r27, [r2, 4]
  sda r21, [r1, 4]
still.next2:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
still.pixel3:
  lsr r27, r4, 10
  lda ra, [r2, 6]
  cmp r27, ra
  ble still.next3
  sda r27, [r2, 6]
  sda r22, [r1, 6]
still.next3:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
  add r1, r1, 8
  add r2, r2, 8
  br still.pixel0
still.pane0:
  lsr r27, r4, 10
  lda ra, [r2, 0]
  cmp r27, ra
  ble still.after0
  lda r27, [r1, 0]
  lsl ra, r27, 12
  or r27, r27, ra
  and r27, r27, r6
  mul r27, r27, r7
  add r27, r27, r19
  lsr r27, r27, 4
  and r27, r27, r6
  lsr ra, r27, 12
  or r27, r27, ra
  sda r27, [r1, 0]
still.after0:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
still.pane1:
  lsr r27, r4, 10
  lda ra, [r2, 2]
  cmp r27, ra
  ble still.after1
  lda r27, [r1, 2]
  lsl ra, r27, 12
  or r27, r27, ra
  and r27, r27, r6
  mul r27, r27, r7
  add r27, r27, r20
  lsr r27, r27, 4
  and r27, r27, r6
  lsr ra, r27, 12
  or r27, r27, ra
  sda r27, [r1, 2]
still.after1:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
still.pane2:
  lsr r27, r4, 10
  lda ra, [r2, 4]
  cmp r27, ra
  ble still.after2
  lda r27, [r1, 4]
  lsl ra, r27, 12
  or r27, r27, ra
  and r27, r27, r6
  mul r27, r27, r7
  add r27, r27, r21
  lsr r27, r27, 4
  and r27, r27, r6
  lsr ra, r27, 12
  or r27, r27, ra
  sda r27, [r1, 4]
still.after2:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
still.pane3:
  lsr r27, r4, 10
  lda ra, [r2, 6]
  cmp r27, ra
  ble still.after3
  lda r27, [r1, 6]
  lsl ra, r27, 12
  or r27, r27, ra
  and r27, r27, r6
  mul r27, r27, r7
  add r27, r27, r22
  lsr r27, r27, 4
  and r27, r27, r6
  lsr ra, r27, 12
  or r27, r27, ra
  sda r27, [r1, 6]
still.after3:
  add r3, r3, -1
  bz paint.ran
  add r4, r4, r5
  add r1, r1, 8
  add r2, r2, 8
  br still.pane0
paint.done:
  lwa r27, [sp, 0]
  jmp r27
  # Clear air: r3 pixels, r1 and r2 where column 0 of these four would be.
paint.full0:
  lsr r27, r4, 10
  lda ra, [r2, 0]
  cmp r27, ra
  ble paint.full0.next
  sda r27, [r2, 0]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r19
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r19
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 4
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  sda ra, [r1, 0]
paint.full0.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.full1:
  lsr r27, r4, 10
  lda ra, [r2, 2]
  cmp r27, ra
  ble paint.full1.next
  sda r27, [r2, 2]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r20
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r20
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 4
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  sda ra, [r1, 2]
paint.full1.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.full2:
  lsr r27, r4, 10
  lda ra, [r2, 4]
  cmp r27, ra
  ble paint.full2.next
  sda r27, [r2, 4]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r21
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r21
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 4
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  sda ra, [r1, 4]
paint.full2.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.full3:
  lsr r27, r4, 10
  lda ra, [r2, 6]
  cmp r27, ra
  ble paint.full3.next
  sda r27, [r2, 6]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r22
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r22
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 4
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  sda ra, [r1, 6]
paint.full3.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
  add r1, r1, 8
  add r2, r2, 8
  br paint.full0
  # The same with haze: a colour in three bytes, r25 and r26.
paint.haze0:
  lsr r27, r4, 10
  lda ra, [r2, 0]
  cmp r27, ra
  ble paint.haze0.next
  sda r27, [r2, 0]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r19
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r19
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 0]
paint.haze0.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.haze1:
  lsr r27, r4, 10
  lda ra, [r2, 2]
  cmp r27, ra
  ble paint.haze1.next
  sda r27, [r2, 2]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r20
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r20
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 2]
paint.haze1.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.haze2:
  lsr r27, r4, 10
  lda ra, [r2, 4]
  cmp r27, ra
  ble paint.haze2.next
  sda r27, [r2, 4]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r21
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r21
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 4]
paint.haze2.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.haze3:
  lsr r27, r4, 10
  lda ra, [r2, 6]
  cmp r27, ra
  ble paint.haze3.next
  sda r27, [r2, 6]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r22
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r22
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 6]
paint.haze3.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
  add r1, r1, 8
  add r2, r2, 8
  br paint.haze0
  # Glass in clear air.
paint.pane0:
  lsr r27, r4, 10
  lda ra, [r2, 0]
  cmp r27, ra
  bl paint.pane0.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r19
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r19
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa bp, [sp, 56]
  mul ra, ra, bp
  lda r27, [r1, 0]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 0]
paint.pane0.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.pane1:
  lsr r27, r4, 10
  lda ra, [r2, 2]
  cmp r27, ra
  bl paint.pane1.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r20
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r20
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa bp, [sp, 56]
  mul ra, ra, bp
  lda r27, [r1, 2]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 2]
paint.pane1.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.pane2:
  lsr r27, r4, 10
  lda ra, [r2, 4]
  cmp r27, ra
  bl paint.pane2.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r21
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r21
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa bp, [sp, 56]
  mul ra, ra, bp
  lda r27, [r1, 4]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 4]
paint.pane2.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.pane3:
  lsr r27, r4, 10
  lda ra, [r2, 6]
  cmp r27, ra
  bl paint.pane3.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r22
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r22
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  lwa bp, [sp, 56]
  mul ra, ra, bp
  lda r27, [r1, 6]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 6]
paint.pane3.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
  add r1, r1, 8
  add r2, r2, 8
  br paint.pane0
  # Glass, skins with holes, with or without haze.
paint.soft0:
  lsr r27, r4, 10
  lda ra, [r2, 0]
  cmp r27, ra
  bl paint.soft0.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lwa ra, [sp, 64]
  or ra, ra, r27
  bz paint.soft0.next
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r19
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r19
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  cmp r25, r0
  bz paint.soft0.clear
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
paint.soft0.clear:
  lwa bp, [sp, 56]
  cmp bp, r0
  bnz paint.soft0.glass
  lsr r27, r4, 10
  lda bp, [r2, 0]
  cmp r27, bp
  bz paint.soft0.next
  sda r27, [r2, 0]
  br paint.soft0.put
paint.soft0.glass:
  mul ra, ra, bp
  lda r27, [r1, 0]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
paint.soft0.put:
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 0]
paint.soft0.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.soft1:
  lsr r27, r4, 10
  lda ra, [r2, 2]
  cmp r27, ra
  bl paint.soft1.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lwa ra, [sp, 64]
  or ra, ra, r27
  bz paint.soft1.next
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r20
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r20
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  cmp r25, r0
  bz paint.soft1.clear
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
paint.soft1.clear:
  lwa bp, [sp, 56]
  cmp bp, r0
  bnz paint.soft1.glass
  lsr r27, r4, 10
  lda bp, [r2, 2]
  cmp r27, bp
  bz paint.soft1.next
  sda r27, [r2, 2]
  br paint.soft1.put
paint.soft1.glass:
  mul ra, ra, bp
  lda r27, [r1, 2]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
paint.soft1.put:
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 2]
paint.soft1.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.soft2:
  lsr r27, r4, 10
  lda ra, [r2, 4]
  cmp r27, ra
  bl paint.soft2.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lwa ra, [sp, 64]
  or ra, ra, r27
  bz paint.soft2.next
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r21
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r21
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r23
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r23
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r23
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  cmp r25, r0
  bz paint.soft2.clear
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
paint.soft2.clear:
  lwa bp, [sp, 56]
  cmp bp, r0
  bnz paint.soft2.glass
  lsr r27, r4, 10
  lda bp, [r2, 4]
  cmp r27, bp
  bz paint.soft2.next
  sda r27, [r2, 4]
  br paint.soft2.put
paint.soft2.glass:
  mul ra, ra, bp
  lda r27, [r1, 4]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
paint.soft2.put:
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 4]
paint.soft2.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
paint.soft3:
  lsr r27, r4, 10
  lda ra, [r2, 6]
  cmp r27, ra
  bl paint.soft3.next
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lwa ra, [sp, 64]
  or ra, ra, r27
  bz paint.soft3.next
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  add ra, r8, r22
  and ra, ra, r17
  or r27, r27, ra
  add ra, r10, r22
  and ra, ra, r18
  or r27, r27, ra
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl bp, bp, 16
  or ra, ra, bp
  lsl r27, r27, 8
  or ra, ra, r27
  cmp r25, r0
  bz paint.soft3.clear
  lwa r27, [sp, 52]
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  and ra, ra, r27
paint.soft3.clear:
  lwa bp, [sp, 56]
  cmp bp, r0
  bnz paint.soft3.glass
  lsr r27, r4, 10
  lda bp, [r2, 6]
  cmp r27, bp
  bz paint.soft3.next
  sda r27, [r2, 6]
  br paint.soft3.put
paint.soft3.glass:
  mul ra, ra, bp
  lda r27, [r1, 6]
  lsl bp, r27, 12
  or r27, r27, bp
  lwa bp, [sp, 52]
  and r27, r27, bp
  lwa bp, [sp, 60]
  mul r27, r27, bp
  add ra, ra, r27
  movi r27, 0x080808
  add ra, ra, r27
  lsr ra, ra, 4
  lwa bp, [sp, 52]
  and ra, ra, bp
paint.soft3.put:
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1, 6]
paint.soft3.next:
  add r3, r3, -1
  bz paint.done
  add r4, r4, r5
  add r6, r6, r7
  add r8, r8, r9
  add r10, r10, r11
  add r1, r1, 8
  add r2, r2, 8
  br paint.soft0
# A face of a few pixels: r1 struct Triangle, rows r2 to r3, r10 flags,
# skin and haze as for the others. Along its rows:
# r1 pic, r2 deep, r3 left, r4 q, r5 dq, r6 uv, r7 duv, r8 light, r9 speck,
# r10 leftx, r11 rightx, r12 map, r13 ink, r14 su, r15 sv, r16 mv, r17 fields,
# r18 qrow, r19 uvrow, r20 picrow, r21 deeprow, r22 specks, r23 rows, r24 x,
# r25 keep, r26 air, r27 a, ra b, bp c.
small.face:
  lwa r4, [r1, 12]
  lwa r5, [r1, 16]
  lwa r6, [r1, 20]
  lwa r7, [r4]
  sxtd r9, r7
  asr r11, r7, 16
  lwa r7, [r5]
  sxtd r18, r7
  asr r19, r7, 16
  sub r18, r18, r9
  sub r19, r19, r11
  lwa r7, [r6]
  sxtd r20, r7
  asr r21, r7, 16
  sub r20, r20, r9
  sub r21, r21, r11
  mul r22, r18, r21
  mul r7, r20, r19
  sub r22, r22, r7
  and r7, r9, 15
  sub r23, r7, 8
  lsl r7, r2, 4
  add r7, r7, 8
  sub r24, r7, r11
  # Nearness, 1024 to one of the depth buffer, at column 0.
  lwa r8, [r4, 4]
  lwa r27, [r5, 4]
  lwa ra, [r6, 4]
  sub r27, r27, r8
  sub ra, ra, r8
  mul bp, r27, r21
  mul r7, ra, r19
  sub bp, bp, r7
  lsl bp, bp, 7
  div bp, bp, r22
  lsl bp, bp, 3
  mul ra, ra, r18
  mul r27, r27, r20
  sub ra, ra, r27
  lsl ra, ra, 7
  div ra, ra, r22
  lsl ra, ra, 3
  lsl r8, r8, 10
  mul r7, bp, r23
  add r8, r8, r7
  mul r7, ra, r24
  add r8, r8, r7
  asr r8, r8, 4
  asr r7, r9, 4
  mul r7, r7, bp
  sub r8, r8, r7
  swa r8, [sp, 68]
  swa ra, [sp, 72]
  swa bp, [sp, 276]
  # One light: half of the middle corner and a quarter of the others.
  add r7, r0, 8
  add r8, r0, 12
  and r27, r10, 8
  cmovnz r7, r8
  add r4, r4, r7
  lwa r4, [r4]
  add r5, r5, r7
  lwa r5, [r5]
  add r6, r6, r7
  lwa r6, [r6]
  movi r17, 0x1ff7fdff
  add r4, r4, r6
  lsr r4, r4, 1
  and r4, r4, r17
  add r4, r4, r5
  lsl r4, r4, 2
  and r27, r10, 16
  bz small.dark
  movi r4, 4089245496
small.dark:
  # Both sides as they run in 65536ths of a pixel, rounded at centres.
  lsl r5, r20, 16
  div r5, r5, r21
  mul r6, r24, r5
  asr r6, r6, 4
  lsl r7, r9, 12
  add r6, r6, r7
  movi r8, 32767
  add r6, r6, r8
  add r27, r11, r19
  add r27, r27, 7
  asr r27, r27, 4
  cmp r27, r3
  bge small.upper
  sub ra, r20, r18
  lsl ra, ra, 16
  sub bp, r21, r19
  div ra, ra, bp
  mov bp, r2
  cmp bp, r27
  cmovl bp, r27
  lsl bp, bp, 4
  add bp, bp, 8
  sub bp, bp, r11
  sub bp, bp, r19
  mul bp, bp, ra
  asr bp, bp, 4
  add r7, r9, r18
  lsl r7, r7, 12
  add bp, bp, r7
  add bp, bp, r8
  cmp r2, r27
  bge small.sides
  swa bp, [sp, 188]
  swa ra, [sp, 192]
  sub r7, r3, r27
  swa r7, [sp, 280]
  mov r3, r27
small.upper:
  lsl ra, r18, 16
  div ra, ra, r19
  mul bp, r24, ra
  asr bp, bp, 4
  lsl r7, r9, 12
  add bp, bp, r7
  add bp, bp, r8
small.sides:
  sub r7, r3, r2
  swa r7, [sp, 284]
  swa r22, [sp, 184]
  cmp r22, r0
  bl small.leftward
  mov r10, r6
  swa r5, [sp, 8]
  mov r11, bp
  swa ra, [sp, 16]
  br small.texels
small.leftward:
  mov r10, bp
  swa ra, [sp, 8]
  mov r11, r6
  swa r5, [sp, 16]
small.texels:
  lwa r5, [r1, 4]
  lwa r6, [r1, 8]
  lwa r7, [sp, 172]
  add r7, r7, 4
  tncb r8, r5
  lsr r27, r5, 16
  tncb r27, r27
  tncb ra, r6

  sub r27, r27, r8
  sub ra, ra, r8
  mul bp, r27, r21
  mul r1, ra, r19
  sub bp, bp, r1
  lsl bp, bp, r7
  div bp, bp, r22
  mul ra, ra, r18
  mul r27, r27, r20
  sub ra, ra, r27
  lsl ra, ra, r7
  div ra, ra, r22
  lsl r8, r8, 1
  add r8, r8, 1
  add r1, r7, -1
  lsl r8, r8, r1
  mul r1, bp, r23
  add r8, r8, r1
  mul r1, ra, r24
  add r8, r8, r1
  asr r8, r8, 4
  lsl bp, bp, 16
  swa bp, [sp, 116]
  lsl ra, ra, 16
  swa ra, [sp, 120]
  lsl r8, r8, 16
  swa r8, [sp, 112]

  lsl r8, r5, 16
  lsr r8, r8, 24
  lsr r27, r5, 24
  lsl ra, r6, 16
  lsr ra, ra, 24

  sub r27, r27, r8
  sub ra, ra, r8
  mul bp, r27, r21
  mul r1, ra, r19
  sub bp, bp, r1
  lsl bp, bp, r7
  div bp, bp, r22
  mul ra, ra, r18
  mul r27, r27, r20
  sub ra, ra, r27
  lsl ra, ra, r7
  div ra, ra, r22
  lsl r8, r8, 1
  add r8, r8, 1
  add r1, r7, -1
  lsl r8, r8, r1
  mul r1, bp, r23
  add r8, r8, r1
  mul r1, ra, r24
  add r8, r8, r1
  asr r8, r8, 4
  lwa r1, [sp, 120]
  add ra, ra, r1
  swa ra, [sp, 80]
  lwa r1, [sp, 116]
  add r7, bp, r1
  lwa r1, [sp, 112]
  add r8, r8, r1
  asr r9, r9, 4
  mul r1, r9, r7
  sub r19, r8, r1
  mov r8, r4
  lwa r5, [sp, 276]
  lwa r18, [sp, 68]
  mul r1, r2, 640
  lwa r20, [sp, 32]
  add r20, r20, r1
  lwa r21, [sp, 36]
  add r21, r21, r1
  and r1, r2, 3
  lsl r1, r1, 7
  lwa r22, [sp, 268]
  add r22, r22, r1
  lwa r23, [sp, 284]
  movi r17, 0xf83e0f80
small.row:
  asr r24, r10, 16
  asr r3, r11, 16
  sub r3, r3, r24
  ble small.down
  mul r4, r24, r5
  add r4, r4, r18
  mul r6, r24, r7
  add r6, r6, r19
  and r9, r24, 3
  lsl r9, r9, 3
  add r9, r9, r22
  lsl r24, r24, 1
  add r1, r24, r20
  add r2, r24, r21
  cmp r25, r0
  bnz small.haze
small.full:
  lsr r27, r4, 10
  lda ra, [r2]
  cmp r27, ra
  ble small.full.next
  sda r27, [r2]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  lwa ra, [r9]
  add ra, ra, r8
  and ra, ra, r17
  or r27, r27, ra
  lwa r24, [r9, 4]
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl r27, r27, 8
  or ra, ra, r27
  lsl bp, bp, 4
  or ra, ra, bp
  sda ra, [r1]
small.full.next:
  add r4, r4, r5
  add r6, r6, r7
  add r1, r1, 2
  add r2, r2, 2
  add r9, r9, 8
  add r3, r3, -1
  bnz small.full
  br small.down
small.haze:
  lsr r27, r4, 10
  lda ra, [r2]
  cmp r27, ra
  ble small.haze.next
  sda r27, [r2]
  lsr r27, r6, r14
  lsr ra, r6, r15
  and ra, ra, r16
  or r27, r27, ra
  add r27, r27, r12
  lba r27, [r27]
  lsl r27, r27, 2
  add r27, r27, r13
  lwa r27, [r27]
  lwa ra, [r9]
  add ra, ra, r8
  and ra, ra, r17
  or r27, r27, ra
  lwa r24, [r9, 4]
  lsl ra, r27, 20
  lsr ra, ra, 22
  add ra, ra, r24
  lba ra, [ra]
  lsl bp, r27, 10
  lsr bp, bp, 22
  add bp, bp, r24
  lba bp, [bp]
  lsr r27, r27, 22
  add r27, r27, r24
  lba r27, [r27]
  lsl r27, r27, 8
  or ra, ra, r27
  lsl bp, bp, 16
  or ra, ra, bp
  mul ra, ra, r25
  add ra, ra, r26
  lsr ra, ra, 4
  lwa r27, [sp, 52]
  and ra, ra, r27
  lsr bp, ra, 12
  or ra, ra, bp
  sda ra, [r1]
small.haze.next:
  add r4, r4, r5
  add r6, r6, r7
  add r1, r1, 2
  add r2, r2, 2
  add r9, r9, 8
  add r3, r3, -1
  bnz small.haze
small.down:
  lwa r27, [sp, 8]
  add r10, r10, r27
  lwa r27, [sp, 16]
  add r11, r11, r27
  lwa r27, [sp, 72]
  add r18, r18, r27
  lwa r27, [sp, 80]
  add r19, r19, r27
  add r20, r20, 640
  add r21, r21, 640
  add r22, r22, 128
  add r23, r23, -1
  bnz small.row
  # The rows below the knee, if there are any.
  lwa r23, [sp, 280]
  cmp r23, r0
  bz band.next
  swa r0, [sp, 280]
  lwa r27, [sp, 188]
  lwa ra, [sp, 192]
  lwa bp, [sp, 184]
  cmp bp, r0
  bl small.turned
  mov r11, r27
  swa ra, [sp, 16]
  br small.row
small.turned:
  mov r10, r27
  swa ra, [sp, 8]
  br small.row
# A stroke of light, as in glow.c: r1 struct Line, r2 first row, r3 end,
# r4 square roots of the numbers below 4096. It adds to the picture where
# nothing is nearer and leaves the depth alone.
# r1 line, r2 y, r3 end, r4 roots, r5 dx, r6 dy, r7 length, r8 wide, r9 taper,
# r10 near, r11 slant, r12 thin, r13 col, r14 low, r15 high, r16 round,
# r17 pic, r18 deep, r19 left, r20 along, r21 side, r22 right, r23 steep,
# r24 alpha, r25 t, r26 u, r27 pos, ra w, bp dist.
.global beam
beam:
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
  lwa r5, [r1, 8]
  lwa r6, [r1, 12]
  lwa r7, [r1, 16]
  lwa r8, [r1, 20]
  add r8, r8, 8
  lwa r10, [r1, 28]
  lwa r12, [r1, 60]
  sub r12, r12, 16
  lwa r13, [r1, 64]
  lwa r9, [r1, 72]
  lwa r11, [r1, 76]

  movi r14, 0x0f0f0f
  movi r15, 0x101010
  movi r16, 0x080808

beam.row:
  # The interval that both round ends and the width can reach.
  lsl r25, r2, 4
  add r25, r25, 8
  lwa r26, [r1, 4]
  sub r25, r25, r26
  lwa r19, [r1, 36]
  lwa r22, [r1, 40]
  lwa r26, [r1, 52]
  cmp r26, r0
  bz beam.interval
  mul ra, r25, r5
  div ra, ra, r6
  lwa r27, [r1]
  add ra, ra, r27
  sub r27, ra, r26
  asr r27, r27, 4
  cmp r27, r19
  cmovg r19, r27
  add ra, ra, r26
  asr ra, ra, 4
  add ra, ra, 1
  cmp ra, r22
  cmovl r22, ra
beam.interval:
  sub r22, r22, r19
  ble beam.down
  mul r17, r2, 320
  add r17, r17, r19
  lsl r17, r17, 1
  lw r18, [g_deep]
  add r18, r18, r17
  lw r26, [g_pic]
  add r17, r17, r26
  lsl r26, r19, 4
  add r26, r26, 8
  lwa ra, [r1]
  sub r26, r26, ra
  mul r20, r26, r5
  mul ra, r25, r6
  add r20, r20, ra
  mul r21, r25, r5
  mul ra, r26, r6
  sub r21, r21, ra
  mov r19, r22
  lsl r22, r5, 4
  lsl r23, r6, 4
beam.pixel:
  asr r25, r20, 10
  mov r27, r25
  cmp r27, r0
  cmovl r27, r0
  cmp r27, r7
  cmovg r27, r7
  mul ra, r27, r9
  asr ra, ra, 16
  add ra, ra, r8
  asr r26, r21, 10
  sub bp, r0, r26
  cmovs bp, r26
  cmp bp, ra
  bge beam.next
  sub r25, r25, r27
  bz beam.depth
  mul r25, r25, r25
  mul r26, bp, bp
  add r25, r25, r26
  mul r26, ra, ra
  cmp r25, r26
  bge beam.next
  lsr r26, r25, 12
  bnz beam.wide
  add r25, r25, r4
  lba bp, [r25]
  br beam.depth
beam.wide:
  lsr r25, r25, 4
  add r25, r25, r4
  lba bp, [r25]
  lsl bp, bp, 2
beam.depth:
  mul r25, r27, r11
  asr r25, r25, 8
  add r25, r25, r10
  lda r26, [r18]
  cmp r25, r26
  bl beam.next
  sub r25, ra, bp
  add r24, r0, 16
  cmp r25, r24
  cmovl r24, r25
  mul r24, r24, r12
  asr r24, r24, 4
  mul r24, r24, r25
  div r24, r24, ra
  mul r24, r24, r13
  add r24, r24, r16
  lsr r24, r24, 4
  and r24, r24, r14
  lda r25, [r17]
  lsl r26, r25, 12
  or r25, r25, r26
  and r25, r25, r14
  add r24, r24, r25
  and r25, r24, r15
  lsr r26, r25, 4
  sub r25, r25, r26
  or r24, r24, r25
  and r24, r24, r14
  lsr r25, r24, 12
  or r24, r24, r25
  sda r24, [r17]
beam.next:
  add r20, r20, r22
  sub r21, r21, r23
  add r17, r17, 2
  add r18, r18, 2
  add r19, r19, -1
  bnz beam.pixel
beam.down:
  add r2, r2, 1
  cmp r2, r3
  bl beam.row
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
# A round light or a ring, as in glow.c: r1 struct Spot, r2 first row,
# r3 end, r4 sixteenths by the squared radius, r5 square roots.
# r1 spot, r2 y, r3 end, r4 fall, r5 roots, r6 x, r7 mid, r8 radius, r9 near,
# r10 inverse, r11 col, r12 low, r13 high, r14 round, r15 pic, r16 deep,
# r17 left, r18 right, r19 dx, r20 dy, r21 step, r22 alpha, r23 t, r24 u,
# r25 v.
.global halo
halo:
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
  lwa r6, [r1]
  lwa r7, [r1, 4]
  lwa r8, [r1, 8]
  lwa r9, [r1, 28]
  lwa r11, [r1, 44]
  movi r10, 65536
  div r10, r10, r8
  lsl r21, r10, 4

  movi r12, 0x0f0f0f
  movi r13, 0x101010
  movi r14, 0x080808

halo.row:
  lsl r20, r2, 4
  add r20, r20, 8
  sub r20, r20, r7
  mul r20, r20, r10
  asr r20, r20, 10
  mul r20, r20, r20
  movi r23, 4095
  sub r23, r23, r20
  bs halo.down
  # Half of the chord, from the root of what is left of the radius.
  add r23, r23, r5
  lba r23, [r23]
  mul r23, r23, r8
  add r23, r23, 64
  asr r23, r23, 6
  lwa r17, [r1, 20]
  sub r24, r6, r23
  add r24, r24, 7
  asr r24, r24, 4
  cmp r24, r17
  cmovg r17, r24
  lwa r18, [r1, 24]
  add r24, r6, r23
  add r24, r24, 7
  asr r24, r24, 4
  cmp r24, r18
  cmovl r18, r24
  sub r18, r18, r17
  ble halo.down
  lsl r19, r17, 4
  add r19, r19, 8
  sub r19, r19, r6
  mul r19, r19, r10
  mul r15, r2, 320
  add r15, r15, r17
  lsl r15, r15, 1
  lw r16, [g_deep]
  add r16, r16, r15
  lw r24, [g_pic]
  add r15, r15, r24
halo.pixel:
  lda r23, [r16]
  cmp r23, r9
  bg halo.next
  asr r23, r19, 10
  mul r23, r23, r23
  add r23, r23, r20
  lsr r23, r23, 6
  cmp r23, 64                # whether 64 <= t
  ble halo.next
  add r23, r23, r4
  lba r22, [r23]
  cmp r22, r0
  bz halo.next
  mul r22, r22, r11
  add r22, r22, r14
  lsr r22, r22, 4
  and r22, r22, r12
  lda r23, [r15]
  lsl r24, r23, 12
  or r23, r23, r24
  and r23, r23, r12
  add r22, r22, r23
  and r23, r22, r13
  lsr r24, r23, 4
  sub r23, r23, r24
  or r22, r22, r23
  and r22, r22, r12
  lsr r23, r22, 12
  or r22, r22, r23
  sda r22, [r15]
halo.next:
  add r19, r19, r21
  add r15, r15, 2
  add r16, r16, 2
  add r18, r18, -1
  bnz halo.pixel
halo.down:
  add r2, r2, 1
  cmp r2, r3
  bl halo.row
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
