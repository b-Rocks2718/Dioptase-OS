# The flood of one lamp through the endless world (glow.c, flood). User mode, one
# process at a time. The C version in glow.c says what it does; this one keeps the
# box around the lamp in another order, y in the lowest bits, so that whatever lies
# above one another lies in one page.
#
# flood_fast(struct Spread* r1): how many cells it went through, in r1. Changes
# r1-r19, preserves r20-r27 and ra on the word stack.
#
# Whatever is looked up lies in one page, struct Spread, and which columns have got
# more light is noted in another: with the planes of `seen` and the rows of light
# that a cell lies between, that is as much as the 16 entries of the TLB hold.
#
# Offsets in struct Spread, checked by glow_init through flood_layout.
  .define S_RING 0
  .define S_SEEN 4
  .define S_LITE 8
  .define S_HIT 12
  .define S_MARK 16
  .define S_LIMIT 20
  .define S_Y_LOW 24
  .define S_Y_HIGH 28
  .define S_HUE 32
  .define S_COLUMN_X 36
  .define S_COLUMN_Z 292
  .define S_SQUARE 548
  .define S_ROOTS 804
  .define S_LEFT 1828

  .rodata
  .align 4
  .global flood_layout
flood_layout:
  .fill S_RING
  .fill S_SEEN
  .fill S_LITE
  .fill S_HIT
  .fill S_MARK
  .fill S_LIMIT
  .fill S_Y_LOW
  .fill S_Y_HIGH
  .fill S_HUE
  .fill S_COLUMN_X
  .fill S_COLUMN_Z
  .fill S_SQUARE
  .fill S_ROOTS
  .fill S_LEFT

  .text
  .align 512
# r20 next entry to read, r21 next to write, r22 seen, r24 light of height 0 of the
# box, r25 struct Spread, r26 the columns that have got light, r2 mark, r3 the square
# of the reach, r4 r5 lowest and highest y, r6 hue << 5, r19 the hue alone, r1 from
# one x to the next. For each cell: r8 its place in seen, r9 the way so far in eighths
# of a block, r18 the steps as they stand in an entry.
  .global flood_fast
flood_fast:
  push ra
  push r20
  push r21
  push r22
  push r24
  push r25
  push r26
  lwa  r20, [r1, S_RING]
  lwa  r22, [r1, S_SEEN]
  lwa  r24, [r1, S_LITE]
  mov  r25, r1
  lwa  r26, [r1, S_HIT]
  lwa  r2, [r1, S_MARK]
  lwa  r3, [r1, S_LIMIT]
  lwa  r4, [r1, S_Y_LOW]
  lwa  r5, [r1, S_Y_HIGH]
  lwa  r6, [r1, S_HUE]
  lsr  r19, r6, 5
  movi r1, 4096
  push r20
  # The first entry is there already: the lamp itself.
  add  r21, r20, 4
flood_fast.cell:
  lwa  r8, [r20], 4
  lsr  r18, r8, 18
  add  r18, r18, 1
  mul  r9, r18, 37
  lsr  r9, r9, 3
  lsl  r18, r18, 18
  movi r10, 0x3ffff
  and  r8, r8, r10
  add  r8, r8, r22
  lba  r12, [r8, 1]
  cmp  r12, r2
  bz   flood_fast.down
  add  r10, r8, 1
  adpc ra, 4
  jmp  flood_fast.visit
flood_fast.down:
  lba  r12, [r8, -1]
  cmp  r12, r2
  bz   flood_fast.south
  add  r10, r8, -1
  adpc ra, 4
  jmp  flood_fast.visit
flood_fast.south:
  lba  r12, [r8, 64]
  cmp  r12, r2
  bz   flood_fast.north
  add  r10, r8, 64
  adpc ra, 4
  jmp  flood_fast.visit
flood_fast.north:
  lba  r12, [r8, -64]
  cmp  r12, r2
  bz   flood_fast.east
  add  r10, r8, -64
  adpc ra, 4
  jmp  flood_fast.visit
flood_fast.east:
  add  r10, r8, r1
  lba  r12, [r10]
  cmp  r12, r2
  bz   flood_fast.west
  adpc ra, 4
  jmp  flood_fast.visit
flood_fast.west:
  sub  r10, r8, r1
  lba  r12, [r10]
  cmp  r12, r2
  bz   flood_fast.next
  adpc ra, 4
  jmp  flood_fast.visit
flood_fast.next:
  cmp  r20, r21
  bnz  flood_fast.cell
  pop  r1
  sub  r1, r21, r1
  lsr  r1, r1, 2
  pop  r26
  pop  r25
  pop  r24
  pop  r22
  pop  r21
  pop  r20
  pop  ra
  ret

# A cell of the box that has not been seen, at r10. Changes r10-r17.
flood_fast.visit:
  sba  r2, [r10]
  sub  r12, r10, r22
  and  r13, r12, 63
  cmp  r13, r4
  bl   flood_fast.no
  cmp  r13, r5
  bg   flood_fast.no
  # The square of the distance, and on the way the numbers of the column.
  lsr  r14, r12, 6
  and  r14, r14, 63
  lsl  r14, r14, 2
  add  r14, r14, r25
  lwa  r17, [r14, S_SQUARE]
  lwa  r14, [r14, S_COLUMN_Z]
  lsr  r15, r12, 12
  lsl  r15, r15, 2
  add  r15, r15, r25
  lwa  r11, [r15, S_SQUARE]
  lwa  r15, [r15, S_COLUMN_X]
  add  r17, r17, r11
  lsl  r11, r13, 2
  add  r11, r11, r25
  lwa  r11, [r11, S_SQUARE]
  add  r17, r17, r11
  cmp  r17, r3
  bge  flood_fast.no
  # Beyond the window a column has a very large number.
  add  r14, r14, r15
  and  r0, r14, 0xc0000000
  bnz  flood_fast.no
  lsl  r13, r13, 1
  add  r15, r24, r14
  add  r15, r15, r13
  lda  r16, [r15]
  and  r0, r16, 0x8000
  bnz  flood_fast.no
  # The straight distance or the way, whichever is more.
  add  r11, r17, r25
  lba  r11, [r11, S_ROOTS]
  cmp  r11, r9
  cmovl r11, r9
  add  r11, r11, r25
  lba  r11, [r11, S_LEFT]
  cmp  r11, r0
  bz   flood_fast.no
  or   r17, r12, r18
  swa  r17, [r21], 4
  and  r17, r16, 31
  cmp  r11, r17
  bl   flood_fast.no
  bg   flood_fast.more
  lsr  r17, r16, 5
  and  r17, r17, 15
  cmp  r19, r17
  ble  flood_fast.no
flood_fast.more:
  and  r16, r16, 0xfe00
  or   r16, r16, r6
  or   r16, r16, r11
  sda  r16, [r15]
  lsr  r12, r12, 6
  add  r12, r12, r26
  sba  r2, [r12]
flood_fast.no:
  ret
