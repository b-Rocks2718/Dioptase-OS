"""The blocks of the sandbox: the story's list (blocks.py) with everything that belongs to
the story alone taken out, and a good hundred new ones in the places that are free.

A number that both lists have means the same block in both, so that everything that knows
blocks by name (water, seeds, current, fire, ships) works in the sandbox as it is.

    python3 tools/sand_blocks.py    writes ../sand_blocks.h, ../sand_blocks.c and
                                    host/sand_names.h

Saved worlds hold numbers. The new blocks take the free places in the order in which they
stand here: once a version of the game has been given away, add only at the end of NEW.

    N(name, dig, top[, side[, bottom]], ...)

is blocks.B with some more to say:

    tool, grade, tough      what cuts it best (none, pick, axe, spade), the least grade that
                            does (0 hands, 1 wood, 2 stone, 3 copper, 4 iron, 5 star), and how
                            long that takes, 10 for stone. Left out: by `dig`
    shape                   (a flag) not a cube: a fixture, drawn as a model at its place
    say                     what people call it, if not its name
    ink                     0xRRGGBB, the colour of its pictures until somebody has painted
                            them
"""
import os
import blocks
from blocks import FLAGS, WORKED_OUT, HUES, DIGS, BLOCKS as STORY

# Of the story alone: their places are free here.
GONE = ("rind_green rind_blue rind_white rind_yellow rind_violet rind_red rind_opal rind_sky "
        "old_seal brink cable cable_on dial wired_glass star_out coral_dead").split()
MORE_FLAGS = ["shape"]
TOOLS = ["none", "pick", "axe", "spade"]
# Tool, grade and toughness by how the story says that something is dug.
BY_DIG = {"none": ("none", 0, 0), "soft": ("spade", 0, 4), "wood": ("axe", 0, 8), "stone": ("pick", 1, 10),
          "old": ("pick", 3, 14), "hard": ("pick", 3, 16), "shell": ("none", 9, 0)}

NEW = []


def N(name, dig, top="", side=None, bottom=None, light=None, glow=None, flags="", gives=None,
      tool=None, grade=None, tough=None, say=None, ink=0x808080):
    """Add a new block to the list."""
    b = blocks.Block()
    b.name, b.dig, b.top = name, dig, top
    b.side = top if side is None else side
    b.bottom = top if bottom is None else bottom
    b.light, b.glow, b.gives = light, glow, gives
    b.flags = set(flags.split())
    if not b.flags & {"liquid", "open"}:
        b.flags.add("solid")
    b.flags.discard("open")
    by = BY_DIG[dig]
    b.tool, b.grade, b.tough = tool or by[0], by[1] if grade is None else grade, by[2] if tough is None else tough
    b.say = (say or name.replace("_", " ")).upper()
    b.ink = ink
    NEW.append(b)


def F(name, dig, light=None, flags="", **more):
    """Add a fixture: no pictures, seen as a model. Not solid unless it says so."""
    solid = "solid" in flags.split()
    N(name, dig, "=missing", light=light, flags="shape thin " + flags + ("" if solid else " open"), **more)


# ---- ground and rock ----
N("needles", "soft", "needles_top", "needles_side", "dirt", ink=0x5A4028)
N("ambergrass", "soft", "ambergrass_top", "ambergrass_side", "dirt", say="amber grass", ink=0xC09A48)
N("petalgrass", "soft", "petalgrass_top", "petalgrass_side", "dirt", say="petal grass", ink=0xE8A8C0)
N("mud", "soft", "mud", ink=0x4A3A2C)
N("dune", "soft", "dune", flags="loose", say="dune sand", ink=0xE0A860)
N("sandstone", "stone", "sandstone_top", "sandstone", tough=7, ink=0xD8AE74)
N("redrock", "stone", "redrock", tough=8, ink=0xB0533A)
N("ochre", "stone", "ochre", tough=8, ink=0xC98A44)
N("deepstone", "stone", "deepstone", grade=2, tough=14, ink=0x3C4048)
N("dripstone", "stone", "dripstone_top", "dripstone", tough=8, ink=0xA58C70)
N("blue_ice", "stone", "blue_ice", tough=8, ink=0x6FB6E0)
N("cloud", "soft", "cloud", flags="thin", tough=1, ink=0xF2F4FA)
N("glowmoss", "soft", "glowmoss", light=(6, "lime"), glow="own", ink=0x6CC04A)
N("coral_blue", "stone", "coral_blue", tough=4, say="blue coral", ink=0x3C78D8)
N("coral_violet", "stone", "coral_violet", tough=4, say="violet coral", ink=0x9A50C8)

# ---- ores ----
N("coal_ore", "stone", "coal_ore", tough=9, say="coal", ink=0x35353A)
N("copper_ore", "stone", "copper_ore", grade=2, say="copper ore", ink=0xB87848)
N("iron_ore", "stone", "iron_ore", grade=3, tough=12, say="iron ore", ink=0xA89080)
N("lumen_ore", "stone", "lumen_ore", light=(5, "ice"), glow="own", grade=3, tough=12, ink=0x80A8E0)

# ---- woods ----
N("pine_log", "wood", "=pine_log_top", "pine_log", "=pine_log_top", flags="burns", ink=0x5C3A28)
N("bog_log", "wood", "=bog_log_top", "bog_log", "=bog_log_top", flags="burns", ink=0x4C4A3C)
N("willow", "soft", "willow", flags="burns climb", tough=2, say="willow leaves", ink=0x6E8A48)
N("amber_log", "wood", "=amber_log_top", "amber_log", "=amber_log_top", flags="burns", ink=0x8E6A48)
N("amber_leaves", "soft", "amber_leaves", flags="burns climb", tough=2, ink=0xE0A030)
N("red_leaves", "soft", "red_leaves", flags="burns climb", tough=2, ink=0xC8482C)
N("charwood", "wood", "=charwood_top", "charwood", "=charwood_top", say="burnt wood", ink=0x26221F)
N("planks_pine", "wood", "planks_pine", flags="burns", say="pine planks", ink=0x8A4E30)
N("planks_pale", "wood", "planks_pale", flags="burns", say="pale planks", ink=0xDCC8B0)
N("planks_cap", "wood", "planks_cap", flags="burns", say="cap planks", ink=0x8C6A9A)
N("planks_bog", "wood", "planks_bog", flags="burns", say="bog planks", ink=0x55583E)
N("planks_amber", "wood", "planks_amber", flags="burns", say="amber planks", ink=0xCC8638)

# ---- the Hollow ----
N("hollowrock", "stone", "hollowrock", grade=4, tough=14, say="hollow rock", ink=0x24444C)
N("hollowmoss", "soft", "hollowmoss_top", "hollowmoss_side", "hollowrock", glow="own", grade=4, say="hollow moss", ink=0x2CA890)
N("rosemoss", "soft", "rosemoss_top", "rosemoss_side", "hollowrock", glow="own", grade=4, say="rose moss", ink=0xC04888)
N("embercrust", "stone", "embercrust", light=(6, "red"), glow="own", say="ember crust", ink=0x702818)
N("bellstone", "stone", "bellstone", grade=3, ink=0x9C8CC8)
N("star_ore", "stone", "star_ore", light=(7, "ice"), glow="own", grade=4, tough=22, ink=0xC0D8F0)
N("glow_log", "wood", "=glow_log_top", "glow_log", "=glow_log_top", glow="own", say="glow wood", ink=0x1E4A54)
N("glow_leaves", "soft", "glow_leaves", light=(9, "teal"), glow="own", flags="climb thin", tough=2, ink=0x40D8D0)
N("rose_leaves", "soft", "rose_leaves", light=(9, "rose"), glow="own", flags="climb thin", tough=2, ink=0xF070B0)
N("planks_glow", "wood", "planks_glow", say="glow planks", ink=0x2C6870)

# ---- the Edge ----
N("voidstone", "stone", "voidstone", grade=4, tough=16, ink=0x18141F)
N("stardust", "soft", "stardust", glow="own", flags="loose", say="star dust", ink=0xA8A0D0)

# ---- to build with ----
N("sandbrick", "stone", "sandbrick", say="sandstone brick", ink=0xDDB680)
N("redrock_brick", "stone", "redrock_brick", say="redrock brick", ink=0xA84E38)
N("deep_brick", "stone", "deep_brick", ink=0x444850)
N("mossbrick", "stone", "mossbrick", say="mossy brick", ink=0x6A7A58)
N("hollowbrick", "stone", "hollowbrick", grade=3, say="hollow brick", ink=0x2E5058)
N("marble", "stone", "marble", ink=0xE8E4DC)
N("copper_block", "hard", "copper_block", grade=2, ink=0xC87850)
N("verdigris", "hard", "verdigris", grade=2, ink=0x58A088)
N("star_block", "hard", "star_block", light=(9, "ice"), glow="own", grade=4, ink=0xD8E8F8)
N("thatch", "soft", "thatch", flags="burns", ink=0xC8A850)
N("roof_red", "stone", "roof_red", tough=6, say="red roof", ink=0xA83C2C)
N("roof_blue", "stone", "roof_blue", tough=6, say="blue roof", ink=0x3C5C8C)
N("checker", "stone", "checker", say="chequered floor", ink=0x8A8A88)
N("mat", "soft", "mat", flags="burns", ink=0xB8A868)
N("hedge", "soft", "hedge", flags="burns", ink=0x3E6A34)
N("lattice", "wood", "=lattice", flags="burns clear cut", ink=0x7A5A38)
for c, ink in (("green", 0x60D080), ("blue", 0x5090F0), ("white", 0xF0F0F0), ("yellow", 0xF0D050),
               ("violet", 0xA070F0), ("red", 0xF06050), ("opal", 0xF0A0D0), ("black", 0x605080)):
    N("lamp_" + c, "stone", "=lamp_" + c, light=(13, "dusk" if c == "black" else "opal" if c == "opal" else c), glow="own", tough=4, say=c + " lamp", ink=ink)
for c, ink in (("green", 0x60D080), ("blue", 0x5090F0), ("yellow", 0xF0D050), ("violet", 0xA070F0),
               ("red", 0xF06050)):
    N("glass_" + c, "stone", "=glass_" + c, flags="clear", tough=3, say=c + " glass", ink=ink)

# ---- what stands in caves and ruins ----
N("spikepillar", "wood", "=spikepillar_top", "=spikepillar", tough=4, say="spike pillar", ink=0x5A8A50)
N("web", "soft", "web", flags="climb clear cut open", tough=2, ink=0xE8E8F0)
N("vine", "soft", "vine", flags="climb clear cut open", tough=1, ink=0x4A8038)
N("glowvine", "soft", "glowvine", light=(5, "teal"), glow="own", flags="climb clear cut open", tough=1, say="glow vine", ink=0x50E0C8)
N("gatestone", "shell", "gatestone", tool="pick", grade=5, tough=30, say="gate stone", ink=0x6A6478)
N("socket", "shell", "=socket", tool="pick", grade=5, tough=30, say="gate socket", ink=0x58506A)
N("socket_lit", "shell", "=socket_lit", light=(9, "opal"), glow="own", flags="still", ink=0xF0C0E0)
N("veil", "none", "veil", light=(12, "opal"), glow="own", flags="clear still open", ink=0xC090F0)

# ---- fixtures: no cubes, but models ----
F("torch", "soft", light=(12, "warm"), tool="none", tough=1, ink=0xF0B050)
F("lamp_post", "stone", light=(16, "warm"), flags="solid", tough=8, say="lamp post", ink=0xF0C060)
F("bench", "wood", flags="solid", ink=0x9A7040)
F("kiln", "stone", light=(7, "red"), flags="solid", ink=0x8A6A5A)
F("anvil", "stone", flags="solid", ink=0x50505A)
F("chest", "wood", flags="solid", ink=0x9A6A30)
F("bed", "wood", ink=0xC04040)
F("bed_head", "wood", flags="still", ink=0xC04040)
F("door", "wood", flags="solid", ink=0x9A7040)
F("door_top", "wood", flags="solid still", gives="door", ink=0x9A7040)
F("door_open", "wood", flags="still", gives="door", ink=0x9A7040)
F("door_open_top", "wood", flags="still", gives="door", ink=0x9A7040)
F("urn", "stone", flags="solid still", tool="none", grade=0, tough=1, ink=0xB08060)
F("nest", "stone", light=(5, "violet"), flags="solid still", grade=0, tough=30, ink=0x7040A0)
F("flowers", "soft", tool="none", tough=1, ink=0xF0D060)
F("tuft", "soft", flags="still", tool="none", tough=1, say="tuft of grass", ink=0x80B040)
F("bush", "soft", flags="still", tool="none", tough=2, say="berry bush", ink=0x50803A)
F("bush_bare", "soft", flags="still", tool="none", tough=2, say="bush", ink=0x50803A)
F("reeds", "soft", tool="none", tough=1, ink=0x8AA050)
F("lilypad", "soft", tool="none", tough=1, say="lily pad", ink=0x4A9048)
F("toadstool", "soft", tool="none", tough=1, ink=0xD05040)
F("crop_young", "soft", flags="still", tool="none", tough=1, say="young grain", ink=0x90C050)
F("crop_ripe", "soft", flags="still", tool="none", tough=1, say="ripe grain", ink=0xE0C050)
F("sapling_broad", "soft", tool="none", tough=1, say="broad sapling", ink=0x60A040)
F("sapling_pine", "soft", tool="none", tough=1, say="pine sapling", ink=0x3A6A44)
F("sapling_pale", "soft", tool="none", tough=1, say="blossom sapling", ink=0xF0A0C0)
F("sapling_amber", "soft", tool="none", tough=1, say="amber sapling", ink=0xE0A030)
F("sapling_cap", "soft", tool="none", tough=1, say="great cap spawn", ink=0x9070B0)
F("dewstone", "stone", light=(6, "ice"), flags="still", tool="pick", tough=6, ink=0xA0E0F0)
F("heartstone", "shell", light=(14, "opal"), flags="solid still", say="heart of a geode", ink=0xF0F0F0)


def merge():
    """The 256 places: the story's blocks at their own numbers, the new ones in what is free."""
    out = [None] * 256
    for b in STORY:
        if b.name.startswith("spare") or b.name in GONE:
            continue
        out[b.number] = b
        by = BY_DIG[b.dig]
        b.tool, b.grade, b.tough = by
        b.say = {"rind_black": "RIND"}.get(b.name, b.name.replace("_", " ").upper())
        b.ink = 0x808080
    # What the story's words for digging say too roughly.
    for name, tool, grade, tough in (
            ("leaves", "none", 0, 2), ("pine", "none", 0, 2), ("blossom", "none", 0, 2), ("fern", "none", 0, 1), ("kelp", "none", 0, 1),
            ("ice", "pick", 0, 5), ("chalk", "pick", 1, 6), ("slate", "pick", 1, 9), ("cliff", "pick", 1, 11),
            ("nightglass", "pick", 4, 30), ("basalt", "pick", 1, 13), ("glass", "none", 0, 3), ("lantern", "none", 0, 2),
            ("old_brick", "pick", 1, 14), ("old_slab", "pick", 1, 12), ("old_pillar", "pick", 1, 12), ("old_tile", "pick", 1, 10),
            ("old_carved", "pick", 1, 12), ("old_roof", "pick", 1, 8), ("old_plaster", "pick", 1, 8), ("old_window", "pick", 1, 4),
            ("rust", "pick", 2, 12), ("iron", "pick", 3, 16), ("brass", "pick", 3, 14), ("grating", "pick", 2, 8), ("ivory", "pick", 1, 9),
            ("coral_red", "pick", 0, 4), ("coral_gold", "pick", 0, 4), ("bone", "pick", 0, 6)):
        b = blocks.BY_NAME[name]
        b.tool, b.grade, b.tough = tool, grade, tough
    for hue in ("green", "blue", "white", "yellow", "violet", "red", "opal", "black"):
        b = blocks.BY_NAME["crystal_" + hue]
        b.tool, b.grade, b.tough = "pick", 3, 14
        # No sky of crystals here: they give light themselves, one for all in every cube of
        # four by four by four (light.c, block_shines).
        b.light = (9, "dusk" if hue == "black" else hue)
    free = [i for i in range(256) if out[i] is None]
    assert len(NEW) <= len(free), "%d new blocks, %d places" % (len(NEW), len(free))
    for i, b in zip(free, NEW):
        b.number = i
        out[i] = b
    return out


BLOCKS = merge()
BY_NAME = {b.name: b for b in BLOCKS if b}
assert len(BY_NAME) == sum(b is not None for b in BLOCKS)


def pictures():
    """The names of all pictures in the order of the blocks (blocks.pictures)."""
    out = ["=missing"]
    for b in BLOCKS:
        if b is None:
            continue
        for name in (b.top, b.side, b.bottom):
            if name and name not in out:
                out.append(name)
    return out


def tiles():
    """Where each picture's tiles begin, and how many there are (blocks.tiles)."""
    at, out = 0, {}
    for name in pictures():
        out[name] = at
        at += 1 if name[0] == "=" else 4
    return out, at


HEAD = "/* Written by tools/sand_blocks.py from its list. Do not edit. */"


def flags(b):
    """The block's flags as a number: the story's bits, then those that only the sandbox has."""
    keep = b.flags
    b.flags = keep - set(MORE_FLAGS)
    n = blocks.flags(b)
    b.flags = keep
    if b.name != "star":
        n &= ~(1 << len(FLAGS) + WORKED_OUT.index("sky"))          # there is one sky here, and it is no block
    for i, f in enumerate(MORE_FLAGS):
        if f in keep:
            n |= 1 << len(FLAGS) + len(WORKED_OUT) + i
    return n


def write_header(path):
    """sand_blocks.h: the numbers of the new blocks, and what is new in the table."""
    out = [HEAD, "#ifndef SAND_BLOCKS_H", "#define SAND_BLOCKS_H", '#include "blocks.h"', ""]
    out += ["#define BLOCK_%s %d" % (b.name.upper(), b.number) for b in NEW]
    out += ["", "/* What a block can be, besides the flags of blocks.h. */"]
    out += ["#define BF_%s %d" % (f.upper(), 1 << len(FLAGS) + len(WORKED_OUT) + i) for i, f in enumerate(MORE_FLAGS)]
    out += ["", "/* What cuts it best: spare[0] of struct Block; spare[1] is the least grade that does,",
            " * spare[2] how tough it is, 10 for stone. */"]
    out += ["#define TOOL_%s %d" % (t.upper(), i) for i, t in enumerate(TOOLS)]
    out += ["", "#define SAND_TILES %d" % tiles()[1], "extern struct Block sand_blocks[256];",
            "/* What people call them. */", "extern char* sand_names[256];", "", "#endif", ""]
    open(path, "w").write("\n".join(out))


def write_table(path):
    """sand_blocks.c: struct Block for each (geo.h), and the names."""
    at = tiles()[0]
    out = [HEAD, '#include "geo.h"', '#include "sand_blocks.h"', "", "struct Block sand_blocks[256] = {"]
    for i, b in enumerate(BLOCKS):
        if b is None:
            out.append("  {{0, 0, 0}, 0, 0, 0, 0, 0, 0, {0, 0, 0}},   /* a free place */")
            continue
        names = [n or "=missing" for n in (b.top, b.side, b.bottom)]
        many = sum(1 << i for i, n in enumerate(names) if n[0] != "=")
        light, hue = b.light or (0, "warm")
        gives = b.number if not b.gives else BY_NAME[b.gives].number
        if "still" in b.flags and not b.gives or b.dig == "none":
            gives = 0
        out.append("  {{%d, %d, %d}, %d, %d, %d, %d, %d, %d, {%d, %d, %d}},   /* %s */" % (
            *(at[n] for n in names), many, light, HUES.index(hue), DIGS.index(b.dig), flags(b), gives,
            TOOLS.index(b.tool), b.grade, b.tough, b.name))
    out += ["};", "", "char* sand_names[256] = {"]
    out += ['  "%s",' % (b.say if b else "") for b in BLOCKS] + ["};", ""]
    open(path, "w").write("\n".join(out))


def write_names(path):
    """tools/host/sand_names.h: the names in this list, for programs that talk to people."""
    out = [HEAD, "static const char* sand_list[256] = {"]
    out += ['  "%s",' % (b.name if b else "-") for b in BLOCKS] + ["};", ""]
    open(path, "w").write("\n".join(out))


if __name__ == "__main__":
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    write_header(os.path.join(here, "sand_blocks.h"))
    write_table(os.path.join(here, "sand_blocks.c"))
    write_names(os.path.join(here, "tools", "host", "sand_names.h"))
    print("%d blocks, %d of them new, %d places free, %d pictures, %d tiles" % (
        len(BY_NAME), len(NEW), 256 - len(BY_NAME), len(pictures()), tiles()[1]))
