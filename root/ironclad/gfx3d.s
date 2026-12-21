# IRONCLAD 3D band-rasterizer inner loops (user mode).
#
# All routines execute in user mode and conform to the Dioptase ABI
# (docs/abi.md) and ISA (docs/ISA.md): arguments in r1-r8, return in r1,
# caller-saved scratch registers r1-r19 clobbered freely, callee-saved
# r20-r27 untouched. Memory accesses strictly respect 2-byte (lda/sda) and
# 4-byte (lwa/swa) alignment.

  .text
  .align 4

# Zero a 320x20 16-bit 1/z depth buffer (6,400 halfwords = 3,200 words = 12,800B).
# Inputs:  r1 = 4-byte aligned zbuf base pointer.
# Outputs: none. Clobbers r1-r3.
  .global clear_band_zbuf
clear_band_zbuf:
  movi r2, 400                  # 400 iterations * 8 words = 3,200 words
clear_z_loop:
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  swa  r0, [r1], 4
  add  r2, r2, -1
  bnz  clear_z_loop
  ret

# Rasterize one horizontal Gouraud-shaded, 1/z-buffered, 2x2 Bayer-dithered span.
# Inputs:
#   r1 = &cbuf_row[x0] (2-byte aligned)
#   r2 = &zbuf_row[x0] (2-byte aligned)
#   r3 = count | (bayer_init << 16), where count > 0 and bayer_init in 0..3
#   r4 = z_cur  (inv_z << 8)
#   r5 = dz_dx  (signed 24.8 step)
#   r6 = l_cur  (shade << 12, shade in 0..15)
#   r7 = dl_dx  (signed 20.12 step)
#   r8 = shade_row (&shade_lut[mat * 64 + fog_tier * 16], 16 halfwords)
# Outputs: none. Clobbers r1-r14.
  .global raster_span_gouraud_z
raster_span_gouraud_z:
  lsr  r9, r3, 16               # bayer_init in 0..3
  lsl  r9, r9, 10               # scale to 0, 1024, 2048, or 3072 (0.0..0.75 of 4096)
  tncd r3, r3                   # count = low 16 bits of r3
  cmp  r3, r0
  bz   gspan_done
  movi r13, 15                  # maximum shade index
  lui  r15, 0x00010000
  add  r15, r15, -1             # r15 = 65535 (max 16-bit inv_z)
gspan_loop:
  asr  r10, r4, 8               # signed inv_z = z_cur >> 8
  lda  r11, [r2]                # old_z = zbuf[x] (0..65535)
  cmp  r10, r11
  ble  gspan_skip               # skip if inv_z <= old_z (including negative z_cur)
  cmp  r10, r15
  cmovg r10, r15                # clamp inv_z > 65535 to 65535
  sda  r10, [r2]                # zbuf[x] = inv_z
  add  r12, r6, r9              # l_dith = l_cur + bayer
  cmovs r12, r0                 # clamp negative light to 0
  lsr  r12, r12, 12             # integer shade level
  cmp  r12, r13
  cmova r12, r13                # clamp shade > 15 to 15
  lsl  r12, r12, 1              # halfword byte offset
  add  r12, r8, r12
  lda  r14, [r12]               # shaded + fogged 0x0BGR color
  sda  r14, [r1]                # cbuf[x] = color
gspan_skip:
  add  r1, r1, 2
  add  r2, r2, 2
  add  r4, r4, r5               # z_cur += dz_dx
  add  r6, r6, r7               # l_cur += dl_dx
  xor  r9, r9, 0x800            # toggle 2x2 Bayer dither column (0<->2048, 3072<->1024)
  add  r3, r3, -1
  bnz  gspan_loop
gspan_done:
  ret

# Rasterize one horizontal micro-textured, Gouraud-lit, 1/z-buffered, dithered span.
# Inputs:
#   r1 = pointer to struct TexSpanArgs (4-byte aligned)
# Outputs: none. Clobbers r1-r19.
  .global raster_span_tex_z
raster_span_tex_z:
  lwa  r2,  [r1, 0]             # cbuf_ptr
  lwa  r3,  [r1, 4]             # zbuf_ptr
  lwa  r4,  [r1, 8]             # count
  cmp  r4, r0
  ble  tspan_done
  lwa  r5,  [r1, 12]            # bayer_init (already 0, 1024, 2048, or 3072)
  lwa  r6,  [r1, 16]            # z_cur (inv_z << 8)
  lwa  r7,  [r1, 20]            # dz_dx
  lwa  r8,  [r1, 24]            # l_cur (shade << 12)
  lwa  r9,  [r1, 28]            # dl_dx
  lwa  r10, [r1, 32]            # u_cur (texel << 12)
  lwa  r11, [r1, 36]            # du_dx
  lwa  r12, [r1, 40]            # v_cur (texel << 12)
  lwa  r13, [r1, 44]            # dv_dx
  lwa  r14, [r1, 48]            # tex_base (16x16 material IDs)
  lwa  r15, [r1, 52]            # shade_lut_fog (&shade_lut[fog_tier * 16])
  movi r1, 15                   # maximum shade index
  lui  r19, 0x00010000
  add  r19, r19, -1             # r19 = 65535
tspan_loop:
  asr  r16, r6, 8               # signed inv_z
  lda  r17, [r3]                # old_z (0..65535)
  cmp  r16, r17
  ble  tspan_skip
  cmp  r16, r19
  cmovg r16, r19
  sda  r16, [r3]                # zbuf[x] = inv_z
  lsr  r16, r10, 12
  and  r16, r16, 0x0F           # u & 15
  lsr  r17, r12, 8
  and  r17, r17, 0xF0           # (v & 15) << 4
  or   r16, r16, r17            # texel offset 0..255
  add  r16, r14, r16
  lba  r16, [r16]               # material ID 0..63
  lsl  r16, r16, 7              # mat * 128 bytes (64 halfwords per material)
  add  r17, r8, r5              # l_cur + bayer
  cmovs r17, r0
  lsr  r17, r17, 12
  cmp  r17, r1
  cmova r17, r1
  lsl  r17, r17, 1              # shade * 2 bytes
  add  r16, r16, r17
  add  r16, r15, r16            # &shade_lut_fog[mat * 64 + shade]
  lda  r18, [r16]
  sda  r18, [r2]                # cbuf[x] = color
tspan_skip:
  add  r2, r2, 2
  add  r3, r3, 2
  add  r6, r6, r7
  add  r8, r8, r9
  add  r10, r10, r11
  add  r12, r12, r13
  xor  r5, r5, 0x800            # toggle Bayer dither column
  add  r4, r4, -1
  bnz  tspan_loop
tspan_done:
  ret

# Burst-copy `words` 32-bit words (2 pixels per word) from `cbuf` to `fb_dst`.
# Inputs:  r1 = fb_dst (4-byte aligned), r2 = cbuf (4-byte aligned), r3 = words.
# Outputs: none. Clobbers r1-r12.
  .global blit_band_words
blit_band_words:
  lsr  r4, r3, 3                # 8-word chunks
  cmp  r4, r0
  bz   blit_tail_check
blit_chunk_loop:
  lwa  r5,  [r2], 4
  lwa  r6,  [r2], 4
  lwa  r7,  [r2], 4
  lwa  r8,  [r2], 4
  lwa  r9,  [r2], 4
  lwa  r10, [r2], 4
  lwa  r11, [r2], 4
  lwa  r12, [r2], 4
  swa  r5,  [r1], 4
  swa  r6,  [r1], 4
  swa  r7,  [r1], 4
  swa  r8,  [r1], 4
  swa  r9,  [r1], 4
  swa  r10, [r1], 4
  swa  r11, [r1], 4
  swa  r12, [r1], 4
  add  r4, r4, -1
  bnz  blit_chunk_loop
blit_tail_check:
  and  r3, r3, 7
  cmp  r3, r0
  bz   blit_done
blit_tail_loop:
  lwa  r5, [r2], 4
  swa  r5, [r1], 4
  add  r3, r3, -1
  bnz  blit_tail_loop
blit_done:
  ret

# Copy `words` 4-byte words from `src` to `dst`.
# Inputs:  r1 = dst, r2 = src, r3 = words.
# Outputs: none. Clobbers r1-r12 (delegates to blit_band_words).
  .global copy_words_fast
copy_words_fast:
  jmp  blit_band_words

# Fill `words` 4-byte words at `dst` with `word_val`.
# Inputs:  r1 = dst (4-byte aligned), r2 = word_val, r3 = words.
# Outputs: none. Clobbers r1-r4.
  .global fill_words_fast
fill_words_fast:
  lsr  r4, r3, 3
  cmp  r4, r0
  bz   fill_tail_check
fill_chunk_loop:
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  add  r4, r4, -1
  bnz  fill_chunk_loop
fill_tail_check:
  and  r3, r3, 7
  cmp  r3, r0
  bz   fill_done
fill_tail_loop:
  swa  r2, [r1], 4
  add  r3, r3, -1
  bnz  fill_tail_loop
fill_done:
  ret
