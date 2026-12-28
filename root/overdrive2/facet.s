# Textured faces: corners to pixels. Written by tools/draw/facets.py; change
# it there. The C of the same steps is in facet.c, and that of
# figure_corners in figure.c. What draws most of a picture fills three pages
# of code, as a core remembers no more than 16 translations.
#
# User mode, or the single core of the bare test, in the process that owns
# rows top_row to end_row of the picture, the depth and the surface buffer.
# Pictures and the tables of span.c are only read. No calls outside, no
# atomics, no TLS. facet_face keeps r20 to r27, ra and bp on the word
# aligned descending stack and clobbers r1 to r19 and the flags. An
# immediate comparison sets the flags for number minus register.
#
# Offsets: struct Vertex (span.h) and struct Face (road_format.h), struct
# Picture (texture.h).
.define V_R 12
.define V_G 16
.define V_B 20
.define V_SX 24
.define V_SY 28
.define V_Q 32
.define V_OUTSIDE 36
.define V_BYTES 40
.define F_TEX 4
.define F_FLAGS 6
.define F_BYTES 24
.define PIECE_FACE 160
.define PIECE_BYTES 184
.define PANE_CORNER 24
.define PANE_SHINY 33
.define PANE_BYTES 36
.define F_U 8
.define F_V 16
.define T_LEVEL 4
.define T_LOG2 20
.define T_FLAGS 24
  .data
  .align 4096
# What the painter looks up all the time, on one page. It is its frame too:
# sp points 256 bytes behind its beginning while faces are painted, with
# room for an interrupt in kernel mode, and the caller's sp waits in it. So
# the painter must not be entered twice; before it calls paint_face it goes
# back to the real stack. Each drawing process has its own copy.
facet_desk:
  .space 1536
  .global span_mist
span_mist:                          # unsigned char[512], span.h
  .space 2560
  .text
pixel.sh0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  ble pixel.sh0.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.sh0.next

  lsr r26, r5, 14
  sda r26, [r2, 0]

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r20

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 0]
  sba r19, [r3, 0]

pixel.sh0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.sh1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  ble pixel.sh1.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.sh1.next

  lsr r26, r5, 14
  sda r26, [r2, 2]

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r21

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 2]
  sba r19, [r3, 1]

pixel.sh1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.sh2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  ble pixel.sh2.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.sh2.next

  lsr r26, r5, 14
  sda r26, [r2, 4]

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r22

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 4]
  sba r19, [r3, 2]

pixel.sh2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.sh3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  ble pixel.sh3.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.sh3.next

  lsr r26, r5, 14
  sda r26, [r2, 6]

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r23

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 6]
  sba r19, [r3, 3]

pixel.sh3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  br pixel.sh0
pixel.mh0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  ble pixel.mh0.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mh0.next

  lsr r26, r5, 14
  sda r26, [r2, 0]

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r20
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 0]
  sba r19, [r3, 0]

pixel.mh0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mh1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  ble pixel.mh1.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mh1.next

  lsr r26, r5, 14
  sda r26, [r2, 2]

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r21
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 2]
  sba r19, [r3, 1]

pixel.mh1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mh2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  ble pixel.mh2.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mh2.next

  lsr r26, r5, 14
  sda r26, [r2, 4]

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r22
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 4]
  sba r19, [r3, 2]

pixel.mh2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mh3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  ble pixel.mh3.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mh3.next

  lsr r26, r5, 14
  sda r26, [r2, 6]

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r23
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 6]
  sba r19, [r3, 3]

pixel.mh3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  br pixel.mh0
pixel.mg0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  bl pixel.mg0.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r20
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 0]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 0]

pixel.mg0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mg1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  bl pixel.mg1.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r21
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 2]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 2]

pixel.mg1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mg2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  bl pixel.mg2.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r22
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 4]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 4]

pixel.mg2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mg3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  bl pixel.mg3.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r23
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 6]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 6]

pixel.mg3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  br pixel.mg0
pixel.mhg0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  bl pixel.mhg0.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mhg0.next

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r20
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 0]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 0]

pixel.mhg0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mhg1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  bl pixel.mhg1.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mhg1.next

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r21
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 2]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 2]

pixel.mhg1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mhg2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  bl pixel.mhg2.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mhg2.next

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r22
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 4]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 4]

pixel.mhg2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.mhg3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  bl pixel.mhg3.next

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  bz pixel.mhg3.next

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r23
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  lda r25, [r1, 6]
  xor r27, r25, r26
  and r27, r27, r19        # 0xeee
  lsr r27, r27, 1
  and r26, r26, r25
  add r26, r26, r27

  sda r26, [r1, 6]

pixel.mhg3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  br pixel.mhg0
pixel.b0:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b0.next
  lba r26, [r3, 0]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b0.next
  lsr r26, r5, 14
  lda r27, [r2, 0]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b0.next
  lda r26, [r1, 0]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 0]
pixel.b0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.b1:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b1.next
  lba r26, [r3, 1]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b1.next
  lsr r26, r5, 14
  lda r27, [r2, 2]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b1.next
  lda r26, [r1, 2]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 2]
pixel.b1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.b2:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b2.next
  lba r26, [r3, 2]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b2.next
  lsr r26, r5, 14
  lda r27, [r2, 4]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b2.next
  lda r26, [r1, 4]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 4]
pixel.b2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.b3:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b3.next
  lba r26, [r3, 3]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b3.next
  lsr r26, r5, 14
  lda r27, [r2, 6]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b3.next
  lda r26, [r1, 6]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 6]
pixel.b3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  add r4, r4, -4
  bns pixel.b.sure0
  add r4, r4, 4
  br pixel.b0
pixel.b.end:
  add r4, r4, 4
  bza ra
  br pixel.b0
pixel.b.sure0:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b.sure0.next
  lba r26, [r3, 0]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b.sure0.next
  lsr r26, r5, 14
  lda r27, [r2, 0]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b.sure0.next
  lda r26, [r1, 0]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 0]
pixel.b.sure0.next:

  add r5, r5, r6
  add r7, r7, r8
pixel.b.sure1:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b.sure1.next
  lba r26, [r3, 1]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b.sure1.next
  lsr r26, r5, 14
  lda r27, [r2, 2]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b.sure1.next
  lda r26, [r1, 2]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 2]
pixel.b.sure1.next:

  add r5, r5, r6
  add r7, r7, r8
pixel.b.sure2:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b.sure2.next
  lba r26, [r3, 2]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b.sure2.next
  lsr r26, r5, 14
  lda r27, [r2, 4]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b.sure2.next
  lda r26, [r1, 4]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 4]
pixel.b.sure2.next:

  add r5, r5, r6
  add r7, r7, r8
pixel.b.sure3:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.b.sure3.next
  lba r26, [r3, 3]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.b.sure3.next
  lsr r26, r5, 14
  lda r27, [r2, 6]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.b.sure3.next
  lda r26, [r1, 6]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  lsl r25, r25, 2
  add r25, r25, r12
  lwa r25, [r25]
  add r26, r26, r25
  and r27, r26, r19
  lsr r25, r27, 4
  sub r27, r27, r25
  or r26, r26, r27

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 6]
pixel.b.sure3.next:

  add r5, r5, r6
  add r7, r7, r8
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  add r4, r4, -4
  bns pixel.b.sure0
  br pixel.b.end
pixel.d0:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.d0.next
  lba r26, [r3, 0]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.d0.next
  lsr r26, r5, 14
  lda r27, [r2, 0]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.d0.next
  lda r26, [r1, 0]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  sub r25, r25, 16
  mul r26, r26, r25
  lsr r26, r26, 4

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 0]
pixel.d0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.d1:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.d1.next
  lba r26, [r3, 1]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.d1.next
  lsr r26, r5, 14
  lda r27, [r2, 2]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.d1.next
  lda r26, [r1, 2]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  sub r25, r25, 16
  mul r26, r26, r25
  lsr r26, r26, 4

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 2]
pixel.d1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.d2:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.d2.next
  lba r26, [r3, 2]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.d2.next
  lsr r26, r5, 14
  lda r27, [r2, 4]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.d2.next
  lda r26, [r1, 4]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  sub r25, r25, 16
  mul r26, r26, r25
  lsr r26, r26, 4

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 4]
pixel.d2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.d3:
  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  cmp r25, r0
  bz pixel.d3.next
  lba r26, [r3, 3]
  and r26, r26, 16           # FACE_ROAD
  bz pixel.d3.next
  lsr r26, r5, 14
  lda r27, [r2, 6]
  sub r27, r27, r26
  lsr r26, r26, 3
  add r26, r26, 3
  add r27, r27, r26
  add r26, r26, r26
  cmp r27, r26
  ba pixel.d3.next
  lda r26, [r1, 6]
  lsl r27, r26, 12
  or r26, r26, r27
  and r26, r26, r24

  sub r25, r25, 16
  mul r26, r26, r25
  lsr r26, r26, 4

  and r26, r26, r24
  lsr r27, r26, 12
  or r26, r26, r27
  sda r26, [r1, 6]
pixel.d3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  br pixel.d0
pane.special:
  # This one is to be cut: paint_three does it, with corners of its own.
  # The same five corners as in pane.next, for the last number of the list.
  lwa r16, [sp, 40]
  lda r16, [r16, -2]
  mul r16, r16, PANE_BYTES
  add r4, r2, r16
  lwa r5, [sp, 4]
  lwa r17, [sp, 32]
  lba r16, [r4, PANE_SHINY]
  cmp r16, r0
  bz pane.plain
  lwa r17, [sp, 56]
pane.plain:
  lda r1, [r4, PANE_CORNER]
  mul r1, r1, V_BYTES
  add r1, r1, r17
  lda r2, [r4, PANE_CORNER + 2]
  mul r2, r2, V_BYTES
  add r2, r2, r17
  lda r3, [r4, PANE_CORNER + 4]
  mul r3, r3, V_BYTES
  add r3, r3, r17
  lwa r19, [sp, 60]

  lwa r18, [sp, 52]
  swa r18, [r19, -4]
  lwa r18, [sp, 40]
  swa r18, [r19, -8]
  lwa r18, [sp, 44]
  swa r18, [r19, -12]
  lwa r18, [sp, 32]
  swa r18, [r19, -16]
  lwa r18, [sp, 56]
  swa r18, [r19, -20]
  lwa r18, [sp, 4]
  swa r18, [r19, -24]
  add sp, r19, -24
  call paint_three
  adpc r19, facet_desk + 256

  lwa r18, [sp, 20]
  swa r18, [r19, 52]
  lwa r18, [sp, 16]
  swa r18, [r19, 40]
  lwa r18, [sp, 12]
  swa r18, [r19, 44]
  lwa r18, [sp, 8]
  swa r18, [r19, 32]
  lwa r18, [sp, 4]
  swa r18, [r19, 56]
  lwa r18, [sp, 0]
  swa r18, [r19, 4]
  add r18, sp, 24
  swa r18, [r19, 60]
  mov sp, r19
  lwa r2, [sp, 52]
  br pane.next
steep.thin:
  # Raise the difference first. t and u are sixteenths of the steps.
  sub r3, r0, r23
  cmovs r3, r23
  or r3, r3, 1
  clz r3, r3
  add r3, r3, -1
  cmp r3, r27
  cmovg r3, r27
  lsl r23, r23, r3
  mulh r23, r23, r19
  sub r3, r27, r3
  cmp r3, 4
  bg steep.x.less          # 4 > v
  add r11, r3, -4
  lsl r11, r23, r11
  br steep.x
steep.x.less:
  sub r11, r3, 4
  asr r11, r23, r11
steep.x:
  lsl r23, r23, r3
  # Raise the difference first. t and u are sixteenths of the steps.
  sub r3, r0, r24
  cmovs r3, r24
  or r3, r3, 1
  clz r3, r3
  add r3, r3, -1
  cmp r3, r27
  cmovg r3, r27
  lsl r24, r24, r3
  mulh r24, r24, r19
  sub r3, r27, r3
  cmp r3, 4
  bg steep.y.less          # 4 > v
  add bp, r3, -4
  lsl bp, r24, bp
  br steep.y
steep.y.less:
  sub bp, r3, 4
  asr bp, r24, bp
steep.y:
  lsl r24, r24, r3
  br steep.placed
steep.close:
  # Where the steps of the haze show, a run stays within one of them or
  # is eight pixels long.
  cmp r16, 3
  bge steep.free
  lsl r25, r6, r16
  add r25, r25, r5
  lsr r25, r25, 14
  lsr r27, r5, 14
  lwa r26, [sp, 80]
  # From 256 on by sixteens, and nothing at all from 4096 on.
  lsr ra, r27, 8
  bz steep.here
  lsr r27, r27, 4
  add r27, r27, 256
steep.here:
  lsr ra, r25, 8
  bz steep.there
  lsr r25, r25, 4
  add r25, r25, 256
steep.there:
  add bp, r0, 512
  mov r22, r0
  cmp r27, bp
  bge steep.near
  add r27, r27, r26
  lba r22, [r27]
steep.near:
  mov r23, r0
  cmp r25, bp
  bge steep.nearer
  add r25, r25, r26
  lba r23, [r25]
steep.nearer:
  cmp r22, r23
  bz steep.free
  add r16, r0, 3
  br steep.free
# Before the first face of a band. No arguments. Clobbers r16 to r19.
  .global facet_begin
facet_begin:
  adpc r19, facet_desk + 256
  lw r18, [g_pic]
  swa r18, [r19, 148]
  lw r18, [g_deep]
  swa r18, [r19, 152]
  lw r18, [top_row]
  swa r18, [r19, 64]
  lw r18, [end_row]
  swa r18, [r19, 68]
  lw r18, [span_close]
  swa r18, [r19, 72]
  lw r18, [span_tables]
  swa r18, [r19, 156]
  lw r18, [span_tables + 12]
  swa r18, [r19, 76]
  adpc r18, span_mist
  swa r18, [r19, 80]
  add r19, r19, 396
  adpc r18, span_pairs
  add r17, r0, 4
begin.row:
  lwa r16, [r18, 0]
  swa r16, [r19], 4
  lwa r16, [r18, 4]
  swa r16, [r19], 4
  lwa r16, [r18, 8]
  swa r16, [r19], 4
  lwa r16, [r18, 12]
  swa r16, [r19], 4
  lwa r16, [r18, 16]
  swa r16, [r19], 4
  lwa r16, [r18, 20]
  swa r16, [r19], 4
  lwa r16, [r18, 24]
  swa r16, [r19], 4
  lwa r16, [r18, 28]
  swa r16, [r19], 4
  add r18, r18, 1056         # PAIR_STRIDE words
  add r17, r17, -1
  bnz begin.row
  ret
# r1 struct Vertex to fill in, r2 how many, more than none, r3 struct
# Moves (figure.c): corners of a pose turned, mixed with those of another
# pose, projected, and lit by the way up that their normals point. Used in
# the crew's preparation, each figure by one hand.
# r1 out, r2 n, r3 m, r4 x, r5 y, r6 z, r7 w, r8 t, r9 u, r10 v, r11 px,
# r12 py, r13 pz, r14 a, r15 b, r16 corner, r17 normals, r18 mix, r19 table,
# r20 focal, r21 mask, r22 top, r23 end, r24 k, r25 most, r26 q, r27 big,
# ra lr, bp lg.
.define M_ORG 36
.define M_FOCAL 48
.define M_A 52
.define M_B 56
.define M_MIX 60
.define M_CORNER 64
.define M_NORMALS 68
.define M_LAMP 72
.define M_WAY 76
  .global figure_corners
figure_corners:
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
  lwa r14, [r3, M_A]
  lwa r15, [r3, M_B]
  lwa r18, [r3, M_MIX]
  lwa r16, [r3, M_CORNER]
  lwa r17, [r3, M_NORMALS]
  lwa r20, [r3, M_FOCAL]
  lwa r19, [r3, M_WAY]
  movi r21, 1023
  lw r22, [top_row]
  lsl r22, r22, 4
  lw r23, [end_row]
  lsl r23, r23, 4
  movi r27, 0x80000000
  add r25, r0, 495
  mov r24, r0
corners.next:
  mov r7, r24
  cmp r16, r0
  bz corners.known
  lsl r7, r24, 1
  add r7, r7, r16
  lda r7, [r7]
  lsl r7, r7, 18           # without the mark of a lens
  lsr r7, r7, 18
corners.known:
  # Normal first: r9 waits with its height until the end.
  add r9, r17, r7
  lba r9, [r9]
  mul r9, r9, 6
  add r9, r9, r19
  lda r9, [r9, 4]
  sxtd r9, r9
  asr r9, r9, 8
  add r9, r9, 204
  push r9
  lsl r7, r7, 2
  add r8, r7, r14
  lwa r8, [r8]
  and r4, r8, r21
  lsr r5, r8, 10
  and r5, r5, r21
  lsr r6, r8, 20
  cmp r15, r0
  bz corners.still
  add r8, r7, r15
  lwa r8, [r8]
  and r9, r8, r21
  sub r9, r9, r4
  mul r9, r9, r18
  asr r9, r9, 8
  add r4, r4, r9
  lsr r9, r8, 10
  and r9, r9, r21
  sub r9, r9, r5
  mul r9, r9, r18
  asr r9, r9, 8
  add r5, r5, r9
  lsr r9, r8, 20
  sub r9, r9, r6
  mul r9, r9, r18
  asr r9, r9, 8
  add r6, r6, r9
corners.still:
  lwa r8, [r3, 0]
  mul r11, r8, r4
  lwa r8, [r3, 4]
  mul r8, r8, r5
  add r11, r11, r8
  lwa r8, [r3, 8]
  mul r8, r8, r6
  add r11, r11, r8
  asr r11, r11, 8
  lwa r8, [r3, M_ORG + 0]
  add r11, r11, r8
  asr r11, r11, 8
  swa r11, [r1, 0]
  lwa r8, [r3, 12]
  mul r12, r8, r4
  lwa r8, [r3, 16]
  mul r8, r8, r5
  add r12, r12, r8
  lwa r8, [r3, 20]
  mul r8, r8, r6
  add r12, r12, r8
  asr r12, r12, 8
  lwa r8, [r3, M_ORG + 4]
  add r12, r12, r8
  asr r12, r12, 8
  swa r12, [r1, 4]
  lwa r8, [r3, 24]
  mul r13, r8, r4
  lwa r8, [r3, 28]
  mul r8, r8, r5
  add r13, r13, r8
  lwa r8, [r3, 32]
  mul r8, r8, r6
  add r13, r13, r8
  asr r13, r13, 8
  lwa r8, [r3, M_ORG + 8]
  add r13, r13, r8
  asr r13, r13, 8
  swa r13, [r1, 8]
  add r10, r0, 16            # BEHIND
  cmp r13, 128              # half a metre
  bg corners.behind
  divu r26, r27, r13
  lsr r8, r26, 24           # at the plane itself a little less, as project_point
  bz corners.far
  movi r26, 0xfffe00
corners.far:
  mul r11, r11, r20
  div r11, r11, r13
  movi r8, 2560
  add r11, r11, r8
  swa r11, [r1, V_SX]
  mul r12, r12, r20
  div r12, r12, r13
  add r12, r12, 1888
  swa r12, [r1, V_SY]
  cmp r11, r0
  setl r10
  add r8, r8, r8
  cmp r11, r8
  setge r8
  lsl r8, r8, 1
  or r10, r10, r8
  cmp r12, r22
  setl r8
  lsl r8, r8, 2
  or r10, r10, r8
  cmp r12, r23
  setge r8
  lsl r8, r8, 3
  or r10, r10, r8
  # The corner of a lens stands a little in front.
  cmp r16, r0
  bz corners.flush
  lsl r8, r24, 1
  add r8, r8, r16
  lda r8, [r8]
  and r8, r8, 0x4000
  bz corners.flush
  lsr r8, r26, 5
  add r26, r26, r8
corners.flush:
  swa r26, [r1, V_Q]
corners.behind:
  swa r10, [r1, V_OUTSIDE]
  pop r9
  lwa r7, [r3, M_LAMP]
  lda r8, [r7, 0]
  sxtd r8, r8
  mul r8, r8, r9
  asr r8, r8, 8
  cmp r8, r25
  cmovg r8, r25
  swa r8, [r1, V_R]
  lda r8, [r7, 2]
  sxtd r8, r8
  mul r8, r8, r9
  asr r8, r8, 8
  cmp r8, r25
  cmovg r8, r25
  swa r8, [r1, V_G]
  lda r8, [r7, 4]
  sxtd r8, r8
  mul r8, r8, r9
  asr r8, r8, 8
  cmp r8, r25
  cmovg r8, r25
  swa r8, [r1, V_B]
  add r1, r1, V_BYTES
  add r24, r24, 1
  cmp r24, r2
  bl corners.next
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
  .align 4096
# Pixels of one run, entered at the column of the first. They return when
# none are left. The picture's colour carries at most ten bits of each
# channel, light above ink, which choose a tone; three doubled tones are
# the place of a colour in the table of haze.
# r1 pic, r2 deep, r3 surf, r4 left, r5 q, r6 dq, r7 uv, r8 duv, r9 light,
# r10 step, r11 map, r12 ink, r13 su, r14 sv, r15 mv, r16 t0, r17 t1,
# r18 haze, r19 mat, r20 n0, r21 n1, r22 n2, r23 n3, r24 bits, r25 a, r26 b,
# r27 c, ra ret.
pixel.s0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  ble pixel.s0.next
  sda r25, [r2, 0]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r20

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 0]
  sba r19, [r3, 0]

pixel.s0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.s1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  ble pixel.s1.next
  sda r25, [r2, 2]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r21

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 2]
  sba r19, [r3, 1]

pixel.s1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.s2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  ble pixel.s2.next
  sda r25, [r2, 4]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r22

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 4]
  sba r19, [r3, 2]

pixel.s2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
pixel.s3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  ble pixel.s3.next
  sda r25, [r2, 6]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r23

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 6]
  sba r19, [r3, 3]

pixel.s3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  add r4, r4, -4
  bns pixel.s.sure0
  add r4, r4, 4
  br pixel.s0
pixel.s.end:
  add r4, r4, 4
  bza ra
  br pixel.s0
pixel.s.sure0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  ble pixel.s.sure0.next
  sda r25, [r2, 0]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r20

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 0]
  sba r19, [r3, 0]

pixel.s.sure0.next:

  add r5, r5, r6
  add r7, r7, r8
pixel.s.sure1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  ble pixel.s.sure1.next
  sda r25, [r2, 2]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r21

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 2]
  sba r19, [r3, 1]

pixel.s.sure1.next:

  add r5, r5, r6
  add r7, r7, r8
pixel.s.sure2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  ble pixel.s.sure2.next
  sda r25, [r2, 4]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r22

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 4]
  sba r19, [r3, 2]

pixel.s.sure2.next:

  add r5, r5, r6
  add r7, r7, r8
pixel.s.sure3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  ble pixel.s.sure3.next
  sda r25, [r2, 6]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]
  or r25, r25, r23

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 6]
  sba r19, [r3, 3]

pixel.s.sure3.next:

  add r5, r5, r6
  add r7, r7, r8
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  add r4, r4, -4
  bns pixel.s.sure0
  br pixel.s.end
pixel.m0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  ble pixel.m0.next
  sda r25, [r2, 0]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r20
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 0]
  sba r19, [r3, 0]

pixel.m0.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.m1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  ble pixel.m1.next
  sda r25, [r2, 2]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r21
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 2]
  sba r19, [r3, 1]

pixel.m1.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.m2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  ble pixel.m2.next
  sda r25, [r2, 4]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r22
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 4]
  sba r19, [r3, 2]

pixel.m2.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.m3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  ble pixel.m3.next
  sda r25, [r2, 6]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r23
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 6]
  sba r19, [r3, 3]

pixel.m3.next:

  add r4, r4, -1
  bza ra

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  add r4, r4, -4
  bns pixel.m.sure0
  add r4, r4, 4
  br pixel.m0
pixel.m.end:
  add r4, r4, 4
  bza ra
  br pixel.m0
pixel.m.sure0:
  lsr r25, r5, 14
  lda r26, [r2, 0]
  cmp r25, r26
  ble pixel.m.sure0.next
  sda r25, [r2, 0]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r20
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 0]
  sba r19, [r3, 0]

pixel.m.sure0.next:

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.m.sure1:
  lsr r25, r5, 14
  lda r26, [r2, 2]
  cmp r25, r26
  ble pixel.m.sure1.next
  sda r25, [r2, 2]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r21
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 2]
  sba r19, [r3, 1]

pixel.m.sure1.next:

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.m.sure2:
  lsr r25, r5, 14
  lda r26, [r2, 4]
  cmp r25, r26
  ble pixel.m.sure2.next
  sda r25, [r2, 4]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r22
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r16
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r16
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r16
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 4]
  sba r19, [r3, 2]

pixel.m.sure2.next:

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
pixel.m.sure3:
  lsr r25, r5, 14
  lda r26, [r2, 6]
  cmp r25, r26
  ble pixel.m.sure3.next
  sda r25, [r2, 6]

  lsr r25, r7, r13
  lsr r26, r7, r14
  and r26, r26, r15
  or r25, r25, r26
  add r25, r25, r11
  lba r25, [r25]
  lsl r25, r25, 2

  add r25, r25, r12
  lwa r25, [r25]

  add r26, r9, r23
  and r26, r26, r24
  or r25, r25, r26

  lsl r26, r25, 21
  lsr r26, r26, 22
  add r26, r26, r17
  lba r26, [r26]
  lsl r27, r25, 11
  lsr r27, r27, 22
  add r27, r27, r17
  lba r27, [r27]
  lsr r25, r25, 21
  add r25, r25, r17
  lba r25, [r25]
  lsl r27, r27, 4
  or r26, r26, r27
  lsl r25, r25, 8
  or r26, r26, r25
  add r26, r26, r18
  lda r26, [r26]

  sda r26, [r1, 6]
  sba r19, [r3, 3]

pixel.m.sure3.next:

  add r5, r5, r6
  add r7, r7, r8
  add r9, r9, r10
  add r1, r1, 8
  add r2, r2, 8
  add r3, r3, 4
  add r4, r4, -4
  bns pixel.m.sure0
  br pixel.m.end
even.row:
  lwa r25, [sp, 84]
  lwa r26, [sp, 92]
  mulh r1, r26, r25
  lwa r26, [sp, 96]
  add r1, r1, r26
  asr r1, r1, 10
  lwa r26, [sp, 88]
  add r25, r25, r26
  swa r25, [sp, 84]
  lwa r25, [sp, 100]
  lwa r26, [sp, 108]
  mulh r2, r26, r25
  lwa r26, [sp, 112]
  add r2, r2, r26
  asr r2, r2, 10
  lwa r26, [sp, 104]
  add r25, r25, r26
  swa r25, [sp, 100]
  cmp r1, r0
  cmovl r1, r0
  add r25, r0, 320
  cmp r2, r25
  cmovg r2, r25
  sub r4, r2, r1
  ble even.next
  lwa r3, [sp, 136]
  lwa r21, [sp, 220]
  mul r21, r21, r3
  lwa r25, [sp, 216]
  add r21, r21, r25
  mul r5, r1, r6
  add r5, r5, r21
  add r25, r4, -1
  mul r25, r25, r6
  add r25, r25, r5
  cmp r25, r5
  cmovl r25, r5
  asr r25, r25, 14
  lwa r26, [sp, 164]     # what lies on glass is seen
  add r25, r25, r26
  lsr r20, r4, 1
  add r20, r20, r1
  mul r26, r3, 320
  add r26, r26, r1
  lsl r26, r26, 1
  lwa r27, [sp, 152]
  add r26, r26, r27
even.four:
  add r4, r4, -4
  bs even.few
  lda r27, [r26]
  cmp r25, r27
  bg even.hit0
  lda r27, [r26, 2]
  cmp r25, r27
  bg even.hit1
  lda r27, [r26, 4]
  cmp r25, r27
  bg even.hit2
  lda r27, [r26, 6]
  cmp r25, r27
  bg even.hit3
  add r26, r26, 8
  add r1, r1, 4
  br even.four
even.few:
  add r4, r4, 4
  bz even.next
even.one:
  lda r27, [r26], 2
  cmp r25, r27
  bg even.seen
  add r1, r1, 1
  add r4, r4, -1
  bnz even.one
  br even.next
even.hit3:
  add r1, r1, 1
  add r4, r4, -1
even.hit2:
  add r1, r1, 1
  add r4, r4, -1
even.hit1:
  add r1, r1, 1
  add r4, r4, -1
even.hit0:
  add r4, r4, 4
even.seen:
  swa r4, [sp, 192]
  mul r5, r1, r6
  add r5, r5, r21
  lwa r7, [sp, 228]
  mul r7, r7, r3
  lwa r25, [sp, 224]
  add r7, r7, r25
  mul r25, r1, r8
  add r7, r7, r25
  lwa r9, [sp, 188]
  lwa r25, [sp, 184]
  cmp r25, r0
  bnz even.dim
  # The light in the middle, which the steps leave to both sides.
  lwa r25, [sp, 240]
  mul r25, r25, r3
  lwa r26, [sp, 232]
  add r25, r25, r26
  lwa r26, [sp, 236]
  mul r26, r26, r20
  add r25, r25, r26
  lwa r9, [sp, 252]
  mul r9, r9, r3
  lwa r26, [sp, 244]
  add r9, r9, r26
  lwa r26, [sp, 248]
  mul r26, r26, r20
  add r9, r9, r26
  lsl r9, r9, 16
  lsr r9, r9, 22
  lsl r9, r9, 11
  lsr r26, r25, 22
  lsl r26, r26, 21
  add r9, r9, r26
  lsl r26, r25, 16
  lsr r26, r26, 22
  lsl r26, r26, 1
  add r9, r9, r26
  sub r26, r20, r1
  mul r26, r26, r10
  sub r9, r9, r26
even.dim:
  mul r25, r20, r6
  add r25, r25, r21
  asr r25, r25, 14
  lwa r26, [sp, 172]
  cmp r26, r0
  bz even.air
  and r27, r26, 1
  bz even.sea
  mul r25, r25, 5
  asr r25, r25, 3
even.sea:
  and r27, r26, 2
  bz even.air
  lsl r25, r25, 2
even.air:
  lwa r18, [sp, 76]
  lsr r27, r25, 12
  bnz even.clear
  lwa r26, [sp, 80]
  lsr r27, r25, 8
  bz even.far
  lsr r25, r25, 4
  add r25, r25, 256
even.far:
  add r25, r25, r26
  lba r25, [r25]
  lsl r25, r25, 13
  add r18, r18, r25
even.clear:
  adpc ra, even.next
  and r27, r1, 3
  sub r25, r1, r27          # the group of four
  mul r26, r3, 320
  add r26, r26, r25
  and r25, r3, 3
  lsl r25, r25, 5
  add r25, r25, sp
  lwa r3, [sp, 156]
  add r3, r3, r26
  lsl r26, r26, 1
  lwa r1, [sp, 148]
  add r1, r1, r26
  lwa r2, [sp, 152]
  add r2, r2, r26
  lwa r20, [r25, 396]
  lwa r16, [r25, 400]
  lwa r21, [r25, 404]
  lwa r17, [r25, 408]
  lwa r22, [r25, 412]
  lwa r23, [r25, 420]
  lwa r25, [sp, 160]
  cmp r25, r0
  bnz even.holes
  cmp r10, r0
  bnz even.moves
  add r20, r20, r9
  and r20, r20, r24
  add r21, r21, r9
  and r21, r21, r24
  add r22, r22, r9
  and r22, r22, r24
  add r23, r23, r9
  and r23, r23, r24
  mul r27, r27, 152
  adpc r25, pixel.s0
  add r25, r25, r27
  jmp r25
even.moves:
  mul r27, r27, 164
  adpc r25, pixel.m0
  add r25, r25, r27
  jmp r25
even.holes:
  cmp r25, 4
  ble even.laid                # 4 <= a
  cmp r25, 2
  ble even.glass               # 2 <= a
  cmp r10, r0
  bnz even.both
  add r20, r20, r9
  and r20, r20, r24
  add r21, r21, r9
  and r21, r21, r24
  add r22, r22, r9
  and r22, r22, r24
  add r23, r23, r9
  and r23, r23, r24
  mul r27, r27, 160
  adpc r25, pixel.sh0
  add r25, r25, r27
  jmp r25
even.both:
  mul r27, r27, 172
  adpc r25, pixel.mh0
  add r25, r25, r27
  jmp r25
even.glass:
  bl even.pane                 # 2 < a: with holes
  mul r27, r27, 180
  adpc r25, pixel.mg0
  add r25, r25, r27
  jmp r25
even.pane:
  mul r27, r27, 184
  adpc r25, pixel.mhg0
  add r25, r25, r27
  jmp r25
even.laid:
  bl even.shadow
  mul r27, r27, 160
  adpc r25, pixel.b0
  add r25, r25, r27
  jmp r25
even.shadow:
  mul r27, r27, 140
  adpc r25, pixel.d0
  add r25, r25, r27
  jmp r25
even.next:
  lwa r25, [sp, 136]
  add r25, r25, 1
  swa r25, [sp, 136]
  lwa r26, [sp, 140]
  cmp r25, r26
  bl even.row
  br even.knee
even.knee:
  lwa r26, [sp, 144]
  cmp r25, r26
  bge paint.over
  swa r26, [sp, 140]
  lwa r27, [sp, 132]
  lwa r26, [sp, 116]
  swa r26, [r27]
  lwa r26, [sp, 120]
  swa r26, [r27, 4]
  lwa r26, [sp, 124]
  swa r26, [r27, 8]
  lwa r26, [sp, 128]
  swa r26, [r27, 12]
  br even.row
  .align 4096
# Three ways in. The first paints faces numbered in a list: r1 their
# corners, r2 the faces of the chunk, r3 the list of shorts, r4 how many,
# r5 the chunk's struct Piece, whose numbers begin at 512 (JOB_FACES). What
# is not for this painter goes to paint_face.
  .global facet_list
facet_list:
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
  adpc r19, facet_desk + 256
  swa sp, [r19, 60]
  mov sp, r19
  swa r1, [sp, 32]
  swa r2, [sp, 36]
  swa r3, [sp, 40]
  swa r4, [sp, 44]
  swa r5, [sp, 48]
  swa r0, [sp, 52]
  br list.next

# r1 corners, r2 a face, r3 its picture: both halves in the rows top_row to
# end_row. Returns in r1 which halves, 1 and 2, reach behind the near plane
# and are left to the caller.
  .global facet_face
facet_face:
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
  adpc r19, facet_desk + 256
  swa sp, [r19, 60]
  mov sp, r19
  swa r0, [sp, 44]
face.begin:
  lda r8, [r2, F_FLAGS]
face.known:
  lba r4, [r2]
  mul r4, r4, V_BYTES
  add r4, r4, r1
  lba r5, [r2, 1]
  mul r5, r5, V_BYTES
  add r5, r5, r1
  lba r6, [r2, 2]
  mul r6, r6, V_BYTES
  add r6, r6, r1
  lba r7, [r2, 3]
  mul r7, r7, V_BYTES
  add r7, r7, r1
half.begin:
  swa r0, [sp, 24]
  swa r0, [sp, 28]
  swa r4, [sp, 12]
  swa r6, [sp, 16]
  swa r7, [sp, 20]
  swa r2, [sp, 0]
  swa r3, [sp, 4]
  swa r8, [sp, 8]
  lwa r10, [r4, V_OUTSIDE]
  lwa r11, [r5, V_OUTSIDE]
  lwa r12, [r6, V_OUTSIDE]
  and r16, r10, r11
  and r16, r16, r12
  bnz half.other
  or r16, r10, r11
  or r16, r16, r12
  and r16, r16, 16           # BEHIND
  bnz half.behind
  # Far rails and signs often fit between the centres of pixels.
  lwa r10, [r4, V_SY]
  lwa r11, [r5, V_SY]
  lwa r12, [r6, V_SY]
  add r16, r10, 7
  asr r16, r16, 4
  add r17, r11, 7
  asr r17, r17, 4
  cmp r17, r16
  bnz half.1.tall
  add r17, r12, 7
  asr r17, r17, 4
  cmp r17, r16
  bz half.other
half.1.tall:
  lwa r13, [r4, V_SX]
  lwa r14, [r5, V_SX]
  lwa r15, [r6, V_SX]
  add r16, r13, 7
  asr r16, r16, 4
  add r17, r14, 7
  asr r17, r17, 4
  cmp r17, r16
  bnz half.1.wide
  add r17, r15, 7
  asr r17, r17, 4
  cmp r17, r16
  bz half.other
half.1.wide:
  and r16, r8, 2        # FACE_BOTH
  bnz facet_paint
  # Most faces turned away end here. Where the products do not fit
  # facet_paint finds out.
  sub r14, r14, r13
  sub r15, r15, r13
  sub r11, r11, r10
  sub r12, r12, r10
  movi r19, 32768
  add r16, r14, r19
  add r17, r15, r19
  or r16, r16, r17
  add r17, r11, r19
  or r16, r16, r17
  add r17, r12, r19
  or r16, r16, r17
  lsr r16, r16, 16
  bnz facet_paint
  mul r16, r14, r12
  mul r17, r11, r15
  cmp r16, r17
  bl half.other
  br facet_paint
# r1 panes of a figure (facet.h), r2 a list of shorts, r3 how many, r4 its
# corners, r5 the same corners as they gleam, r6 its picture.
  .global facet_panes
facet_panes:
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
  adpc r19, facet_desk + 256
  swa sp, [r19, 60]
  mov sp, r19
  swa r1, [sp, 52]
  swa r2, [sp, 40]
  swa r3, [sp, 44]
  swa r4, [sp, 32]
  swa r5, [sp, 56]
  swa r6, [sp, 4]
  mov r2, r1
  br pane.next
# r1 to r3 the corners of a triangle, r4 a face with its flags and texels,
# r5 its picture: one half of a face. Returns r1 = 1 if it must be cut.
  .global facet_three
facet_three:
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
  adpc r19, facet_desk + 256
  swa sp, [r19, 60]
  mov sp, r19
  mov r16, r4
  mov r17, r5
  mov r6, r3
  mov r7, r3
  mov r5, r2
  mov r4, r1
  mov r2, r16
  mov r3, r17
  lda r8, [r2, F_FLAGS]
  swa r0, [sp, 44]
  br half.begin
half.behind:
  add r16, r0, 1
  swa r16, [sp, 24]
  br half.other
paint.half:
  # The other half, unless this was it.
  lwa r16, [sp, 28]
  cmp r16, r0
  bnz half.none
  lwa r6, [sp, 16]
  lwa r7, [sp, 20]
  cmp r6, r7
  bz half.none
  lwa r4, [sp, 12]
  lwa r2, [sp, 0]
  lwa r3, [sp, 4]
  lwa r8, [sp, 8]
half.other:
  cmp r6, r7
  bz half.none
  add r16, r0, 2
  swa r16, [sp, 28]
  mov r5, r6
  mov r6, r7
  lwa r10, [r4, V_OUTSIDE]
  lwa r11, [r5, V_OUTSIDE]
  lwa r12, [r6, V_OUTSIDE]
  and r16, r10, r11
  and r16, r16, r12
  bnz half.none
  or r16, r10, r11
  or r16, r16, r12
  and r16, r16, 16           # BEHIND
  bnz half.behind2
  # Far rails and signs often fit between the centres of pixels.
  lwa r10, [r4, V_SY]
  lwa r11, [r5, V_SY]
  lwa r12, [r6, V_SY]
  add r16, r10, 7
  asr r16, r16, 4
  add r17, r11, 7
  asr r17, r17, 4
  cmp r17, r16
  bnz half.2.tall
  add r17, r12, 7
  asr r17, r17, 4
  cmp r17, r16
  bz half.none
half.2.tall:
  lwa r13, [r4, V_SX]
  lwa r14, [r5, V_SX]
  lwa r15, [r6, V_SX]
  add r16, r13, 7
  asr r16, r16, 4
  add r17, r14, 7
  asr r17, r17, 4
  cmp r17, r16
  bnz half.2.wide
  add r17, r15, 7
  asr r17, r17, 4
  cmp r17, r16
  bz half.none
half.2.wide:
  and r16, r8, 2        # FACE_BOTH
  bnz facet_paint
  # Most faces turned away end here. Where the products do not fit
  # facet_paint finds out.
  sub r14, r14, r13
  sub r15, r15, r13
  sub r11, r11, r10
  sub r12, r12, r10
  movi r19, 32768
  add r16, r14, r19
  add r17, r15, r19
  or r16, r16, r17
  add r17, r11, r19
  or r16, r16, r17
  add r17, r12, r19
  or r16, r16, r17
  lsr r16, r16, 16
  bnz facet_paint
  mul r16, r14, r12
  mul r17, r11, r15
  cmp r16, r17
  bl half.none
  br facet_paint
half.behind2:
  lwa r16, [sp, 24]
  add r16, r16, 2
  swa r16, [sp, 24]
half.none:
  lwa r16, [sp, 44]
  cmp r16, r0
  bz face.last
  lwa r2, [sp, 52]
  cmp r2, r0
  bnz pane.done
  lwa r16, [sp, 24]
  cmp r16, r0
  bnz list.special
list.next:
  lwa r16, [sp, 44]
  add r16, r16, -1
  bs face.last
  swa r16, [sp, 44]
  lwa r17, [sp, 40]
  lda r16, [r17], 2
  swa r17, [sp, 40]
  cmp r16, 512
  ble list.piece             # 512 <= t
  lwa r1, [sp, 32]
  lwa r2, [sp, 36]
  mul r16, r16, F_BYTES
  add r2, r2, r16
  br list.face
list.piece:
  add r16, r16, -512
  mul r16, r16, PIECE_BYTES
  lwa r1, [sp, 48]
  add r1, r1, r16
  add r2, r1, PIECE_FACE
list.face:
  lda r16, [r2, F_TEX]
  lsl r16, r16, 5            # of struct Picture
  adpc r3, g_textures
  add r3, r3, r16
  lda r8, [r2, F_FLAGS]
  and r16, r8, 96       # FACE_FILM and FACE_OLD
  bz face.known
  swa r2, [sp, 0]
  swa r3, [sp, 4]
  swa r1, [sp, 12]
  br list.call
list.special:
  # Not cut yet: there were too many. The corners once more, from the
  # first one of the face.
  lwa r2, [sp, 0]
  lba r16, [r2]
  mul r16, r16, V_BYTES
  lwa r1, [sp, 12]
  sub r1, r1, r16
  lwa r3, [sp, 4]
list.call:
  # paint_face may come back here for the pieces that it cuts.
  lwa r19, [sp, 60]
  lwa r18, [sp, 32]
  swa r18, [r19, -4]
  lwa r18, [sp, 36]
  swa r18, [r19, -8]
  lwa r18, [sp, 40]
  swa r18, [r19, -12]
  lwa r18, [sp, 44]
  swa r18, [r19, -16]
  lwa r18, [sp, 48]
  swa r18, [r19, -20]
  add sp, r19, -20
  call paint_face
  adpc r19, facet_desk + 256
  lwa r18, [sp, 16]
  swa r18, [r19, 32]
  lwa r18, [sp, 12]
  swa r18, [r19, 36]
  lwa r18, [sp, 8]
  swa r18, [r19, 40]
  lwa r18, [sp, 4]
  swa r18, [r19, 44]
  lwa r18, [sp, 0]
  swa r18, [r19, 48]
  add r18, sp, 20
  swa r18, [r19, 60]
  mov sp, r19
  swa r0, [sp, 52]
  br list.next
pane.done:
  lwa r16, [sp, 24]
  cmp r16, r0
  bnz pane.special
pane.next:
  lwa r16, [sp, 44]
  add r16, r16, -1
  bs face.last
  swa r16, [sp, 44]
  lwa r17, [sp, 40]
  lda r16, [r17], 2
  swa r17, [sp, 40]
  mul r16, r16, PANE_BYTES
  add r2, r2, r16
pane.face:
  lwa r3, [sp, 4]
  lwa r17, [sp, 32]
  lba r16, [r2, PANE_SHINY]
  cmp r16, r0
  bz pane.dull
  lwa r17, [sp, 56]
pane.dull:
  lda r4, [r2, PANE_CORNER]
  mul r4, r4, V_BYTES
  add r4, r4, r17
  lda r5, [r2, PANE_CORNER + 2]
  mul r5, r5, V_BYTES
  add r5, r5, r17
  lda r6, [r2, PANE_CORNER + 4]
  mul r6, r6, V_BYTES
  add r6, r6, r17
  mov r7, r6
  lda r8, [r2, F_FLAGS]
  br half.begin
face.last:
  lwa r1, [sp, 24]
  lwa sp, [sp, 60]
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
# One triangle; the frame is there. pa, pb, pc its corners in the order of
# its winding.
facet_paint:
  lwa r23, [sp, 28]
  mov r7, r2
  add r9, r2, 2
  add r9, r9, r23
  add r10, r9, 2
  lwa r11, [r4, V_SY]
  lwa r12, [r5, V_SY]
  lwa r13, [r6, V_SY]
  mov r14, r0
  cmp r11, r12
  ble sort.ab
  mov r23, r11
  mov r11, r12
  mov r12, r23
  mov r23, r4
  mov r4, r5
  mov r5, r23
  mov r23, r7
  mov r7, r9
  mov r9, r23
  xor r14, r14, 1
sort.ab:
  cmp r12, r13
  ble sort.bc
  mov r23, r12
  mov r12, r13
  mov r13, r23
  mov r23, r5
  mov r5, r6
  mov r6, r23
  mov r23, r9
  mov r9, r10
  mov r10, r23
  xor r14, r14, 1
sort.bc:
  cmp r11, r12
  ble sort.ab2
  mov r23, r11
  mov r11, r12
  mov r12, r23
  mov r23, r4
  mov r4, r5
  mov r5, r23
  mov r23, r7
  mov r7, r9
  mov r9, r23
  xor r14, r14, 1
sort.ab2:
  # Rows, before anything else.
  add r22, r11, 7
  asr r22, r22, 4
  cmp r22, r0
  cmovl r22, r0
  lwa r20, [sp, 64]
  cmp r20, r22
  cmovl r20, r22
  add r21, r13, 7
  asr r21, r21, 4
  lwa r23, [sp, 68]
  cmp r21, r23
  cmovg r21, r23
  cmp r20, r21
  bge paint.half
  lwa r15, [r4, V_SX]
  lwa r16, [r5, V_SX]
  sub r16, r16, r15
  lwa r17, [r6, V_SX]
  sub r17, r17, r15
  sub r12, r12, r11
  sub r13, r13, r11
  sub r18, r0, r16
  cmovs r18, r16
  sub r23, r0, r17
  cmovs r23, r17
  cmp r18, r23
  cmovl r18, r23
  cmp r18, r13
  cmovl r18, r13
  swa r18, [sp, 200]
  clz ra, r18
  # Twice the area, exactly or of a large one the upper 29 bits.
  cmp ra, 17                # whether 17 >= e: 16384 or more
  bge area.large
  mul r19, r16, r13
  mul r23, r12, r17
  br area.done
area.large:
  add r23, ra, -2
  lsl r24, r16, r23
  lsl r25, r13, r23
  mulh r19, r24, r25
  lsl r24, r12, r23
  lsl r25, r17, r23
  mulh r23, r24, r25
area.done:
  sub r19, r19, r23
  bz paint.half
  sets r23
  xor r23, r23, r14
  bz area.facing
  and r23, r8, 2        # FACE_BOTH
  bz paint.half
area.facing:
  # The sides. The left one of the two structs is the long side where the
  # area is positive.
  swa r20, [sp, 136]
  swa r21, [sp, 144]
  add r26, sp, 84
  add r27, sp, 100
  cmp r19, r0
  bge side.which
  mov r23, r26
  mov r26, r27
  mov r27, r23
side.which:
  swa r27, [sp, 132]
  lsl r24, r20, 4
  add r24, r24, 8
  sub r24, r24, r11         # sixteenths from the upper corner to the first row
  movi bp, 0x40000000
  div r23, bp, r13
  mul r25, r23, r24
  swa r25, [r26]
  lsl r23, r23, 4
  swa r23, [r26, 4]
  lsl r23, r17, 8
  swa r23, [r26, 8]
  lsl r23, r15, 6
  add r23, r23, 511
  swa r23, [r26, 12]
  # The knee is the first row that crosses the lower short side.
  add r26, r11, r12
  add r26, r26, 7
  asr r26, r26, 4
  cmp r20, r26
  bge side.lower
  swa r23, [r27, 12]
  div r23, bp, r12
  mul r25, r23, r24
  swa r25, [r27]
  lsl r23, r23, 4
  swa r23, [r27, 4]
  lsl r23, r16, 8
  swa r23, [r27, 8]
  cmp r26, r21
  bge side.one
  swa r26, [sp, 140]
  add r27, sp, 116
  lsl r24, r26, 4
  add r24, r24, 8
  sub r24, r24, r11
  br side.second
side.one:
  swa r21, [sp, 140]
  br side.done
side.lower:
  swa r21, [sp, 140]
side.second:
  sub r23, r13, r12
  div r23, bp, r23
  sub r24, r24, r12
  mul r25, r23, r24
  swa r25, [r27]
  lsl r23, r23, 4
  swa r23, [r27, 4]
  sub r23, r17, r16
  lsl r23, r23, 8
  swa r23, [r27, 8]
  add r23, r15, r16
  lsl r23, r23, 6
  add r23, r23, 511
  swa r23, [r27, 12]
side.done:
  swa r0, [sp, 192]
  # Evenly or steeply, see facet.c.
  lwa r14, [r4, V_Q]
  lwa r1, [r5, V_Q]
  lwa r2, [r6, V_Q]
  mov r23, r14              # least
  cmp r23, r1
  cmovg r23, r1
  cmp r23, r2
  cmovg r23, r2
  mov r24, r14              # most
  cmp r24, r1
  cmovl r24, r1
  cmp r24, r2
  cmovl r24, r2
  sub r25, r24, r23          # deep
  movi r26, 1024             # FACET_EVEN
  cmp r18, r26
  bg steep.setup
  sub r26, r0, r19
  cmovs r26, r19
  clz bp, r26
  add r27, ra, 9
  sub r27, r27, bp          # the shift
  cmp r27, 12
  bg steep.setup             # 12 > shift: a splinter
  movi r20, 0x200000
  cmp r25, r20
  bge steep.setup
  lsr r20, r18, 4
  mul r20, r20, r25
  lsl r23, r23, 1
  cmp r20, r23
  bg steep.setup
  lwa r23, [sp, 72]
  cmp r23, r0
  bnz steep.setup
  # r26 is the area without its sign, bp its leading zeros, r25 the
  # difference in depth. The inverse of the triangle in four numbers of
  # fourteen bits.
  lsl r26, r26, bp
  lsr r26, r26, 16
  sub r23, r0, r26
  cmp r19, r0
  cmovl r26, r23
  add r23, ra, -3
  lsl r13, r13, r23
  div r13, r13, r26
  lsl r12, r12, r23
  div r12, r12, r26
  lsl r17, r17, r23
  div r17, r17, r26
  lsl r16, r16, r23
  div r16, r16, r26
  # Where its first pixel lies: column c0 with its centre fx sixteenths to
  # the right, and rows and rest below, from row 0 of the picture.
  lsl r23, r22, 4
  add r23, r23, 8
  sub r23, r23, r11
  and r21, r23, 15
  asr r23, r23, 4
  sub r22, r23, r22
  and r23, r15, 15
  sub r20, r23, 8
  asr r15, r15, 4
  # Nearness, 16384 to one of the depth buffer. Fifteen bits of its
  # differences are enough. r25 is their size.
  clz r11, r25
  sub r11, r11, 17
  cmp r11, r0
  cmovl r11, r0
  sub r26, r1, r14
  asr r26, r26, r11
  sub r18, r2, r14
  asr r18, r18, r11
  add r19, r27, -6
  sub r19, r19, r11
  lsl r25, r14, 6
  add ra, r0, 1
  lsl ra, ra, r19
  lsr ra, ra, 1
  mul r23, r26, r13
  mul r11, r18, r12
  sub r23, r23, r11
  add r23, r23, ra
  asr r23, r23, r19
  mul r24, r18, r16
  mul r11, r26, r17
  sub r24, r24, r11
  add r24, r24, ra
  asr r24, r24, r19
  mul r11, r24, r22
  add r25, r25, r11
  asr r11, r23, 4
  mul r11, r11, r20
  add r25, r25, r11
  asr r11, r24, 4
  mul r11, r11, r21
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  swa r25, [sp, 216]
  swa r24, [sp, 220]
  swa r23, [sp, 204]
  movi r11, 0x804            # CAST_LENS and FACE_GLOW
  and r11, r11, r8
  bz even.worn
  add r23, r0, 256
  add r26, r0, 495
  and r11, r11, 2048
  cmovnz r23, r26
  mov r25, r23
  mov r24, r23
  br even.alike
even.worn:
  lwa r23, [r4, V_R]
  lwa r26, [r5, V_R]
  lwa r18, [r6, V_R]
  lwa r25, [r4, V_G]
  lwa r24, [r4, V_B]
  xor r11, r23, r26
  xor bp, r23, r18
  or r11, r11, bp
  bnz even.lit
  lwa r11, [r5, V_G]
  xor r11, r11, r25
  lwa bp, [r6, V_G]
  xor bp, bp, r25
  or r11, r11, bp
  bnz even.lit
  lwa r11, [r5, V_B]
  xor r11, r11, r24
  lwa bp, [r6, V_B]
  xor bp, bp, r24
  or r11, r11, bp
  bnz even.lit
even.alike:
  # Half units less one, at least one, in three fields.
  add bp, r0, 1
  add r23, r23, r23
  add r23, r23, -1
  cmovs r23, bp
  add r25, r25, r25
  add r25, r25, -1
  cmovs r25, bp
  add r24, r24, r24
  add r24, r24, -1
  cmovs r24, bp
  lsl r25, r25, 10
  add r23, r23, r25
  lsl r24, r24, 20
  add r23, r23, r24
  lsl r23, r23, 1
  swa r23, [sp, 188]
  swa bp, [sp, 184]
  swa r0, [sp, 208]
  br even.flat
even.lit:
  # A small face has one light too, that of its middle.
  lwa r11, [sp, 200]
  add bp, r0, 128           # FACET_SMALL
  cmp r11, bp
  bg even.shades
  lwa r11, [r5, V_R]
  add r23, r23, r11
  lwa r11, [r6, V_R]
  add r23, r23, r11
  mul r23, r23, 85
  lsr r23, r23, 8
  lwa r11, [r5, V_G]
  add r25, r25, r11
  lwa r11, [r6, V_G]
  add r25, r25, r11
  mul r25, r25, 85
  lsr r25, r25, 8
  lwa r11, [r5, V_B]
  add r24, r24, r11
  lwa r11, [r6, V_B]
  add r24, r24, r11
  mul r24, r24, 85
  lsr r24, r24, 8
  br even.alike
even.shades:
  swa r0, [sp, 184]
  add r19, r27, -6
  add ra, r0, 1
  lsl ra, ra, r19
  lsr ra, ra, 1
  lwa r25, [r4, V_R]
  lwa r26, [r5, V_R]
  lwa r18, [r6, V_R]
  add bp, r0, 1
  add r25, r25, r25
  add r25, r25, -1
  cmovs r25, bp
  add r26, r26, r26
  add r26, r26, -1
  cmovs r26, bp
  add r18, r18, r18
  add r18, r18, -1
  cmovs r18, bp
  sub r26, r26, r25
  sub r18, r18, r25
  lsl r25, r25, 6
  add r25, r25, 32
  mul r23, r26, r13
  mul r11, r18, r12
  sub r23, r23, r11
  add r23, r23, ra
  asr r23, r23, r19
  mul r24, r18, r16
  mul r11, r26, r17
  sub r24, r24, r11
  add r24, r24, ra
  asr r24, r24, r19
  mul r11, r24, r22
  add r25, r25, r11
  asr r11, r23, 4
  mul r11, r11, r20
  add r25, r25, r11
  asr r11, r24, 4
  mul r11, r11, r21
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  swa r23, [sp, 236]
  swa r24, [sp, 240]
  swa r25, [sp, 232]
  add r2, r0, 64
  div r1, r23, r2
  lwa r25, [r4, V_G]
  lwa r26, [r5, V_G]
  lwa r18, [r6, V_G]
  add bp, r0, 1
  add r25, r25, r25
  add r25, r25, -1
  cmovs r25, bp
  add r26, r26, r26
  add r26, r26, -1
  cmovs r26, bp
  add r18, r18, r18
  add r18, r18, -1
  cmovs r18, bp
  sub r26, r26, r25
  sub r18, r18, r25
  lsl r25, r25, 6
  add r25, r25, 32
  mul r23, r26, r13
  mul r11, r18, r12
  sub r23, r23, r11
  add r23, r23, ra
  asr r23, r23, r19
  mul r24, r18, r16
  mul r11, r26, r17
  sub r24, r24, r11
  add r24, r24, ra
  asr r24, r24, r19
  mul r11, r24, r22
  add r25, r25, r11
  asr r11, r23, 4
  mul r11, r11, r20
  add r25, r25, r11
  asr r11, r24, 4
  mul r11, r11, r21
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  swa r23, [sp, 248]
  swa r24, [sp, 252]
  swa r25, [sp, 244]
  div r11, r23, r2
  lsl r11, r11, 10
  add r1, r1, r11
  lwa r25, [r4, V_B]
  lwa r26, [r5, V_B]
  lwa r18, [r6, V_B]
  add bp, r0, 1
  add r25, r25, r25
  add r25, r25, -1
  cmovs r25, bp
  add r26, r26, r26
  add r26, r26, -1
  cmovs r26, bp
  add r18, r18, r18
  add r18, r18, -1
  cmovs r18, bp
  sub r26, r26, r25
  sub r18, r18, r25
  lsl r25, r25, 6
  add r25, r25, 32
  mul r23, r26, r13
  mul r11, r18, r12
  sub r23, r23, r11
  add r23, r23, ra
  asr r23, r23, r19
  mul r24, r18, r16
  mul r11, r26, r17
  sub r24, r24, r11
  add r24, r24, ra
  asr r24, r24, r19
  mul r11, r24, r22
  add r25, r25, r11
  asr r11, r23, 4
  mul r11, r11, r20
  add r25, r25, r11
  asr r11, r24, 4
  mul r11, r11, r21
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  div r11, r23, r2
  lsl r11, r11, 20
  add r1, r1, r11
  add r1, r1, r1
  swa r1, [sp, 208]
  lsl r23, r23, 16
  lwa r11, [sp, 236]
  add r23, r23, r11
  swa r23, [sp, 236]
  lsl r24, r24, 16
  lwa r11, [sp, 240]
  add r24, r24, r11
  swa r24, [sp, 240]
  lsl r25, r25, 16
  lwa r11, [sp, 232]
  add r25, r25, r11
  swa r25, [sp, 232]
even.flat:
  # Texels, 65536 to the side of the picture, u in the upper half.
  lwa r11, [sp, 4]
  lwa r11, [r11, T_LOG2]
  sub r1, r11, 11
  sub r19, r27, r1
  add ra, r0, 1
  lsl ra, ra, r19
  lsr ra, ra, 1
  lda r25, [r7, F_U]
  sxtd r25, r25
  lda r26, [r9, F_U]
  sxtd r26, r26
  sub r26, r26, r25
  lda r18, [r10, F_U]
  sxtd r18, r18
  sub r18, r18, r25
  lsl r25, r25, r1
  mul r23, r26, r13
  mul r11, r18, r12
  sub r23, r23, r11
  add r23, r23, ra
  asr r23, r23, r19
  mul r24, r18, r16
  mul r11, r26, r17
  sub r24, r24, r11
  add r24, r24, ra
  asr r24, r24, r19
  mul r11, r24, r22
  add r25, r25, r11
  asr r11, r23, 4
  mul r11, r11, r20
  add r25, r25, r11
  asr r11, r24, 4
  mul r11, r11, r21
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  lsl r23, r23, 16
  swa r23, [sp, 276]
  lsl r24, r24, 16
  swa r24, [sp, 272]
  lsl r25, r25, 16
  swa r25, [sp, 268]
  lda r25, [r7, F_V]
  sxtd r25, r25
  lda r26, [r9, F_V]
  sxtd r26, r26
  sub r26, r26, r25
  lda r18, [r10, F_V]
  sxtd r18, r18
  sub r18, r18, r25
  lsl r25, r25, r1
  mul r23, r26, r13
  mul r11, r18, r12
  sub r23, r23, r11
  add r23, r23, ra
  asr r23, r23, r19
  mul r24, r18, r16
  mul r11, r26, r17
  sub r24, r24, r11
  add r24, r24, ra
  asr r24, r24, r19
  mul r11, r24, r22
  add r25, r25, r11
  asr r11, r23, 4
  mul r11, r11, r20
  add r25, r25, r11
  asr r11, r24, 4
  mul r11, r11, r21
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  lwa r11, [sp, 272]
  add r24, r24, r11
  swa r24, [sp, 228]
  lwa r11, [sp, 268]
  add r25, r25, r11
  swa r25, [sp, 224]
  lwa r11, [sp, 276]
  add r8, r23, r11           # the step to the right stays there
  lwa r26, [sp, 4]
  lwa r12, [r26]
  lwa r25, [sp, 8]
  and r19, r25, 24         # FACE_WET and FACE_ROAD
  lwa r27, [r26, T_FLAGS]
  lsr ra, r27, 9
  and bp, ra, 2            # PICTURE_MIRROR becomes MIRROR_PIXEL
  or r19, r19, bp
  and ra, ra, 1            # PICTURE_POST
  add r24, r0, 1
  and bp, r27, 256          # PICTURE_SEA
  cmovnz r19, r24       # SEA_PIXEL
  lsr bp, bp, 7
  or ra, ra, bp
  swa ra, [sp, 172]
  movi r24, 0x7c1f07c0    # LIGHT_BITS
  # Glass needs a mask for its mixture instead of a material.
  movi bp, 0xeee
  lsr ra, r25, 9
  and ra, ra, 1            # CAST_GLASS
  cmovnz r19, bp
  swa ra, [sp, 164]
  lsl ra, ra, 1
  and r25, r25, 1            # FACE_CLEAR
  add r25, r25, ra
  # What is laid over the road is never hidden, takes its picture as it is
  # and needs masks for channels a byte apart.
  lwa ra, [r26, T_LOG2]
  sub ra, ra, 10
  add bp, r0, 100           # with d a texel and a half
  lsl ra, bp, ra
  lwa r27, [sp, 8]
  and bp, r27, 0x500        # CAST_BEAM and CAST_SHADOW
  bz even.fits
  add r25, r0, 4
  lsr r27, r27, 10
  and r27, r27, 1
  add r25, r25, r27
  movi r19, 0x101010
  movi r24, 0xf0f0f
  movi ra, 65536
  swa ra, [sp, 164]
even.fits:
  swa ra, [sp, 168]
  swa r25, [sp, 160]
  asr r25, r8, 16
  sub r27, r0, r25
  cmovs r27, r25
  sxtd r25, r8
  sub ra, r0, r25
  cmovs ra, r25
  cmp r27, ra
  cmovl r27, ra
  lwa ra, [r26, T_LOG2]
  lwa r25, [sp, 168]
even.mip:
  cmp r27, r25
  ble even.size
  cmp ra, 4
  bge even.size
  add ra, ra, -1
  add r26, r26, 4
  lsr r27, r27, 1
  br even.mip
even.size:
  lwa r11, [r26, T_LEVEL]
  sub r13, ra, 32
  add bp, ra, ra
  sub r14, bp, 16
  add r15, r0, 1
  lsl r15, r15, ra
  add r15, r15, -1
  lsl r15, r15, ra
  lwa r6, [sp, 204]
  lwa r10, [sp, 208]
  br even.row
steep.knee:
  lwa r26, [sp, 144]
  cmp r25, r26
  bge paint.over
  swa r26, [sp, 140]
  lwa r27, [sp, 132]
  lwa r26, [sp, 116]
  swa r26, [r27]
  lwa r26, [sp, 120]
  swa r26, [r27, 4]
  lwa r26, [sp, 124]
  swa r26, [r27, 8]
  lwa r26, [sp, 128]
  swa r26, [r27, 12]
  br steep.row
paint.over:
  # Whoever lays light or rain over these rows asks what reached them.
  lwa r25, [sp, 192]
  cmp r25, r0
  bz paint.half
  lwa r25, [sp, 8]
  lw r26, [band_materials]
  or r26, r26, r25
  sw r26, [band_materials]
  br paint.half
  .align 4096
# From here on a is the farthest corner. t the least, u the most reciprocal
# depth.
steep.setup:
  cmp r1, r14
  bge steep.third
  cmp r1, r2
  bg steep.third
  mov r23, r4
  mov r4, r5
  mov r5, r6
  mov r6, r23
  mov r23, r7
  mov r7, r9
  mov r9, r10
  mov r10, r23
  mov r23, r14
  mov r14, r1
  mov r1, r2
  mov r2, r23
  br steep.turned
steep.third:
  cmp r2, r14
  bge steep.turned
  mov r23, r4
  mov r4, r6
  mov r6, r5
  mov r5, r23
  mov r23, r7
  mov r7, r10
  mov r10, r9
  mov r9, r23
  mov r23, r14
  mov r14, r2
  mov r2, r1
  mov r1, r23
steep.turned:
  clz r24, r24
  add r24, r24, -2
  lsl r14, r14, r24
  lsl r1, r1, r24
  lsl r2, r2, r24
  add r24, r24, -6
  swa r24, [sp, 180]
  # The differences to that corner, raised to at most 30 bits.
  add ra, ra, -3
  lwa r11, [r4, V_SY]
  lwa r15, [r4, V_SX]
  lwa r13, [r6, V_SY]
  sub r13, r13, r11
  lsl r13, r13, ra
  lwa r12, [r5, V_SY]
  sub r12, r12, r11
  lsl r12, r12, ra
  lwa r17, [r6, V_SX]
  sub r17, r17, r15
  lsl r17, r17, ra
  lwa r16, [r5, V_SX]
  sub r16, r16, r15
  lsl r16, r16, ra
  # 2^31 by the area.
  mulh r23, r16, r13
  mulh r24, r12, r17
  sub r23, r23, r24
  sub r24, r0, r23
  cmovs r24, r23
  or r24, r24, 1
  clz r25, r24
  lsl r24, r24, r25
  lsr r24, r24, 16
  movi r26, 0x7fffffff
  div r19, r26, r24
  lsl r19, r19, 14
  sub r24, r0, r19
  cmp r23, r0
  cmovl r19, r24
  add r27, ra, r25
  add r27, r27, -25
  lsl r23, r22, 4
  add r23, r23, 8
  sub r23, r23, r11
  and r21, r23, 15
  asr r23, r23, 4
  sub r22, r23, r22
  and r23, r15, 15
  sub r20, r23, 8
  asr r15, r15, 4
  mov r25, r14
  sub r26, r1, r14
  sub r18, r2, r14
  call steep.plane
  swa r25, [sp, 256]
  swa r24, [sp, 260]
  swa r23, [sp, 264]
  lwa r11, [sp, 180]
  asr r23, r23, r11
  swa r23, [sp, 204]
  lda r25, [r7, F_U]
  lsl r25, r25, 16
  asr r25, r25, 2
  mulh r25, r25, r14
  lda r26, [r9, F_U]
  lsl r26, r26, 16
  asr r26, r26, 2
  mulh r26, r26, r1
  sub r26, r26, r25
  lda r18, [r10, F_U]
  lsl r18, r18, 16
  asr r18, r18, 2
  mulh r18, r18, r2
  sub r18, r18, r25
  call steep.plane
  swa r25, [sp, 268]
  swa r24, [sp, 272]
  swa r23, [sp, 276]
  lda r25, [r7, F_V]
  lsl r25, r25, 16
  asr r25, r25, 2
  mulh r25, r25, r14
  lda r26, [r9, F_V]
  lsl r26, r26, 16
  asr r26, r26, 2
  mulh r26, r26, r1
  sub r26, r26, r25
  lda r18, [r10, F_V]
  lsl r18, r18, 16
  asr r18, r18, 2
  mulh r18, r18, r2
  sub r18, r18, r25
  call steep.plane
  swa r25, [sp, 280]
  swa r24, [sp, 284]
  swa r23, [sp, 288]
  movi r11, 0x804            # CAST_LENS and FACE_GLOW
  and r11, r11, r8
  bz steep.worn
  add r23, r0, 256
  add r26, r0, 495
  and r11, r11, 2048
  cmovnz r23, r26
  mov r25, r23
  mov r24, r23
  br steep.alike
steep.worn:
  lwa r23, [r4, V_R]
  lwa r26, [r5, V_R]
  lwa r18, [r6, V_R]
  lwa r25, [r4, V_G]
  lwa r24, [r4, V_B]
  xor r11, r23, r26
  xor bp, r23, r18
  or r11, r11, bp
  bnz steep.lit
  lwa r11, [r5, V_G]
  xor r11, r11, r25
  lwa bp, [r6, V_G]
  xor bp, bp, r25
  or r11, r11, bp
  bnz steep.lit
  lwa r11, [r5, V_B]
  xor r11, r11, r24
  lwa bp, [r6, V_B]
  xor bp, bp, r24
  or r11, r11, bp
  bnz steep.lit
steep.alike:
  # Half units less one, at least one, in three fields.
  add bp, r0, 1
  add r23, r23, r23
  add r23, r23, -1
  cmovs r23, bp
  add r25, r25, r25
  add r25, r25, -1
  cmovs r25, bp
  add r24, r24, r24
  add r24, r24, -1
  cmovs r24, bp
  lsl r25, r25, 10
  add r23, r23, r25
  lsl r24, r24, 20
  add r23, r23, r24
  lsl r23, r23, 1
  swa r23, [sp, 188]
  swa bp, [sp, 184]
  swa r0, [sp, 208]
  br steep.flat
steep.lit:
  # A small face has one light too, that of its middle.
  lwa r11, [sp, 200]
  add bp, r0, 128           # FACET_SMALL
  cmp r11, bp
  bg steep.shades
  lwa r11, [r5, V_R]
  add r23, r23, r11
  lwa r11, [r6, V_R]
  add r23, r23, r11
  mul r23, r23, 85
  lsr r23, r23, 8
  lwa r11, [r5, V_G]
  add r25, r25, r11
  lwa r11, [r6, V_G]
  add r25, r25, r11
  mul r25, r25, 85
  lsr r25, r25, 8
  lwa r11, [r5, V_B]
  add r24, r24, r11
  lwa r11, [r6, V_B]
  add r24, r24, r11
  mul r24, r24, 85
  lsr r24, r24, 8
  br steep.alike
steep.shades:
  swa r0, [sp, 184]
  movi bp, 0x200000
  lwa r25, [r4, V_R]
  lsl r11, r25, 22
  sub r11, r11, bp
  cmp r25, r0
  cmovnz r25, r11
  mulh r25, r25, r14
  lwa r26, [r5, V_R]
  lsl r11, r26, 22
  sub r11, r11, bp
  cmp r26, r0
  cmovnz r26, r11
  mulh r26, r26, r1
  sub r26, r26, r25
  lwa r18, [r6, V_R]
  lsl r11, r18, 22
  sub r11, r11, bp
  cmp r18, r0
  cmovnz r18, r11
  mulh r18, r18, r2
  sub r18, r18, r25
  call steep.plane
  swa r25, [sp, 292]
  swa r24, [sp, 296]
  swa r23, [sp, 300]
  movi bp, 0x200000
  lwa r25, [r4, V_G]
  lsl r11, r25, 22
  sub r11, r11, bp
  cmp r25, r0
  cmovnz r25, r11
  mulh r25, r25, r14
  lwa r26, [r5, V_G]
  lsl r11, r26, 22
  sub r11, r11, bp
  cmp r26, r0
  cmovnz r26, r11
  mulh r26, r26, r1
  sub r26, r26, r25
  lwa r18, [r6, V_G]
  lsl r11, r18, 22
  sub r11, r11, bp
  cmp r18, r0
  cmovnz r18, r11
  mulh r18, r18, r2
  sub r18, r18, r25
  call steep.plane
  swa r25, [sp, 304]
  swa r24, [sp, 308]
  swa r23, [sp, 312]
  movi bp, 0x200000
  lwa r25, [r4, V_B]
  lsl r11, r25, 22
  sub r11, r11, bp
  cmp r25, r0
  cmovnz r25, r11
  mulh r25, r25, r14
  lwa r26, [r5, V_B]
  lsl r11, r26, 22
  sub r11, r11, bp
  cmp r26, r0
  cmovnz r26, r11
  mulh r26, r26, r1
  sub r26, r26, r25
  lwa r18, [r6, V_B]
  lsl r11, r18, 22
  sub r11, r11, bp
  cmp r18, r0
  cmovnz r18, r11
  mulh r18, r18, r2
  sub r18, r18, r25
  call steep.plane
  swa r25, [sp, 316]
  swa r24, [sp, 320]
  swa r23, [sp, 324]
steep.flat:
  lwa r26, [sp, 4]
  lwa r12, [r26]
  lwa r25, [sp, 8]
  and r19, r25, 24         # FACE_WET and FACE_ROAD
  lwa r27, [r26, T_FLAGS]
  lsr ra, r27, 9
  and bp, ra, 2            # PICTURE_MIRROR becomes MIRROR_PIXEL
  or r19, r19, bp
  and ra, ra, 1            # PICTURE_POST
  add r24, r0, 1
  and bp, r27, 256          # PICTURE_SEA
  cmovnz r19, r24       # SEA_PIXEL
  lsr bp, bp, 7
  or ra, ra, bp
  swa ra, [sp, 172]
  movi r24, 0x7c1f07c0    # LIGHT_BITS
  # Glass needs a mask for its mixture instead of a material.
  movi bp, 0xeee
  lsr ra, r25, 9
  and ra, ra, 1            # CAST_GLASS
  cmovnz r19, bp
  swa ra, [sp, 164]
  lsl ra, ra, 1
  and r25, r25, 1            # FACE_CLEAR
  add r25, r25, ra
  # What is laid over the road is never hidden, takes its picture as it is
  # and needs masks for channels a byte apart.
  lwa ra, [r26, T_LOG2]
  sub ra, ra, 10
  add bp, r0, 100           # with d a texel and a half
  lsl ra, bp, ra
  lwa r27, [sp, 8]
  and bp, r27, 0x500        # CAST_BEAM and CAST_SHADOW
  bz steep.fits
  add r25, r0, 4
  lsr r27, r27, 10
  and r27, r27, 1
  add r25, r25, r27
  movi r19, 0x101010
  movi r24, 0xf0f0f
  movi ra, 65536
  swa ra, [sp, 164]
steep.fits:
  swa ra, [sp, 168]
  swa r25, [sp, 160]
  lwa r25, [r26, T_LOG2]
  sub r25, r25, 14
  swa r25, [sp, 176]
  swa r0, [sp, 392]
  lwa r6, [sp, 204]
  br steep.row

# Steps x and y of a quantity and its value at in column 0 of row 0, from
# its value at the first corner in at and the differences b and c of the
# others to that. Uses t, u and v.
steep.plane:
  mulh r23, r26, r13
  mulh r11, r18, r12
  sub r23, r23, r11
  mulh r24, r18, r16
  mulh r11, r26, r17
  sub r24, r24, r11
  sub r3, r0, r27
  bs steep.thin
  mulh r23, r23, r19
  asr r23, r23, r3
  asr r11, r23, 4
  mulh r24, r24, r19
  asr r24, r24, r3
  asr bp, r24, 4
steep.placed:
  mul r11, r11, r20
  add r25, r25, r11
  mul bp, bp, r21
  add r25, r25, bp
  mul r11, r24, r22
  add r25, r25, r11
  mul r11, r23, r15
  sub r25, r25, r11
  ret
steep.row:
  lwa r25, [sp, 84]
  lwa r26, [sp, 92]
  mulh r1, r26, r25
  lwa r26, [sp, 96]
  add r1, r1, r26
  asr r1, r1, 10
  lwa r26, [sp, 88]
  add r25, r25, r26
  swa r25, [sp, 84]
  lwa r25, [sp, 100]
  lwa r26, [sp, 108]
  mulh r2, r26, r25
  lwa r26, [sp, 112]
  add r2, r2, r26
  asr r2, r2, 10
  lwa r26, [sp, 104]
  add r25, r25, r26
  swa r25, [sp, 100]
  cmp r1, r0
  cmovl r1, r0
  add r25, r0, 320
  cmp r2, r25
  cmovg r2, r25
  sub r4, r2, r1
  ble steep.next
  lwa r3, [sp, 136]
  lwa r21, [sp, 260]
  mul r21, r21, r3
  lwa r25, [sp, 256]
  add r21, r21, r25
  lwa ra, [sp, 264]
  mul r25, ra, r1
  add r21, r21, r25
  add r25, r4, -1
  mul r25, r25, ra
  add r25, r25, r21
  # The nearer end hides the row, the farther one says how long the runs
  # may be.
  mov bp, r25
  cmp bp, r21
  cmovg bp, r21
  cmovl r25, r21
  lwa r26, [sp, 180]
  asr r25, r25, r26
  asr r5, r21, r26
  asr r25, r25, 14
  lwa r26, [sp, 164]
  add r25, r25, r26
  mov r22, r1
  mov r23, r4
  mul r26, r3, 320
  add r26, r26, r1
  lsl r26, r26, 1
  lwa r27, [sp, 152]
  add r26, r26, r27
steep.four:
  add r4, r4, -4
  bs steep.few
  lda r27, [r26]
  cmp r25, r27
  bg steep.hit0
  lda r27, [r26, 2]
  cmp r25, r27
  bg steep.hit1
  lda r27, [r26, 4]
  cmp r25, r27
  bg steep.hit2
  lda r27, [r26, 6]
  cmp r25, r27
  bg steep.hit3
  add r26, r26, 8
  add r1, r1, 4
  br steep.four
steep.few:
  add r4, r4, 4
  bz steep.next
steep.one:
  lda r27, [r26], 2
  cmp r25, r27
  bg steep.seen
  add r1, r1, 1
  add r4, r4, -1
  bnz steep.one
  br steep.next
steep.hit3:
  add r1, r1, 1
  add r4, r4, -1
steep.hit2:
  add r1, r1, 1
  add r4, r4, -1
steep.hit1:
  add r1, r1, 1
  add r4, r4, -1
steep.hit0:
  add r4, r4, 4
steep.seen:
  swa r4, [sp, 192]
  sub r25, r1, r22
  swa r25, [sp, 196]
  mov r1, r22
  mov r4, r23
  sub r25, r0, ra
  cmovs r25, ra
  add r16, r0, 6
  asr r26, bp, 10
  cmp r25, r26
  ble steep.long
  add r16, r0, 5
  asr r26, bp, 8
  cmp r25, r26
  ble steep.long
  add r16, r0, 4
  asr r26, bp, 5
  cmp r25, r26
  ble steep.long
  add r16, r0, 3
steep.long:
  swa r16, [sp, 352]
  lwa r22, [sp, 272]
  mul r22, r22, r3
  lwa r25, [sp, 268]
  add r22, r22, r25
  lwa r25, [sp, 276]
  mul r25, r25, r1
  add r22, r22, r25
  swa r22, [sp, 332]
  lwa r23, [sp, 284]
  mul r23, r23, r3
  lwa r25, [sp, 280]
  add r23, r23, r25
  lwa r25, [sp, 288]
  mul r25, r25, r1
  add r23, r23, r25
  swa r23, [sp, 336]
  mov r20, r21
  clz r9, r20
  add r9, r9, -1
  cmovs r9, r0
  lsl r25, r20, r9
  lsr r25, r25, 15
  or r25, r25, 1
  add r26, r0, -1
  divu r18, r26, r25
  lwa r26, [sp, 176]
  lsl r26, r18, r26
  lsl r22, r22, r9
  mulh r22, r22, r26
  lsl r23, r23, r9
  mulh r23, r23, r26
  swa r22, [sp, 364]
  swa r23, [sp, 368]
  lwa r25, [sp, 184]
  cmp r25, r0
  bnz steep.run
  lwa r26, [sp, 296]
  mul r26, r26, r3
  lwa r25, [sp, 292]
  add r26, r26, r25
  lwa r25, [sp, 300]
  mul r25, r25, r1
  add r26, r26, r25
  swa r26, [sp, 340]
  lsl r26, r26, r9
  mulh r26, r26, r18
  add r26, r26, 8
  swa r26, [sp, 372]
  lwa r26, [sp, 308]
  mul r26, r26, r3
  lwa r25, [sp, 304]
  add r26, r26, r25
  lwa r25, [sp, 312]
  mul r25, r25, r1
  add r26, r26, r25
  swa r26, [sp, 344]
  lsl r26, r26, r9
  mulh r26, r26, r18
  add r26, r26, 8
  swa r26, [sp, 376]
  lwa r26, [sp, 320]
  mul r26, r26, r3
  lwa r25, [sp, 316]
  add r26, r26, r25
  lwa r25, [sp, 324]
  mul r25, r25, r1
  add r26, r26, r25
  swa r26, [sp, 348]
  lsl r26, r26, r9
  mulh r26, r26, r18
  add r26, r26, 8
  swa r26, [sp, 380]
steep.run:
  # From x, y, left, here, q. How far to the next division.
  lwa r16, [sp, 352]
  lwa r25, [sp, 72]
  cmp r25, r0
  bnz steep.close
steep.free:
  add r25, r0, 1
  lsl r25, r25, r16
  cmp r4, r25
  bge steep.reach
  add r25, r4, -1
  clz r25, r25
  sub r16, r25, 32
steep.reach:
  lwa ra, [sp, 264]
  asr r26, r21, 1
steep.half:
  lsl r20, ra, r16
  add r20, r20, r21
  cmp r20, r26
  bge steep.goes
  cmp r16, r0
  bz steep.goes
  add r16, r16, -1
  br steep.half
steep.goes:
  add r17, r0, 1
  lsl r17, r17, r16
  cmp r17, r4
  cmovg r17, r4
  swa r17, [sp, 360]
  swa r16, [sp, 356]
  lwa r7, [sp, 364]
  lwa r8, [sp, 368]
  mov r22, r7
  mov r23, r8
  swa r20, [sp, 328]
  lwa r25, [sp, 276]
  lsl r25, r25, r16
  lwa r26, [sp, 332]
  add r26, r26, r25
  swa r26, [sp, 332]
  lwa r25, [sp, 288]
  lsl r25, r25, r16
  lwa r26, [sp, 336]
  add r26, r26, r25
  swa r26, [sp, 336]
  mov r18, r0
  cmp r20, r0
  ble steep.stands
  lwa r22, [sp, 332]
  lwa r23, [sp, 336]
  clz r9, r20
  add r9, r9, -1
  cmovs r9, r0
  lsl r25, r20, r9
  lsr r25, r25, 15
  or r25, r25, 1
  add r26, r0, -1
  divu r18, r26, r25
  lwa r26, [sp, 176]
  lsl r26, r18, r26
  lsl r22, r22, r9
  mulh r22, r22, r26
  lsl r23, r23, r9
  mulh r23, r23, r26
steep.stands:
  swa r22, [sp, 364]
  swa r23, [sp, 368]
  # Texels at the first pixel and their steps.
  sub r25, r22, r7
  asr r25, r25, r16
  lsl r25, r25, 16
  sub r26, r23, r8
  asr r26, r26, r16
  tncd r27, r8
  lsl r7, r7, 16
  or r7, r7, r27
  add r8, r25, r26
  mov r10, r0
  lwa r25, [sp, 184]
  cmp r25, r0
  bnz steep.dim
  lwa r26, [sp, 324]
  lsl r26, r26, r16
  lwa r25, [sp, 348]
  add r26, r26, r25
  swa r26, [sp, 348]
  lwa r27, [sp, 380]
  mov ra, r27
  cmp r18, r0
  bz steep.stayB
  lsl r26, r26, r9
  mulh r26, r26, r18
  add ra, r26, 8
  swa ra, [sp, 380]
steep.stayB:
  sub ra, ra, r27
  lsr r25, r17, 1
  mul r25, r25, ra
  asr r25, r25, r16
  add r25, r25, r27
  asr r25, r25, 4
  add r26, r0, 16
  lsl r26, r26, r16
  div ra, ra, r26
  mov bp, r25
  mov r10, ra
  lwa r26, [sp, 312]
  lsl r26, r26, r16
  lwa r25, [sp, 344]
  add r26, r26, r25
  swa r26, [sp, 344]
  lwa r27, [sp, 376]
  mov ra, r27
  cmp r18, r0
  bz steep.stayH
  lsl r26, r26, r9
  mulh r26, r26, r18
  add ra, r26, 8
  swa ra, [sp, 376]
steep.stayH:
  sub ra, ra, r27
  lsr r25, r17, 1
  mul r25, r25, ra
  asr r25, r25, r16
  add r25, r25, r27
  asr r25, r25, 4
  add r26, r0, 16
  lsl r26, r26, r16
  div ra, ra, r26
  lsl bp, bp, 10
  add bp, bp, r25
  lsl r10, r10, 10
  add r10, r10, ra
  lwa r26, [sp, 300]
  lsl r26, r26, r16
  lwa r25, [sp, 340]
  add r26, r26, r25
  swa r26, [sp, 340]
  lwa r27, [sp, 372]
  mov ra, r27
  cmp r18, r0
  bz steep.stayR
  lsl r26, r26, r9
  mulh r26, r26, r18
  add ra, r26, 8
  swa ra, [sp, 372]
steep.stayR:
  sub ra, ra, r27
  lsr r25, r17, 1
  mul r25, r25, ra
  asr r25, r25, r16
  add r25, r25, r27
  asr r25, r25, 4
  add r26, r0, 16
  lsl r26, r26, r16
  div ra, ra, r26
  lsl bp, bp, 10
  add bp, bp, r25
  lsl r10, r10, 10
  add r10, r10, ra
  add r10, r10, r10
  add bp, bp, bp
  lsr r25, r17, 1
  mul r25, r25, r10
  sub r9, bp, r25
  br steep.mips
steep.dim:
  lwa r9, [sp, 188]
steep.mips:
  lwa r26, [sp, 4]
  asr r25, r8, 16
  sub r27, r0, r25
  cmovs r27, r25
  sxtd r25, r8
  sub ra, r0, r25
  cmovs ra, r25
  cmp r27, ra
  cmovl r27, ra
  lwa ra, [r26, T_LOG2]
  lwa r25, [sp, 168]
steep.mip:
  cmp r27, r25
  ble steep.size
  cmp ra, 4
  bge steep.size
  add ra, ra, -1
  add r26, r26, 4
  lsr r27, r27, 1
  br steep.mip
steep.size:
  lwa r25, [sp, 392]
  cmp r25, ra
  bz steep.same
  swa ra, [sp, 392]
  lwa r11, [r26, T_LEVEL]
  sub r13, ra, 32
  add bp, ra, ra
  sub r14, bp, 16
  add r15, r0, 1
  lsl r15, r15, ra
  add r15, r15, -1
  lsl r15, r15, ra
steep.same:
  # Leave the state for the next run, if there is one.
  sub r4, r4, r17
  swa r4, [sp, 388]
  add r25, r1, r17
  swa r25, [sp, 384]
  mul r25, r17, r6
  add r25, r25, r5
  swa r25, [sp, 212]
  mov r4, r17
  # What is hidden at the beginning of the row is known.
  lwa r27, [sp, 196]
  cmp r27, r0
  bz steep.shows
  cmp r27, r17
  cmovg r27, r17
  lwa r25, [sp, 196]
  sub r25, r25, r27
  swa r25, [sp, 196]
  sub r4, r4, r27
  bz steep.back
  add r1, r1, r27
  mul r25, r27, r8
  add r7, r7, r25
  mul r25, r27, r10
  add r9, r9, r25
  mul r25, r27, r6
  add r26, r5, r25
  lsr r25, r17, 1
  mul r25, r25, r6
  add r25, r25, r5
  mov r5, r26
  br steep.fog
steep.shows:
  lsr r25, r17, 1
  mul r25, r25, r6
  add r25, r25, r5
steep.fog:
  asr r25, r25, 14
  lwa r26, [sp, 172]
  cmp r26, r0
  bz steep.air
  and r27, r26, 1
  bz steep.sea
  mul r25, r25, 5
  asr r25, r25, 3
steep.sea:
  and r27, r26, 2
  bz steep.air
  lsl r25, r25, 2
steep.air:
  lwa r18, [sp, 76]
  lsr r27, r25, 12
  bnz steep.clear
  lwa r26, [sp, 80]
  lsr r27, r25, 8
  bz steep.far
  lsr r25, r25, 4
  add r25, r25, 256
steep.far:
  add r25, r25, r26
  lba r25, [r25]
  lsl r25, r25, 13
  add r18, r18, r25
steep.clear:
  adpc ra, steep.back
  and r27, r1, 3
  sub r25, r1, r27          # the group of four
  mul r26, r3, 320
  add r26, r26, r25
  and r25, r3, 3
  lsl r25, r25, 5
  add r25, r25, sp
  lwa r3, [sp, 156]
  add r3, r3, r26
  lsl r26, r26, 1
  lwa r1, [sp, 148]
  add r1, r1, r26
  lwa r2, [sp, 152]
  add r2, r2, r26
  lwa r20, [r25, 396]
  lwa r16, [r25, 400]
  lwa r21, [r25, 404]
  lwa r17, [r25, 408]
  lwa r22, [r25, 412]
  lwa r23, [r25, 420]
  lwa r25, [sp, 160]
  cmp r25, r0
  bnz steep.holes
  cmp r10, r0
  bnz steep.moves
  add r20, r20, r9
  and r20, r20, r24
  add r21, r21, r9
  and r21, r21, r24
  add r22, r22, r9
  and r22, r22, r24
  add r23, r23, r9
  and r23, r23, r24
  mul r27, r27, 152
  adpc r25, pixel.s0
  add r25, r25, r27
  jmp r25
steep.moves:
  mul r27, r27, 164
  adpc r25, pixel.m0
  add r25, r25, r27
  jmp r25
steep.holes:
  cmp r25, 4
  ble steep.laid                # 4 <= a
  cmp r25, 2
  ble steep.glass               # 2 <= a
  cmp r10, r0
  bnz steep.both
  add r20, r20, r9
  and r20, r20, r24
  add r21, r21, r9
  and r21, r21, r24
  add r22, r22, r9
  and r22, r22, r24
  add r23, r23, r9
  and r23, r23, r24
  mul r27, r27, 160
  adpc r25, pixel.sh0
  add r25, r25, r27
  jmp r25
steep.both:
  mul r27, r27, 172
  adpc r25, pixel.mh0
  add r25, r25, r27
  jmp r25
steep.glass:
  bl steep.pane                 # 2 < a: with holes
  mul r27, r27, 180
  adpc r25, pixel.mg0
  add r25, r25, r27
  jmp r25
steep.pane:
  mul r27, r27, 184
  adpc r25, pixel.mhg0
  add r25, r25, r27
  jmp r25
steep.laid:
  bl steep.shadow
  mul r27, r27, 160
  adpc r25, pixel.b0
  add r25, r25, r27
  jmp r25
steep.shadow:
  mul r27, r27, 140
  adpc r25, pixel.d0
  add r25, r25, r27
  jmp r25
steep.back:
  lwa r4, [sp, 388]
  cmp r4, r0
  bz steep.next
  lwa r1, [sp, 384]
  lwa r3, [sp, 136]
  lwa r21, [sp, 328]
  lwa r5, [sp, 212]
  br steep.run
steep.next:
  lwa r25, [sp, 136]
  add r25, r25, 1
  swa r25, [sp, 136]
  lwa r26, [sp, 140]
  cmp r25, r26
  bl steep.row
  br steep.knee
