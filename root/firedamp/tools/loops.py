#!/usr/bin/env python3
"""Writes loops.s, the inner loops of FIREDAMP in assembly. What they do is
described in loops.h; tools/host/loops_host.c has the same in C, and the guest
test firedamp_guest compares the two. The assembler has no macros, so what is
unrolled or comes in two directions is repeated from here.

usage: tools/loops.py > loops.s"""

HEAD = """# Inner loops of FIREDAMP, for Dioptase. Written by tools/loops.py: change it
# there. tools/host/loops_host.c has the same loops in C with the same results,
# for the development machine; the guest test firedamp_guest compares the two.
#
# All are leaf routines called from C in user mode: arguments in r1..r8, r1..r19
# are free to use, r20..r27 are saved. They touch only the memory their
# arguments point to. Layouts of the structs are in loops.h.

  .text
"""

def label(name, inputs):
    return f"""
  .align 4
  .global {name}
# Inputs: {inputs}
{name}:
"""

def push(first, last):
    n = last - first + 1
    return f"  add  sp, sp, {-4 * n}\n" + ''.join(f"  swa  r{first + i}, [sp, {4 * i}]\n" for i in range(n))

def pop(first, last):
    n = last - first + 1
    return ''.join(f"  lwa  r{first + i}, [sp, {4 * i}]\n" for i in range(n)) + f"  add  sp, sp, {4 * n}\n"

# ---- Pictures ----

def copy_picture():
    s = label("copy_picture", "r1 screen, r2 first pixel of the picture, r3 rows")
    s += "  movi r4, 5\n"
    for i in range(8):
        for k in range(4): s += f"  lwa  r{8 + k}, [r2], 4\n"
        for k in range(4): s += f"  swa  r{8 + k}, [r1], 4\n"
    s += """  add  r4, r4, -1
  bnz  copy_line
  movi r4, 5
  add  r2, r2, 128          # to the next row, PICTURE_W - 320 pixels on
  add  r3, r3, -1
  bnz  copy_line
  ret
"""
    return s.replace("  movi r4, 5\n", "  movi r4, 5                # times 128 bytes\ncopy_line:\n", 1)

def clear_words():
    s = label("clear_words", "r1 words, r2 how many, a multiple of 8")
    for i in range(8): s += "  swa  r0, [r1], 4\n"
    return s + """  add  r2, r2, -8
  bnz  clear_words
  ret
"""

def copy_words():
    s = label("copy_words", "r1 to, r2 from, r3 how many words, a multiple of 8")
    for i in range(8): s += f"  lwa  r{8 + i}, [r2], 4\n"
    for i in range(8): s += f"  swa  r{8 + i}, [r1], 4\n"
    return s + """  add  r3, r3, -8
  bnz  copy_words
  ret
"""

def land_paint():
    s = label("land_paint", "r1 out, r2 bytes, r3 what they stand for")
    for i in range(4):
        s += f"""  lba  r4, [r2, {2 * i}]
  lba  r5, [r2, {2 * i + 1}]
  lsl  r4, r4, 1
  lsl  r5, r5, 1
  add  r4, r4, r3
  add  r5, r5, r3
  lda  r4, [r4]
  lda  r5, [r5]
  sda  r4, [r1, {4 * i}]
  sda  r5, [r1, {4 * i + 2}]
"""
    return s + "  ret\n"

# A tone in {t} becomes a screen colour in {a}; {n} holds the table's row for this
# pixel's noise, {m} 0x3FC.
def colour(t, a, b, n, m):
    return f"""  lsr  {a}, {t}, 20
  and  {a}, {a}, {m}
  add  {a}, {a}, {n}
  lba  {a}, [{a}]
  lsr  {b}, {t}, 10
  and  {b}, {b}, {m}
  add  {b}, {b}, {n}
  lba  {b}, [{b}, 1]
  and  {t}, {t}, {m}
  add  {t}, {t}, {n}
  lda  {t}, [{t}, 2]
  or   {a}, {a}, {b}
  or   {a}, {a}, {t}
"""

def shade_run():
    s = label("shade_run", "r1 struct ShadeRow*")
    s += push(20, 26)
    s += """  mov  r15, r1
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
"""
    for k in range(4):
        if k: s += f"shade_pixel{k}:\n"
        if k == 2:
            s += """  lba  r7, [r10], 1         # the next block's direction
  lsl  r7, r7, 12
  add  r7, r13, r7
"""
        s += f"""  # pixel {k}: a cell of colour 0 is air
  lda  r15, [r1], 2
  lsr  r15, r15, 6
  bz   shade_air{k}
  lsl  r15, r15, 2
  add  r15, r15, r7
  lwa  r16, [r15]
  add  r16, r16, r5
  bns  shade_thin{k}         # not opaque: bit 31 is clear, whatever was carried
shade_lit{k}:
  lwa  r19, [r4], 4
""" + colour("r16", "r17", "r18", "r19", "r14") + f"""  sda  r17, [r3], 2
  add  r5, r5, r6
"""
    s += """shade_ran:
  add  r20, r20, -1
  bnz  shade_next
shade_done:
""" + pop(20, 26) + """  ret
"""
    for k in range(4):
        s += f"""shade_air{k}:
  add  r15, r1, r2
  mov  r16, r5
  lda  r15, [r15]
  lsl  r15, r15, 2
  bnz  shade_there{k}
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
  br   {f"shade_pixel{k + 1}" if k < 3 else "shade_far_run"}
shade_wall{k}:
  lda  r15, [r15]
  lsl  r15, r15, 2
  bz   shade_far{k}
shade_there{k}:
  add  r15, r15, r7
  lwa  r15, [r15]
  add  r16, r16, r15
  br   shade_lit{k}
shade_thin{k}:               # an odd tone: the wall behind it wavers
  lwa  r17, [r15]
  add  r15, r1, r2
  and  r17, r17, 1
  bz   shade_wall{k}
  add  r15, r1, r26
  br   shade_wall{k}
shade_far{k}:                # a hole in the wall behind it; what is far has its own light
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
  br   shade_lit{k}
"""
    empty = """  lwa  r15, [r1]
  lwa  r16, [r1, 4]
  or   r15, r15, r16
  bnz  LEAVE
  add  r17, r1, r2
  lwa  r15, [r17, 2]
  lwa  r16, [r17, 6]
  or   r15, r15, r16
  bnz  LEAVE
"""
    s += """shade_far_run:              # a run that ends far away: is there nothing in the next one?
  add  r20, r20, -1
  bz   shade_done
""" + empty.replace("LEAVE", "shade_next") + """  mov  r11, r1               # then its light does not matter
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
""" + """  lba  r15, [r18], 1
  lwa  r16, [r4], 4
  lsl  r15, r15, 2
  add  r15, r15, r16
  lda  r15, [r15, -16384]
  sda  r15, [r3], 2
""" * 4 + """  add  r19, r19, 4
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
"""
    return s

# ---- Light ----

def light_beam(way):
    sign = "" if way == "right" else "-"
    s = label(f"light_beam_{way}", "r1 struct Beam*. Output: r1 is 0 if no light got anywhere.")
    s += push(20, 21)
    s += """  lwa  r2, [r1]             # shares in the row before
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
  bz   beam_WAY_near_done
"""
    def rest(which):
        return f"""  lwa  r19, [r4], {sign}4
  lsr  r19, r19, 27         # solidity
  lsl  r19, r19, 2
  add  r19, r19, r9
  lwa  r19, [r19]
  lba  r18, [r7], 1
  mul  r13, r13, r19
  lsr  r13, r13, 8          # share that gets through
  swa  r13, [r3], {sign}4
  or   r16, r16, r13
  add  r18, r18, r8
  lba  r18, [r18]
  mul  r18, r18, r13
  lsr  r18, r18, 11
  bz   beam_WAY_{which}_next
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
beam_WAY_{which}_next:
  add  r5, r5, {sign}16
"""
    s += f"""beam_WAY_near:
  lwa  r17, [r2], {sign}4         # straight before
  lba  r18, [r6], 1
  sub  r12, r12, r17
  mul  r12, r12, r18
  asr  r12, r12, 8
  add  r13, r17, r12
  mov  r12, r17
""" + rest("near") + """  add  r10, r10, -1
  bnz  beam_WAY_near
beam_WAY_near_done:
  add  r11, r11, 0
  bz   beam_WAY_done
beam_WAY_far:
  lba  r18, [r6], 1
  sub  r17, r12, r13
  mul  r17, r17, r18
  asr  r17, r17, 8
  add  r13, r13, r17
""" + f"  lwa  r12, [r2], {sign}4\n" + rest("far") + """  add  r11, r11, -1
  bnz  beam_WAY_far
beam_WAY_done:
  mov  r1, r16
""" + pop(20, 21) + "  ret\n"
    return s.replace("WAY", way)

def light_spread(way):
    d = 1 if way == "right" else -1
    s = label(f"light_spread_{way}", "r1 struct Glim*, r2 blocks, r3 how many")
    s += f"""  movi r10, 0x3FFF3FFF
  movi r11, 0x03FF03FF
  movi r12, 0x1FFF1FFF
  movi r13, 0xC000C000
  movi r14, 0x3FFF
  lwa  r4, [r1, {-16 * d}]        # red and blue of the last block
  lwa  r5, [r1, {-16 * d + 4}]        # and green
spread_WAY_next:
  lwa  r6, [r2], {4 * d}
  lwa  r7, [r1, {16 * d}]
  add  r4, r4, r7
  lwa  r7, [r1, -1792]
  add  r4, r4, r7
  lwa  r7, [r1, 1792]
  add  r4, r4, r7
  lsr  r4, r4, 2
  and  r4, r4, r10
  lwa  r7, [r1, {16 * d + 4}]
  add  r5, r5, r7
  lwa  r7, [r1, -1788]
  add  r5, r5, r7
  lwa  r7, [r1, 1796]
  add  r5, r5, r7
  lsr  r5, r5, 2
  lsr  r7, r6, 29           # a quarter solid or more
  bnz  spread_WAY_solid
  lsr  r7, r4, 6
  and  r7, r7, r11
  sub  r4, r4, r7
  lsr  r7, r5, 6
  sub  r5, r5, r7
  lsl  r7, r6, 5            # does it shine?
  bnz  spread_WAY_shines
spread_WAY_store:
  swa  r5, [r1, 4]
  swa  r4, [r1], {16 * d}
  add  r3, r3, -1
  bnz  spread_WAY_next
  ret
spread_WAY_solid:           # light seeps in a little way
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
spread_WAY_shines:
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
  bz   spread_WAY_store
  and  r7, r7, 0xC0000000
  bz   spread_WAY_blue
  tncd r4, r4
  lsl  r7, r14, 16
  or   r4, r4, r7
spread_WAY_blue:
  and  r7, r4, 0xC000
  bz   spread_WAY_store
  lsr  r4, r4, 16
  lsl  r4, r4, 16
  or   r4, r4, r14
  br   spread_WAY_store
"""
    return s.replace("WAY", way)

def light_develop():
    s = label("light_develop", "r1 struct Glim*, r2 blocks, r3 open, r4 tone, r5 bright, r6 how many, r7 logs")
    s += """develop_next:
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
"""
    return s

def light_slants():
    return label("light_slants", "r1 bright, r2 lean, r3 slant, r4 how many") + """  lda  r5, [r1, -2]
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
"""

def light_clear():
    s = label("light_clear", "r1 struct Glim*, r2 how many, a multiple of 8")
    for i in range(8): s += f"  swa  r0, [r1, {16 * i + 8}]\n  swa  r0, [r1, {16 * i + 12}]\n"
    return s + """  add  r1, r1, 128
  add  r2, r2, -8
  bnz  light_clear
  ret
"""

def light_move():
    return label("light_move_up", "r1 to, r2 from (struct Glim*), r3 how many") + """  lwa  r4, [r2], 4
  lwa  r5, [r2], 12
  swa  r4, [r1], 4
  swa  r5, [r1], 12
  add  r3, r3, -1
  bnz  light_move_up
  ret
""" + label("light_move_down", "r1 to, r2 from (struct Glim*), r3 how many") + """  add  r4, r3, -1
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
"""

# ---- Creatures ----

def light_row():
    return label("light_row", "r1 out, r2 light above, r3 light below, r4 quarters of the way down, r5 runs") + """  movi r14, 0x3FCFF3FC      # TONE_WHOLE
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
"""

def ball_pixels(way, colour, onward):
    """The pixels of a row of a ball. Left of it they are passed over; behind its
    right edge there is nothing more. colour finds the pixel's colour in r15, onward
    goes on to the place of the next one's."""
    return f"""ball_{way}_next:
  mul  r13, r7, r7
  sub  r13, r6, r13         # how far it bulges out
  bnps ball_{way}_out
  or   r13, r13, r5
  lwa  r14, [r2], 4
  cmp  r13, r14
  bbe  ball_{way}_past          # not more than what is there
  swa  r13, [r2, -4]
  mul  r14, r7, r8
  asr  r14, r14, 16
  add  r14, r14, r9
{colour}  lsl  r14, r14, 8
  or   r14, r14, r15
  sda  r14, [r3], 2
{onward}  add  r7, r7, 16
  add  r4, r4, -1
  bnz  ball_{way}_next
  ret
ball_{way}_out:
  add  r7, r7, 0
  bs   ball_{way}_before
  ret
ball_{way}_before:
  add  r2, r2, 4
ball_{way}_past:
  add  r3, r3, 2
{onward}  add  r7, r7, 16
  add  r4, r4, -1
  bnz  ball_{way}_next
  ret
"""

def skin_ball_row():
    return label("skin_ball_row", "r1 struct BallRow*") + """  lwa  r2, [r1]             # depth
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
""" + ball_pixels("plain", "", "") + """ball_strip:
  lwa  r10, [r1, 32]        # across
  lwa  r11, [r1, 36]
""" + ball_pixels("strip", """  asr  r15, r10, 17
  add  r15, r15, r12
  lba  r15, [r15]
""", "  add  r10, r10, r11\n")

def skin_row_span():
    return label("skin_row_span", "r1 depth, r2 how many, r3 where the end goes; returns the beginning in r1") + """  lsl  r4, r2, 2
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
"""

def skin_disc_rows():
    return label("skin_disc_rows", "r1 struct DiscRows*") + """  lwa  r2, [r1, 4]          # rows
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
"""

def pool_pixels(way, mask, colours):
    """Runs of pixels of one level: mask has its bits, colours its first colour's
    place in the table. Uses r11 to r16."""
    return f"""  add  {mask}, {mask}, 0
  bz   pool_{way}_done
pool_{way}_run:
  ctz  r11, {mask}             # its first pixel
  lsr  r12, {mask}, r11
  not  r12, r12
  ctz  r12, r12             # how many it has
  sub  r13, r0, {mask}
  and  r13, r13, {mask}
  add  r13, r13, {mask}
  and  {mask}, {mask}, r13         # without this run
  lsl  r13, r11, 1
  add  r13, r13, r3
  lsl  r14, r11, 2
  add  r14, r14, r4
pool_{way}_pixel:
  lwa  r15, [r14], 4
  sub  r15, r15, r5
  lsr  r15, r15, 9          # 2 bytes for 1024
  add  r15, r15, r6
  lda  r15, [r15, {colours}]
  sda  r15, [r13], 2
  add  r12, r12, -1
  bnz  pool_{way}_pixel
  add  {mask}, {mask}, 0
  bnz  pool_{way}_run
pool_{way}_done:
"""

def skin_pool_row():
    s = label("skin_pool_row", "r1 struct PoolRow*") + """  lwa  r2, [r1, 4]          # words of bits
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
"""
    for i in range(16): s += f"  swa  r7, [r3, {4 * i}]\n"
    s += """  br   pool_past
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
""" + pool_pixels("middle", "r9", 32) + pool_pixels("lowest", "r10", 0) + pool_pixels("highest", "r8", 64) + """pool_past:
  add  r1, r1, 4
  add  r3, r3, 64
  add  r4, r4, 128
  add  r2, r2, -1
  bnz  pool_next
  ret
"""
    return s

def part_pixel(which, index):
    """One pixel of a part and on to the next; index computes the address of its
    colour in r13. Where nothing is painted, or something nearer is, it is quick."""
    return f"""part_{which}_next:
{index}  lda  r13, [r13]
  add  r8, r8, r10
  lwa  r14, [r2], 4
  add  r13, r13, 0
  bz   part_{which}_past
  cmp  r14, r5
  ba   part_{which}_past          # what is there is nearer
  swa  r5, [r2, -4]
  lsr  r14, r13, 8          # its lean, turned as the part is
  add  r14, r14, r12
  lba  r14, [r14]
  and  r13, r13, 255
  lsl  r14, r14, 8
  or   r13, r13, r14
  sda  r13, [r3], 2
  add  r4, r4, -1
  bnz  part_{which}_next
  ret
part_{which}_past:
  add  r3, r3, 2
  add  r4, r4, -1
  bnz  part_{which}_next
  ret
"""

def skin_part_row():
    return label("skin_part_row", "r1 struct PartRow*") + """  lwa  r2, [r1]             # depth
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
""" + part_pixel("turned", """  asr  r13, r9, 16
  mul  r13, r13, r7
  asr  r14, r8, 16
  add  r13, r13, r14
  lsl  r13, r13, 1
  add  r13, r13, r6
  add  r9, r9, r11
""") + """part_level:                 # all in one row of the picture
  asr  r13, r9, 16
  mul  r13, r13, r7
  lsl  r13, r13, 1
  add  r6, r6, r13
""" + part_pixel("level", """  asr  r13, r8, 16
  lsl  r13, r13, 1
  add  r13, r13, r6
""")

def skin_lay_row():
    return label("skin_lay_row", "r1 struct LayRow*") + push(20, 21) + """  lwa  r2, [r1]             # depth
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
""" + colour("r16", "r17", "r18", "r19", "r12") + """  sda  r17, [r4], 2
  add  r10, r10, 1
  and  r15, r10, 3
  bnz  lay_same
  lwa  r21, [r7], 4
lay_same:
  add  r9, r9, -1
  bnz  lay_next
lay_end:
""" + pop(20, 21) + """  ret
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
"""

print(HEAD + copy_picture() + clear_words() + copy_words() + land_paint() + shade_run() + light_beam("right") + light_beam("left")
      + light_spread("right") + light_spread("left") + light_develop() + light_slants() + light_clear() + light_move()
      + light_row() + skin_ball_row() + skin_part_row() + skin_disc_rows() + skin_pool_row() + skin_row_span() + skin_lay_row(), end="")
