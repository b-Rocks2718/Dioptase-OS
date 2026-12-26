# Small loops of the renderer, for Dioptase. tools/host/span_ref.c has the same
# loops in C with the same results, for the development machine; the guest test
# cleave_guest compares the two.
#
# All are leaf routines called from C and from walk.s: arguments in r1..r6,
# r1..r19 are free to use, r20 and up are saved. They run in user mode and touch
# only the memory their arguments point to.

  .text
  .align 4
  .global span_copy
# Inputs: r1 unsigned short* dst, r2 unsigned short* src, r3 n > 0.
span_copy:
  add  r3, r3, -8
  bs   copy_tail
copy_loop:
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  add  r3, r3, -8
  bns  copy_loop
copy_tail:
  add  r3, r3, 8
  bz   copy_done
copy_one:
  lda  r4, [r2], 2
  sda  r4, [r1], 2
  add  r3, r3, -1
  bnz  copy_one
copy_done:
  ret

  .align 4
  .global copy_rows
# Inputs: r1 word-aligned destination, r2 source, r3 number of 64 byte blocks.
copy_rows:
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  add  r3, r3, -1
  bnz  copy_rows
  ret

  .align 4
  .global span_fill
# Inputs: r1 unsigned short* dst, r2 n, r3 color.
span_fill:
  add  r2, r2, -4
  bs   fill_tail
fill_loop:
  sda  r3, [r1], 2
  sda  r3, [r1], 2
  sda  r3, [r1], 2
  sda  r3, [r1], 2
  add  r2, r2, -4
  bns  fill_loop
fill_tail:
  add  r2, r2, 4
  bz   fill_done
fill_one:
  sda  r3, [r1], 2
  add  r2, r2, -1
  bnz  fill_one
fill_done:
  ret

  .align 4
  .global span_add
# Inputs: r1 unsigned short* dst, r2 n (at least 1), r3 color.
# Red and blue are added together, green apart, so that a carry out of each
# channel lands in a free bit; a carry c becomes c - c / 16, which fills the
# channel below it. A word holds two pixels.
# r4 r5            the color, twice: red and blue, and green
# r10 r11 r12 r13  masks for red and blue, their carries, green, its carry
span_add:
  movi r10, 0x0F0F0F0F
  movi r11, 0x10101010
  movi r12, 0x00F000F0
  movi r13, 0x01000100
  and  r4, r3, r10
  lsl  r5, r4, 16
  or   r4, r4, r5
  and  r5, r3, r12
  lsl  r6, r5, 16
  or   r5, r5, r6
  and  r6, r1, 2
  bnz  add_one                       # a pixel on its own first
add_words:
  add  r2, r2, -2
  bs   add_last
add_loop:
  lwa  r6, [r1]
  and  r7, r6, r10
  and  r8, r6, r12
  add  r7, r7, r4
  add  r8, r8, r5
  and  r9, r7, r11
  and  r3, r8, r13
  or   r9, r9, r3
  lsr  r3, r9, 4
  sub  r9, r9, r3
  and  r7, r7, r10
  and  r8, r8, r12
  or   r7, r7, r8
  or   r7, r7, r9
  swa  r7, [r1], 4
  add  r2, r2, -2
  bns  add_loop
add_last:
  add  r2, r2, 2
  bnz  add_one
  ret
add_one:
  lda  r6, [r1]
  and  r7, r6, r10
  and  r8, r6, r12
  add  r7, r7, r4
  add  r8, r8, r5
  and  r9, r7, r11
  and  r3, r8, r13
  or   r9, r9, r3
  lsr  r3, r9, 4
  sub  r9, r9, r3
  and  r7, r7, r10
  and  r8, r8, r12
  or   r7, r7, r8
  or   r7, r7, r9
  sda  r7, [r1], 2
  add  r2, r2, -1
  bnz  add_words
  ret

  .align 4
  .global span_add_row
# Inputs: r1 unsigned short* dst, r2 n (at least 1), r3 unsigned short* src.
# As span_add, by words if source and destination allow it.
span_add_row:
  movi r10, 0x0F0F0F0F
  movi r11, 0x10101010
  movi r12, 0x00F000F0
  movi r13, 0x01000100
  xor  r4, r1, r3
  and  r4, r4, 2
  setz r15                           # whether they are placed alike in words
  and  r4, r1, 2
  bnz  addrow_one
addrow_words:
  cmp  r15, r0
  bz   addrow_one
  add  r2, r2, -2
  bs   addrow_last
addrow_loop:
  lwa  r4, [r3], 4
  lwa  r6, [r1]
  and  r5, r4, r12
  and  r4, r4, r10
  and  r7, r6, r10
  and  r8, r6, r12
  add  r7, r7, r4
  add  r8, r8, r5
  and  r9, r7, r11
  and  r14, r8, r13
  or   r9, r9, r14
  lsr  r14, r9, 4
  sub  r9, r9, r14
  and  r7, r7, r10
  and  r8, r8, r12
  or   r7, r7, r8
  or   r7, r7, r9
  swa  r7, [r1], 4
  add  r2, r2, -2
  bns  addrow_loop
addrow_last:
  add  r2, r2, 2
  bnz  addrow_one
  ret
addrow_one:
  lda  r4, [r3], 2
  lda  r6, [r1]
  and  r5, r4, r12
  and  r4, r4, r10
  and  r7, r6, r10
  and  r8, r6, r12
  add  r7, r7, r4
  add  r8, r8, r5
  and  r9, r7, r11
  and  r14, r8, r13
  or   r9, r9, r14
  lsr  r14, r9, 4
  sub  r9, r9, r14
  and  r7, r7, r10
  and  r8, r8, r12
  or   r7, r7, r8
  or   r7, r7, r9
  sda  r7, [r1], 2
  add  r2, r2, -1
  bnz  addrow_words
  ret

  .align 4
  .global span_dark
# Inputs: r1 unsigned short* dst, r2 n (at least 1).
span_dark:
  movi r5, 0x333
dark_loop:
  lda  r3, [r1]
  lsr  r4, r3, 2
  and  r4, r4, r5
  sub  r3, r3, r4
  sda  r3, [r1], 2
  add  r2, r2, -1
  bnz  dark_loop
  ret

  .align 4
  .global span_dim
# Inputs: r1 unsigned short* dst (word aligned), r2 n (even, at least 2).
span_dim:
  movi r5, 0x07770777
  lsr  r2, r2, 1
dim_loop:
  lwa  r3, [r1]
  lsr  r3, r3, 1
  and  r3, r3, r5
  swa  r3, [r1], 4
  add  r2, r2, -1
  bnz  dim_loop
  ret

  .align 4
  .global span_veil
# Inputs: r1 unsigned short* dst, r2 n (at least 1), r3 k, 1..16.
# Every channel c becomes c * k / 16. Only every other one is multiplied at a
# time, which leaves its product room; a word holds two pixels.
# r10  the lower four bits of every byte;  r11 the upper ones
span_veil:
  movi r10, 0x0F0F0F0F
  movi r11, 0xF0F0F0F0
  and  r4, r1, 2
  bnz  veil_one                      # a pixel on its own first
veil_words:
  add  r2, r2, -2
  bs   veil_last
veil_loop:
  lwa  r4, [r1]
  lsr  r5, r4, 4
  and  r4, r4, r10
  and  r5, r5, r10
  mul  r4, r4, r3
  mul  r5, r5, r3
  lsr  r4, r4, 4
  and  r4, r4, r10
  and  r5, r5, r11
  or   r4, r4, r5
  swa  r4, [r1], 4
  add  r2, r2, -2
  bns  veil_loop
veil_last:
  add  r2, r2, 2
  bnz  veil_one
  ret
veil_one:
  lda  r4, [r1]
  lsr  r5, r4, 4
  and  r4, r4, r10
  and  r5, r5, r10
  mul  r4, r4, r3
  mul  r5, r5, r3
  lsr  r4, r4, 4
  and  r4, r4, r10
  and  r5, r5, r11
  or   r4, r4, r5
  sda  r4, [r1], 2
  add  r2, r2, -1
  bnz  veil_words
  ret

  .align 4
  .global span_glaze
# Inputs: r1 unsigned short* dst, r2 n (at least 1), r3 phase, 0..63.
#
# A channel c becomes c - (c >= 8) + (15 - c) / 4, of which the last part only
# counts as far as a mask lets it: more inside the two streaks that every 64
# pixels hold. Pixels are done in runs of one mask, two at a time.
# r5 end of the run in the pattern;  r6 pixels in it
# r10 r11 lowest bit of every channel, all bits;  r12 the mask
span_glaze:
  movi r10, 0x01110111
  movi r11, 0x0FFF0FFF
glaze_run:
  movi r12, 0x03320332
  movi r5, 9
  cmp  r3, r5
  bb   glaze_length
  movi r12, 0x01100110
  movi r5, 44
  cmp  r3, r5
  bb   glaze_length
  movi r12, 0x03320332
  movi r5, 47
  cmp  r3, r5
  bb   glaze_length
  movi r12, 0x01100110
  movi r5, 64
glaze_length:
  sub  r6, r5, r3
  cmp  r6, r2
  cmovg r6, r2
  add  r3, r3, r6
  and  r3, r3, 63
  sub  r2, r2, r6
  # A pixel on its own first, if the run begins in the middle of a word.
  and  r7, r1, 2
  bz   glaze_words
  lda  r4, [r1]
  lsr  r7, r4, 3
  and  r7, r7, r10
  sub  r8, r11, r4
  lsr  r8, r8, 2
  and  r8, r8, r12
  sub  r4, r4, r7
  add  r4, r4, r8
  sda  r4, [r1], 2
  add  r6, r6, -1
glaze_words:
  add  r6, r6, -4
  bs   glaze_rest
glaze_loop:
  lwa  r4, [r1]
  lsr  r7, r4, 3
  and  r7, r7, r10
  sub  r8, r11, r4
  lsr  r8, r8, 2
  and  r8, r8, r12
  sub  r4, r4, r7
  add  r4, r4, r8
  swa  r4, [r1], 4
  lwa  r4, [r1]
  lsr  r7, r4, 3
  and  r7, r7, r10
  sub  r8, r11, r4
  lsr  r8, r8, 2
  and  r8, r8, r12
  sub  r4, r4, r7
  add  r4, r4, r8
  swa  r4, [r1], 4
  add  r6, r6, -4
  bns  glaze_loop
glaze_rest:
  add  r6, r6, 4
  bz   glaze_next
glaze_one:
  lda  r4, [r1]
  lsr  r7, r4, 3
  and  r7, r7, r10
  sub  r8, r11, r4
  lsr  r8, r8, 2
  and  r8, r8, r12
  sub  r4, r4, r7
  add  r4, r4, r8
  sda  r4, [r1], 2
  add  r6, r6, -1
  bnz  glaze_one
glaze_next:
  cmp  r2, r0
  bnz  glaze_run
  ret

  .align 4
  .global span_mix
# Inputs: r1 unsigned* out, r2 unsigned* a, r3 unsigned* b, r4 wa, r5 wb,
#         r6 n (even).  out[i] = (a[i] * wa + b[i] * wb) << 4.
span_mix:
  lwa  r7, [r2], 4
  lwa  r8, [r3], 4
  mul  r7, r7, r4
  mul  r8, r8, r5
  add  r7, r7, r8
  lsl  r7, r7, 4
  swa  r7, [r1], 4
  lwa  r7, [r2], 4
  lwa  r8, [r3], 4
  mul  r7, r7, r4
  mul  r8, r8, r5
  add  r7, r7, r8
  lsl  r7, r7, 4
  swa  r7, [r1], 4
  add  r6, r6, -2
  bnz  span_mix
  ret

  .align 4
  .global span_lit
# Inputs: r1 unsigned short* dst, r2 unsigned* src, r3 unsigned* light, r4 runs.
#
# The two words of light, red << 24 | blue << 8 and green << 24, are each one
# number to add to and halve: fractions of a channel stay within its 16 bits
# because the corners are multiples of 16 there. The light is stepped every
# second texel.
# r5 r6      light;  r7 r8 its change per two texels;  r9 pairs left
# r10 r11 r12 light as 0..255 for red, blue, green
# Per texel, with its two words blue << 16 | red and noise << 20 | green: the
# products also hold garbage from the other half of the word, above the four
# bits of the result, which the masks drop.
span_lit:
  lwa  r5, [r3], 4
  lwa  r6, [r3], 4
  lwa  r7, [r3, 0]
  lwa  r8, [r3, 4]
  sub  r7, r7, r5
  sub  r8, r8, r6
  asr  r7, r7, 2
  asr  r8, r8, 2
  asr  r9, r7, 1
  add  r5, r5, r9
  asr  r9, r8, 1
  add  r6, r6, r9
  movi r9, 4
lit_pair:
  lsr  r10, r5, 24
  lsr  r11, r5, 8
  and  r11, r11, 255
  lsr  r12, r6, 24
  add  r5, r5, r7
  add  r6, r6, r8

  lwa  r13, [r2], 4
  lwa  r14, [r2], 4
  mul  r15, r13, r10
  lsr  r13, r13, 16
  mul  r13, r13, r11
  lsr  r16, r14, 16
  mul  r14, r14, r12
  add  r15, r15, r16
  add  r13, r13, r16
  add  r14, r14, r16
  lsr  r15, r15, 12
  and  r15, r15, 15
  lsr  r14, r14, 8
  and  r14, r14, 0xF0
  lsr  r13, r13, 12
  lsl  r13, r13, 8
  or   r15, r15, r14
  or   r15, r15, r13
  sda  r15, [r1], 2

  lwa  r13, [r2], 4
  lwa  r14, [r2], 4
  mul  r15, r13, r10
  lsr  r13, r13, 16
  mul  r13, r13, r11
  lsr  r16, r14, 16
  mul  r14, r14, r12
  add  r15, r15, r16
  add  r13, r13, r16
  add  r14, r14, r16
  lsr  r15, r15, 12
  and  r15, r15, 15
  lsr  r14, r14, 8
  and  r14, r14, 0xF0
  lsr  r13, r13, 12
  lsl  r13, r13, 8
  or   r15, r15, r14
  or   r15, r15, r13
  sda  r15, [r1], 2

  add  r9, r9, -1
  bnz  lit_pair
  add  r4, r4, -1
  bnz  span_lit
  ret

  .align 4
  .global span_half
# Inputs: r1 unsigned short* dst, r2 unsigned short* row0, r3 unsigned short*
#         row1, r4 n (even), r5 odd.  row0 and row1 are word-aligned.
#
# A word holds two texels, so red and blue of both rows add up in bytes, and
# the halves of the sum add up to the four texels. The dither of 0..3 quarter
# steps is 0 2 0 2 .. on even rows and 3 1 3 1 .. on odd ones.
# r6 r7 masks;  r8 r9 dither for red and blue, of the two texels of a round;
# r10 r11 the same for green
span_half:
  movi r6, 0x0F0F0F0F
  movi r7, 0x0F0F
  mov  r8, r0
  movi r9, 0x202
  mov  r10, r0
  movi r11, 2
  cmp  r5, r0
  bz   half_loop
  movi r8, 0x303
  movi r9, 0x101
  movi r10, 3
  movi r11, 1
half_loop:
  lwa  r12, [r2], 4
  lwa  r13, [r3], 4
  and  r14, r12, r6
  and  r15, r13, r6
  add  r14, r14, r15
  lsr  r12, r12, 4
  and  r12, r12, r6
  lsr  r13, r13, 4
  and  r13, r13, r6
  add  r12, r12, r13
  lsr  r15, r14, 16
  add  r14, r14, r15
  lsr  r15, r12, 16
  add  r12, r12, r15
  add  r14, r14, r8
  add  r12, r12, r10
  lsr  r14, r14, 2
  and  r14, r14, r7
  lsl  r12, r12, 2
  and  r12, r12, 0xF0
  or   r14, r14, r12
  sda  r14, [r1], 2

  lwa  r12, [r2], 4
  lwa  r13, [r3], 4
  and  r14, r12, r6
  and  r15, r13, r6
  add  r14, r14, r15
  lsr  r12, r12, 4
  and  r12, r12, r6
  lsr  r13, r13, 4
  and  r13, r13, r6
  add  r12, r12, r13
  lsr  r15, r14, 16
  add  r14, r14, r15
  lsr  r15, r12, 16
  add  r12, r12, r15
  add  r14, r14, r9
  add  r12, r12, r11
  lsr  r14, r14, 2
  and  r14, r14, r7
  lsl  r12, r12, 2
  and  r12, r12, 0xF0
  or   r14, r14, r12
  sda  r14, [r1], 2

  add  r4, r4, -2
  bnz  half_loop
  ret

  .align 4
  .global span_column
# Inputs: r1 unsigned short* dst, r2 unsigned short* src, r3 n (multiple of 4).
# Reads down a column of the atlas, 1024 bytes from row to row.
span_column:
  movi r5, 1024
column_loop:
  lda  r4, [r2]
  add  r2, r2, r5
  sda  r4, [r1], 2
  lda  r4, [r2]
  add  r2, r2, r5
  sda  r4, [r1], 2
  lda  r4, [r2]
  add  r2, r2, r5
  sda  r4, [r1], 2
  lda  r4, [r2]
  add  r2, r2, r5
  sda  r4, [r1], 2
  add  r3, r3, -4
  bnz  column_loop
  ret

  .align 4
  .global list_add
# Inputs: r1 unsigned short** at, r2 n > 0, r3 entry, r4 unsigned short* full.
# The places of a list are 472 bytes apart: SCR_H of them side by side.
list_add:
  lwa  r5, [r1]
  cmp  r5, r4
  bae  list_full
  sda  r3, [r5], 472
  swa  r5, [r1], 4
  add  r2, r2, -1
  bnz  list_add
  ret
list_full:
  add  r1, r1, 4
  add  r2, r2, -1
  bnz  list_add
  ret
