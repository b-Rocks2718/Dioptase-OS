# Lettering and signs without a fade: the inner loops of flat.c. User mode; each worker owns the rows it draws, and only
# the picture is written.
.text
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
  lsl r11, r6, 12
  or r11, r11, r6
  and r11, r11, r9
  movi r13, 4095
  cmp r6, r13
  bg ink.flat
  movi r17, 0x111
  movi r18, 0xeee
  mul r19, r11, 15          # the tint at fifteen sixteenths
  lsr r19, r19, 4
  and r19, r19, r9
  lsr r16, r19, 12
  or r19, r19, r16
  lsl r12, r11, 1           # and at two, for the edge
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

# void fill_words(unsigned* words, unsigned value, unsigned count)
# r1 word-aligned first word, r2 value, r3 how many. User or kernel mode.
# Clobbers r1, r3 and the flags.
  .global fill_words
fill_words:
  add r3, r3, -16
  bs fill.few
fill.many:
  swa r2, [r1, 0]
  swa r2, [r1, 4]
  swa r2, [r1, 8]
  swa r2, [r1, 12]
  swa r2, [r1, 16]
  swa r2, [r1, 20]
  swa r2, [r1, 24]
  swa r2, [r1, 28]
  swa r2, [r1, 32]
  swa r2, [r1, 36]
  swa r2, [r1, 40]
  swa r2, [r1, 44]
  swa r2, [r1, 48]
  swa r2, [r1, 52]
  swa r2, [r1, 56]
  swa r2, [r1, 60]
  add r1, r1, 64
  add r3, r3, -16
  bns fill.many
fill.few:
  add r3, r3, 16
  bz fill.end
fill.one:
  swa r2, [r1], 4
  add r3, r3, -1
  bnz fill.one
fill.end:
  ret
