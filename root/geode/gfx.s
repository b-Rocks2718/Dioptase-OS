# GEODE hand-written routines (user mode).
#
# Leaf functions under the Dioptase ABI (docs/abi.md): arguments in r1-r8,
# result in r1, only caller-saved r1-r19 are modified unless a routine says
# otherwise. None of them trap or touch privileged state.

  .text
  .align 4


# ---------------------------------------------------------------------------
# Presenting (render_present in render.c, whose c_present is the
# specification): writing view rows from the fan.
# ---------------------------------------------------------------------------

# Fill view rows with the sky: each row is its four sky pixels repeated.
# Inputs:  r1 = where the first row's first pixel goes (VIEW_W pixels a row,
#               word aligned), r2 = that row's four sky pixels (two words;
#               the next row's follow), r3 = rows (> 0).
# Outputs: none. Clobbers r1-r6.
  .global gfx_sky_rows
gfx_sky_rows:
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  add  r6, r0, GD_VIEW_QUADS
gfx_sky_rows_words:
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  add  r6, r6, -1
  bnz  gfx_sky_rows_words
  add  r3, r3, -1
  bnz  gfx_sky_rows
  ret

# Write view rows from the fan: view pixel x of row r is fan column
# (warp_start[r] + x * warp_step[r]) >> 16 of fan row r (struct View), or,
# where that fan pixel is unfilled (GD_SKY_BIT) and sky pixels are given,
# the row's sky pixel for x.
#
# The rows are done sixteen at a time, and of those a strip of 32 view
# pixels at a time: a strip's fan columns are four or five pages and its
# sixteen rows of output three, which with the tables fits the TLB, where a
# whole row at once would walk every page of the fan for each row.
#
# A row's fan column moves on by warp_step per pixel, which is between a
# half and two, so the loops below step one column with every pixel (the
# loads' post-increment of 512, which is GD_FAN_COL_BYTES: the assembler
# takes only a literal there) and correct by one more, or one less, when the
# fraction says so: with the fractions at the top of a word, that is the
# carry out of an add.
#
# Inputs:  r1 = where view row `row0`'s first pixel goes (VIEW_W pixels a
#               row), r2 = the fan, r3 = &warp_start[row0] (each row's
#               warp_step is GD_VIEW_H words further on),
#          r4 = row0's four sky pixels (the next row's follow), or 0 to copy
#               fan pixels as they are (when none of these rows has an
#               unfilled one), r5 = row0, r6 = rows (> 0).
# Outputs: none. Clobbers r1-r19.
# Frame: 0 rows left after this group, 4 the group's output, 8 its warp
#        entries, 12 its sky pixels, 16 its first row, 20 its rows, 24 a
#        row's output while its register is borrowed.
  .global gfx_warp
gfx_warp:
  add  sp, sp, -28
gfx_warp_group:
  add  r7, r0, 16
  cmp  r6, r7
  cmovb r7, r6                 # rows in this group
  sub  r6, r6, r7
  swa  r6, [sp, 0]
  swa  r1, [sp, 4]
  swa  r3, [sp, 8]
  swa  r4, [sp, 12]
  swa  r5, [sp, 16]
  swa  r7, [sp, 20]
  mov  r18, r0                 # x: the strip's first view pixel
gfx_warp_strip:
  lwa  r1, [sp, 4]
  lsl  r7, r18, 1
  add  r1, r1, r7              # this strip of the group's first row
  lwa  r3, [sp, 8]
  lwa  r4, [sp, 12]
  lwa  r5, [sp, 16]
  lwa  r17, [sp, 20]
  add  r6, r0, GD_FAN_COL_BYTES
  sub  r6, r0, r6              # r6 = one fan column back
gfx_warp_row:
  lwa  r9, [r3], 4             # warp_start
  lwa  r12, [r3, GD_WARP_STEP_NEXT]    # warp_step (r3 has moved on a word)
  mul  r10, r12, r18
  add  r9, r9, r10             # the strip's first fan column, 16.16
  lsr  r7, r9, 16
  lsl  r7, r7, GD_FAN_COL_SHIFT
  add  r7, r7, r2
  lsl  r10, r5, 1
  add  r7, r7, r10             # r7 = that fan pixel
  lsl  r10, r9, 16             # r10 = the column's fraction, at the top of the word
  lsr  r11, r12, 16            # r11 = 1 if the step is one or more
  lsl  r12, r12, 16            # r12 = the step's fraction
  mov  r8, r1                  # r8 = where the pixels go
  add  r19, r0, 8              # 8 x 4 pixels
  cmp  r4, r0
  bz   gfx_warp_plain
  lda  r13, [r4]               # the row's sky pixels, by x & 3
  lda  r14, [r4, 2]
  lda  r15, [r4, 4]
  lda  r16, [r4, 6]
  mov  r9, r11
  adpc r11, gfx_warp_mark
  lda  r11, [r11]              # r11 = an unfilled fan pixel, as a load gives it
  cmp  r9, r0
  bz   gfx_warp_sky_plain_under
  # As gfx_warp_plain below, with each pixel looked at: r1 is free while a
  # row is drawn (r8 has the output), and holds four pixels' worth of
  # fraction.
  swa  r1, [sp, 24]
  lsr  r1, r12, 30
  bnz  gfx_warp_sky_over_wide
  lsl  r1, r12, 2
gfx_warp_sky_over4:
  add  r10, r10, r1
  bc   gfx_warp_sky_over4_slow
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r13
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r14
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r15
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r16
  sda  r9, [r8], 2
  add  r19, r19, -1
  bnz  gfx_warp_sky_over4
  lwa  r1, [sp, 24]
  jmp  gfx_warp_row_done
gfx_warp_sky_over4_slow:
  sub  r10, r10, r1
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r13
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over4_slow_1
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over4_slow_1:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r14
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over4_slow_2
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over4_slow_2:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r15
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over4_slow_3
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over4_slow_3:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r16
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over4_slow_4
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over4_slow_4:
  add  r19, r19, -1
  bnz  gfx_warp_sky_over4
  lwa  r1, [sp, 24]
  jmp  gfx_warp_row_done
gfx_warp_sky_over_wide:
  lwa  r1, [sp, 24]
gfx_warp_sky_over:             # step >= 1: a carry is one more column
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r13
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over_1
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over_1:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r14
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over_2
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over_2:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r15
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over_3
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over_3:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r16
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_sky_over_4
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_sky_over_4:
  add  r19, r19, -1
  bnz  gfx_warp_sky_over
  jmp  gfx_warp_row_done
gfx_warp_sky_plain_under:
  swa  r1, [sp, 24]
  sub  r1, r0, r12
  lsr  r9, r1, 30
  bnz  gfx_warp_sky_under_wide
  lsl  r1, r1, 2
gfx_warp_sky_under4:
  sub  r10, r10, r1
  bnc  gfx_warp_sky_under4_slow
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r13
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r14
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r15
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r16
  sda  r9, [r8], 2
  add  r19, r19, -1
  bnz  gfx_warp_sky_under4
  lwa  r1, [sp, 24]
  jmp  gfx_warp_row_done
gfx_warp_sky_under4_slow:
  add  r10, r10, r1
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r13
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under4_slow_1
  add  r7, r7, r6
gfx_warp_sky_under4_slow_1:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r14
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under4_slow_2
  add  r7, r7, r6
gfx_warp_sky_under4_slow_2:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r15
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under4_slow_3
  add  r7, r7, r6
gfx_warp_sky_under4_slow_3:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r16
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under4_slow_4
  add  r7, r7, r6
gfx_warp_sky_under4_slow_4:
  add  r19, r19, -1
  bnz  gfx_warp_sky_under4
  lwa  r1, [sp, 24]
  jmp  gfx_warp_row_done
gfx_warp_sky_under_wide:
  lwa  r1, [sp, 24]
gfx_warp_sky_under:            # step < 1: no carry is the same column again
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r13
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under_1
  add  r7, r7, r6
gfx_warp_sky_under_1:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r14
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under_2
  add  r7, r7, r6
gfx_warp_sky_under_2:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r15
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under_3
  add  r7, r7, r6
gfx_warp_sky_under_3:
  lda  r9, [r7], 512
  cmp  r9, r11
  cmovz r9, r16
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_sky_under_4
  add  r7, r7, r6
gfx_warp_sky_under_4:
  add  r19, r19, -1
  bnz  gfx_warp_sky_under
  jmp  gfx_warp_row_done
gfx_warp_plain:
  cmp  r11, r0
  bz   gfx_warp_plain_under
  # Step >= 1: a carry out of the fraction is one more column. With r13 four
  # pixels' worth of fraction, no carry from adding it means no carry in any
  # of the next four pixels, and they are four columns in a row.
  lsr  r13, r12, 30
  bnz  gfx_warp_over           # a quarter or more a pixel: four never go clear
  lsl  r13, r12, 2
gfx_warp_over4:
  add  r10, r10, r13
  bc   gfx_warp_over4_slow
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r19, r19, -1
  bnz  gfx_warp_over4
  jmp  gfx_warp_row_done
gfx_warp_over4_slow:           # one of these four takes the extra column
  sub  r10, r10, r13
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over4_slow_1
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over4_slow_1:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over4_slow_2
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over4_slow_2:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over4_slow_3
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over4_slow_3:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over4_slow_4
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over4_slow_4:
  add  r19, r19, -1
  bnz  gfx_warp_over4
  jmp  gfx_warp_row_done
gfx_warp_over:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over_1
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over_1:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over_2
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over_2:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over_3
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over_3:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bnc  gfx_warp_over_4
  add  r7, r7, GD_FAN_COL_BYTES
gfx_warp_over_4:
  add  r19, r19, -1
  bnz  gfx_warp_over
  jmp  gfx_warp_row_done
gfx_warp_plain_under:
  # Step < 1: no carry is the same column again. Adding the step's fraction
  # is taking its complement away, so with r13 four times the complement, no
  # borrow from taking that away means four pixels with a carry each.
  sub  r13, r0, r12
  lsr  r14, r13, 30
  bnz  gfx_warp_under
  lsl  r13, r13, 2
gfx_warp_under4:
  sub  r10, r10, r13
  bnc  gfx_warp_under4_slow    # a borrow
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r19, r19, -1
  bnz  gfx_warp_under4
  jmp  gfx_warp_row_done
gfx_warp_under4_slow:          # one of these four repeats its column
  add  r10, r10, r13
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under4_slow_1
  add  r7, r7, r6
gfx_warp_under4_slow_1:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under4_slow_2
  add  r7, r7, r6
gfx_warp_under4_slow_2:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under4_slow_3
  add  r7, r7, r6
gfx_warp_under4_slow_3:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under4_slow_4
  add  r7, r7, r6
gfx_warp_under4_slow_4:
  add  r19, r19, -1
  bnz  gfx_warp_under4
  jmp  gfx_warp_row_done
gfx_warp_under:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under_1
  add  r7, r7, r6
gfx_warp_under_1:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under_2
  add  r7, r7, r6
gfx_warp_under_2:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under_3
  add  r7, r7, r6
gfx_warp_under_3:
  lda  r9, [r7], 512
  sda  r9, [r8], 2
  add  r10, r10, r12
  bc   gfx_warp_under_4
  add  r7, r7, r6
gfx_warp_under_4:
  add  r19, r19, -1
  bnz  gfx_warp_under
gfx_warp_row_done:
  add  r1, r1, GD_VIEW_ROW_BYTES   # the same strip of the next row
  add  r5, r5, 1
  add  r7, r4, 8
  cmp  r4, r0
  cmovnz r4, r7                # the next row's sky pixels, if there are any
  add  r17, r17, -1
  bnz  gfx_warp_row
  add  r18, r18, 32
  add  r7, r0, GD_VIEW_W
  cmp  r18, r7
  bnz  gfx_warp_strip
  lwa  r6, [sp, 0]             # the group is done: on to the next
  cmp  r6, r0
  bz   gfx_warp_done
  lwa  r7, [sp, 20]
  lwa  r1, [sp, 4]
  mul  r8, r7, GD_VIEW_ROW_BYTES
  add  r1, r1, r8
  lwa  r3, [sp, 8]
  lsl  r8, r7, 2
  add  r3, r3, r8
  lwa  r4, [sp, 12]
  lsl  r8, r7, 3
  add  r8, r4, r8
  cmp  r4, r0
  cmovnz r4, r8
  lwa  r5, [sp, 16]
  add  r5, r5, r7
  jmp  gfx_warp_group
gfx_warp_done:
  add  sp, sp, 28
  ret

  .data
  .align 4
gfx_warp_mark:                 # an unfilled fan pixel
  .fild GD_SKY_BIT
  .fild 0

  .text
  .align 4


# ---------------------------------------------------------------------------
# The column renderer's hot paths. render.c holds the C versions of every
# routine here (c_run with simple_cell and pop_interval, c_wall, c_flat,
# c_fill); those are the specification, and `geode selftest` checks that both
# draw the same pixels. Field offsets CS_* and the GD_* constants come from
# gfx_defs.h through the assembler's -D options.
#
# "struct Col" below is the one at the start of the process's struct Hot
# (render.c): besides the column state, that page holds copies of the
# pointers and small tables these routines use, so they read no global and
# keep nothing on the stack while a column is marched. With a 16-entry TLB
# that is the difference between a handful of hot pages and a dozen.
#
# The drawing routines (gfx_wall, gfx_flat, gfx_fill) use only r1-r15, which
# the march in gfx_item relies on to keep its ray state in r16-r27 across
# calls to them.
# ---------------------------------------------------------------------------

# Paint rows r0, r0 - 1, ... (n rows) of the current fan column one color.
# Inputs:  r1 = struct Col, r2 = r0, r3 = n (> 0), r4 = color (0x0BGR).
# Outputs: none. Clobbers r3, r5, r6.
  .global gfx_fill
gfx_fill:
  lwa  r5, [r1, CS_COL_OFF]
  lwa  r6, [r1, CS_FAN]
  add  r5, r5, r6
  lsl  r6, r2, 1
  add  r5, r5, r6              # pixel (col, r0)
gfx_fill_row:
  sda  r4, [r5], -2
  add  r3, r3, -1
  bnz  gfx_fill_row
  ret

# Draw the front wall of a cell into rows r0, r0 - 1, ... (c_wall in
# render.c). Each row's ray meets the wall at the height wall_height gives
# (render.c); the height selects the block, and the block the texture and
# the light.
#
# A textured wall can be tall. Its heights are worked out with two
# multiplies for the bottom row of a segment of rows (struct View) and rise
# by a fixed amount per row above it, so its rows are drawn in pieces: the
# rows left in the wall, in the segment, and in the block the height is in,
# whichever are fewest, with nothing but the texel to find per row. A wall
# too far to texture is a few rows: each takes a multiply.
# Inputs:  r1 = struct Col (d_entry, entered, and cell-independent fields
#          current), r2 = r0, r3 = n (> 0), r4 = cell index,
#          r5 = lo, r6 = hi: the wall's run spans heights [lo, hi).
# Outputs: none. Clobbers r1-r15, and the CS_WALL_* words.
# In the loops: r2 = the pixel, r3 = rows left (textured: after this
#   piece), r4 = the cell's blocks, r5 = this row's height (16.16),
#   r7 = d_entry << 3, r10 = the light map's column for this face, r11 = the
#   blocks of the column in front of the wall, the one the ray came through
#   (its light, which is the wall's, is GD_COLUMN_LIGHT bytes on); textured,
#   r6 = what the height rises by per row, r8 = rows left in the piece, r9 =
#   the row after this piece; far, r6 = the top of the row's block, r9 = the
#   slope of the next row up.
# A block of the wall with a solid block in front of it is a covered face,
# which no row can see: a row whose height falls in one is drawn at the
# height wall_seen (render.c) moves it to, by itself (gfx_wall_near_covered,
# gfx_wall_far_covered). The block in front covers nothing if it is the one
# this frame's rays pass through (CS_CLEAR_BLOCK: water, seen from under it);
# that is settled on the covered paths, so a wall with air in front of it
# pays nothing for it.
  .global gfx_wall
gfx_wall:
  lsl  r5, r5, 16
  swa  r5, [r1, CS_WALL_LO]    # the run's bottom
  lsl  r6, r6, 16
  add  r6, r6, -1
  swa  r6, [r1, CS_WALL_TOP]   # and the highest height inside it
  lwa  r7, [r1, CS_D_ENTRY]
  mov  r9, r2                  # the row
  lwa  r10, [r1, CS_COL_OFF]
  lwa  r11, [r1, CS_FAN]
  add  r10, r10, r11
  lsl  r11, r2, 1
  add  r2, r10, r11            # r2 = pixel (col, r0)
  lwa  r10, [r1, CS_ENTERED]   # 0: through an x face, 1: a z face
  # The cell the ray came from lights the wall: one step back, and across
  # the tile border if that lands on a border record (prev_cell_of).
  lwa  r11, [r1, CS_STEP_X]
  lwa  r12, [r1, CS_STEP_Z]
  cmp  r10, r0
  cmovnz r11, r12
  sub  r11, r4, r11
  lwa  r12, [r1, CS_CMAP]
  lsl  r13, r11, 2
  add  r13, r12, r13
  lwa  r13, [r13]
  lsr  r13, r13, 24
  add  r13, r13, -255          # COL_GUARD
  bnz  gfx_wall_prev_ok
  lwa  r12, [r1, CS_JUMP_X]
  lwa  r13, [r1, CS_JUMP_Z]
  cmp  r10, r0
  cmovnz r12, r13
  sub  r11, r11, r12
gfx_wall_prev_ok:
  lsl  r11, r11, GD_COLUMN_SHIFT
  lwa  r12, [r1, CS_VOX]
  add  r11, r11, r12           # r11 = block column of that cell
  lsl  r4, r4, GD_COLUMN_SHIFT
  add  r4, r4, r12             # r4 = block column of this cell
  add  r10, r10, 1             # FACE_SIDE_X or FACE_SIDE_Z
  add  r10, r10, r1
  add  r10, r10, CS_LIGHTMAP   # r10 = &lightmap[face]
  lwa  r12, [r1, CS_TEX_DIST]
  cmp  r7, r12
  bge  gfx_wall_far

  # Textured: u from where the ray crossed the face,
  #   cam_z + fx_mul(d, rz) for an x face, cam_x + fx_mul(d, rx) for a z face.
  lwa  r12, [r1, CS_ENTERED]
  lwa  r13, [r1, CS_RZ]
  lwa  r14, [r1, CS_RX]
  cmp  r12, r0
  cmovnz r13, r14
  mulh r14, r7, r13
  mul  r13, r7, r13
  lsl  r14, r14, 16
  lsr  r13, r13, 16
  or   r13, r13, r14
  lwa  r14, [r1, CS_CAM_Z]
  lwa  r15, [r1, CS_CAM_X]
  cmp  r12, r0
  cmovnz r14, r15
  add  r13, r13, r14
  lsr  r13, r13, 12
  and  r13, r13, 15            # u
  # Mirror u so it grows toward the viewer's right on every face:
  # when step_x < 0 on an x face, or step_z > 0 on a z face.
  lwa  r14, [r1, CS_STEP_X]
  lwa  r15, [r1, CS_STEP_Z]
  sub  r15, r0, r15
  cmp  r12, r0
  cmovnz r14, r15
  sub  r15, r13, 15            # 15 - u
  cmp  r14, r0
  cmovl r13, r15
  lsl  r13, r13, 4
  add  r13, r13, 15            # r13 = offset of texel (u, 15), the column's bottom
  lsl  r7, r7, 3
  movi r12, 0x80000000
  swa  r12, [r1, CS_WALL_BLOCK_TOP]    # no block is set up yet
gfx_wall_near_seg:             # row r9 is the next to draw: its segment's heights
  lwa  r12, [r1, CS_TAU]
  add  r8, r12, r9
  lba  r6, [r8, GD_SEG_BOT]    # the segment's bottom row
  lba  r8, [r8, GD_SEG_TOP]
  swa  r8, [r1, CS_WALL_SEG_TOP]
  lsl  r8, r6, 2
  add  r12, r12, r8            # the bottom row's slope
  lwa  r5, [r12]
  mulh r5, r5, r7
  lwa  r8, [r1, CS_CAM_Y]
  add  r5, r5, r8              # the height at the bottom row
  lwa  r8, [r12, GD_TAU_STEP]
  mulh r8, r8, r7              # the rise per row
  sub  r6, r6, r9
  mul  r6, r6, r8
  add  r5, r5, r6              # r5 = the height at row r9
  mov  r6, r8                  # r6 = the rise per row
  lwa  r12, [r1, CS_WALL_BLOCK_TOP]
  cmp  r5, r12
  bl   gfx_wall_near_piece     # still in the block that is set up
gfx_wall_near_block:           # r1 stays the struct; r12 is the scratch register
  lwa  r12, [r1, CS_WALL_LO]   # the height, held inside the run
  mov  r8, r5
  cmp  r5, r12
  cmovl r8, r12
  lwa  r12, [r1, CS_WALL_TOP]
  cmp  r5, r12
  cmovg r8, r12
  lsr  r12, r8, 16             # y
  add  r14, r11, r12
  lba  r14, [r14]              # the block in front of it:
  cmp  r14, r0
  bnz  gfx_wall_near_covered   # not air: this face is covered, or seen through water
gfx_wall_near_open:
  add  r14, r4, r12
  lba  r14, [r14]              # block type
  lsl  r14, r14, 2
  add  r14, r14, r1
  lba  r14, [r14, CS_BLOCKS + 1]   # its side texture
  lsl  r14, r14, 8
  adpc r15, g_textures
  add  r14, r14, r15
  add  r14, r14, r13
  lsl  r15, r12, 4
  add  r14, r14, r15           # r14 = texel (u, 15) of that texture, plus 16 y:
                               # less height >> 12, that is the row's texel
  add  r15, r11, r12
  lba  r15, [r15, GD_COLUMN_LIGHT]   # light beside the block
  lsl  r15, r15, 2
  add  r15, r15, r10
  lba  r15, [r15]
  lsl  r15, r15, GD_SHADE_ROW_SHIFT
  lwa  r12, [r1, CS_SHADE]
  add  r15, r15, r12           # r15 = shade row
  cmp  r8, r5
  bnz  gfx_wall_near_clamped
  lsr  r12, r5, 16
  add  r12, r12, 1
  lsl  r12, r12, 16
  swa  r12, [r1, CS_WALL_BLOCK_TOP]
gfx_wall_near_piece:           # r12 = the top of the block the height is in
  # Rows until the height leaves the block: ceil((top - height) / rise).
  sub  r12, r12, r5
  add  r12, r12, r6
  add  r12, r12, -1
  divu r8, r12, r6             # no rise at all gives all ones: every row
  cmp  r8, r3
  cmova r8, r3                 # at most the wall's rows,
  lwa  r12, [r1, CS_WALL_SEG_TOP]
  sub  r12, r9, r12
  add  r12, r12, 1
  cmp  r8, r12
  cmova r8, r12                # and the segment's
  sub  r3, r3, r8
  sub  r9, r9, r8
gfx_wall_near_row:
  lsr  r12, r5, 12
  sub  r12, r14, r12           # v = 15 - ((height >> 12) & 15)
  lba  r12, [r12]
  lsl  r12, r12, 1
  add  r12, r15, r12
  lda  r12, [r12]
  sda  r12, [r2], -2
  add  r5, r5, r6
  add  r8, r8, -1
  bnz  gfx_wall_near_row
gfx_wall_near_next:            # the piece is drawn: what ended it?
  cmp  r3, r0
  bz   gfx_wall_done
  lwa  r12, [r1, CS_WALL_SEG_TOP]
  cmp  r9, r12
  bl   gfx_wall_near_seg       # the segment
  jmp  gfx_wall_near_block     # the block
gfx_wall_near_clamped:         # a row whose ray rounds to just outside the run
  movi r12, 0x80000000
  swa  r12, [r1, CS_WALL_BLOCK_TOP]    # the next row sets its block up afresh
  lsr  r12, r8, 12
  sub  r12, r14, r12
  lba  r12, [r12]
  lsl  r12, r12, 1
  add  r12, r15, r12
  lda  r12, [r12]
  sda  r12, [r2], -2
  add  r5, r5, r6
  add  r9, r9, -1
  add  r3, r3, -1
  jmp  gfx_wall_near_next
gfx_wall_done:
  ret
# The row's height (r8, held inside the run) is in block r12, which has a
# solid block in front of it. Move it as wall_seen does: from the block's
# upper half to the bottom of the block above, from its lower half to the top
# of the block below, unless that is outside the run. Then draw the row by
# itself, as a clamped row is drawn; the next row sets its block up afresh,
# so every row of a covered block is looked at on its own, as in c_wall.
gfx_wall_near_covered:
  lwa  r15, [r1, CS_CLEAR_BLOCK]
  cmp  r14, r15                # the block this frame's rays pass through (the view
  bz   gfx_wall_near_open      # from under water) covers nothing
  and  r14, r8, 0x8000
  bz   gfx_wall_near_covered_low
  add  r14, r12, 1
  lsl  r14, r14, 16            # the bottom of the block above
  lwa  r15, [r1, CS_WALL_TOP]
  cmp  r14, r15
  bg   gfx_wall_near_covered_set   # there is none in the run: stay
  mov  r8, r14
  jmp  gfx_wall_near_covered_set
gfx_wall_near_covered_low:
  lsl  r14, r12, 16            # the bottom of this block
  lwa  r15, [r1, CS_WALL_LO]
  cmp  r14, r15
  ble  gfx_wall_near_covered_set   # it is the run's: stay
  add  r8, r14, -1             # the top of the block below
gfx_wall_near_covered_set:     # the block's texture and light, as in gfx_wall_near_block
  lsr  r12, r8, 16
  add  r14, r4, r12
  lba  r14, [r14]
  lsl  r14, r14, 2
  add  r14, r14, r1
  lba  r14, [r14, CS_BLOCKS + 1]
  lsl  r14, r14, 8
  adpc r15, g_textures
  add  r14, r14, r15
  add  r14, r14, r13
  lsl  r15, r12, 4
  add  r14, r14, r15
  add  r15, r11, r12
  lba  r15, [r15, GD_COLUMN_LIGHT]
  lsl  r15, r15, 2
  add  r15, r15, r10
  lba  r15, [r15]
  lsl  r15, r15, GD_SHADE_ROW_SHIFT
  lwa  r12, [r1, CS_SHADE]
  add  r15, r15, r12
  jmp  gfx_wall_near_clamped

gfx_wall_far:                  # flat colors, fogged by distance (far_color)
  lsl  r12, r7, 1
  lwa  r13, [r1, CS_DEPTH_SCALE]
  mulhu r12, r12, r13          # how far forward of the eye
  movi r13, GD_FOG_START
  sub  r12, r12, r13
  asr  r12, r12, GD_FOG_SHIFT
  cmp  r12, r0
  cmovl r12, r0
  add  r13, r0, GD_FOG_MAX
  cmp  r12, r13
  cmovg r12, r13
  lsl  r12, r12, GD_FOG_LEVEL_SHIFT
  lwa  r13, [r1, CS_FLAT]
  add  r13, r13, r12           # r13 = this fog level's colors
  lsl  r7, r7, 3
  lwa  r12, [r1, CS_TAU]
  lsl  r9, r9, 2
  add  r9, r9, r12             # row r0's slope
  lwa  r8, [r1, CS_CAM_Y]
  lwa  r5, [r9], -4
  mulh r5, r5, r7
  add  r5, r5, r8              # the first row's height
gfx_wall_far_block:
  lwa  r12, [r1, CS_WALL_LO]
  mov  r6, r5
  cmp  r5, r12
  cmovl r6, r12
  lwa  r12, [r1, CS_WALL_TOP]
  cmp  r5, r12
  cmovg r6, r12
  lsr  r12, r6, 16             # y
  add  r14, r11, r12
  lba  r14, [r14]              # the block in front of it:
  cmp  r14, r0
  bnz  gfx_wall_far_covered    # not air: this face is covered, or seen through water
gfx_wall_far_open:
  add  r14, r4, r12
  lba  r14, [r14]
  lsl  r14, r14, 2
  add  r14, r14, r1
  lba  r14, [r14, CS_BLOCKS + 1]   # side texture
  add  r15, r11, r12
  lba  r15, [r15, GD_COLUMN_LIGHT]
  lsl  r15, r15, 2
  add  r15, r15, r10
  lba  r15, [r15]              # shade row
  lsl  r15, r15, 6
  add  r15, r15, r14
  lsl  r15, r15, 1
  add  r15, r15, r13
  lda  r15, [r15]              # the block's color
  add  r6, r12, 1
  lsl  r6, r6, 16              # the block's top (rows under the run stay in its lowest block)
gfx_wall_far_row:
  sda  r15, [r2], -2
  add  r3, r3, -1
  bz   gfx_wall_done
  lwa  r5, [r9], -4
  mulh r5, r5, r7
  add  r5, r5, r8
  cmp  r5, r6
  bl   gfx_wall_far_row
  jmp  gfx_wall_far_block
# The same for a wall too far to texture, where only the block matters: the
# row's height (r6, held inside the run) is in block r12, which is covered.
# Take the block above from its upper half and the block below from its
# lower half, unless that is outside the run, and draw this one row in that
# block's color.
gfx_wall_far_covered:
  lwa  r15, [r1, CS_CLEAR_BLOCK]
  cmp  r14, r15                # as in gfx_wall_near_covered
  bz   gfx_wall_far_open
  and  r14, r6, 0x8000
  bz   gfx_wall_far_covered_low
  add  r14, r12, 1
  lsl  r14, r14, 16            # the bottom of the block above
  lwa  r15, [r1, CS_WALL_TOP]
  cmp  r14, r15
  bg   gfx_wall_far_covered_set    # there is none in the run: stay
  add  r12, r12, 1
  jmp  gfx_wall_far_covered_set
gfx_wall_far_covered_low:
  lsl  r14, r12, 16            # the bottom of this block
  lwa  r15, [r1, CS_WALL_LO]
  cmp  r14, r15
  ble  gfx_wall_far_covered_set    # it is the run's: stay
  add  r12, r12, -1
gfx_wall_far_covered_set:      # the block's color, as in gfx_wall_far_block
  add  r14, r4, r12
  lba  r14, [r14]
  lsl  r14, r14, 2
  add  r14, r14, r1
  lba  r14, [r14, CS_BLOCKS + 1]
  add  r15, r11, r12
  lba  r15, [r15, GD_COLUMN_LIGHT]
  lsl  r15, r15, 2
  add  r15, r15, r10
  lba  r15, [r15]
  lsl  r15, r15, 6
  add  r15, r15, r14
  lsl  r15, r15, 1
  add  r15, r15, r13
  lda  r15, [r15]
  movi r6, 0x80000000          # below every height: the next row sets its block up afresh
  jmp  gfx_wall_far_row

# Draw a horizontal face of a cell at height `plane` into rows r0, r0 - 1,
# ... (c_flat in render.c): the top of the block below the plane, or the
# bottom of the block above it.
# Inputs:  r1 = struct Col (as for gfx_wall), r2 = r0, r3 = n (> 0),
#          r4 = cell index, r5 = plane, r6 = 1 for a top face, 0 for a bottom.
# Outputs: none. Clobbers r1-r15.
  .global gfx_flat
gfx_flat:
  lsl  r4, r4, GD_COLUMN_SHIFT
  lwa  r7, [r1, CS_VOX]
  add  r7, r7, r4
  add  r7, r7, r5              # &block[plane]
  lwa  r8, [r1, CS_LIGHT]
  add  r8, r8, r4
  add  r8, r8, r5              # &light[plane]
  cmp  r6, r0
  bz   gfx_flat_bottom
  lba  r9, [r7, -1]            # the block under the plane
  lba  r10, [r8]               # lit by the air on it
  lsl  r9, r9, 2
  add  r9, r9, r1
  lba  r9, [r9, CS_BLOCKS]     # tex_top
  lsl  r10, r10, 2             # FACE_TOP
  jmp  gfx_flat_lit
gfx_flat_bottom:
  lba  r9, [r7]                # the block over the plane
  lba  r10, [r8, -1]           # lit by the air under it
  lsl  r9, r9, 2
  add  r9, r9, r1
  lba  r9, [r9, CS_BLOCKS + 2] # tex_bottom
  lsl  r10, r10, 2
  add  r10, r10, 3             # FACE_BOTTOM
gfx_flat_lit:
  add  r10, r10, r1
  lba  r10, [r10, CS_LIGHTMAP] # shade row
  lwa  r11, [r1, CS_COL_OFF]
  lwa  r12, [r1, CS_FAN]
  add  r11, r11, r12
  lsl  r12, r2, 1
  add  r11, r11, r12           # r11 = pixel (col, r0)
  lwa  r7, [r1, CS_D_ENTRY]
  lwa  r8, [r1, CS_TEX_DIST]
  cmp  r7, r8
  bl   gfx_flat_near
  lsl  r12, r7, 1              # far: one fogged color (far_color)
  lwa  r13, [r1, CS_DEPTH_SCALE]
  mulhu r12, r12, r13          # how far forward of the eye
  movi r13, GD_FOG_START
  sub  r12, r12, r13
  asr  r12, r12, GD_FOG_SHIFT
  cmp  r12, r0
  cmovl r12, r0
  add  r13, r0, GD_FOG_MAX
  cmp  r12, r13
  cmovg r12, r13
  lsl  r12, r12, GD_FOG_LEVEL_SHIFT
  lsl  r10, r10, 6
  add  r10, r10, r9
  lsl  r10, r10, 1
  add  r10, r10, r12
  lwa  r13, [r1, CS_FLAT]
  add  r10, r10, r13
  lda  r10, [r10]
gfx_flat_far_row:
  sda  r10, [r11], -2
  add  r3, r3, -1
  bnz  gfx_flat_far_row
  ret

gfx_flat_near:
  # Where the ray entered the cell, in 1/128 blocks: (ex, ez) -> (r14, r12).
  lwa  r4, [r1, CS_ENTERED]
  cmp  r4, r0
  bl   gfx_flat_from_eye
  lwa  r12, [r1, CS_RZ]        # the entry point along the face, as in gfx_wall
  lwa  r13, [r1, CS_RX]
  cmp  r4, r0
  cmovnz r12, r13
  mulh r13, r7, r12
  mul  r12, r7, r12
  lsl  r13, r13, 16
  lsr  r12, r12, 16
  or   r12, r12, r13
  lwa  r13, [r1, CS_CAM_Z]
  lwa  r14, [r1, CS_CAM_X]
  cmp  r4, r0
  cmovnz r13, r14
  add  r12, r12, r13
  lsl  r12, r12, 16
  lsr  r12, r12, 25            # its fraction, 0..127
  lwa  r13, [r1, CS_STEP_X]    # across the face: 0 entering from the low side, else 128
  lwa  r14, [r1, CS_STEP_Z]
  cmp  r4, r0
  cmovnz r13, r14
  mov  r14, r0
  add  r15, r0, 128
  cmp  r13, r0
  cmovl r14, r15
  cmp  r4, r0
  bz   gfx_flat_coords         # x face: ex = r14, ez = r12
  mov  r15, r12                # z face: the other way around
  mov  r12, r14
  mov  r14, r15
  jmp  gfx_flat_coords
gfx_flat_from_eye:             # the cell the eye is in: start from the eye itself
  lwa  r14, [r1, CS_CAM_X]
  lsl  r14, r14, 16
  lsr  r14, r14, 25
  lwa  r12, [r1, CS_CAM_Z]
  lsl  r12, r12, 16
  lsr  r12, r12, 25
gfx_flat_coords:
  movi r13, CS_SAT_U_MID
  add  r14, r14, r13
  add  r14, r14, r1            # r14 = &sat_u[ex + bias]
  movi r13, CS_SAT_V_MID
  add  r12, r12, r13
  add  r12, r12, r1            # r12 = &sat_v[ez + bias]
  lwa  r13, [r1, CS_RX8]
  lwa  r15, [r1, CS_RZ8]
  lwa  r8, [r1, CS_FLAT_SCALE]
  lsl  r10, r10, GD_SHADE_ROW_SHIFT
  lwa  r4, [r1, CS_SHADE]
  add  r10, r10, r4            # r10 = shade row
  lsl  r9, r9, 8
  adpc r4, g_textures
  add  r9, r9, r4              # r9 = texels
  lsl  r2, r2, 2
  lwa  r4, [r1, CS_RAY]
  add  r2, r2, r4
  lsl  r5, r5, GD_RAY_HEIGHT_SHIFT
  add  r2, r2, r5              # r2 = the ray-table entry of row r0 at the plane's height
gfx_flat_row:
  lwa  r1, [r2], -4            # distance at which this row's ray meets the plane
  sub  r1, r1, r7
  mulhu r1, r1, r8
  and  r1, r1, 0xFF            # travel inside the cell along the ray's faster axis, 1/128 blocks
  mul  r4, r1, r13
  asr  r4, r4, 7
  add  r4, r4, r14
  lba  r4, [r4]                # texel column * 16
  mul  r1, r1, r15
  asr  r1, r1, 7
  add  r1, r1, r12
  lba  r1, [r1]                # texel row
  add  r1, r1, r4
  add  r1, r1, r9
  lba  r1, [r1]
  lsl  r1, r1, 1
  add  r1, r1, r10
  lda  r1, [r1]
  sda  r1, [r11], -2
  add  r3, r3, -1
  bnz  gfx_flat_row
  ret

# March a view column's ray until something other than plain ground needs
# attention (c_run in render.c, with simple_cell and pop_interval inlined).
#
# Ray state while marching:
#   r16 = z step as a record-pointer offset     r17 = x step, likewise
#   r18 = delta_z                               r19 = delta_x
#   r20 = struct Col                            r21 = side_x
#   r22 = side_z                                r23 = current column record
#   r24 = d_entry                               r25 = the ray table's entry for
#   r26 = the step that entered this cell             the lowest free row (ybot - 1)
#         (r17 or r16; 0 in the start cell)           at height 0
#                                               r27 = how far that row's ray goes
# A column record's top field is the byte offset of its height in the ray
# table (geode.h), so `r25 + (record & 0xFF00)` is that row's entry for the
# column's top.
# Free rows (ytop, ybot, iv_*) stay in the struct; they change only when
# something is drawn.
#
# There are two copies of the per-cell loop. While the lowest free row lies
# at or below the horizon its ray descends, and a cell can only show if that
# ray gets below the cell's top before leaving it (d_*). Above the horizon
# the ray ascends and must already be below the top on entering (a_*).
#
# A cell that needs the general path is handled here too (gfx_general
# below), and the march resumes, without returning to C in between. The
# exception is a column with more runs than its list holds, which C takes
# (gfx_run_general).
#
# This is the middle of gfx_item, not a routine: it is entered by a jump to
# gfx_run_load with r20 = struct Col and r15 = resume (nonzero: the current
# cell is done, step on first), uses r1-r19 and r21-r27, and leaves by a jump
# to gfx_item_column_done when the column is finished: every row is drawn, or
# the ray passed max_dist or left the world. The row cursor and its table
# entry wait in the struct (CS_CURSOR, CS_CURSOR_ENTRY) across calls to the
# drawing routines, and nothing here touches the stack.

# Render the eight fan columns of an item (c_item in render.c; column_setup
# there is the specification of the setup below, line for line).
#
# Everything a column needs is in the struct Hot the struct Col begins: the
# item's rows and skip and the frame's constants are in its struct ItemWork
# (CS_IT_*), where render_item put them. So from the first column's setup to
# the last column's bookkeeping this touches the hot page, this file's code,
# and the pages the march itself reads, and nothing else: no stack, no C. A
# march's own pages already fill the sixteen-entry TLB (docs/ISA.md), and
# every other page touched between two columns costs a miss now and another
# when the page it pushed out is wanted again.
#
# Inputs:  r1 = struct Col (at the start of the process's struct Hot),
#          r2 = the first column (a multiple of 8), r3, r4 = its ray
#          direction (rx, rz), 16.16.
# Outputs: none. The fan columns' free rows are drawn; struct ItemWork's
#          sky_from and sky_until take in what the columns left unfilled.
#          Clobbers r1-r19.
# Stack:   36 bytes, written on entry and read on return only.
  .global gfx_item
gfx_item:
  add  sp, sp, -36
  swa  ra, [sp, 0]
  swa  r20, [sp, 4]
  swa  r21, [sp, 8]
  swa  r22, [sp, 12]
  swa  r23, [sp, 16]
  swa  r24, [sp, 20]
  swa  r25, [sp, 24]
  swa  r26, [sp, 28]
  swa  r27, [sp, 32]
  mov  r20, r1
  swa  r2, [r20, CS_COL]
  swa  r3, [r20, CS_RX]
  swa  r4, [r20, CS_RZ]

# ---- column_setup: start the column CS_COL with the ray (CS_RX, CS_RZ) ----
gfx_item_column:
  lwa  r1, [r20, CS_COL]
  lsl  r1, r1, GD_FAN_COL_SHIFT
  swa  r1, [r20, CS_COL_OFF]
  lwa  r3, [r20, CS_RX]
  lwa  r4, [r20, CS_RZ]

  # The x axis: r12 = |rx|, r7 = delta_x, r9 = side_x.
  sub  r5, r3, 0               # -rx
  mov  r12, r3
  add  r6, r0, 1               # step_x going up the axis, and going down it
  add  r1, r0, -1
  add  r8, r0, GD_TILE_JUMP_X  # jump_x likewise
  sub  r2, r8, 0
  lwa  r10, [r20, CS_IT_NEAR_X_POS]   # blocks to the first boundary, likewise
  lwa  r11, [r20, CS_IT_NEAR_X_NEG]
  cmp  r3, r0
  cmovl r12, r5
  cmovl r6, r1
  cmovl r8, r2
  cmovl r10, r11
  swa  r6, [r20, CS_STEP_X]
  swa  r8, [r20, CS_JUMP_X]
  movi r7, GD_FX_RECIP_MAX     # a ray all but along z never crosses an x boundary
  mov  r9, r7
  add  r1, r0, GD_RAY_AXIS_MIN
  cmp  r12, r1
  bl   gfx_item_x_set
  add  r1, r0, -1              # fx_recip: 2^32 / |rx|, as (2^32 - 1) / |rx| ...
  divu r7, r1, r12
  add  r1, r12, -1
  and  r1, r1, r12
  bnz  gfx_item_x_side
  add  r7, r7, 1               # ... plus one when |rx| is a power of two
gfx_item_x_side:
  mulh r1, r10, r7             # fx_mul: bits 47..16 of the product
  mul  r9, r10, r7
  lsl  r1, r1, 16
  lsr  r9, r9, 16
  or   r9, r9, r1
gfx_item_x_set:
  swa  r7, [r20, CS_DELTA_X]
  swa  r9, [r20, CS_SIDE_X]

  # The z axis: r13 = |rz|, r14 = delta_z, r15 = side_z.
  sub  r5, r4, 0
  mov  r13, r4
  add  r6, r0, GD_TILE_STRIDE
  sub  r1, r6, 0
  movi r8, GD_TILE_JUMP_Z
  sub  r2, r8, 0
  lwa  r10, [r20, CS_IT_NEAR_Z_POS]
  lwa  r11, [r20, CS_IT_NEAR_Z_NEG]
  cmp  r4, r0
  cmovl r13, r5
  cmovl r6, r1
  cmovl r8, r2
  cmovl r10, r11
  swa  r6, [r20, CS_STEP_Z]
  swa  r8, [r20, CS_JUMP_Z]
  movi r14, GD_FX_RECIP_MAX
  mov  r15, r14
  add  r1, r0, GD_RAY_AXIS_MIN
  cmp  r13, r1
  bl   gfx_item_z_set
  add  r1, r0, -1
  divu r14, r1, r13
  add  r1, r13, -1
  and  r1, r1, r13
  bnz  gfx_item_z_side
  add  r14, r14, 1
gfx_item_z_side:
  mulh r1, r10, r14
  mul  r15, r10, r14
  lsl  r1, r1, 16
  lsr  r15, r15, 16
  or   r15, r15, r1
gfx_item_z_set:
  swa  r14, [r20, CS_DELTA_Z]
  swa  r15, [r20, CS_SIDE_Z]

  # For the floors' texels (struct Col): the direction over its larger
  # component, in 1/128ths, and that component times 128.
  mov  r5, r12
  cmp  r12, r13
  cmovl r5, r13
  lsl  r1, r3, 7
  div  r1, r1, r5
  swa  r1, [r20, CS_RX8]
  lsl  r1, r4, 7
  div  r1, r1, r5
  swa  r1, [r20, CS_RZ8]
  lsl  r1, r5, 7
  swa  r1, [r20, CS_FLAT_SCALE]

  # In the eye's cell, every row of the item free.
  lwa  r1, [r20, CS_IT_EYE_CELL]
  swa  r1, [r20, CS_CELL]
  add  r1, r0, 1
  swa  r1, [r20, CS_D_ENTRY]
  add  r1, r0, -1
  swa  r1, [r20, CS_ENTERED]
  lwa  r1, [r20, CS_IT_ROW0]
  swa  r1, [r20, CS_YTOP]
  lwa  r1, [r20, CS_IT_ROW1]
  swa  r1, [r20, CS_YBOT]
  swa  r0, [r20, CS_IV_COUNT]

  # Start further out if the item may (render.c, "Starting a march away from
  # the eye"). r7 = delta_x, r9 = side_x, r14 = delta_z, r15 = side_z.
  lwa  r1, [r20, CS_IT_SKIP_UNTIL]
  cmp  r1, r0
  bz   gfx_item_march
  mov  r5, r7                  # the delta of the axis crossed fastest
  cmp  r7, r14
  cmovg r5, r14
  lwa  r6, [r20, CS_IT_SKIP_REACH]
  mul  r6, r6, r5              # the ray leaves the square after this far
  cmp  r1, r6
  cmovl r6, r1                 # r6 = skip
  lsl  r2, r5, GD_SKIP_LEAST_SHIFT
  cmp  r6, r2
  bl   gfx_item_march          # too short to be worth it
  mov  r10, r0                 # r10 = x boundaries crossed up to `skip`
  cmp  r9, r6
  bg   gfx_item_skip_z
  sub  r10, r6, r9
  div  r10, r10, r7
  add  r10, r10, 1
gfx_item_skip_z:
  mov  r11, r0                 # r11 = z boundaries crossed
  cmp  r15, r6
  bg   gfx_item_skip_both
  sub  r11, r6, r15
  div  r11, r11, r14
  add  r11, r11, 1
gfx_item_skip_both:
  or   r1, r10, r11
  bz   gfx_item_march
  sub  r1, r10, 0              # the column the ray is in by then
  mov  r2, r10
  cmp  r3, r0
  cmovl r2, r1
  lwa  r1, [r20, CS_IT_EYE_X]
  add  r2, r2, r1              # r2 = x
  sub  r1, r11, 0
  mov  r5, r11
  cmp  r4, r0
  cmovl r5, r1
  lwa  r1, [r20, CS_IT_EYE_Z]
  add  r5, r5, r1              # r5 = z
  # A ray that leaves the world inside the skip is left to march there.
  add  r1, r0, GD_WORLD_W
  cmp  r2, r1
  bae  gfx_item_march
  cmp  r5, r1
  bae  gfx_item_march
  # Its cell (world.c: g_cell_x[x] + g_cell_z[z]).
  add  r1, r0, GD_TILE_CELLS
  divu r6, r2, r1
  modu r2, r2, r1
  lsl  r6, r6, GD_TILE_RECORDS_SHIFT
  add  r6, r6, r2
  divu r2, r5, r1
  modu r5, r5, r1
  lsl  r2, r2, GD_TILE_ROW_SHIFT
  add  r5, r5, 1
  lsl  r5, r5, GD_TILE_STRIDE_SHIFT
  add  r6, r6, r2
  add  r6, r6, r5
  add  r6, r6, 1
  swa  r6, [r20, CS_CELL]
  # The sides as stepping one boundary at a time would leave them, and the
  # boundary crossed last, which is the cell's entry. Crossing both at one
  # distance, the stepping takes z first and so enters through x.
  mul  r1, r10, r7
  add  r9, r9, r1
  swa  r9, [r20, CS_SIDE_X]
  mul  r1, r11, r14
  add  r15, r15, r1
  swa  r15, [r20, CS_SIDE_Z]
  sub  r1, r9, r7              # last_x, or -1 if no x boundary was crossed
  add  r2, r0, -1
  cmp  r10, r0
  cmovz r1, r2
  sub  r5, r15, r14            # last_z likewise
  cmp  r11, r0
  cmovz r5, r2
  add  r6, r0, 1               # entered: 0 through an x face, 1 through a z face
  cmp  r1, r5
  cmovge r6, r0
  cmovl r1, r5                 # d_entry: the later of the two
  swa  r6, [r20, CS_ENTERED]
  swa  r1, [r20, CS_D_ENTRY]
gfx_item_march:
  mov  r15, r0                 # not resuming: the start cell has yet to be looked at

gfx_run_load:                  # (re)load the ray state from the struct; r15 = resume
  lwa  r21, [r20, CS_SIDE_X]
  lwa  r22, [r20, CS_SIDE_Z]
  lwa  r24, [r20, CS_D_ENTRY]
  lwa  r27, [r20, CS_MAX_DIST]
  lwa  r19, [r20, CS_DELTA_X]
  lwa  r18, [r20, CS_DELTA_Z]
  lwa  r17, [r20, CS_STEP_X]
  lsl  r17, r17, 2
  lwa  r16, [r20, CS_STEP_Z]
  lsl  r16, r16, 2
  lwa  r3, [r20, CS_CELL]
  lsl  r3, r3, 2
  lwa  r4, [r20, CS_CMAP]
  add  r23, r4, r3
  lwa  r3, [r20, CS_ENTERED]
  mov  r26, r0
  cmp  r3, r0
  cmovz r26, r17
  cmovg r26, r16
  call gfx_run_row
  cmp  r1, r0
  bl   gfx_run_start_asc
  cmp  r15, r0
  bnz  gfx_d_step
  jmp  gfx_d_cell
gfx_run_start_asc:
  cmp  r15, r0
  bnz  gfx_a_step
  jmp  gfx_a_cell

# Point r25 at the ray-table entries of the lowest free row, set r27 to the
# distance beyond which that row can meet nothing (ray_limit in render.c),
# and report which way its ray goes.
# Outputs: r1 = (ybot - 1) - split: negative when the row ascends.
#          Clobbers r2, r3.
gfx_run_row:
  lwa  r1, [r20, CS_YBOT]
  add  r1, r1, -1
  lsl  r2, r1, 2
  lwa  r3, [r20, CS_RAY]
  add  r25, r3, r2
  lwa  r27, [r20, CS_MAX_DIST]
  lwa  r2, [r20, CS_SPLIT]
  sub  r1, r1, r2
  bns  gfx_run_row_done        # a descending ray can always reach the ground
  lwa  r2, [r20, CS_WORLD_TOP]
  lsl  r2, r2, GD_RAY_HEIGHT_SHIFT
  add  r2, r25, r2
  lwa  r2, [r2]                # where this ray rises above the highest block
  cmp  r2, r27
  cmovb r27, r2
gfx_run_row_done:
  ret

# ---- lowest free row descends ----
gfx_d_cell:
  lwa  r1, [r23]
  lsr  r2, r1, 24              # gap, or a border marker
  bnz  gfx_d_gap
gfx_d_plain:
  and  r3, r1, 0xFF00          # the top's offset in the ray table
  add  r3, r25, r3
  lwa  r3, [r3]                # distance at which the row's ray reaches this top
  cmp  r21, r22
  bge  gfx_d_leave_z
  cmp  r3, r21
  bb   gfx_visible             # it gets below the top before the x boundary
gfx_d_step_x:
  cmp  r21, r27
  bge  gfx_run_done
  mov  r24, r21
  add  r23, r23, r17
  add  r21, r21, r19
  mov  r26, r17
  jmp  gfx_d_cell
gfx_d_leave_z:
  cmp  r3, r22
  bb   gfx_visible
gfx_d_step_z:
  cmp  r22, r27
  bge  gfx_run_done
  mov  r24, r22
  add  r23, r23, r16
  add  r22, r22, r18
  mov  r26, r16
  jmp  gfx_d_cell
gfx_d_step:                    # leave the current cell through the nearer boundary
  cmp  r21, r22
  bge  gfx_d_step_z
  jmp  gfx_d_step_x
gfx_d_gap:
  add  r4, r2, -254             # gap - COL_EDGE
  bns  gfx_d_border
  lsl  r4, r2, GD_RAY_HEIGHT_SHIFT   # a real gap: is the ray under it on entering?
  add  r4, r25, r4
  lwa  r4, [r4]
  cmp  r24, r4
  ba   gfx_run_general
  jmp  gfx_d_plain
gfx_d_border:
  bz   gfx_run_done            # COL_EDGE: the world ends here
  lwa  r4, [r20, CS_JUMP_X]    # COL_GUARD: the same position in the next tile
  lwa  r5, [r20, CS_JUMP_Z]
  cmp  r26, r17
  cmovnz r4, r5
  lsl  r4, r4, 2
  add  r23, r23, r4
  jmp  gfx_d_cell

# ---- lowest free row ascends ----
gfx_a_cell:
  lwa  r1, [r23]
  lsr  r2, r1, 24
  bnz  gfx_a_gap
gfx_a_plain:
  and  r3, r1, 0xFF00
  add  r3, r25, r3
  lwa  r3, [r3]
  cmp  r3, r24
  ba   gfx_visible             # the ray is under this top on entering
gfx_a_step:
  cmp  r21, r22
  bge  gfx_a_step_z
  cmp  r21, r27
  bge  gfx_run_done
  mov  r24, r21
  add  r23, r23, r17
  add  r21, r21, r19
  mov  r26, r17
  jmp  gfx_a_cell
gfx_a_step_z:
  cmp  r22, r27
  bge  gfx_run_done
  mov  r24, r22
  add  r23, r23, r16
  add  r22, r22, r18
  mov  r26, r16
  jmp  gfx_a_cell
gfx_a_gap:
  add  r4, r2, -254             # gap - COL_EDGE
  bns  gfx_a_border
  lsl  r4, r2, GD_RAY_HEIGHT_SHIFT
  add  r4, r25, r4
  lwa  r4, [r4]
  cmp  r24, r4
  bb   gfx_run_general
  jmp  gfx_a_plain
gfx_a_border:
  bz   gfx_run_done
  lwa  r4, [r20, CS_JUMP_X]
  lwa  r5, [r20, CS_JUMP_Z]
  cmp  r26, r17
  cmovnz r4, r5
  lsl  r4, r4, 2
  add  r23, r23, r4
  jmp  gfx_a_cell

# Store which face the ray entered the current cell through (from r26).
# Clobbers r3, r4.
gfx_run_entered:
  add  r3, r0, 1               # a z face
  cmp  r26, r17
  cmovz r3, r0                 # an x face
  add  r4, r0, -1
  cmp  r26, r0
  cmovz r3, r4                 # the start cell
  swa  r3, [r20, CS_ENTERED]
  ret

gfx_run_general:
  swa  r21, [r20, CS_SIDE_X]
  swa  r22, [r20, CS_SIDE_Z]
  swa  r24, [r20, CS_D_ENTRY]
  lwa  r3, [r20, CS_CMAP]
  sub  r3, r23, r3
  asr  r3, r3, 2
  swa  r3, [r20, CS_CELL]
  lwa  r4, [r20, CS_RUNS]
  lsl  r5, r3, 3
  add  r4, r4, r5              # the column's run list
  mov  r27, r3
  mov  r23, r4
  call gfx_run_entered
  lba  r5, [r23]
  add  r5, r5, -255            # RUNS_OVERFLOW: more runs than the list holds
  bnz  gfx_general
  # C takes this cell from the state just stored (render_general_cell in
  # render.c; it may clobber r1-r19 and uses the stack). If rows are still
  # free afterwards the march goes on from the next cell.
  mov  r1, r20
  call render_general_cell
  lwa  r1, [r20, CS_YBOT]
  lwa  r2, [r20, CS_YTOP]
  cmp  r1, r2
  ble  gfx_item_column_done
  add  r15, r0, 1
  jmp  gfx_run_load

# ---- the column is finished: note what it left unfilled (c_item) ----
gfx_run_done:
gfx_item_column_done:
  lwa  r1, [r20, CS_IT_ROW0]   # r1 = the row its filled rows start at
  lwa  r2, [r20, CS_YBOT]
  lwa  r3, [r20, CS_YTOP]
  cmp  r2, r3
  ble  gfx_item_noted          # nothing is free
  lwa  r4, [r20, CS_IT_SKY_UNTIL]
  cmp  r4, r2
  cmovl r4, r2
  swa  r4, [r20, CS_IT_SKY_UNTIL]
  # The highest free interval is the first stacked, or the lowest itself.
  lwa  r5, [r20, CS_IV_COUNT]
  lwa  r6, [r20, CS_IV_TOP]
  lwa  r7, [r20, CS_IV_BOT]
  cmp  r5, r0
  cmovg r3, r6
  cmovg r2, r7
  cmp  r3, r1                  # free from the item's top row down to its bottom?
  cmovz r1, r2
gfx_item_noted:
  lwa  r4, [r20, CS_IT_SKY_FROM]
  cmp  r1, r4
  cmovl r4, r1
  swa  r4, [r20, CS_IT_SKY_FROM]
  # The next column, unless that was the item's eighth.
  lwa  r1, [r20, CS_RX]
  lwa  r2, [r20, CS_IT_RAY_STEP_X]
  add  r1, r1, r2
  swa  r1, [r20, CS_RX]
  lwa  r1, [r20, CS_RZ]
  lwa  r2, [r20, CS_IT_RAY_STEP_Z]
  add  r1, r1, r2
  swa  r1, [r20, CS_RZ]
  lwa  r1, [r20, CS_COL]
  add  r1, r1, 1
  swa  r1, [r20, CS_COL]
  and  r1, r1, 7
  bnz  gfx_item_column
  lwa  ra, [sp, 0]
  lwa  r20, [sp, 4]
  lwa  r21, [sp, 8]
  lwa  r22, [sp, 12]
  lwa  r23, [sp, 16]
  lwa  r24, [sp, 20]
  lwa  r25, [sp, 24]
  lwa  r26, [sp, 28]
  lwa  r27, [sp, 32]
  add  sp, sp, 36
  ret

# ---- a cell the lowest free row can see (simple_cell) ----
# The cell is solid from `gap` (or the ground) to its top. Going up from the
# lowest free row: rows whose ray is already below the top on entering hit
# the front wall, then rows that drop below it inside the cell hit the top
# face. Those rows leave the interval; if it empties, the next interval up
# takes its place and meets the same cell.
gfx_visible:
  swa  r24, [r20, CS_D_ENTRY]  # the drawing routines read these from the struct
  call gfx_run_entered
gfx_vis_interval:
  lwa  r1, [r23]
  and  r5, r1, 0xFF00          # the top's offset in the ray table
  mov  r7, r21
  cmp  r21, r22
  cmovge r7, r22               # d_exit
  lwa  r8, [r20, CS_YBOT]
  add  r8, r8, -1              # r: the row being tested
  lwa  r9, [r20, CS_YTOP]
  lwa  r10, [r20, CS_SPLIT]
  add  r11, r25, r5            # its distance to this top
  mov  r12, r8                 # the wall's first row
  mov  r14, r9
  cmp  r9, r10
  cmovl r14, r10               # descending rows stop at max(ytop, horizon)
  lwa  r13, [r20, CS_NEAR_SCAN]
  cmp  r24, r13
  bl   gfx_vis_near            # close: surfaces span many rows, so do not scan them
  cmp  r8, r10
  bl   gfx_vis_wall_asc
  lwa  r13, [r11]
  cmp  r13, r7
  bae  gfx_vis_resume          # this interval sees nothing of the cell
gfx_vis_wall_desc:
  cmp  r13, r24
  bae  gfx_vis_wall_end
  add  r8, r8, -1
  add  r11, r11, -4
  cmp  r8, r14
  bl   gfx_vis_wall_horizon
  lwa  r13, [r11]
  jmp  gfx_vis_wall_desc
gfx_vis_wall_horizon:          # the wall reached the horizon or the interval's top
  cmp  r8, r9
  bl   gfx_vis_wall_end
gfx_vis_wall_asc:              # ascending rows: under the top on entering
  cmp  r8, r9
  bl   gfx_vis_wall_end
  lwa  r13, [r11]
  cmp  r13, r24
  bbe  gfx_vis_wall_end
  add  r8, r8, -1
  add  r11, r11, -4
  jmp  gfx_vis_wall_asc
  jmp  gfx_vis_wall_end
gfx_vis_near:                  # the same rows, found with gfx_row_below
  cmp  r8, r10
  bl   gfx_vis_near_wall
  lwa  r13, [r11]
  cmp  r13, r7
  bae  gfx_vis_resume
gfx_vis_near_wall:
  lsr  r1, r5, GD_RAY_HEIGHT_SHIFT   # wall rows: every free row from row_below(top, d_entry) down
  mov  r2, r24
  call gfx_row_below
  lwa  r9, [r20, CS_YTOP]
  lwa  r10, [r20, CS_SPLIT]
  lwa  r12, [r20, CS_YBOT]
  add  r12, r12, -1
  cmp  r1, r9
  cmovl r1, r9
  add  r8, r1, -1              # the first row above the wall,
  cmp  r8, r12
  cmovg r8, r12                # or the lowest free row if the wall is not in view
  lwa  r1, [r23]
  and  r5, r1, 0xFF00
  sub  r3, r12, r8
  lsl  r3, r3, 2
  add  r11, r25, r5
  sub  r11, r11, r3            # that row's distance to the top
  mov  r7, r21
  cmp  r21, r22
  cmovge r7, r22
  mov  r14, r9
  cmp  r9, r10
  cmovl r14, r10
gfx_vis_wall_end:
  sub  r3, r12, r8             # wall rows
  bz   gfx_vis_top
  swa  r8, [r20, CS_CURSOR]
  swa  r11, [r20, CS_CURSOR_ENTRY]
  mov  r2, r12
  lwa  r6, [r20, CS_ENTERED]
  cmp  r6, r0
  bl   gfx_vis_inside
  lwa  r4, [r20, CS_CMAP]
  sub  r4, r23, r4
  asr  r4, r4, 2               # cell index
  lwa  r1, [r23]
  lsr  r5, r1, 24              # lo: the run's bottom
  and  r6, r1, 0xFF00
  lsr  r6, r6, GD_RAY_HEIGHT_SHIFT   # hi: its top
  mov  r1, r20
  call gfx_wall
  jmp  gfx_vis_wall_drawn
gfx_vis_inside:                # the eye is inside this column: nothing to see
  mov  r1, r20
  mov  r4, r0
  call gfx_fill
gfx_vis_wall_drawn:
  lwa  r8, [r20, CS_CURSOR]
  lwa  r11, [r20, CS_CURSOR_ENTRY]
  lwa  r9, [r20, CS_YTOP]
  lwa  r10, [r20, CS_SPLIT]
  mov  r14, r9
  cmp  r9, r10
  cmovl r14, r10
  mov  r7, r21
  cmp  r21, r22
  cmovge r7, r22
gfx_vis_top:
  mov  r12, r8                 # the top face's first row
  lwa  r13, [r20, CS_NEAR_SCAN]
  cmp  r24, r13
  bge  gfx_vis_top_scan
  cmp  r8, r14                 # close: top-face rows are the descending rows from
  bl   gfx_vis_top_end         # row_below(top, d_exit) down to the wall
  swa  r8, [r20, CS_CURSOR]
  lwa  r1, [r23]
  and  r1, r1, 0xFF00
  lsr  r1, r1, GD_RAY_HEIGHT_SHIFT
  mov  r2, r7
  call gfx_row_below
  lwa  r8, [r20, CS_CURSOR]
  mov  r12, r8
  lwa  r9, [r20, CS_YTOP]
  lwa  r10, [r20, CS_SPLIT]
  cmp  r1, r9
  cmovl r1, r9
  cmp  r1, r10
  cmovl r1, r10
  add  r1, r1, -1
  cmp  r1, r8
  cmovl r8, r1
  jmp  gfx_vis_top_end
gfx_vis_top_scan:              # descending rows that get below the top inside the cell
  cmp  r8, r14
  bl   gfx_vis_top_end
  lwa  r13, [r11]
  cmp  r13, r7
  bae  gfx_vis_top_end
  add  r8, r8, -1
  add  r11, r11, -4
  jmp  gfx_vis_top_scan
gfx_vis_top_end:
  sub  r3, r12, r8             # top-face rows
  bz   gfx_vis_store
  lwa  r6, [r20, CS_TEX_DIST]
  cmp  r24, r6
  bl   gfx_vis_top_near
  # Far: one fogged color, from the record's type and light bytes (the same
  # block and light c_flat reads from the block arrays).
  lwa  r1, [r23]
  lsr  r2, r1, 16
  and  r2, r2, 0xFF
  lsl  r2, r2, 2               # light * 4 + FACE_TOP
  add  r2, r2, r20
  lba  r2, [r2, CS_LIGHTMAP]   # shade row
  and  r4, r1, 0xFF
  lsl  r4, r4, 2
  add  r4, r4, r20
  lba  r4, [r4, CS_BLOCKS]     # tex_top
  lsl  r2, r2, 6
  add  r2, r2, r4
  lsl  r2, r2, 1
  lsl  r4, r24, 1
  lwa  r5, [r20, CS_DEPTH_SCALE]
  mulhu r4, r4, r5             # how far forward of the eye
  movi r5, GD_FOG_START
  sub  r4, r4, r5
  asr  r4, r4, GD_FOG_SHIFT
  cmp  r4, r0
  cmovl r4, r0
  add  r5, r0, GD_FOG_MAX
  cmp  r4, r5
  cmovg r4, r5
  lsl  r4, r4, GD_FOG_LEVEL_SHIFT
  add  r2, r2, r4
  lwa  r4, [r20, CS_FLAT]
  add  r2, r2, r4
  lda  r2, [r2]                # the color
  lwa  r4, [r20, CS_COL_OFF]
  lwa  r5, [r20, CS_FAN]
  add  r4, r4, r5
  lsl  r5, r12, 1
  add  r4, r4, r5
gfx_vis_top_far_row:
  sda  r2, [r4], -2
  add  r3, r3, -1
  bnz  gfx_vis_top_far_row
  jmp  gfx_vis_store
gfx_vis_top_near:
  swa  r8, [r20, CS_CURSOR]
  mov  r2, r12
  lwa  r4, [r20, CS_CMAP]
  sub  r4, r23, r4
  asr  r4, r4, 2
  lwa  r1, [r23]
  and  r5, r1, 0xFF00
  lsr  r5, r5, GD_RAY_HEIGHT_SHIFT   # the plane: this column's top
  add  r6, r0, 1
  mov  r1, r20
  call gfx_flat
  lwa  r8, [r20, CS_CURSOR]
gfx_vis_store:
  add  r8, r8, 1
  swa  r8, [r20, CS_YBOT]
  lwa  r9, [r20, CS_YTOP]
  cmp  r8, r9
  bg   gfx_vis_resume          # rows remain: march on
  lwa  r1, [r20, CS_IV_COUNT]  # the interval is used up: take the next one up
  cmp  r1, r0
  bz   gfx_run_done            # none: every row of the column is drawn
  add  r1, r1, -1
  swa  r1, [r20, CS_IV_COUNT]
  lsl  r1, r1, 2
  add  r1, r1, r20
  lwa  r2, [r1, CS_IV_TOP]
  swa  r2, [r20, CS_YTOP]
  lwa  r2, [r1, CS_IV_BOT]
  swa  r2, [r20, CS_YBOT]
  call gfx_run_row
  jmp  gfx_vis_interval
gfx_vis_resume:
  call gfx_run_row
  cmp  r1, r0
  bl   gfx_a_step
  jmp  gfx_d_step

# ---------------------------------------------------------------------------
# The general path: a cell whose lower runs the free rows can see
# (general_cell in render.c). Each run's meeting with the view column is
# reduced to four row numbers, found from the ray table; every free interval
# is then cut against them with integer compares.
# ---------------------------------------------------------------------------

# The first row of the band whose ray is below height h at distance d
# (row_below in render.c): estimated by projecting the point, then settled
# against the ray table, so it is exactly the row the table compares define
# whatever the estimate.
#
# The answer depends on h and d alone while the band stays the same, and the
# same question often comes twice running: where a cell's top face ends is
# where the next cell's wall begins, when the two are as high. So the last
# question and its answer are kept (CS_ASKED_*; render.c forgets them when
# the band changes).
# Inputs:  r1 = h, r2 = d (> 0), r20 = struct Col.
# Outputs: r1 = the row, row_lo..row_hi. Clobbers r3-r10.
gfx_row_below:
  lwa  r3, [r20, CS_ASKED_D]
  cmp  r3, r2
  bnz  gfx_row_below_new
  lwa  r3, [r20, CS_ASKED_H]
  cmp  r3, r1
  bnz  gfx_row_below_new
  lwa  r1, [r20, CS_ASKED_ROW]
  ret
gfx_row_below_new:
  swa  r1, [r20, CS_ASKED_H]
  swa  r2, [r20, CS_ASKED_D]
  lwa  r3, [r20, CS_CAM_Y]
  lsl  r4, r1, 16
  sub  r4, r4, r3
  asr  r4, r4, 7               # rise: the height above the eye, 1/512 blocks
  lsl  r5, r2, 1
  lwa  r6, [r20, CS_DEPTH_SCALE]
  mulhu r5, r5, r6
  lsr  r5, r5, 7               # depth: how far forward, 1/512 blocks
  lwa  r6, [r20, CS_COS_PITCH]
  lwa  r7, [r20, CS_SIN_PITCH]
  mul  r8, r5, r6
  mul  r9, r4, r7
  add  r8, r8, r9              # over = depth cos + rise sin
  lwa  r10, [r20, CS_ROW_LO]
  lwa  r9, [r20, CS_ROW_HI]
  cmp  r8, r0
  bg   gfx_row_below_project
  mov  r5, r9                  # beyond what the view's plane shows: below
  cmp  r7, r0                  # every row looking up, above every row
  cmovl r5, r10                # looking down
  jmp  gfx_row_below_clamp
gfx_row_below_project:
  mul  r4, r4, r6
  mul  r5, r5, r7
  sub  r4, r4, r5              # rise cos - depth sin
  add  r5, r0, GD_FOCAL
  div  r8, r8, r5
  add  r5, r0, 1
  cmp  r8, r0
  cmovz r8, r5
  div  r4, r4, r8              # pixels above the view's middle
  add  r5, r0, GD_VIEW_MID
  sub  r5, r5, r4
gfx_row_below_clamp:
  cmp  r5, r10
  cmovl r5, r10
  cmp  r5, r9
  cmovg r5, r9
  lwa  r6, [r20, CS_SPLIT]
  lwa  r7, [r20, CS_RAY]
  lsl  r8, r1, GD_RAY_HEIGHT_SHIFT
  add  r7, r7, r8
  lsl  r8, r5, 2
  add  r7, r7, r8              # r7 = the ray-table entry of row r at height h
gfx_row_below_up:              # while the row above is below h too, move up
  cmp  r5, r10
  ble  gfx_row_below_down
  lwa  r8, [r7, -4]
  add  r3, r5, -1
  cmp  r3, r6
  bl   gfx_row_below_up_asc
  cmp  r2, r8                  # a descending ray is below h when d > reach
  bbe  gfx_row_below_down
  jmp  gfx_row_below_up_take
gfx_row_below_up_asc:
  cmp  r2, r8                  # an ascending one when d < reach
  bae  gfx_row_below_down
gfx_row_below_up_take:
  mov  r5, r3
  add  r7, r7, -4
  jmp  gfx_row_below_up
gfx_row_below_down:            # while this row is not below h, move down
  cmp  r5, r9
  bge  gfx_row_below_done
  lwa  r8, [r7]
  cmp  r5, r6
  bl   gfx_row_below_down_asc
  cmp  r2, r8
  ba   gfx_row_below_done
  jmp  gfx_row_below_down_take
gfx_row_below_down_asc:
  cmp  r2, r8
  bb   gfx_row_below_done
gfx_row_below_down_take:
  add  r5, r5, 1
  add  r7, r7, 4
  jmp  gfx_row_below_down
gfx_row_below_done:
  mov  r1, r5
  swa  r5, [r20, CS_ASKED_ROW]
  ret

# The general path on the current cell: rebuild the free intervals, then
# resume the march (or finish the column). Reached only from gfx_run_general,
# with gfx_run's frame on the stack; it takes over r16-r27, and gfx_run_load
# restores the ray state from the struct afterwards. Its working state is in
# the struct, so this path stays off the stack's page as well:
#   CS_GEN_CURSOR row cursor, CS_GEN_WALL_TOP wall top, CS_GEN_RETURN the
#   interval routine's return address, CS_GEN_INDEX interval index,
#   CS_GEN_UNDER / _OVER / _A_IN / _B_IN four words each, one per run (see
#   run_under and friends in render.c), CS_GEN_NEW_TOP / _NEW_BOT 14 words
#   each: the rebuilt intervals, lowest first.
# Registers: r20 = struct Col, r21 = d_in, r22 = d_out, r23 = the column's
#   run list, r24 = run count, r25 = run index, then the number of rebuilt
#   intervals, r26 = split (the first descending row), r27 = cell index.
# Inputs:  r20 = struct Col holding the state on entering the cell,
#          r23 = its run list (not RUNS_OVERFLOW), r27 = its cell index.
gfx_general:
  mov  r24, r0                 # count the runs: pairs with a nonzero top
gfx_general_count:
  lsl  r3, r24, 1
  add  r3, r23, r3
  lba  r3, [r3, 1]
  cmp  r3, r0
  bz   gfx_general_counted
  add  r24, r24, 1
  add  r3, r24, -4             # RUNS_MAX
  bnz  gfx_general_count
gfx_general_counted:
  lwa  r21, [r20, CS_D_ENTRY]
  lwa  r3, [r20, CS_SIDE_X]
  lwa  r22, [r20, CS_SIDE_Z]
  cmp  r3, r22
  cmovl r22, r3                # d_out
  lwa  r26, [r20, CS_SPLIT]

  mov  r25, r0                 # a_in and b_in of every run
gfx_general_in:
  cmp  r25, r24
  bge  gfx_general_in_done
  lsl  r13, r25, 1
  add  r13, r23, r13           # the run's (bottom, top)
  lsl  r11, r25, 2
  add  r11, r11, r20
  lba  r1, [r13]
  cmp  r1, r0
  bnz  gfx_general_a_in
  lwa  r1, [r20, CS_ROW_HI]    # nothing passes under a run on the world's floor
  jmp  gfx_general_a_in_store
gfx_general_a_in:
  mov  r2, r21
  call gfx_row_below
gfx_general_a_in_store:
  swa  r1, [r11, CS_GEN_A_IN]
  lba  r1, [r13, 1]
  mov  r2, r21
  call gfx_row_below
  swa  r1, [r11, CS_GEN_B_IN]
  add  r25, r25, 1
  jmp  gfx_general_in
gfx_general_in_done:

  lwa  r12, [r20, CS_CAM_Y]
  lsr  r12, r12, 16            # the eye's block
  mov  r25, r0                 # under and over of every run
gfx_general_out:
  cmp  r25, r24
  bge  gfx_general_out_done
  lsl  r13, r25, 1
  add  r13, r23, r13
  lsl  r11, r25, 2
  add  r11, r11, r20
  lba  r1, [r13]               # a
  lwa  r3, [r20, CS_ROW_HI]
  cmp  r1, r0
  bz   gfx_general_under_store
  lwa  r3, [r11, CS_GEN_A_IN]  # at or below the eye: under on entering is enough
  cmp  r1, r12
  ble  gfx_general_under_store
  mov  r2, r22                 # above it: must still be under on leaving
  call gfx_row_below
  mov  r3, r1
gfx_general_under_store:
  swa  r3, [r11, CS_GEN_UNDER]
  lba  r1, [r13, 1]            # b
  lwa  r3, [r11, CS_GEN_B_IN]  # above the eye: over means over on entering
  cmp  r1, r12
  bg   gfx_general_over_store
  mov  r2, r22                 # else: still over on leaving,
  call gfx_row_below
  mov  r3, r1
  add  r4, r25, 1
  cmp  r4, r24
  bge  gfx_general_over_store
  lwa  r4, [r11, CS_GEN_A_IN + 4]   # or stopped by the run above: its a_in
  cmp  r4, r3
  cmovg r3, r4
gfx_general_over_store:
  swa  r3, [r11, CS_GEN_OVER]
  add  r25, r25, 1
  jmp  gfx_general_out
gfx_general_out_done:

  mov  r25, r0                 # rebuilt intervals so far
  lwa  r1, [r20, CS_YTOP]
  lwa  r2, [r20, CS_YBOT]
  call gfx_general_interval
  lwa  r3, [r20, CS_IV_COUNT]
gfx_general_stack:             # then the stacked intervals, lowest first
  add  r3, r3, -1
  bs   gfx_general_stack_done
  swa  r3, [r20, CS_GEN_INDEX]
  lsl  r3, r3, 2
  add  r3, r3, r20
  lwa  r1, [r3, CS_IV_TOP]
  lwa  r2, [r3, CS_IV_BOT]
  call gfx_general_interval
  lwa  r3, [r20, CS_GEN_INDEX]
  jmp  gfx_general_stack
gfx_general_stack_done:

  # Store the rebuilt list: the lowest interval in ytop/ybot, the others in
  # the stack with the next lowest last.
  cmp  r25, r0
  bnz  gfx_general_some
  lwa  r3, [r20, CS_YTOP]
  swa  r3, [r20, CS_YBOT]
  swa  r0, [r20, CS_IV_COUNT]
  jmp  gfx_general_exit
gfx_general_some:
  lwa  r3, [r20, CS_GEN_NEW_TOP]
  swa  r3, [r20, CS_YTOP]
  lwa  r3, [r20, CS_GEN_NEW_BOT]
  swa  r3, [r20, CS_YBOT]
  add  r4, r25, -1
  swa  r4, [r20, CS_IV_COUNT]
  add  r5, r20, CS_GEN_NEW_TOP + 4   # &new_top[1]
  lsl  r6, r4, 2
  add  r6, r6, r20             # the stack slot after the last one used
gfx_general_copy:
  cmp  r4, r0
  bz   gfx_general_exit
  add  r6, r6, -4
  lwa  r3, [r5]
  swa  r3, [r6, CS_IV_TOP]
  lwa  r3, [r5, 56]            # new_bot is 14 words after new_top
  swa  r3, [r6, CS_IV_BOT]
  add  r5, r5, 4
  add  r4, r4, -1
  jmp  gfx_general_copy
gfx_general_exit:
  lwa  r3, [r20, CS_YBOT]
  lwa  r4, [r20, CS_YTOP]
  cmp  r3, r4
  ble  gfx_run_done            # every row of the column is drawn
  add  r15, r0, 1              # march on from this cell
  jmp  gfx_run_load

# Meet one free interval with every run of the cell, lowest run first
# (general_interval in render.c). Rows under a run stay free, rows into it
# are drawn, rows over it go on to the next run.
# Inputs:  r1 = yt, r2 = yb: the interval's rows [yt, yb); gfx_general's
#          registers and frame.
# Outputs: r25 advanced past the intervals that stay free.
#          Clobbers r1-r19 (r16 = yt, r17 = lo, r18 = run, r19 = hit_top).
gfx_general_interval:
  swa  ra, [r20, CS_GEN_RETURN]
  mov  r16, r1
  mov  r17, r2                 # rows [yt, lo) are not classified yet
  mov  r18, r0
gfx_gi_run:
  cmp  r18, r24
  bge  gfx_gi_end
  cmp  r17, r16
  ble  gfx_gi_end
  lsl  r11, r18, 2
  add  r11, r11, r20
  lwa  r3, [r11, CS_GEN_OVER]  # over
  cmp  r3, r17
  bge  gfx_gi_next             # every row clears this run
  lwa  r4, [r11, CS_GEN_UNDER] # under
  cmp  r4, r16
  ble  gfx_gi_end              # every row is under it, and under the runs above
  mov  r5, r17
  cmp  r4, r17
  cmovl r5, r4                 # hit_bot = min(under, lo)
  mov  r19, r16
  cmp  r3, r16
  cmovg r19, r3                # hit_top = max(over, yt)
  cmp  r5, r17                 # rows [hit_bot, lo) pass under: they stay free
  bge  gfx_gi_kept
  add  r6, r25, -13
  bs   gfx_gi_keep
  add  r6, r0, 1               # the list is full: give the sliver up, and say so
  swa  r6, [r20, CS_DROPPED]
  jmp  gfx_gi_kept
gfx_gi_keep:
  lsl  r6, r25, 2
  add  r6, r6, r20
  swa  r5, [r6, CS_GEN_NEW_TOP]
  swa  r17, [r6, CS_GEN_NEW_BOT]
  add  r25, r25, 1
gfx_gi_kept:
  mov  r17, r5                 # lo = hit_bot, if nothing hits
  cmp  r19, r5
  bge  gfx_gi_next             # the run is thinner than a row here
  swa  r5, [r20, CS_GEN_CURSOR]    # row cursor: rows [hit_top, cursor) remain
  lwa  r6, [r11, CS_GEN_A_IN]  # a_in: bottom-face rows are [max(a_in, hit_top), min(hit_bot, horizon))
  mov  r7, r19
  cmp  r6, r19
  cmovg r7, r6
  mov  r8, r5
  cmp  r26, r5
  cmovl r8, r26
  cmp  r7, r8
  bge  gfx_gi_wall
  swa  r7, [r20, CS_GEN_CURSOR]
  add  r2, r8, -1
  sub  r3, r8, r7
  mov  r4, r27
  lsl  r9, r18, 1
  add  r9, r23, r9
  lba  r5, [r9]                # the run's bottom
  mov  r6, r0
  mov  r1, r20
  call gfx_flat
gfx_gi_wall:
  lsl  r11, r18, 2
  add  r11, r11, r20
  lwa  r5, [r20, CS_GEN_CURSOR]
  lwa  r6, [r11, CS_GEN_B_IN]  # b_in: wall rows are [max(min(b_in, cursor), hit_top), cursor)
  mov  r7, r5
  cmp  r6, r5
  cmovl r7, r6
  cmp  r7, r19
  cmovl r7, r19
  swa  r7, [r20, CS_GEN_WALL_TOP]
  cmp  r7, r5
  bge  gfx_gi_top
  add  r2, r5, -1
  sub  r3, r5, r7
  lwa  r6, [r20, CS_ENTERED]
  cmp  r6, r0
  bl   gfx_gi_inside
  mov  r4, r27
  lsl  r9, r18, 1
  add  r9, r23, r9
  lba  r5, [r9]
  lba  r6, [r9, 1]
  mov  r1, r20
  call gfx_wall
  jmp  gfx_gi_top
gfx_gi_inside:                 # the eye is inside this run
  mov  r4, r0
  mov  r1, r20
  call gfx_fill
gfx_gi_top:
  lwa  r7, [r20, CS_GEN_WALL_TOP]  # top-face rows are [hit_top, wall top)
  cmp  r19, r7
  bge  gfx_gi_drawn
  add  r2, r7, -1
  sub  r3, r7, r19
  mov  r4, r27
  lsl  r9, r18, 1
  add  r9, r23, r9
  lba  r5, [r9, 1]             # the run's top
  add  r6, r0, 1
  mov  r1, r20
  call gfx_flat
gfx_gi_drawn:
  mov  r17, r19                # lo = hit_top
gfx_gi_next:
  add  r18, r18, 1
  jmp  gfx_gi_run
gfx_gi_end:
  cmp  r16, r17                # rows [yt, lo) met nothing: they stay free
  bge  gfx_gi_done
  add  r6, r25, -13
  bs   gfx_gi_keep_last
  add  r6, r0, 1               # no room for them either
  swa  r6, [r20, CS_DROPPED]
  jmp  gfx_gi_done
gfx_gi_keep_last:
  lsl  r6, r25, 2
  add  r6, r6, r20
  swa  r16, [r6, CS_GEN_NEW_TOP]
  swa  r17, [r6, CS_GEN_NEW_BOT]
  add  r25, r25, 1
gfx_gi_done:
  lwa  ra, [r20, CS_GEN_RETURN]
  ret

# dst[i] = src[i] + add[i] for `words` 32-bit words (tables.c builds each
# height of the ray table from its neighbor this way).
# Inputs:  r1 = dst, r2 = src, r3 = add, r4 = word count (> 0).
# Outputs: none. Clobbers r1-r8.
  .global add_words
add_words:
  and  r5, r4, 1
  bz   add_words_pair
  lwa  r5, [r2], 4             # an odd count: one word first
  lwa  r6, [r3], 4
  add  r5, r5, r6
  swa  r5, [r1], 4
  add  r4, r4, -1
  bz   add_words_done
add_words_pair:
  lwa  r5, [r2], 4
  lwa  r6, [r3], 4
  lwa  r7, [r2], 4
  lwa  r8, [r3], 4
  add  r5, r5, r6
  add  r7, r7, r8
  swa  r5, [r1], 4
  swa  r7, [r1], 4
  add  r4, r4, -2
  bnz  add_words_pair
add_words_done:
  ret

# Set `words` 32-bit words to `value`.
# Inputs:  r1 = dst, r2 = value, r3 = word count (> 0).
# Outputs: none. Clobbers r1, r3, r4.
  .global fill_words
fill_words:
  and  r4, r3, 3
  bz   fill_words_four
fill_words_one:                # the count's remainder mod 4 first
  swa  r2, [r1], 4
  add  r3, r3, -1
  add  r4, r4, -1
  bnz  fill_words_one
  cmp  r3, r0
  bz   fill_words_done
fill_words_four:
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  add  r3, r3, -4
  bnz  fill_words_four
fill_words_done:
  ret

# Darken `count` words of pixels: each becomes ((word >> shift) & mask) + add
# (ui.c dims the picture under the interface's panels with this; a word
# is two pixels, and the mask keeps each one's shifted channels apart).
# Inputs:  r1 = words, r2 = count (> 0), r3 = shift, r4 = mask, r5 = add.
# Outputs: none. Clobbers r1, r2, r6.
  .global dim_words
dim_words:
  lwa  r6, [r1]
  lsr  r6, r6, r3
  and  r6, r6, r4
  add  r6, r6, r5
  swa  r6, [r1], 4
  add  r2, r2, -1
  bnz  dim_words
  ret

# Set runs of pixels: the recorded form of a display list (ui.c).
# Inputs:  r1 = the buffer, r2 = the runs, two words each: the first pixel's
#          byte offset in the buffer, then length in pixels (> 0) << 16 | the
#          pixel value; r3 = how many runs (> 0).
# Outputs: none. Clobbers r1-r6.
  .global gfx_spans
gfx_spans:
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  add  r4, r4, r1
  lsr  r6, r5, 16
gfx_spans_pixel:
  sda  r5, [r4], 2             # the low half of the word is the pixel
  add  r6, r6, -1
  bnz  gfx_spans_pixel
  add  r3, r3, -1
  bnz  gfx_spans
  ret

# Copy `words` 32-bit words between word-aligned buffers.
# Inputs:  r1 = destination, r2 = source, r3 = word count (> 0).
# Outputs: none. Clobbers r1-r7.
  .global copy_words
copy_words:
  and  r4, r3, 3
  bz   copy_words_four
copy_words_one:                # the count's remainder mod 4 first
  lwa  r5, [r2], 4
  swa  r5, [r1], 4
  add  r3, r3, -1
  add  r4, r4, -1
  bnz  copy_words_one
  cmp  r3, r0
  bz   copy_words_done
copy_words_four:
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  add  r3, r3, -4
  bnz  copy_words_four
copy_words_done:
  ret
