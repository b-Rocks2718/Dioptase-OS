"""Writes facet.s, the assembly of figures, corners, faces and pixels, and of light. From root/skyforge2:

    python3 tools/draw/facets.py > facet.s

The loops need nearly every register, and the one over the pixels stands there four times for each of three kinds of
face, once for every column of the dither. So registers have names here, and the pixels are written by a function.
What it does is in span.c and glow.c, in C; picture.test compares the two bit by bit."""
import re

out = []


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


def enter(frame=0):
    """Save what belongs to the caller."""
    for r in SAVE:
        out.append("  push %s" % r)
    if frame:
        out.append("  add sp, sp, -%d" % frame)


def leave(frame=0):
    """Give it back."""
    if frame:
        out.append("  add sp, sp, %d" % frame)
    for r in reversed(SAVE):
        out.append("  pop %s" % r)
    out.append("  ret")


code("""
# Figures: corners, faces and pixels, and light. Written by
# tools/draw/facets.py; change it there. The C of the same steps is in
# span.c and, for light, in glow.c.
#
# User mode, or the single core of the bare test. The parent alone runs
# facet_project and facet_submit, before it publishes the bank, and each
# hand runs facet_paint for the rows that it has claimed. No calls, no
# atomics, no TLS. All of them keep r20 to r27, ra and bp on the word
# aligned descending stack and clobber r1 to r19 and the flags.
.text
""")

# ---- Corners ----

P = dict(list="r2", count="r3", out="r4", tones="r5", post="r18", focal="r19", a="r20", b="r21", normals="r22", mix="r23",
         x="r24", y="r25", z="r26", t="r27", u="r1", w="ra", item="bp")
P.update({"m%d" % i: "r%d" % (6 + i) for i in range(9)})
P.update({"at%d" % i: "r%d" % (15 + i) for i in range(3)})
code("""

# r1 struct Place, r2 words with the number of a corner in the pose and,
# from bit 16, its byte offset in the output, r3 how many, r4 the first
# struct Corner, r5 struct Tone for each normal. Every corner is in front
# of the near plane and within twice its depth of the axis.
""")
table(P)


def project(name, near):
    """Without or with corners that may lie near the eye or far to its sides."""
    P.update(name=name, near="near." if near else "")
    frame = 4 if near else 0
    code("""
.global {name}
{name}:
""", **P)
    enter(frame)
    for i in range(9):
        code("  lwa {r}, [r1, %d]" % (4 * i), r=P["m%d" % i])
    code("""
  lwa {at0}, [r1, 36]
  lwa {at1}, [r1, 40]
  lwa {at2}, [r1, 44]
  lwa {post}, [r1, 48]
  lwa {focal}, [r1, 52]
  lwa {mix}, [r1, 56]
  lwa {a}, [r1, 60]
  lwa {b}, [r1, 64]
  lwa {normals}, [r1, 68]
""" + ("  lwa {t}, [r1, 72]\n  swa {t}, [sp]\n" if near else "") + """{near}project.corner:
  lwa {item}, [{list}], 4
  lsl {t}, {item}, 16
  lsr {t}, {t}, 14
  add {u}, {t}, {a}
  lwa {u}, [{u}]
  lsl {x}, {u}, 22
  lsr {x}, {x}, 22
  lsl {y}, {u}, 12
  lsr {y}, {y}, 22
  lsr {z}, {u}, 20
  cmp {mix}, r0
  bz {near}project.posed
  # Part of the way to the other pose, in 256ths.
  add {u}, {t}, {b}
  lwa {u}, [{u}]
  lsl {w}, {u}, 22
  lsr {w}, {w}, 22
  sub {w}, {w}, {x}
  mul {w}, {w}, {mix}
  asr {w}, {w}, 8
  add {x}, {x}, {w}
  lsl {w}, {u}, 12
  lsr {w}, {w}, 22
  sub {w}, {w}, {y}
  mul {w}, {w}, {mix}
  asr {w}, {w}, 8
  add {y}, {y}, {w}
  lsr {w}, {u}, 20
  sub {w}, {w}, {z}
  mul {w}, {w}, {mix}
  asr {w}, {w}, 8
  add {z}, {z}, {w}
{near}project.posed:
  # Both lights of the normal go into the corner as they are.
  lsr {t}, {t}, 2
  add {t}, {t}, {normals}
  lba {t}, [{t}]
  lsl {t}, {t}, 4
  add {t}, {t}, {tones}
  lsr {item}, {item}, 16
  add {item}, {item}, {out}
  lwa {u}, [{t}]
  lwa {w}, [{t}, 4]
  swa {u}, [{item}, 8]
  swa {w}, [{item}, 12]
  # Where it is, in the eye's space.
  mul {t}, {m6}, {x}
  mul {u}, {m7}, {y}
  add {t}, {t}, {u}
  mul {u}, {m8}, {z}
  add {t}, {t}, {u}
  asr {t}, {t}, {post}
  add {t}, {t}, {at2}
  asr {t}, {t}, 8
""", **P)
    if near:
            # Keep it, with bits for the sides of the picture's pyramid. What is
            # behind the near plane is not projected.
        code("""
  mul {u}, {m0}, {x}
  mul {w}, {m1}, {y}
  add {u}, {u}, {w}
  mul {w}, {m2}, {z}
  add {u}, {u}, {w}
  asr {u}, {u}, {post}
  add {u}, {u}, {at0}
  asr {u}, {u}, 8
  mul {x}, {m3}, {x}
  mul {y}, {m4}, {y}
  add {x}, {x}, {y}
  mul {z}, {m5}, {z}
  add {x}, {x}, {z}
  asr {x}, {x}, {post}
  add {x}, {x}, {at1}
  asr {x}, {x}, 8
  sub {w}, {item}, {out}
  lwa {y}, [sp]
  add {w}, {w}, {y}
  swa {u}, [{w}]
  swa {x}, [{w}, 4]
  swa {t}, [{w}, 8]
  cmp {u}, {t}
  setg {y}
  lsl {y}, {y}, 1
  cmp {x}, {t}
  setg {z}
  lsl {z}, {z}, 3
  or {y}, {y}, {z}
  add {z}, {u}, {t}
  lsr {z}, {z}, 31
  lsl {z}, {z}, 2
  or {y}, {y}, {z}
  add {z}, {x}, {t}
  lsr {z}, {z}, 31
  lsl {z}, {z}, 4
  or {y}, {y}, {z}
  cmp {t}, 128
  bg {near}project.behind
  swa {y}, [{w}, 12]
  # Farther out than twice the depth on any side: to be cut.
  sub {z}, r0, {u}
  cmovs {z}, {u}
  sub {w}, r0, {x}
  cmovs {w}, {x}
  cmp {w}, {z}
  cmovl {w}, {z}
  lsl {z}, {t}, 1
  cmp {w}, {z}
  ble {near}project.inside
  or {y}, {y}, 32
  sub {w}, {item}, {out}
  lwa {z}, [sp]
  add {w}, {w}, {z}
  swa {y}, [{w}, 12]
  br {near}project.next
{near}project.behind:
  or {y}, {y}, 33
  swa {y}, [{w}, 12]
  br {near}project.next
{near}project.inside:
  lui {w}, 0x80000000
  divu {w}, {w}, {t}
  movi {z}, 0xffffff
  cmp {w}, {z}
  cmova {w}, {z}
  swa {w}, [{item}, 4]
""", **P)
    else:
        code("""
  lui {w}, 0x80000000
  divu {w}, {w}, {t}
  swa {w}, [{item}, 4]
  mul {u}, {m0}, {x}
  mul {w}, {m1}, {y}
  add {u}, {u}, {w}
  mul {w}, {m2}, {z}
  add {u}, {u}, {w}
  asr {u}, {u}, {post}
  add {u}, {u}, {at0}
  asr {u}, {u}, 8
  mul {x}, {m3}, {x}
  mul {y}, {m4}, {y}
  add {x}, {x}, {y}
  mul {z}, {m5}, {z}
  add {x}, {x}, {z}
  asr {x}, {x}, {post}
  add {x}, {x}, {at1}
  asr {x}, {x}, 8
""", **P)
    code("""
  mul {u}, {u}, {focal}
  div {u}, {u}, {t}
  add {u}, {u}, 1280
  add {u}, {u}, 1280
  mul {x}, {x}, {focal}
  div {x}, {x}, {t}
  add {x}, {x}, 1888
  lsl {x}, {x}, 16
  tncd {u}, {u}
  or {u}, {u}, {x}
  swa {u}, [{item}]
{near}project.next:
  add {count}, {count}, -1
  bnz {near}project.corner
""", **P)
    leave(frame)


project("facet_project", False)
code("""

# The same for a figure that comes near the eye: struct View for every
# corner too. Those behind the near plane or more than twice as far aside
# as ahead are not projected.
""")
project("facet_project_near", True)

# ---- Lights ----

# struct Lighting in figure.c, in words.
LIGHTING = "EYE0 EYE1 EYE2 SUN0 SUN1 SUN2 UP0 UP1 UP2 OVER GLANCE DIRECT BACK LAVA SKY0 SKY1 SKY2 WARM0 WARM1 WARM2 SERIAL SHINE GLOSS"
G = dict(light="r1", list="r2", count="r3", normals="r4", table="r5", tones="r6", direct="r16", serial="r17", tone="r18",
         x="r19", y="r20", z="r21", towards="r22", facing="r23", up="r24", sun="r25", sky="r26", bounce="r27", rim="r7",
         t="ra", u="bp", v="r8", w="r9", spot="r10", strength="r11", e0="r12", e1="r13", e2="r14", s="r15")
G.update({n: 4 * i for i, n in enumerate(LIGHTING.split())})
code("""

# r1 struct Lighting, r2 the corners of a figure as for facet_project,
# r3 how many, r4 the number of each corner's normal, r5 the normals,
# three halfwords each, r6 struct Tone for each of them. A normal that
# this figure has not had yet gets its worn and its shining light.
""")
table({k: v for k, v in G.items() if isinstance(v, str)})
code("""
.global facet_shade
facet_shade:
""")
enter()
code("""
  lwa {direct}, [{light}, {DIRECT}]
  lwa {serial}, [{light}, {SERIAL}]
  lwa {s}, [{light}, {SHINE}]
shade.corner:
  lwa {t}, [{list}], 4
  tncd {t}, {t}
  add {t}, {t}, {normals}
  lba {t}, [{t}]
  lsl {tone}, {t}, 4
  add {tone}, {tone}, {tones}
  lwa {u}, [{tone}, 8]
  cmp {u}, {serial}
  bz shade.next
  swa {serial}, [{tone}, 8]
  mul {t}, {t}, 6
  add {t}, {t}, {table}
  lda {x}, [{t}]
  sxtd {x}, {x}
  lda {y}, [{t}, 2]
  sxtd {y}, {y}
  lda {z}, [{t}, 4]
  sxtd {z}, {z}
""", **G)
for o, n in (("towards", "EYE"), ("facing", "SUN"), ("up", "UP")):
    code("""
  lwa {o}, [{light}, {%s0}]
  mul {o}, {o}, {x}
  lwa {t}, [{light}, {%s1}]
  mul {t}, {t}, {y}
  add {o}, {o}, {t}
  lwa {t}, [{light}, {%s2}]
  mul {t}, {t}, {z}
  add {o}, {o}, {t}
  asr {o}, {o}, 14
""" % (n, n, n), **dict(G, o=G[o]))
code("""
  mul {sun}, {facing}, {direct}
  asr {sun}, {sun}, 14
  cmp {facing}, r0
  cmovl {sun}, r0
  asr {sky}, {up}, 8
  add {sky}, {sky}, 208
  movi {bounce}, 16384
  sub {bounce}, {bounce}, {up}
  asr {bounce}, {bounce}, 8
  # Brighter towards the outline when the sun stands behind.
  sub {t}, r0, {towards}
  cmovs {t}, {towards}
  asr {t}, {t}, 6
  sub {t}, {t}, 256
  mul {t}, {t}, {t}
  asr {t}, {t}, 8
  lwa {u}, [{light}, {BACK}]
  mul {t}, {t}, {u}
  asr {t}, {t}, 8
  mul {t}, {t}, {direct}
  asr {rim}, {t}, 8
  asr {t}, {rim}, 1
  add {sun}, {sun}, {t}
""", **G)
for i, (o, warm, least) in enumerate((("x", 156, 12), ("y", 99, 10), ("z", 55, 8))):
    code("""
  lwa {o}, [{light}, {SKY%d}]
  mul {o}, {o}, {sky}
  lwa {t}, [{light}, {WARM%d}]
  mul {t}, {t}, {sun}
  add {o}, {o}, {t}
  mul {t}, {bounce}, %d
  add {o}, {o}, {t}
  asr {o}, {o}, 8
  add {o}, {o}, %d
""" % (i, i, warm, least), **dict(G, o=G[o]))


def within(names):
    """Keep the three lights where the tables can take them, and pack them into t."""
    code("  add {u}, r0, 8\n  add {v}, r0, 487", **G)
    for n in names:
        code("  cmp {o}, {u}\n  cmovl {o}, {u}\n  cmp {o}, {v}\n  cmovg {o}, {v}", **dict(G, o=G[n]))
    code("""
  lsl {t}, {z}, 10
  add {t}, {t}, {y}
  lsl {t}, {t}, 10
  add {t}, {t}, {x}
""", **G)


code("""
  lwa {t}, [{light}, {LAVA}]
  cmp {t}, r0
  bz shade.cool
  cmp {up}, r0
  bge shade.cool
  sub {u}, r0, {up}
  mul {t}, {t}, {u}
  asr {t}, {t}, 14
  add {x}, {x}, {t}
  asr {t}, {t}, 2
  add {y}, {y}, {t}
shade.cool:
""", **G)
within("xyz")
code("""
  swa {t}, [{tone}]
  swa {t}, [{tone}, 4]
  cmp {s}, r0
  bz shade.next
  # What a mirror shows: sky or ground, dark along the horizon, and the
  # sun, which five squarings draw together.
  mul {t}, {towards}, {up}
  lsl {t}, {t}, 1
  asr {t}, {t}, 14
  lwa {u}, [{light}, {OVER}]
  sub {t}, {t}, {u}
  asr {w}, {t}, 6
  mul {spot}, {towards}, {facing}
  lsl {spot}, {spot}, 1
  asr {spot}, {spot}, 14
  lwa {u}, [{light}, {GLANCE}]
  sub {spot}, {spot}, {u}
  cmp {spot}, r0
  cmovl {spot}, r0
  movi {u}, 16384
  cmp {spot}, {u}
  cmovg {spot}, {u}
""" + "  mul {spot}, {spot}, {spot}\n  asr {spot}, {spot}, 14\n" * 5 + """
  mul {spot}, {spot}, {direct}
  asr {spot}, {spot}, 14
  add {spot}, {spot}, {rim}
  sub {strength}, r0, {w}
  cmovs {strength}, {w}
  add {strength}, {strength}, -14
  mul {strength}, {strength}, 5
  cmp {strength}, r0
  cmovl {strength}, r0
  add {u}, r0, 256
  cmp {strength}, {u}
  cmovg {strength}, {u}
  lwa {u}, [{light}, {GLOSS}]
  mul {strength}, {strength}, {u}
  asr {strength}, {strength}, 8
  asr {t}, {w}, 2
  sub {e0}, {t}, 318
  asr {t}, {w}, 3
  sub {e1}, {t}, 335
  add {e2}, r0, 346
  cmp {w}, r0
  bge shade.above
  add {e0}, r0, 254
  add {e1}, r0, 178
  add {e2}, r0, 121
shade.above:
""", **G)
for i, (o, e, least) in enumerate((("x", "e0", 20), ("y", "e1", 25), ("z", "e2", 33))):
    code("""
  mul {t}, {strength}, {e}
  asr {t}, {t}, 8
  add {t}, {t}, %d
  lwa {u}, [{light}, {WARM%d}]
  mul {u}, {u}, {spot}
  asr {u}, {u}, 7
  add {t}, {t}, {u}
  mul {u}, {o}, 3
  asr {u}, {u}, 2
  sub {t}, {t}, {u}
  mul {t}, {t}, {s}
  asr {t}, {t}, 8
  add {o}, {o}, {t}
""" % (least, i), **dict(G, o=G[o], e=G[e]))
within("xyz")
code("""
  swa {t}, [{tone}, 4]
shade.next:
  add {count}, {count}, -1
  bnz shade.corner
""", **G)
leave()

# ---- Faces ----

F = dict(batch="r2", face="r3", count="r4", corner="r5", parts="r6", look="r7", owner="r8", levels="r9", lamps="r10",
         tri="r11", number="r12", a="r14", b="r15", c="r16", ua="r17", ub="r18", uc="r19", flags="r20",
         lo="r21", ay="r22", hi="r23", by="r24", wide="r25", cy="r26", t="r27", s="r1", w="ra", v="bp", area="r13", most="r23")
code("""

# r1 struct Facets, r2 struct Batch: the triangles that can be seen go
# into the list and into the bin of their first band. The caller has
# made sure that there is room, and that all corners lie within 8192
# sixteenths of a pixel of the middle.
""")
table(F)
code("""
# struct Batch: the count, bins of sixteen bytes, fifteen to a pass, the
# dither twice, for rows and for single pixels, and the triangles.
.define BATCH_BINS 16
.define BATCH_PHASES 496
.define BATCH_SPECKS 624
.define BATCH_FACES 2672
""")


def submit(name, near):
    """Without or with corners whose outcodes have to be looked at."""
    F.update(name=name, near="near." if near else "")
    frame = 16 if near else 0
    code("""
.global {name}
{name}:
""", **F)
    enter(frame)
    code("""
  lwa {face}, [r1]
  lwa {count}, [r1, 4]
  lwa {corner}, [r1, 8]
  lwa {parts}, [r1, 12]
  lwa {lamps}, [r1, 16]
  lwa {look}, [r1, 20]
  lwa {owner}, [r1, 24]
  lsl {owner}, {owner}, 24
  lwa {levels}, [r1, 28]
  lwa {number}, [{batch}]
  mul {tri}, {number}, 24
  add {tri}, {tri}, {batch}
  movi {t}, BATCH_FACES
  add {tri}, {tri}, {t}
""" + ("""
  swa r1, [sp]
  lwa {t}, [r1, 32]
  swa {t}, [sp, 4]
  lwa {t}, [r1, 36]
  swa {t}, [sp, 8]
  swa r0, [sp, 12]
""" if near else "") + """
{near}submit.face:
  lwa {ua}, [{face}]
  lwa {ub}, [{face}, 4]
  lsr {t}, {ub}, 24
  bz {near}submit.shown
  add {t}, {t}, -1
  lsr {t}, {parts}, {t}
  and {t}, {t}, 1
  bz {near}submit.next
{near}submit.shown:
""" + ("""
  # Out of the picture, or to be cut, by the outcodes of its corners.
  lwa {t}, [sp, 4]
  tncd {a}, {ua}
  add {a}, {a}, {t}
  lwa {a}, [{a}, 12]
  lsr {b}, {ua}, 16
  add {b}, {b}, {t}
  lwa {b}, [{b}, 12]
  tncd {c}, {ub}
  add {c}, {c}, {t}
  lwa {c}, [{c}, 12]
  and {t}, {a}, {b}
  and {t}, {t}, {c}
  and {t}, {t}, 31
  bnz near.submit.next
  or {t}, {a}, {b}
  or {t}, {t}, {c}
  and {t}, {t}, 32
  bz near.submit.clear
  lwa {t}, [sp, 8]
  lwa {s}, [sp, 12]
  sda {s}, [{t}]
  add {t}, {t}, 2
  swa {t}, [sp, 8]
  br near.submit.next
near.submit.clear:
""" if near else "") + """
  tncd {a}, {ua}
  add {a}, {a}, {corner}
  lsr {b}, {ua}, 16
  add {b}, {b}, {corner}
  tncd {c}, {ub}
  add {c}, {c}, {corner}
  lwa {ay}, [{a}]
  sxtd {lo}, {ay}
  asr {ay}, {ay}, 16
  lwa {by}, [{b}]
  sxtd {hi}, {by}
  asr {by}, {by}, 16
  lwa {cy}, [{c}]
  sxtd {wide}, {cy}
  asr {cy}, {cy}, 16
  # Twice the area, positive for a face seen from its front.
  sub {t}, {hi}, {lo}
  sub {s}, {cy}, {ay}
  mul {t}, {t}, {s}
  sub {s}, {by}, {ay}
  sub {w}, {wide}, {lo}
  mul {s}, {s}, {w}
  sub {area}, {t}, {s}
  bz {near}submit.next
  lsr {flags}, {ub}, 16
  tncb {flags}, {flags}
  or {flags}, {flags}, {look}
  cmp {area}, r0
  bg {near}submit.front
  and {t}, {flags}, 1
  bz {near}submit.next
{near}submit.front:
  # The box from left to right. {lo}, {hi} and {wide} hold the three x.
  mov {t}, {hi}
  cmp {hi}, {lo}
  cmovl {hi}, {lo}
  cmovl {lo}, {t}
  cmp {wide}, {hi}
  cmovg {hi}, {wide}
  cmp {wide}, {lo}
  cmovl {lo}, {wide}
  add {t}, {lo}, 7
  asr {t}, {t}, 4
  add {s}, {hi}, 7
  asr {s}, {s}, 4
  cmp {t}, {s}
  bge {near}submit.next
  cmp {s}, r0
  ble {near}submit.next
  cmp {t}, 320               # the immediate form asks whether 320 <= t
  ble {near}submit.next
  # Sort the three from top to bottom with their texels.
  lwa {ub}, [{face}, 8]
  tncd {ua}, {ub}
  lsr {ub}, {ub}, 16
  lwa {v}, [{face}, 12]
  tncd {uc}, {v}
  cmp {ay}, {by}
  ble {near}submit.first
  mov {t}, {a}
  mov {a}, {b}
  mov {b}, {t}
  mov {t}, {ay}
  mov {ay}, {by}
  mov {by}, {t}
  mov {t}, {ua}
  mov {ua}, {ub}
  mov {ub}, {t}
{near}submit.first:
  cmp {by}, {cy}
  ble {near}submit.sorted
  mov {t}, {b}
  mov {b}, {c}
  mov {c}, {t}
  mov {t}, {by}
  mov {by}, {cy}
  mov {cy}, {t}
  mov {t}, {ub}
  mov {ub}, {uc}
  mov {uc}, {t}
  cmp {ay}, {by}
  ble {near}submit.sorted
  mov {t}, {a}
  mov {a}, {b}
  mov {b}, {t}
  mov {t}, {ay}
  mov {ay}, {by}
  mov {by}, {t}
  mov {t}, {ua}
  mov {ua}, {ub}
  mov {ub}, {t}
{near}submit.sorted:
  sub {wide}, {hi}, {lo}
  # From here {area} is negative if a pixel of the box is off the screen.
  movi {area}, 5128
  sub {area}, {area}, {hi}
  add {t}, {lo}, 7
  or {area}, {area}, {t}
  sub {t}, {cy}, {ay}
  cmp {wide}, {t}
  cmovl {wide}, {t}
  add {ay}, {ay}, 7
  asr {ay}, {ay}, 4
  cmp {ay}, r0
  cmovl {ay}, r0
  add {cy}, {cy}, 7
  asr {cy}, {cy}, 4
  movi {t}, 236
  cmp {cy}, {t}
  cmovg {cy}, {t}
  cmp {ay}, {cy}
  bge {near}submit.next
  # A lens that burns has a light of its own.
  lsr {t}, {v}, 24
  bz {near}submit.dark
  add {t}, {t}, -1
  lsr {t}, {lamps}, {t}
  and {t}, {t}, 1
  lsl {t}, {t}, 4
  or {flags}, {flags}, {t}
{near}submit.dark:
  # The first mip with at least one pixel to eight sixteenths of a texel.
  lsr {v}, {v}, 16
  tncb {v}, {v}
  lsl {s}, {v}, 3
  mov {w}, {wide}
  mov {t}, r0
{near}submit.mip:
  cmp {s}, {w}
  ble {near}submit.level
  cmp {t}, {levels}
  bge {near}submit.level
  lsl {w}, {w}, 1
  add {t}, {t}, 1
  br {near}submit.mip
{near}submit.level:
  lsl {t}, {t}, 16
  or {uc}, {uc}, {t}
  # {lo} the least and {hi} the most of the three depths.
  lwa {lo}, [{a}, 4]
  lwa {t}, [{b}, 4]
  mov {hi}, {lo}
  cmp {t}, {lo}
  cmovl {lo}, {t}
  cmovg {hi}, {t}
  lwa {t}, [{c}, 4]
  cmp {t}, {lo}
  cmovl {lo}, {t}
  cmp {t}, {hi}
  cmovg {hi}, {t}
  sub {s}, {hi}, {lo}
  asr {t}, {s}, 6
  mul {t}, {t}, {v}
  asr {lo}, {lo}, 5
  cmp {t}, {lo}
  bg {near}submit.steep
  cmp {wide}, 1024           # whether 1024 >= wide
  bl {near}submit.steep
  # Small: ten pixels, all of them on the screen, solid, farther than
  # eight metres and nearly flat to the eye.
  and {flags}, {flags}, 250
  cmp {wide}, 160
  bl {near}submit.even
  and {t}, {flags}, 98
  bnz {near}submit.even
  lsr {t}, {hi}, 20
  lsr {s}, {s}, 15
  or {t}, {t}, {s}
  bnz {near}submit.even
  cmp {area}, r0
  bl {near}submit.even
  or {flags}, {flags}, 4
  br {near}submit.even
{near}submit.steep:
  and {flags}, {flags}, 250
  or {flags}, {flags}, 128
{near}submit.even:
  # Six words of struct Triangle.
  lsl {t}, {cy}, 8
  or {t}, {t}, {ay}
  lsl {s}, {flags}, 16
  or {t}, {t}, {s}
  or {t}, {t}, {owner}
  swa {t}, [{tri}]
  lsl {ub}, {ub}, 16
  or {ua}, {ua}, {ub}
  swa {ua}, [{tri}, 4]
  swa {uc}, [{tri}, 8]
  swa {a}, [{tri}, 12]
  swa {b}, [{tri}, 16]
  swa {c}, [{tri}, 20]
  # Sixteen bytes to a bin, fifteen bins to a pass.
  add {number}, {number}, 1
  lsr {ay}, {ay}, 4
  lsl {ay}, {ay}, 4
  add {t}, {ay}, {batch}
  and {s}, {flags}, 32
  bnz {near}submit.pane
  lwa {s}, [{t}, BATCH_BINS + 12]
  cmp {most}, {s}
  bg {near}submit.before
  lwa {s}, [{t}, BATCH_BINS + 4]
  lwa {w}, [{s}, 8]
  lsl {v}, {number}, 19
  or {w}, {w}, {v}
  swa {w}, [{s}, 8]
  swa {tri}, [{t}, BATCH_BINS + 4]
  br {near}submit.hung
{near}submit.pane:
  add {t}, {t}, 240
{near}submit.before:
  swa {most}, [{t}, BATCH_BINS + 12]
  lwa {s}, [{t}, BATCH_BINS]
  swa {number}, [{t}, BATCH_BINS]
  cmp {s}, r0
  bnz {near}submit.linked
  swa {tri}, [{t}, BATCH_BINS + 4]
{near}submit.linked:
  lsl {s}, {s}, 19
  or {uc}, {uc}, {s}
  swa {uc}, [{tri}, 8]
{near}submit.hung:
  lwa {s}, [{t}, BATCH_BINS + 8]
  cmp {cy}, {s}
  ble {near}submit.deep
  swa {cy}, [{t}, BATCH_BINS + 8]
{near}submit.deep:
  add {tri}, {tri}, 24
{near}submit.next:
""" + ("""
  lwa {t}, [sp, 12]
  add {t}, {t}, 1
  swa {t}, [sp, 12]
""" if near else "") + """
  add {face}, {face}, 16
  add {count}, {count}, -1
  bnz {near}submit.face
  swa {number}, [{batch}]
""" + ("""
  # How many are to be cut.
  lwa {t}, [sp]
  lwa {s}, [{t}, 36]
  lwa {w}, [sp, 8]
  sub {w}, {w}, {s}
  lsr {w}, {w}, 1
  swa {w}, [{t}, 40]
""" if near else "") + """
""", **F)
    leave(frame)


submit("facet_submit", False)
code("""

# The same with struct View for every corner. The numbers of the faces
# that must be cut are left to the caller.
""")
submit("facet_submit_near", True)

# ---- Pixels ----

# While a row is drawn these are fixed. `keep` and `air` are needed only where there is haze.
R = dict(pic="r1", deep="r2", left="r3", q="r4", dq="r5", uv="r6", duv="r7", rb="r8", drb="r9", g="r10", dg="r11",
         map="r12", ink="r13", su="r14", sv="r15", mv="r16", rbs="r17", gs="r18", n0="r19", n1="r20", n2="r21", n3="r22",
         t0="r23", t1="r24", keep="r25", air="r26", a="r27", b="ra", c="bp")

SLOTS = """RET LEFT LEFTS RIGHT RIGHTS ROW UNTIL END PIC DEEP PHASE KIND SIZE BYTES OPACITY THROUGH HOLES
QAT QY UVAT UVY RBAT RBY GAT GY
WAT WX WY UAT UX UY VAT VX VY RAT RX RY HAT HX HY BAT BX BY FINE X STOP
SHORT KNEEX KNEES FIRST TRI FLAGS SHIFT COARSE WA WB WC NEXT
BIN BINEND LINK FACES FINISHES DRESS PASS ABOVE BELOW SPECK LEVELS DQ MORE ROWS
STILL FRESH HELD FOUR0 FOUR1 FOUR2 FOUR3""".split()
FRAME = 4 * len(SLOTS)
R.update({n: 4 * i for i, n in enumerate(SLOTS)})


def pixel(kind, i):
    """One pixel of column i of the dither. Kinds: full, haze, pane for glass in clear air, and soft for
    glass and holes, with or without haze."""
    n = dict(R, i=i, at=2 * i, n="{n%d}" % i, t="{t%d}" % (i & 1), kind=kind)
    n["n"] = R["n%d" % i]
    n["t"] = R["t%d" % (i & 1)]
    size = len(out)
    code("""
paint.{kind}{i}:
  lsr {a}, {q}, 10
  lda {b}, [{deep}, {at}]
  cmp {a}, {b}
""", **n)
    code("  bl paint.{kind}{i}.next" if kind in ("soft", "pane") else "  ble paint.{kind}{i}.next\n  sda {a}, [{deep}, {at}]", **n)
    code("""
  lsr {a}, {uv}, {su}
  lsr {b}, {uv}, {sv}
  and {b}, {b}, {mv}
  or {a}, {a}, {b}
  add {a}, {a}, {map}
  lba {a}, [{a}]
""", **n)
    if kind == "soft":
        code("""
  lwa {b}, [sp, {HOLES}]
  or {b}, {b}, {a}
  bz paint.{kind}{i}.next
""", **n)
    code("""
  lsl {a}, {a}, 2
  add {a}, {a}, {ink}
  lwa {a}, [{a}]
  add {b}, {rb}, {n}
  and {b}, {b}, {rbs}
  or {a}, {a}, {b}
  add {b}, {g}, {n}
  and {b}, {b}, {gs}
  or {a}, {a}, {b}
  lsl {b}, {a}, 20
  lsr {b}, {b}, 22
  add {b}, {b}, {t}
  lba {b}, [{b}]
  lsl {c}, {a}, 10
  lsr {c}, {c}, 22
  add {c}, {c}, {t}
  lba {c}, [{c}]
  lsr {a}, {a}, 22
  add {a}, {a}, {t}
  lba {a}, [{a}]
""", **n)
    if kind == "full":
        code("""
  lsl {c}, {c}, 4
  or {b}, {b}, {c}
  lsl {a}, {a}, 8
  or {b}, {b}, {a}
  sda {b}, [{pic}, {at}]
""", **n)
    else:
        # A byte for each channel leaves room for a product with sixteenths.
        code("""
  lsl {c}, {c}, 16
  or {b}, {b}, {c}
  lsl {a}, {a}, 8
  or {b}, {b}, {a}
""", **n)
        if kind == "soft":
            code("""
  cmp {keep}, r0
  bz paint.{kind}{i}.clear
""", **n)
        if kind != "pane":
            code("""
  lwa {a}, [sp, {BYTES}]
  mul {b}, {b}, {keep}
  add {b}, {b}, {air}
  lsr {b}, {b}, 4
  and {b}, {b}, {a}
""", **n)
        if kind == "soft":
            # What is solid here still needs a place strictly nearer.
            code("""
paint.{kind}{i}.clear:
  lwa {c}, [sp, {OPACITY}]
  cmp {c}, r0
  bnz paint.{kind}{i}.glass
  lsr {a}, {q}, 10
  lda {c}, [{deep}, {at}]
  cmp {a}, {c}
  bz paint.{kind}{i}.next
  sda {a}, [{deep}, {at}]
  br paint.{kind}{i}.put
paint.{kind}{i}.glass:
""", **n)
        if kind == "pane":
            code("  lwa {c}, [sp, {OPACITY}]", **n)
        if kind != "haze":
            # Glass mixes with the picture and leaves the depth alone.
            code("""
  mul {b}, {b}, {c}
  lda {a}, [{pic}, {at}]
  lsl {c}, {a}, 12
  or {a}, {a}, {c}
  lwa {c}, [sp, {BYTES}]
  and {a}, {a}, {c}
  lwa {c}, [sp, {THROUGH}]
  mul {a}, {a}, {c}
  add {b}, {b}, {a}
  movi {a}, 0x080808
  add {b}, {b}, {a}
  lsr {b}, {b}, 4
  lwa {c}, [sp, {BYTES}]
  and {b}, {b}, {c}
""", **n)
        if kind == "soft":
            code("paint.{kind}{i}.put:", **n)
        code("""
  lsr {c}, {b}, 12
  or {b}, {b}, {c}
  sda {b}, [{pic}, {at}]
""", **n)
    code("""
paint.{kind}{i}.next:
  add {left}, {left}, -1
  bz paint.done
  add {q}, {q}, {dq}
  add {uv}, {uv}, {duv}
  add {rb}, {rb}, {drb}
  add {g}, {g}, {dg}
""", **n)


# Names while the steps of a triangle are being found.
S = dict(R, tri="r1", rows="r2", rest="r3", la="r4", c0="r6", lb="r8", lc="r10",
         a0="r19", a1="r20", d0="r21", d1="r22", shift="r23", fx="r24", s="r27", half="ra", t="bp")


def plane(x, y, at, db, dc, t, s="{s}", half="{half}"):
    """Steps and the value at the first pixel, from the differences of the lower corners to the upper one."""
    n = dict(S, x=x, y=y, at=at, db=db, dc=dc, t=t)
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
  mul {db}, {x}, {fx}
  mul {t}, {y}, {rest}
  add {t}, {t}, {db}
  asr {t}, {t}, 4
  add {at}, {at}, {t}
""", **n)


def fold(x, y, at, t, slots):
    """Take the value from the first pixel to column 0 of row 0 and keep it with the step down."""
    code("""
  swa {y}, [sp, {%sY}]
  lwa {t}, [sp, {FIRST}]
  mul {t}, {t}, {y}
  sub {at}, {at}, {t}
  mul {t}, {c0}, {x}
  sub {at}, {at}, {t}
  swa {at}, [sp, {%sAT}]
""" % (slots, slots), **dict(S, x=x, y=y, at=at, t=t))


code("""

# r1 struct Batch, r2 first row, r3 end, r4 pass, r5 struct Finish of
# owner 0, r6 a pointer to struct Skin for each owner: everything of this
# pass in these rows, bin by bin. Only these rows of the picture and of
# the depth are written.
# Along a row of a face that is not small:
""")
table({k: R[k] for k in list(R)[:29]})
code("""
.define FINISH_BYTES 1044
.define FINISH_OPACITY 1036
.define FINISH_FILTER 1040
.global facet_band
facet_band:
""")
enter(FRAME)
code("""
  swa r2, [sp, {ABOVE}]
  swa r3, [sp, {BELOW}]
  swa r5, [sp, {FINISHES}]
  swa r6, [sp, {DRESS}]
  swa r4, [sp, {PASS}]
  add r7, r1, BATCH_PHASES
  swa r7, [sp, {PHASE}]
  add r7, r1, BATCH_SPECKS
  swa r7, [sp, {SPECK}]
  movi r7, BATCH_FACES - 24
  add r7, r7, r1
  swa r7, [sp, {FACES}]
  movi r7, 0x0f0f0f
  swa r7, [sp, {BYTES}]
  lw r7, [g_pic]
  swa r7, [sp, {PIC}]
  lw r7, [g_deep]
  swa r7, [sp, {DEEP}]
  mul r7, r4, 240
  add r7, r7, r1
  add r7, r7, BATCH_BINS
  swa r7, [sp, {BIN}]
  add r8, r3, 15
  lsr r8, r8, 4
  lsl r8, r8, 4
  add r8, r8, r7
  swa r8, [sp, {BINEND}]
  swa r0, [sp, {MORE}]
band.bin:
  lwa r7, [sp, {BIN}]
  lwa r8, [sp, {BINEND}]
  cmp r7, r8
  bge band.over
  add r8, r7, 16
  swa r8, [sp, {BIN}]
  lwa r9, [r7]
  cmp r9, r0
  bz band.bin
  lwa r10, [r7, 8]
  lwa r7, [sp, {ABOVE}]
  cmp r10, r7
  ble band.bin
band.face:
  # r9 counts triangles from one. Its rows within ours are r2 to r3.
  lwa r1, [sp, {FACES}]
  mul r9, r9, 24
  add r1, r1, r9
  lwa r11, [r1, 8]
  lsr r9, r11, 19
  swa r9, [sp, {LINK}]
  lwa r10, [r1]
  tncb r2, r10
  lsr r3, r10, 8
  tncb r3, r3
  lwa r7, [sp, {ABOVE}]
  cmp r2, r7
  cmovl r2, r7
  lwa r7, [sp, {BELOW}]
  cmp r3, r7
  cmovg r3, r7
  cmp r2, r3
  bge band.next
  # Skin, palette and haze of its owner.
  lsr r5, r10, 24
  lwa r6, [sp, {DRESS}]
  lsl r7, r5, 2
  add r6, r6, r7
  lwa r6, [r6]
  mul r5, r5, FINISH_BYTES
  lwa r7, [sp, {FINISHES}]
  add r5, r5, r7
  add {ink}, r5, 4
  lwa r8, [r5, FINISH_FILTER]
  lsr r11, r11, 16
  and r11, r11, 7
  lsl r7, r11, 2
  add r7, r7, r6
  lwa {map}, [r7, 4]
  lwa r7, [r6, 20]
  sub r4, r7, 16
  swa r4, [sp, {FINE}]
  sub r6, r7, r11            # log2 of the mip's side
  sub {su}, r6, 32
  lsl r4, r6, 1
  sub {sv}, r4, 16
  add r4, r0, 1
  lsl {mv}, r4, r6
  add {mv}, {mv}, -1
  lsl {mv}, {mv}, r6
  lsr {keep}, r8, 24
  and {keep}, {keep}, 15
  lsl {air}, r8, 8
  lsr {air}, {air}, 8
  tncb r9, r10               # its own first row, wherever ours begin
  lsr r10, r10, 16
  tncb r10, r10
  and r7, r10, 4
  bnz small.face
  swa r1, [sp, {TRI}]
  swa r9, [sp, {FIRST}]
  swa r2, [sp, {ROW}]
  swa r3, [sp, {END}]
  swa r10, [sp, {FLAGS}]
  movi {rbs}, 0xf8000f80
  movi {gs}, 0x3e0000
  adpc r4, paint.full0
  adpc r9, paint.full1
  cmp {keep}, r0
  bz paint.kind
  adpc r4, paint.haze0
  adpc r9, paint.haze1
paint.kind:
  and r7, r10, 34
  bz paint.solid
  adpc r4, paint.soft0
  adpc r9, paint.soft1
  mov r7, r0
  lwa r8, [sp, {PASS}]
  cmp r8, r0
  bz paint.opaque
  lwa r7, [r5, FINISH_OPACITY]
paint.opaque:
  swa r7, [sp, {OPACITY}]
  sub r7, r7, 16
  swa r7, [sp, {THROUGH}]
  and r7, r10, 2
  xor r7, r7, 2
  swa r7, [sp, {HOLES}]
  bz paint.solid
  cmp {keep}, r0
  bnz paint.solid
  adpc r4, paint.pane0
  adpc r9, paint.pane1
paint.solid:
  sub r9, r9, r4
  swa r4, [sp, {KIND}]
  swa r9, [sp, {SIZE}]
""", **R)
E1 = dict(R, tri="r1", ax="r22", ay="r23", xb="r24", yb="r27", xc="ra", yc="bp", area="r2", t="r3", u="r4", w="r8", fy="r10",
          far="r19", farx="r20", nears="r21", nearx="r9", knee="r11", end="r6", first="r7", v="r5")
code("""
  lwa r19, [{tri}, 12]
  lwa r20, [{tri}, 16]
  lwa r21, [{tri}, 20]
  lwa {t}, [r19]
  sxtd {ax}, {t}
  asr {ay}, {t}, 16
  lwa {t}, [r20]
  sxtd {xb}, {t}
  asr {yb}, {t}, 16
  sub {xb}, {xb}, {ax}
  sub {yb}, {yb}, {ay}
  lwa {t}, [r21]
  sxtd {xc}, {t}
  asr {yc}, {t}, 16
  sub {xc}, {xc}, {ax}
  sub {yc}, {yc}, {ay}
  # Where the long side stands in the first row, and how far it goes in
  # each, in 65536ths of a pixel. A pixel is counted from its centre.
  lwa {first}, [sp, {ROW}]
  lwa {end}, [sp, {END}]
  lsl {fy}, {first}, 4
  add {fy}, {fy}, 8
  sub {fy}, {fy}, {ay}
  movi {w}, 32767
  lsl {t}, {xc}, 16
  div {far}, {t}, {yc}
  mul {t}, {fy}, {far}
  asr {t}, {t}, 4
  lsl {farx}, {ax}, 12
  add {farx}, {farx}, {w}
  add {farx}, {farx}, {t}
  add {knee}, {ay}, {yb}
  add {knee}, {knee}, 7
  asr {knee}, {knee}, 4
  # The lower of the two short sides, if any row crosses it, from the
  # knee or from the first row.
  cmp {knee}, {end}
  bge paint.upper
  sub {t}, {xc}, {xb}
  lsl {t}, {t}, 16
  sub {u}, {yc}, {yb}
  div {nears}, {t}, {u}
  mov {u}, {first}
  cmp {u}, {knee}
  cmovl {u}, {knee}
  lsl {u}, {u}, 4
  add {u}, {u}, 8
  sub {u}, {u}, {ay}
  sub {u}, {u}, {yb}
  mul {u}, {u}, {nears}
  asr {u}, {u}, 4
  add {t}, {ax}, {xb}
  lsl {t}, {t}, 12
  add {t}, {t}, {w}
  add {nearx}, {t}, {u}
  cmp {first}, {knee}
  bge paint.sides
  swa {nearx}, [sp, {KNEEX}]
  swa {nears}, [sp, {KNEES}]
  mov {end}, {knee}
paint.upper:
  lsl {t}, {xb}, 16
  div {nears}, {t}, {yb}
  mul {t}, {fy}, {nears}
  asr {t}, {t}, 4
  lsl {nearx}, {ax}, 12
  add {nearx}, {nearx}, {w}
  add {nearx}, {nearx}, {t}
paint.sides:
  swa {end}, [sp, {UNTIL}]
  mul {area}, {xb}, {yc}
  mul {t}, {xc}, {yb}
  sub {area}, {area}, {t}
  bs paint.leftward
  swa {farx}, [sp, {LEFT}]
  swa {far}, [sp, {LEFTS}]
  swa {nearx}, [sp, {RIGHT}]
  swa {nears}, [sp, {RIGHTS}]
  add {t}, sp, {RIGHT}
  br paint.edges
paint.leftward:
  swa {nearx}, [sp, {LEFT}]
  swa {nears}, [sp, {LEFTS}]
  swa {farx}, [sp, {RIGHT}]
  swa {far}, [sp, {RIGHTS}]
  add {t}, sp, {LEFT}
paint.edges:
  swa {t}, [sp, {SHORT}]
  # The inverse of the triangle in four numbers of fourteen bits.
  sub {t}, r0, {xb}
  cmovs {t}, {xb}
  sub {u}, r0, {xc}
  cmovs {u}, {xc}
  cmp {u}, {t}
  cmovg {t}, {u}
  cmp {yc}, {t}
  cmovg {t}, {yc}
  clz {t}, {t}
  sub {u}, r0, {area}
  cmovs {u}, {area}
  clz {v}, {u}
  lsl {u}, {u}, {v}
  lsr {u}, {u}, 16
  sub {w}, r0, {u}
  cmp {area}, r0
  cmovl {u}, {w}
  add {w}, {t}, -3
  sub {t}, {t}, {v}
  add {t}, {t}, 9
  cmp {t}, 11                # whether 11 > t: a splinter
  bg paint.splinter
  lsl {yc}, {yc}, {w}
  div r19, {yc}, {u}
  lsl {yb}, {yb}, {w}
  div r20, {yb}, {u}
  lsl {xc}, {xc}, {w}
  div r21, {xc}, {u}
  lsl {xb}, {xb}, {w}
  div {u}, {xb}, {u}
  br paint.inverse
paint.splinter:
  add {t}, r0, 11
  mov r19, r0
  mov r20, r0
  mov r21, r0
  mov {u}, r0
paint.inverse:
""", **E1)
code("""
  # The first pixel: column c0, whose centre is fx sixteenths right of
  # the upper corner, and rows and rest below it.
  and {t}, r22, 15
  sub {fx}, {t}, 8
  asr {c0}, r22, 4
  mov {d1}, r4
  mov {shift}, r3
  swa {shift}, [sp, {SHIFT}]
  asr {rows}, r10, 4
  lwa {t}, [sp, {FIRST}]
  add {rows}, {rows}, {t}
  lwa {t}, [sp, {ROW}]
  sub {rows}, {rows}, {t}
  and {rest}, r10, 15
  # Nearness, 1024 to one of the depth buffer, never above its range.
  lwa {la}, [{tri}, 12]
  lwa {lb}, [{tri}, 16]
  lwa {lc}, [{tri}, 20]
  lwa {la}, [{la}, 4]
  lwa {lb}, [{lb}, 4]
  lwa {lc}, [{lc}, 4]
  movi {t}, 0xfffff
  cmp {la}, {t}
  cmovg {la}, {t}
  cmp {lb}, {t}
  cmovg {lb}, {t}
  cmp {lc}, {t}
  cmovg {lc}, {t}
  lwa {s}, [sp, {FLAGS}]
  and {s}, {s}, 64
  bz paint.behind
  # What stands in front of everything keeps its own order in the
  # topmost sixty-fourth of the range.
  movi {t}, 0xfc000
  lsr {la}, {la}, 6
  add {la}, {la}, {t}
  lsr {lb}, {lb}, 6
  add {lb}, {lb}, {t}
  lsr {lc}, {lc}, 6
  add {lc}, {lc}, {t}
paint.behind:
  sub {lb}, {lb}, {la}
  sub {lc}, {lc}, {la}
  add {s}, {shift}, -6
  asr {t}, {lb}, 15
  add {t}, {t}, 1
  asr {half}, {lc}, 15
  add {half}, {half}, 1
  or {t}, {t}, {half}
  lsr {t}, {t}, 1
  bz paint.shallow
  asr {lb}, {lb}, 5
  asr {lc}, {lc}, 5
  add {s}, {s}, -5
paint.shallow:
  add {half}, r0, 1
  lsl {half}, {half}, {s}
  lsr {half}, {half}, 1
  mul {dq}, {lb}, {a0}
  mul {t}, {lc}, {a1}
  sub {dq}, {dq}, {t}
  add {dq}, {dq}, {half}
  asr {dq}, {dq}, {s}
  mul {lc}, {lc}, {d1}
  mul {t}, {lb}, {d0}
  sub {lc}, {lc}, {t}
  add {lc}, {lc}, {half}
  asr {lc}, {lc}, {s}
  lsl {la}, {la}, 6
  mul {t}, {lc}, {rows}
  add {la}, {la}, {t}
  asr {t}, {lc}, 4
  mul {t}, {t}, {rest}
  add {la}, {la}, {t}
  asr {t}, {dq}, 4
  mul {t}, {t}, {fx}
  add {la}, {la}, {t}
""", **S)
fold(S["dq"], S["lc"], S["la"], S["t"], "Q")
L = dict(S, l="r1", db="bp", dc="r7", x="r9", y="r11", t="r23")
code("""
  # The light of each corner: worn or shining, or that of a lens.
  lwa {lb}, [sp, {FLAGS}]
  add {lc}, r0, 8
  add {t}, r0, 12
  and {lb}, {lb}, 8
  cmovnz {lc}, {t}
  lwa {la}, [{tri}, 12]
  add {la}, {la}, {lc}
  lwa {la}, [{la}]
  lwa {lb}, [{tri}, 16]
  add {lb}, {lb}, {lc}
  lwa {lb}, [{lb}]
  lwa {t}, [{tri}, 20]
  add {lc}, {lc}, {t}
  lwa {lc}, [{lc}]
  lwa {t}, [sp, {FLAGS}]
  and {t}, {t}, 16
  bz paint.lit
  movi {la}, %d
  mov {lb}, {la}
  mov {lc}, {la}
paint.lit:
  add {s}, {shift}, -10
  add {half}, r0, 1
  lsl {half}, {half}, {s}
  lsr {half}, {half}, 1
""" % (487 * 0x100401), **S)
for i, (n, shift) in enumerate((("R", 0), ("H", 10), ("B", 20))):
    code("""
  lsl {l}, {la}, %d
  lsr {l}, {l}, 22
  lsl {db}, {lb}, %d
  lsr {db}, {db}, 22
  sub {db}, {db}, {l}
  lsl {dc}, {lc}, %d
  lsr {dc}, {dc}, 22
  sub {dc}, {dc}, {l}
  lsl {l}, {l}, 10
""" % ((22 - shift,) * 3) if i < 2 else """
  lsr {l}, {la}, 20
  lsr {db}, {lb}, 20
  sub {db}, {db}, {l}
  lsr {dc}, {lc}, 20
  sub {dc}, {dc}, {l}
  lsl {l}, {l}, 10
""", **L)
    plane(L["x"], L["y"], L["l"], L["db"], L["dc"], L["t"])
    if i < 2:
        code("""
  swa {x}, [sp, {%sX}]
  swa {y}, [sp, {%sY}]
  swa {l}, [sp, {%sAT}]
""" % (n, n, n), **L)
code("""
  # Texels: u, v differences, or both times the depth.
  lwa {db}, [sp, {FLAGS}]
  and {db}, {db}, 128
  bnz paint.steep
  # Red and blue go into one word with three bits below, green into
  # another with thirteen.
  lwa {dc}, [sp, {RX}]
  add {dc}, {dc}, 64
  asr {dc}, {dc}, 7
  add {x}, {x}, 64
  asr {x}, {x}, 7
  lsl {x}, {x}, 20
  add {x}, {x}, {dc}
  lwa {dc}, [sp, {RY}]
  add {dc}, {dc}, 64
  asr {dc}, {dc}, 7
  add {y}, {y}, 64
  asr {y}, {y}, 7
  lsl {y}, {y}, 20
  add {y}, {y}, {dc}
  lwa {dc}, [sp, {RAT}]
  asr {dc}, {dc}, 7
  asr {l}, {l}, 7
  lsl {l}, {l}, 20
  add {l}, {l}, {dc}
""", **L)
fold(L["x"], L["y"], L["l"], L["t"], "RB")
code("""
  lwa {dg}, [sp, {HX}]
  lsl {dg}, {dg}, 3
  lwa {la}, [sp, {HY}]
  lsl {la}, {la}, 3
  lwa {lb}, [sp, {HAT}]
  lsl {lb}, {lb}, 3
""", **S)
fold(S["dg"], S["la"], S["lb"], S["t"], "G")
# r1 is free from here; the triangle is fetched again.


def pairs(name):
    """The texels of the three corners in 256ths, u or v: from the triangle's bytes or, after a cut, from the corners."""
    n = dict(S, t="r1", x="r23", ua="r10", ub="bp", uc="r7", name=name)
    code("""
  lwa {t}, [sp, {TRI}]
  lwa {x}, [sp, {FLAGS}]
  and {x}, {x}, 1
  bnz texels.{name}.cut
  lwa {ub}, [{t}, 4]
  lwa {uc}, [{t}, 8]
""" + ("""
  tncb {ua}, {ub}
  lsl {ua}, {ua}, 8
  lsr {ub}, {ub}, 16
  tncb {ub}, {ub}
  lsl {ub}, {ub}, 8
  tncb {uc}, {uc}
  lsl {uc}, {uc}, 8
""" if name[-1] == "u" else """
  and {ua}, {ub}, 0xff00
  lsr {ub}, {ub}, 16
  and {ub}, {ub}, 0xff00
  and {uc}, {uc}, 0xff00
""") + """
  br texels.{name}
texels.{name}.cut:
  lwa {ua}, [{t}, 12]
  lwa {ua}, [{ua}, 12]
  lwa {ub}, [{t}, 16]
  lwa {ub}, [{ub}, 12]
  lwa {uc}, [{t}, 20]
  lwa {uc}, [{uc}, 12]
""" + ("  tncd {ua}, {ua}\n  tncd {ub}, {ub}\n  tncd {uc}, {uc}\n" if name[-1] == "u" else
       "  lsr {ua}, {ua}, 16\n  lsr {ub}, {ub}, 16\n  lsr {uc}, {uc}, 16\n") + """
texels.{name}:
""", **n)


T = dict(S, t="r1", x="r23", y="r4", at="r10", db="bp", dc="r7", u="r8")


def even(name):
    """Steps of u or v of an evenly stepped face."""
    pairs(name)
    code("""
  sub {db}, {db}, {at}
  sub {dc}, {dc}, {at}
  add {at}, {at}, 128
  lwa {t}, [sp, {FINE}]
  add {t}, {t}, -8
  lsl {at}, {at}, {t}
""", **T)
    plane(T["x"], T["y"], T["at"], T["db"], T["dc"], T["t"])


code("""
  lwa {t}, [sp, {FINE}]
  lwa {s}, [sp, {SHIFT}]
  sub {s}, {s}, {t}
  add {s}, {s}, 8
  add {half}, r0, 1
  lsl {half}, {half}, {s}
  lsr {half}, {half}, 1
""", **T)
even("even.u")
# Few registers are left, so u waits in the frame for v.
code("""
  lsl {x}, {x}, 16
  swa {x}, [sp, {UX}]
  lsl {y}, {y}, 16
  swa {y}, [sp, {UY}]
  lsl {at}, {at}, 16
  swa {at}, [sp, {UAT}]
""", **T)
even("even.v")
code("""
  lwa {t}, [sp, {UX}]
  add {x}, {x}, {t}
  lwa {t}, [sp, {UY}]
  add {y}, {y}, {t}
  lwa {t}, [sp, {UAT}]
  add {at}, {at}, {t}
""", **T)
fold(T["x"], T["y"], T["at"], T["t"], "UV")
code("""
  mov {duv}, {x}
  adpc {a}, paint.next
  swa {a}, [sp, {RET}]
""", **dict(R, x=T["x"]))

# The rows of an evenly stepped face.
W = dict(R, x="r19", t="r20", stop="r21", u="r22", y="ra", v="bp", w="r27")


def edges(name):
    """Pixels x to stop of this row, and both sides on to the next."""
    code("""
  lwa {x}, [sp, {LEFT}]
  lwa {t}, [sp, {LEFTS}]
  add {t}, {t}, {x}
  swa {t}, [sp, {LEFT}]
  lwa {stop}, [sp, {RIGHT}]
  lwa {u}, [sp, {RIGHTS}]
  add {u}, {u}, {stop}
  swa {u}, [sp, {RIGHT}]
  asr {x}, {x}, 16
  cmp {x}, r0
  cmovl {x}, r0
  asr {stop}, {stop}, 16
  movi {u}, 320
  cmp {stop}, {u}
  cmovg {stop}, {u}
  sub {left}, {stop}, {x}
  ble %s
  lwa {y}, [sp, {ROW}]
""" % name, **W)


def value(out, name, dx):
    """at + y * down + x * right, all of them from the frame but dx if it is a register."""
    code("""
  lwa {o}, [sp, {%sAT}]
  lwa {t}, [sp, {%sY}]
  mul {t}, {t}, {y}
  add {o}, {o}, {t}
""" % (name, name) + ("  mul {t}, {x}, %s\n" % dx if dx else "  lwa {t}, [sp, {%sX}]\n  mul {t}, {t}, {x}\n" % name) + "  add {o}, {o}, {t}", **dict(W, o=out))


def begin():
    """The addresses of a run of pixels and the dither of its row, and into the loop at the column of x."""
    code("""
  mul {t}, {y}, 320
  lsr {u}, {x}, 2
  lsl {u}, {u}, 2
  add {t}, {t}, {u}
  lsl {t}, {t}, 1
  lwa {pic}, [sp, {PIC}]
  add {pic}, {pic}, {t}
  lwa {deep}, [sp, {DEEP}]
  add {deep}, {deep}, {t}
  and {a}, {x}, 3
  lwa {t}, [sp, {SIZE}]
  mul {a}, {a}, {t}
  lwa {t}, [sp, {KIND}]
  add {a}, {a}, {t}
  and {c}, {y}, 3
  lsl {c}, {c}, 5
  lwa {t}, [sp, {PHASE}]
  add {c}, {c}, {t}
  lwa {n0}, [{c}]
  lwa {n1}, [{c}, 4]
  lwa {n2}, [{c}, 8]
  lwa {n3}, [{c}, 12]
  lwa {t0}, [{c}, 16]
  lwa {t1}, [{c}, 20]
  jmp {a}
""", **W)


def onward(name, row):
    """The next row, across the knee or not."""
    code("""
%s:
  lwa {x}, [sp, {ROW}]
  add {x}, {x}, 1
  swa {x}, [sp, {ROW}]
  lwa {t}, [sp, {UNTIL}]
  cmp {x}, {t}
  bl %s
  lwa {t}, [sp, {END}]
  cmp {x}, {t}
  bge paint.over
  swa {t}, [sp, {UNTIL}]
  lwa {u}, [sp, {SHORT}]
  lwa {t}, [sp, {KNEEX}]
  swa {t}, [{u}]
  lwa {t}, [sp, {KNEES}]
  swa {t}, [{u}, 4]
  br %s
""" % (name, row, row), **W)


out.append("paint.row:")
edges("paint.next")
value(R["q"], "Q", R["dq"])
value(R["uv"], "UV", R["duv"])
value(R["rb"], "RB", R["drb"])
value(R["g"], "G", R["dg"])
begin()
onward("paint.next", "paint.row")
code("""
paint.over:
band.next:
  lwa r9, [sp, {LINK}]
  cmp r9, r0
  bnz band.face
  br band.bin
band.over:
""", **R)
leave(FRAME)

# The steps of a face whose depth varies.
B = dict(S, l="r1", x="r9", y="r11", t="r23", u="r4", v="r7", w="r8")
code("""
paint.steep:
""")
fold(B["x"], B["y"], B["l"], B["t"], "B")
for n, x in (("R", None), ("H", None)):
    code("""
  lwa {l}, [sp, {%sAT}]
  lwa {u}, [sp, {%sX}]
  lwa {v}, [sp, {%sY}]
""" % (n, n, n), **B)
    fold(B["u"], B["v"], B["l"], B["t"], n)
code("""
  swa {x}, [sp, {BX}]
  lwa {t}, [sp, {RX}]
  add {t}, {t}, 64
  asr {t}, {t}, 7
  add {x}, {x}, 64
  asr {x}, {x}, 7
  lsl {x}, {x}, 20
  add {drb}, {x}, {t}
  lsl {dg}, {u}, 3
  # For how many columns a light may stand still: until it has moved by
  # eight units, 64 at most, and not at all if it moves too fast.
  lwa {t}, [sp, {RX}]
  sub {s}, r0, {t}
  cmovs {s}, {t}
  lwa {t}, [sp, {HX}]
  sub {half}, r0, {t}
  cmovs {half}, {t}
  cmp {s}, {half}
  cmovl {s}, {half}
  lwa {t}, [sp, {BX}]
  sub {half}, r0, {t}
  cmovs {half}, {t}
  cmp {s}, {half}
  cmovl {s}, {half}
  add {t}, r0, 128
  cmp {s}, {t}
  cmovl {s}, {t}
  movi {t}, 8192
  div {t}, {t}, {s}
  lwa {half}, [sp, {FLAGS}]
  and {half}, {half}, 2
  cmovnz {t}, r0
  add {half}, r0, 511
  cmp {s}, {half}
  cmovg {t}, r0
  swa {t}, [sp, {STILL}]
  # Shifts to the left and right that make up for the wide products.
  lwa {s}, [sp, {SHIFT}]
  add {s}, {s}, -16
  sub {half}, r0, {s}
  cmp {half}, r0
  cmovl {half}, r0
  cmp {s}, r0
  cmovl {s}, r0
  lsl {a0}, {a0}, 16
  lsl {a1}, {a1}, 16
  lsl {d0}, {d0}, 16
  lsl {d1}, {d1}, 16
  lwa {t}, [sp, {FINE}]
  sub {t}, {t}, 10
  swa {t}, [sp, {COARSE}]
""", **B)
Z = dict(S, at="r1", b="r4", c="r7", x="r8", y="r10", t="r23", w="bp", left="ra", right="r27")


def wide(name):
    """Steps for numbers of up to 31 bits, straight into the frame."""
    code("""
  mulh {x}, {b}, {a0}
  mulh {t}, {c}, {a1}
  sub {x}, {x}, {t}
  lsl {x}, {x}, {left}
  asr {x}, {x}, {right}
  mulh {y}, {c}, {d1}
  mulh {t}, {b}, {d0}
  sub {y}, {y}, {t}
  lsl {y}, {y}, {left}
  asr {y}, {y}, {right}
  mul {t}, {y}, {rows}
  add {at}, {at}, {t}
  asr {t}, {x}, 4
  mul {t}, {t}, {fx}
  add {at}, {at}, {t}
  asr {t}, {y}, 4
  mul {t}, {t}, {rest}
  add {at}, {at}, {t}
""", **Z)
    fold(Z["x"], Z["y"], Z["at"], Z["t"], name)
    code("  swa {x}, [sp, {%sX}]" % name, **Z)


code("""
  # The depths, made as large as twenty-two bits allow.
  lwa {t}, [sp, {TRI}]
  lwa {at}, [{t}, 12]
  lwa {b}, [{t}, 16]
  lwa {c}, [{t}, 20]
  lwa {at}, [{at}, 4]
  lwa {b}, [{b}, 4]
  lwa {c}, [{c}, 4]
  mov {w}, {at}
  cmp {b}, {w}
  cmovg {w}, {b}
  cmp {c}, {w}
  cmovg {w}, {c}
  clz {w}, {w}
  lsl {at}, {at}, {w}
  lsr {at}, {at}, 10
  lsl {b}, {b}, {w}
  lsr {b}, {b}, 10
  lsl {c}, {c}, {w}
  lsr {c}, {c}, 10
  swa {at}, [sp, {WA}]
  swa {b}, [sp, {WB}]
  swa {c}, [sp, {WC}]
  sub {b}, {b}, {at}
  sub {c}, {c}, {at}
""", **Z)
wide("W")
code("""
  lwa {t}, [sp, {WA}]
  lsr {t}, {t}, 7
  swa {t}, [sp, {WA}]
  lwa {t}, [sp, {WB}]
  lsr {t}, {t}, 7
  swa {t}, [sp, {WB}]
  lwa {t}, [sp, {WC}]
  lsr {t}, {t}, 7
  swa {t}, [sp, {WC}]
""", **Z)
for name in "UV":
    pairs("steep." + name.lower())
    code("""
  add {at}, {ua}, 128
  lwa {t}, [sp, {WA}]
  mul {at}, {at}, {t}
  add {b}, {ub}, 128
  lwa {t}, [sp, {WB}]
  mul {b}, {b}, {t}
  sub {b}, {b}, {at}
  add {c}, {uc}, 128
  lwa {t}, [sp, {WC}]
  mul {c}, {c}, {t}
  sub {c}, {c}, {at}
""", **dict(Z, ua="r10", ub="bp", uc="r7"))
    wide(name)
code("""
  adpc {a}, paint.ran
  swa {a}, [sp, {RET}]
paint.slope:
""", **R)
edges("paint.after")


def texels(o, x):
    """The texel at column x of row y, both halves."""
    n = dict(W, o=o, x=x, v="r24", w="r23")
    for name, r in (("W", "{w}"), ("U", "{o}"), ("V", "{v}")):
        code("""
  lwa %s, [sp, {%sAT}]
  lwa {t}, [sp, {%sY}]
  mul {t}, {t}, {y}
  add %s, %s, {t}
  lwa {t}, [sp, {%sX}]
  mul {t}, {t}, {x}
  add %s, %s, {t}
""" % (r, name, name, r, r, name, r, r), **n)
        if name == "W":
            code("""
  asr {w}, {w}, 9
  or {w}, {w}, 1
  add {t}, r0, -1
  divu {w}, {t}, {w}
""", **n)
    code("""
  lwa {t}, [sp, {COARSE}]
  mulhu {o}, {o}, {w}
  lsr {o}, {o}, {t}
  lsl {o}, {o}, 16
  mulhu {v}, {v}, {w}
  lsr {v}, {v}, {t}
  add {o}, {o}, {v}
""", **n)


code("  swa {stop}, [sp, {STOP}]", **W)
value(R["q"], "Q", R["dq"])
code("""
  # Pass over what is hidden before any texel is looked for.
  mul {deep}, {y}, 320
  add {deep}, {deep}, {x}
  lsl {deep}, {deep}, 1
  lwa {t}, [sp, {DEEP}]
  add {deep}, {deep}, {t}
  lwa {t}, [sp, {FLAGS}]
  and {t}, {t}, 32
  lsl {t}, {t}, 5
  add {q}, {q}, {t}
paint.scan:
  lsr {t}, {q}, 10
  lda {u}, [{deep}]
  cmp {t}, {u}
  bg paint.seen
  add {q}, {q}, {dq}
  add {deep}, {deep}, 2
  add {x}, {x}, 1
  add {left}, {left}, -1
  bnz paint.scan
  br paint.after
paint.seen:
  swa r0, [sp, {FRESH}]
""", **W)
texels(R["uv"], W["x"])
code("""
paint.run:
  # Up to sixteen pixels from x. A last, shorter piece takes its texels
  # from its last pixel, so that nothing outside the face is asked for.
  add {a}, r0, 16
  add {v}, {x}, {a}
  cmp {left}, {a}
  bg paint.long
  add {a}, {left}, -1
  mov {v}, {stop}
paint.long:
  swa {v}, [sp, {X}]
  mov {duv}, r0
  add {v}, {x}, {a}
  cmp {a}, r0
  bz paint.single
""", **W)
texels("r22", W["v"])
code("""
  swa {u}, [sp, {NEXT}]
  # The same texel at both ends, and a light that hardly moves?
  lwa {t}, [sp, {STILL}]
  cmp {t}, r0
  bz paint.moving
  cmp {a}, 6
  bg paint.moving
  lsr {t0}, {uv}, {su}
  lsr {t}, {uv}, {sv}
  and {t}, {t}, {mv}
  or {t0}, {t0}, {t}
  lsr {t}, {u}, {su}
  lsr {v}, {u}, {sv}
  and {v}, {v}, {mv}
  or {t}, {t}, {v}
  cmp {t}, {t0}
  bz still.run
paint.moving:
  lsr {t}, {u}, 16
  lsr {v}, {uv}, 16
  sub {t}, {t}, {v}
  div {t}, {t}, {a}
  lsl {t}, {t}, 16
  tncd {u}, {u}
  tncd {v}, {uv}
  sub {u}, {u}, {v}
  div {u}, {u}, {a}
  add {duv}, {t}, {u}
paint.single:
  add {a}, r0, 16
  cmp {left}, {a}
  cmovg {left}, {a}
""", **W)
value(R["q"], "Q", R["dq"])
value(R["rb"], "B", None)
value(R["n3"], "R", None)
value(R["g"], "H", None)
code("""
  asr {rb}, {rb}, 7
  lsl {rb}, {rb}, 20
  asr {n3}, {n3}, 7
  add {rb}, {rb}, {n3}
  lsl {g}, {g}, 3
""", **W)
begin()
code("""
paint.ran:
  lwa {x}, [sp, {X}]
  lwa {stop}, [sp, {STOP}]
  sub {left}, {stop}, {x}
  ble paint.after
  lwa {uv}, [sp, {NEXT}]
  lwa {y}, [sp, {ROW}]
  br paint.run
""", **W)
onward("paint.after", "paint.slope")

# A run of one texel in one light. t0 holds the texel's number.
C = dict(W, at="r1", same="r23", col="r2", red="r4", blue="r8", green="r10", w="r22", p="r24", c="r27", d="bp", e="r6")
code("""
still.run:
  lwa {t}, [sp, {FRESH}]
  cmp {x}, {t}
  bge still.mix
  lwa {t}, [sp, {HELD}]
  cmp {same}, {t}
  bz still.mixed
still.mix:
  # Its four colours, as they are half way to where they end.
  swa {same}, [sp, {HELD}]
  lwa {t}, [sp, {STILL}]
  add {w}, {x}, {t}
  swa {w}, [sp, {FRESH}]
  lsr {t}, {t}, 1
  add {col}, {x}, {t}
  add {w}, {stop}, -1
  cmp {col}, {w}
  cmovg {col}, {w}
  add {same}, {same}, {map}
  lba {same}, [{same}]
  lsl {same}, {same}, 2
  add {same}, {same}, {ink}
  lwa {same}, [{same}]
""", **C)
for name, o in (("B", "red"), ("R", "blue"), ("H", "green")):
    code("""
  lwa {o}, [sp, {%sAT}]
  lwa {t}, [sp, {%sY}]
  mul {t}, {t}, {y}
  add {o}, {o}, {t}
  lwa {t}, [sp, {%sX}]
  mul {t}, {t}, {col}
  add {o}, {o}, {t}
""" % (name, name, name), **dict(C, o=C[o]))
code("""
  asr {red}, {red}, 7
  lsl {red}, {red}, 20
  asr {blue}, {blue}, 7
  add {red}, {red}, {blue}
  lsl {green}, {green}, 3
  and {p}, {y}, 3
  lsl {p}, {p}, 5
  lwa {t}, [sp, {PHASE}]
  add {p}, {p}, {t}
""", **C)
for i in range(4):
    code("""
  lwa {t}, [{p}, %d]
  lwa {at}, [{p}, %d]
  add {w}, {red}, {t}
  and {w}, {w}, {rbs}
  or {w}, {w}, {same}
  add {t}, {green}, {t}
  and {t}, {t}, {gs}
  or {w}, {w}, {t}
  lsl {c}, {w}, 20
  lsr {c}, {c}, 22
  add {c}, {c}, {at}
  lba {c}, [{c}]
  lsl {d}, {w}, 10
  lsr {d}, {d}, 22
  add {d}, {d}, {at}
  lba {d}, [{d}]
  lsl {d}, {d}, 16
  or {c}, {c}, {d}
  lsr {w}, {w}, 22
  add {w}, {w}, {at}
  lba {w}, [{w}]
  lsl {w}, {w}, 8
  or {c}, {c}, {w}
  cmp {keep}, r0
  bz still.clear%d
  mul {c}, {c}, {keep}
  add {c}, {c}, {air}
  lsr {c}, {c}, 4
  lwa {d}, [sp, {BYTES}]
  and {c}, {c}, {d}
still.clear%d:
  lwa {d}, [sp, {FLAGS}]
  and {d}, {d}, 32
  bnz still.tint%d
  lsr {d}, {c}, 12
  or {c}, {c}, {d}
  br still.keep%d
still.tint%d:
  lwa {d}, [sp, {OPACITY}]
  mul {c}, {c}, {d}
  movi {d}, 0x080808
  add {c}, {c}, {d}
still.keep%d:
  swa {c}, [sp, {FOUR%d}]
""" % (4 * i, 16 + 4 * (i & 1), i, i, i, i, i, i, i), **C)
code("""
still.mixed:
  add {t}, r0, 16
  cmp {left}, {t}
  cmovg {left}, {t}
""", **C)
value(R["q"], "Q", R["dq"])
code("""
  mul {t}, {y}, 320
  lsr {u}, {x}, 2
  lsl {u}, {u}, 2
  add {t}, {t}, {u}
  lsl {t}, {t}, 1
  lwa {pic}, [sp, {PIC}]
  add {pic}, {pic}, {t}
  lwa {deep}, [sp, {DEEP}]
  add {deep}, {deep}, {t}
  and {a}, {x}, 3
  adpc {c}, still.pixel0
  adpc {t}, still.pixel1
  lwa {b}, [sp, {FLAGS}]
  and {b}, {b}, 32
  bz still.solid
  # Glass: one more in the depth lets it lie flush with a solid.
  adpc {c}, still.pane0
  adpc {t}, still.pane1
  add {q}, {q}, 1024
  lwa {uv}, [sp, {BYTES}]
  lwa {duv}, [sp, {THROUGH}]
still.solid:
  sub {t}, {t}, {c}
  mul {a}, {a}, {t}
  add {a}, {a}, {c}
  lwa {n0}, [sp, {FOUR0}]
  lwa {n1}, [sp, {FOUR1}]
  lwa {n2}, [sp, {FOUR2}]
  lwa {n3}, [sp, {FOUR3}]
  jmp {a}
""", **W)
for i in range(4):
    code("""
still.pixel%d:
  lsr {a}, {q}, 10
  lda {b}, [{deep}, %d]
  cmp {a}, {b}
  ble still.next%d
  sda {a}, [{deep}, %d]
  sda {n%d}, [{pic}, %d]
still.next%d:
  add {left}, {left}, -1
  bz paint.ran
  add {q}, {q}, {dq}
""" % (i, 2 * i, i, 2 * i, i, 2 * i, i), **R)
code("""
  add {pic}, {pic}, 8
  add {deep}, {deep}, 8
  br still.pixel0
""", **R)
for i in range(4):
    code("""
still.pane%d:
  lsr {a}, {q}, 10
  lda {b}, [{deep}, %d]
  cmp {a}, {b}
  ble still.after%d
  lda {a}, [{pic}, %d]
  lsl {b}, {a}, 12
  or {a}, {a}, {b}
  and {a}, {a}, {uv}
  mul {a}, {a}, {duv}
  add {a}, {a}, {n%d}
  lsr {a}, {a}, 4
  and {a}, {a}, {uv}
  lsr {b}, {a}, 12
  or {a}, {a}, {b}
  sda {a}, [{pic}, %d]
still.after%d:
  add {left}, {left}, -1
  bz paint.ran
  add {q}, {q}, {dq}
""" % (i, 2 * i, i, 2 * i, i, 2 * i, i), **R)
code("""
  add {pic}, {pic}, 8
  add {deep}, {deep}, 8
  br still.pane0
""", **R)

# The end of a run goes back to wherever it came from.
code("""
paint.done:
  lwa {a}, [sp, {RET}]
  jmp {a}
""", **R)
for kind in ("full", "haze", "pane", "soft"):
    out.append("  # %s" % {"full": "Clear air: r3 pixels, r1 and r2 where column 0 of these four would be.",
                          "haze": "The same with haze: a colour in three bytes, r25 and r26.",
                          "pane": "Glass in clear air.",
                          "soft": "Glass, skins with holes, with or without haze."}[kind])
    for i in range(4):
        pixel(kind, i)
    code("""
  add {pic}, {pic}, 8
  add {deep}, {deep}, 8
  br paint.%s0
""" % kind, **R)

# ---- Small faces ----

N = dict(pic="r1", deep="r2", left="r3", q="r4", dq="r5", uv="r6", duv="r7", light="r8", speck="r9", leftx="r10", rightx="r11",
         map="r12", ink="r13", su="r14", sv="r15", mv="r16", fields="r17", qrow="r18", uvrow="r19", picrow="r20",
         deeprow="r21", specks="r22", rows="r23", x="r24", keep="r25", air="r26", a="r27", b="ra", c="bp")
M = dict(R, tri="r1", first="r2", end="r3", ca="r4", cb="r5", cc="r6", t="r7", u="r8", flags="r10", ax="r9", ay="r11",
         xb="r18", yb="r19", xc="r20", yc="r21", area="r22", fx="r23", fy="r24", v="r27", w="ra", z="bp", light="r4",
         leftx="r10", rightx="r11", fields="r17")
code("""

# A face of a few pixels: r1 struct Triangle, rows r2 to r3, r10 flags,
# skin and haze as for the others. Along its rows:
""")
table(N)
code("""
small.face:
  lwa {ca}, [{tri}, 12]
  lwa {cb}, [{tri}, 16]
  lwa {cc}, [{tri}, 20]
  lwa {t}, [{ca}]
  sxtd {ax}, {t}
  asr {ay}, {t}, 16
  lwa {t}, [{cb}]
  sxtd {xb}, {t}
  asr {yb}, {t}, 16
  sub {xb}, {xb}, {ax}
  sub {yb}, {yb}, {ay}
  lwa {t}, [{cc}]
  sxtd {xc}, {t}
  asr {yc}, {t}, 16
  sub {xc}, {xc}, {ax}
  sub {yc}, {yc}, {ay}
  mul {area}, {xb}, {yc}
  mul {t}, {xc}, {yb}
  sub {area}, {area}, {t}
  and {t}, {ax}, 15
  sub {fx}, {t}, 8
  lsl {t}, {first}, 4
  add {t}, {t}, 8
  sub {fy}, {t}, {ay}
  # Nearness, 1024 to one of the depth buffer, at column 0.
  lwa {u}, [{ca}, 4]
  lwa {v}, [{cb}, 4]
  lwa {w}, [{cc}, 4]
  sub {v}, {v}, {u}
  sub {w}, {w}, {u}
  mul {z}, {v}, {yc}
  mul {t}, {w}, {yb}
  sub {z}, {z}, {t}
  lsl {z}, {z}, 7
  div {z}, {z}, {area}
  lsl {z}, {z}, 3
  mul {w}, {w}, {xb}
  mul {v}, {v}, {xc}
  sub {w}, {w}, {v}
  lsl {w}, {w}, 7
  div {w}, {w}, {area}
  lsl {w}, {w}, 3
  lsl {u}, {u}, 10
  mul {t}, {z}, {fx}
  add {u}, {u}, {t}
  mul {t}, {w}, {fy}
  add {u}, {u}, {t}
  asr {u}, {u}, 4
  asr {t}, {ax}, 4
  mul {t}, {t}, {z}
  sub {u}, {u}, {t}
  swa {u}, [sp, {QAT}]
  swa {w}, [sp, {QY}]
  swa {z}, [sp, {DQ}]
  # One light: half of the middle corner and a quarter of the others.
  add {t}, r0, 8
  add {u}, r0, 12
  and {v}, {flags}, 8
  cmovnz {t}, {u}
  add {ca}, {ca}, {t}
  lwa {ca}, [{ca}]
  add {cb}, {cb}, {t}
  lwa {cb}, [{cb}]
  add {cc}, {cc}, {t}
  lwa {cc}, [{cc}]
  movi {fields}, 0x1ff7fdff
  add {light}, {ca}, {cc}
  lsr {light}, {light}, 1
  and {light}, {light}, {fields}
  add {light}, {light}, {cb}
  lsl {light}, {light}, 2
  and {v}, {flags}, 16
  bz small.dark
  movi {light}, %d
small.dark:
  # Both sides as they run in 65536ths of a pixel, rounded at centres.
  lsl {cb}, {xc}, 16
  div {cb}, {cb}, {yc}
  mul {cc}, {fy}, {cb}
  asr {cc}, {cc}, 4
  lsl {t}, {ax}, 12
  add {cc}, {cc}, {t}
  movi {u}, 32767
  add {cc}, {cc}, {u}
  add {v}, {ay}, {yb}
  add {v}, {v}, 7
  asr {v}, {v}, 4
  cmp {v}, {end}
  bge small.upper
  sub {w}, {xc}, {xb}
  lsl {w}, {w}, 16
  sub {z}, {yc}, {yb}
  div {w}, {w}, {z}
  mov {z}, {first}
  cmp {z}, {v}
  cmovl {z}, {v}
  lsl {z}, {z}, 4
  add {z}, {z}, 8
  sub {z}, {z}, {ay}
  sub {z}, {z}, {yb}
  mul {z}, {z}, {w}
  asr {z}, {z}, 4
  add {t}, {ax}, {xb}
  lsl {t}, {t}, 12
  add {z}, {z}, {t}
  add {z}, {z}, {u}
  cmp {first}, {v}
  bge small.sides
  swa {z}, [sp, {KNEEX}]
  swa {w}, [sp, {KNEES}]
  sub {t}, {end}, {v}
  swa {t}, [sp, {MORE}]
  mov {end}, {v}
small.upper:
  lsl {w}, {xb}, 16
  div {w}, {w}, {yb}
  mul {z}, {fy}, {w}
  asr {z}, {z}, 4
  lsl {t}, {ax}, 12
  add {z}, {z}, {t}
  add {z}, {z}, {u}
small.sides:
  sub {t}, {end}, {first}
  swa {t}, [sp, {ROWS}]
  swa {area}, [sp, {SHORT}]
  cmp {area}, r0
  bl small.leftward
  mov {leftx}, {cc}
  swa {cb}, [sp, {LEFTS}]
  mov {rightx}, {z}
  swa {w}, [sp, {RIGHTS}]
  br small.texels
small.leftward:
  mov {leftx}, {z}
  swa {w}, [sp, {LEFTS}]
  mov {rightx}, {cc}
  swa {cb}, [sp, {RIGHTS}]
small.texels:
""" % (487 * 0x100401 * 2 * 4), **M)
K = dict(M, pair="r5", last="r6", fine="r7", t="r1", at="r8", db="r27", dc="ra", x="bp")
for name, shift in (("U", 0), ("V", 8)):
    code("""
  lwa {pair}, [{tri}, 4]
  lwa {last}, [{tri}, 8]
  lwa {fine}, [sp, {FINE}]
  add {fine}, {fine}, 4
""" if name == "U" else "", **K)
    code(("""
  tncb {at}, {pair}
  lsr {db}, {pair}, 16
  tncb {db}, {db}
  tncb {dc}, {last}
""" if name == "U" else """
  lsl {at}, {pair}, 16
  lsr {at}, {at}, 24
  lsr {db}, {pair}, 24
  lsl {dc}, {last}, 16
  lsr {dc}, {dc}, 24
""") + """
  sub {db}, {db}, {at}
  sub {dc}, {dc}, {at}
  mul {x}, {db}, {yc}
  mul {t}, {dc}, {yb}
  sub {x}, {x}, {t}
  lsl {x}, {x}, {fine}
  div {x}, {x}, {area}
  mul {dc}, {dc}, {xb}
  mul {db}, {db}, {xc}
  sub {dc}, {dc}, {db}
  lsl {dc}, {dc}, {fine}
  div {dc}, {dc}, {area}
  lsl {at}, {at}, 1
  add {at}, {at}, 1
  add {t}, {fine}, -1
  lsl {at}, {at}, {t}
  mul {t}, {x}, {fx}
  add {at}, {at}, {t}
  mul {t}, {dc}, {fy}
  add {at}, {at}, {t}
  asr {at}, {at}, 4
""", **K)
    if name == "U":
        code("""
  lsl {x}, {x}, 16
  swa {x}, [sp, {UX}]
  lsl {dc}, {dc}, 16
  swa {dc}, [sp, {UY}]
  lsl {at}, {at}, 16
  swa {at}, [sp, {UAT}]
""", **K)
code("""
  lwa {t}, [sp, {UY}]
  add {dc}, {dc}, {t}
  swa {dc}, [sp, {UVY}]
  lwa {t}, [sp, {UX}]
  add {duv}, {x}, {t}
  lwa {t}, [sp, {UAT}]
  add {at}, {at}, {t}
  asr {ax}, {ax}, 4
  mul {t}, {ax}, {duv}
  sub {uvrow}, {at}, {t}
  mov {newlight}, {light}
  lwa {dq}, [sp, {DQ}]
  lwa {qrow}, [sp, {QAT}]
  mul {t}, {first}, 640
  lwa {picrow}, [sp, {PIC}]
  add {picrow}, {picrow}, {t}
  lwa {deeprow}, [sp, {DEEP}]
  add {deeprow}, {deeprow}, {t}
  and {t}, {first}, 3
  lsl {t}, {t}, 7
  lwa {specks}, [sp, {SPECK}]
  add {specks}, {specks}, {t}
  lwa {rows}, [sp, {ROWS}]
  movi {fields}, 0xf83e0f80
""", **dict(K, uvrow=N["uvrow"], newlight=N["light"], qrow=N["qrow"], picrow=N["picrow"], deeprow=N["deeprow"],
            specks=N["specks"], rows=N["rows"]))
N.update({n: 4 * i for i, n in enumerate(SLOTS)})
code("""
small.row:
  asr {x}, {leftx}, 16
  asr {left}, {rightx}, 16
  sub {left}, {left}, {x}
  ble small.down
  mul {q}, {x}, {dq}
  add {q}, {q}, {qrow}
  mul {uv}, {x}, {duv}
  add {uv}, {uv}, {uvrow}
  and {speck}, {x}, 3
  lsl {speck}, {speck}, 3
  add {speck}, {speck}, {specks}
  lsl {x}, {x}, 1
  add {pic}, {x}, {picrow}
  add {deep}, {x}, {deeprow}
  cmp {keep}, r0
  bnz small.haze
""", **N)
for kind in ("full", "haze"):
    n = dict(N, kind=kind)
    code("""
small.{kind}:
  lsr {a}, {q}, 10
  lda {b}, [{deep}]
  cmp {a}, {b}
  ble small.{kind}.next
  sda {a}, [{deep}]
  lsr {a}, {uv}, {su}
  lsr {b}, {uv}, {sv}
  and {b}, {b}, {mv}
  or {a}, {a}, {b}
  add {a}, {a}, {map}
  lba {a}, [{a}]
  lsl {a}, {a}, 2
  add {a}, {a}, {ink}
  lwa {a}, [{a}]
  lwa {b}, [{speck}]
  add {b}, {b}, {light}
  and {b}, {b}, {fields}
  or {a}, {a}, {b}
  lwa {x}, [{speck}, 4]
  lsl {b}, {a}, 20
  lsr {b}, {b}, 22
  add {b}, {b}, {x}
  lba {b}, [{b}]
  lsl {c}, {a}, 10
  lsr {c}, {c}, 22
  add {c}, {c}, {x}
  lba {c}, [{c}]
  lsr {a}, {a}, 22
  add {a}, {a}, {x}
  lba {a}, [{a}]
  lsl {a}, {a}, 8
  or {b}, {b}, {a}
""", **n)
    code("""
  lsl {c}, {c}, 4
  or {b}, {b}, {c}
  sda {b}, [{pic}]
""" if kind == "full" else """
  lsl {c}, {c}, 16
  or {b}, {b}, {c}
  mul {b}, {b}, {keep}
  add {b}, {b}, {air}
  lsr {b}, {b}, 4
  lwa {a}, [sp, {BYTES}]
  and {b}, {b}, {a}
  lsr {c}, {b}, 12
  or {b}, {b}, {c}
  sda {b}, [{pic}]
""", **n)
    code("""
small.{kind}.next:
  add {q}, {q}, {dq}
  add {uv}, {uv}, {duv}
  add {pic}, {pic}, 2
  add {deep}, {deep}, 2
  add {speck}, {speck}, 8
  add {left}, {left}, -1
  bnz small.{kind}
""", **n)
    if kind == "full":
        out.append("  br small.down")
code("""
small.down:
  lwa {a}, [sp, {LEFTS}]
  add {leftx}, {leftx}, {a}
  lwa {a}, [sp, {RIGHTS}]
  add {rightx}, {rightx}, {a}
  lwa {a}, [sp, {QY}]
  add {qrow}, {qrow}, {a}
  lwa {a}, [sp, {UVY}]
  add {uvrow}, {uvrow}, {a}
  add {picrow}, {picrow}, 640
  add {deeprow}, {deeprow}, 640
  add {specks}, {specks}, 128
  add {rows}, {rows}, -1
  bnz small.row
  # The rows below the knee, if there are any.
  lwa {rows}, [sp, {MORE}]
  cmp {rows}, r0
  bz band.next
  swa r0, [sp, {MORE}]
  lwa {a}, [sp, {KNEEX}]
  lwa {b}, [sp, {KNEES}]
  lwa {c}, [sp, {SHORT}]
  cmp {c}, r0
  bl small.turned
  mov {rightx}, {a}
  swa {b}, [sp, {RIGHTS}]
  br small.row
small.turned:
  mov {leftx}, {a}
  swa {b}, [sp, {LEFTS}]
  br small.row
""", **N)


# ---- Light ----


def glare(n):
    """Add {col} times {alpha} sixteenths to the pixel, a byte for each channel, full where a channel overflows."""
    code("""
  mul {alpha}, {alpha}, {col}
  add {alpha}, {alpha}, {round}
  lsr {alpha}, {alpha}, 4
  and {alpha}, {alpha}, {low}
  lda {t}, [{pic}]
  lsl {u}, {t}, 12
  or {t}, {t}, {u}
  and {t}, {t}, {low}
  add {alpha}, {alpha}, {t}
  and {t}, {alpha}, {high}
  lsr {u}, {t}, 4
  sub {t}, {t}, {u}
  or {alpha}, {alpha}, {t}
  and {alpha}, {alpha}, {low}
  lsr {t}, {alpha}, 12
  or {alpha}, {alpha}, {t}
  sda {alpha}, [{pic}]
""", **n)


CONST = """
  movi {low}, 0x0f0f0f
  movi {high}, 0x101010
  movi {round}, 0x080808
"""

J = dict(line="r1", y="r2", end="r3", roots="r4", dx="r5", dy="r6", length="r7", wide="r8", taper="r9", near="r10", slant="r11",
         thin="r12", col="r13", low="r14", high="r15", round="r16", pic="r17", deep="r18", left="r19", along="r20", side="r21",
         right="r22", steep="r23", alpha="r24", t="r25", u="r26", pos="r27", w="ra", dist="bp")
code("""

# A stroke of light, as in glow.c: r1 struct Line, r2 first row, r3 end,
# r4 square roots of the numbers below 4096. It adds to the picture where
# nothing is nearer and leaves the depth alone.
""")
table(J)
code("""
.global beam
beam:
""")
enter()
code("""
  lwa {dx}, [{line}, 8]
  lwa {dy}, [{line}, 12]
  lwa {length}, [{line}, 16]
  lwa {wide}, [{line}, 20]
  add {wide}, {wide}, 8
  lwa {near}, [{line}, 28]
  lwa {thin}, [{line}, 60]
  sub {thin}, {thin}, 16
  lwa {col}, [{line}, 64]
  lwa {taper}, [{line}, 72]
  lwa {slant}, [{line}, 76]
""" + CONST + """
beam.row:
  # The interval that both round ends and the width can reach.
  lsl {t}, {y}, 4
  add {t}, {t}, 8
  lwa {u}, [{line}, 4]
  sub {t}, {t}, {u}
  lwa {left}, [{line}, 36]
  lwa {right}, [{line}, 40]
  lwa {u}, [{line}, 52]
  cmp {u}, r0
  bz beam.interval
  mul {w}, {t}, {dx}
  div {w}, {w}, {dy}
  lwa {pos}, [{line}]
  add {w}, {w}, {pos}
  sub {pos}, {w}, {u}
  asr {pos}, {pos}, 4
  cmp {pos}, {left}
  cmovg {left}, {pos}
  add {w}, {w}, {u}
  asr {w}, {w}, 4
  add {w}, {w}, 1
  cmp {w}, {right}
  cmovl {right}, {w}
beam.interval:
  sub {right}, {right}, {left}
  ble beam.down
  mul {pic}, {y}, 320
  add {pic}, {pic}, {left}
  lsl {pic}, {pic}, 1
  lw {deep}, [g_deep]
  add {deep}, {deep}, {pic}
  lw {u}, [g_pic]
  add {pic}, {pic}, {u}
  lsl {u}, {left}, 4
  add {u}, {u}, 8
  lwa {w}, [{line}]
  sub {u}, {u}, {w}
  mul {along}, {u}, {dx}
  mul {w}, {t}, {dy}
  add {along}, {along}, {w}
  mul {side}, {t}, {dx}
  mul {w}, {u}, {dy}
  sub {side}, {side}, {w}
  mov {left}, {right}
  lsl {right}, {dx}, 4
  lsl {steep}, {dy}, 4
beam.pixel:
  asr {t}, {along}, 10
  mov {pos}, {t}
  cmp {pos}, r0
  cmovl {pos}, r0
  cmp {pos}, {length}
  cmovg {pos}, {length}
  mul {w}, {pos}, {taper}
  asr {w}, {w}, 16
  add {w}, {w}, {wide}
  asr {u}, {side}, 10
  sub {dist}, r0, {u}
  cmovs {dist}, {u}
  cmp {dist}, {w}
  bge beam.next
  sub {t}, {t}, {pos}
  bz beam.depth
  mul {t}, {t}, {t}
  mul {u}, {dist}, {dist}
  add {t}, {t}, {u}
  mul {u}, {w}, {w}
  cmp {t}, {u}
  bge beam.next
  lsr {u}, {t}, 12
  bnz beam.wide
  add {t}, {t}, {roots}
  lba {dist}, [{t}]
  br beam.depth
beam.wide:
  lsr {t}, {t}, 4
  add {t}, {t}, {roots}
  lba {dist}, [{t}]
  lsl {dist}, {dist}, 2
beam.depth:
  mul {t}, {pos}, {slant}
  asr {t}, {t}, 8
  add {t}, {t}, {near}
  lda {u}, [{deep}]
  cmp {t}, {u}
  bl beam.next
  sub {t}, {w}, {dist}
  add {alpha}, r0, 16
  cmp {t}, {alpha}
  cmovl {alpha}, {t}
  mul {alpha}, {alpha}, {thin}
  asr {alpha}, {alpha}, 4
  mul {alpha}, {alpha}, {t}
  div {alpha}, {alpha}, {w}
""", **J)
glare(J)
code("""
beam.next:
  add {along}, {along}, {right}
  sub {side}, {side}, {steep}
  add {pic}, {pic}, 2
  add {deep}, {deep}, 2
  add {left}, {left}, -1
  bnz beam.pixel
beam.down:
  add {y}, {y}, 1
  cmp {y}, {end}
  bl beam.row
""", **J)
leave()

H = dict(spot="r1", y="r2", end="r3", fall="r4", roots="r5", x="r6", mid="r7", radius="r8", near="r9", inverse="r10", col="r11",
         low="r12", high="r13", round="r14", pic="r15", deep="r16", left="r17", right="r18", dx="r19", dy="r20", step="r21",
         alpha="r22", t="r23", u="r24", v="r25")
code("""

# A round light or a ring, as in glow.c: r1 struct Spot, r2 first row,
# r3 end, r4 sixteenths by the squared radius, r5 square roots.
""")
table(H)
code("""
.global halo
halo:
""")
enter()
code("""
  lwa {x}, [{spot}]
  lwa {mid}, [{spot}, 4]
  lwa {radius}, [{spot}, 8]
  lwa {near}, [{spot}, 28]
  lwa {col}, [{spot}, 44]
  movi {inverse}, 65536
  div {inverse}, {inverse}, {radius}
  lsl {step}, {inverse}, 4
""" + CONST + """
halo.row:
  lsl {dy}, {y}, 4
  add {dy}, {dy}, 8
  sub {dy}, {dy}, {mid}
  mul {dy}, {dy}, {inverse}
  asr {dy}, {dy}, 10
  mul {dy}, {dy}, {dy}
  movi {t}, 4095
  sub {t}, {t}, {dy}
  bs halo.down
  # Half of the chord, from the root of what is left of the radius.
  add {t}, {t}, {roots}
  lba {t}, [{t}]
  mul {t}, {t}, {radius}
  add {t}, {t}, 64
  asr {t}, {t}, 6
  lwa {left}, [{spot}, 20]
  sub {u}, {x}, {t}
  add {u}, {u}, 7
  asr {u}, {u}, 4
  cmp {u}, {left}
  cmovg {left}, {u}
  lwa {right}, [{spot}, 24]
  add {u}, {x}, {t}
  add {u}, {u}, 7
  asr {u}, {u}, 4
  cmp {u}, {right}
  cmovl {right}, {u}
  sub {right}, {right}, {left}
  ble halo.down
  lsl {dx}, {left}, 4
  add {dx}, {dx}, 8
  sub {dx}, {dx}, {x}
  mul {dx}, {dx}, {inverse}
  mul {pic}, {y}, 320
  add {pic}, {pic}, {left}
  lsl {pic}, {pic}, 1
  lw {deep}, [g_deep]
  add {deep}, {deep}, {pic}
  lw {u}, [g_pic]
  add {pic}, {pic}, {u}
halo.pixel:
  lda {t}, [{deep}]
  cmp {t}, {near}
  bg halo.next
  asr {t}, {dx}, 10
  mul {t}, {t}, {t}
  add {t}, {t}, {dy}
  lsr {t}, {t}, 6
  cmp {t}, 64                # whether 64 <= t
  ble halo.next
  add {t}, {t}, {fall}
  lba {alpha}, [{t}]
  cmp {alpha}, r0
  bz halo.next
""", **H)
glare(H)
code("""
halo.next:
  add {dx}, {dx}, {step}
  add {pic}, {pic}, 2
  add {deep}, {deep}, 2
  add {right}, {right}, -1
  bnz halo.pixel
halo.down:
  add {y}, {y}, 1
  cmp {y}, {end}
  bl halo.row
""", **H)
leave()

print("\n".join(out))
