# User-mode voxel figures. Each worker walks its own column of the fan.
# Only its private March is writable here. The pose belongs to models.dat
# and stays unchanged for the entire walk. The C path in model.c is also
# the reference used by the guest self-test.
  .define POSE 0
  .define HERE 4
  .define NEXT_X 8
  .define NEXT_Z 12
  .define DELTA_X 16
  .define DELTA_Z 20
  .define STEP_X 24
  .define STEP_Z 28
  .define LEFT_X 32
  .define LEFT_Z 36
  .define ENTRY 40
  .define EXIT 44
  .define EYE 48
  .define SCALE 52
  .define SIDE 56
  .define SHUTS 60
  .define TOP 64
  .define LOW 68

  .define DEPTH 0
  .define EYE_Y 12
  .define Y0 16
  .define Y1 20
  .define COLOURS 24
  .define SHADE 28
  .define FOG 36
  .define FIRST 0
  .define END_ROW 4
  .define FORWARD 8
  .define SINE 12
  .define COSINE 16
  .define FOCAL 160
  .define CENTRE 118

# Offsets checked against the actual C fields before starting any worker.
  .rodata
  .global figure_layout
figure_layout:
  .fill POSE
  .fill HERE
  .fill NEXT_X
  .fill NEXT_Z
  .fill DELTA_X
  .fill DELTA_Z
  .fill STEP_X
  .fill STEP_Z
  .fill LEFT_X
  .fill LEFT_Z
  .fill ENTRY
  .fill EXIT
  .fill EYE
  .fill SCALE
  .fill SIDE
  .fill SHUTS
  .fill TOP
  .fill LOW
  .fill DEPTH
  .fill EYE_Y
  .fill Y0
  .fill Y1
  .fill COLOURS
  .fill SHADE
  .fill FOG
  .fill FIRST
  .fill END_ROW
  .fill FORWARD
  .fill SINE
  .fill COSINE
  .fill FOCAL
  .fill CENTRE

# r1 March. Return 1 after advancing to a possible hit, 0 without
# writing anything at the edge. Only caller-saved r1-r19 change.
# No calls, stack or TLS. Keep both grid crossings and the remaining
# column counts in registers for the whole stretch of invisible voxels.
  .text
  .global figure_march
figure_march:
  lwa  r2, [r1, HERE]
  lwa  r3, [r1, NEXT_X]
  lwa  r4, [r1, NEXT_Z]
  lwa  r5, [r1, LEFT_X]
  lwa  r6, [r1, LEFT_Z]
  lwa  r7, [r1, DELTA_X]
  lwa  r8, [r1, DELTA_Z]
  lwa  r9, [r1, STEP_X]
  lwa  r10, [r1, STEP_Z]
  lsl  r9, r9, 1            # pose entries are half words
  lsl  r10, r10, 1
  lwa  r11, [r1, EXIT]
figure_march.step:
  cmp  r3, r4
  bge  figure_march.z        # exact corners enter along z first
  mov  r12, r3
  add  r5, r5, -1
  bl   figure_march.end
  add  r3, r3, r7
  add  r2, r2, r9
  add  r13, r0, 1
  jmp  figure_march.test
figure_march.z:
  mov  r12, r4
  add  r6, r6, -1
  bl   figure_march.end
  add  r4, r4, r8
  add  r2, r2, r10
  add  r13, r0, 2
figure_march.test:
  cmp  r12, r11
  bge  figure_march.end
  lda  r14, [r2]
  cmp  r14, r0
  bz   figure_march.step
  lwa  r15, [r1, SHUTS]
  cmp  r15, r0
  bz   figure_march.hit
  lwa  r15, [r1, POSE]
  lsl  r14, r14, 1
  add  r14, r14, r15
  lda  r15, [r14]
  cmp  r15, 1
  bnz  figure_march.hit
  # For a single run, test the two rows bordering what is already
  # covered. r15 and r16 are near and far in the units used by tau.
  lda  r14, [r14, 2]
  lwa  r17, [r1, SCALE]
  lsl  r15, r12, r17
  mov  r16, r3
  cmp  r4, r3
  cmovl r16, r4
  cmp  r16, r11
  cmovg r16, r11
  lsl  r16, r16, r17
  # A closed end has no row to test. Otherwise choose the distance
  # that brings the edge closest to escaping the covered stretch.
  lwa  r17, [r1, TOP]
  movi r18, 0x7fffffff
  cmp  r17, r18
  bz   figure_march.lower
  lsr  r18, r14, 8
  lsl  r18, r18, 16
  lwa  r19, [r1, EYE]
  sub  r18, r18, r19
  mov  r19, r15
  cmp  r18, r0
  cmovl r19, r16
  mulh r17, r19, r17
  lsl  r17, r17, 1
  asr  r19, r15, 11         # same half-pixel allowance as march
  add  r18, r18, r19
  cmp  r18, r17
  bg   figure_march.hit
figure_march.lower:
  lwa  r17, [r1, LOW]
  movi r18, 0x80000001
  cmp  r17, r18
  bz   figure_march.step
  and  r18, r14, 255
  lsl  r18, r18, 16
  lwa  r19, [r1, EYE]
  sub  r18, r18, r19
  mov  r19, r15
  cmp  r18, r0
  cmovg r19, r16
  mulh r17, r19, r17
  lsl  r17, r17, 1
  asr  r19, r15, 11
  sub  r18, r18, r19
  cmp  r18, r17
  bge  figure_march.step
figure_march.hit:
  swa  r2, [r1, HERE]
  swa  r3, [r1, NEXT_X]
  swa  r4, [r1, NEXT_Z]
  swa  r5, [r1, LEFT_X]
  swa  r6, [r1, LEFT_Z]
  swa  r12, [r1, ENTRY]
  swa  r13, [r1, SIDE]
  add  r1, r0, 1
  ret
figure_march.end:
  mov  r1, r0
  ret

# r1 rise, r2 distance in 16.16 voxels, r3 Projection. Return the first
# row below this point in r1. Caller registers only, no stack or TLS.
# Keep the same low bits as FXMUL followed by an arithmetic shift by 9.
  .global figure_row
figure_row:
  lwa  r4, [r3, FORWARD]
  mulh r5, r2, r4
  mul  r2, r2, r4
  lsl  r5, r5, 16
  lsr  r2, r2, 16
  or   r2, r2, r5
  asr  r2, r2, 9
  asr  r1, r1, 9
  lwa  r4, [r3, COSINE]
  lwa  r5, [r3, SINE]
  lwa  r6, [r3, FIRST]
  lwa  r7, [r3, END_ROW]
  mul  r8, r2, r4
  mul  r9, r1, r5
  add  r8, r8, r9
  ble  figure_row.behind
  mul  r1, r1, r4
  mul  r2, r2, r5
  sub  r1, r1, r2
  add  r9, r0, FOCAL
  div  r8, r8, r9
  add  r9, r0, 1
  cmp  r8, r0
  cmovz r8, r9
  div  r1, r1, r8
  sub  r1, r1, CENTRE         # immediate sub means CENTRE - r1
  cmp  r1, r6
  cmovl r1, r6
  cmp  r1, r7
  cmovg r1, r7
  ret
figure_row.behind:
  mov  r1, r7
  cmp  r5, r0
  cmovl r1, r6
  ret

# Grow one side upward or downward. r1 first row, r2 exclusive stop,
# r3 scaled distance, r4 limiting height, r5 Paint, r6 tau, r7 colour,
# r8 depth. Return the first untouched row in r1. Caller registers only,
# no stack or TLS. Each worker owns both output arrays inside this item.
  .global figure_side
figure_side:
  lwa  r10, [r5, DEPTH]
  lwa  r11, [r5, EYE_Y]
  lwa  r12, [r5, Y0]
  lwa  r13, [r5, Y1]
  add  r13, r13, -1
  lwa  r14, [r5, COLOURS]
  sub  r14, r14, r12
  lwa  r15, [r5, SHADE]
  lwa  r16, [r15, 4]
  lwa  r15, [r15]
  lwa  r17, [r5, FOG]
  # Ascending rows stop at h >= high. Descending rows stop at h < low.
  add  r5, r0, -1
  cmp  r1, r2
  bz   figure_side.done
  bg   figure_side.row
  add  r5, r0, 1
figure_side.row:
  lsl  r18, r1, 2
  add  r18, r18, r6
  lwa  r18, [r18]
  mulh r18, r3, r18
  lsl  r18, r18, 1
  cmp  r5, r0
  bg   figure_side.down
  cmp  r18, r4
  bge  figure_side.done
  jmp  figure_side.depth
figure_side.down:
  cmp  r18, r4
  bl   figure_side.done
figure_side.depth:
  # Test depth before looking up a texel. Only the parity of the row
  # being written matters, so one palette load suffices.
  lsl  r9, r1, 1
  add  r19, r8, r9
  lda  r19, [r19]
  cmp  r19, r10
  ble  figure_side.next
  add  r19, r8, r9
  sda  r10, [r19]
  add  r18, r18, r11
  asr  r18, r18, 16
  cmp  r18, r12
  cmovl r18, r12
  cmp  r18, r13
  cmovg r18, r13
  add  r18, r18, r14
  lba  r18, [r18]
  lsl  r18, r18, 1
  mov  r19, r15
  and  r0, r1, 1
  cmovnz r19, r16
  add  r18, r18, r19
  lda  r18, [r18]
  cmp  r17, r0
  bz   figure_side.store
  movi r19, 4095
  and  r18, r18, r19
  lsl  r18, r18, 1
  add  r18, r18, r17
  lda  r18, [r18]
figure_side.store:
  add  r9, r7, r9
  sda  r18, [r9]
figure_side.next:
  add  r1, r1, r5
  cmp  r1, r2
  bnz  figure_side.row
figure_side.done:
  ret
