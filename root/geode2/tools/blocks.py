"""The blocks of GEODE 2: the one list that everything else is made from.

The game (blocks.h, blocks.c), the pictures (gen_textures.py) and the worlds
(worldkit) all read BLOCKS. A block's number is its place in the list, and saved
games and world files hold numbers: add new blocks at the end of their group's
spare places or at the end of the list, never in between.

    python3 tools/blocks.py        writes ../blocks.h and ../blocks.c

How a block is described:

    B(name, dig, top[, side[, bottom]], ...)

dig is how hard it is: "soft", "wood", "stone", "old" (what people built: from the
second pick on), "hard" (the third pick), "shell" (never), or "none" (not a thing one
digs: water, a root). top, side and bottom name pictures; side is top if it is left
out, bottom is top. A picture is 32 x 32 texels and covers two blocks each way, so
that a wall does not repeat with every block; one whose name begins with "=" is
16 x 16 and the same on every block, for machines and other things that are one
block large.

    light=(strength, hue)   what it gives off: strength 1..31 is about the radius in
                            blocks, hue is one of HUES
    glow=hue                its picture has texels that shine by themselves in that
                            hue as far as the world's light is awake (crystals), or
                            always, with glow="own"
    flags                   any of: liquid, climb, loose (falls when nothing is under
                            it), burns, clear (light goes through), live (the block
                            simulation looks at it), part (belongs to a circuit),
                            still (not to be had: it does not go into the pocket),
                            cut (its picture has holes: texels of colour 0 are not
                            there; in the other clear blocks what is not a hole is
                            see-through, half and half),
                            thin (looks solid, but light goes past it: roots, lamps
                            and what else comes and goes often)
    gives=name              what one has in the pocket after digging it, if not itself
"""
import os

# The colours light can have. The numbers are those of the shade tables.
HUES = ["warm", "green", "blue", "white", "yellow", "violet", "red", "opal",
        "teal", "amber", "rose", "moon", "sun", "lime", "ice", "dusk"]
DIGS = ["none", "soft", "wood", "stone", "old", "hard", "shell"]
FLAGS = ["solid", "liquid", "climb", "loose", "burns", "clear", "live", "part", "still", "cut", "thin"]

BLOCKS = []
SPARES = 0


class Block:
    """One line of the list."""


def B(name, dig, top="", side=None, bottom=None, light=None, glow=None, flags="", gives=None):
    """Add a block to the list."""
    b = Block()
    b.name, b.dig, b.top = name, dig, top
    b.side = top if side is None else side
    b.bottom = top if bottom is None else bottom
    b.light, b.glow, b.gives = light, glow, gives
    b.flags = set(flags.split())
    if name != "air" and "liquid" not in b.flags:
        b.flags.add("solid")
    b.number = len(BLOCKS)
    assert dig in DIGS and b.flags <= set(FLAGS), name
    BLOCKS.append(b)


def spare(n):
    """Places for blocks to come, so that the numbers behind them stay."""
    global SPARES
    for _ in range(n):
        SPARES += 1
        B("spare%d" % SPARES, "none", "=missing")


# ---- nothing, and what flows ----
B("air", "none")
B("water", "none", "water", light=None, flags="liquid live clear")
B("fall", "none", "water", "fall", "water", flags="liquid live clear")
B("lava", "none", "lava", light=(12, "red"), glow="own", flags="liquid")
spare(4)

# ---- the rind of the geodes: agate in bands, one colour for each, never dug ----
for hue in ("green", "blue", "white", "yellow", "violet", "red", "opal", "black"):
    B("rind_" + hue, "shell", "rind_" + hue, flags="still")
B("rind_sky", "shell", "rind_sky", flags="still")
spare(3)

# ---- the crystals on it: asleep they are dark glass; their glow is the world's light ----
for hue in ("green", "blue", "white", "yellow", "violet", "red", "opal", "black"):
    B("crystal_" + hue, "stone", "crystal_" + hue, glow=hue)
B("star", "shell", "star", light=(8, "ice"), glow="own", flags="still")
B("star_out", "shell", "star_out", flags="still")
spare(2)

# ---- the island ----
B("grass", "soft", "grass_top", "grass_side", "dirt")
B("dirt", "soft", "dirt")
B("stone", "stone", "stone")
B("sand", "soft", "sand", flags="loose")
B("gravel", "soft", "gravel", flags="loose")
B("snow", "soft", "snow")
B("snowy_grass", "soft", "snow", "snow_side", "dirt")
B("cliff", "stone", "cliff_top", "cliff")
B("log", "wood", "=log_top", "log", "=log_top", flags="burns")
B("leaves", "soft", "leaves", flags="burns climb")
B("pine", "soft", "pine", flags="burns climb")
B("clay", "soft", "clay")
B("path", "soft", "path", "dirt", "dirt")
B("meadow", "soft", "meadow_top", "grass_side", "dirt")
spare(2)

# ---- Underwood: a wood under the ground, long dead ----
B("loam", "soft", "loam")
B("moss", "soft", "moss_top", "moss_side", "loam")
B("mudstone", "stone", "mudstone")
B("mossrock", "stone", "mossrock_top", "mossrock", "mudstone")
B("oldroot", "wood", "oldroot_end", "oldroot", "oldroot_end", flags="burns climb")
B("deadwood", "wood", "deadwood_end", "deadwood", "deadwood_end", flags="burns climb")
B("stem", "wood", "stem_top", "stem", "stem_top", flags="burns climb")
B("cap_red", "wood", "cap_red", "cap_red", "gills", flags="burns")
B("cap_blue", "wood", "cap_blue", "cap_blue", "gills", flags="burns")
B("cap_pale", "wood", "cap_pale", "cap_pale", "gills", flags="burns")
B("humus", "soft", "humus")
B("fern", "soft", "fern", flags="burns climb clear cut")
spare(4)

# ---- the Still Sea: chalk, slate and drowned streets ----
B("chalk", "stone", "chalk")
B("slate", "stone", "slate_top", "slate")
B("seabed", "soft", "seabed", flags="loose")
B("coral_red", "stone", "coral_red")
B("coral_gold", "stone", "coral_gold")
B("coral_dead", "stone", "coral_dead")
B("kelp", "soft", "kelp", flags="climb clear cut")
B("salt", "soft", "salt")
B("barnacle", "stone", "barnacle")
B("tidestone", "stone", "tidestone_top", "tidestone")
spare(4)

# ---- the Drift: pale rock with nothing under it ----
B("cloudstone", "stone", "cloudstone_top", "cloudstone")
B("basalt", "stone", "basalt_top", "basalt")
B("windgrass", "soft", "windgrass_top", "windgrass_side", "cloudstone")
B("blossom", "soft", "blossom", flags="burns climb")
B("palewood", "wood", "=palewood_top", "palewood", "=palewood_top", flags="burns climb")
B("ropework", "wood", "ropework", flags="burns climb clear cut")
B("sailcloth", "soft", "sailcloth", flags="burns")
B("bone", "stone", "bone")
spare(4)

# ---- the Works: iron, brass and soot ----
B("iron", "hard", "iron")
B("rust", "old", "rust")
B("brass", "hard", "brass")
B("grating", "old", "grating", flags="clear cut")
B("soot", "stone", "soot")
B("sootbrick", "old", "sootbrick")
B("pipes", "hard", "pipes_end", "pipes", "pipes_end")
B("gearwall", "hard", "iron", "gearwall", "iron")
B("concrete", "hard", "concrete")
B("slag", "stone", "slag")
B("cable", "old", "cable")
B("dial", "old", "iron", "=dial", "iron")
spare(4)

# ---- the Hush: black glass, velvet dust, old ivory ----
B("nightglass", "stone", "nightglass")
B("felt", "soft", "felt")
B("ivory", "old", "ivory")
B("reed", "old", "=reed_top", "reed", "=reed_top")
B("violetrock", "stone", "violetrock")
B("ash", "soft", "ash", flags="loose")
spare(4)

# ---- what the eight built: the same hand everywhere ----
B("old_brick", "old", "old_brick")
B("old_slab", "old", "old_slab_top", "old_slab")
B("old_pillar", "old", "=old_pillar_top", "old_pillar", "=old_pillar_top")
B("old_tile", "old", "old_tile", "old_slab")
B("old_carved", "old", "old_slab_top", "=old_carved", "old_slab_top")
B("old_roof", "old", "old_roof")
B("old_plaster", "old", "old_plaster")
B("old_window", "old", "old_slab_top", "=old_window", "old_slab_top", light=(5, "warm"), glow="own")
B("old_seal", "hard", "old_slab_top", "=old_seal", "old_slab_top")
B("brink", "wood", "=palewood_top", "basalt", "=palewood_top", flags="climb")   # a kerb, dark in front: there a way breaks off
spare(2)

# ---- to build with ----
B("planks", "wood", "planks", flags="burns")
B("beam", "wood", "=beam_end", "beam", "=beam_end", flags="burns")
B("stonebrick", "stone", "stonebrick")
B("redbrick", "stone", "redbrick")
B("plaster", "stone", "plaster")
B("glass", "stone", "=glass", flags="clear")
B("crate", "wood", "=crate", flags="burns")
B("shelf", "wood", "planks", "=shelf", "planks", flags="burns")
for c in ("white", "red", "orange", "yellow", "green", "blue", "violet", "black"):
    B("cloth_" + c, "soft", "cloth_" + c, flags="burns")
spare(4)

# ---- the living blocks ----
B("seed", "soft", "=seed_top", "=seed_side", "=seed_side", glow="own", flags="live")
B("root", "none", "root_end", "root", "root_end", flags="climb live still thin")
B("glowcap", "soft", "=glowcap_top", "=glowcap_side", "=glowcap_bottom", light=(7, "teal"), glow="own", flags="live thin")
B("lantern", "soft", "=lantern_top", "=lantern", "=lantern_top", light=(14, "warm"), glow="own", flags="thin")
B("spring", "stone", "=spring", light=(5, "blue"), glow="own", flags="live")
B("wheel", "wood", "=wheel_top", "=wheel", "=wheel_top", flags="live part")
B("float", "stone", "=float", light=(4, "moon"), glow="own", flags="live")
B("ballast", "stone", "=ballast")
B("fan", "stone", "=fan_side", "=fan", "=fan_side", flags="live part")
B("helm", "wood", "=helm_top", "=helm", "=helm_side", flags="live")
B("ember", "stone", "=ember", light=(11, "red"), glow="own", flags="live")
B("ice", "stone", "ice", flags="live")
B("blast", "soft", "=blast_top", "=blast", "=blast_top", flags="live part")
B("spark", "old", "=spark_top", "=spark", "=spark_top", light=(6, "yellow"), glow="own", flags="part")
B("wire", "stone", "=wire", flags="part")
B("wire_on", "stone", "=wire_on", glow="own", flags="part", gives="wire")
B("switch", "stone", "=switch", flags="part")
B("switch_on", "stone", "=switch_on", glow="own", flags="part", gives="switch")
B("plate", "stone", "=plate", "=plate_side", "=plate_side", flags="part")
B("plate_on", "stone", "=plate_on", "=plate_side", "=plate_side", glow="own", flags="part", gives="plate")
B("eye", "stone", "=eye", "=eye", "=plate_side", flags="part")
B("eye_on", "stone", "=eye_on", "=eye_on", "=plate_side", glow="own", flags="part", gives="eye")
B("inverter", "stone", "=inverter", flags="part")
B("inverter_on", "stone", "=inverter_on", glow="own", flags="part", gives="inverter")
B("lamp", "stone", "=lamp", flags="part")
B("lamp_on", "stone", "=lamp_on", light=(13, "amber"), glow="own", flags="part", gives="lamp")
B("gate", "hard", "=gate_end", "=gate", "=gate_end", flags="part")
B("mover", "stone", "=mover_front", "=mover_side", "=mover_back", flags="part live")
B("mover_out", "stone", "=mover_back", "=mover_side", "=mover_back", flags="part live still", gives="mover")
B("mover_head", "none", "=mover_front", "=mover_rod", "=mover_front", flags="live still")
B("drill", "stone", "=drill_front", "=mover_side", "=mover_back", flags="part live")
B("glowcap_out", "soft", "=glowcap_out_top", "=glowcap_out_side", "=glowcap_out_bottom", flags="live thin", gives="glowcap")
# The gallery roof and the insulated return from each shop share existing
# pictures. A glowing cable carries a saved sun, never a second circuit.
spare(2)
B("wired_glass", "hard", "=glass", flags="clear", gives="glass")
B("cable_on", "old", "=wire_on", glow="own", gives="cable")
for i in range(8):
    B("bell%d" % i, "stone", "=bell%d" % i, glow="own", flags="live part")
for i in range(4):
    B("brittle%d" % i, "old", "=brittle%d" % i, glow="violet", flags="live clear")

BY_NAME = {b.name: b for b in BLOCKS}
assert len(BY_NAME) == len(BLOCKS) <= 256


def pictures():
    """The names of all pictures, in the order in which they are first used, with
    "=" in front of those that cover one block."""
    out = []
    for b in BLOCKS:
        for name in (b.top, b.side, b.bottom):
            if name and name not in out:
                out.append(name)
    return out


def tiles():
    """Where each picture's 16 x 16 tiles begin: a picture of two blocks each way has
    four, (0, 0), (1, 0), (0, 1), (1, 1) by column and row of blocks."""
    at, out = 0, {}
    for name in pictures():
        out[name] = at
        at += 1 if name[0] == "=" else 4
    return out, at


HEAD = "/* Written by tools/blocks.py from its list. Do not edit. */"


def shows(b):
    """Whether the renderer draws the block as a cube: all but air and water."""
    return b.name not in ("air", "water")


# What the list does not say itself; the renderer's assembly knows the first by its number.
WORKED_OUT = ["opaque", "sky", "rail"]


def flags(b):
    """The block's flags as a number: those of FLAGS, then those of WORKED_OUT:
    "opaque" stops light, under "sky" begins the light of the crystals above, and
    of "rail" railings are made: nobody steps over one into a fall (player.c)."""
    n = sum(1 << i for i, f in enumerate(FLAGS) if f in b.flags)
    if shows(b) and not b.flags & {"clear", "thin"}:
        n |= 1 << len(FLAGS)
    if b.name.startswith(("rind_", "crystal_", "star")):
        n |= 1 << len(FLAGS) + 1
    if b.name in ("grating", "ropework"):
        n |= 1 << len(FLAGS) + 2
    return n


def write_header(path):
    """blocks.h: a number for each block and the words that describe them."""
    out = [HEAD, "#ifndef BLOCKS_H", "#define BLOCKS_H", "", "#define BLOCK_COUNT %d" % len(BLOCKS)]
    out += ["#define BLOCK_%s %d" % (b.name.upper(), b.number) for b in BLOCKS if not b.name.startswith("spare")]
    out += ["", "/* What a block can be. */"]
    out += ["#define BF_%s %d" % (f.upper(), 1 << i) for i, f in enumerate(FLAGS + WORKED_OUT)]
    out += ["", "/* How hard it is to dig. */"]
    out += ["#define DIG_%s %d" % (d.upper(), i) for i, d in enumerate(DIGS)]
    out += ["", "/* The colours of light. */"]
    out += ["#define HUE_%s %d" % (h.upper(), i) for i, h in enumerate(HUES)]
    out += ["", "/* The pictures, by the number of their first tile. */", "#define TILE_COUNT %d" % tiles()[1]]
    out += ["", "#endif", ""]
    open(path, "w").write("\n".join(out))


def write_table(path):
    """blocks.c: struct Block for each (geo.h)."""
    at = tiles()[0]
    out = [HEAD, '#include "geo.h"', "", "struct Block story_blocks[256] = {"]
    for b in BLOCKS:
        names = [n or "=missing" for n in (b.top, b.side, b.bottom)]
        many = sum(1 << i for i, n in enumerate(names) if n[0] != "=")
        light, hue = b.light or (0, "warm")
        gives = b.number if not b.gives else BY_NAME[b.gives].number
        if "still" in b.flags and not b.gives or b.dig == "none":
            gives = 0
        out.append("  {{%d, %d, %d}, %d, %d, %d, %d, %d, %d, {0, 0, 0}},   /* %s */" % (
            *(at[n] for n in names), many, light, HUES.index(hue), DIGS.index(b.dig), flags(b), gives, b.name))
    out += ["};", ""]
    open(path, "w").write("\n".join(out))


def write_names(path):
    """tools/host/block_names.h: the names, for programs that talk to people."""
    out = [HEAD, "static const char* block_names[BLOCK_COUNT] = {"]
    out += ['  "%s",' % b.name for b in BLOCKS] + ["};", ""]
    open(path, "w").write("\n".join(out))


if __name__ == "__main__":
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    write_header(os.path.join(here, "blocks.h"))
    write_table(os.path.join(here, "blocks.c"))
    write_names(os.path.join(here, "tools", "host", "block_names.h"))
    print("%d blocks (%d spare), %d pictures, %d tiles" % (len(BLOCKS), SPARES, len(pictures()), tiles()[1]))
