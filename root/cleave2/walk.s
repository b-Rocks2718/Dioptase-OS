# One row of the picture, for Dioptase: walk_row of raster.h, the largest part of
# all the work the game makes. tools/host/walk_ref.c has the same steps in C with
# the same results, and explains them; the guest test cleave_guest compares the
# pictures of the two. It runs in user mode, writes only to the row's pixels and
# to the two buffers named in struct Row, and calls nothing but loops of span.s.
#
# Routines other than walk_row are called only from this file, with
#   adpc ra, <where to go on>
#   br   <routine>
# and have an interface of their own. All through the file
#   r20  0xFFFFFC00, which leaves the row of a texture address, and
#   r21  1022, which leaves its column
#   r22  0x7FFFFFFF
#   r26  the rays of the current view, laid out as Row.ray
#   r27  struct Row*
# A routine gives back these and sp as they were. It may change r1..r19 and
# r23..r25, but texture, deep and the loops of span.s keep r23..r25 as well.

# struct Row (raster.h)
  .define ROW_OUT 0
  .define ROW_DEPTH 4
  .define ROW_GLOW 8
  .define ROW_Y 12
  .define ROW_VIEW 16
  .define ROW_POLY 20
  .define ROW_THING 24
  .define ROW_REACH 28
  .define ROW_RAY 32
  .define ROW_TEX_LO 56
  .define ROW_TEX_HI 60

# struct Node (render.h). The six walls follow their six numbers 1/D: walls
# relies on it.
  .define NODE_CHILD 4
  .define NODE_KIND 8
  .define NODE_Y0 12
  .define NODE_Y1 16
  .define NODE_NLEFT 20
  .define NODE_NRIGHT 24
  .define NODE_EDGE 28
  .define NODE_VIEW 124
  .define NODE_DOOR_AXIS 128
  .define NODE_DOOR_INV 132
  .define NODE_VEIL 136
  .define NODE_INV 140
  .define NODE_PLANE 164

# struct Plane
  .define PLANE_AXIS 0
  .define PLANE_INV 4
  .define PLANE_DS 8
  .define PLANE_U_AXIS 12
  .define PLANE_V_AXIS 16
  .define PLANE_FAR1 20
  .define PLANE_FAR2 24
  .define PLANE_FAR3 28
  .define PLANE_TEXTURED 32
  .define PLANE_U0 36
  .define PLANE_V0 52

# struct Poly
  .define POLY_BYTES 240
  .define POLY_NLEFT 20
  .define POLY_NRIGHT 24
  .define POLY_EDGE 28
  .define POLY_FILL 124
  .define POLY_COLOR 128
  .define POLY_MIP 132
  .define POLY_R0 136
  .define POLY_RX 148
  .define POLY_RY 160
  .define POLY_INV 176               # in its plane
  .define POLY_DS 180
  .define POLY_TEXTURED 204
  .define POLY_U0 208
  .define POLY_V0 224

# struct View
  .define VIEW_BYTES 36
  .define VIEW_DX 12
  .define VIEW_DY 24

# The entries of a row's list are 472 bytes apart; those of different views
# differ by this:
  .define THING_VIEW 1024

# The frame of node, which walls uses too:
  .define N_RA 0
  .define N_X0 4                     # columns it covers
  .define N_X1 8
  .define N_END 12                   # end of the list of openings
  .define N_HOLE 16                  # the current one
  .define N_AT 20                    # columns up to here are done
  .define N_RAY 24                   # r26 of the outer view, while in an inner one
  .define N_REACH0 28                # columns where walls need depth
  .define N_REACH1 32
  .define N_INNER 36                 # rays of the inner view: 24 bytes
  .define W_RA 60                    # and for walls: its return address,
  .define W_END 64                   # end of the columns,
  .define W_THERE 68                 # wall in the last one and its 1/z there,
  .define W_LAST 72
  .define W_NEXT 76                  # wall after the current one and its 1/z
  .define W_LEAD 80                  # where it begins;
  .define W_PLANE 84                 # wall that is drawn in pieces and its 1/z
  .define W_LAST_PIECE 88            # in the last column
  .define N_STOP 92                  # stands before the list, for sorting: 12 bytes
  .define N_HOLES 104                # openings: left, right, node
  .define N_FULL 320                 # room for 18, MOST_HOLES of walk_ref.c
  .define N_NODE 320                 # the node itself
  .define N_OUT 324                  # where the row goes, while a mirror's wall is drawn
  .define NODE_FRAME 328
  .define NODE_GROW -328

# The frame of things:
  .define T_RA 0
  .define T_X0 4                     # columns to draw in
  .define T_X1 8
  .define T_LIMIT 12                 # entries from here on are of other views
  .define T_LIST 16                  # the current entry
  .define T_POLYS 20                 # where the polygon of entry 0 would be
  .define T_SPARE 24                 # depth that has made room for a stop mark
  .define T_DST 28                   # pixels that a glowing texture goes to
  .define T_N 32
  .define THINGS_FRAME 36
  .define THINGS_GROW -36

  .text
  .align 4
  .global walk_row
# Called from C.
# Inputs: r1 struct Row*, r2 struct Node*, r3 x0, r4 x1.
walk_row:
  add  sp, sp, -48
  swa  ra, [sp, 0]
  swa  r20, [sp, 4]
  swa  r21, [sp, 8]
  swa  r22, [sp, 12]
  swa  r23, [sp, 16]
  swa  r24, [sp, 20]
  swa  r25, [sp, 24]
  swa  r26, [sp, 28]
  swa  r27, [sp, 32]
  swa  r3, [sp, 36]
  swa  r4, [sp, 40]
  lwa  r5, [r2, NODE_VIEW]
  swa  r5, [sp, 44]
  movi r20, 0xFFFFFC00
  movi r21, 1022
  movi r22, 0x7FFFFFFF
  mov  r27, r1
  add  r26, r1, ROW_RAY
  mov  r1, r2
  adpc ra, walk_walls_done
  br   node
walk_walls_done:
  lwa  r2, [sp, 44]
  lwa  r3, [sp, 36]
  lwa  r4, [sp, 40]
  adpc ra, walk_done
  br   things
walk_done:
  lwa  ra, [sp, 0]
  lwa  r20, [sp, 4]
  lwa  r21, [sp, 8]
  lwa  r22, [sp, 12]
  lwa  r23, [sp, 16]
  lwa  r24, [sp, 20]
  lwa  r25, [sp, 24]
  lwa  r26, [sp, 28]
  lwa  r27, [sp, 32]
  add  sp, sp, 48
  ret

# n pixels of a texture.
# Inputs: r1 where they go, r2 n > 0, r3 1/z at the first and r4 at the last of
#   them, r6 doublings of the distance (`fine` in walk_ref.c), r7 r8 r9 the ray components for depth, u and v
#   at the first one, r10 r11 r12 their change per pixel, r13 u0, r14 v0,
#   r15 1/D.
# Changes r1..r5, r7..r12, r16..r19.
#
# r16 is u (Q16 texels) and r17 is v (address with 10 fraction bits), r18 and
# r19 their steps. One pixel takes eight instructions, 32 bytes. Every v that is
# worked out is held between ROW_TEX_LO and ROW_TEX_HI, and those in between lie
# between two of them, so no pixel is read from anywhere else.
texture:
  lsr  r5, r3, 6
  divu r5, r22, r5
  lsl  r5, r5, r6
  mulh r16, r8, r5
  add  r16, r16, r13
  mulh r17, r9, r5
  asr  r17, r17, 6
  add  r17, r17, r14
  lwa  r5, [r27, ROW_TEX_LO]         # held within the memory of textures
  cmp  r17, r5
  cmovl r17, r5
  lwa  r5, [r27, ROW_TEX_HI]
  cmp  r17, r5
  cmovg r17, r5
  cmp  r2, 16
  bge  texture_even                  # 16 >= n
  sub  r5, r4, r3
  bns  texture_change
  sub  r5, r3, r4
texture_change:
  lsr  r5, r5, 8
  mul  r5, r5, r2
  asr  r18, r3, 7
  cmp  r5, r18
  bg   texture_bent

# Equal steps to the last pixel.
texture_even:
  add  r2, r2, -1
  bz   texture_one
  mul  r5, r11, r2
  add  r8, r8, r5
  mul  r5, r12, r2
  add  r9, r9, r5
  lsr  r4, r4, 6
  divu r4, r22, r4
  lsl  r4, r4, r6
  mulh r18, r8, r4
  add  r18, r18, r13
  sub  r18, r18, r16
  div  r18, r18, r2
  mulh r19, r9, r4
  asr  r19, r19, 6
  add  r19, r19, r14
  lwa  r5, [r27, ROW_TEX_LO]
  cmp  r19, r5
  cmovl r19, r5
  lwa  r5, [r27, ROW_TEX_HI]
  cmp  r19, r5
  cmovg r19, r5
  sub  r19, r19, r17
  div  r19, r19, r2
  # First what is more than a multiple of 16: 1 to 16 pixels.
  and  r5, r2, 15
  lsr  r2, r2, 4
  lsl  r5, r5, 5
  adpc r3, texture_last
  sub  r3, r3, r5
  jmp  r3
texture_block:
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
texture_last:
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  add  r2, r2, -1
  bns  texture_block
  ret

texture_one:
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1]
  ret

# The true position every 16 pixels, until 16 or less are left.
texture_bent:
  mov  r5, r4
  lsl  r10, r10, 4
  lsl  r11, r11, 4
  lsl  r12, r12, 4
texture_run:
  add  r7, r7, r10
  add  r8, r8, r11
  add  r9, r9, r12
  mulh r3, r7, r15
  lsr  r3, r3, 6
  divu r3, r22, r3
  lsl  r3, r3, r6
  mulh r18, r8, r3
  add  r18, r18, r13
  sub  r18, r18, r16
  asr  r18, r18, 4
  mulh r19, r9, r3
  asr  r19, r19, 6
  add  r19, r19, r14
  lwa  r4, [r27, ROW_TEX_LO]
  cmp  r19, r4
  cmovl r19, r4
  lwa  r4, [r27, ROW_TEX_HI]
  cmp  r19, r4
  cmovg r19, r4
  sub  r19, r19, r17
  asr  r19, r19, 4
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  and  r3, r17, r20
  lsr  r4, r16, 15
  and  r4, r4, r21
  add  r3, r3, r4
  lda  r4, [r3]
  sda  r4, [r1], 2
  add  r16, r16, r18
  add  r17, r17, r19
  add  r2, r2, -16
  cmp  r2, 16
  bl   texture_run                   # 16 < n
  asr  r11, r11, 4
  asr  r12, r12, 4
  mov  r4, r5
  br   texture_even

# Depths along a wall.
# Inputs: r8 where the first goes, r6 how many > 0, r9 the first, r11 the step.
# Changes r6, r8, r9, r12, r13.
deep:
  and  r12, r6, 15
  lsr  r6, r6, 4
  lsl  r12, r12, 3
  adpc r13, deep_end
  sub  r13, r13, r12
  jmp  r13
deep_block:
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
  swa  r9, [r8], 4
  add  r9, r9, r11
deep_end:
  add  r6, r6, -1
  bns  deep_block
  ret

# The walls of a node.
# Inputs: r23 the node, r16 x0, r17 x1, x0 < x1; sp at the frame of node, where
#   N_REACH0 and N_REACH1 are set.
# Keeps r23.
#
# Which wall is in front in the first column and which in the last?
#   r5 r6, r7 r8, r9 r10  rays there, for each axis
#   r3 r4    largest 1/z so far, first and last column
#   r11 r12  whose it is: the address after its 1/D
walls:
  swa  ra, [sp, W_RA]
  swa  r17, [sp, W_END]
  add  r2, r17, -1
  lwa  r5, [r26, 0]
  lwa  r13, [r26, 4]
  mul  r6, r13, r2
  add  r6, r6, r5
  mul  r13, r13, r16
  add  r5, r5, r13
  lwa  r7, [r26, 8]
  lwa  r13, [r26, 12]
  mul  r8, r13, r2
  add  r8, r8, r7
  mul  r13, r13, r16
  add  r7, r7, r13
  lwa  r9, [r26, 16]
  lwa  r13, [r26, 20]
  mul  r10, r13, r2
  add  r10, r10, r9
  mul  r13, r13, r16
  add  r9, r9, r13
  mov  r3, r0
  mov  r4, r0
  mov  r11, r0
  mov  r12, r0
  add  r1, r23, NODE_INV
  lwa  r13, [r1], 4
  mulh r14, r5, r13
  mulh r13, r6, r13
  cmp  r14, r3
  cmovg r3, r14
  cmovg r11, r1
  cmp  r13, r4
  cmovg r4, r13
  cmovg r12, r1
  lwa  r13, [r1], 4
  mulh r14, r5, r13
  mulh r13, r6, r13
  cmp  r14, r3
  cmovg r3, r14
  cmovg r11, r1
  cmp  r13, r4
  cmovg r4, r13
  cmovg r12, r1
  lwa  r13, [r1], 4
  mulh r14, r7, r13
  mulh r13, r8, r13
  cmp  r14, r3
  cmovg r3, r14
  cmovg r11, r1
  cmp  r13, r4
  cmovg r4, r13
  cmovg r12, r1
  lwa  r13, [r1], 4
  mulh r14, r7, r13
  mulh r13, r8, r13
  cmp  r14, r3
  cmovg r3, r14
  cmovg r11, r1
  cmp  r13, r4
  cmovg r4, r13
  cmovg r12, r1
  lwa  r13, [r1], 4
  mulh r14, r9, r13
  mulh r13, r10, r13
  cmp  r14, r3
  cmovg r3, r14
  cmovg r11, r1
  cmp  r13, r4
  cmovg r4, r13
  cmovg r12, r1
  lwa  r13, [r1], 4
  mulh r14, r9, r13
  mulh r13, r10, r13
  cmp  r14, r3
  cmovg r3, r14
  cmovg r11, r1
  cmp  r13, r4
  cmovg r4, r13
  cmovg r12, r1
  # r1 has come to the walls themselves, and wall d is at r1 + 68 d. Its number
  # ended at r1 - 24 + 4 (d + 1).
  cmp  r11, r12
  bnz  walls_differ
  cmp  r11, r0
  bz   walls_done
  sub  r13, r11, r1
  mul  r13, r13, 17
  add  r1, r1, r13
  add  r1, r1, 340

# One wall in columns r16..r17: r1 struct Plane*, r3 1/z in the first of them
# and r4 in the last.
#   r24 end of the piece that is drawn at once, r25 end of the wall
wall:
  mov  r25, r17
  lwa  r9, [r1, PLANE_AXIS]
  lwa  r15, [r1, PLANE_INV]
  lsl  r9, r9, 3
  add  r9, r9, r26
  lwa  r7, [r9, 0]
  lwa  r10, [r9, 4]
  lwa  r5, [sp, N_REACH0]
  lwa  r6, [sp, N_REACH1]
  cmp  r5, r16
  cmovl r5, r16
  cmp  r6, r17
  cmovg r6, r17
  sub  r6, r6, r5
  bps  wall_depth
wall_pixels:
  lwa  r6, [r1, PLANE_TEXTURED]
  cmp  r6, r0
  bz   wall_black
  mul  r5, r10, r16
  add  r7, r7, r5
  lwa  r5, [r1, PLANE_FAR1]
  cmp  r3, r5
  bl   wall_levels
  cmp  r4, r5
  bl   wall_levels
  # All of it at the finest level.
  lwa  r13, [r1, PLANE_U0]
  lwa  r14, [r1, PLANE_V0]
  mov  r24, r17
# r6 doublings of the distance, r13 u0 and r14 v0 of the level.
wall_piece:
  lwa  r5, [r1, PLANE_U_AXIS]
  lsl  r5, r5, 3
  add  r5, r5, r26
  lwa  r8, [r5, 0]
  lwa  r11, [r5, 4]
  mul  r5, r11, r16
  add  r8, r8, r5
  lwa  r5, [r1, PLANE_V_AXIS]
  lsl  r5, r5, 3
  add  r5, r5, r26
  lwa  r9, [r5, 0]
  lwa  r12, [r5, 4]
  mul  r5, r12, r16
  add  r9, r9, r5
  sub  r2, r17, r16
  lwa  r1, [r27, ROW_OUT]
  lsl  r5, r16, 1
  add  r1, r1, r5
  adpc ra, wall_drawn
  br   texture
wall_drawn:
  cmp  r24, r25
  bnz  wall_next_piece
  lwa  r5, [sp, W_END]
  cmp  r25, r5
  bnz  walls_next
walls_done:
  lwa  ra, [sp, W_RA]
  ret

# Depth is needed from column r5 on for r6 columns.
wall_depth:
  lwa  r8, [r27, ROW_DEPTH]
  lsl  r9, r5, 2
  add  r8, r8, r9
  mul  r9, r10, r5
  add  r9, r9, r7
  mulh r9, r9, r15
  lwa  r11, [r1, PLANE_DS]
  adpc ra, wall_pixels
  br   deep

# A side that is all opening, where nothing was found behind it.
wall_black:
  mov  r24, r17
  sub  r2, r17, r16
  lwa  r1, [r27, ROW_OUT]
  lsl  r5, r16, 1
  add  r1, r1, r5
  mov  r3, r0
  adpc ra, wall_drawn
  br   span_fill

# The wall has a coarser texture level somewhere, from r16 to r17. The level is
# the number of limits that 1/z is below; r5 is the first limit already.
wall_levels:
  lwa  r13, [r1, PLANE_FAR2]
  lwa  r14, [r1, PLANE_FAR3]
  mov  r24, r17
  cmp  r3, r5
  setl r19
  cmp  r3, r13
  setl r2
  add  r19, r19, r2
  cmp  r3, r14
  setl r2
  add  r19, r19, r2                  # in the first column
  cmp  r4, r5
  setl r18
  cmp  r4, r13
  setl r2
  add  r18, r18, r2
  cmp  r4, r14
  setl r2
  add  r18, r18, r2                  # in the last one
  cmp  r18, r19
  bz   wall_level
  # Cut it where the level changes, but not for a sliver at the end.
  sub  r2, r17, r16
  add  r2, r2, -6
  bnps wall_level
  lwa  r8, [r1, PLANE_DS]
  cmp  r8, r0
  setg r9
  sub  r9, r19, r9                   # number of the limit that comes next
  cmp  r9, 1
  cmovz r14, r13
  cmp  r9, r0
  cmovz r14, r5
  sub  r14, r14, r3
  div  r14, r14, r8                  # all ones if the step is 0
  cmp  r14, r2
  bae  wall_level
  swa  r1, [sp, W_PLANE]
  swa  r4, [sp, W_LAST_PIECE]
  add  r24, r16, r14
  add  r24, r24, 1
  mov  r17, r24
  mul  r4, r10, r14
  add  r4, r4, r7
  mulh r4, r4, r15
wall_level:
  lsl  r5, r19, 2
  add  r5, r5, r1
  lwa  r13, [r5, PLANE_U0]
  lwa  r14, [r5, PLANE_V0]
  lwa  r5, [r1, PLANE_TEXTURED]
  sub  r6, r5, r19
  br   wall_piece

wall_next_piece:
  lwa  r1, [sp, W_PLANE]
  lwa  r4, [sp, W_LAST_PIECE]
  mov  r16, r24
  mov  r17, r25
  lwa  r9, [r1, PLANE_AXIS]
  lwa  r15, [r1, PLANE_INV]
  lsl  r9, r9, 3
  add  r9, r9, r26
  lwa  r7, [r9, 0]
  lwa  r10, [r9, 4]
  mul  r5, r10, r16
  add  r7, r7, r5
  mulh r3, r7, r15
  lwa  r5, [r1, PLANE_FAR1]
  br   wall_levels

# Different walls at the two ends. r11 becomes the wall in front in column r16,
# where its 1/z is r3, and r12 the one at the end.
walls_differ:
  cmp  r11, r0
  bz   walls_done
  cmp  r12, r0
  bz   walls_done
  sub  r13, r11, r1
  mul  r13, r13, 17
  add  r13, r13, r1
  add  r11, r13, 340
  sub  r13, r12, r1
  mul  r13, r13, 17
  add  r13, r13, r1
  add  r12, r13, 340
  swa  r12, [sp, W_THERE]
  swa  r4, [sp, W_LAST]
walls_cross:
  mov  r2, r12                       # the one that overtakes it
  lwa  r19, [sp, W_END]
  add  r19, r19, -1
  add  r18, r0, 1
  add  r24, r26, 24
walls_try:
  # Its 1/z in column r16, and from that r17, where it is in front.
  lwa  r5, [r2, PLANE_AXIS]
  lwa  r8, [r2, PLANE_INV]
  lsl  r5, r5, 3
  add  r5, r5, r26
  lwa  r7, [r5, 0]
  lwa  r6, [r5, 4]
  mul  r9, r6, r16
  add  r9, r9, r7
  mulh r9, r9, r8
  sub  r9, r3, r9
  cmovs r9, r0
  lwa  r13, [r2, PLANE_DS]
  lwa  r14, [r11, PLANE_DS]
  sub  r5, r13, r14
  cmovnps r5, r18
  div  r9, r9, r5
  add  r17, r16, r9
  add  r17, r17, 1
  cmp  r17, r19
  cmovg r17, r19
  mul  r4, r6, r17
  add  r4, r4, r7
  mulh r4, r4, r8
  # Is yet another one in front of it there?
  mov  r12, r0
  add  r1, r23, NODE_INV
  mov  r15, r26
walls_axis:
  lwa  r5, [r15], 4
  lwa  r6, [r15], 4
  mul  r6, r6, r17
  add  r5, r5, r6
  lwa  r6, [r1], 4
  mulh r6, r5, r6
  cmp  r6, r4
  bg   walls_ahead_a
walls_a:
  lwa  r6, [r1], 4
  mulh r6, r5, r6
  cmp  r6, r4
  bg   walls_ahead_b
walls_b:
  cmp  r15, r24
  bnz  walls_axis
  cmp  r12, r0
  bz   walls_found
  mov  r2, r12
  br   walls_try

walls_ahead_a:
  adpc ra, walls_a
  br   walls_ahead
walls_ahead_b:
  adpc ra, walls_b
# A wall with 1/z = r6 there, whose 1/D ended at r1. It counts if it is steeper
# than the one before and flatter than the one it is ahead of: the rest is
# rounding.
walls_ahead:
  lwa  r7, [r1, -4]
  cmp  r7, r0
  bz   walls_not_ahead
  add  r7, r23, NODE_PLANE
  sub  r8, r1, r7
  mul  r8, r8, 17
  add  r7, r7, r8
  add  r7, r7, 340
  lwa  r8, [r7, PLANE_DS]
  cmp  r8, r14
  ble  walls_not_ahead
  cmp  r8, r13
  bge  walls_not_ahead
  mov  r4, r6
  mov  r12, r7
walls_not_ahead:
  ret

# The wall r11 ends before column r17, and r2 with 1/z = r4 follows.
walls_found:
  swa  r2, [sp, W_NEXT]
  swa  r4, [sp, W_LEAD]
  mov  r25, r17
  cmp  r17, r16
  ble  walls_next
  mov  r1, r11
  lwa  r5, [r1, PLANE_AXIS]
  lwa  r8, [r1, PLANE_INV]
  lsl  r5, r5, 3
  add  r5, r5, r26
  lwa  r7, [r5, 0]
  lwa  r6, [r5, 4]
  add  r4, r17, -1
  mul  r4, r4, r6
  add  r4, r4, r7
  mulh r4, r4, r8
  # Column r17 lies behind the true crossing. A third wall can be in front of both
  # there and all the way back from it, and yet not in column r17, if r2 is steep.
  # So the column before is looked at, too, unless it is the first one.
  add  r17, r17, -1
  cmp  r17, r16
  ble  walls_alone
  mov  r12, r0
  add  r1, r23, NODE_INV
  mov  r15, r26
walls_before:
  lwa  r5, [r15], 4
  lwa  r6, [r15], 4
  mul  r6, r6, r17
  add  r5, r5, r6
  lwa  r6, [r1], 4
  mulh r6, r5, r6
  cmp  r6, r4
  bg   walls_ahead_c
walls_c:
  lwa  r6, [r1], 4
  mulh r6, r5, r6
  cmp  r6, r4
  bg   walls_ahead_d
walls_d:
  cmp  r15, r24
  bnz  walls_before
  mov  r1, r11
  cmp  r12, r0
  bz   walls_alone
  mov  r2, r12
  br   walls_try
walls_alone:
  mov  r17, r25
  br   wall
walls_ahead_c:
  adpc ra, walls_c
  br   walls_ahead
walls_ahead_d:
  adpc ra, walls_d
  br   walls_ahead
walls_next:
  mov  r16, r25
  lwa  r11, [sp, W_NEXT]
  lwa  r3, [sp, W_LEAD]
  lwa  r12, [sp, W_THERE]
  cmp  r11, r12
  bnz  walls_cross
  mov  r1, r12
  lwa  r4, [sp, W_LAST]
  lwa  r17, [sp, W_END]
  br   wall

# A node with all that is behind its openings.
# Inputs: r1 struct Node*, r3 x0, r4 x1, x0 < x1.
# It calls itself: the main process limits how deep (MAX_NODE_DEPTH in scene.c).
node:
  add  sp, sp, NODE_GROW
  swa  ra, [sp, N_RA]
  swa  r3, [sp, N_X0]
  swa  r4, [sp, N_X1]
  swa  r1, [sp, N_NODE]
  mov  r23, r1
  lwa  r5, [r1, NODE_VIEW]
  lwa  r6, [r27, ROW_REACH]
  lsl  r5, r5, 3
  add  r5, r5, r6
  lwa  r6, [r5, 0]
  lwa  r7, [r5, 4]
  swa  r6, [sp, N_REACH0]
  swa  r7, [sp, N_REACH1]
  # The openings that this row crosses go into a list, from left to right.
  #   r2 opening;  r5 row;  r6 r7 its columns;  r12 end of the list, r15 if full
  add  r12, sp, N_HOLES
  lwa  r2, [r1, NODE_CHILD]
  cmp  r2, r0
  bz   node_listed
  lwa  r5, [r27, ROW_Y]
  lui  r6, 0x80000000
  swa  r6, [sp, N_STOP]
  add  r15, sp, N_FULL
node_opening:
  lwa  r6, [r2, NODE_Y0]
  cmp  r5, r6
  bl   node_opening_next
  lwa  r6, [r2, NODE_Y1]
  cmp  r5, r6
  bge  node_opening_next
  mov  r6, r3
  mov  r7, r4
  lwa  r8, [r2, NODE_NLEFT]
  lwa  r9, [r2, NODE_NRIGHT]
  add  r10, r2, NODE_EDGE
node_left:
  lwa  r11, [r10], 4
  lwa  r13, [r10], 4
  mul  r13, r13, r5
  add  r11, r11, r13
  asr  r11, r11, 12
  cmp  r11, r6
  cmovg r6, r11
  add  r8, r8, -1
  bnz  node_left
node_right:
  lwa  r11, [r10], 4
  lwa  r13, [r10], 4
  mul  r13, r13, r5
  add  r11, r11, r13
  asr  r11, r11, 12
  cmp  r11, r7
  cmovl r7, r11
  add  r9, r9, -1
  bnz  node_right
  cmp  r6, r7
  bge  node_opening_next
  cmp  r12, r15
  bz   node_opening_next
  mov  r8, r12
  add  r12, r12, 12
node_sort:
  lwa  r9, [r8, -12]
  cmp  r9, r6
  ble  node_insert                   # at the latest at N_STOP
  swa  r9, [r8, 0]
  lwa  r9, [r8, -8]
  swa  r9, [r8, 4]
  lwa  r9, [r8, -4]
  swa  r9, [r8, 8]
  add  r8, r8, -12
  br   node_sort
node_insert:
  swa  r6, [r8, 0]
  swa  r7, [r8, 4]
  swa  r2, [r8, 8]
node_opening_next:
  lwa  r2, [r2]
  cmp  r2, r0
  bnz  node_opening
node_listed:
  swa  r12, [sp, N_END]
  # The walls between them.
  #   r24 opening in the list;  r16 columns up to here are done
  mov  r16, r3
  add  r24, sp, N_HOLES
node_gap:
  lwa  r12, [sp, N_END]
  cmp  r24, r12
  bz   node_last_gap
  lwa  r17, [r24, 0]
  cmp  r17, r16
  cmovl r17, r16
  sub  r5, r17, r16
  cmp  r5, 1
  bnz  node_gap_known
  # One stray pixel between two openings is rounding, not wall.
  lwa  r6, [sp, N_X0]
  cmp  r16, r6
  cmovg r17, r16
node_gap_known:
  swa  r17, [r24, 0]
  cmp  r17, r16
  ble  node_gap_done
  swa  r24, [sp, N_HOLE]
  swa  r16, [sp, N_AT]
  adpc ra, node_gap_drawn
  br   walls
node_gap_drawn:
  lwa  r24, [sp, N_HOLE]
  lwa  r16, [sp, N_AT]
node_gap_done:
  lwa  r5, [r24, 4]
  cmp  r5, r16
  cmovg r16, r5
  add  r24, r24, 12
  br   node_gap
node_last_gap:
  lwa  r17, [sp, N_X1]
  cmp  r16, r17
  bge  node_behind
  adpc ra, node_behind
  br   walls
  # What is behind them.
node_behind:
  add  r24, sp, N_HOLES
node_hole:
  lwa  r12, [sp, N_END]
  cmp  r24, r12
  bz   node_done
  lwa  r3, [r24, 0]
  lwa  r4, [r24, 4]
  cmp  r3, r4
  bge  node_hole_next
  lwa  r1, [r24, 8]
  swa  r24, [sp, N_HOLE]
  lwa  r5, [r1, NODE_KIND]
  cmp  r5, 2                         # NODE_CLEFT
  bz   node_cleft
  adpc ra, node_seen
  br   node
node_seen:
  lwa  r24, [sp, N_HOLE]
  lwa  r1, [r24, 8]
  lwa  r5, [r1, NODE_KIND]
  cmp  r5, 1                         # NODE_GLASS
  bnz  node_hole_next
  # Its streaks run down to the left.
  lwa  r3, [r24, 0]
  lwa  r4, [r24, 4]
  sub  r2, r4, r3
  lwa  r1, [r27, ROW_OUT]
  lsl  r5, r3, 1
  add  r1, r1, r5
  lwa  r5, [r27, ROW_Y]
  add  r3, r3, r5
  and  r3, r3, 63
  adpc ra, node_hole_next
  br   span_glaze
node_hole_next:
  add  r24, r24, 12
  br   node_hole
node_done:
  lwa  ra, [sp, N_RA]
  add  sp, sp, NODE_FRAME
  ret

# Through a cleft: another view, with rays and polygons of its own.
node_cleft:
  swa  r26, [sp, N_RAY]
  lwa  r5, [r1, NODE_VIEW]
  mul  r5, r5, VIEW_BYTES
  lwa  r6, [r27, ROW_VIEW]
  add  r5, r5, r6
  lwa  r6, [r27, ROW_Y]
  add  r26, sp, N_INNER
  lwa  r7, [r5, 0]
  lwa  r8, [r5, 24]
  mul  r8, r8, r6
  add  r7, r7, r8
  swa  r7, [r26, 0]
  lwa  r8, [r5, 12]
  swa  r8, [r26, 4]
  lwa  r7, [r5, 4]
  lwa  r8, [r5, 28]
  mul  r8, r8, r6
  add  r7, r7, r8
  swa  r7, [r26, 8]
  lwa  r8, [r5, 16]
  swa  r8, [r26, 12]
  lwa  r7, [r5, 8]
  lwa  r8, [r5, 32]
  mul  r8, r8, r6
  add  r7, r7, r8
  swa  r7, [r26, 16]
  lwa  r8, [r5, 20]
  swa  r8, [r26, 20]
  adpc ra, node_cleft_walls
  br   node
node_cleft_walls:
  lwa  r24, [sp, N_HOLE]
  lwa  r1, [r24, 8]
  lwa  r2, [r1, NODE_VIEW]
  lwa  r3, [r24, 0]
  lwa  r4, [r24, 4]
  adpc ra, node_cleft_things
  br   things
node_cleft_things:
  lwa  r26, [sp, N_RAY]
  lwa  r24, [sp, N_HOLE]
  lwa  r1, [r24, 8]
  lwa  r3, [r1, NODE_VEIL]
  cmp  r3, r0
  bnz  node_mirror
  # To the outer view the cleft is as deep as the wall it is in.
  lwa  r5, [r24, 0]
  lwa  r6, [sp, N_REACH0]
  cmp  r5, r6
  cmovl r5, r6
  lwa  r6, [r24, 4]
  lwa  r7, [sp, N_REACH1]
  cmp  r6, r7
  cmovg r6, r7
  sub  r6, r6, r5
  bnps node_hole_next
  lwa  r1, [r24, 8]
  lwa  r7, [r1, NODE_DOOR_AXIS]
  lwa  r8, [r1, NODE_DOOR_INV]
  lsl  r7, r7, 3
  add  r7, r7, r26
  lwa  r9, [r7, 0]
  lwa  r10, [r7, 4]
  mul  r11, r10, r5
  add  r9, r9, r11
  mulh r9, r9, r8
  mulh r11, r10, r8
  lwa  r8, [r27, ROW_DEPTH]
  lsl  r5, r5, 2
  add  r8, r8, r5
  adpc ra, node_hole_next
  br   deep

# A mirror is a wall that light is added to: what it shows is dimmed to r3
# sixteenths, then the wall is drawn into the spare row, which gives its depth as
# well, and added.
node_mirror:
  lwa  r5, [r24, 0]
  lwa  r6, [r24, 4]
  sub  r2, r6, r5
  lwa  r1, [r27, ROW_OUT]
  swa  r1, [sp, N_OUT]
  lsl  r5, r5, 1
  add  r1, r1, r5
  adpc ra, node_mirror_dimmed
  br   span_veil
node_mirror_dimmed:
  lwa  r5, [r27, ROW_GLOW]
  swa  r5, [r27, ROW_OUT]
  lwa  r23, [sp, N_NODE]
  lwa  r16, [r24, 0]
  lwa  r17, [r24, 4]
  adpc ra, node_mirror_drawn
  br   walls
node_mirror_drawn:
  lwa  r1, [sp, N_OUT]
  swa  r1, [r27, ROW_OUT]
  lwa  r24, [sp, N_HOLE]
  lwa  r5, [r24, 0]
  lwa  r6, [r24, 4]
  sub  r2, r6, r5
  lwa  r3, [r27, ROW_GLOW]
  lsl  r5, r5, 1
  add  r1, r1, r5
  add  r3, r3, r5
  adpc ra, node_hole_next
  br   span_add_row

# The polygons of a view.
# Inputs: r2 number of the view, r3 x0, r4 x1.
things:
  add  sp, sp, THINGS_GROW
  swa  ra, [sp, T_RA]
  swa  r3, [sp, T_X0]
  swa  r4, [sp, T_X1]
  lsl  r2, r2, 10                    # its first possible entry
  lwa  r5, [r27, ROW_THING]
things_find:
  lda  r6, [r5], 472
  cmp  r6, r2
  bl   things_find
  add  r7, r2, THING_VIEW
  swa  r7, [sp, T_LIMIT]
  mul  r8, r2, POLY_BYTES
  lwa  r9, [r27, ROW_POLY]
  sub  r8, r9, r8
  swa  r8, [sp, T_POLYS]
# r6 is an entry and r5 the address of the next one.
things_each:
  lwa  r7, [sp, T_LIMIT]
  cmp  r6, r7
  bge  things_done
  swa  r5, [sp, T_LIST]
  lwa  r8, [sp, T_POLYS]
  mul  r6, r6, POLY_BYTES
  add  r23, r6, r8
  # Its columns r16..r17.
  lwa  r9, [r27, ROW_Y]
  lwa  r16, [sp, T_X0]
  lwa  r17, [sp, T_X1]
  lwa  r5, [r23, POLY_NLEFT]
  lwa  r6, [r23, POLY_NRIGHT]
  add  r7, r23, POLY_EDGE
things_left:
  lwa  r8, [r7], 4
  lwa  r10, [r7], 4
  mul  r10, r10, r9
  add  r8, r8, r10
  asr  r8, r8, 12
  cmp  r8, r16
  cmovg r16, r8
  add  r5, r5, -1
  bnz  things_left
things_right:
  lwa  r8, [r7], 4
  lwa  r10, [r7], 4
  mul  r10, r10, r9
  add  r8, r8, r10
  asr  r8, r8, 12
  cmp  r8, r17
  cmovl r17, r8
  add  r6, r6, -1
  bnz  things_right
  cmp  r16, r17
  bge  things_next
  # In turn: pixels where it is hidden, and pixels where it shows. The depth
  # after its last column makes room for a stop mark: with the least number no
  # search for a hidden pixel goes on there, with the largest no search for one
  # that shows.
  #   r23 polygon;  r24 current depth, r25 the stop mark, as addresses
  #   r5 its ray component along the normal in column 0, r10 change per column
  #   r15 1/D;  r18 change of 1/z per column;  r19 1/z
  lwa  r6, [r27, ROW_DEPTH]
  lsl  r11, r16, 2
  add  r24, r6, r11
  lsl  r11, r17, 2
  add  r25, r6, r11
  lwa  r11, [r25]
  swa  r11, [sp, T_SPARE]
things_again:
  lwa  r5, [r23, POLY_R0]
  lwa  r11, [r23, POLY_RY]
  mul  r11, r11, r9
  add  r5, r5, r11
  lwa  r10, [r23, POLY_RX]
  lwa  r15, [r23, POLY_INV]
  lwa  r18, [r23, POLY_DS]
  mul  r19, r10, r16
  add  r19, r19, r5
  mulh r19, r19, r15
  sub  r19, r19, r18
  lui  r11, 0x80000000
  swa  r11, [r25]
things_hidden:
  add  r19, r19, r18
  lwa  r11, [r24], 4
  cmp  r19, r11
  ble  things_hidden
  add  r24, r24, -4
  cmp  r24, r25
  bz   things_end
  swa  r22, [r25]
  sub  r16, r24, r6
  lsr  r16, r16, 2                   # the column
  mul  r7, r10, r16
  add  r7, r7, r5
  mulh r3, r7, r15
  mov  r19, r3
  mov  r14, r24
  lwa  r13, [r23, POLY_FILL]
  cmp  r13, 2                        # FILL_GLOW, FILL_TEXGLOW, FILL_DARK
  ble  things_glowing                # 2 <= fill
things_solid:
  swa  r19, [r24], 4
  add  r19, r19, r18
  lwa  r11, [r24]
  cmp  r19, r11
  bg   things_solid
  sub  r2, r24, r14
  lsr  r2, r2, 2
  lwa  r1, [r27, ROW_OUT]
  lsl  r11, r16, 1
  add  r1, r1, r11
  adpc ra, things_drawn
  cmp  r13, r0                       # FILL_FLAT
  bnz  things_textured
  lwa  r3, [r23, POLY_COLOR]
  br   span_fill
things_glowing:
  lwa  r11, [r24, 4]!
  add  r19, r19, r18
  cmp  r19, r11
  bg   things_glowing
  sub  r2, r24, r14
  lsr  r2, r2, 2
  lwa  r1, [r27, ROW_OUT]
  lsl  r11, r16, 1
  add  r1, r1, r11
  cmp  r13, 3
  bz   things_texture_glows
  lwa  r3, [r23, POLY_COLOR]
  adpc ra, things_drawn
  bl   span_dark                     # 3 < fill
  br   span_add
things_drawn:
  cmp  r24, r25
  bz   things_end
  lwa  r6, [r27, ROW_DEPTH]
  lwa  r9, [r27, ROW_Y]
  sub  r16, r24, r6
  lsr  r16, r16, 2
  br   things_again
things_end:
  lwa  r11, [sp, T_SPARE]
  swa  r11, [r25]
things_next:
  lwa  r5, [sp, T_LIST]
  lda  r6, [r5], 472
  br   things_each
things_done:
  lwa  ra, [sp, T_RA]
  add  sp, sp, THINGS_FRAME
  ret

# A texture whose light is added: it goes into a row of its own first, where
# its pixels are placed in words as they will be on the picture.
things_texture_glows:
  swa  r1, [sp, T_DST]
  swa  r2, [sp, T_N]
  and  r11, r1, 2
  lwa  r1, [r27, ROW_GLOW]
  add  r1, r1, r11
  adpc ra, things_add_texture
# r1 where it goes, r2 how many pixels, r3 1/z and r7 the ray component along
# the normal at the first, r9 row, r16 column, ra where to go on.
things_textured:
  add  r4, r2, -1
  mul  r4, r4, r10
  add  r4, r4, r7
  mulh r4, r4, r15                   # 1/z at the last pixel
  add  r5, r0, 64                    # never so little that texture() fails
  cmp  r3, r5
  cmovl r3, r5
  cmp  r4, r5
  cmovl r4, r5
  lwa  r8, [r23, POLY_R0 + 4]
  lwa  r5, [r23, POLY_RY + 4]
  mul  r5, r5, r9
  add  r8, r8, r5
  lwa  r11, [r23, POLY_RX + 4]
  mul  r5, r11, r16
  add  r8, r8, r5
  lwa  r17, [r23, POLY_R0 + 8]
  lwa  r5, [r23, POLY_RY + 8]
  mul  r5, r5, r9
  add  r9, r17, r5
  lwa  r12, [r23, POLY_RX + 8]
  mul  r5, r12, r16
  add  r9, r9, r5
  lwa  r5, [r23, POLY_MIP]
  lwa  r6, [r23, POLY_TEXTURED]
  sub  r6, r6, r5
  lsl  r5, r5, 2
  add  r5, r5, r23
  lwa  r13, [r5, POLY_U0]
  lwa  r14, [r5, POLY_V0]
  br   texture
things_add_texture:
  lwa  r1, [sp, T_DST]
  lwa  r2, [sp, T_N]
  and  r11, r1, 2
  lwa  r3, [r27, ROW_GLOW]
  add  r3, r3, r11
  adpc ra, things_drawn
  br   span_add_row
