# Inner loops of FIREDAMP, for Dioptase. Written by tools/loops.py: change it
# there. tools/host/loops_host.c has the same loops in C with the same results,
# for the development machine; the guest test firedamp_guest compares the two.
#
# All are leaf routines called from C in user mode: arguments in r1..r8, r1..r19
# are free to use, r20..r27 are saved. They touch only the memory their
# arguments point to. Layouts of the structs are in loops.h.

  .text

  .align 4
  .global copy_picture
# Inputs: r1 screen, r2 first pixel of the picture, r3 rows
copy_picture:
  movi r4, 5                # times 128 bytes
copy_line:
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  add  r4, r4, -1
  bnz  copy_line
  movi r4, 5
  add  r2, r2, 128          # to the next row, PICTURE_W - 320 pixels on
  add  r3, r3, -1
  bnz  copy_line
  ret

  .align 4
  .global clear_words
# Inputs: r1 words, r2 how many, a multiple of 8
clear_words:
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  add  r2, r2, -8
  bnz  clear_words
  ret

  .align 4
  .global copy_words
# Inputs: r1 to, r2 from, r3 how many words, a multiple of 8
copy_words:
  lwa  r8, [r2], 4
  lwa  r9, [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  lwa  r12, [r2], 4
  lwa  r13, [r2], 4
  lwa  r14, [r2], 4
  lwa  r15, [r2], 4
  swa  r8, [r1], 4
  swa  r9, [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  swa  r12, [r1], 4
  swa  r13, [r1], 4
  swa  r14, [r1], 4
  swa  r15, [r1], 4
  add  r3, r3, -8
  bnz  copy_words
  ret

  .align 4
  .global land_paint
# Inputs: r1 out, r2 bytes, r3 what they stand for
land_paint:
  lba  r4, [r2, 0]
  lba  r5, [r2, 1]
  lsl  r4, r4, 1
  lsl  r5, r5, 1
  add  r4, r4, r3
  add  r5, r5, r3
  lda  r4, [r4]
  lda  r5, [r5]
  sda  r4, [r1, 0]
  sda  r5, [r1, 2]
  lba  r4, [r2, 2]
  lba  r5, [r2, 3]
  lsl  r4, r4, 1
  lsl  r5, r5, 1
  add  r4, r4, r3
  add  r5, r5, r3
  lda  r4, [r4]
  lda  r5, [r5]
  sda  r4, [r1, 4]
  sda  r5, [r1, 6]
  lba  r4, [r2, 4]
  lba  r5, [r2, 5]
  lsl  r4, r4, 1
  lsl  r5, r5, 1
  add  r4, r4, r3
  add  r5, r5, r3
  lda  r4, [r4]
  lda  r5, [r5]
  sda  r4, [r1, 8]
  sda  r5, [r1, 10]
  lba  r4, [r2, 6]
  lba  r5, [r2, 7]
  lsl  r4, r4, 1
  lsl  r5, r5, 1
  add  r4, r4, r3
  add  r5, r5, r3
  lda  r4, [r4]
  lda  r5, [r5]
  sda  r4, [r1, 12]
  sda  r5, [r1, 14]
  ret

  .align 4
  .global shade_run
# Inputs: r1 struct ShadeRow*
shade_run:
  add  sp, sp, -28
  swa  r20, [sp, 0]
  swa  r21, [sp, 4]
  swa  r22, [sp, 8]
  swa  r23, [sp, 12]
  swa  r24, [sp, 16]
  swa  r25, [sp, 20]
  swa  r26, [sp, 24]
  mov  r15, r1
  lwa  r1, [r15]            # cell
  lwa  r2, [r15, 4]         # bytes from the cell after to the wall
  sub  r2, r2, r1
  add  r2, r2, -2
  lwa  r26, [r15, 8]        # the same behind water
  sub  r26, r26, r1
  add  r26, r26, -2
  lwa  r3, [r15, 12]        # out
  lwa  r4, [r15, 16]        # noise
  lwa  r8, [r15, 20]        # light above
  lwa  r9, [r15, 24]        # light below
  lwa  r10, [r15, 28]       # slants
  lwa  r13, [r15, 32]       # palettes
  lwa  r12, [r15, 36]       # part of the way down
  lwa  r20, [r15, 40]       # runs
  lwa  r23, [r15, 44]       # the far view's row
  lwa  r24, [r15, 48]
  lwa  r25, [r15, 52]       # its tones
  movi r14, 0x3FC
  movi r21, 0x3FCFF3FC      # TONE_WHOLE
  add  r22, r1, 2           # the cell after the first
  lwa  r5, [r8], 4          # light at the left end
  lwa  r15, [r9], 4
  sub  r15, r15, r5
  asr  r15, r15, 2
  mul  r15, r15, r12
  add  r5, r5, r15
  and  r5, r5, r21
  lba  r7, [r10], 1         # palette for the light's direction
  lsl  r7, r7, 12
  add  r7, r13, r7
shade_next:
  lwa  r11, [r8], 4         # light at the right end
  lwa  r15, [r9], 4
  sub  r15, r15, r11
  asr  r15, r15, 2
  mul  r15, r15, r12
  add  r11, r11, r15
  and  r11, r11, r21
  sub  r6, r11, r5          # its change per pixel
  asr  r6, r6, 2
  # pixel 0: a cell of colour 0 is air
  lda  r15, [r1], 2
  lsr  r15, r15, 6
  bz   shade_air0
  lsl  r15, r15, 2
  add  r15, r15, r7
  lwa  r16, [r15]
  add  r16, r16, r5
  bns  shade_thin0         # not opaque: bit 31 is clear, whatever was carried
shade_lit0:
  lwa  r19, [r4], 4
  lsr  r17, r16, 20
  and  r17, r17, r14
  add  r17, r17, r19
  lba  r17, [r17]
  lsr  r18, r16, 10
  and  r18, r18, r14
  add  r18, r18, r19
  lba  r18, [r18, 1]
  and  r16, r16, r14
  add  r16, r16, r19
  lda  r16, [r16, 2]
  or   r17, r17, r18
  or   r17, r17, r16
  sda  r17, [r3], 2
  add  r5, r5, r6
shade_pixel1:
  # pixel 1: a cell of colour 0 is air
  lda  r15, [r1], 2
  lsr  r15, r15, 6
  bz   shade_air1
  lsl  r15, r15, 2
  add  r15, r15, r7
  lwa  r16, [r15]
  add  r16, r16, r5
  bns  shade_thin1         # not opaque: bit 31 is clear, whatever was carried
shade_lit1:
  lwa  r19, [r4], 4
  lsr  r17, r16, 20
  and  r17, r17, r14
  add  r17, r17, r19
  lba  r17, [r17]
  lsr  r18, r16, 10
  and  r18, r18, r14
  add  r18, r18, r19
  lba  r18, [r18, 1]
  and  r16, r16, r14
  add  r16, r16, r19
  lda  r16, [r16, 2]
  or   r17, r17, r18
  or   r17, r17, r16
  sda  r17, [r3], 2
  add  r5, r5, r6
shade_pixel2:
  lba  r7, [r10], 1         # the next block's direction
  lsl  r7, r7, 12
  add  r7, r13, r7
  # pixel 2: a cell of colour 0 is air
  lda  r15, [r1], 2
  lsr  r15, r15, 6
  bz   shade_air2
  lsl  r15, r15, 2
  add  r15, r15, r7
  lwa  r16, [r15]
  add  r16, r16, r5
  bns  shade_thin2         # not opaque: bit 31 is clear, whatever was carried
shade_lit2:
  lwa  r19, [r4], 4
  lsr  r17, r16, 20
  and  r17, r17, r14
  add  r17, r17, r19
  lba  r17, [r17]
  lsr  r18, r16, 10
  and  r18, r18, r14
  add  r18, r18, r19
  lba  r18, [r18, 1]
  and  r16, r16, r14
  add  r16, r16, r19
  lda  r16, [r16, 2]
  or   r17, r17, r18
  or   r17, r17, r16
  sda  r17, [r3], 2
  add  r5, r5, r6
shade_pixel3:
  # pixel 3: a cell of colour 0 is air
  lda  r15, [r1], 2
  lsr  r15, r15, 6
  bz   shade_air3
  lsl  r15, r15, 2
  add  r15, r15, r7
  lwa  r16, [r15]
  add  r16, r16, r5
  bns  shade_thin3         # not opaque: bit 31 is clear, whatever was carried
shade_lit3:
  lwa  r19, [r4], 4
  lsr  r17, r16, 20
  and  r17, r17, r14
  add  r17, r17, r19
  lba  r17, [r17]
  lsr  r18, r16, 10
  and  r18, r18, r14
  add  r18, r18, r19
  lba  r18, [r18, 1]
  and  r16, r16, r14
  add  r16, r16, r19
  lda  r16, [r16, 2]
  or   r17, r17, r18
  or   r17, r17, r16
  sda  r17, [r3], 2
  add  r5, r5, r6
shade_ran:
  add  r20, r20, -1
  bnz  shade_next
shade_done:
  lwa  r20, [sp, 0]
  lwa  r21, [sp, 4]
  lwa  r22, [sp, 8]
  lwa  r23, [sp, 12]
  lwa  r24, [sp, 16]
  lwa  r25, [sp, 20]
  lwa  r26, [sp, 24]
  add  sp, sp, 28
  ret
shade_air0:
  add  r15, r1, r2
  mov  r16, r5
  lda  r15, [r15]
  lsl  r15, r15, 2
  bnz  shade_there0
  sub  r15, r1, r22         # nothing but the far view, as it is on the screen
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lwa  r19, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r19
  lda  r15, [r15, -16384]
  add  r5, r5, r6
  sda  r15, [r3], 2
  br   shade_pixel1
shade_wall0:
  lda  r15, [r15]
  lsl  r15, r15, 2
  bz   shade_far0
shade_there0:
  add  r15, r15, r7
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit0
shade_thin0:               # an odd tone: the wall behind it wavers
  lwa  r17, [r15]
  add  r15, r1, r2
  and  r17, r17, 1
  bz   shade_wall0
  add  r15, r1, r26
  br   shade_wall0
shade_far0:                # a hole in the wall behind it; what is far has its own light
  sub  r16, r16, r5
  sub  r15, r1, r22
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lsl  r15, r15, 2
  add  r15, r15, r25
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit0
shade_air1:
  add  r15, r1, r2
  mov  r16, r5
  lda  r15, [r15]
  lsl  r15, r15, 2
  bnz  shade_there1
  sub  r15, r1, r22         # nothing but the far view, as it is on the screen
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lwa  r19, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r19
  lda  r15, [r15, -16384]
  add  r5, r5, r6
  sda  r15, [r3], 2
  br   shade_pixel2
shade_wall1:
  lda  r15, [r15]
  lsl  r15, r15, 2
  bz   shade_far1
shade_there1:
  add  r15, r15, r7
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit1
shade_thin1:               # an odd tone: the wall behind it wavers
  lwa  r17, [r15]
  add  r15, r1, r2
  and  r17, r17, 1
  bz   shade_wall1
  add  r15, r1, r26
  br   shade_wall1
shade_far1:                # a hole in the wall behind it; what is far has its own light
  sub  r16, r16, r5
  sub  r15, r1, r22
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lsl  r15, r15, 2
  add  r15, r15, r25
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit1
shade_air2:
  add  r15, r1, r2
  mov  r16, r5
  lda  r15, [r15]
  lsl  r15, r15, 2
  bnz  shade_there2
  sub  r15, r1, r22         # nothing but the far view, as it is on the screen
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lwa  r19, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r19
  lda  r15, [r15, -16384]
  add  r5, r5, r6
  sda  r15, [r3], 2
  br   shade_pixel3
shade_wall2:
  lda  r15, [r15]
  lsl  r15, r15, 2
  bz   shade_far2
shade_there2:
  add  r15, r15, r7
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit2
shade_thin2:               # an odd tone: the wall behind it wavers
  lwa  r17, [r15]
  add  r15, r1, r2
  and  r17, r17, 1
  bz   shade_wall2
  add  r15, r1, r26
  br   shade_wall2
shade_far2:                # a hole in the wall behind it; what is far has its own light
  sub  r16, r16, r5
  sub  r15, r1, r22
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lsl  r15, r15, 2
  add  r15, r15, r25
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit2
shade_air3:
  add  r15, r1, r2
  mov  r16, r5
  lda  r15, [r15]
  lsl  r15, r15, 2
  bnz  shade_there3
  sub  r15, r1, r22         # nothing but the far view, as it is on the screen
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lwa  r19, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r19
  lda  r15, [r15, -16384]
  add  r5, r5, r6
  sda  r15, [r3], 2
  br   shade_far_run
shade_wall3:
  lda  r15, [r15]
  lsl  r15, r15, 2
  bz   shade_far3
shade_there3:
  add  r15, r15, r7
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit3
shade_thin3:               # an odd tone: the wall behind it wavers
  lwa  r17, [r15]
  add  r15, r1, r2
  and  r17, r17, 1
  bz   shade_wall3
  add  r15, r1, r26
  br   shade_wall3
shade_far3:                # a hole in the wall behind it; what is far has its own light
  sub  r16, r16, r5
  sub  r15, r1, r22
  lsr  r15, r15, 1
  add  r15, r15, r24
  lsl  r15, r15, 23
  lsr  r15, r15, 23
  add  r15, r15, r23
  lba  r15, [r15]
  lsl  r15, r15, 2
  add  r15, r15, r25
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit3
shade_far_run:              # a run that ends far away: is there nothing in the next one?
  add  r20, r20, -1
  bz   shade_done
  lwa  r15, [r1]
  lwa  r16, [r1, 4]
  or   r15, r15, r16
  bnz  shade_next
  add  r17, r1, r2
  lwa  r15, [r17, 2]
  lwa  r16, [r17, 6]
  or   r15, r15, r16
  bnz  shade_next
  mov  r11, r1               # then its light does not matter
  sub  r18, r1, r22
  add  r18, r18, 2
  lsr  r18, r18, 1
  add  r18, r18, r24
  lsl  r18, r18, 23
  lsr  r18, r18, 23         # where in the far view's row it begins
  add  r19, r18, -508
  add  r18, r18, r23
shade_far_next:
  add  r19, r19, 0
  bps  shade_far_ends       # that row begins again in the middle of it
  lba  r15, [r18], 1
  lwa  r16, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r16
  lda  r15, [r15, -16384]
  sda  r15, [r3], 2
  lba  r15, [r18], 1
  lwa  r16, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r16
  lda  r15, [r15, -16384]
  sda  r15, [r3], 2
  lba  r15, [r18], 1
  lwa  r16, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r16
  lda  r15, [r15, -16384]
  sda  r15, [r3], 2
  lba  r15, [r18], 1
  lwa  r16, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r16
  lda  r15, [r15, -16384]
  sda  r15, [r3], 2
  add  r19, r19, 4
  add  r1, r1, 8
  add  r20, r20, -1
  bz   shade_done
  lwa  r15, [r1]
  lwa  r16, [r1, 4]
  or   r15, r15, r16
  add  r17, r1, r2
  lwa  r16, [r17, 2]
  or   r15, r15, r16
  lwa  r16, [r17, 6]
  or   r15, r15, r16
  bz   shade_far_next
shade_far_ends:             # find the light at the left end, and its direction, again
  sub  r11, r1, r11         # 8 for each of the runs
  lsr  r11, r11, 1
  add  r8, r8, r11
  add  r9, r9, r11
  lsr  r11, r11, 2
  add  r10, r10, r11
  lwa  r5, [r8, -4]
  lwa  r15, [r9, -4]
  sub  r15, r15, r5
  asr  r15, r15, 2
  mul  r15, r15, r12
  add  r5, r5, r15
  and  r5, r5, r21
  lba  r7, [r10, -1]
  lsl  r7, r7, 12
  add  r7, r13, r7
  br   shade_next

  .align 4
  .global light_beam_right
# Inputs: r1 struct Beam*. Output: r1 is 0 if no light got anywhere.
light_beam_right:
  add  sp, sp, -8
  swa  r20, [sp, 0]
  swa  r21, [sp, 4]
  lwa  r2, [r1]             # shares in the row before
  lwa  r3, [r1, 4]          # and in this one
  lwa  r4, [r1, 8]          # blocks
  lwa  r5, [r1, 12]         # glims
  lwa  r6, [r1, 16]         # slope
  lwa  r7, [r1, 20]         # distance
  lwa  r8, [r1, 24]         # fade
  lwa  r9, [r1, 28]         # passes
  lwa  r10, [r1, 32]        # near
  lwa  r11, [r1, 36]        # far
  lwa  r12, [r1, 40]        # share one closer in the row before
  lwa  r13, [r1, 44]        # and in this one
  lwa  r14, [r1, 48]        # red and blue
  lwa  r15, [r1, 52]        # green
  movi r16, 0               # all shares together
  movi r20, 0x0FFF0FFF
  add  r10, r10, 0
  bz   beam_right_near_done
beam_right_near:
  lwa  r17, [r2], 4         # straight before
  lba  r18, [r6], 1
  sub  r12, r12, r17
  mul  r12, r12, r18
  asr  r12, r12, 8
  add  r13, r17, r12
  mov  r12, r17
  lwa  r19, [r4], 4
  lsr  r19, r19, 27         # solidity
  lsl  r19, r19, 2
  add  r19, r19, r9
  lwa  r19, [r19]
  lba  r18, [r7], 1
  mul  r13, r13, r19
  lsr  r13, r13, 8          # share that gets through
  swa  r13, [r3], 4
  or   r16, r16, r13
  add  r18, r18, r8
  lba  r18, [r18]
  mul  r18, r18, r13
  lsr  r18, r18, 11
  bz   beam_right_near_next
  mul  r19, r18, r14
  lsr  r19, r19, 4
  and  r19, r19, r20
  lwa  r17, [r5, 8]
  add  r17, r17, r19
  swa  r17, [r5, 8]
  mul  r19, r18, r15
  lsr  r19, r19, 4
  lwa  r17, [r5, 12]
  add  r17, r17, r19
  swa  r17, [r5, 12]
beam_right_near_next:
  add  r5, r5, 16
  add  r10, r10, -1
  bnz  beam_right_near
beam_right_near_done:
  add  r11, r11, 0
  bz   beam_right_done
beam_right_far:
  lba  r18, [r6], 1
  sub  r17, r12, r13
  mul  r17, r17, r18
  asr  r17, r17, 8
  add  r13, r13, r17
  lwa  r12, [r2], 4
  lwa  r19, [r4], 4
  lsr  r19, r19, 27         # solidity
  lsl  r19, r19, 2
  add  r19, r19, r9
  lwa  r19, [r19]
  lba  r18, [r7], 1
  mul  r13, r13, r19
  lsr  r13, r13, 8          # share that gets through
  swa  r13, [r3], 4
  or   r16, r16, r13
  add  r18, r18, r8
  lba  r18, [r18]
  mul  r18, r18, r13
  lsr  r18, r18, 11
  bz   beam_right_far_next
  mul  r19, r18, r14
  lsr  r19, r19, 4
  and  r19, r19, r20
  lwa  r17, [r5, 8]
  add  r17, r17, r19
  swa  r17, [r5, 8]
  mul  r19, r18, r15
  lsr  r19, r19, 4
  lwa  r17, [r5, 12]
  add  r17, r17, r19
  swa  r17, [r5, 12]
beam_right_far_next:
  add  r5, r5, 16
  add  r11, r11, -1
  bnz  beam_right_far
beam_right_done:
  mov  r1, r16
  lwa  r20, [sp, 0]
  lwa  r21, [sp, 4]
  add  sp, sp, 8
  ret

  .align 4
  .global light_beam_left
# Inputs: r1 struct Beam*. Output: r1 is 0 if no light got anywhere.
light_beam_left:
  add  sp, sp, -8
  swa  r20, [sp, 0]
  swa  r21, [sp, 4]
  lwa  r2, [r1]             # shares in the row before
  lwa  r3, [r1, 4]          # and in this one
  lwa  r4, [r1, 8]          # blocks
  lwa  r5, [r1, 12]         # glims
  lwa  r6, [r1, 16]         # slope
  lwa  r7, [r1, 20]         # distance
  lwa  r8, [r1, 24]         # fade
  lwa  r9, [r1, 28]         # passes
  lwa  r10, [r1, 32]        # near
  lwa  r11, [r1, 36]        # far
  lwa  r12, [r1, 40]        # share one closer in the row before
  lwa  r13, [r1, 44]        # and in this one
  lwa  r14, [r1, 48]        # red and blue
  lwa  r15, [r1, 52]        # green
  movi r16, 0               # all shares together
  movi r20, 0x0FFF0FFF
  add  r10, r10, 0
  bz   beam_left_near_done
beam_left_near:
  lwa  r17, [r2], -4         # straight before
  lba  r18, [r6], 1
  sub  r12, r12, r17
  mul  r12, r12, r18
  asr  r12, r12, 8
  add  r13, r17, r12
  mov  r12, r17
  lwa  r19, [r4], -4
  lsr  r19, r19, 27         # solidity
  lsl  r19, r19, 2
  add  r19, r19, r9
  lwa  r19, [r19]
  lba  r18, [r7], 1
  mul  r13, r13, r19
  lsr  r13, r13, 8          # share that gets through
  swa  r13, [r3], -4
  or   r16, r16, r13
  add  r18, r18, r8
  lba  r18, [r18]
  mul  r18, r18, r13
  lsr  r18, r18, 11
  bz   beam_left_near_next
  mul  r19, r18, r14
  lsr  r19, r19, 4
  and  r19, r19, r20
  lwa  r17, [r5, 8]
  add  r17, r17, r19
  swa  r17, [r5, 8]
  mul  r19, r18, r15
  lsr  r19, r19, 4
  lwa  r17, [r5, 12]
  add  r17, r17, r19
  swa  r17, [r5, 12]
beam_left_near_next:
  add  r5, r5, -16
  add  r10, r10, -1
  bnz  beam_left_near
beam_left_near_done:
  add  r11, r11, 0
  bz   beam_left_done
beam_left_far:
  lba  r18, [r6], 1
  sub  r17, r12, r13
  mul  r17, r17, r18
  asr  r17, r17, 8
  add  r13, r13, r17
  lwa  r12, [r2], -4
  lwa  r19, [r4], -4
  lsr  r19, r19, 27         # solidity
  lsl  r19, r19, 2
  add  r19, r19, r9
  lwa  r19, [r19]
  lba  r18, [r7], 1
  mul  r13, r13, r19
  lsr  r13, r13, 8          # share that gets through
  swa  r13, [r3], -4
  or   r16, r16, r13
  add  r18, r18, r8
  lba  r18, [r18]
  mul  r18, r18, r13
  lsr  r18, r18, 11
  bz   beam_left_far_next
  mul  r19, r18, r14
  lsr  r19, r19, 4
  and  r19, r19, r20
  lwa  r17, [r5, 8]
  add  r17, r17, r19
  swa  r17, [r5, 8]
  mul  r19, r18, r15
  lsr  r19, r19, 4
  lwa  r17, [r5, 12]
  add  r17, r17, r19
  swa  r17, [r5, 12]
beam_left_far_next:
  add  r5, r5, -16
  add  r11, r11, -1
  bnz  beam_left_far
beam_left_done:
  mov  r1, r16
  lwa  r20, [sp, 0]
  lwa  r21, [sp, 4]
  add  sp, sp, 8
  ret

  .align 4
  .global light_spread_right
# Inputs: r1 struct Glim*, r2 blocks, r3 how many
light_spread_right:
  movi r10, 0x3FFF3FFF
  movi r11, 0x03FF03FF
  movi r12, 0x1FFF1FFF
  movi r13, 0xC000C000
  movi r14, 0x3FFF
  lwa  r4, [r1, -16]        # red and blue of the last block
  lwa  r5, [r1, -12]        # and green
spread_right_next:
  lwa  r6, [r2], 4
  lwa  r7, [r1, 16]
  add  r4, r4, r7
  lwa  r7, [r1, -1792]
  add  r4, r4, r7
  lwa  r7, [r1, 1792]
  add  r4, r4, r7
  lsr  r4, r4, 2
  and  r4, r4, r10
  lwa  r7, [r1, 20]
  add  r5, r5, r7
  lwa  r7, [r1, -1788]
  add  r5, r5, r7
  lwa  r7, [r1, 1796]
  add  r5, r5, r7
  lsr  r5, r5, 2
  lsr  r7, r6, 29           # a quarter solid or more
  bnz  spread_right_solid
  lsr  r7, r4, 6
  and  r7, r7, r11
  sub  r4, r4, r7
  lsr  r7, r5, 6
  sub  r5, r5, r7
  lsl  r7, r6, 5            # does it shine?
  bnz  spread_right_shines
spread_right_store:
  swa  r5, [r1, 4]
  swa  r4, [r1], 16
  add  r3, r3, -1
  bnz  spread_right_next
  ret
spread_right_solid:           # light seeps in a little way
  lsr  r7, r4, 3
  and  r7, r7, r12
  sub  r4, r4, r7
  lsr  r7, r5, 3
  sub  r5, r5, r7
  lwa  r7, [r1, 8]
  lsr  r7, r7, 3
  and  r7, r7, r12
  add  r4, r4, r7
  lwa  r7, [r1, 12]
  lsr  r7, r7, 3
  add  r5, r5, r7
spread_right_shines:
  lsl  r7, r6, 5            # red, 9 bits
  lsr  r7, r7, 23
  lsl  r7, r7, 17
  add  r4, r4, r7
  lsl  r7, r6, 23           # blue
  lsr  r7, r7, 22
  add  r4, r4, r7
  lsl  r7, r6, 14           # green
  lsr  r7, r7, 23
  lsl  r7, r7, 1
  add  r5, r5, r7
  sub  r7, r14, r5          # none above 0x3FFF
  cmovs r5, r14
  and  r7, r4, r13
  bz   spread_right_store
  and  r7, r7, 0xC0000000
  bz   spread_right_blue
  tncd r4, r4
  lsl  r7, r14, 16
  or   r4, r4, r7
spread_right_blue:
  and  r7, r4, 0xC000
  bz   spread_right_store
  lsr  r4, r4, 16
  lsl  r4, r4, 16
  or   r4, r4, r14
  br   spread_right_store

  .align 4
  .global light_spread_left
# Inputs: r1 struct Glim*, r2 blocks, r3 how many
light_spread_left:
  movi r10, 0x3FFF3FFF
  movi r11, 0x03FF03FF
  movi r12, 0x1FFF1FFF
  movi r13, 0xC000C000
  movi r14, 0x3FFF
  lwa  r4, [r1, 16]        # red and blue of the last block
  lwa  r5, [r1, 20]        # and green
spread_left_next:
  lwa  r6, [r2], -4
  lwa  r7, [r1, -16]
  add  r4, r4, r7
  lwa  r7, [r1, -1792]
  add  r4, r4, r7
  lwa  r7, [r1, 1792]
  add  r4, r4, r7
  lsr  r4, r4, 2
  and  r4, r4, r10
  lwa  r7, [r1, -12]
  add  r5, r5, r7
  lwa  r7, [r1, -1788]
  add  r5, r5, r7
  lwa  r7, [r1, 1796]
  add  r5, r5, r7
  lsr  r5, r5, 2
  lsr  r7, r6, 29           # a quarter solid or more
  bnz  spread_left_solid
  lsr  r7, r4, 6
  and  r7, r7, r11
  sub  r4, r4, r7
  lsr  r7, r5, 6
  sub  r5, r5, r7
  lsl  r7, r6, 5            # does it shine?
  bnz  spread_left_shines
spread_left_store:
  swa  r5, [r1, 4]
  swa  r4, [r1], -16
  add  r3, r3, -1
  bnz  spread_left_next
  ret
spread_left_solid:           # light seeps in a little way
  lsr  r7, r4, 3
  and  r7, r7, r12
  sub  r4, r4, r7
  lsr  r7, r5, 3
  sub  r5, r5, r7
  lwa  r7, [r1, 8]
  lsr  r7, r7, 3
  and  r7, r7, r12
  add  r4, r4, r7
  lwa  r7, [r1, 12]
  lsr  r7, r7, 3
  add  r5, r5, r7
spread_left_shines:
  lsl  r7, r6, 5            # red, 9 bits
  lsr  r7, r7, 23
  lsl  r7, r7, 17
  add  r4, r4, r7
  lsl  r7, r6, 23           # blue
  lsr  r7, r7, 22
  add  r4, r4, r7
  lsl  r7, r6, 14           # green
  lsr  r7, r7, 23
  lsl  r7, r7, 1
  add  r5, r5, r7
  sub  r7, r14, r5          # none above 0x3FFF
  cmovs r5, r14
  and  r7, r4, r13
  bz   spread_left_store
  and  r7, r7, 0xC0000000
  bz   spread_left_blue
  tncd r4, r4
  lsl  r7, r14, 16
  or   r4, r4, r7
spread_left_blue:
  and  r7, r4, 0xC000
  bz   spread_left_store
  lsr  r4, r4, 16
  lsl  r4, r4, 16
  or   r4, r4, r14
  br   spread_left_store

  .align 4
  .global light_develop
# Inputs: r1 struct Glim*, r2 blocks, r3 open, r4 tone, r5 bright, r6 how many, r7 logs
light_develop:
develop_next:
  lwa  r9, [r2], 4
  lsr  r9, r9, 27
  lsl  r9, r9, 3
  add  r9, r9, r3
  lwa  r10, [r9]            # what is there anyway
  lwa  r11, [r9, 4]
  lwa  r12, [r1], 4
  add  r10, r10, r12
  lwa  r12, [r1], 4
  add  r11, r11, r12
  lwa  r12, [r1], 4
  add  r10, r10, r12
  lwa  r12, [r1], 4
  add  r11, r11, r12
  lsr  r12, r10, 16         # red
  tncd r10, r10             # blue
  add  r12, r12, r7
  lba  r12, [r12]
  add  r11, r11, r7
  lba  r11, [r11]
  add  r10, r10, r7
  lba  r10, [r10]
  mov  r9, r12              # the strongest of the three
  sub  r13, r12, r11
  cmovs r9, r11
  sub  r13, r9, r10
  cmovs r9, r10
  add  r9, r9, -98          # LIGHT_GLARE
  bnps develop_even
  lsr  r13, r9, 2
  sub  r9, r9, r13
  sub  r12, r12, r9
  cmovs r12, r0
  sub  r11, r11, r9
  cmovs r11, r0
  sub  r10, r10, r9
  cmovs r10, r0
develop_even:
  lsr  r9, r12, 1
  add  r9, r9, r11
  add  r9, r9, -48          # LIGHT_DIM
  bns  develop_seen
  movi r9, 0
develop_seen:
  sda  r9, [r5], 2
  lsl  r12, r12, 22
  lsl  r11, r11, 12
  lsl  r10, r10, 2
  or   r12, r12, r11
  or   r12, r12, r10
  swa  r12, [r4], 4
  add  r6, r6, -1
  bnz  develop_next
  ret

  .align 4
  .global light_slants
# Inputs: r1 bright, r2 lean, r3 slant, r4 how many
light_slants:
  lda  r5, [r1, -2]
  lda  r6, [r1, 2]
  sub  r6, r6, r5
  add  r6, r6, r2
  lba  r6, [r6, 256]
  lda  r5, [r1, -224]       # GRID_W halfwords
  lda  r7, [r1, 224]
  sub  r7, r7, r5
  add  r7, r7, r2
  lba  r7, [r7, 768]
  add  r6, r6, r7
  sba  r6, [r3], 1
  add  r1, r1, 2
  add  r4, r4, -1
  bnz  light_slants
  ret

  .align 4
  .global light_clear
# Inputs: r1 struct Glim*, r2 how many, a multiple of 8
light_clear:
  swa  r0, [r1, 8]
  swa  r0, [r1, 12]
  swa  r0, [r1, 24]
  swa  r0, [r1, 28]
  swa  r0, [r1, 40]
  swa  r0, [r1, 44]
  swa  r0, [r1, 56]
  swa  r0, [r1, 60]
  swa  r0, [r1, 72]
  swa  r0, [r1, 76]
  swa  r0, [r1, 88]
  swa  r0, [r1, 92]
  swa  r0, [r1, 104]
  swa  r0, [r1, 108]
  swa  r0, [r1, 120]
  swa  r0, [r1, 124]
  add  r1, r1, 128
  add  r2, r2, -8
  bnz  light_clear
  ret

  .align 4
  .global light_move_up
# Inputs: r1 to, r2 from (struct Glim*), r3 how many
light_move_up:
  lwa  r4, [r2], 4
  lwa  r5, [r2], 12
  swa  r4, [r1], 4
  swa  r5, [r1], 12
  add  r3, r3, -1
  bnz  light_move_up
  ret

  .align 4
  .global light_move_down
# Inputs: r1 to, r2 from (struct Glim*), r3 how many
light_move_down:
  add  r4, r3, -1
  lsl  r4, r4, 4
  add  r1, r1, r4
  add  r2, r2, r4
move_down_next:
  lwa  r5, [r2, 4]
  lwa  r4, [r2], -16
  swa  r5, [r1, 4]
  swa  r4, [r1], -16
  add  r3, r3, -1
  bnz  move_down_next
  ret

  .align 4
  .global light_row
# Inputs: r1 out, r2 light above, r3 light below, r4 quarters of the way down, r5 runs
light_row:
  movi r14, 0x3FCFF3FC      # TONE_WHOLE
  lwa  r6, [r2], 4
  lwa  r7, [r3], 4
  sub  r7, r7, r6
  asr  r7, r7, 2
  mul  r7, r7, r4
  add  r6, r6, r7
  and  r6, r6, r14
light_row_next:
  lwa  r8, [r2], 4
  lwa  r7, [r3], 4
  sub  r7, r7, r8
  asr  r7, r7, 2
  mul  r7, r7, r4
  add  r8, r8, r7
  and  r8, r8, r14
  sub  r8, r8, r6
  asr  r8, r8, 2            # change per pixel
  swa  r6, [r1], 4
  add  r6, r6, r8
  swa  r6, [r1], 4
  add  r6, r6, r8
  swa  r6, [r1], 4
  add  r6, r6, r8
  swa  r6, [r1], 4
  add  r6, r6, r8
  add  r5, r5, -1
  bnz  light_row_next
  ret

  .align 4
  .global skin_ball_row
# Inputs: r1 struct BallRow*
skin_ball_row:
  lwa  r2, [r1]             # depth
  lwa  r3, [r1, 4]          # paint
  lwa  r4, [r1, 8]          # how many
  lwa  r5, [r1, 12]         # layer
  lwa  r6, [r1, 16]         # rest
  lwa  r7, [r1, 20]         # distance to the side
  lwa  r8, [r1, 24]         # inverse
  lwa  r9, [r1, 28]         # lean of the row
  lwa  r12, [r1, 40]        # strip
  add  r12, r12, 0
  bnz  ball_strip
  lwa  r15, [r1, 44]        # colour
ball_plain_next:
  mul  r13, r7, r7
  sub  r13, r6, r13         # how far it bulges out
  bnps ball_plain_out
  or   r13, r13, r5
  lwa  r14, [r2], 4
  cmp  r13, r14
  bbe  ball_plain_past          # not more than what is there
  swa  r13, [r2, -4]
  mul  r14, r7, r8
  asr  r14, r14, 16
  add  r14, r14, r9
  lsl  r14, r14, 8
  or   r14, r14, r15
  sda  r14, [r3], 2
  add  r7, r7, 16
  add  r4, r4, -1
  bnz  ball_plain_next
  ret
ball_plain_out:
  add  r7, r7, 0
  bs   ball_plain_before
  ret
ball_plain_before:
  add  r2, r2, 4
ball_plain_past:
  add  r3, r3, 2
  add  r7, r7, 16
  add  r4, r4, -1
  bnz  ball_plain_next
  ret
ball_strip:
  lwa  r10, [r1, 32]        # across
  lwa  r11, [r1, 36]
ball_strip_next:
  mul  r13, r7, r7
  sub  r13, r6, r13         # how far it bulges out
  bnps ball_strip_out
  or   r13, r13, r5
  lwa  r14, [r2], 4
  cmp  r13, r14
  bbe  ball_strip_past          # not more than what is there
  swa  r13, [r2, -4]
  mul  r14, r7, r8
  asr  r14, r14, 16
  add  r14, r14, r9
  asr  r15, r10, 17
  add  r15, r15, r12
  lba  r15, [r15]
  lsl  r14, r14, 8
  or   r14, r14, r15
  sda  r14, [r3], 2
  add  r10, r10, r11
  add  r7, r7, 16
  add  r4, r4, -1
  bnz  ball_strip_next
  ret
ball_strip_out:
  add  r7, r7, 0
  bs   ball_strip_before
  ret
ball_strip_before:
  add  r2, r2, 4
ball_strip_past:
  add  r3, r3, 2
  add  r10, r10, r11
  add  r7, r7, 16
  add  r4, r4, -1
  bnz  ball_strip_next
  ret

  .align 4
  .global skin_part_row
# Inputs: r1 struct PartRow*
skin_part_row:
  lwa  r2, [r1]             # depth
  lwa  r3, [r1, 4]          # paint
  lwa  r4, [r1, 8]          # how many
  lwa  r5, [r1, 12]         # layer
  lwa  r6, [r1, 16]         # the part's picture
  lwa  r7, [r1, 20]         # its width
  lwa  r15, [r1, 24]        # and height
  lwa  r8, [r1, 28]         # across at the first pixel
  lwa  r9, [r1, 32]         # down
  lwa  r10, [r1, 36]        # across per pixel
  lwa  r11, [r1, 40]        # down per pixel
  lwa  r12, [r1, 44]        # what becomes of a lean
  add  r17, r4, -1
  mul  r16, r17, r10
  add  r16, r16, r8         # across and down at the last pixel
  mul  r17, r17, r11
  add  r17, r17, r9
part_end:                   # leave out what lies beside the picture on the right,
  asr  r13, r16, 16
  cmp  r13, r7
  bae  part_end_off
  asr  r13, r17, 16
  cmp  r13, r15
  bb   part_begin
part_end_off:
  sub  r16, r16, r10
  sub  r17, r17, r11
  add  r4, r4, -1
  bnz  part_end
  ret
part_begin:                 # and on the left; the last pixel is in it
  asr  r13, r8, 16
  cmp  r13, r7
  bae  part_begin_off
  asr  r13, r9, 16
  cmp  r13, r15
  bb   part_in
part_begin_off:
  add  r8, r8, r10
  add  r9, r9, r11
  add  r2, r2, 4
  add  r3, r3, 2
  add  r4, r4, -1
  jmp  part_begin
part_in:                    # what is between is in it too: r4 pixels
  add  r11, r11, 0
  bz   part_level
part_turned_next:
  asr  r13, r9, 16
  mul  r13, r13, r7
  asr  r14, r8, 16
  add  r13, r13, r14
  lsl  r13, r13, 1
  add  r13, r13, r6
  add  r9, r9, r11
  lda  r13, [r13]
  add  r8, r8, r10
  lwa  r14, [r2], 4
  add  r13, r13, 0
  bz   part_turned_past
  cmp  r14, r5
  ba   part_turned_past          # what is there is nearer
  swa  r5, [r2, -4]
  lsr  r14, r13, 8          # its lean, turned as the part is
  add  r14, r14, r12
  lba  r14, [r14]
  and  r13, r13, 255
  lsl  r14, r14, 8
  or   r13, r13, r14
  sda  r13, [r3], 2
  add  r4, r4, -1
  bnz  part_turned_next
  ret
part_turned_past:
  add  r3, r3, 2
  add  r4, r4, -1
  bnz  part_turned_next
  ret
part_level:                 # all in one row of the picture
  asr  r13, r9, 16
  mul  r13, r13, r7
  lsl  r13, r13, 1
  add  r6, r6, r13
part_level_next:
  asr  r13, r8, 16
  lsl  r13, r13, 1
  add  r13, r13, r6
  lda  r13, [r13]
  add  r8, r8, r10
  lwa  r14, [r2], 4
  add  r13, r13, 0
  bz   part_level_past
  cmp  r14, r5
  ba   part_level_past          # what is there is nearer
  swa  r5, [r2, -4]
  lsr  r14, r13, 8          # its lean, turned as the part is
  add  r14, r14, r12
  lba  r14, [r14]
  and  r13, r13, 255
  lsl  r14, r14, 8
  or   r13, r13, r14
  sda  r13, [r3], 2
  add  r4, r4, -1
  bnz  part_level_next
  ret
part_level_past:
  add  r3, r3, 2
  add  r4, r4, -1
  bnz  part_level_next
  ret

  .align 4
  .global skin_disc_rows
# Inputs: r1 struct DiscRows*
skin_disc_rows:
  lwa  r2, [r1, 4]          # rows
  lwa  r3, [r1, 8]          # the middle
  lwa  r4, [r1, 12]         # radius
  lwa  r5, [r1, 16]         # distance of the row
  lwa  r6, [r1, 20]
  lwa  r7, [r1, 24]         # half widths
  lwa  r1, [r1]             # bits of the row
  movi r14, -1
  movi r15, 320
disc_next:
  add  r8, r5, 0
  bns  disc_below
  sub  r8, r0, r5
disc_below:
  lsr  r8, r8, 16
  add  r9, r8, -256
  bns  disc_past            # beside it
  add  r8, r8, r7
  lba  r8, [r8]
  mul  r8, r8, r4
  lsr  r8, r8, 8            # half its width here
  sub  r9, r3, r8
  add  r9, r9, 7
  asr  r9, r9, 4            # the first pixel
  cmovs r9, r0
  add  r10, r3, r8
  add  r10, r10, 8
  asr  r10, r10, 4          # behind the last one
  sub  r11, r15, r10
  cmovs r10, r15
  sub  r11, r10, r9
  bnps disc_past
  add  r10, r10, -1
  lsr  r11, r9, 5           # word of the first
  lsl  r12, r11, 2
  add  r12, r12, r1
  and  r9, r9, 31
  lsl  r13, r14, r9         # bits from the first on
  lsr  r9, r10, 5           # word of the last
  and  r10, r10, 31
  xor  r10, r10, 31
  lsr  r10, r14, r10        # bits up to the last
  sub  r9, r9, r11
  bz   disc_word
  lwa  r11, [r12]
  or   r11, r11, r13
  swa  r11, [r12], 4
  add  r9, r9, -1
  bz   disc_last
disc_fill:
  swa  r14, [r12], 4
  add  r9, r9, -1
  bnz  disc_fill
  br   disc_last
disc_word:                  # both in the same
  and  r10, r10, r13
disc_last:
  lwa  r11, [r12]
  or   r11, r11, r10
  swa  r11, [r12]
disc_past:
  add  r5, r5, r6
  add  r1, r1, 40
  add  r2, r2, -1
  bnz  disc_next
  ret

  .align 4
  .global skin_pool_row
# Inputs: r1 struct PoolRow*
skin_pool_row:
  lwa  r2, [r1, 4]          # words of bits
  lwa  r3, [r1, 8]          # out
  lwa  r4, [r1, 12]         # noise
  lwa  r5, [r1, 16]         # what is to be taken off it
  lwa  r6, [r1, 20]         # colours, 16 a level
  lwa  r7, [r1, 24]         # two pixels of the middle level
  lwa  r17, [r1, 28]        # does noise make no difference to it?
  lwa  r1, [r1]             # bits
pool_next:
  lwa  r10, [r1]            # the lowest level,
  lwa  r9, [r1, 640]        # the middle one,
  lwa  r8, [r1, 1280]       # and the highest
  or   r11, r8, r9
  or   r12, r11, r10
  bz   pool_past
  swa  r0, [r1]
  swa  r0, [r1, 640]
  swa  r0, [r1, 1280]
  not  r11, r11
  and  r10, r10, r11        # what is covered by a higher level
  not  r11, r8
  and  r9, r9, r11
  add  r17, r17, 0
  bz   pool_noisy
  add  r11, r9, 1
  bnz  pool_some
  swa  r7, [r3, 0]
  swa  r7, [r3, 4]
  swa  r7, [r3, 8]
  swa  r7, [r3, 12]
  swa  r7, [r3, 16]
  swa  r7, [r3, 20]
  swa  r7, [r3, 24]
  swa  r7, [r3, 28]
  swa  r7, [r3, 32]
  swa  r7, [r3, 36]
  swa  r7, [r3, 40]
  swa  r7, [r3, 44]
  swa  r7, [r3, 48]
  swa  r7, [r3, 52]
  swa  r7, [r3, 56]
  swa  r7, [r3, 60]
  br   pool_past
pool_some:
  add  r9, r9, 0
  bz   pool_middle_done
pool_even_run:
  ctz  r11, r9
  lsr  r12, r9, r11
  not  r12, r12
  ctz  r12, r12
  sub  r13, r0, r9
  and  r13, r13, r9
  add  r13, r13, r9
  and  r9, r9, r13
  lsl  r13, r11, 1
  add  r13, r13, r3
  and  r14, r11, 1          # to the next pair
  bz   pool_even_pairs
  sda  r7, [r13], 2
  add  r12, r12, -1
pool_even_pairs:
  add  r12, r12, -2
  bs   pool_even_last
  swa  r7, [r13], 4
  br   pool_even_pairs
pool_even_last:
  add  r12, r12, 1
  bs   pool_even_past
  sda  r7, [r13]
pool_even_past:
  add  r9, r9, 0
  bnz  pool_even_run
  br   pool_middle_done
pool_noisy:
  add  r9, r9, 0
  bz   pool_middle_done
pool_middle_run:
  ctz  r11, r9             # its first pixel
  lsr  r12, r9, r11
  not  r12, r12
  ctz  r12, r12             # how many it has
  sub  r13, r0, r9
  and  r13, r13, r9
  add  r13, r13, r9
  and  r9, r9, r13         # without this run
  lsl  r13, r11, 1
  add  r13, r13, r3
  lsl  r14, r11, 2
  add  r14, r14, r4
pool_middle_pixel:
  lwa  r15, [r14], 4
  sub  r15, r15, r5
  lsr  r15, r15, 9          # 2 bytes for 1024
  add  r15, r15, r6
  lda  r15, [r15, 32]
  sda  r15, [r13], 2
  add  r12, r12, -1
  bnz  pool_middle_pixel
  add  r9, r9, 0
  bnz  pool_middle_run
pool_middle_done:
  add  r10, r10, 0
  bz   pool_lowest_done
pool_lowest_run:
  ctz  r11, r10             # its first pixel
  lsr  r12, r10, r11
  not  r12, r12
  ctz  r12, r12             # how many it has
  sub  r13, r0, r10
  and  r13, r13, r10
  add  r13, r13, r10
  and  r10, r10, r13         # without this run
  lsl  r13, r11, 1
  add  r13, r13, r3
  lsl  r14, r11, 2
  add  r14, r14, r4
pool_lowest_pixel:
  lwa  r15, [r14], 4
  sub  r15, r15, r5
  lsr  r15, r15, 9          # 2 bytes for 1024
  add  r15, r15, r6
  lda  r15, [r15, 0]
  sda  r15, [r13], 2
  add  r12, r12, -1
  bnz  pool_lowest_pixel
  add  r10, r10, 0
  bnz  pool_lowest_run
pool_lowest_done:
  add  r8, r8, 0
  bz   pool_highest_done
pool_highest_run:
  ctz  r11, r8             # its first pixel
  lsr  r12, r8, r11
  not  r12, r12
  ctz  r12, r12             # how many it has
  sub  r13, r0, r8
  and  r13, r13, r8
  add  r13, r13, r8
  and  r8, r8, r13         # without this run
  lsl  r13, r11, 1
  add  r13, r13, r3
  lsl  r14, r11, 2
  add  r14, r14, r4
pool_highest_pixel:
  lwa  r15, [r14], 4
  sub  r15, r15, r5
  lsr  r15, r15, 9          # 2 bytes for 1024
  add  r15, r15, r6
  lda  r15, [r15, 64]
  sda  r15, [r13], 2
  add  r12, r12, -1
  bnz  pool_highest_pixel
  add  r8, r8, 0
  bnz  pool_highest_run
pool_highest_done:
pool_past:
  add  r1, r1, 4
  add  r3, r3, 64
  add  r4, r4, 128
  add  r2, r2, -1
  bnz  pool_next
  ret

  .align 4
  .global skin_row_span
# Inputs: r1 depth, r2 how many, r3 where the end goes; returns the beginning in r1
skin_row_span:
  lsl  r4, r2, 2
  add  r4, r4, r1           # behind the last one
  add  r5, r1, 0
span_first:                 # four at a time, as far as nothing is there
  cmp  r5, r4
  bae  span_nothing
  lwa  r6, [r5], 4
  lwa  r7, [r5], 4
  or   r6, r6, r7
  lwa  r7, [r5], 4
  or   r6, r6, r7
  lwa  r7, [r5], 4
  or   r6, r6, r7
  bz   span_first
  add  r5, r5, -16
span_last:                  # and from the end: something is there, so this ends
  lwa  r6, [r4, -4]
  lwa  r7, [r4, -8]
  or   r6, r6, r7
  lwa  r7, [r4, -12]
  or   r6, r6, r7
  lwa  r7, [r4, -16]
  or   r6, r6, r7
  bnz  span_found
  add  r4, r4, -16
  br   span_last
span_found:
  sub  r4, r4, r1
  lsr  r4, r4, 2
  swa  r4, [r3]
  sub  r1, r5, r1
  lsr  r1, r1, 2
  ret
span_nothing:
  swa  r0, [r3]
  add  r1, r0, 0
  ret

  .align 4
  .global skin_lay_row
# Inputs: r1 struct LayRow*
skin_lay_row:
  add  sp, sp, -8
  swa  r20, [sp, 0]
  swa  r21, [sp, 4]
  lwa  r2, [r1]             # depth
  lwa  r3, [r1, 4]          # paint
  lwa  r4, [r1, 8]          # out
  lwa  r5, [r1, 12]         # noise
  lwa  r6, [r1, 16]         # light
  lwa  r7, [r1, 20]         # relief
  lwa  r8, [r1, 24]         # tones
  lwa  r9, [r1, 28]         # how many
  lwa  r10, [r1, 32]        # place in the block
  lwa  r11, [r1, 36]        # bright
  movi r12, 0x3FC
  lwa  r21, [r7], 4         # this block's relief
lay_next:
  lwa  r13, [r2], 4
  add  r13, r13, 0
  bz   lay_gap
lay_here:
  lda  r14, [r3], 2
  lwa  r19, [r5], 4
  lwa  r20, [r6], 4
  swa  r0, [r2, -4]
  and  r15, r14, 255        # colour
  lsl  r15, r15, 2
  add  r15, r15, r8
  lwa  r16, [r15]
  lsl  r15, r16, 1          # bit 30: it shines by itself
  bs   lay_lit
  add  r16, r16, r20
  lsr  r15, r14, 8          # lean
  lsl  r15, r15, 2
  add  r15, r15, r21
  lwa  r15, [r15]
  add  r16, r16, r15
lay_lit:
  add  r16, r16, r11
  lsr  r17, r16, 20
  and  r17, r17, r12
  add  r17, r17, r19
  lba  r17, [r17]
  lsr  r18, r16, 10
  and  r18, r18, r12
  add  r18, r18, r19
  lba  r18, [r18, 1]
  and  r16, r16, r12
  add  r16, r16, r19
  lda  r16, [r16, 2]
  or   r17, r17, r18
  or   r17, r17, r16
  sda  r17, [r4], 2
  add  r10, r10, 1
  and  r15, r10, 3
  bnz  lay_same
  lwa  r21, [r7], 4
lay_same:
  add  r9, r9, -1
  bnz  lay_next
lay_end:
  lwa  r20, [sp, 0]
  lwa  r21, [sp, 4]
  add  sp, sp, 8
  ret
lay_gap:                    # nothing is here: look for the creature's next pixel,
  mov  r15, r2
  add  r9, r9, -1           # so many are left to look at
lay_four:                   # four at a time, as far as nothing is there,
  add  r14, r9, -4
  bs   lay_one
  lwa  r13, [r2]
  lwa  r14, [r2, 4]
  or   r13, r13, r14
  lwa  r14, [r2, 8]
  or   r13, r13, r14
  lwa  r14, [r2, 12]
  or   r13, r13, r14
  bnz  lay_one
  add  r2, r2, 16
  add  r9, r9, -4
  br   lay_four
lay_one:                    # then one by one,
  add  r9, r9, 0
  bz   lay_end
  lwa  r13, [r2], 4
  add  r9, r9, -1
  add  r13, r13, 0
  bz   lay_one
  add  r9, r9, 1
  sub  r15, r2, r15         # and go there: four times as many as were passed
  add  r5, r5, r15
  add  r6, r6, r15
  lsr  r15, r15, 1
  add  r3, r3, r15
  add  r4, r4, r15
  lsr  r15, r15, 1
  add  r10, r10, r15
  lsr  r15, r10, 2
  lsl  r15, r15, 2
  lwa  r7, [r1, 20]
  add  r7, r7, r15
  lwa  r21, [r7], 4         # the relief of the block there
  br   lay_here
