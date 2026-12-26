# The inner loops of the sound, for Dioptase. tools/host/mix_ref.c holds
# versions in C with the same results, for the development machine; the guest
# test cleave_guest compares the two.
#
# All are leaf routines called from C in user mode: arguments in r1..r6, r1..r19
# are free to use, r20..r27 are saved. Sample counts are even. Layouts of the
# structs are in mix.h.

  .text
  .align 4
  .global mix_pole
# Inputs: r1 int* out, r2 int* in, r3 n, r4 struct Pole*.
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
# Inputs: r1 int* out, r2 int* in, r3 n, r4 struct Pole*.  The same, added.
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
# Inputs: r1 int* buf, r2 n, r3 struct Pair*.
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
# Inputs: r1 int* out, r2 n, r3 seed, r4 level, r5 its change per sample.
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
# Inputs: r1 int* out, r2 n, r3 struct Tone*, r4 int* table of 1024.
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
  .global mix_tone
# Inputs: r1 int* out, r2 n, r3 struct Tone*, r4 int* table of 1024.
# r5 r6 phase, step;  r7 r8 level, slope;  r9 r10 r11 mphase, mstep, depth
mix_tone:
  lwa  r5, [r3]
  lwa  r6, [r3, 4]
  lwa  r7, [r3, 8]
  lwa  r8, [r3, 12]
  lwa  r9, [r3, 16]
  lwa  r10, [r3, 20]
  lwa  r11, [r3, 24]
tone_loop:
  lsr  r12, r9, 22
  lsl  r12, r12, 2
  add  r12, r12, r4
  lwa  r12, [r12]
  add  r9, r9, r10
  mul  r12, r12, r11
  add  r12, r12, r5
  lsr  r12, r12, 22
  lsl  r12, r12, 2
  add  r12, r12, r4
  lwa  r12, [r12]
  asr  r13, r7, 12
  mul  r12, r12, r13
  lwa  r13, [r1]
  add  r5, r5, r6
  add  r13, r13, r12
  swa  r13, [r1], 4
  add  r7, r7, r8
  add  r2, r2, -1
  bnz  tone_loop
  swa  r5, [r3]
  swa  r7, [r3, 8]
  swa  r9, [r3, 16]
  ret

  .align 4
  .global mix_add
# Inputs: r1 int* out, r2 int* in, r3 n, r4 gain with 12 fraction bits.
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
  .global mix_room
# Inputs: r1 int* out, r2 int* in, r3 n, r4 struct Room*.
# r5 where the lines are written, in bytes; r6 gain; r7 damp; r8 mask of byte
# offsets; r9..r12 where each is read; r13..r16 what comes out of it, smoothed;
# r17..r20 the lines; r21..r27 for the moment.
mix_room:
  swa  r20, [sp, -4]!
  swa  r21, [sp, -4]!
  swa  r22, [sp, -4]!
  swa  r23, [sp, -4]!
  swa  r24, [sp, -4]!
  swa  r25, [sp, -4]!
  swa  r26, [sp, -4]!
  swa  r27, [sp, -4]!
  lwa  r5, [r4]
  lsl  r5, r5, 1
  lwa  r6, [r4, 4]
  lwa  r7, [r4, 8]
  movi r8, 4094
  lwa  r9, [r4, 12]
  lsl  r9, r9, 1
  sub  r9, r5, r9
  lwa  r10, [r4, 16]
  lsl  r10, r10, 1
  sub  r10, r5, r10
  lwa  r11, [r4, 20]
  lsl  r11, r11, 1
  sub  r11, r5, r11
  lwa  r12, [r4, 24]
  lsl  r12, r12, 1
  sub  r12, r5, r12
  lwa  r13, [r4, 28]
  lwa  r14, [r4, 32]
  lwa  r15, [r4, 36]
  lwa  r16, [r4, 40]
  movi r21, 4096
  add  r17, r4, 44
  add  r18, r17, r21
  add  r19, r18, r21
  add  r20, r19, r21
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
  # sums and differences, the sound out, and what goes round again
  lwa  r22, [r2], 4
  asr  r22, r22, 15
  add  r23, r13, r14
  sub  r24, r13, r14
  add  r25, r15, r16
  sub  r26, r15, r16
  add  r27, r24, r25
  lsl  r27, r27, 13
  lwa  r21, [r1]
  add  r27, r27, r21
  swa  r27, [r1], 4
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
  add  r3, r3, -1
  bnz  room_loop
  lsr  r5, r5, 1
  swa  r5, [r4]
  swa  r13, [r4, 28]
  swa  r14, [r4, 32]
  swa  r15, [r4, 36]
  swa  r16, [r4, 40]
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
  .global mix_down
# Inputs: r1 int* out, r2 int* in, r3 n samples to write.
mix_down:
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  asr  r4, r4, 1
  asr  r5, r5, 1
  add  r4, r4, r5
  swa  r4, [r1], 4
  add  r3, r3, -1
  bnz  mix_down
  ret

  .align 4
  .global mix_up
# Inputs: r1 int* out, r2 int* in, r3 n samples to read, r4 the one before.
# Outputs: r1 the last one read.
mix_up:
  lwa  r5, [r2], 4
  lwa  r6, [r1]
  asr  r4, r4, 1
  asr  r7, r5, 1
  add  r6, r6, r4
  add  r6, r6, r7
  swa  r6, [r1], 4
  lwa  r6, [r1]
  mov  r4, r5
  add  r6, r6, r5
  swa  r6, [r1], 4
  add  r3, r3, -1
  bnz  mix_up
  mov  r1, r4
  ret

  .align 4
  .global mix_out
# Inputs: r1 short* pcm, r2 int* in, r3 n.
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
# Inputs: r1 int* out, r2 n (even, at least 2).
# out[0 .. n-1] = 0, two words a round.
mix_clear:
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  add  r2, r2, -2
  bnz  mix_clear
  ret

  .align 4
  .global mix_peak
# Inputs: r1 int* in, r2 n (even, at least 2).
# Outputs: r1 the largest |in[i]|; -2^31, whose negation is itself, counts as 0.
# r3 the largest so far; r4 r5 a sample and its negation.
mix_peak:
  mov  r3, r0
peak_loop:
  lwa  r4, [r1], 4
  sub  r5, r0, r4
  cmp  r4, r5
  cmovl r4, r5
  cmp  r3, r4
  cmovl r3, r4
  lwa  r4, [r1], 4
  sub  r5, r0, r4
  cmp  r4, r5
  cmovl r4, r5
  cmp  r3, r4
  cmovl r3, r4
  add  r2, r2, -2
  bnz  peak_loop
  mov  r1, r3
  ret

  .align 4
  .global mix_up_set
# Inputs: r1 int* out, r2 int* in, r3 n samples to read, r4 the one before.
# Outputs: r1 the last one read.
# As mix_up, but out is written instead of added to.
mix_up_set:
  lwa  r5, [r2], 4
  asr  r4, r4, 1
  asr  r6, r5, 1
  add  r6, r6, r4
  swa  r6, [r1], 4
  mov  r4, r5
  swa  r5, [r1], 4
  add  r3, r3, -1
  bnz  mix_up_set
  mov  r1, r4
  ret
