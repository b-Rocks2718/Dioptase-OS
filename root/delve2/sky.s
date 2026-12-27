# Painted sky intervals for sky.c, in user mode. One process owns its rows
# and private palette cache until picture_draw returns. No TLS or traps.
# All arguments are in registers. Clobbers flags and r1..r19, saves used
# callee registers below the usual ra/bp pair. r27, r28 are untouched.
  .define SKY_STRIDE 640       # VIEW_W halfwords
  .define RAY_ROW 84           # ACROSS words
  .define PANORAMA 384         # three 128-column panes
  .define SKY_MASK 0x7FE0      # ten-bit shade index times 32 bytes
  .define SKY_PENDING 0x8000   # see sky.h
  .text
  .global sky_mark
# r1 colour, r2 depth, r3 positive pixel count. Mark sky while writing
# its true depth. Leaf, no result, uses only caller-saved registers.
sky_mark:
  movi r4, SKY_PENDING
  add r3, r3, -4
  bs marksky.tail
marksky.four:
  sda r4, [r1], 2
  sda r0, [r2], 2
  sda r4, [r1], 2
  sda r0, [r2], 2
  sda r4, [r1], 2
  sda r0, [r2], 2
  sda r4, [r1], 2
  sda r0, [r2], 2
  add r3, r3, -4
  bns marksky.four
marksky.tail:
  add r3, r3, 4
  bz marksky.done
marksky.one:
  sda r4, [r1], 2
  sda r0, [r2], 2
  add r3, r3, -1
  bnz marksky.one
marksky.done:
  ret

  .global sky_pixels
# r1,r2 top grid row of headings and heights, r3..r4 [x0,x1), r5 y,
# r6 columns, r7 row of phases. As in sky_run, intervals need not start
# on a grid line. Heading differences wrap through north before shifting.
sky_pixels:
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
  cmp r3, r4
  bge sky.done
  mul r8, r5, SKY_STRIDE
  lsl r9, r3, 1
  add r8, r8, r9
  lw r14, [g_pic]
  movi r15, SKY_PENDING
  add r14, r14, r8
  and r5, r5, 15
  add r16, r0, PANORAMA
  add r17, r0, 127
sky.interval:
  lsr r13, r3, 4
  lsl r13, r13, 2
  add r20, r1, r13
  add r21, r2, r13
  lwa r8, [r20]
  lwa r10, [r20, 4]
  lwa r9, [r21]
  lwa r11, [r21, 4]
  lwa r22, [r20, RAY_ROW]
  lwa r23, [r21, RAY_ROW]
  lwa r24, [r20, 88]
  lwa r25, [r21, 88]
  sub r22, r22, r8
  sub r23, r23, r9
  sub r24, r24, r10
  sub r25, r25, r11
  asr r22, r22, 4
  asr r23, r23, 4
  asr r24, r24, 4
  asr r25, r25, 4
  mul r22, r22, r5
  mul r23, r23, r5
  mul r24, r24, r5
  mul r25, r25, r5
  add r8, r8, r22
  add r9, r9, r23
  add r10, r10, r24
  add r11, r11, r25
  sub r10, r10, r8
  sub r11, r11, r9
  asr r10, r10, 4
  asr r11, r11, 4
  and r13, r3, 15
  mul r22, r10, r13
  mul r23, r11, r13
  add r8, r8, r22
  add r9, r9, r23
  or r12, r3, 15
  add r12, r12, 1
  cmp r12, r4
  cmovg r12, r4
sky.pixel:
  lda r18, [r14]
  cmp r18, r15
  bnz sky.skip
  and r18, r3, 3
  lsl r18, r18, 4
  add r18, r7, r18
  lwa r19, [r18]
  lwa r22, [r18, 4]
  add r19, r19, r8
  mulhu r19, r19, r16
  lsl r19, r19, 3
  add r19, r6, r19
  lwa r20, [r19]
  lwa r21, [r19, 4]
  add r22, r22, r9
  asr r22, r22, 16
  cmovs r22, r0
  cmp r22, r17
  cmovg r22, r17
  lsl r22, r22, 7
  add r20, r20, r22
  lba r20, [r20]
  lwa r22, [r18, 8]
  lsl r20, r20, 1
  add r22, r22, r20
  add r22, r21, r22
  lda r23, [r22, 4]
  lsr r19, r23, 12             # valid pixels have only twelve bits
  bnz sky.miss
sky.store:
  sda r23, [r14]
sky.skip:
  add r14, r14, 2
  add r8, r8, r10
  add r9, r9, r11
  add r3, r3, 1
  cmp r3, r12
  bl sky.pixel
  cmp r3, r4
  bl sky.interval
sky.done:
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

# Form the RGB444 value just once for this pane, texel index and phase.
sky.miss:
  lwa r21, [r21]
  lsl r20, r20, 1
  add r20, r21, r20
  lwa r20, [r20]
  lwa r21, [r18, 12]
  or r20, r20, r21
  lwa r21, [r18, 8]
  lsr r21, r21, 9
  mul r21, r21, 6
  lw r24, [g_shade]
  add r24, r24, r21
  movi r25, SKY_MASK
  lsl r23, r20, 4
  lsr r26, r20, 6
  lsr r20, r20, 16
  and r23, r23, r25
  and r26, r26, r25
  and r20, r20, r25
  add r23, r24, r23
  add r26, r24, r26
  add r20, r24, r20
  lda r23, [r23]
  lda r26, [r26, 2]
  lda r20, [r20, 4]
  or r23, r23, r26
  or r23, r23, r20
  sda r23, [r22, 4]
  br sky.store
