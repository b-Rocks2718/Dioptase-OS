  .text
  .align 4

  .global memcpy
memcpy:
  # Purpose: copy `n` bytes from `src` into `dest` for raw kernel buffers.
  # Inputs: r1 = dest, r2 = src, r3 = byte count.
  # Outputs: r1 = original dest pointer.
  # Preconditions: `src` and `dest` are valid for `n` bytes and do not overlap.
  # If both pointers are 4-byte aligned, as they are for page and block copies,
  # the range is copied four words at a time and only the last 0 to 15 bytes go
  # one by one. Otherwise every byte does. Nothing outside the two ranges is
  # read or written either way.
  # ABI notes: uses only caller-saved temporaries (docs/abi.md Registers).
  mov  r4, r1
  or   r5, r1, r2
  and  r5, r5, 3
  bnz  memcpy_bytes
  add  r3, r3, -16
  bs   memcpy_words_done
memcpy_words:
  # r3 = bytes left after the 16 this round copies
  lwa  r5, [r2], 4
  lwa  r6, [r2], 4
  lwa  r7, [r2], 4
  lwa  r8, [r2], 4
  swa  r5, [r1], 4
  swa  r6, [r1], 4
  swa  r7, [r1], 4
  swa  r8, [r1], 4
  add  r3, r3, -16
  bns  memcpy_words
memcpy_words_done:
  add  r3, r3, 16
memcpy_bytes:
  cmp  r3, 0
  bz   memcpy_done
  lba  r5, [r2], 1
  sba  r5, [r1], 1
  add  r3, r3, -1
  jmp  memcpy_bytes
memcpy_done:
  mov  r1, r4
  ret

  .global memcpy2
memcpy2:
  # Purpose: copy `n` bytes from `src` into `dest` using 2-byte load/store
  # operations for aligned PCM/MMIO paths.
  # Inputs: r1 = dest, r2 = src, r3 = byte count.
  # Outputs: r1 = original dest pointer.
  # Preconditions:
  # - `src` and `dest` are valid for `n` bytes and do not overlap
  # - `src` and `dest` are both 2-byte aligned
  # - `n` is even
  # ISA notes:
  # - `lda`/`sda` move one 16-bit "double" per iteration
  # - docs/ISA.md says misaligned loads/stores round down, so callers must meet
  #   the alignment preconditions instead of relying on implicit rounding
  # ABI notes: uses only caller-saved temporaries (docs/abi.md Registers).
  mov  r4, r1
memcpy2_loop:
  cmp  r3, 0
  bz   memcpy2_done
  lda  r5, [r2]
  sda  r5, [r1]
  add  r1, r1, 2
  add  r2, r2, 2
  add  r3, r3, -2
  jmp  memcpy2_loop
memcpy2_done:
  mov  r1, r4
  ret

  .global memcpy4
memcpy4:
  # Purpose: copy `n` bytes from `src` into `dest` using 4-byte load/store
  # operations for aligned hot paths.
  # Inputs: r1 = dest, r2 = src, r3 = byte count.
  # Outputs: r1 = original dest pointer.
  # Preconditions:
  # - `src` and `dest` are valid for `n` bytes and do not overlap
  # - `src` and `dest` are both 4-byte aligned
  # - `n` is a multiple of 4
  # ISA notes:
  # - `lwa`/`swa` move one 32-bit word per iteration
  # - docs/ISA.md says misaligned loads/stores round down, so callers must meet
  #   the alignment preconditions exactly
  # ABI notes: uses only caller-saved temporaries (docs/abi.md Registers).
  mov  r4, r1
memcpy4_loop:
  cmp  r3, 0
  bz   memcpy4_done
  lwa  r5, [r2]
  swa  r5, [r1]
  add  r1, r1, 4
  add  r2, r2, 4
  add  r3, r3, -4
  jmp  memcpy4_loop
memcpy4_done:
  mov  r1, r4
  ret

  .global memset
memset:
  # Purpose: fill `n` bytes at `dest` with the low byte of `c`.
  # Inputs: r1 = dest, r2 = fill value, r3 = byte count.
  # Outputs: r1 = original dest pointer.
  # Bytes are filled one by one up to a word boundary and at the end, four
  # words at a time in between. Nothing outside the range is written.
  # ABI notes: uses only caller-saved temporaries (docs/abi.md Registers).
  mov  r4, r1
  and  r2, r2, 0xFF
  lsl  r5, r2, 8
  or   r2, r2, r5
  lsl  r5, r2, 16
  or   r2, r2, r5       # the fill byte in all four bytes of a word
memset_head:
  and  r5, r1, 3
  bz   memset_aligned
  cmp  r3, 0
  bz   memset_done
  sba  r2, [r1], 1
  add  r3, r3, -1
  jmp  memset_head
memset_aligned:
  add  r3, r3, -16
  bs   memset_words_done
memset_words:
  # r3 = bytes left after the 16 this round fills
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  swa  r2, [r1], 4
  add  r3, r3, -16
  bns  memset_words
memset_words_done:
  add  r3, r3, 16
memset_bytes:
  cmp  r3, 0
  bz   memset_done
  sba  r2, [r1], 1
  add  r3, r3, -1
  jmp  memset_bytes
memset_done:
  mov  r1, r4
  ret
