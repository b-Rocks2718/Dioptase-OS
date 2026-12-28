# Draw combat commands in user mode or the single-core bare fixture.
# Each call owns [first,end) rows of g_pic and reads g_deep there.
# Both buffers stay published through the crew's draw barrier. No MMIO,
# TLS or atomics. Leaves clobber r1-r19 and flags, save used r20-r27
# on the descending word-aligned stack, no stack arguments or locals.
.text

# r1 Paint as laid out in blast.c, r2 first row, r3 end. Move the origin
# to this band. Fractional x,y count in 256ths, pixel offsets in bytes.
# r4,r5 current x,y, r6,r7 step, r8 count, r9 depth, r10 core, r11 edge,
# r12,r13 picture/depth, r14 width, r15 row stride, r16 lane mask,
# r20,r21 edge steps across columns and rows, r22 edge stride.
.global ember_line
ember_line:
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  movi r14, 320
  movi r15, 640
  movi r16, 0x0f0f0f
  sub r3, r3, r2
  mul r17, r2, r15
  lw r12, [g_pic]
  lw r13, [g_deep]
  add r12, r12, r17
  add r13, r13, r17
  lsl r2, r2, 8
  lwa r4, [r1]
  lwa r5, [r1, 4]
  sub r5, r5, r2
  lwa r6, [r1, 8]
  lwa r7, [r1, 12]
  lwa r8, [r1, 16]
  lwa r9, [r1, 20]
  lwa r10, [r1, 24]
  lwa r11, [r1, 28]
  lsr r23, r10, 24
  lsr r24, r11, 24
  movi r20, 1
  movi r21, 0
  movi r22, 2
  mul r17, r6, r6
  movi r18, 65536
  cmp r17, r18
  bnz ember.clip
  movi r20, 0
  movi r21, 1
  mov r22, r15
ember.clip:
  # A long vertical chord may visit every band. Clip its index range
  # using unsigned distance from the first possible centre, with one
  # row of margin on each side for the rim. Reflect falling y before
  # dividing so that ceil(distance / step) always uses positive inputs.
  cmp r8, 16
  bg ember.pixel
  cmp r7, r0
  bz ember.pixel
  lsl r17, r3, 8
  add r18, r5, 256
  mov r19, r7
  cmp r7, r0
  bg ember.forward
  add r18, r17, 255
  sub r18, r18, r5
  sub r19, r0, r7
ember.forward:
  add r17, r17, 511
  sub r17, r17, r18
  cmp r17, r0
  bl ember.done
  div r17, r17, r19
  add r17, r17, 1
  cmp r8, r17
  cmovg r8, r17
  cmp r18, r0
  bge ember.pixel
  sub r18, r19, r18
  add r18, r18, -1
  div r18, r18, r19
  sub r8, r8, r18
  ble ember.done
  mul r17, r18, r6
  add r4, r4, r17
  mul r17, r18, r7
  add r5, r5, r17
ember.pixel:
  asr r1, r4, 8
  asr r2, r5, 8
  mul r17, r2, r15
  lsl r18, r1, 1
  add r17, r17, r18
  cmp r1, r14
  bae ember.right
  cmp r2, r3
  bae ember.right
  add r18, r13, r17
  lda r18, [r18]
  cmp r18, r9
  bg ember.right
  add r18, r12, r17
  cmp r23, r0
  bz ember.solid
  lda r19, [r18]
  lsl r25, r19, 12
  or r19, r19, r25
  and r19, r19, r16
  mul r19, r19, r23
  add r19, r19, r10
  lsr r19, r19, 4
  and r19, r19, r16
  lsr r25, r19, 12
  or r19, r19, r25
  sda r19, [r18]
  br ember.right
ember.solid:
  sda r10, [r18]
ember.right:
  cmp r11, r0
  bz ember.next
  add r18, r1, r20
  cmp r18, r14
  bae ember.left
  add r18, r2, r21
  cmp r18, r3
  bae ember.left
  add r18, r17, r22
  add r19, r13, r18
  lda r19, [r19]
  cmp r19, r9
  bg ember.left
  add r18, r12, r18
  cmp r24, r0
  bz ember.edge
  lda r19, [r18]
  lsl r25, r19, 12
  or r19, r19, r25
  and r19, r19, r16
  mul r19, r19, r24
  add r19, r19, r11
  lsr r19, r19, 4
  and r19, r19, r16
  lsr r25, r19, 12
  or r19, r19, r25
  sda r19, [r18]
  br ember.left
ember.edge:
  sda r11, [r18]
  br ember.next
ember.left:
  cmp r23, r0
  bz ember.next
  sub r18, r1, r20
  cmp r18, r14
  bae ember.next
  sub r18, r2, r21
  cmp r18, r3
  bae ember.next
  sub r18, r17, r22
  add r19, r13, r18
  lda r19, [r19]
  cmp r19, r9
  bg ember.next
  add r18, r12, r18
  lda r19, [r18]
  lsl r25, r19, 12
  or r19, r19, r25
  and r19, r19, r16
  mul r19, r19, r24
  add r19, r19, r11
  lsr r19, r19, 4
  and r19, r19, r16
  lsr r25, r19, 12
  or r19, r19, r25
  sda r19, [r18]
ember.next:
  add r4, r4, r6
  add r5, r5, r7
  add r8, r8, -1
  bnz ember.clip
ember.done:
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20
  ret

# r1 Paint, r2 first, r3 end. The texel increments in r8,r9 are
# 16.16. Sample at pixel centres including when clipped on two axes.
# r4 source, r5 depth, r6,r7 buffers, r10 left u, r11 v, r12 width,
# r13 lane mask. A zero high byte is the fast opaque core.
.global ember_tile
ember_tile:
  push r20
  push r21
  lwa r4, [r1, 32]
  lwa r5, [r1, 20]
  lw r6, [g_pic]
  lw r7, [g_deep]
  lwa r10, [r1]
  lwa r11, [r1, 4]
  lwa r8, [r1, 8]
  lwa r9, [r1, 12]
  add r12, r10, r8
  add r13, r11, r9
  movi r14, 4194304
  div r8, r14, r8
  div r9, r14, r9
  movi r14, 320
  cmp r12, r14
  cmovg r12, r14
  cmp r3, r13
  cmovg r3, r13
  cmp r2, r11
  cmovl r2, r11
  mov r1, r10
  cmp r1, r0
  cmovl r1, r0
  sub r12, r12, r1
  sub r3, r3, r2
  mul r15, r2, r14
  add r15, r15, r1
  lsl r15, r15, 1
  add r6, r6, r15
  add r7, r7, r15
  sub r10, r1, r10
  sub r11, r2, r11
  mul r10, r10, r8
  mul r11, r11, r9
  lsr r15, r8, 1
  add r10, r10, r15
  lsr r15, r9, 1
  add r11, r11, r15
  sub r14, r14, r12
  lsl r14, r14, 1
  movi r13, 0x0f0f0f
ember.row:
  lsr r15, r11, 16
  lsl r15, r15, 8
  add r15, r15, r4
  mov r16, r10
  mov r17, r12
ember.sample:
  lsr r18, r16, 16
  lsl r18, r18, 2
  add r18, r15, r18
  lwa r18, [r18]
  cmp r18, r0
  bz ember.skip
  lda r19, [r7]
  cmp r19, r5
  bg ember.skip
  lsr r19, r18, 24
  bz ember.put
  lda r20, [r6]
  lsl r21, r20, 12
  or r20, r20, r21
  and r20, r20, r13
  mul r20, r20, r19
  add r20, r20, r18
  lsr r20, r20, 4
  and r20, r20, r13
  lsr r18, r20, 12
  or r18, r18, r20
ember.put:
  sda r18, [r6]
ember.skip:
  add r6, r6, 2
  add r7, r7, 2
  add r16, r16, r8
  add r17, r17, -1
  bnz ember.sample
  add r6, r6, r14
  add r7, r7, r14
  add r11, r11, r9
  add r3, r3, -1
  bnz ember.row
  pop r21
  pop r20
  ret

# r1 destination, r2 source, r3 source pitch in pixels, r4 width,
# r5 height and r6 tint. Both rectangles are already clipped. The
# F000 transparency key skips a write. Without a tint pixels are
# copied, four to a turn. With one, the three greys that lettering is
# made of (full FFF, its lower half EEE, its dark edge 111) are told
# apart first and need no multiply; other greys scale the tint. No
# stack use. Clobbers r1-r19 and flags.
.global ink_blit
ink_blit:
  movi r7, 320
  sub r7, r7, r4
  lsl r7, r7, 1
  sub r3, r3, r4
  lsl r3, r3, 1
  movi r8, 0xf000
  cmp r6, r0
  bnz ink.tint
  lsr r12, r4, 2            # whole turns of four, and what is left
  and r13, r4, 3
copy.row:
  mov r14, r12
  cmp r14, r0
  bz copy.rest
copy.four:
  lda r15, [r2]
  lda r16, [r2, 2]
  lda r17, [r2, 4]
  lda r18, [r2, 6]
  cmp r15, r8
  bz copy.second
  sda r15, [r1]
copy.second:
  cmp r16, r8
  bz copy.third
  sda r16, [r1, 2]
copy.third:
  cmp r17, r8
  bz copy.fourth
  sda r17, [r1, 4]
copy.fourth:
  cmp r18, r8
  bz copy.next
  sda r18, [r1, 6]
copy.next:
  add r2, r2, 8
  add r1, r1, 8
  add r14, r14, -1
  bnz copy.four
copy.rest:
  mov r14, r13
  cmp r14, r0
  bz copy.end
copy.one:
  lda r15, [r2], 2
  cmp r15, r8
  bz copy.over
  sda r15, [r1]
copy.over:
  add r1, r1, 2
  add r14, r14, -1
  bnz copy.one
copy.end:
  add r2, r2, r3
  add r1, r1, r7
  add r5, r5, -1
  bnz copy.row
  ret
ink.tint:
  movi r9, 0x0f0f0f
  movi r10, 0x080808
  lsl r11, r6, 12
  or r11, r11, r6
  and r11, r11, r9
  movi r13, 4095
  cmp r6, r13
  bg ink.flat
  movi r17, 0x111
  movi r18, 0xeee
  mul r19, r11, 15          # the tint at fifteen sixteenths
  add r19, r19, r10
  lsr r19, r19, 4
  and r19, r19, r9
  lsr r16, r19, 12
  or r19, r19, r16
  lsl r12, r11, 1           # and at two, for the edge
  add r12, r12, r10
  lsr r12, r12, 4
  and r12, r12, r9
  lsr r16, r12, 12
  or r12, r12, r16
ink.row:
  mov r14, r4
ink.pixel:
  lda r15, [r2], 2
  cmp r15, r8
  bz ink.skip
  cmp r15, r13
  bz ink.full
  cmp r15, r17
  bz ink.dark
  cmp r15, r18
  bz ink.lower
  lsr r15, r15, 4
  and r15, r15, 15
  add r15, r15, 1
  mul r15, r15, r11
  add r15, r15, r10
  lsr r15, r15, 4
  and r15, r15, r9
  lsr r16, r15, 12
  or r15, r15, r16
  sda r15, [r1]
ink.skip:
  add r1, r1, 2
  add r14, r14, -1
  bnz ink.pixel
ink.end:
  add r2, r2, r3
  add r1, r1, r7
  add r5, r5, -1
  bnz ink.row
  ret
ink.dark:
  sda r12, [r1]
  add r1, r1, 2
  add r14, r14, -1
  bnz ink.pixel
  br ink.end
ink.lower:
  sda r19, [r1]
  add r1, r1, 2
  add r14, r14, -1
  bnz ink.pixel
  br ink.end
ink.full:
  sda r6, [r1]
  add r1, r1, 2
  add r14, r14, -1
  bnz ink.pixel
  br ink.end
ink.flat:                   # FLAT_FULL: a silhouette in just this colour
  and r6, r6, r13
flat.row:
  mov r14, r4
flat.pixel:
  lda r15, [r2], 2
  cmp r15, r8
  bz flat.over
  sda r6, [r1]
flat.over:
  add r1, r1, 2
  add r14, r14, -1
  bnz flat.pixel
  add r2, r2, r3
  add r1, r1, r7
  add r5, r5, -1
  bnz flat.row
  ret
