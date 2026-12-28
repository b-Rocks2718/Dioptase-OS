"""Writes facet.s, the painter of textured faces. From root/overdrive2:

    python3 tools/draw/facets.py > facet.s

The loops need nearly every register, and the one over the pixels stands there four times for each of four kinds of
face, once for every column of the dither. So registers have names here, and the pixels are written by a function.
What it does is in facet.c, in C; overdrive2_draw.test compares the two bit by bit."""
import re

# What the hands run for most of a picture lies on few pages of code: a core remembers the translation of only 16.
# So this program writes to one of several pages at a time, and joins them at the end.
pages = {}
out = None


def page(name):
    """Go on writing at the end of that page."""
    global out
    out = pages.setdefault(name, [])


page("head")


def code(text, **names):
    """Append lines with every {name} replaced by its register or number."""
    for line in text.strip("\n").split("\n"):
        out.append(re.sub(r"\{(\w+)\}", lambda m: str(names[m.group(1)]), line).rstrip())


def table(names):
    """The register names of a routine as a comment."""
    line = "#"
    for k, v in names.items():
        word = " %s %s," % (v, k)
        if len(line) + len(word) > 78:
            out.append(line)
            line = "#"
        line += word
    out.append(line.rstrip(",") + ".")


SAVE = ["ra", "bp"] + ["r%d" % i for i in range(20, 28)]

# Words of the frame. Each plane has its value in column 0 of row 0 of the picture (AT) and its steps down (Y) and to
# the right (X). A side of the triangle has a fraction of its length in 2.30 for the next row (T, and DT a row), its
# width (W) and where it starts (B).
SLOTS = """F TEX FLAGS PA PC PD SLOW HALF POINTS FACES LIST COUNTED PIECES PANES GLEAM STACK
TOP BOTTOM CLOSE HAZE MIST
LT LDT LW LB RT RDT RW RB NT NDT NW NB SHORT ROW UNTIL END
PIC DEEP SURF HOLES GLASS MOST FOG FINE DROP FLAT SAME DRAWN HIDDEN WIDE DQ STEP QNOW
QAT QY UVAT UVY RBAT RBX RBY GAT GX GY
WAT WY WX UAT UY UX VAT VY VX RAT RY RX HAT HY HX BAT BY BX
WNOW UNOW VNOW RNOW HNOW BNOW LONGEST M COUNT ONEU ONEV ONER ONEH ONEB COLUMN LEFT MIP""".split()
SLOT = {n: 4 * i for i, n in enumerate(SLOTS)}
# The dither of four rows and columns behind them, as in span_pairs.
SLOT["PAIRS"] = 4 * len(SLOTS)
assert SLOT["PAIRS"] + 128 + 256 <= 1536
SLOT.update({"PAIRS%d" % i: SLOT["PAIRS"] + i for i in range(0, 32, 4)})
BELOW = 256

code("""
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
# sp points %d bytes behind its beginning while faces are painted, with
# room for an interrupt in kernel mode, and the caller's sp waits in it. So
# the painter must not be entered twice; before it calls paint_face it goes
# back to the real stack. Each drawing process has its own copy.
facet_desk:
  .space 1536
  .global span_mist
span_mist:                          # unsigned char[512], span.h
  .space 2560
  .text
""" % BELOW)
page("pixels")

# ---- Pixels ----

# While a run is drawn. In `still` runs n0 to n3 hold the light of each column.
R = dict(pic="r1", deep="r2", surf="r3", left="r4", q="r5", dq="r6", uv="r7", duv="r8", light="r9", step="r10",
         map="r11", ink="r12", su="r13", sv="r14", mv="r15", t0="r16", t1="r17", haze="r18", mat="r19",
         n0="r20", n1="r21", n2="r22", n3="r23", bits="r24", a="r25", b="r26", c="r27", ret="ra")
R.update(SLOT)


def pixel(kind, i, sure=False):
    """One pixel of column i of the dither. Kinds: s for one light in the whole run, m for one that moves; h for
    pictures with holes, g for glass. `sure`: at least four pixels from
    column 0 on are left, and were counted before."""
    still, holes, glass = kind[0] == "s", "h" in kind, "g" in kind
    n = dict(R, i=i, at=2 * i, kind=kind + ".sure" if sure else kind, n=R["n%d" % i], t=R["t%d" % (i & 1)])
    code("""
pixel.{kind}{i}:
  lsr {a}, {q}, 14
  lda {b}, [{deep}, {at}]
  cmp {a}, {b}
""" + ("  bl" if glass else "  ble") + """ pixel.{kind}{i}.next
""" + ("" if holes or glass else "  sda {a}, [{deep}, {at}]\n") + """
  lsr {a}, {uv}, {su}
  lsr {b}, {uv}, {sv}
  and {b}, {b}, {mv}
  or {a}, {a}, {b}
  add {a}, {a}, {map}
  lba {a}, [{a}]
  lsl {a}, {a}, 2
""" + ("""
  bz pixel.{kind}{i}.next
""" + ("" if glass else """
  lsr {b}, {q}, 14
  sda {b}, [{deep}, {at}]
""") if holes else "") + """
  add {a}, {a}, {ink}
  lwa {a}, [{a}]
""" + ("  or {a}, {a}, {n}\n" if still else """
  add {b}, {light}, {n}
  and {b}, {b}, {bits}
  or {a}, {a}, {b}
""") + """
  lsl {b}, {a}, 21
  lsr {b}, {b}, 22
  add {b}, {b}, {t}
  lba {b}, [{b}]
  lsl {c}, {a}, 11
  lsr {c}, {c}, 22
  add {c}, {c}, {t}
  lba {c}, [{c}]
  lsr {a}, {a}, 21
  add {a}, {a}, {t}
  lba {a}, [{a}]
  lsl {c}, {c}, 4
  or {b}, {b}, {c}
  lsl {a}, {a}, 8
  or {b}, {b}, {a}
  add {b}, {b}, {haze}
  lda {b}, [{b}]
""" + ("""
  lda {a}, [{pic}, {at}]
  xor {c}, {a}, {b}
  and {c}, {c}, {mat}        # 0xeee
  lsr {c}, {c}, 1
  and {b}, {b}, {a}
  add {b}, {b}, {c}
""" if glass else "") + """
  sda {b}, [{pic}, {at}]
""" + ("" if glass else "  sba {mat}, [{surf}, {i}]\n") + """
pixel.{kind}{i}.next:
""" + ("" if sure else """
  add {left}, {left}, -1
  bza {ret}
""") + """
  add {q}, {q}, {dq}
  add {uv}, {uv}, {duv}
""" + ("" if still else "  add {light}, {light}, {step}\n"), **n)


def laid(kind, i, sure=False):
    """One pixel of light, b, or shadow, d, on the road. bits and mat hold the masks of spread channels."""
    n = dict(R, i=i, at=2 * i, kind=kind + ".sure" if sure else kind)
    code("""
pixel.{kind}{i}:
  lsr {a}, {uv}, {su}
  lsr {b}, {uv}, {sv}
  and {b}, {b}, {mv}
  or {a}, {a}, {b}
  add {a}, {a}, {map}
  lba {a}, [{a}]
  cmp {a}, r0
  bz pixel.{kind}{i}.next
  lba {b}, [{surf}, {i}]
  and {b}, {b}, 16           # FACE_ROAD
  bz pixel.{kind}{i}.next
  lsr {b}, {q}, 14
  lda {c}, [{deep}, {at}]
  sub {c}, {c}, {b}
  lsr {b}, {b}, 3
  add {b}, {b}, 3
  add {c}, {c}, {b}
  add {b}, {b}, {b}
  cmp {c}, {b}
  ba pixel.{kind}{i}.next
  lda {b}, [{pic}, {at}]
  lsl {c}, {b}, 12
  or {b}, {b}, {c}
  and {b}, {b}, {bits}
""" + ("""
  lsl {a}, {a}, 2
  add {a}, {a}, {ink}
  lwa {a}, [{a}]
  add {b}, {b}, {a}
  and {c}, {b}, {mat}
  lsr {a}, {c}, 4
  sub {c}, {c}, {a}
  or {b}, {b}, {c}
""" if kind == "b" else """
  sub {a}, {a}, 16
  mul {b}, {b}, {a}
  lsr {b}, {b}, 4
""") + """
  and {b}, {b}, {bits}
  lsr {c}, {b}, 12
  or {b}, {b}, {c}
  sda {b}, [{pic}, {at}]
pixel.{kind}{i}.next:
""" + ("" if sure else """
  add {left}, {left}, -1
  bza {ret}
""") + """
  add {q}, {q}, {dq}
  add {uv}, {uv}, {duv}
""", **n)


code("""
# Pixels of one run, entered at the column of the first. They return when
# none are left. The picture's colour carries at most ten bits of each
# channel, light above ink, which choose a tone; three doubled tones are
# the place of a colour in the table of haze.
""")
table({k: v for k, v in R.items() if k in "pic deep surf left q dq uv duv light step map ink su sv mv t0 t1 haze mat n0 n1 n2 n3 bits a b c ret".split()})
SIZE = {}
SURE = ("s", "m", "b")              # kinds with a second loop for whole groups of four
for kind in ("s", "m", "sh", "mh", "mg", "mhg", "b", "d"):
    page("pixels" if kind in ("s", "m") else "other")
    for i in range(4):
        first = len(out)
        (laid if kind in "bd" else pixel)(kind, i)
        SIZE[kind] = 4 * sum(line.startswith("  ") for line in out[first:])
    code("""
  add {pic}, {pic}, 8
  add {deep}, {deep}, 8
  add {surf}, {surf}, 4
  add {left}, {left}, -4
  bns pixel.{kind}.sure0
  add {left}, {left}, 4
  br pixel.{kind}0
pixel.{kind}.end:
  add {left}, {left}, 4
  bza {ret}
  br pixel.{kind}0
""" if kind in SURE else """
  add {pic}, {pic}, 8
  add {deep}, {deep}, 8
  add {surf}, {surf}, 4
  br pixel.{kind}0
""", **dict(R, kind=kind))
    if kind in SURE:
        for i in range(4):
            (laid if kind in "bd" else pixel)(kind, i, True)
        code("""
  add {pic}, {pic}, 8
  add {deep}, {deep}, 8
  add {surf}, {surf}, 4
  add {left}, {left}, -4
  bns pixel.{kind}.sure0
  br pixel.{kind}.end
""", **dict(R, kind=kind))

# ---- Which halves of a face ----

T = dict(pts="r1", f="r2", tex="r3", pa="r4", pb="r5", pc="r6", pd="r7", flags="r8", slow="r9", ya="r10", yb="r11",
         yc="r12", xa="r13", xb="r14", xc="r15", t="r16", u="r17", v="r18", w="r19")


def half(name, reject, slow, paint):
    """To `reject` if this half cannot be seen, to `slow` if it must be cut, else to `paint`."""
    code("""
  lwa {ya}, [{pa}, V_OUTSIDE]
  lwa {yb}, [{pb}, V_OUTSIDE]
  lwa {yc}, [{pc}, V_OUTSIDE]
  and {t}, {ya}, {yb}
  and {t}, {t}, {yc}
  bnz {reject}
  or {t}, {ya}, {yb}
  or {t}, {t}, {yc}
  and {t}, {t}, 16           # BEHIND
  bnz {slow}
  # Far rails and signs often fit between the centres of pixels.
  lwa {ya}, [{pa}, V_SY]
  lwa {yb}, [{pb}, V_SY]
  lwa {yc}, [{pc}, V_SY]
  add {t}, {ya}, 7
  asr {t}, {t}, 4
  add {u}, {yb}, 7
  asr {u}, {u}, 4
  cmp {u}, {t}
  bnz half.{name}.tall
  add {u}, {yc}, 7
  asr {u}, {u}, 4
  cmp {u}, {t}
  bz {reject}
half.{name}.tall:
  lwa {xa}, [{pa}, V_SX]
  lwa {xb}, [{pb}, V_SX]
  lwa {xc}, [{pc}, V_SX]
  add {t}, {xa}, 7
  asr {t}, {t}, 4
  add {u}, {xb}, 7
  asr {u}, {u}, 4
  cmp {u}, {t}
  bnz half.{name}.wide
  add {u}, {xc}, 7
  asr {u}, {u}, 4
  cmp {u}, {t}
  bz {reject}
half.{name}.wide:
  and {t}, {flags}, 2        # FACE_BOTH
  bnz {paint}
  # Most faces turned away end here. Where the products do not fit
  # facet_paint finds out.
  sub {xb}, {xb}, {xa}
  sub {xc}, {xc}, {xa}
  sub {yb}, {yb}, {ya}
  sub {yc}, {yc}, {ya}
  movi {w}, 32768
  add {t}, {xb}, {w}
  add {u}, {xc}, {w}
  or {t}, {t}, {u}
  add {u}, {yb}, {w}
  or {t}, {t}, {u}
  add {u}, {yc}, {w}
  or {t}, {t}, {u}
  lsr {t}, {t}, 16
  bnz {paint}
  mul {t}, {xb}, {yc}
  mul {u}, {yb}, {xc}
  cmp {t}, {u}
  bl {reject}
  br {paint}
""", **dict(T, name=name, reject=reject, slow=slow, paint=paint))


page("faces")
code("""
# Three ways in. The first paints faces numbered in a list: r1 their
# corners, r2 the faces of the chunk, r3 the list of shorts, r4 how many,
# r5 the chunk's struct Piece, whose numbers begin at 512 (JOB_FACES). What
# is not for this painter goes to paint_face.
  .global facet_list
facet_list:
""")


def enter():
    for r in SAVE:
        out.append("  push %s" % r)
    code("""
  adpc r19, facet_desk + %d
  swa sp, [r19, {STACK}]
  mov sp, r19
""" % BELOW, **SLOT)


enter()
code("""
  swa r1, [sp, {POINTS}]
  swa r2, [sp, {FACES}]
  swa r3, [sp, {LIST}]
  swa r4, [sp, {COUNTED}]
  swa r5, [sp, {PIECES}]
  swa r0, [sp, {PANES}]
""", **SLOT)
code("""
  br list.next

# r1 corners, r2 a face, r3 its picture: both halves in the rows top_row to
# end_row. Returns in r1 which halves, 1 and 2, reach behind the near plane
# and are left to the caller.
  .global facet_face
facet_face:
""")
enter()
code("""
  swa r0, [sp, {COUNTED}]
face.begin:
  lda {flags}, [{f}, F_FLAGS]
face.known:
  lba {pa}, [{f}]
  mul {pa}, {pa}, V_BYTES
  add {pa}, {pa}, {pts}
  lba {pb}, [{f}, 1]
  mul {pb}, {pb}, V_BYTES
  add {pb}, {pb}, {pts}
  lba {pc}, [{f}, 2]
  mul {pc}, {pc}, V_BYTES
  add {pc}, {pc}, {pts}
  lba {pd}, [{f}, 3]
  mul {pd}, {pd}, V_BYTES
  add {pd}, {pd}, {pts}
half.begin:
  swa r0, [sp, {SLOW}]
  swa r0, [sp, {HALF}]
  swa {pa}, [sp, {PA}]
  swa {pc}, [sp, {PC}]
  swa {pd}, [sp, {PD}]
  swa {f}, [sp, {F}]
  swa {tex}, [sp, {TEX}]
  swa {flags}, [sp, {FLAGS}]
""", **dict(T, **SLOT))
half("1", "half.other", "half.behind", "facet_paint")
code("""

# r1 panes of a figure (facet.h), r2 a list of shorts, r3 how many, r4 its
# corners, r5 the same corners as they gleam, r6 its picture.
  .global facet_panes
facet_panes:
""")
enter()
code("""
  swa r1, [sp, {PANES}]
  swa r2, [sp, {LIST}]
  swa r3, [sp, {COUNTED}]
  swa r4, [sp, {POINTS}]
  swa r5, [sp, {GLEAM}]
  swa r6, [sp, {TEX}]
  mov {f}, r1
  br pane.next
""", **dict(T, **SLOT))
page("other")
code("""
pane.special:
  # This one is to be cut: paint_three does it, with corners of its own.
  # The same five corners as in pane.next, for the last number of the list.
  lwa {t}, [sp, {LIST}]
  lda {t}, [{t}, -2]
  mul {t}, {t}, PANE_BYTES
  add r4, {f}, {t}
  lwa r5, [sp, {TEX}]
  lwa {u}, [sp, {POINTS}]
  lba {t}, [r4, PANE_SHINY]
  cmp {t}, r0
  bz pane.plain
  lwa {u}, [sp, {GLEAM}]
pane.plain:
  lda r1, [r4, PANE_CORNER]
  mul r1, r1, V_BYTES
  add r1, r1, {u}
  lda r2, [r4, PANE_CORNER + 2]
  mul r2, r2, V_BYTES
  add r2, r2, {u}
  lda r3, [r4, PANE_CORNER + 4]
  mul r3, r3, V_BYTES
  add r3, r3, {u}
  lwa r19, [sp, {STACK}]
""" + """
  lwa r18, [sp, {PANES}]
  swa r18, [r19, -4]
  lwa r18, [sp, {LIST}]
  swa r18, [r19, -8]
  lwa r18, [sp, {COUNTED}]
  swa r18, [r19, -12]
  lwa r18, [sp, {POINTS}]
  swa r18, [r19, -16]
  lwa r18, [sp, {GLEAM}]
  swa r18, [r19, -20]
  lwa r18, [sp, {TEX}]
  swa r18, [r19, -24]
  add sp, r19, -24
  call paint_three
  adpc r19, facet_desk + %d
""" % BELOW + """
  lwa r18, [sp, 20]
  swa r18, [r19, {PANES}]
  lwa r18, [sp, 16]
  swa r18, [r19, {LIST}]
  lwa r18, [sp, 12]
  swa r18, [r19, {COUNTED}]
  lwa r18, [sp, 8]
  swa r18, [r19, {POINTS}]
  lwa r18, [sp, 4]
  swa r18, [r19, {GLEAM}]
  lwa r18, [sp, 0]
  swa r18, [r19, {TEX}]
  add r18, sp, 24
  swa r18, [r19, {STACK}]
  mov sp, r19
  lwa {f}, [sp, {PANES}]
  br pane.next
""", **dict(T, **SLOT))
page("faces")
code("""

# r1 to r3 the corners of a triangle, r4 a face with its flags and texels,
# r5 its picture: one half of a face. Returns r1 = 1 if it must be cut.
  .global facet_three
facet_three:
""")
enter()
code("""
  mov {t}, r4
  mov {u}, r5
  mov {pc}, r3
  mov {pd}, r3
  mov {pb}, r2
  mov {pa}, r1
  mov {f}, {t}
  mov {tex}, {u}
  lda {flags}, [{f}, F_FLAGS]
  swa r0, [sp, {COUNTED}]
  br half.begin
half.behind:
  add {t}, r0, 1
  swa {t}, [sp, {SLOW}]
  br half.other
paint.half:
  # The other half, unless this was it.
  lwa {t}, [sp, {HALF}]
  cmp {t}, r0
  bnz half.none
  lwa {pc}, [sp, {PC}]
  lwa {pd}, [sp, {PD}]
  cmp {pc}, {pd}
  bz half.none
  lwa {pa}, [sp, {PA}]
  lwa {f}, [sp, {F}]
  lwa {tex}, [sp, {TEX}]
  lwa {flags}, [sp, {FLAGS}]
half.other:
  cmp {pc}, {pd}
  bz half.none
  add {t}, r0, 2
  swa {t}, [sp, {HALF}]
  mov {pb}, {pc}
  mov {pc}, {pd}
""", **dict(T, **SLOT))
half("2", "half.none", "half.behind2", "facet_paint")
code("""
half.behind2:
  lwa {t}, [sp, {SLOW}]
  add {t}, {t}, 2
  swa {t}, [sp, {SLOW}]
half.none:
  lwa {t}, [sp, {COUNTED}]
  cmp {t}, r0
  bz face.last
  lwa {f}, [sp, {PANES}]
  cmp {f}, r0
  bnz pane.done
  lwa {t}, [sp, {SLOW}]
  cmp {t}, r0
  bnz list.special
list.next:
  lwa {t}, [sp, {COUNTED}]
  add {t}, {t}, -1
  bs face.last
  swa {t}, [sp, {COUNTED}]
  lwa {u}, [sp, {LIST}]
  lda {t}, [{u}], 2
  swa {u}, [sp, {LIST}]
  cmp {t}, 512
  ble list.piece             # 512 <= t
  lwa {pts}, [sp, {POINTS}]
  lwa {f}, [sp, {FACES}]
  mul {t}, {t}, F_BYTES
  add {f}, {f}, {t}
  br list.face
list.piece:
  add {t}, {t}, -512
  mul {t}, {t}, PIECE_BYTES
  lwa {pts}, [sp, {PIECES}]
  add {pts}, {pts}, {t}
  add {f}, {pts}, PIECE_FACE
list.face:
  lda {t}, [{f}, F_TEX]
  lsl {t}, {t}, 5            # of struct Picture
  adpc {tex}, g_textures
  add {tex}, {tex}, {t}
  lda {flags}, [{f}, F_FLAGS]
  and {t}, {flags}, 96       # FACE_FILM and FACE_OLD
  bz face.known
  swa {f}, [sp, {F}]
  swa {tex}, [sp, {TEX}]
  swa {pts}, [sp, {PA}]
  br list.call
list.special:
  # Not cut yet: there were too many. The corners once more, from the
  # first one of the face.
  lwa {f}, [sp, {F}]
  lba {t}, [{f}]
  mul {t}, {t}, V_BYTES
  lwa {pts}, [sp, {PA}]
  sub {pts}, {pts}, {t}
  lwa {tex}, [sp, {TEX}]
list.call:
  # paint_face may come back here for the pieces that it cuts.
  lwa r19, [sp, {STACK}]
  lwa r18, [sp, {POINTS}]
  swa r18, [r19, -4]
  lwa r18, [sp, {FACES}]
  swa r18, [r19, -8]
  lwa r18, [sp, {LIST}]
  swa r18, [r19, -12]
  lwa r18, [sp, {COUNTED}]
  swa r18, [r19, -16]
  lwa r18, [sp, {PIECES}]
  swa r18, [r19, -20]
  add sp, r19, -20
  call paint_face
  adpc r19, facet_desk + %d
  lwa r18, [sp, 16]
  swa r18, [r19, {POINTS}]
  lwa r18, [sp, 12]
  swa r18, [r19, {FACES}]
  lwa r18, [sp, 8]
  swa r18, [r19, {LIST}]
  lwa r18, [sp, 4]
  swa r18, [r19, {COUNTED}]
  lwa r18, [sp, 0]
  swa r18, [r19, {PIECES}]
  add r18, sp, 20
  swa r18, [r19, {STACK}]
  mov sp, r19
  swa r0, [sp, {PANES}]
  br list.next
pane.done:
  lwa {t}, [sp, {SLOW}]
  cmp {t}, r0
  bnz pane.special
pane.next:
  lwa {t}, [sp, {COUNTED}]
  add {t}, {t}, -1
  bs face.last
  swa {t}, [sp, {COUNTED}]
  lwa {u}, [sp, {LIST}]
  lda {t}, [{u}], 2
  swa {u}, [sp, {LIST}]
  mul {t}, {t}, PANE_BYTES
  add {f}, {f}, {t}
pane.face:
  lwa {tex}, [sp, {TEX}]
  lwa {u}, [sp, {POINTS}]
  lba {t}, [{f}, PANE_SHINY]
  cmp {t}, r0
  bz pane.dull
  lwa {u}, [sp, {GLEAM}]
pane.dull:
  lda {pa}, [{f}, PANE_CORNER]
  mul {pa}, {pa}, V_BYTES
  add {pa}, {pa}, {u}
  lda {pb}, [{f}, PANE_CORNER + 2]
  mul {pb}, {pb}, V_BYTES
  add {pb}, {pb}, {u}
  lda {pc}, [{f}, PANE_CORNER + 4]
  mul {pc}, {pc}, V_BYTES
  add {pc}, {pc}, {u}
  mov {pd}, {pc}
  lda {flags}, [{f}, F_FLAGS]
  br half.begin
face.last:
  lwa r1, [sp, {SLOW}]
  lwa sp, [sp, {STACK}]
""" % BELOW, **dict(T, **SLOT))
for r_ in reversed(SAVE):
    out.append("  pop %s" % r_)
out.append("  ret")

# ---- One triangle ----

# Corners a, b, c with p the vertex and i the face's address plus twice the number of the corner.
A = dict(SLOT, f="r2", tex="r3", pa="r4", pb="r5", pc="r6", flags="r8",
         ia="r7", ib="r9", ic="r10", ya="r11", yb="r12", yc="r13", turned="r14",
         ax="r15", xb="r16", xc="r17", wide="r18", area="r19", first="r20", last="r21", row0="r22",
         t="r23", u="r24", v="r25", w="r26", k="r27", e="ra", n="bp", qa="r14", qb="r1", qc="r2")

code("""

# One triangle; the frame is there. pa, pb, pc its corners in the order of
# its winding.
facet_paint:
  lwa {t}, [sp, {HALF}]
  mov {ia}, {f}
  add {ib}, {f}, 2
  add {ib}, {ib}, {t}
  add {ic}, {ib}, 2
  lwa {ya}, [{pa}, V_SY]
  lwa {yb}, [{pb}, V_SY]
  lwa {yc}, [{pc}, V_SY]
  mov {turned}, r0
""", **A)


def swap(name, p, q):
    code("""
  cmp {y%s}, {y%s}
  ble sort.%s
  mov {t}, {y%s}
  mov {y%s}, {y%s}
  mov {y%s}, {t}
  mov {t}, {p%s}
  mov {p%s}, {p%s}
  mov {p%s}, {t}
  mov {t}, {i%s}
  mov {i%s}, {i%s}
  mov {i%s}, {t}
  xor {turned}, {turned}, 1
sort.%s:
""" % (p, q, name, p, p, q, q, p, p, q, q, p, p, q, q, name), **A)


swap("ab", "a", "b")
swap("bc", "b", "c")
swap("ab2", "a", "b")
code("""
  # Rows, before anything else.
  add {row0}, {ya}, 7
  asr {row0}, {row0}, 4
  cmp {row0}, r0
  cmovl {row0}, r0
  lwa {first}, [sp, {TOP}]
  cmp {first}, {row0}
  cmovl {first}, {row0}
  add {last}, {yc}, 7
  asr {last}, {last}, 4
  lwa {t}, [sp, {BOTTOM}]
  cmp {last}, {t}
  cmovg {last}, {t}
  cmp {first}, {last}
  bge paint.half
  lwa {ax}, [{pa}, V_SX]
  lwa {xb}, [{pb}, V_SX]
  sub {xb}, {xb}, {ax}
  lwa {xc}, [{pc}, V_SX]
  sub {xc}, {xc}, {ax}
  sub {yb}, {yb}, {ya}
  sub {yc}, {yc}, {ya}
  sub {wide}, r0, {xb}
  cmovs {wide}, {xb}
  sub {t}, r0, {xc}
  cmovs {t}, {xc}
  cmp {wide}, {t}
  cmovl {wide}, {t}
  cmp {wide}, {yc}
  cmovl {wide}, {yc}
  swa {wide}, [sp, {WIDE}]
  clz {e}, {wide}
  # Twice the area, exactly or of a large one the upper 29 bits.
  cmp {e}, 17                # whether 17 >= e: 16384 or more
  bge area.large
  mul {area}, {xb}, {yc}
  mul {t}, {yb}, {xc}
  br area.done
area.large:
  add {t}, {e}, -2
  lsl {u}, {xb}, {t}
  lsl {v}, {yc}, {t}
  mulh {area}, {u}, {v}
  lsl {u}, {yb}, {t}
  lsl {v}, {xc}, {t}
  mulh {t}, {u}, {v}
area.done:
  sub {area}, {area}, {t}
  bz paint.half
  sets {t}
  xor {t}, {t}, {turned}
  bz area.facing
  and {t}, {flags}, 2        # FACE_BOTH
  bz paint.half
area.facing:
  # The sides. The left one of the two structs is the long side where the
  # area is positive.
  swa {first}, [sp, {ROW}]
  swa {last}, [sp, {END}]
  add {w}, sp, {LT}
  add {k}, sp, {RT}
  cmp {area}, r0
  bge side.which
  mov {t}, {w}
  mov {w}, {k}
  mov {k}, {t}
side.which:
  swa {k}, [sp, {SHORT}]
  lsl {u}, {first}, 4
  add {u}, {u}, 8
  sub {u}, {u}, {ya}         # sixteenths from the upper corner to the first row
  movi {n}, 0x40000000
  div {t}, {n}, {yc}
  mul {v}, {t}, {u}
  swa {v}, [{w}]
  lsl {t}, {t}, 4
  swa {t}, [{w}, 4]
  lsl {t}, {xc}, 8
  swa {t}, [{w}, 8]
  lsl {t}, {ax}, 6
  add {t}, {t}, 511
  swa {t}, [{w}, 12]
  # The knee is the first row that crosses the lower short side.
  add {w}, {ya}, {yb}
  add {w}, {w}, 7
  asr {w}, {w}, 4
  cmp {first}, {w}
  bge side.lower
  swa {t}, [{k}, 12]
  div {t}, {n}, {yb}
  mul {v}, {t}, {u}
  swa {v}, [{k}]
  lsl {t}, {t}, 4
  swa {t}, [{k}, 4]
  lsl {t}, {xb}, 8
  swa {t}, [{k}, 8]
  cmp {w}, {last}
  bge side.one
  swa {w}, [sp, {UNTIL}]
  add {k}, sp, {NT}
  lsl {u}, {w}, 4
  add {u}, {u}, 8
  sub {u}, {u}, {ya}
  br side.second
side.one:
  swa {last}, [sp, {UNTIL}]
  br side.done
side.lower:
  swa {last}, [sp, {UNTIL}]
side.second:
  sub {t}, {yc}, {yb}
  div {t}, {n}, {t}
  sub {u}, {u}, {yb}
  mul {v}, {t}, {u}
  swa {v}, [{k}]
  lsl {t}, {t}, 4
  swa {t}, [{k}, 4]
  sub {t}, {xc}, {xb}
  lsl {t}, {t}, 8
  swa {t}, [{k}, 8]
  add {t}, {ax}, {xb}
  lsl {t}, {t}, 6
  add {t}, {t}, 511
  swa {t}, [{k}, 12]
side.done:
  swa r0, [sp, {DRAWN}]
  # Evenly or steeply, see facet.c.
  lwa {qa}, [{pa}, V_Q]
  lwa {qb}, [{pb}, V_Q]
  lwa {qc}, [{pc}, V_Q]
  mov {t}, {qa}              # least
  cmp {t}, {qb}
  cmovg {t}, {qb}
  cmp {t}, {qc}
  cmovg {t}, {qc}
  mov {u}, {qa}              # most
  cmp {u}, {qb}
  cmovl {u}, {qb}
  cmp {u}, {qc}
  cmovl {u}, {qc}
  sub {v}, {u}, {t}          # deep
  movi {w}, 1024             # FACET_EVEN
  cmp {wide}, {w}
  bg steep.setup
  sub {w}, r0, {area}
  cmovs {w}, {area}
  clz {n}, {w}
  add {k}, {e}, 9
  sub {k}, {k}, {n}          # the shift
  cmp {k}, 12
  bg steep.setup             # 12 > shift: a splinter
  movi {first}, 0x200000
  cmp {v}, {first}
  bge steep.setup
  lsr {first}, {wide}, 4
  mul {first}, {first}, {v}
  lsl {t}, {t}, 1
  cmp {first}, {t}
  bg steep.setup
  lwa {t}, [sp, {CLOSE}]
  cmp {t}, r0
  bnz steep.setup
""", **A)

# ---- Evenly stepped ----

# From the differences of the corners to factors a0, a1, d0, d1 in the same registers.
E = dict(A, a0="r13", a1="r12", d0="r17", d1="r16", fx="r20", rest="r21", rows="r22", c0="r15", shift="r27",
         x="r23", y="r24", at="r25", db="r26", dc="r18", s="r19", half="ra", t="r11", u="bp", v="r1", w="r2")


def plane(shift="{s}"):
    """Steps and the value in column 0 of row 0 from at, db and dc."""
    code("""
  mul {x}, {db}, {a0}
  mul {t}, {dc}, {a1}
  sub {x}, {x}, {t}
  add {x}, {x}, {half}
  asr {x}, {x}, {s}
  mul {y}, {dc}, {d1}
  mul {t}, {db}, {d0}
  sub {y}, {y}, {t}
  add {y}, {y}, {half}
  asr {y}, {y}, {s}
  mul {t}, {y}, {rows}
  add {at}, {at}, {t}
  asr {t}, {x}, 4
  mul {t}, {t}, {fx}
  add {at}, {at}, {t}
  asr {t}, {y}, 4
  mul {t}, {t}, {rest}
  add {at}, {at}, {t}
  mul {t}, {x}, {c0}
  sub {at}, {at}, {t}
""", **E)


def rounding():
    """`half` for the shift s."""
    code("""
  add {half}, r0, 1
  lsl {half}, {half}, {s}
  lsr {half}, {half}, 1
""", **E)


code("""
  # {w} is the area without its sign, {n} its leading zeros, {v} the
  # difference in depth. The inverse of the triangle in four numbers of
  # fourteen bits.
  lsl {w}, {w}, {n}
  lsr {w}, {w}, 16
  sub {t}, r0, {w}
  cmp {area}, r0
  cmovl {w}, {t}
  add {t}, {e}, -3
  lsl {yc}, {yc}, {t}
  div {yc}, {yc}, {w}
  lsl {yb}, {yb}, {t}
  div {yb}, {yb}, {w}
  lsl {xc}, {xc}, {t}
  div {xc}, {xc}, {w}
  lsl {xb}, {xb}, {t}
  div {xb}, {xb}, {w}
  # Where its first pixel lies: column c0 with its centre fx sixteenths to
  # the right, and rows and rest below, from row 0 of the picture.
  lsl {t}, {row0}, 4
  add {t}, {t}, 8
  sub {t}, {t}, {ya}
  and {last}, {t}, 15
  asr {t}, {t}, 4
  sub {row0}, {t}, {row0}
  and {t}, {ax}, 15
  sub {first}, {t}, 8
  asr {ax}, {ax}, 4
""", **A)
code("""
  # Nearness, 16384 to one of the depth buffer. Fifteen bits of its
  # differences are enough. {v0} is their size.
  clz {t}, {v0}
  sub {t}, {t}, 17
  cmp {t}, r0
  cmovl {t}, r0
  sub {db}, {qb}, {qa}
  asr {db}, {db}, {t}
  sub {dc}, {qc}, {qa}
  asr {dc}, {dc}, {t}
  add {s}, {shift}, -6
  sub {s}, {s}, {t}
  lsl {at}, {qa}, 6
""", **dict(E, v0=A["v"]))
rounding()
plane()
code("""
  swa {at}, [sp, {QAT}]
  swa {y}, [sp, {QY}]
  swa {x}, [sp, {DQ}]
""", **E)


def lights(prefix):
    """r, g and b of the corners a, b and c: one light for the face goes to SAME, sets FLAT and jumps to PREFIX.flat,
    else on with PREFIX.lit."""
    n = dict(E, la="r23", lb="r26", lc="r18", ga="r25", ba="r24", t="r11", u="bp", p=prefix)
    code("""
  movi {t}, 0x804            # CAST_LENS and FACE_GLOW
  and {t}, {t}, {flags}
  bz {p}.worn
  add {la}, r0, 256
  add {lb}, r0, 495
  and {t}, {t}, 2048
  cmovnz {la}, {lb}
  mov {ga}, {la}
  mov {ba}, {la}
  br {p}.alike
{p}.worn:
  lwa {la}, [{pa}, V_R]
  lwa {lb}, [{pb}, V_R]
  lwa {lc}, [{pc}, V_R]
  lwa {ga}, [{pa}, V_G]
  lwa {ba}, [{pa}, V_B]
  xor {t}, {la}, {lb}
  xor {u}, {la}, {lc}
  or {t}, {t}, {u}
  bnz {p}.lit
  lwa {t}, [{pb}, V_G]
  xor {t}, {t}, {ga}
  lwa {u}, [{pc}, V_G]
  xor {u}, {u}, {ga}
  or {t}, {t}, {u}
  bnz {p}.lit
  lwa {t}, [{pb}, V_B]
  xor {t}, {t}, {ba}
  lwa {u}, [{pc}, V_B]
  xor {u}, {u}, {ba}
  or {t}, {t}, {u}
  bnz {p}.lit
{p}.alike:
  # Half units less one, at least one, in three fields.
  add {u}, r0, 1
  add {la}, {la}, {la}
  add {la}, {la}, -1
  cmovs {la}, {u}
  add {ga}, {ga}, {ga}
  add {ga}, {ga}, -1
  cmovs {ga}, {u}
  add {ba}, {ba}, {ba}
  add {ba}, {ba}, -1
  cmovs {ba}, {u}
  lsl {ga}, {ga}, 10
  add {la}, {la}, {ga}
  lsl {ba}, {ba}, 20
  add {la}, {la}, {ba}
  lsl {la}, {la}, 1
  swa {la}, [sp, {SAME}]
  swa {u}, [sp, {FLAT}]
  swa r0, [sp, {STEP}]
  br {p}.flat
{p}.lit:
""", **n)
    code("""
  # A small face has one light too, that of its middle.
  lwa {t}, [sp, {WIDE}]
  add {u}, r0, 128           # FACET_SMALL
  cmp {t}, {u}
  bg {p}.shades
  lwa {t}, [{pb}, V_R]
  add {la}, {la}, {t}
  lwa {t}, [{pc}, V_R]
  add {la}, {la}, {t}
  mul {la}, {la}, 85
  lsr {la}, {la}, 8
  lwa {t}, [{pb}, V_G]
  add {ga}, {ga}, {t}
  lwa {t}, [{pc}, V_G]
  add {ga}, {ga}, {t}
  mul {ga}, {ga}, 85
  lsr {ga}, {ga}, 8
  lwa {t}, [{pb}, V_B]
  add {ba}, {ba}, {t}
  lwa {t}, [{pc}, V_B]
  add {ba}, {ba}, {t}
  mul {ba}, {ba}, 85
  lsr {ba}, {ba}, 8
  br {p}.alike
{p}.shades:
  swa r0, [sp, {FLAT}]
""", **n)


lights("even")
code("  add {s}, {shift}, -6", **E)
rounding()
for i, c in enumerate("RGB"):
    code("""
  lwa {at}, [{pa}, V_%s]
  lwa {db}, [{pb}, V_%s]
  lwa {dc}, [{pc}, V_%s]
  add {u}, r0, 1
  add {at}, {at}, {at}
  add {at}, {at}, -1
  cmovs {at}, {u}
  add {db}, {db}, {db}
  add {db}, {db}, -1
  cmovs {db}, {u}
  add {dc}, {dc}, {dc}
  add {dc}, {dc}, -1
  cmovs {dc}, {u}
  sub {db}, {db}, {at}
  sub {dc}, {dc}, {at}
  lsl {at}, {at}, 6
  add {at}, {at}, 32
""" % (c, c, c), **E)
    plane()
    # The step of the packed light collects in v, whole half units towards zero. Red and blue share a word.
    code(("""
  swa {x}, [sp, {RBX}]
  swa {y}, [sp, {RBY}]
  swa {at}, [sp, {RBAT}]
  add {w}, r0, 64
  div {v}, {x}, {w}
""", """
  swa {x}, [sp, {GX}]
  swa {y}, [sp, {GY}]
  swa {at}, [sp, {GAT}]
  div {t}, {x}, {w}
  lsl {t}, {t}, 10
  add {v}, {v}, {t}
""", """
  div {t}, {x}, {w}
  lsl {t}, {t}, 20
  add {v}, {v}, {t}
  add {v}, {v}, {v}
  swa {v}, [sp, {STEP}]
  lsl {x}, {x}, 16
  lwa {t}, [sp, {RBX}]
  add {x}, {x}, {t}
  swa {x}, [sp, {RBX}]
  lsl {y}, {y}, 16
  lwa {t}, [sp, {RBY}]
  add {y}, {y}, {t}
  swa {y}, [sp, {RBY}]
  lsl {at}, {at}, 16
  lwa {t}, [sp, {RBAT}]
  add {at}, {at}, {t}
  swa {at}, [sp, {RBAT}]
""")[i], **E)
code("""
even.flat:
  # Texels, 65536 to the side of the picture, u in the upper half.
  lwa {t}, [sp, {TEX}]
  lwa {t}, [{t}, T_LOG2]
  sub {v}, {t}, 11
  sub {s}, {shift}, {v}
""", **E)
rounding()
for c in "UV":
    code("""
  lda {at}, [{ia}, F_%s]
  sxtd {at}, {at}
  lda {db}, [{ib}, F_%s]
  sxtd {db}, {db}
  sub {db}, {db}, {at}
  lda {dc}, [{ic}, F_%s]
  sxtd {dc}, {dc}
  sub {dc}, {dc}, {at}
  lsl {at}, {at}, {v}
""" % (c, c, c), **E)
    plane()
    code("""
  lsl {x}, {x}, 16
  swa {x}, [sp, {UX}]
  lsl {y}, {y}, 16
  swa {y}, [sp, {UY}]
  lsl {at}, {at}, 16
  swa {at}, [sp, {UAT}]
""" if c == "U" else """
  lwa {t}, [sp, {UY}]
  add {y}, {y}, {t}
  swa {y}, [sp, {UVY}]
  lwa {t}, [sp, {UAT}]
  add {at}, {at}, {t}
  swa {at}, [sp, {UVAT}]
  lwa {t}, [sp, {UX}]
  add r8, {x}, {t}           # the step to the right stays there
""", **E)

# ---- Rows ----

# While a run is prepared. What the pixels need stays where they expect it.
W = dict(R, x="r1", stop="r2", y="r3", a="r25", b="r26", c="r27", d="ra", e="bp", mid="r20", base="r21", f="r22", g="r23",
         h="r16", i="r17", j="r18")


def fit(name):
    """What a face of any kind brings to its pixels, but the size of its picture: tex in b, flags from the frame."""
    code("""
  lwa {b}, [sp, {TEX}]
  lwa {ink}, [{b}]
  lwa {a}, [sp, {FLAGS}]
  and {mat}, {a}, 24         # FACE_WET and FACE_ROAD
  lwa {c}, [{b}, T_FLAGS]
  lsr {d}, {c}, 9
  and {e}, {d}, 2            # PICTURE_MIRROR becomes MIRROR_PIXEL
  or {mat}, {mat}, {e}
  and {d}, {d}, 1            # PICTURE_POST
  add {bits}, r0, 1
  and {e}, {c}, 256          # PICTURE_SEA
  cmovnz {mat}, {bits}       # SEA_PIXEL
  lsr {e}, {e}, 7
  or {d}, {d}, {e}
  swa {d}, [sp, {FOG}]
  movi {bits}, 0x7c1f07c0    # LIGHT_BITS
  # Glass needs a mask for its mixture instead of a material.
  movi {e}, 0xeee
  lsr {d}, {a}, 9
  and {d}, {d}, 1            # CAST_GLASS
  cmovnz {mat}, {e}
  swa {d}, [sp, {GLASS}]
  lsl {d}, {d}, 1
  and {a}, {a}, 1            # FACE_CLEAR
  add {a}, {a}, {d}
  # What is laid over the road is never hidden, takes its picture as it is
  # and needs masks for channels a byte apart.
  lwa {d}, [{b}, T_LOG2]
  sub {d}, {d}, 10
  add {e}, r0, 100           # with d a texel and a half
  lsl {d}, {e}, {d}
  lwa {c}, [sp, {FLAGS}]
  and {e}, {c}, 0x500        # CAST_BEAM and CAST_SHADOW
  bz {name}.fits
  add {a}, r0, 4
  lsr {c}, {c}, 10
  and {c}, {c}, 1
  add {a}, {a}, {c}
  movi {mat}, 0x101010
  movi {bits}, 0xf0f0f
  movi {d}, 65536
  swa {d}, [sp, {GLASS}]
{name}.fits:
  swa {d}, [sp, {MOST}]
  swa {a}, [sp, {HOLES}]
""", **dict(W, name=name))


def mip():
    """The copy of the picture for the steps duv, from the picture in b: su, sv, mv and map."""
    code("""
  asr {a}, {duv}, 16
  sub {c}, r0, {a}
  cmovs {c}, {a}
  sxtd {a}, {duv}
  sub {d}, r0, {a}
  cmovs {d}, {a}
  cmp {c}, {d}
  cmovl {c}, {d}
  lwa {d}, [{b}, T_LOG2]
  lwa {a}, [sp, {MOST}]
""", **W)


def mip_loop(name):
    code("""
%s.mip:
  cmp {c}, {a}
  ble %s.size
  cmp {d}, 4
  bge %s.size
  add {d}, {d}, -1
  add {b}, {b}, 4
  lsr {c}, {c}, 1
  br %s.mip
%s.size:
""" % ((name,) * 5), **W)


def size():
    """su, sv, mv and map for the size d, whose level pointer is b + T_LEVEL."""
    code("""
  lwa {map}, [{b}, T_LEVEL]
  sub {su}, {d}, 32
  add {e}, {d}, {d}
  sub {sv}, {e}, 16
  add {mv}, r0, 1
  lsl {mv}, {mv}, {d}
  add {mv}, {mv}, -1
  lsl {mv}, {mv}, {d}
""", **W)


def edges(name):
    """Pixels x to stop of this row, how many (left), and y; to `name` if there are none."""
    for o, s in (("x", "L"), ("stop", "R")):
        code("""
  lwa {a}, [sp, {%sT}]
  lwa {b}, [sp, {%sW}]
  mulh {o}, {b}, {a}
  lwa {b}, [sp, {%sB}]
  add {o}, {o}, {b}
  asr {o}, {o}, 10
  lwa {b}, [sp, {%sDT}]
  add {a}, {a}, {b}
  swa {a}, [sp, {%sT}]
""" % ((s,) * 5), **dict(W, o=W[o]))
    code("""
  cmp {x}, r0
  cmovl {x}, r0
  add {a}, r0, 320
  cmp {stop}, {a}
  cmovg {stop}, {a}
  sub {left}, {stop}, {x}
  ble %s
  lwa {y}, [sp, {ROW}]
""" % name, **W)


def scan(name, hidden):
    """Go to the first pixel that is not behind everything of the row, whose nearest depth is a. Advances x, takes from
    left, and jumps to `hidden` if there is no such pixel."""
    code("""
  mul {b}, {y}, 320
  add {b}, {b}, {x}
  lsl {b}, {b}, 1
  lwa {c}, [sp, {DEEP}]
  add {b}, {b}, {c}
{s}.four:
  add {left}, {left}, -4
  bs {s}.few
  lda {c}, [{b}]
  cmp {a}, {c}
  bg {s}.hit0
  lda {c}, [{b}, 2]
  cmp {a}, {c}
  bg {s}.hit1
  lda {c}, [{b}, 4]
  cmp {a}, {c}
  bg {s}.hit2
  lda {c}, [{b}, 6]
  cmp {a}, {c}
  bg {s}.hit3
  add {b}, {b}, 8
  add {x}, {x}, 4
  br {s}.four
{s}.few:
  add {left}, {left}, 4
  bz {h}
{s}.one:
  lda {c}, [{b}], 2
  cmp {a}, {c}
  bg {s}.seen
  add {x}, {x}, 1
  add {left}, {left}, -1
  bnz {s}.one
  br {h}
{s}.hit3:
  add {x}, {x}, 1
  add {left}, {left}, -1
{s}.hit2:
  add {x}, {x}, 1
  add {left}, {left}, -1
{s}.hit1:
  add {x}, {x}, 1
  add {left}, {left}, -1
{s}.hit0:
  add {left}, {left}, 4
{s}.seen:
  swa {left}, [sp, {DRAWN}]
""", **dict(W, s=name, h=hidden))


def air(name):
    """The table of haze for the depth a, 16384 to one."""
    code("""
  asr {a}, {a}, 14
  lwa {b}, [sp, {FOG}]
  cmp {b}, r0
  bz {s}.air
  and {c}, {b}, 1
  bz {s}.sea
  mul {a}, {a}, 5
  asr {a}, {a}, 3
{s}.sea:
  and {c}, {b}, 2
  bz {s}.air
  lsl {a}, {a}, 2
{s}.air:
  lwa {haze}, [sp, {HAZE}]
  lsr {c}, {a}, 12
  bnz {s}.clear
  lwa {b}, [sp, {MIST}]
  lsr {c}, {a}, 8
  bz {s}.far
  lsr {a}, {a}, 4
  add {a}, {a}, 256
{s}.far:
  add {a}, {a}, {b}
  lba {a}, [{a}]
  lsl {a}, {a}, 13
  add {haze}, {haze}, {a}
{s}.clear:
""", **dict(W, s=name))


def begin(name, back):
    """Into the pixels at column x of row y, and return to `back`."""
    code("""
  adpc {ret}, %s
  and {c}, {x}, 3
  sub {a}, {x}, {c}          # the group of four
  mul {b}, {y}, 320
  add {b}, {b}, {a}
  and {a}, {y}, 3
  lsl {a}, {a}, 5
  add {a}, {a}, sp
  lwa {surf}, [sp, {SURF}]
  add {surf}, {surf}, {b}
  lsl {b}, {b}, 1
  lwa {pic}, [sp, {PIC}]
  add {pic}, {pic}, {b}
  lwa {deep}, [sp, {DEEP}]
  add {deep}, {deep}, {b}
  lwa {n0}, [{a}, {PAIRS0}]
  lwa {t0}, [{a}, {PAIRS4}]
  lwa {n1}, [{a}, {PAIRS8}]
  lwa {t1}, [{a}, {PAIRS12}]
  lwa {n2}, [{a}, {PAIRS16}]
  lwa {n3}, [{a}, {PAIRS24}]
  lwa {a}, [sp, {HOLES}]
  cmp {a}, r0
  bnz %s.holes
  cmp {step}, r0
  bnz %s.moves
  add {n0}, {n0}, {light}
  and {n0}, {n0}, {bits}
  add {n1}, {n1}, {light}
  and {n1}, {n1}, {bits}
  add {n2}, {n2}, {light}
  and {n2}, {n2}, {bits}
  add {n3}, {n3}, {light}
  and {n3}, {n3}, {bits}
  mul {c}, {c}, {SIZEs}
  adpc {a}, pixel.s0
  add {a}, {a}, {c}
  jmp {a}
%s.moves:
  mul {c}, {c}, {SIZEm}
  adpc {a}, pixel.m0
  add {a}, {a}, {c}
  jmp {a}
%s.holes:
  cmp {a}, 4
  ble %s.laid                # 4 <= a
  cmp {a}, 2
  ble %s.glass               # 2 <= a
  cmp {step}, r0
  bnz %s.both
  add {n0}, {n0}, {light}
  and {n0}, {n0}, {bits}
  add {n1}, {n1}, {light}
  and {n1}, {n1}, {bits}
  add {n2}, {n2}, {light}
  and {n2}, {n2}, {bits}
  add {n3}, {n3}, {light}
  and {n3}, {n3}, {bits}
  mul {c}, {c}, {SIZEsh}
  adpc {a}, pixel.sh0
  add {a}, {a}, {c}
  jmp {a}
%s.both:
  mul {c}, {c}, {SIZEmh}
  adpc {a}, pixel.mh0
  add {a}, {a}, {c}
  jmp {a}
%s.glass:
  bl %s.pane                 # 2 < a: with holes
  mul {c}, {c}, {SIZEmg}
  adpc {a}, pixel.mg0
  add {a}, {a}, {c}
  jmp {a}
%s.pane:
  mul {c}, {c}, {SIZEmhg}
  adpc {a}, pixel.mhg0
  add {a}, {a}, {c}
  jmp {a}
%s.laid:
  bl %s.shadow
  mul {c}, {c}, {SIZEb}
  adpc {a}, pixel.b0
  add {a}, {a}, {c}
  jmp {a}
%s.shadow:
  mul {c}, {c}, {SIZEd}
  adpc {a}, pixel.d0
  add {a}, {a}, {c}
  jmp {a}
""" % ((back,) + (name,) * 14), **dict(W, **{"SIZE" + k: v for k, v in SIZE.items()}))


def onward(name):
    """The next row, across the knee or not."""
    code("""
%s.next:
  lwa {a}, [sp, {ROW}]
  add {a}, {a}, 1
  swa {a}, [sp, {ROW}]
  lwa {b}, [sp, {UNTIL}]
  cmp {a}, {b}
  bl %s.row
  br %s.knee
""" % (name, name, name), **W)
    here = [k for k, v in pages.items() if v is out][0]
    if name == "steep":
        page("faces")
    code("""
%s.knee:
  lwa {b}, [sp, {END}]
  cmp {a}, {b}
  bge paint.over
  swa {b}, [sp, {UNTIL}]
  lwa {c}, [sp, {SHORT}]
  lwa {b}, [sp, {NT}]
  swa {b}, [{c}]
  lwa {b}, [sp, {NDT}]
  swa {b}, [{c}, 4]
  lwa {b}, [sp, {NW}]
  swa {b}, [{c}, 8]
  lwa {b}, [sp, {NB}]
  swa {b}, [{c}, 12]
  br %s.row
""" % (name, name), **W)
    page(here)


fit("even")
mip()
mip_loop("even")
size()
code("""
  lwa {dq}, [sp, {DQ}]
  lwa {step}, [sp, {STEP}]
  br even.row
""", **W)
page("pixels")
code("""
even.row:
""", **W)
edges("even.next")
code("""
  lwa {base}, [sp, {QY}]
  mul {base}, {base}, {y}
  lwa {a}, [sp, {QAT}]
  add {base}, {base}, {a}
  mul {q}, {x}, {dq}
  add {q}, {q}, {base}
  add {a}, {left}, -1
  mul {a}, {a}, {dq}
  add {a}, {a}, {q}
  cmp {a}, {q}
  cmovl {a}, {q}
  asr {a}, {a}, 14
  lwa {b}, [sp, {GLASS}]     # what lies on glass is seen
  add {a}, {a}, {b}
  lsr {mid}, {left}, 1
  add {mid}, {mid}, {x}
""", **W)
scan("even", "even.next")
code("""
  mul {q}, {x}, {dq}
  add {q}, {q}, {base}
  lwa {uv}, [sp, {UVY}]
  mul {uv}, {uv}, {y}
  lwa {a}, [sp, {UVAT}]
  add {uv}, {uv}, {a}
  mul {a}, {x}, {duv}
  add {uv}, {uv}, {a}
  lwa {light}, [sp, {SAME}]
  lwa {a}, [sp, {FLAT}]
  cmp {a}, r0
  bnz even.dim
  # The light in the middle, which the steps leave to both sides.
  lwa {a}, [sp, {RBY}]
  mul {a}, {a}, {y}
  lwa {b}, [sp, {RBAT}]
  add {a}, {a}, {b}
  lwa {b}, [sp, {RBX}]
  mul {b}, {b}, {mid}
  add {a}, {a}, {b}
  lwa {light}, [sp, {GY}]
  mul {light}, {light}, {y}
  lwa {b}, [sp, {GAT}]
  add {light}, {light}, {b}
  lwa {b}, [sp, {GX}]
  mul {b}, {b}, {mid}
  add {light}, {light}, {b}
  lsl {light}, {light}, 16
  lsr {light}, {light}, 22
  lsl {light}, {light}, 11
  lsr {b}, {a}, 22
  lsl {b}, {b}, 21
  add {light}, {light}, {b}
  lsl {b}, {a}, 16
  lsr {b}, {b}, 22
  lsl {b}, {b}, 1
  add {light}, {light}, {b}
  sub {b}, {mid}, {x}
  mul {b}, {b}, {step}
  sub {light}, {light}, {b}
even.dim:
  mul {a}, {mid}, {dq}
  add {a}, {a}, {base}
""", **W)
air("even")
begin("even", "even.next")
onward("even")

# ---- Steep ----

page("steep")
S = dict(E, over="r19", b="r26", c="r18", v="r3", wa="r14", wb="r1", wc="r2")
code("""

# From here on a is the farthest corner. t the least, u the most reciprocal
# depth.
steep.setup:
  cmp {qb}, {qa}
  bge steep.third
  cmp {qb}, {qc}
  bg steep.third
  mov {t}, {pa}
  mov {pa}, {pb}
  mov {pb}, {pc}
  mov {pc}, {t}
  mov {t}, {ia}
  mov {ia}, {ib}
  mov {ib}, {ic}
  mov {ic}, {t}
  mov {t}, {qa}
  mov {qa}, {qb}
  mov {qb}, {qc}
  mov {qc}, {t}
  br steep.turned
steep.third:
  cmp {qc}, {qa}
  bge steep.turned
  mov {t}, {pa}
  mov {pa}, {pc}
  mov {pc}, {pb}
  mov {pb}, {t}
  mov {t}, {ia}
  mov {ia}, {ic}
  mov {ic}, {ib}
  mov {ib}, {t}
  mov {t}, {qa}
  mov {qa}, {qc}
  mov {qc}, {qb}
  mov {qb}, {t}
steep.turned:
  clz {u}, {u}
  add {u}, {u}, -2
  lsl {qa}, {qa}, {u}
  lsl {qb}, {qb}, {u}
  lsl {qc}, {qc}, {u}
  add {u}, {u}, -6
  swa {u}, [sp, {DROP}]
  # The differences to that corner, raised to at most 30 bits.
  add {e}, {e}, -3
  lwa {ya}, [{pa}, V_SY]
  lwa {ax}, [{pa}, V_SX]
  lwa {yc}, [{pc}, V_SY]
  sub {yc}, {yc}, {ya}
  lsl {yc}, {yc}, {e}
  lwa {yb}, [{pb}, V_SY]
  sub {yb}, {yb}, {ya}
  lsl {yb}, {yb}, {e}
  lwa {xc}, [{pc}, V_SX]
  sub {xc}, {xc}, {ax}
  lsl {xc}, {xc}, {e}
  lwa {xb}, [{pb}, V_SX]
  sub {xb}, {xb}, {ax}
  lsl {xb}, {xb}, {e}
  # 2^31 by the area.
  mulh {t}, {xb}, {yc}
  mulh {u}, {yb}, {xc}
  sub {t}, {t}, {u}
  sub {u}, r0, {t}
  cmovs {u}, {t}
  or {u}, {u}, 1
  clz {v}, {u}
  lsl {u}, {u}, {v}
  lsr {u}, {u}, 16
  movi {w}, 0x7fffffff
  div {area}, {w}, {u}
  lsl {area}, {area}, 14
  sub {u}, r0, {area}
  cmp {t}, r0
  cmovl {area}, {u}
  add {k}, {e}, {v}
  add {k}, {k}, -25
  lsl {t}, {row0}, 4
  add {t}, {t}, 8
  sub {t}, {t}, {ya}
  and {last}, {t}, 15
  asr {t}, {t}, 4
  sub {row0}, {t}, {row0}
  and {t}, {ax}, 15
  sub {first}, {t}, 8
  asr {ax}, {ax}, 4
""", **A)


def keep(p):
    code("""
  call steep.plane
  swa {at}, [sp, {%sAT}]
  swa {y}, [sp, {%sY}]
  swa {x}, [sp, {%sX}]
""" % (p, p, p), **S)


code("""
  mov {at}, {wa}
  sub {b}, {wb}, {wa}
  sub {c}, {wc}, {wa}
""", **S)
keep("W")
code("""
  lwa {t}, [sp, {DROP}]
  asr {x}, {x}, {t}
  swa {x}, [sp, {DQ}]
""", **S)
for p in "UV":
    for o, i, w in (("at", "ia", "wa"), ("b", "ib", "wb"), ("c", "ic", "wc")):
        code("""
  lda {%s}, [{%s}, F_%s]
  lsl {%s}, {%s}, 16
  asr {%s}, {%s}, 2
  mulh {%s}, {%s}, {%s}
""" % (o, i, p, o, o, o, o, o, o, w), **S)
        if o != "at":
            code("  sub {%s}, {%s}, {at}" % (o, o), **S)
    keep(p)
lights("steep")
for p, f in (("R", "R"), ("H", "G"), ("B", "B")):
    code("  movi {u}, 0x200000", **S)
    for o, i, w in (("at", "pa", "wa"), ("b", "pb", "wb"), ("c", "pc", "wc")):
        code("""
  lwa {%s}, [{%s}, V_%s]
  lsl {t}, {%s}, 22
  sub {t}, {t}, {u}
  cmp {%s}, r0
  cmovnz {%s}, {t}
  mulh {%s}, {%s}, {%s}
""" % (o, i, f, o, o, o, o, o, w), **S)
        if o != "at":
            code("  sub {%s}, {%s}, {at}" % (o, o), **S)
    keep(p)
code("steep.flat:")
fit("steep")
code("""
  lwa {a}, [{b}, T_LOG2]
  sub {a}, {a}, 14
  swa {a}, [sp, {FINE}]
  swa r0, [sp, {MIP}]
  lwa {dq}, [sp, {DQ}]
  br steep.row

# Steps x and y of a quantity and its value at in column 0 of row 0, from
# its value at the first corner in at and the differences b and c of the
# others to that. Uses t, u and v.
steep.plane:
""", **W)
code("""
  mulh {x}, {b}, {a0}
  mulh {t}, {c}, {a1}
  sub {x}, {x}, {t}
  mulh {y}, {c}, {d1}
  mulh {t}, {b}, {d0}
  sub {y}, {y}, {t}
  sub {v}, r0, {shift}
  bs steep.thin
  mulh {x}, {x}, {over}
  asr {x}, {x}, {v}
  asr {t}, {x}, 4
  mulh {y}, {y}, {over}
  asr {y}, {y}, {v}
  asr {u}, {y}, 4
steep.placed:
  mul {t}, {t}, {fx}
  add {at}, {at}, {t}
  mul {u}, {u}, {rest}
  add {at}, {at}, {u}
  mul {t}, {y}, {rows}
  add {at}, {at}, {t}
  mul {t}, {x}, {c0}
  sub {at}, {at}, {t}
  ret
""", **S)
page("other")
code("steep.thin:")
for o, p in (("x", "t"), ("y", "u")):
    code("""
  # Raise the difference first. t and u are sixteenths of the steps.
  sub {v}, r0, {o}
  cmovs {v}, {o}
  or {v}, {v}, 1
  clz {v}, {v}
  add {v}, {v}, -1
  cmp {v}, {shift}
  cmovg {v}, {shift}
  lsl {o}, {o}, {v}
  mulh {o}, {o}, {over}
  sub {v}, {shift}, {v}
  cmp {v}, 4
  bg steep.{n}.less          # 4 > v
  add {p}, {v}, -4
  lsl {p}, {o}, {p}
  br steep.{n}
steep.{n}.less:
  sub {p}, {v}, 4
  asr {p}, {o}, {p}
steep.{n}:
  lsl {o}, {o}, {v}
""", **dict(S, o=S[o], p=S[p], n=o))
code("  br steep.placed\n")
page("steep")

# Rows of a steep face. here is the depth at x, to that behind the run of n pixels, 1 << m wide.
V = dict(W, here="r21", to="r20", m="r16", n="r17", inv="r18", u="r22", v="r23", s="r9")


def divide(lit):
    """The texels u, v and, to the frame at `lit`, the lights at the depth `to`, from the products in the frame."""
    code("""
  clz {s}, {to}
  add {s}, {s}, -1
  cmovs {s}, r0
  lsl {a}, {to}, {s}
  lsr {a}, {a}, 15
  or {a}, {a}, 1
  add {b}, r0, -1
  divu {inv}, {b}, {a}
  lwa {b}, [sp, {FINE}]
  lsl {b}, {inv}, {b}
  lsl {u}, {u}, {s}
  mulh {u}, {u}, {b}
  lsl {v}, {v}, {s}
  mulh {v}, {v}, {b}
""", **V)


code("""
steep.row:
""")
edges("steep.next")
code("""
  lwa {here}, [sp, {WY}]
  mul {here}, {here}, {y}
  lwa {a}, [sp, {WAT}]
  add {here}, {here}, {a}
  lwa {d}, [sp, {WX}]
  mul {a}, {d}, {x}
  add {here}, {here}, {a}
  add {a}, {left}, -1
  mul {a}, {a}, {d}
  add {a}, {a}, {here}
  # The nearer end hides the row, the farther one says how long the runs
  # may be.
  mov {e}, {a}
  cmp {e}, {here}
  cmovg {e}, {here}
  cmovl {a}, {here}
  lwa {b}, [sp, {DROP}]
  asr {a}, {a}, {b}
  asr {q}, {here}, {b}
  asr {a}, {a}, 14
  lwa {b}, [sp, {GLASS}]
  add {a}, {a}, {b}
  mov {f}, {x}
  mov {g}, {left}
""", **V)
scan("steep", "steep.next")
code("""
  sub {a}, {x}, {f}
  swa {a}, [sp, {HIDDEN}]
  mov {x}, {f}
  mov {left}, {g}
  sub {a}, r0, {d}
  cmovs {a}, {d}
  add {m}, r0, 6
  asr {b}, {e}, 10
  cmp {a}, {b}
  ble steep.long
  add {m}, r0, 5
  asr {b}, {e}, 8
  cmp {a}, {b}
  ble steep.long
  add {m}, r0, 4
  asr {b}, {e}, 5
  cmp {a}, {b}
  ble steep.long
  add {m}, r0, 3
steep.long:
  swa {m}, [sp, {LONGEST}]
""", **V)
for p, o in (("U", "u"), ("V", "v")):
    code("""
  lwa {o}, [sp, {%sY}]
  mul {o}, {o}, {y}
  lwa {a}, [sp, {%sAT}]
  add {o}, {o}, {a}
  lwa {a}, [sp, {%sX}]
  mul {a}, {a}, {x}
  add {o}, {o}, {a}
  swa {o}, [sp, {%sNOW}]
""" % (p, p, p, p), **dict(V, o=V[o]))
code("  mov {to}, {here}", **V)
divide("ONE")
code("""
  swa {u}, [sp, {ONEU}]
  swa {v}, [sp, {ONEV}]
  lwa {a}, [sp, {FLAT}]
  cmp {a}, r0
  bnz steep.run
""", **V)
for p in "RHB":
    code("""
  lwa {b}, [sp, {%sY}]
  mul {b}, {b}, {y}
  lwa {a}, [sp, {%sAT}]
  add {b}, {b}, {a}
  lwa {a}, [sp, {%sX}]
  mul {a}, {a}, {x}
  add {b}, {b}, {a}
  swa {b}, [sp, {%sNOW}]
  lsl {b}, {b}, {s}
  mulh {b}, {b}, {inv}
  add {b}, {b}, 8
  swa {b}, [sp, {ONE%s}]
""" % ((p,) * 5), **V)
code("""
steep.run:
  # From x, y, left, here, q. How far to the next division.
  lwa {m}, [sp, {LONGEST}]
  lwa {a}, [sp, {CLOSE}]
  cmp {a}, r0
  bnz steep.close
steep.free:
  add {a}, r0, 1
  lsl {a}, {a}, {m}
  cmp {left}, {a}
  bge steep.reach
  add {a}, {left}, -1
  clz {a}, {a}
  sub {m}, {a}, 32
steep.reach:
  lwa {d}, [sp, {WX}]
  asr {b}, {here}, 1
steep.half:
  lsl {to}, {d}, {m}
  add {to}, {to}, {here}
  cmp {to}, {b}
  bge steep.goes
  cmp {m}, r0
  bz steep.goes
  add {m}, {m}, -1
  br steep.half
steep.goes:
  add {n}, r0, 1
  lsl {n}, {n}, {m}
  cmp {n}, {left}
  cmovg {n}, {left}
  swa {n}, [sp, {COUNT}]
  swa {m}, [sp, {M}]
  lwa {uv}, [sp, {ONEU}]
  lwa {duv}, [sp, {ONEV}]
  mov {u}, {uv}
  mov {v}, {duv}
  swa {to}, [sp, {WNOW}]
  mov {f0}, {inv}
""".replace("  mov {f0}, {inv}\n", ""), **V)
for p, o in (("U", "u"), ("V", "v")):
    code("""
  lwa {a}, [sp, {%sX}]
  lsl {a}, {a}, {m}
  lwa {b}, [sp, {%sNOW}]
  add {b}, {b}, {a}
  swa {b}, [sp, {%sNOW}]
""" % (p, p, p), **V)
code("""
  mov {inv}, r0
  cmp {to}, r0
  ble steep.stands
  lwa {u}, [sp, {UNOW}]
  lwa {v}, [sp, {VNOW}]
""", **V)
divide("TWO")
code("""
steep.stands:
  swa {u}, [sp, {ONEU}]
  swa {v}, [sp, {ONEV}]
  # Texels at the first pixel and their steps.
  sub {a}, {u}, {uv}
  asr {a}, {a}, {m}
  lsl {a}, {a}, 16
  sub {b}, {v}, {duv}
  asr {b}, {b}, {m}
  tncd {c}, {duv}
  lsl {uv}, {uv}, 16
  or {uv}, {uv}, {c}
  add {duv}, {a}, {b}
  mov {step}, r0
  lwa {a}, [sp, {FLAT}]
  cmp {a}, r0
  bnz steep.dim
""", **V)
# The lights: g holds the packed step, h.. the packed light in the middle.
for k, p in enumerate("BHR"):
    code("""
  lwa {b}, [sp, {%sX}]
  lsl {b}, {b}, {m}
  lwa {a}, [sp, {%sNOW}]
  add {b}, {b}, {a}
  swa {b}, [sp, {%sNOW}]
  lwa {c}, [sp, {ONE%s}]
  mov {d}, {c}
  cmp {inv}, r0
  bz steep.stay%s
  lsl {b}, {b}, {s}
  mulh {b}, {b}, {inv}
  add {d}, {b}, 8
  swa {d}, [sp, {ONE%s}]
steep.stay%s:
  sub {d}, {d}, {c}
  lsr {a}, {n}, 1
  mul {a}, {a}, {d}
  asr {a}, {a}, {m}
  add {a}, {a}, {c}
  asr {a}, {a}, 4
  add {b}, r0, 16
  lsl {b}, {b}, {m}
  div {d}, {d}, {b}
""" % ((p,) * 7), **V)
    code("""
  mov {e}, {a}
  mov {step}, {d}
""" if k == 0 else """
  lsl {e}, {e}, 10
  add {e}, {e}, {a}
  lsl {step}, {step}, 10
  add {step}, {step}, {d}
""", **V)
code("""
  add {step}, {step}, {step}
  add {e}, {e}, {e}
  lsr {a}, {n}, 1
  mul {a}, {a}, {step}
  sub {light}, {e}, {a}
  br steep.mips
steep.dim:
  lwa {light}, [sp, {SAME}]
steep.mips:
  lwa {b}, [sp, {TEX}]
""", **V)
mip()
mip_loop("steep")
code("""
  lwa {a}, [sp, {MIP}]
  cmp {a}, {d}
  bz steep.same
  swa {d}, [sp, {MIP}]
""", **V)
size()
code("""
steep.same:
  # Leave the state for the next run, if there is one.
  sub {left}, {left}, {n}
  swa {left}, [sp, {LEFT}]
  add {a}, {x}, {n}
  swa {a}, [sp, {COLUMN}]
  mul {a}, {n}, {dq}
  add {a}, {a}, {q}
  swa {a}, [sp, {QNOW}]
  mov {left}, {n}
  # What is hidden at the beginning of the row is known.
  lwa {c}, [sp, {HIDDEN}]
  cmp {c}, r0
  bz steep.shows
  cmp {c}, {n}
  cmovg {c}, {n}
  lwa {a}, [sp, {HIDDEN}]
  sub {a}, {a}, {c}
  swa {a}, [sp, {HIDDEN}]
  sub {left}, {left}, {c}
  bz steep.back
  add {x}, {x}, {c}
  mul {a}, {c}, {duv}
  add {uv}, {uv}, {a}
  mul {a}, {c}, {step}
  add {light}, {light}, {a}
  mul {a}, {c}, {dq}
  add {b}, {q}, {a}
  lsr {a}, {n}, 1
  mul {a}, {a}, {dq}
  add {a}, {a}, {q}
  mov {q}, {b}
  br steep.fog
steep.shows:
  lsr {a}, {n}, 1
  mul {a}, {a}, {dq}
  add {a}, {a}, {q}
steep.fog:
""", **V)
air("steep")
begin("steep", "steep.back")
page("other")
code("""
steep.close:
  # Where the steps of the haze show, a run stays within one of them or
  # is eight pixels long.
  cmp {m}, 3
  bge steep.free
  lsl {a}, {dq}, {m}
  add {a}, {a}, {q}
  lsr {a}, {a}, 14
  lsr {c}, {q}, 14
  lwa {b}, [sp, {MIST}]
  # From 256 on by sixteens, and nothing at all from 4096 on.
  lsr {d}, {c}, 8
  bz steep.here
  lsr {c}, {c}, 4
  add {c}, {c}, 256
steep.here:
  lsr {d}, {a}, 8
  bz steep.there
  lsr {a}, {a}, 4
  add {a}, {a}, 256
steep.there:
  add {e}, r0, 512
  mov {f}, r0
  cmp {c}, {e}
  bge steep.near
  add {c}, {c}, {b}
  lba {f}, [{c}]
steep.near:
  mov {g}, r0
  cmp {a}, {e}
  bge steep.nearer
  add {a}, {a}, {b}
  lba {g}, [{a}]
steep.nearer:
  cmp {f}, {g}
  bz steep.free
  add {m}, r0, 3
  br steep.free
""", **V)
page("steep")
code("""
steep.back:
  lwa {left}, [sp, {LEFT}]
  cmp {left}, r0
  bz steep.next
  lwa {x}, [sp, {COLUMN}]
  lwa {y}, [sp, {ROW}]
  lwa {here}, [sp, {WNOW}]
  lwa {q}, [sp, {QNOW}]
  br steep.run
""", **V)
onward("steep")
page("faces")
code("""
paint.over:
  # Whoever lays light or rain over these rows asks what reached them.
  lwa {a}, [sp, {DRAWN}]
  cmp {a}, r0
  bz paint.half
  lwa {a}, [sp, {FLAGS}]
  lw {b}, [band_materials]
  or {b}, {b}, {a}
  sw {b}, [band_materials]
  br paint.half
""", **W)
page("prep")
code("""

# Before the first face of a band. No arguments. Clobbers r16 to r19.
  .global facet_begin
facet_begin:
  adpc r19, facet_desk + %d
  lw r18, [g_pic]
  swa r18, [r19, {PIC}]
  lw r18, [g_deep]
  swa r18, [r19, {DEEP}]
  lw r18, [top_row]
  swa r18, [r19, {TOP}]
  lw r18, [end_row]
  swa r18, [r19, {BOTTOM}]
  lw r18, [span_close]
  swa r18, [r19, {CLOSE}]
  lw r18, [span_tables]
  swa r18, [r19, {SURF}]
  lw r18, [span_tables + 12]
  swa r18, [r19, {HAZE}]
  adpc r18, span_mist
  swa r18, [r19, {MIST}]
  add r19, r19, {PAIRS}
  adpc r18, span_pairs
  add r17, r0, 4
begin.row:
""" % BELOW, **SLOT)
for i in range(8):
    code("  lwa r16, [r18, %d]\n  swa r16, [r19], 4" % (4 * i))
code("""
  add r18, r18, 1056         # PAIR_STRIDE words
  add r17, r17, -1
  bnz begin.row
  ret
""")
C = dict(out="r1", n="r2", m="r3", x="r4", y="r5", z="r6", w="r7", t="r8", u="r9", v="r10", px="r11", py="r12", pz="r13",
         a="r14", b="r15", corner="r16", normals="r17", mix="r18", table="r19", focal="r20", mask="r21", top="r22", end="r23",
         k="r24", most="r25", q="r26", big="r27", lr="ra", lg="bp")
code("""

# r1 struct Vertex to fill in, r2 how many, more than none, r3 struct
# Moves (figure.c): corners of a pose turned, mixed with those of another
# pose, projected, and lit by the way up that their normals point. Used in
# the crew's preparation, each figure by one hand.
""")
table(C)
code("""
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
""")
for r_ in SAVE:
    out.append("  push %s" % r_)
code("""
  lwa {a}, [{m}, M_A]
  lwa {b}, [{m}, M_B]
  lwa {mix}, [{m}, M_MIX]
  lwa {corner}, [{m}, M_CORNER]
  lwa {normals}, [{m}, M_NORMALS]
  lwa {focal}, [{m}, M_FOCAL]
  lwa {table}, [{m}, M_WAY]
  movi {mask}, 1023
  lw {top}, [top_row]
  lsl {top}, {top}, 4
  lw {end}, [end_row]
  lsl {end}, {end}, 4
  movi {big}, 0x80000000
  add {most}, r0, 495
  mov {k}, r0
corners.next:
  mov {w}, {k}
  cmp {corner}, r0
  bz corners.known
  lsl {w}, {k}, 1
  add {w}, {w}, {corner}
  lda {w}, [{w}]
  lsl {w}, {w}, 18           # without the mark of a lens
  lsr {w}, {w}, 18
corners.known:
  # Normal first: r9 waits with its height until the end.
  add {u}, {normals}, {w}
  lba {u}, [{u}]
  mul {u}, {u}, 6
  add {u}, {u}, {table}
  lda {u}, [{u}, 4]
  sxtd {u}, {u}
  asr {u}, {u}, 8
  add {u}, {u}, 204
  push {u}
  lsl {w}, {w}, 2
  add {t}, {w}, {a}
  lwa {t}, [{t}]
  and {x}, {t}, {mask}
  lsr {y}, {t}, 10
  and {y}, {y}, {mask}
  lsr {z}, {t}, 20
  cmp {b}, r0
  bz corners.still
  add {t}, {w}, {b}
  lwa {t}, [{t}]
  and {u}, {t}, {mask}
  sub {u}, {u}, {x}
  mul {u}, {u}, {mix}
  asr {u}, {u}, 8
  add {x}, {x}, {u}
  lsr {u}, {t}, 10
  and {u}, {u}, {mask}
  sub {u}, {u}, {y}
  mul {u}, {u}, {mix}
  asr {u}, {u}, 8
  add {y}, {y}, {u}
  lsr {u}, {t}, 20
  sub {u}, {u}, {z}
  mul {u}, {u}, {mix}
  asr {u}, {u}, 8
  add {z}, {z}, {u}
corners.still:
""", **C)
for i_, o in enumerate(("px", "py", "pz")):
    code("""
  lwa {t}, [{m}, %d]
  mul {%s}, {t}, {x}
  lwa {t}, [{m}, %d]
  mul {t}, {t}, {y}
  add {%s}, {%s}, {t}
  lwa {t}, [{m}, %d]
  mul {t}, {t}, {z}
  add {%s}, {%s}, {t}
  asr {%s}, {%s}, 8
  lwa {t}, [{m}, M_ORG + %d]
  add {%s}, {%s}, {t}
  asr {%s}, {%s}, 8
  swa {%s}, [{out}, %d]
""" % (12 * i_, o, 12 * i_ + 4, o, o, 12 * i_ + 8, o, o, o, o, 4 * i_, o, o, o, o, o, 4 * i_), **C)
code("""
  add {v}, r0, 16            # BEHIND
  cmp {pz}, 128              # half a metre
  bg corners.behind
  divu {q}, {big}, {pz}
  lsr {t}, {q}, 24           # at the plane itself a little less, as project_point
  bz corners.far
  movi {q}, 0xfffe00
corners.far:
  mul {px}, {px}, {focal}
  div {px}, {px}, {pz}
  movi {t}, 2560
  add {px}, {px}, {t}
  swa {px}, [{out}, V_SX]
  mul {py}, {py}, {focal}
  div {py}, {py}, {pz}
  add {py}, {py}, 1888
  swa {py}, [{out}, V_SY]
  cmp {px}, r0
  setl {v}
  add {t}, {t}, {t}
  cmp {px}, {t}
  setge {t}
  lsl {t}, {t}, 1
  or {v}, {v}, {t}
  cmp {py}, {top}
  setl {t}
  lsl {t}, {t}, 2
  or {v}, {v}, {t}
  cmp {py}, {end}
  setge {t}
  lsl {t}, {t}, 3
  or {v}, {v}, {t}
  # The corner of a lens stands a little in front.
  cmp {corner}, r0
  bz corners.flush
  lsl {t}, {k}, 1
  add {t}, {t}, {corner}
  lda {t}, [{t}]
  and {t}, {t}, 0x4000
  bz corners.flush
  lsr {t}, {q}, 5
  add {q}, {q}, {t}
corners.flush:
  swa {q}, [{out}, V_Q]
corners.behind:
  swa {v}, [{out}, V_OUTSIDE]
  pop {u}
  lwa {w}, [{m}, M_LAMP]
""", **C)
for i_, o in enumerate("RGB"):
    code("""
  lda {t}, [{w}, %d]
  sxtd {t}, {t}
  mul {t}, {t}, {u}
  asr {t}, {t}, 8
  cmp {t}, {most}
  cmovg {t}, {most}
  swa {t}, [{out}, V_%s]
""" % (2 * i_, o), **C)
code("""
  add {out}, {out}, V_BYTES
  add {k}, {k}, 1
  cmp {k}, {n}
  bl corners.next
""", **C)
for r_ in reversed(SAVE):
    out.append("  pop %s" % r_)
out.append("  ret")

for name in ("head", "other", "prep", "pixels", "faces", "steep"):
    if name in ("pixels", "faces", "steep"):
        print("  .align 4096")
    print("\n".join(pages[name]))
