# Opaque strokes. User mode, or the single core of the bare test. Each
# hand owns a disjoint band of rows through the drawing barrier and
# writes only the picture and its depth there. No calls and no TLS.
.text

# Round-ended, fully opaque cloth, including the half-pixel coverage
# fringe. r1 Line (glow.c), r2 first row, r3 end, r4 square-root table.
# Radii at most 56 sixteenths keep all covered cap distances within
# that table. Leaf keeping r20 to r27. Clobbers r1 to r19 and flags.
.global cloth
cloth:
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  lwa r7, [r1, 8]
  lwa r8, [r1, 12]
  lwa r9, [r1, 16]
  lwa r10, [r1, 20]
  lwa r11, [r1, 24]
  lwa r12, [r1, 28]
  lwa r13, [r1, 32]
  lwa r14, [r1, 64]
  lwa r15, [r1, 68]
  movi r16, 0x000f0f0f
  movi r17, 65535
  movi r18, 16
cloth.row:
  lsl r22, r2, 4
  add r22, r22, 8
  lwa r23, [r1, 4]
  sub r22, r22, r23
  lwa r19, [r1, 36]        # horizontal extents, clipped to the band
  lwa r20, [r1, 40]
  lwa r23, [r1, 52]
  cmp r23, r0
  bz cloth.extent
  mul r24, r22, r7
  div r24, r24, r8
  lwa r25, [r1]
  add r24, r24, r25
  sub r25, r24, r23
  asr r25, r25, 4
  cmp r25, r19
  cmovg r19, r25
  add r25, r24, r23
  asr r25, r25, 4
  add r25, r25, 1
  cmp r25, r20
  cmovl r20, r25
cloth.extent:
  sub r24, r20, r19
  ble cloth.advance
  mul r25, r2, 320
  add r25, r25, r19
  lsl r25, r25, 1
  lw r5, [g_pic]
  lw r6, [g_deep]
  add r5, r5, r25
  add r6, r6, r25
  lsl r23, r19, 4
  add r23, r23, 8
  lwa r25, [r1]
  sub r23, r23, r25
  mov r19, r24
  mul r20, r23, r7
  mul r25, r22, r8
  add r20, r20, r25
  mul r21, r22, r7
  mul r25, r23, r8
  sub r21, r21, r25
  lsl r7, r7, 4
  lsl r8, r8, 4
cloth.pixel:
  # Clamp the projected distance to the segment, keeping the excess
  # for the two circular ends. r23 is the radius including the fringe.
  asr r22, r20, 10
  cmovs r22, r0
  cmp r22, r9
  cmovg r22, r9
  mul r23, r11, r22
  div r23, r23, r9
  add r23, r23, r10
  add r23, r23, 8
  asr r24, r21, 10
  sub r25, r0, r24
  cmovs r25, r24
  cmp r25, r23
  bge cloth.next
  asr r26, r20, 10
  sub r26, r26, r22
  bz cloth.depth
  sub r27, r0, r23
  cmp r26, r27
  bl cloth.next
  cmp r26, r23
  bg cloth.next
  mul r25, r25, r25
  mul r26, r26, r26
  add r25, r25, r26
  mul r26, r23, r23
  cmp r25, r26
  bge cloth.next
  add r25, r25, r4
  lba r25, [r25]
cloth.depth:
  mul r22, r22, r13
  div r22, r22, r9
  add r22, r22, r12
  lda r26, [r6]
  cmp r22, r26
  bl cloth.next
  sub r25, r23, r25
  add r23, r23, -8
  lsr r23, r23, 2
  mov r26, r14
  cmp r24, r23
  cmovg r26, r15
  cmp r25, 8
  bg cloth.blend
  cmp r12, r17
  bz cloth.blend
  sda r22, [r6]
cloth.blend:
  cmp r25, r18
  bge cloth.put
  # Place red, blue and green a byte apart. Coverage times a nibble
  # plus its complement and the rounding bias still fits one byte.
  lda r23, [r5]
  lsl r24, r23, 12
  or r23, r23, r24
  and r23, r23, r16
  lsl r24, r26, 12
  or r26, r26, r24
  and r26, r26, r16
  sub r24, r18, r25
  mul r23, r23, r24
  mul r26, r26, r25
  add r26, r26, r23
  movi r24, 0x080808
  add r26, r26, r24
  lsr r26, r26, 4
  and r26, r26, r16
  lsr r24, r26, 12
  or r26, r26, r24
cloth.put:
  sda r26, [r5]
cloth.next:
  add r5, r5, 2
  add r6, r6, 2
  add r20, r20, r7
  sub r21, r21, r8
  add r19, r19, -1
  bnz cloth.pixel
  asr r7, r7, 4
  asr r8, r8, 4
cloth.advance:
  add r2, r2, 1
  cmp r2, r3
  bl cloth.row
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  ret
