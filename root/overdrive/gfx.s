# OVERDRIVE hand-written inner loops (user mode, Dioptase fable/isa-arith ISA).
#
# All routines are plain leaf functions following docs/abi.md:
#   arguments in r1-r8, return in r1, clobber only caller-saved r1-r19.
# No privileged instructions or traps.

  .text
  .align 4

# Copy a contiguous horizontal band of rows [y0, y1) from the row-major 320-px
# back buffer to the pixel framebuffer (640 bytes/row). Unrolled 16 bytes (8 px)
# per loop step, touching only sequential pages to keep the 16-entry TLB warm.
# Inputs:  r1 = volatile short* fb, r2 = unsigned short* back,
#          r3 = y0 (0 <= y0 < y1 <= 236), r4 = y1.
# Outputs: none. Clobbers r1-r14.
  .global blit_band
blit_band:
  sub  r4, r4, r3              # row_count = y1 - y0
  ble  blit_band_done
  mul  r5, r3, 640             # byte offset = y0 * 640
  add  r1, r1, r5
  add  r2, r2, r5
  mul  r5, r4, 20              # 640 / 32 = 20 eight-word chunks per row
blit_band_loop:
  lwa  r6,  [r2], 4
  lwa  r7,  [r2], 4
  lwa  r8,  [r2], 4
  lwa  r9,  [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  lwa  r12, [r2], 4
  lwa  r13, [r2], 4
  swa  r6,  [r1], 4
  swa  r7,  [r1], 4
  swa  r8,  [r1], 4
  swa  r9,  [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  swa  r12, [r1], 4
  swa  r13, [r1], 4
  add  r5, r5, -1
  bnz  blit_band_loop
blit_band_done:
  ret

# Copy word_count 32-bit words from src to dst (both 4-byte aligned).
# Inputs:  r1 = dst, r2 = src, r3 = word_count.
# Outputs: none. Clobbers r1-r9.
  .global copy_words
copy_words:
  cmp  r3, r0
  ble  copy_words_done
  movi r8, 4
copy_words_4:
  cmp  r3, r8
  bl   copy_words_1
  lwa  r4, [r2], 4
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  swa  r4, [r1], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  add  r3, r3, -4
  bnz  copy_words_4
  ret
copy_words_1:
  lwa  r4, [r2], 4
  swa  r4, [r1], 4
  add  r3, r3, -1
  bnz  copy_words_1
copy_words_done:
  ret

# Fast horizontal span fill in a 320-pixel 16-bit scanline: fills [x0, x1)
# with col, pairing pixels into 32-bit word stores (4x unrolled for long spans).
# Clamps x0/x1 to [0, 320] branchlessly with cmov.
# Inputs:  r1 = unsigned short* row, r2 = x0, r3 = x1, r4 = unsigned short col.
# Outputs: none. Clobbers r1-r11.
  .global fill_span_u16
fill_span_u16:
  cmp  r2, r0
  cmovl r2, r0                 # if (x0 < 0) x0 = 0
  movi r5, 320
  cmp  r3, r5
  cmovg r3, r5                 # if (x1 > 320) x1 = 320
  sub  r6, r3, r2              # count = x1 - x0
  ble  fill_span_done
  lsl  r7, r2, 1               # byte offset = x0 * 2
  add  r1, r1, r7              # dst = row + x0
  # Pack col into both halves of r8: (col << 16) | (col & 0xFFFF)
  tncd r4, r4
  lsl  r8, r4, 16
  or   r8, r8, r4
  # Align to 4-byte boundary if dst & 2 != 0
  and  r9, r1, 2
  bz   fill_span_aligned
  sda  r4, [r1], 2
  add  r6, r6, -1
  bz   fill_span_done
fill_span_aligned:
  # Fill 8 pixels (16 bytes) per loop iteration
  movi r10, 8
  cmp  r6, r10
  bl   fill_span_pair
fill_span_8:
  swa  r8, [r1], 4
  swa  r8, [r1], 4
  swa  r8, [r1], 4
  swa  r8, [r1], 4
  add  r6, r6, -8
  cmp  r6, r10
  bge  fill_span_8
fill_span_pair:
  movi r10, 2
  cmp  r6, r10
  bl   fill_span_tail
fill_span_2:
  swa  r8, [r1], 4
  add  r6, r6, -2
  cmp  r6, r10
  bge  fill_span_2
fill_span_tail:
  cmp  r6, r0
  ble  fill_span_done
  sda  r4, [r1], 2
fill_span_done:
  ret

# Fill a full 320-pixel sky scanline with 2x2/4x2 ordered dither between c0 and c1.
# dither_step in 0..4 selects the blend density (0=solid c0, 1=25% c1, 2=50% c1,
# 3=75% c1, 4=solid c1), eliminating 12-bit color banding across sky gradients.
# Inputs:  r1 = unsigned short* row, r2 = y, r3 = c0, r4 = c1, r5 = dither_step (0..4).
# Outputs: none. Clobbers r1-r12.
  .global draw_dither_sky_row
draw_dither_sky_row:
  tncd r3, r3
  tncd r4, r4
  # Build 2 repeating 32-bit pixel pairs (r6 = px 0..1, r7 = px 2..3) for this y & step
  cmp  r5, r0
  ble  sky_solid_c0
  movi r9, 4
  cmp  r5, r9
  bge  sky_solid_c1
  and  r8, r2, 1               # y parity
  movi r9, 2
  cmp  r5, r9
  bz   sky_half
  movi r9, 1
  cmp  r5, r9
  bz   sky_quarter
  # step == 3 (75% c1, 25% c0): swap c0/c1 and fall into quarter pattern
  mov  r9, r3
  mov  r3, r4
  mov  r4, r9
sky_quarter:
  # Even y: c1, c0, c0, c0  ;  Odd y: c0, c0, c1, c0
  lsl  r10, r3, 16
  or   r10, r10, r3            # (c0, c0)
  lsl  r11, r3, 16
  or   r11, r11, r4            # (c1, c0)
  cmp  r8, r0
  bnz  sky_q_odd
  mov  r6, r11
  mov  r7, r10
  jmp  sky_fill_loop_init
sky_q_odd:
  mov  r6, r10
  mov  r7, r11
  jmp  sky_fill_loop_init
sky_half:
  # Checkerboard 50%: even y -> (c0,c1), odd y -> (c1,c0)
  cmp  r8, r0
  bnz  sky_h_odd
  lsl  r6, r4, 16
  or   r6, r6, r3
  mov  r7, r6
  jmp  sky_fill_loop_init
sky_h_odd:
  lsl  r6, r3, 16
  or   r6, r6, r4
  mov  r7, r6
  jmp  sky_fill_loop_init
sky_solid_c0:
  lsl  r6, r3, 16
  or   r6, r6, r3
  mov  r7, r6
  jmp  sky_fill_loop_init
sky_solid_c1:
  lsl  r6, r4, 16
  or   r6, r6, r4
  mov  r7, r6
sky_fill_loop_init:
  movi r12, 40                 # 40 * 8 pixels = 320 pixels
sky_fill_loop:
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  add  r12, r12, -1
  bnz  sky_fill_loop
  ret

# Draw one clipped horizontal span of an 8-bit indexed sprite row through a
# 256-entry 12-bit shade table, skipping index 0 (transparent).
# Inputs:  r1 = unsigned short* dst_row (row start),
#          r2 = unsigned char* src_row (texture row start),
#          r3 = unsigned short* shade_pal (256 u16 entries),
#          r4 = x0 (clamped >= 0),
#          r5 = count (pixels to draw, > 0),
#          r6 = u_start (16.16 fixed point texel X),
#          r7 = du (16.16 fixed point step per screen pixel).
# Outputs: none. Clobbers r1-r13.
  .global draw_sprite_row_asm
draw_sprite_row_asm:
  cmp  r5, r0
  ble  spr_row_done
  lsl  r8, r4, 1
  add  r1, r1, r8              # dst = dst_row + x0
spr_row_loop:
  lsr  r9, r6, 16              # u = u_start >> 16
  add  r10, r2, r9
  lba  r11, [r10]              # texel index (zero-extended)
  and  r11, r11, 255
  bz   spr_row_skip
  lsl  r11, r11, 1
  add  r12, r3, r11
  lda  r13, [r12]              # shaded 12-bit color
  sda  r13, [r1]
spr_row_skip:
  add  r1, r1, 2
  add  r6, r6, r7
  add  r5, r5, -1
  bnz  spr_row_loop
spr_row_done:
  ret

# Mix one music tracker voice into a 32-bit accumulation buffer using the
# precomputed mu-law x volume table (zero multiplies per sample!).
# Inputs:  r1 = int* mix, r2 = unsigned char* sample_base,
#          r3 = short* vol_row (256 signed shorts for this volume),
#          r4 = count (> 0), r5 = phase (16.16), r6 = step (16.16).
# Outputs: r1 = updated phase (16.16). Clobbers r1-r12.
  .global audio_mix_voice_asm
audio_mix_voice_asm:
  cmp  r4, r0
  ble  amix_done
amix_loop:
  lsr  r7, r5, 16              # idx = phase >> 16
  add  r8, r2, r7
  lba  r9, [r8]
  and  r9, r9, 255             # mu-law byte 0..255
  lsl  r9, r9, 1
  add  r10, r3, r9
  lda  r11, [r10]              # load signed 16-bit volume-scaled sample
  sxtd r11, r11
  lwa  r12, [r1]
  add  r12, r12, r11
  swa  r12, [r1], 4
  add  r5, r5, r6
  add  r4, r4, -1
  bnz  amix_loop
amix_done:
  mov  r1, r5
  ret

# Apply a lightweight damped feedback comb reverb (wet amount configurable for
# normal vs tunnel acoustic echo!) and clamp 32-bit mix to signed 16-bit PCM.
# Inputs:  r1 = int* mix, r2 = short* out, r3 = count (> 0),
#          r4 = int* delay_buf,
#          r5 = int* state ([0]=delay_len, [1]=idx, [2]=lp, [3]=wet_shift).
# Outputs: none. Clobbers r1-r17.
  .global audio_reverb_asm
audio_reverb_asm:
  cmp  r3, r0
  ble  arev_done
  mov  r17, r5                 # save state ptr
  mov  r5, r4                  # delay_buf (arg3)
  lwa  r6, [r17, 0]            # delay_len
  lwa  r7, [r17, 4]            # idx
  lwa  r8, [r17, 8]            # lp
  lwa  r9, [r17, 12]           # wet_shift
  movi r14, 32767
  movi r15, -32768
arev_loop:
  lwa  r10, [r1], 4            # x = mix[i]
  lsl  r11, r7, 2
  add  r11, r5, r11            # &delay_buf[idx]
  lwa  r12, [r11]              # y = delay_buf[idx]
  # One-pole damping: lp += (y - lp) >> 2
  sub  r13, r12, r8
  asr  r13, r13, 2
  add  r8, r8, r13
  # Write back: (x >> 1) + (lp >> 1) + (lp >> 3)  (feedback ~0.625)
  asr  r13, r10, 1
  asr  r16, r8, 1
  add  r13, r13, r16
  asr  r16, r8, 3
  add  r13, r13, r16
  swa  r13, [r11]
  # Advance ring index
  add  r7, r7, 1
  cmp  r7, r6
  cmovge r7, r0
  # Output: x + (y >> wet_shift), clamped to [-32768, 32767]
  asr  r12, r12, r9
  add  r10, r10, r12
  cmp  r10, r14
  cmovg r10, r14
  cmp  r10, r15
  cmovl r10, r15
  sda  r10, [r2], 2
  add  r3, r3, -1
  bnz  arev_loop
  swa  r7, [r17, 4]
  swa  r8, [r17, 8]
arev_done:
  ret
