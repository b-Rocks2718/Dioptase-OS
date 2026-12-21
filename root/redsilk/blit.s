# User-mode leaves. Per docs/abi.md, only caller-saved r1-r17 and flags
# change. No stack frame, TLS, trap or synchronization with another writer.
.text
.align 4
.global ink_rows
# Copy complete rows of 320 pixels, two 0BGR pixels per word. Both pointers
# must be 4-byte aligned. r1 = destination, r2 = source, r3 = positive row
# count, r4 = extra source bytes to skip at the end of each row. The only
# MMIO destination is get_pixel_fb() at 0x7fc0000..0x7fe4fff, and the
# foreground game submits at most 236 rows. Stores replace pixels, with no
# implied vblank latch. The camera reads only ordinary mapped artwork.
ink_rows:
  add r5, r0, 20
ink_rows_eight:
  lwa r6, [r2], 4
  lwa r7, [r2], 4
  lwa r8, [r2], 4
  lwa r9, [r2], 4
  lwa r10, [r2], 4
  lwa r11, [r2], 4
  lwa r12, [r2], 4
  lwa r13, [r2], 4
  swa r6, [r1], 4
  swa r7, [r1], 4
  swa r8, [r1], 4
  swa r9, [r1], 4
  swa r10, [r1], 4
  swa r11, [r1], 4
  swa r12, [r1], 4
  swa r13, [r1], 4
  add r5, r5, -1
  bnz ink_rows_eight
  add r2, r2, r4
  add r3, r3, -1
  bnz ink_rows
  ret

.global reflect_row
# Reflect 320 pixels entirely in private RAM. Word-aligned r1 and r2 point
# into separate rows, r3 carries two identical 0BGR tints, each channel <= 8.
# Clear each channel's low bit before shifting so paired pixels cannot bleed.
reflect_row:
  movi r4, 0x0eee0eee
  add r5, r0, 40
reflect_four:
  lwa r6, [r2], 4
  lwa r7, [r2], 4
  lwa r8, [r2], 4
  lwa r9, [r2], 4
  and r6, r6, r4
  and r7, r7, r4
  and r8, r8, r4
  and r9, r9, r4
  lsr r6, r6, 1
  lsr r7, r7, 1
  lsr r8, r8, 1
  lsr r9, r9, 1
  add r6, r6, r3
  add r7, r7, r3
  add r8, r8, r3
  add r9, r9, r3
  swa r6, [r1], 4
  swa r7, [r1], 4
  swa r8, [r1], 4
  swa r9, [r1], 4
  add r5, r5, -1
  bnz reflect_four
  ret

.global ink_box
# Fill a clipped private rectangle. r1 is the first halfword, r2 the positive
# width in pixels, r3 the positive row count and r4 a zero-extended ink.
# Peel a single left pixel if needed to keep every paired store word-aligned.
ink_box:
  lsl r5, r4, 16
  or r4, r5, r4
ink_box_row:
  mov r5, r1
  mov r6, r2
  and r7, r5, 2
  bz ink_box_aligned
  sda r4, [r5], 2
  add r6, r6, -1
ink_box_aligned:
  lsr r7, r6, 4
  bz ink_box_tail
ink_box_sixteen:
  swa r4, [r5], 4
  swa r4, [r5], 4
  swa r4, [r5], 4
  swa r4, [r5], 4
  swa r4, [r5], 4
  swa r4, [r5], 4
  swa r4, [r5], 4
  swa r4, [r5], 4
  add r7, r7, -1
  bnz ink_box_sixteen
ink_box_tail:
  and r6, r6, 15
  bz ink_box_next
ink_box_pixel:
  sda r4, [r5], 2
  add r6, r6, -1
  bnz ink_box_pixel
ink_box_next:
  add r1, r1, 640
  add r3, r3, -1
  bnz ink_box_row
  ret

.global ink_runs
# Paint opaque spans in the private frame. Inputs r1 base, r2 first span,
# r3 past last span, r4 palette, r5 screen x at cel column zero, r6 screen
# y at row zero, r7 orientation (+1/-1), r8 optional nonzero tint. The
# caller bounds the run range. The low three bytes are x, y, length and
# the high byte indexes one of 256 0BGR inks. No data from a span is used
# as a destination address until both axes have been clipped. Clobbers
# caller-saved r2, r9-r17, flags. No stack or TLS. Reference in video.c.
ink_runs:
  add r15, r0, 320
  add r16, r0, 236
ink_runs_next:
  cmp r2, r3
  bae ink_runs_end
  lwa r9, [r2], 4
  lsr r10, r9, 8
  and r10, r10, 255
  add r10, r10, r6
  cmp r10, r16
  bae ink_runs_next
  and r11, r9, 255
  lsr r12, r9, 16
  and r12, r12, 255
  mul r11, r11, r7
  add r11, r11, r5
  cmp r7, r0
  bg ink_runs_clip
  sub r11, r11, r12
  add r11, r11, 1
ink_runs_clip:
  add r13, r11, r12
  cmp r13, r15
  cmovg r13, r15
  cmp r11, r0
  cmovl r11, r0
  sub r12, r13, r11
  ble ink_runs_next
  mul r10, r10, 320
  add r10, r10, r11
  lsl r10, r10, 1
  add r10, r10, r1
  lsr r14, r9, 24
  lsl r14, r14, 1
  add r14, r14, r4
  lda r17, [r14]
  cmp r8, r0
  cmovnz r17, r8
ink_runs_span:
  sda r17, [r10], 2
  add r12, r12, -1
  bnz ink_runs_span
  jmp ink_runs_next
ink_runs_end:
  ret
