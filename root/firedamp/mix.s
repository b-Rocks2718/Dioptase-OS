# The inner loops of FIREDAMP's sound, for Dioptase. What they do is described
# in mix.h; tools/host/mix_host.c has the same loops in C with the same results,
# and the guest test firedamp_sound compares the two.
#
# All are leaf routines called from C in user mode (docs/abi.md): arguments in
# r1..r8, r1..r19 free to use, r20..r27 saved by whoever uses them. They touch
# only the memory their arguments point to. Layouts of the structs are in mix.h.

  .text

  .align 4
  .global mix_smooth
# Inputs: r1 int* out, r2 n > 0, r3 struct Reading*.
# r4 fraction, r5 byte, r6 level, r7 slope, r8 r9 step; r14 the bias.
# A sample is b0 + (b1 - b0) * f with 23 bits of f, times 2^23 less the bias:
# (b0 << 23) + (b1 - b0) * f - 2^30, within +-2^30; no step overflows, since
# |b1 - b0| * f < 255 * 2^23. What is added is the high word of the sample
# times level. The step adds its fraction first, and the carry out of it moves
# the byte on with its whole part. Two samples a round; an odd one goes first.
mix_smooth:
  lwa  r4, [r3]
  lwa  r5, [r3, 4]
  lwa  r6, [r3, 8]
  lwa  r7, [r3, 12]
  lwa  r8, [r3, 16]
  lwa  r9, [r3, 20]
  movi r14, -1073741824
  and  r13, r2, 1
  bz   smooth_pairs
  lba  r10, [r5]
  lba  r11, [r5, 1]
  sub  r11, r11, r10
  lsr  r12, r4, 9
  mul  r11, r11, r12
  lsl  r10, r10, 23
  add  r10, r10, r11
  add  r10, r10, r14
  mulh r10, r10, r6
  lwa  r11, [r1]
  add  r11, r11, r10
  swa  r11, [r1], 4
  add  r4, r4, r8
  addc r5, r5, r9
  add  r6, r6, r7
  add  r2, r2, -1
  bz   smooth_done
smooth_pairs:
  lba  r10, [r5]
  lba  r11, [r5, 1]
  sub  r11, r11, r10
  lsr  r12, r4, 9
  mul  r11, r11, r12
  lsl  r10, r10, 23
  add  r10, r10, r11
  add  r10, r10, r14
  mulh r10, r10, r6
  lwa  r11, [r1]
  add  r11, r11, r10
  swa  r11, [r1], 4
  add  r4, r4, r8
  addc r5, r5, r9
  add  r6, r6, r7
  lba  r10, [r5]
  lba  r11, [r5, 1]
  sub  r11, r11, r10
  lsr  r12, r4, 9
  mul  r11, r11, r12
  lsl  r10, r10, 23
  add  r10, r10, r11
  add  r10, r10, r14
  mulh r10, r10, r6
  lwa  r11, [r1]
  add  r11, r11, r10
  swa  r11, [r1], 4
  add  r4, r4, r8
  addc r5, r5, r9
  add  r6, r6, r7
  add  r2, r2, -2
  bnz  smooth_pairs
smooth_done:
  swa  r4, [r3]
  swa  r5, [r3, 4]
  swa  r6, [r3, 8]
  ret

  .align 4
  .global mix_rough
# Inputs: r1 int* out, r2 n > 0, r3 struct Reading*. The byte it is at,
# (b0 - 128) << 23, at the scale of mix_smooth.
mix_rough:
  lwa  r4, [r3]
  lwa  r5, [r3, 4]
  lwa  r6, [r3, 8]
  lwa  r7, [r3, 12]
  lwa  r8, [r3, 16]
  lwa  r9, [r3, 20]
rough_loop:
  lba  r10, [r5]
  add  r10, r10, -128
  lsl  r10, r10, 23
  mulh r10, r10, r6
  lwa  r11, [r1]
  add  r11, r11, r10
  swa  r11, [r1], 4
  add  r4, r4, r8
  addc r5, r5, r9
  add  r6, r6, r7
  add  r2, r2, -1
  bnz  rough_loop
  swa  r4, [r3]
  swa  r5, [r3, 4]
  swa  r6, [r3, 8]
  ret

  .align 4
  .global mix_pole
# Inputs: r1 int* out, r2 int* in, r3 n (even), r4 struct Pole*.
# y = (a*x + b*y1 + c*y2) with 29 fraction bits in a, b and c. Two samples at a
# time, so that y1 and y2 trade places instead of moving.
mix_pole:
  lwa  r5, [r4]
  lwa  r6, [r4, 4]
  lwa  r7, [r4, 8]
  lwa  r8, [r4, 12]
  lwa  r9, [r4, 16]
pole_loop:
  lwa  r10, [r2], 4
  mulh r11, r8, r6
  mulh r9, r9, r7
  mulh r10, r10, r5
  add  r9, r9, r11
  add  r9, r9, r10
  lsl  r9, r9, 3
  swa  r9, [r1], 4
  lwa  r10, [r2], 4
  mulh r11, r9, r6
  mulh r8, r8, r7
  mulh r10, r10, r5
  add  r8, r8, r11
  add  r8, r8, r10
  lsl  r8, r8, 3
  swa  r8, [r1], 4
  add  r3, r3, -2
  bnz  pole_loop
  swa  r8, [r4, 12]
  swa  r9, [r4, 16]
  ret

  .align 4
  .global mix_pole_add
# Inputs: r1 int* out, r2 int* in, r3 n (even), r4 struct Pole*. The same, added.
mix_pole_add:
  lwa  r5, [r4]
  lwa  r6, [r4, 4]
  lwa  r7, [r4, 8]
  lwa  r8, [r4, 12]
  lwa  r9, [r4, 16]
pole_add_loop:
  lwa  r10, [r2], 4
  mulh r11, r8, r6
  mulh r9, r9, r7
  mulh r10, r10, r5
  add  r9, r9, r11
  add  r9, r9, r10
  lwa  r11, [r1]
  lsl  r9, r9, 3
  add  r11, r11, r9
  swa  r11, [r1], 4
  lwa  r10, [r2], 4
  mulh r11, r9, r6
  mulh r8, r8, r7
  mulh r10, r10, r5
  add  r8, r8, r11
  add  r8, r8, r10
  lwa  r11, [r1]
  lsl  r8, r8, 3
  add  r11, r11, r8
  swa  r11, [r1], 4
  add  r3, r3, -2
  bnz  pole_add_loop
  swa  r8, [r4, 12]
  swa  r9, [r4, 16]
  ret

  .align 4
  .global mix_pair
# Inputs: r1 int* buf, r2 n (even), r3 struct Pair*.
# r4..r8 k bz cz bp cp;  r9 r10 x1 x2;  r11 r12 y1 y2
mix_pair:
  lwa  r4, [r3]
  lwa  r5, [r3, 4]
  lwa  r6, [r3, 8]
  lwa  r7, [r3, 12]
  lwa  r8, [r3, 16]
  lwa  r9, [r3, 20]
  lwa  r10, [r3, 24]
  lwa  r11, [r3, 28]
  lwa  r12, [r3, 32]
pair_loop:
  lwa  r13, [r1]
  mulh r14, r9, r5
  mulh r10, r10, r6
  asr  r15, r13, 3
  add  r14, r14, r10
  add  r14, r14, r15
  lsl  r14, r14, 3
  mulh r14, r14, r4
  mulh r15, r11, r7
  mulh r12, r12, r8
  add  r14, r14, r15
  add  r12, r12, r14
  lsl  r12, r12, 3
  swa  r12, [r1], 4
  # x2 <- x1 <- x and y2 <- y1 <- y, by using r13/r9 and r12/r11 in turn
  lwa  r10, [r1]
  mulh r14, r13, r5
  mulh r9, r9, r6
  asr  r15, r10, 3
  add  r14, r14, r9
  add  r14, r14, r15
  lsl  r14, r14, 3
  mulh r14, r14, r4
  mulh r15, r12, r7
  mulh r11, r11, r8
  add  r14, r14, r15
  add  r11, r11, r14
  lsl  r11, r11, 3
  swa  r11, [r1], 4
  mov  r9, r10
  mov  r10, r13
  add  r2, r2, -2
  bnz  pair_loop
  swa  r9, [r3, 20]
  swa  r10, [r3, 24]
  swa  r11, [r3, 28]
  swa  r12, [r3, 32]
  ret

  .align 4
  .global mix_noise
# Inputs: r1 int* out, r2 n > 0, r3 seed, r4 level, r5 its change per sample.
# Outputs: r1 the seed to go on with.
mix_noise:
  movi r6, 1664525
  movi r7, 1013904223
noise_loop:
  mul  r3, r3, r6
  add  r3, r3, r7
  asr  r8, r3, 16
  asr  r9, r4, 12
  mul  r8, r8, r9
  add  r4, r4, r5
  swa  r8, [r1], 4
  add  r2, r2, -1
  bnz  noise_loop
  mov  r1, r3
  ret

  .align 4
  .global mix_wave
# Inputs: r1 int* out, r2 n > 0, r3 struct Tone*, r4 int* table of 1024.
mix_wave:
  lwa  r5, [r3]
  lwa  r6, [r3, 4]
  lwa  r7, [r3, 8]
  lwa  r8, [r3, 12]
wave_loop:
  lsr  r9, r5, 22
  lsl  r9, r9, 2
  add  r9, r9, r4
  lwa  r9, [r9]
  asr  r10, r7, 12
  mul  r9, r9, r10
  lwa  r10, [r1]
  add  r5, r5, r6
  add  r10, r10, r9
  swa  r10, [r1], 4
  add  r7, r7, r8
  add  r2, r2, -1
  bnz  wave_loop
  swa  r5, [r3]
  swa  r7, [r3, 8]
  ret

  .align 4
  .global mix_glottis
# Inputs: r1 int* out, r2 n > 0, r3 struct Glottis*, r4 int* table of 2 * 1024.
# r5 phase, r6 step, r7 level, r8 its slope, r9 breath, r10 its slope, r11
# seed, r12 the noise of the sample before, r13 r14 the constants of the noise,
# r20 puff, r21 steady; r15..r19 for the moment. Per sample: the pair of the
# table at phase >> 22 (8 bytes apart), the pulse times level >> 12, plus the
# first difference of the noise times the openness's share, times breath >> 12.
mix_glottis:
  swa  r20, [sp, -4]!
  swa  r21, [sp, -4]!
  lwa  r5, [r3]
  lwa  r6, [r3, 4]
  lwa  r7, [r3, 8]
  lwa  r8, [r3, 12]
  lwa  r9, [r3, 16]
  lwa  r10, [r3, 20]
  lwa  r11, [r3, 24]
  lwa  r12, [r3, 28]
  lwa  r20, [r3, 32]
  lwa  r21, [r3, 36]
  movi r13, 1664525
  movi r14, 1013904223
glottis_loop:
  lsr  r15, r5, 22
  lsl  r15, r15, 3
  add  r15, r15, r4
  lwa  r16, [r15]
  lwa  r17, [r15, 4]
  asr  r18, r7, 12
  mul  r16, r16, r18
  mul  r17, r17, r20
  asr  r17, r17, 12
  add  r17, r17, r21
  mul  r11, r11, r13
  add  r11, r11, r14
  asr  r18, r11, 16
  sub  r19, r18, r12
  mov  r12, r18
  mul  r19, r19, r17
  asr  r19, r19, 12
  asr  r18, r9, 12
  mul  r19, r19, r18
  add  r16, r16, r19
  swa  r16, [r1], 4
  add  r5, r5, r6
  add  r7, r7, r8
  add  r9, r9, r10
  add  r2, r2, -1
  bnz  glottis_loop
  swa  r5, [r3]
  swa  r7, [r3, 8]
  swa  r9, [r3, 16]
  swa  r11, [r3, 24]
  swa  r12, [r3, 28]
  lwa  r21, [sp], 4
  lwa  r20, [sp], 4
  ret

  .align 4
  .global mix_add
# Inputs: r1 int* out, r2 int* in, r3 n (even), r4 gain with 12 fraction bits.
mix_add:
  lwa  r5, [r2], 4
  asr  r5, r5, 12
  mul  r5, r5, r4
  lwa  r6, [r1]
  add  r6, r6, r5
  swa  r6, [r1], 4
  lwa  r5, [r2], 4
  asr  r5, r5, 12
  mul  r5, r5, r4
  lwa  r6, [r1]
  add  r6, r6, r5
  swa  r6, [r1], 4
  add  r3, r3, -2
  bnz  mix_add
  ret

  .align 4
  .global mix_comb
# Inputs: r1 int* buf, r2 n > 0, r3 struct Comb*.
# r4 where the line is written, in bytes; r5 how far back it is read, in bytes;
# r6 gain, r7 damp (both 31 fraction bits); r8 the treble-less echo; r9 mask of
# byte offsets; r10 the line.
mix_comb:
  lwa  r4, [r3]
  lsl  r4, r4, 2
  lwa  r5, [r3, 4]
  lsl  r5, r5, 2
  lwa  r6, [r3, 8]
  lwa  r7, [r3, 12]
  lwa  r8, [r3, 16]
  movi r9, 2044
  add  r10, r3, 20
comb_loop:
  sub  r11, r4, r5
  and  r11, r11, r9
  add  r11, r11, r10
  lwa  r11, [r11]
  sub  r11, r11, r8
  mulh r11, r11, r7
  lsl  r11, r11, 1
  add  r8, r8, r11
  mulh r11, r8, r6
  lsl  r11, r11, 1
  lwa  r12, [r1]
  add  r12, r12, r11
  swa  r12, [r1], 4
  add  r11, r10, r4
  swa  r12, [r11]
  add  r4, r4, 4
  and  r4, r4, r9
  add  r2, r2, -1
  bnz  comb_loop
  lsr  r4, r4, 2
  swa  r4, [r3]
  swa  r8, [r3, 16]
  ret

  .align 4
  .global mix_room
# Inputs: r1 int* out, r2 int* in, r3 n > 0 and even, r4 struct Room*.
# r4 the echo of the step before; r5 where the lines are written, in bytes; r6
# gain; r7 damp; r8 mask of byte offsets; r9..r12 where each line is read;
# r13..r16 what comes out of each, smoothed; r17..r20 the lines; r21..r27 for
# the moment. On the stack: the loudness of the echo at [sp], the room above
# it. A pair of samples of in is one step of the room; it is read before the
# echo is added to the pair of out, so the two may be the same.
mix_room:
  swa  r20, [sp, -4]!
  swa  r21, [sp, -4]!
  swa  r22, [sp, -4]!
  swa  r23, [sp, -4]!
  swa  r24, [sp, -4]!
  swa  r25, [sp, -4]!
  swa  r26, [sp, -4]!
  swa  r27, [sp, -4]!
  swa  r4, [sp, -4]!
  lwa  r5, [r4]
  lsl  r5, r5, 1
  lwa  r6, [r4, 4]
  lwa  r7, [r4, 8]
  movi r8, 4094
  lwa  r9, [r4, 16]
  lsl  r9, r9, 1
  sub  r9, r5, r9
  lwa  r10, [r4, 20]
  lsl  r10, r10, 1
  sub  r10, r5, r10
  lwa  r11, [r4, 24]
  lsl  r11, r11, 1
  sub  r11, r5, r11
  lwa  r12, [r4, 28]
  lsl  r12, r12, 1
  sub  r12, r5, r12
  lwa  r13, [r4, 32]
  lwa  r14, [r4, 36]
  lwa  r15, [r4, 40]
  lwa  r16, [r4, 44]
  movi r21, 4096
  add  r17, r4, 52
  add  r18, r17, r21
  add  r19, r18, r21
  add  r20, r19, r21
  lwa  r21, [r4, 12]
  swa  r21, [sp, -4]!
  lwa  r4, [r4, 48]
room_loop:
  and  r9, r9, r8
  add  r21, r17, r9
  lda  r21, [r21]
  sxtd r21, r21
  sub  r21, r21, r13
  mul  r21, r21, r7
  asr  r21, r21, 15
  add  r13, r13, r21
  add  r9, r9, 2
  and  r10, r10, r8
  add  r21, r18, r10
  lda  r21, [r21]
  sxtd r21, r21
  sub  r21, r21, r14
  mul  r21, r21, r7
  asr  r21, r21, 15
  add  r14, r14, r21
  add  r10, r10, 2
  and  r11, r11, r8
  add  r21, r19, r11
  lda  r21, [r21]
  sxtd r21, r21
  sub  r21, r21, r15
  mul  r21, r21, r7
  asr  r21, r21, 15
  add  r15, r15, r21
  add  r11, r11, 2
  and  r12, r12, r8
  add  r21, r20, r12
  lda  r21, [r21]
  sxtd r21, r21
  sub  r21, r21, r16
  mul  r21, r21, r7
  asr  r21, r21, 15
  add  r16, r16, r21
  add  r12, r12, 2
  # the pair as one sample, sums and differences
  lwa  r22, [r2], 4
  asr  r22, r22, 16
  lwa  r21, [r2], 4
  asr  r21, r21, 16
  add  r22, r22, r21
  add  r23, r13, r14
  sub  r24, r13, r14
  add  r25, r15, r16
  sub  r26, r15, r16
  # the echo, half way from the one before and then itself
  add  r27, r24, r25
  lwa  r21, [sp]
  mul  r27, r27, r21
  asr  r4, r4, 1
  asr  r21, r27, 1
  add  r4, r4, r21
  lwa  r21, [r1]
  add  r21, r21, r4
  swa  r21, [r1], 4
  lwa  r21, [r1]
  add  r21, r21, r27
  swa  r21, [r1], 4
  mov  r4, r27
  # what goes round again
  add  r27, r23, r25
  mul  r27, r27, r6
  asr  r27, r27, 16
  add  r27, r27, r22
  add  r21, r17, r5
  sda  r27, [r21]
  add  r27, r24, r26
  mul  r27, r27, r6
  asr  r27, r27, 16
  add  r27, r27, r22
  add  r21, r18, r5
  sda  r27, [r21]
  sub  r27, r23, r25
  mul  r27, r27, r6
  asr  r27, r27, 16
  sub  r27, r27, r22
  add  r21, r19, r5
  sda  r27, [r21]
  sub  r27, r24, r26
  mul  r27, r27, r6
  asr  r27, r27, 16
  add  r21, r20, r5
  sda  r27, [r21]
  add  r5, r5, 2
  and  r5, r5, r8
  add  r3, r3, -2
  bnz  room_loop
  add  sp, sp, 4
  lwa  r21, [sp], 4
  lsr  r5, r5, 1
  swa  r5, [r21]
  swa  r13, [r21, 32]
  swa  r14, [r21, 36]
  swa  r15, [r21, 40]
  swa  r16, [r21, 44]
  swa  r4, [r21, 48]
  lwa  r27, [sp], 4
  lwa  r26, [sp], 4
  lwa  r25, [sp], 4
  lwa  r24, [sp], 4
  lwa  r23, [sp], 4
  lwa  r22, [sp], 4
  lwa  r21, [sp], 4
  lwa  r20, [sp], 4
  ret

  .align 4
  .global mix_up
# Inputs: r1 int* out (2 * n words), r2 int* in, r3 n > 0 samples to read,
#   r4 int* held: the five samples before in[0], oldest first; it gets the
#   last five read.
# Clobbers r5-r12. As mix_host.c: out gets the half-band point between
# in[k-3] and in[k-2], then in[k-2], for each k.
mix_up:
  lwa  r5, [r4]                      # r5..r9: the five samples before x
  lwa  r6, [r4, 4]
  lwa  r7, [r4, 8]
  lwa  r8, [r4, 12]
  lwa  r9, [r4, 16]
up_loop:
  lwa  r10, [r2], 4                  # x
  add  r11, r7, r8                   # the two either side: 150
  asr  r11, r11, 5
  mul  r11, r11, 150
  add  r12, r6, r9                   # the next two: -25
  asr  r12, r12, 5
  mul  r12, r12, -25
  add  r11, r11, r12
  add  r12, r5, r10                  # the outer two: 3
  asr  r12, r12, 5
  mul  r12, r12, 3
  add  r11, r11, r12
  asr  r11, r11, 3
  swa  r11, [r1], 4
  swa  r8, [r1], 4
  mov  r5, r6
  mov  r6, r7
  mov  r7, r8
  mov  r8, r9
  mov  r9, r10
  add  r3, r3, -1
  bnz  up_loop
  swa  r5, [r4]
  swa  r6, [r4, 4]
  swa  r7, [r4, 8]
  swa  r8, [r4, 12]
  swa  r9, [r4, 16]
  ret

  .align 4
  .global mix_out
# Inputs: r1 short* pcm, r2 int* in, r3 n > 0.
mix_out:
  movi r4, 32767
  sub  r5, r0, r4
out_loop:
  lwa  r6, [r2], 4
  asr  r6, r6, 12
  cmp  r6, r4
  cmovg r6, r4
  cmp  r6, r5
  cmovl r6, r5
  sda  r6, [r1], 2
  add  r3, r3, -1
  bnz  out_loop
  ret

  .align 4
  .global mix_clear
# Inputs: r1 int* out, r2 n > 0, a multiple of 4.
mix_clear:
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  add  r2, r2, -4
  bnz  mix_clear
  ret
