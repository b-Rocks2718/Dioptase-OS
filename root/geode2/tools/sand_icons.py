"""The small pictures of the sandbox: everything one can have, the fixtures, and the signs of
the pack, the map and the edge of the picture. Writes data/sandicons.dat, in the form of
icons.dat (icons.py), and s_icons.h.

Things, fixtures and most signs are painted by pictures/items.py, draw(name) -> 16 x 16 x 4;
what is not painted yet gets a plain stand-in here, so that the game can always be built. The
order is that of s_items.h and sand_blocks.py: whoever adds an item there runs this again.

    python3 tools/sand_icons.py [--sheet OUT.png]
"""
import argparse
import re
import struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
import icons
from icons import ink, rim, keycap, RGB
import sand_blocks

try:
    from pictures import items as painted
except ImportError:
    painted = None

ROOT = Path(__file__).resolve().parents[1]
HUES = "green blue white yellow violet red opal black".split()
GRADES = "wood stone copper iron star".split()
CHARMS = "feather swift moss magnet moon ember stone tide thief glow".split()
FAMILIES = {"SHARD": HUES, "SWORD": GRADES, "HAMMER": GRADES, "SPEAR": GRADES, "BOW": GRADES,
            "CHARM": CHARMS, "TOOLS": GRADES, "LANTERN": ["bright", "star"]}
HUE_INKS = dict(zip(HUES, "5c8 4ae def fd5 a6e f54 fac 658".split()))


def item_names():
    """The name of every item from ITEM_STICK on, in the order of its number."""
    at = {}
    for name, number in re.findall(r"#define ITEM_(\w+) (\d+)", (ROOT/"s_items.h").read_text()):
        at[int(number)] = name
    end = next(n for n, name in at.items() if name == "END")
    out = []
    for n in range(256, end):
        if n in at:
            base, since = at[n], n
        family = FAMILIES.get(base)
        out.append(base.lower()+("_"+family[n-since] if family else ""))
    return out


def fixture_names():
    """The blocks that are no cubes; their numbers have no gaps."""
    all_ = [b for b in sand_blocks.BLOCKS if b and "shape" in b.flags]
    first = all_[0].number
    assert [b.number for b in all_] == list(range(first, first+len(all_))), "fixtures have gaps between their numbers"
    return first, [b.name for b in all_]


# ---- signs, dot by dot ----

INKS = {"#": "112", "w": "ffe", "W": "ddd", "g": "fd7", "G": "b84", "r": "f64", "R": "a23", "p": "fb9", "c": "bfe", "C": "4a8",
        "b": "6de", "B": "268", "s": "9ab", "S": "567", "d": "334", "v": "a6e", "V": "546", "l": "ad6", "L": "574",
        "o": "f83", "O": "a42", "n": "b85", "N": "753", "e": "445", "E": "667"}


def dots(text, outline=True, hot=None):
    """A picture from rows of letters, each an ink of INKS, '.' nothing."""
    rows = [r.strip() for r in text.strip().split("\n")]
    w = max(map(len, rows))
    a = np.zeros((len(rows), w), "u1")
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c != ".":
                a[y, x] = ink(INKS[c])
    if outline:
        a = np.pad(a, 1)
        im = rim(Image.fromarray(a))
    else:
        im = Image.fromarray(a)
    im.info["hot"] = hot or (0, 0)
    return im


SMALL = {  # three by five, rows of bits
    "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7), "2": (7, 1, 7, 4, 7), "3": (7, 1, 3, 1, 7), "4": (5, 5, 7, 1, 1),
    "5": (7, 4, 7, 1, 7), "6": (7, 4, 7, 5, 7), "7": (7, 1, 1, 2, 2), "8": (7, 5, 7, 5, 7), "9": (7, 5, 7, 1, 7)}


def digit(c, tint=icons.CREAM):
    """A small figure for the number of things on a pile."""
    a = np.zeros((7, 5), "u1")
    for y, row in enumerate(SMALL[c]):
        for x in range(3):
            if row >> (2-x) & 1:
                a[y+1, x+1] = tint
    return rim(Image.fromarray(a))


SIGNS = {
    "pointer": ("""
        w......
        ww.....
        wWw....
        wWWw...
        wWWWw..
        wWWWWw.
        wWWwwww
        wWwWw..
        ww.wWw.
        w..wWw.
        ....ww.""", (1, 1)),
    "stow": ("""
        ....gg....
        ....gg....
        ....gg....
        .gggggggg.
        ..gggggg..
        ...gggg...
        s...gg...s
        s........s
        s........s
        ssssssssss""", None),
    "sort": ("""
        gggggggg..
        ..........
        gggggg....
        ..........
        gggg......
        ..........
        gg........""", None),
    "lens": ("""
        ..sss....
        .s...s...
        s..w..s..
        s.w...s..
        s.....s..
        .s...s...
        ..ssss...
        ......s..
        .......ss
        .......ss""", None),
    "sun": ("""
        ....g....
        .g.....g.
        ...ggg...
        ..gwwgg..
        g.gwggg.g
        ..ggggg..
        ...ggg...
        .g.....g.
        ....g....""", None),
    "build_hand": ("""
        ....ww....
        ..w.ww.w..
        ..ww.w.ww.
        ..ww.wwww.
        w.wwwwwww.
        wwwwwwwww.
        .wwwwwwww.
        ..wwwwwW..
        ...wwwWW..
        ...sssss..""", None),
    "build_line": ("""
        ........gg
        .......ggg
        ......ggG.
        .....ggG..
        ....ggG...
        ...ggG....
        ..ggG.....
        .ggG......
        ggG.......
        gG........""", None),
    "build_wall": ("""
        ..........
        gggGgggGgg
        gggGgggGgg
        GGGGGGGGGG
        gGgggGgggG
        gGgggGgggG
        GGGGGGGGGG
        gggGgggGgg
        gggGgggGgg
        ..........""", None),
    "build_floor": ("""
        ..........
        ..........
        ...ggggggg
        ..gGggGgg.
        .ggGggGgg.
        .GGGGGGG..
        gggGggGg..
        ggggggg...
        SSSSSSS...
        ..........""", None),
    "build_box": ("""
        ...wwwwwww
        ..wwwwwwg.
        .wwwwwwgg.
        ggggggGgg.
        ggggggGgg.
        ggggggGgg.
        ggggggGgg.
        ggggggGg..
        ggggggG...
        ggggggG...""", None),
    "build_hollow": ("""
        ...ggggggg
        ..g.....gg
        .g.....g.g
        ggggggg..g
        g..g..g..g
        g..g..g..g
        g..gggg.gg
        g.g...g.g.
        gg....gg..
        ggggggg...""", None),
    "build_ball": ("""
        ...gggg...
        .ggwwgggg.
        .gwwgggGg.
        ggwggggggG
        ggggggggGG
        gggggggggG
        ggggggggGG
        .ggggggGG.
        .GggggGGG.
        ...GGGG...""", None),
    "build_land": ("""
        ....gg....
        ...gggg...
        ..gggggg..
        ....gg....
        ..........
        ...llll...
        ..llllll..
        .llnnnnll.
        lnnnnnnnnl
        NnNNnNnNNN""", None),
    "build_swap": ("""
        gggg......
        gggg...s..
        gggg....s.
        gggg.sssss
        ........s.
        .s.....s..
        s.....cccc
        sssss.cccc
        s.....cccc
        .s....cccc""", None),
    "build_copy": ("""
        s.s.s.s...
        ......s...
        s..ggggggg
        ...g.....g
        s..g.....g
        ...g.....g
        s..g.....g
        ...g.....g
        ...g.....g
        ...ggggggg""", None),
    "build_paste": ("""
        ....gg....
        ....gg....
        ..gggggg..
        ...gggg...
        ....gg....
        ..........
        cccccccccc
        cccccccccc
        cccccccccc
        CCCCCCCCCC""", None),
    "moon": ("""
        ..www...
        .www....
        www.....
        www.....
        wwww...w
        .wwwwww.
        ..wwww..""", None),
    "bubble": ("""
        ..bbb..
        .b...b.
        b.ww..b
        b.w...b
        b.....b
        .b...b.
        ..bbb..""", None),
    "bubble_out": ("""
        .......
        ..B.B..
        .......
        B..B..B
        .......
        ..B.B..
        .......""", None),
    "home": ("""
        ....w....
        ...www...
        ..wwwww..
        .wwwwwww.
        ..wgggw..
        ..wgggw..
        ..wgggw..""", (5, 5)),
    "grave": ("""
        ...w...
        ...w...
        ..wbw..
        wwbwbww
        ..wbw..
        ...w...
        ...w...""", (4, 4)),
    "gate": ("""
        .vvvvv.
        vv...vv
        v.ccc.v
        v.ccc.v
        v.ccc.v
        vv...vv
        .vvvvv.""", (4, 4)),
    "geode": ("""
        ..www..
        .wsssw.
        ws.g.sw
        wsgwgsw
        ws.g.sw
        .wsssw.
        ..www..""", (4, 4)),
    "geode_done": ("""
        ..SSS..
        .S...S.
        S..E..S
        S.EWE.S
        S..E..S
        .S...S.
        ..SSS..""", (4, 4)),
    "post": ("""
        .ggg.
        ggwgg
        .ggg.
        ..n..
        ..n..
        ..n..""", (3, 6)),
    "ruin": ("""
        n.n.n
        nnnnn
        .nNn.
        .nNn.
        nnnnn""", (3, 3)),
    "calm": ("""
        ...lll...
        ..lwwll..
        .lwlllll.
        .llllllL.
        ..llllL..
        ...LLL...""", None),
    "normal": ("""
        ....g....
        ...ggg...
        ...gwg...
        ..ggwgg..
        ..gwwgg..
        .ggwwwgg.
        .GggwggG.
        ..GgggG..""", None),
    "hard": ("""
        r...r...r
        rr.rrr.rr
        rrrrrrrrr
        rrwrrrwrr
        .rwrrrwr.
        .RrrrrrR.
        ..RrrrR..""", None),
    "dice": ("""
        wwwwwwwww
        wddwwwwww
        wddwwwwww
        wwwwwwwww
        wwwwddwww
        wwwwddwww
        wwwwwwwww
        wwwwwwddw
        wwwwwwddw
        wwwwwwwww""", None),
    "bin": ("""
        ...rrr...
        rrrrrrrrr
        .........
        .rrrrrrr.
        .r.r.r.r.
        .r.r.r.r.
        .r.r.r.r.
        .r.r.r.r.
        .rrrrrrr.""", None),
    "pen": ("""
        .......gg.
        ......gGgg
        .....gggG.
        ....gggG..
        ...gggG...
        ..gggG....
        .wggG.....
        .wwG......
        dw........""", None),
    "harm": ("""
        ......ww
        .....wWw
        ....wWw.
        g..wWw..
        .gwWw...
        ..gw....
        .n.g....
        n...g...""", None),
    "shield": ("""
        sssssss
        swwsssS
        swsssSS
        swsssSS
        .ssssS.
        .sssSS.
        ..sSS..
        ...S...""", None),
    "life": ("""
        ...r...
        ..rpr..
        .rpwrr.
        .rprrR.
        .rrrrR.
        ..rrR..
        ...R...""", None),
    "time": ("""
        ggggggg
        .g...g.
        .gwwwg.
        ..gwg..
        ...g...
        ..g.g..
        .g.w.g.
        .gwwwg.
        ggggggg""", None),
    "endless": ("""
        .cc...cc.
        c..c.c..c
        c...c...c
        c..c.c..c
        .cc...cc.""", None),
    "tick": ("""
        ......c
        .....cc
        c...cc.
        cc.cc..
        .ccc...
        ..c....""", None),
    "back": ("""
        ...w.....
        ..ww.....
        .wwwwwwww
        wwwwwwwww
        .wwwwwwww
        ..ww.....
        ...w.....""", None),
    "plus": ("""
        ...www...
        ...www...
        ...www...
        wwwwwwwww
        wwwwwwwww
        wwwwwwwww
        ...www...
        ...www...
        ...www...""", None),
    "cross": ("""
        s.....s
        ss...ss
        .ss.ss.
        ..sss..
        .ss.ss.
        ss...ss
        s.....s""", None),
    "way": ("""
        .ww......
        wwww.....
        wwww.....
        .ww...ww.
        .....wwww
        .ww..wwww
        .ww...ww.
        .........
        ......ww.
        ......ww.""", None),
    "chart": ("""
        ww....sss..
        wwwwssssss.
        wlwwsblsws.
        wllwbbllws.
        wlbwblllws.
        wbbwbllgws.
        wbwwsllwws.
        wwwwssswws.
        ..wwss..ws.""", None),
    "book": ("""
        .RRRR.RRRR.
        RwwwwRwwwwR
        RwEEwRwEEwR
        RwwwwRwwwwR
        RwEEwRwEEwR
        RwwwwRwwwwR
        RwEEwRwwwwR
        RwwwwRwwwwR
        RRRRRrRRRRR
        .....r.....""", None),
    "cloud": ("""
        ....www.....
        ..wwwwwww...
        .wwwwwwwww..
        wwwwwwwwwwww
        WwwwwwwwwwwW
        .WWWWWWWWWW.""", None),
    "rain": ("""
        ...www....
        .wwwwwww..
        wwwwwwwwww
        .WWWWWWWW.
        ..........
        .b..b..b..
        b..b..b...
        ..........
        ..b..b....""", None),
    "pack": ("""
        ...sssss...
        ..s.....s..
        .nnnnnnnnn.
        nNnnnnnnnNn
        nNnnnnnnnNn
        nNNNgggNNNn
        nnnngGgnnnn
        nNnngggnnNn
        nNnnnnnnnNn
        .NNNNNNNNN.""", None),
    "belt": ("""
        ggggg........
        gdddgsssssssss
        gdwdgddsddsdds
        gdddgddsddsdds
        gggggsssssssss""", None),
    "dodge": ("""
        ..w......w..
        .ww......ww.
        wwwwwwwwwwww
        wwwwwwwwwwww
        .ww......ww.
        ..w......w..""", None),
    "up": ("""
        ...w...
        ..www..
        .wwwww.
        wwwwwww""", None),
    "down": ("""
        wwwwwww
        .wwwww.
        ..www..
        ...w...""", None),
    # Health, a crystal for two points; food can lay golden ones on top.
    "crystal_full": ("""
        ...r...
        ..rpr..
        .rppRr.
        .rpwrr.
        .rprrR.
        .rrrrR.
        .rrrRR.
        ..rRR..
        ...R...""", None),
    "crystal_flash": ("""
        ...w...
        ..www..
        .wwwww.
        .wwwww.
        .wwwww.
        .wwwww.
        .wwwww.
        ..www..
        ...w...""", None),
    "crystal_half": ("""
        ...r...
        ..rpe..
        .rppee.
        .rpwee.
        .rpree.
        .rrree.
        .rrree.
        ..rre..
        ...r...""", None),
    "crystal_empty": ("""
        ...E...
        ..EeE..
        .Ee.eE.
        .E...E.
        .E...E.
        .E...E.
        .Ee.eE.
        ..EeE..
        ...E...""", None),
}
for _i, _name in enumerate(("me_e", "me_se", "me_s", "me_sw", "me_w", "me_nw", "me_n", "me_ne")):
    SIGNS[_name] = ("""
        gg......
        gggg....
        .gwggg..
        .gwwwggg
        .gwwwggg
        .gwggg..
        gggg....
        gg......""" if _i % 2 == 0 else """
        ....gg...
        ....ggg..
        ....gwg..
        ....gwgg.
        gggggwwg.
        ggwwwwwgg
        .gggwwwwg
        ...gggwwg
        .....gggg""", (5, 5))
    # Turned by quarters from the one to the east, or to the south east.


def sign(name):
    """One of SIGNS, turned if it is an arrow."""
    text, hot = SIGNS[name]
    rows = [r.strip() for r in text.strip().split("\n")]
    if name.startswith("me_"):
        turns = ("me_e", "me_se", "me_s", "me_sw", "me_w", "me_nw", "me_n", "me_ne").index(name)//2
        for _ in range(turns):
            rows = ["".join(rows[len(rows)-1-y][x] for y in range(len(rows))) for x in range(len(rows[0]))]
        # What has been drawn for the south east looks there already.
    return dots("\n".join(rows), True, hot)


# ---- stand-ins for what nobody has painted yet ----

METAL = {"wood": "ca6 864", "stone": "aab 667", "copper": "e96 a53", "iron": "def 89a", "star": "bff 6ad",
         "hide": "b96 754", "bright": "fd7 b84"}


def pen16():
    im = Image.new("L", (16, 16))
    return im, ImageDraw.Draw(im)


KITS = {  # what is put down whole
    "ship": """
        ......ww.......
        .....www.......
        ....wwww.......
        ...wwwww.......
        ...WWWWWW......
        .......N.......
        nn.....N.....nn
        nnnnnnnnnnnnnnn
        .NnnnnnnnnnnnN.
        ..NNNNNNNNNNN..
        ...bb..bb..bb..
        ...cc..cc..cc..""",
    "kit_door": """
        ssssssssssssss
        sSSSSSSSSSSSSs
        sSnnnnddnnnnSs
        sSnNNnddnNNnSs
        sSnNNnddnNNnSs
        sSnnnnddnnnnSs
        sSnnngddgnnnSs
        sSnnnnddnnnnSs
        sSnNNnddnNNnSs
        sSnNNnddnNNnSs
        sSnnnnddnnnnSs
        ssgggggggggsss
        SSGGGGGGGGGSSS""",
    "kit_lift": """
        s....w.....s
        sb..www...bs
        sb.wwwww..bs
        sb...w....bs
        sb........bs
        sb...w....bs
        sb..www...bs
        sb.wwwww..bs
        sb...w....bs
        sb........bs
        snnnnnnnnnns
        sNsSssSssSNs
        sNNNNNNNNNNs"""}


def stand_in_item(name):
    """A plain picture of a thing by its kind."""
    if name in KITS:
        im = dots(KITS[name])
        full = Image.new("L", (16, 16))
        full.paste(im, ((16-im.width)//2, (16-im.height)//2))
        return full
    im, p = pen16()
    kind, _, of = name.partition("_")
    light, dark = [ink(c) for c in METAL.get(of, "ccb 776").split()]
    wood, shade = ink("b85"), ink("753")
    if kind in ("sword", "cinder"):
        if kind == "cinder":
            light, dark = ink("fa3"), ink("c42")
        p.line((5, 10, 13, 2), light, 2)
        p.line((6, 11, 13, 4), dark)
        p.line((3, 8, 7, 12), ink("fd7"), 1)
        p.line((2, 13, 4, 11), shade, 2)
    elif kind in ("hammer", "bell"):
        if kind == "bell":
            light, dark = ink("caf"), ink("84c")
        p.line((3, 13, 9, 7), wood, 2)
        p.polygon([(6, 4), (10, 1), (14, 6), (11, 9)], light)
        p.line((11, 9, 14, 6), dark, 2)
    elif kind in ("spear", "ice"):
        if kind == "ice":
            light, dark = ink("dff"), ink("6de")
        p.line((2, 13, 10, 5), wood)
        p.line((2, 14, 10, 6), shade)
        p.polygon([(9, 5), (14, 1), (10, 7)], light)
        p.line((10, 7, 14, 2), dark)
    elif kind in ("bow", "web"):
        p.arc((-4, 1, 11, 16), 280, 80, light, 2)
        p.arc((-3, 2, 12, 15), 285, 75, dark)
        p.line((7, 1, 7, 14), ink("eee"))
    elif kind == "arrow":
        p.line((3, 12, 12, 3), wood)
        tip = ink({"ember": "f83", "frost": "6de", "lumen": "ffb"}.get(of, "aab"))
        p.polygon([(10, 2), (13, 2), (13, 5)], tip)
        p.line((2, 11, 2, 13), ink("eee"))
        p.line((2, 13, 4, 13), ink("eee"))
    elif kind == "coat":
        p.polygon([(4, 2), (6, 4), (9, 4), (11, 2), (14, 5), (12, 8), (11, 7), (11, 14), (4, 14), (4, 7), (3, 8), (1, 5)], light)
        p.line((9, 5, 9, 13), dark, 2)
        p.line((5, 9, 10, 9), dark)
    elif kind == "charm":
        tint = ink(dict(zip(CHARMS, "eef 9f9 7a4 e65 99e f83 99a 4bd 848 fe9".split()))[of])
        p.arc((3, 0, 12, 9), 180, 360, ink("b84"))
        p.ellipse((4, 6, 12, 14), tint, ink("fd7"))
        p.point((6, 8), ink("fff"))
    elif kind == "tools":
        p.line((3, 13, 10, 6), wood, 2)
        p.arc((1, 1, 14, 14), 260, 20, light, 3)
        p.arc((3, 3, 13, 13), 270, 10, dark)
    elif kind == "lantern":
        p.arc((5, 0, 10, 6), 180, 360, dark)
        p.rectangle((4, 4, 11, 13), dark)
        p.rectangle((6, 6, 9, 11), ink("ffc") if of == "star" else ink("fd7"))
    elif kind == "shard":
        c = [int(h, 16) for h in HUE_INKS[of]]
        light = ink("".join("%x" % min(15, v+3) for v in c))
        dark = ink("".join("%x" % (v*3//5) for v in c))
        p.polygon([(8, 1), (12, 6), (10, 14), (6, 14), (4, 8)], ink(HUE_INKS[of]))
        p.polygon([(8, 1), (8, 13), (6, 13), (4, 8)], light)
        p.line((11, 7, 10, 13), dark)
    elif name in ("copper", "iron", "star"):
        light, dark = [ink(c) for c in METAL[name].split()]
        p.polygon([(4, 5), (14, 5), (12, 11), (1, 11)], dark)
        p.polygon([(4, 5), (14, 5), (12, 8), (3, 8)], light)
    elif name == "stick":
        p.line((3, 13, 12, 3), wood, 2)
        p.line((4, 13, 13, 4), shade)
    elif name == "feather":
        p.polygon([(13, 2), (12, 8), (5, 12), (6, 6)], ink("eef"))
        p.line((2, 14, 12, 3), ink("99b"))
    elif name.startswith("jar"):
        tint = ink({"": "356", "water": "4ae", "lava": "f83"}[of])
        p.rectangle((4, 5, 11, 13), tint, ink("bde"))
        p.rectangle((5, 2, 10, 4), ink("b85"))
    elif name == "fork":
        p.line((5, 2, 5, 8), ink("def"), 2)
        p.line((10, 2, 10, 8), ink("def"), 2)
        p.line((5, 8, 11, 8), ink("9ab"), 2)
        p.line((8, 9, 8, 14), ink("89a"), 2)
    else:
        tint = {"coal": "334", "lumen": "9ef", "fibre": "ab5", "hide": "a75", "silk": "eef", "plate": "a87", "gloom": "546",
                "spore": "9c6", "gear": "b85", "grain": "eb5", "berry": "c25", "meat": "d66", "fish": "8bd", "bread": "da6",
                "roast": "964", "honey": "fb5", "pepper": "f43", "stew": "b63", "dew": "bff", "raft": "b85"}[kind]
        c = [int(h, 16) for h in tint]
        p.ellipse((3, 4, 12, 13), ink("".join("%x" % (v*3//4) for v in c)))
        p.ellipse((3, 4, 10, 11), ink(tint))
        p.ellipse((5, 5, 7, 7), ink("".join("%x" % min(15, v+3) for v in c)))
    return rim(im)


def stand_in_fixture(name):
    """A box in the colour the block has in the list, or something like the thing itself."""
    im, p = pen16()
    b = sand_blocks.BY_NAME[name]
    c = [b.ink >> 20 & 15, b.ink >> 12 & 15, b.ink >> 4 & 15]
    mid = ink("".join("%x" % v for v in c))
    light = ink("".join("%x" % min(15, v+3) for v in c))
    dark = ink("".join("%x" % (v*3//5) for v in c))
    if name in ("torch", "lamp_post"):
        p.line((8, 6, 8, 14), ink("753"), 2)
        p.ellipse((5, 1, 11, 7), ink("fb5"))
        p.ellipse((7, 2, 9, 5), ink("ffc"))
    elif b.name.startswith(("sapling", "flowers", "tuft", "reeds", "crop", "bush", "toadstool", "lilypad")):
        p.line((8, 8, 8, 14), ink("574"), 1)
        for x, y in ((8, 4), (5, 7), (11, 7)):
            p.ellipse((x-3, y-2, x+2, y+2), mid)
            p.line((x-2, y-1, x, y-1), light)
    else:
        p.rectangle((2, 4, 13, 13), mid)
        p.rectangle((2, 4, 13, 6), light)
        p.line((2, 13, 13, 13), dark)
        p.line((13, 7, 13, 13), dark)
        p.line((2, 8, 12, 8), dark)
    return rim(im)


def stand_in_heart(i):
    """The heart of a geode, a gem in its colour."""
    im, p = pen16()
    c = [int(h, 16) for h in HUE_INKS[HUES[i]]]
    p.polygon([(4, 2), (11, 2), (14, 6), (8, 14), (1, 6)], ink(HUE_INKS[HUES[i]]))
    p.polygon([(4, 2), (11, 2), (8, 6)], ink("".join("%x" % min(15, v+4) for v in c)))
    p.polygon([(11, 2), (14, 6), (8, 14), (8, 6)], ink("".join("%x" % (v*2//3) for v in c)))
    return rim(im)


def stand_in_sign(name):
    """What A1 paints for the edge of the picture, until it is there."""
    kind, of = name.split("_")
    if kind == "heart":
        return stand_in_heart(HUES.index(of))
    if kind == "grade":
        return stand_in_item("tools_"+GRADES[int(of)-1])
    im, p = pen16()
    p.ellipse((1, 1, 14, 14), ink("234"))
    if of == "moss":
        p.polygon([(8, 3), (12, 8), (8, 12), (4, 8)], ink("8d6"))
        p.line((8, 5, 8, 12), ink("364"))
    elif of == "strong":
        p.line((5, 11, 11, 5), ink("def"), 2)
        p.line((4, 8, 8, 12), ink("fd7"))
    elif of == "quick":
        for x in (4, 8):
            p.line([(x, 4), (x+3, 8), (x, 12)], ink("fd7"), 2)
    elif of == "light":
        p.polygon([(12, 3), (11, 8), (5, 12), (6, 6)], ink("eef"))
    else:
        p.polygon([(8, 2), (11, 8), (8, 13), (4, 9)], ink("f83"))
        p.polygon([(8, 7), (9, 10), (8, 12), (6, 10)], ink("ffc"))
    return rim(im)


def from_painter(name, trim=False):
    """The painter's picture in the palette's inks, or None."""
    a = painted.draw(name) if painted else None
    if a is None:
        return None
    a = np.asarray(a, float)
    want = a[..., :3]*15
    # Glowing inks are for the world's light; here the ordinary ones do.
    off = ((RGB[1:208][None, None]-want[:, :, None])**2*np.array([3, 4, 2])).sum(axis=3)
    out = np.where(a[..., 3] > .5, off.argmin(axis=2)+1, 0).astype("u1")
    im = Image.fromarray(out)
    return im.crop(im.getbbox()) if trim and im.getbbox() else im


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sheet")
    args = parser.parse_args()
    out = {}
    plain = []

    def add(name, picture, stand_in):
        if picture is None:
            plain.append(name)
            picture = stand_in()
        out[name] = picture

    names = item_names()
    for name in names:
        add("item_"+name, from_painter(name), lambda: stand_in_item(name))
    first, fixtures = fixture_names()
    for name in fixtures:
        add("fix_"+name, from_painter(name), lambda: stand_in_fixture(name))
    for name in ["heart_"+h for h in HUES]+["boon_"+b for b in ("moss", "strong", "quick", "light", "warm")]+["grade_%d" % g for g in range(1, 6)]:
        add(name, from_painter(name), lambda: stand_in_sign(name))
    for c in "0123456789":
        out["num_"+c] = digit(c)
    for c in "0123456789":
        out["red_"+c] = digit(c, ink("f86"))
    out["num_of"] = dots("""
        ..s
        ..s
        .s.
        s..
        s..""")
    for name in SIGNS:
        out[name] = sign(name)
    for c in "zxvmpb123456789ngtuy":
        out["key_"+c] = keycap(c)
    header = bytearray(struct.pack("<II", 0x324E4349, len(out)))
    data = bytearray()
    defines = ["/* Pictures of sandicons.dat, written by tools/sand_icons.py. Do not edit. */", "#ifndef S_ICONS_H", "#define S_ICONS_H", "",
               "#define SICON_ITEMS 0                /* that of ITEM_STICK, and on */",
               "#define FIXTURE_FIRST %d            /* the first block that is a fixture */" % first,
               "#define SICON_FIXTURES %d            /* its picture, and on */" % len(names)]
    for i, (name, im) in enumerate(out.items()):
        w, h = im.size
        header += struct.pack("<HHIHH", w, h, 8+12*len(out)+len(data), *im.info.get("hot", (0, 0)))
        data += im.tobytes()
        if not name.startswith(("item_", "fix_")):
            defines.append("#define SICON_%s %d" % (name.upper(), i))
    defines += ["#define SICON_COUNT %d" % len(out), "", "#endif", ""]
    (ROOT/"data/sandicons.dat").write_bytes(header+data)
    (ROOT/"s_icons.h").write_text("\n".join(defines))
    print("%d pictures, %d of them stand-ins%s" % (len(out), len(plain), ": "+" ".join(plain) if plain else ""))
    if args.sheet:
        icons.sheet(out, args.sheet)


if __name__ == "__main__":
    main()
