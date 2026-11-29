"""Procedural 16x16 block textures for GEODE.

Every texture is drawn by code from a few colors and a seeded random stream,
so the art is reproducible and belongs to this project. A texture is a
(16, 16, 3) float array of RGB in 0..1 with row 0 at the top of the block.
`build()` returns them in the order of TEXTURE_NAMES; gen_assets.py turns them
into palette indices.
"""
import numpy as np

SIZE = 16


def rng_for(name):
    """A random stream that depends only on the texture's name."""
    seed = sum((i + 1) * ord(c) for i, c in enumerate(name)) * 2654435761 % (2 ** 32)
    return np.random.default_rng(seed)


def rgb(hex_color):
    """'#rrggbb' -> float RGB triple."""
    h = hex_color.lstrip("#")
    return np.array([int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])


def blotch(rng, cell=4):
    """Smooth tileable value noise in 0..1 with features about `cell` texels wide."""
    n = SIZE // cell
    grid = rng.random((n, n))
    ys, xs = np.mgrid[0:SIZE, 0:SIZE] / cell
    y0 = ys.astype(int) % n
    x0 = xs.astype(int) % n
    y1 = (y0 + 1) % n
    x1 = (x0 + 1) % n
    fy = ys - ys.astype(int)
    fx = xs - xs.astype(int)
    fy = fy * fy * (3 - 2 * fy)
    fx = fx * fx * (3 - 2 * fx)
    top = grid[y0, x0] * (1 - fx) + grid[y0, x1] * fx
    bot = grid[y1, x0] * (1 - fx) + grid[y1, x1] * fx
    return top * (1 - fy) + bot * fy


def speckle(rng, colors, weights):
    """Each texel picks one of `colors` independently with the given weights."""
    colors = np.array([rgb(c) for c in colors])
    idx = rng.choice(len(colors), size=(SIZE, SIZE), p=np.array(weights) / np.sum(weights))
    return colors[idx]


def ramp(value, colors):
    """Map a 0..1 field through evenly spaced color stops."""
    colors = np.array([rgb(c) for c in colors])
    pos = np.clip(value, 0, 0.9999) * (len(colors) - 1)
    lo = pos.astype(int)
    frac = (pos - lo)[..., None]
    return colors[lo] * (1 - frac) + colors[lo + 1] * frac


def shade(tex, amount):
    """Scale brightness; `amount` may be a scalar or a (16, 16) field."""
    amount = np.asarray(amount)
    if amount.ndim == 2:
        amount = amount[..., None]
    return np.clip(tex * amount, 0, 1)


def grainy(name, colors, weights, blotch_cell=4, blotch_amount=0.12):
    """The basic natural surface: speckled colors modulated by soft blotches."""
    rng = rng_for(name)
    tex = speckle(rng, colors, weights)
    return shade(tex, 1 - blotch_amount + 2 * blotch_amount * blotch(rng, blotch_cell))


# ---- Natural blocks --------------------------------------------------------

def grass_top():
    return grainy("grass_top", ["#4c9a2a", "#5aad32", "#41872a", "#68bb3c", "#39782a"],
                  [5, 4, 4, 2, 2], 4, 0.10)


def dirt():
    tex = grainy("dirt", ["#7a5230", "#6b4728", "#86603a", "#5c3c22", "#94704a"],
                 [5, 4, 3, 2, 1], 4, 0.10)
    rng = rng_for("dirt_stones")
    for _ in range(5):
        y, x = rng.integers(0, SIZE, 2)
        tex[y, x] = rgb("#9a8a78")
    return tex


def grass_side():
    tex = dirt()
    top = grass_top()
    rng = rng_for("grass_side")
    for x in range(SIZE):
        depth = 3 + int(rng.integers(0, 3))
        tex[:depth, x] = top[:depth, x]
        tex[depth - 1, x] = top[depth - 1, x] * 0.82
    return tex


def stone():
    tex = grainy("stone", ["#8c8c8c", "#7d7d7d", "#989898", "#707070"], [5, 4, 3, 2], 8, 0.08)
    rng = rng_for("stone_cracks")
    for _ in range(3):
        y, x = rng.integers(0, SIZE, 2)
        for _ in range(int(rng.integers(3, 7))):
            tex[y % SIZE, x % SIZE] = rgb("#5e5e5e")
            x += 1
            y += int(rng.integers(-1, 2))
    return tex


def sand():
    return grainy("sand", ["#e2d39a", "#d8c88c", "#ecdeaa", "#cdbb80"], [5, 4, 3, 2], 8, 0.05)


def gravel():
    return grainy("gravel", ["#8a8580", "#6f6a66", "#a09a94", "#57524f", "#b3aca4"],
                  [4, 4, 3, 2, 1], 2, 0.12)


def snow():
    return grainy("snow", ["#f4f8fc", "#e6eef6", "#ffffff", "#d8e4f0"], [5, 3, 3, 1], 8, 0.03)


def snow_side():
    tex = dirt()
    top = snow()
    rng = rng_for("snow_side")
    for x in range(SIZE):
        depth = 4 + int(rng.integers(0, 3))
        tex[:depth, x] = top[:depth, x]
    return tex


def ice():
    tex = grainy("ice", ["#a8d4f0", "#9cc8ea", "#b8e0f8"], [5, 3, 2], 8, 0.05)
    rng = rng_for("ice_cracks")
    for _ in range(4):
        y, x = rng.integers(0, SIZE, 2)
        for _ in range(int(rng.integers(3, 6))):
            tex[y % SIZE, x % SIZE] = rgb("#e0f4ff")
            x += 1
            y += int(rng.integers(0, 2))
    return tex


def water(frame):
    """Four frames of drifting ripples; the base color is uniform so tiling is seamless."""
    rng = rng_for("water")
    base = speckle(rng, ["#2f6fd0", "#2a66c4", "#357ada"], [5, 3, 2])
    ripple = blotch(rng_for("water_ripple"), 4)
    ripple = np.roll(ripple, (frame * 2, frame * 4), axis=(0, 1))
    tex = shade(base, 0.88 + 0.24 * ripple)
    tex[ripple > 0.80] = rgb("#7fb6f2")
    return tex


def lava(frame):
    heat = blotch(rng_for("lava"), 4)
    heat = np.roll(heat, (frame * 4, frame * 2), axis=(0, 1))
    return ramp(heat, ["#7a1c04", "#c43a06", "#f07a0c", "#ffc832", "#ffe98a"])


def log_side():
    rng = rng_for("log_side")
    streak = rng.random(SIZE)
    tex = np.zeros((SIZE, SIZE, 3))
    for x in range(SIZE):
        col = rgb("#5a3d22") if streak[x] < 0.5 else rgb("#4a3019")
        if streak[x] > 0.85:
            col = rgb("#6c4a2a")
        tex[:, x] = col
    tex = shade(tex, 0.9 + 0.2 * rng.random((SIZE, SIZE)))
    for _ in range(6):
        y, x = rng.integers(0, SIZE, 2)
        tex[y:y + 2, x] = rgb("#35210f")
    return tex


def log_top():
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    dist = np.maximum(np.abs(ys - 7.5), np.abs(xs - 7.5))
    rings = np.where(dist.astype(int) % 2 == 0, 1.0, 0.82)
    tex = shade(np.tile(rgb("#b08d57"), (SIZE, SIZE, 1)), rings)
    tex[dist > 6.6] = rgb("#5a3d22")
    return shade(tex, 0.95 + 0.1 * rng_for("log_top").random((SIZE, SIZE)))


def leaves():
    tex = grainy("leaves", ["#2f7a26", "#27691f", "#3a8c2e", "#1f5519", "#48a038"],
                 [4, 4, 3, 3, 1], 2, 0.10)
    return tex


def pine_leaves():
    return grainy("pine_leaves", ["#1f5a34", "#19492a", "#27693e", "#123a20"],
                  [4, 4, 3, 2], 2, 0.10)


def cactus_side():
    tex = np.tile(rgb("#3f8f3a"), (SIZE, SIZE, 1))
    for x in range(0, SIZE, 4):
        tex[:, x] = rgb("#2f7030")
        tex[:, (x + 1) % SIZE] = rgb("#52a84a")
    rng = rng_for("cactus")
    for _ in range(10):
        y, x = rng.integers(0, SIZE, 2)
        tex[y, x] = rgb("#e8f0c0")
    return tex


def cactus_top():
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    dist = np.maximum(np.abs(ys - 7.5), np.abs(xs - 7.5))
    return ramp(dist / 8.0, ["#6cc060", "#52a84a", "#3f8f3a", "#2f7030"])


# ---- Ores and minerals -----------------------------------------------------

def ore(name, nugget_colors):
    tex = stone()
    rng = rng_for(name)
    for _ in range(6):
        y, x = rng.integers(1, SIZE - 2, 2)
        for dy, dx in ((0, 0), (0, 1), (1, 0), (1, 1), (-1, 0), (0, -1)):
            if rng.random() < 0.7:
                tex[(y + dy) % SIZE, (x + dx) % SIZE] = rgb(nugget_colors[int(rng.integers(0, len(nugget_colors)))])
    return tex


def dioptase_ore():
    """Stone shot through with emerald-green dioptase crystals, the block the game is named for."""
    tex = stone()
    rng = rng_for("dioptase_ore")
    for _ in range(5):
        y, x = rng.integers(2, SIZE - 3, 2)
        for i in range(3):
            tex[y - i, x] = rgb("#0fae7a")
            tex[y - i, x + 1] = rgb("#087a58")
        tex[y - 2, x] = rgb("#7ff2c4")
    return tex


def dioptase_block():
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    facet = ((xs + ys) // 4 + (xs - ys) // 4) % 3
    tex = np.array([rgb("#0a8f66"), rgb("#12b884"), rgb("#07694c")])[facet]
    tex[((xs + ys) % 8 == 0) | ((xs - ys) % 8 == 0)] = rgb("#5fe8b6")
    tex[0, :] = tex[:, 0] = rgb("#07694c")
    return tex


def bedrock():
    return grainy("bedrock", ["#3a3a3e", "#2a2a2e", "#4c4c52", "#1c1c20"], [4, 4, 2, 3], 2, 0.15)


def obsidian():
    tex = grainy("obsidian", ["#1c1430", "#140e24", "#261a40"], [5, 4, 2], 4, 0.10)
    rng = rng_for("obsidian_glint")
    for _ in range(6):
        y, x = rng.integers(0, SIZE, 2)
        tex[y, x] = rgb("#5a4a8c")
    return tex


def sandstone():
    tex = grainy("sandstone", ["#d9c58a", "#cdb97e", "#e3d19a"], [5, 3, 2], 8, 0.04)
    for y in (3, 8, 12):
        tex[y, :] = shade(tex[y, :], 0.86)
    return tex


def mossy_stone():
    tex = cobble()
    moss = blotch(rng_for("moss"), 4)
    green = grainy("moss_green", ["#4c8a2a", "#3f7526", "#5a9c34"], [4, 3, 2], 2, 0.1)
    mask = moss > 0.55
    tex[mask] = green[mask]
    return tex


def clay():
    return grainy("clay", ["#9aa3b0", "#8d96a4", "#a6aebb"], [5, 3, 2], 8, 0.04)


# ---- Building blocks -------------------------------------------------------

def planks():
    rng = rng_for("planks")
    tex = np.zeros((SIZE, SIZE, 3))
    for board in range(4):
        col = [rgb("#b8905a"), rgb("#ae8650"), rgb("#c09a64"), rgb("#a67e4a")][board]
        tex[board * 4:board * 4 + 4] = col
        tex[board * 4 + 3] = rgb("#7a5a34")
        seam = int(rng.integers(2, SIZE - 2))
        tex[board * 4:board * 4 + 3, seam] = rgb("#8a6a3e")
    return shade(tex, 0.94 + 0.12 * rng.random((SIZE, SIZE)))


def cobble():
    rng = rng_for("cobble")
    tex = np.tile(rgb("#5a5a5a"), (SIZE, SIZE, 1))
    centers = [(2, 2), (2, 9), (7, 5), (7, 13), (12, 1), (12, 9), (4, 14), (10, 5), (14, 13)]
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    best = np.full((SIZE, SIZE), 99.0)
    second = np.full((SIZE, SIZE), 99.0)
    owner = np.zeros((SIZE, SIZE), dtype=int)
    for i, (cy, cx) in enumerate(centers):
        dy = np.minimum(np.abs(ys - cy), SIZE - np.abs(ys - cy))
        dx = np.minimum(np.abs(xs - cx), SIZE - np.abs(xs - cx))
        d = np.hypot(dy, dx * 0.8)
        closer = d < best
        second = np.where(closer, best, np.minimum(second, d))
        owner = np.where(closer, i, owner)
        best = np.where(closer, d, best)
    tones = np.array([rgb(c) for c in ("#8e8e8e", "#7c7c7c", "#9c9c9c", "#868686", "#747474")])
    body = tones[owner % len(tones)]
    edge = (second - best) < 1.0
    tex = np.where(edge[..., None], rgb("#565656"), body)
    return shade(tex, 0.93 + 0.14 * rng.random((SIZE, SIZE)))


def brick():
    rng = rng_for("brick")
    tex = np.tile(rgb("#b9b0a2"), (SIZE, SIZE, 1))
    for row in range(4):
        offset = 0 if row % 2 == 0 else 4
        for x in range(SIZE):
            if (x + offset) % 8 != 7:
                tone = ["#a8472e", "#9c3f28", "#b45034"][((x + offset) // 8 + row) % 3]
                tex[row * 4:row * 4 + 3, x] = rgb(tone)
    return shade(tex, 0.93 + 0.14 * rng.random((SIZE, SIZE)))


def stone_brick():
    rng = rng_for("stone_brick")
    tex = np.tile(rgb("#8a8a8a"), (SIZE, SIZE, 1))
    tex = shade(tex, 0.92 + 0.16 * rng.random((SIZE, SIZE)))
    for row in range(2):
        offset = 0 if row == 0 else 8
        tex[row * 8 + 7, :] = rgb("#5c5c5c")
        tex[row * 8:row * 8 + 8, (offset + 15) % SIZE] = rgb("#5c5c5c")
        tex[row * 8, :] = shade(tex[row * 8, :], 1.12)
    return tex


def glass():
    tex = np.tile(rgb("#bfe6f2"), (SIZE, SIZE, 1))
    tex[0, :] = tex[-1, :] = tex[:, 0] = tex[:, -1] = rgb("#e8f8ff")
    for i in range(3, 8):
        tex[i, 10 - i + 3] = rgb("#ffffff")
    for i in range(8, 11):
        tex[i, 22 - i] = rgb("#ffffff")
    return tex


def wool(name, color):
    base = rgb(color)
    rng = rng_for("wool_" + name)
    tex = np.tile(base, (SIZE, SIZE, 1))
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    weave = np.where((xs + ys) % 4 < 2, 1.0, 0.92)
    return shade(tex, weave * (0.95 + 0.1 * rng.random((SIZE, SIZE))))


def bookshelf():
    tex = planks()
    rng = rng_for("bookshelf")
    spines = ["#a03030", "#3050a0", "#308040", "#c0a030", "#703090", "#b06020"]
    for shelf in (1, 9):
        tex[shelf:shelf + 6, 1:15] = rgb("#3a2814")
        x = 1
        while x < 15:
            width = int(rng.integers(1, 3))
            color = rgb(spines[int(rng.integers(0, len(spines)))])
            height = int(rng.integers(4, 7))
            tex[shelf + 6 - height:shelf + 6, x:min(15, x + width)] = color
            x += width
    return tex


def crate():
    tex = planks()
    tex[0, :] = tex[-1, :] = tex[:, 0] = tex[:, -1] = rgb("#6a4c28")
    for i in range(1, 15):
        tex[i, i] = rgb("#7a5a34")
        tex[i, 15 - i] = rgb("#7a5a34")
    return tex


# ---- Light and circuit blocks ----------------------------------------------

def lantern():
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    dist = np.hypot(ys - 7.5, xs - 7.5) / 9.0
    tex = ramp(dist, ["#fffbe0", "#ffe98a", "#ffc832", "#e89a1c"])
    tex[0, :] = tex[-1, :] = tex[:, 0] = tex[:, -1] = rgb("#5a4a2a")
    tex[7:9, :] = shade(tex[7:9, :], 0.8)
    tex[:, 7:9] = shade(tex[:, 7:9], 0.8)
    return tex


def circuit_plate(name):
    """The dark board every circuit block is drawn on."""
    tex = grainy(name, ["#2c3a34", "#26332e", "#32413a"], [5, 3, 2], 8, 0.04)
    tex[0, :] = tex[:, 0] = rgb("#3e5048")
    tex[-1, :] = tex[:, -1] = rgb("#1a2420")
    return tex


def wire(on):
    """A cross of copper trace; glowing green when it carries a signal."""
    tex = circuit_plate("wire")
    trace = rgb("#56f0b0") if on else rgb("#a8683a")
    core = rgb("#e8fff4") if on else rgb("#c88850")
    tex[6:10, 1:15] = trace
    tex[1:15, 6:10] = trace
    tex[7:9, 1:15] = core
    tex[1:15, 7:9] = core
    return tex


def switch(on):
    tex = circuit_plate("switch")
    tex[3:13, 3:13] = rgb("#4a5a54")
    knob = rgb("#56f0b0") if on else rgb("#c04030")
    y = 4 if on else 9
    tex[y:y + 3, 5:11] = knob
    tex[y, 5:11] = np.clip(knob * 1.3, 0, 1)
    return tex


def lamp(on):
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    dist = np.hypot(ys - 7.5, xs - 7.5) / 9.0
    if on:
        tex = ramp(dist, ["#ffffff", "#f4ffd0", "#d8f078", "#a8c840"])
    else:
        tex = ramp(dist, ["#5a6038", "#4a5030", "#3c4228", "#30351f"])
    tex[0, :] = tex[-1, :] = tex[:, 0] = tex[:, -1] = rgb("#2a2e1c")
    for i in (5, 10):
        tex[i, 1:15] = shade(tex[i, 1:15], 0.85)
        tex[1:15, i] = shade(tex[1:15, i], 0.85)
    return tex


def inverter(on):
    """A NOT gate: a triangle with a bubble, lit when its output is on."""
    tex = circuit_plate("inverter")
    color = rgb("#56f0b0") if on else rgb("#c88850")
    for row in range(7):
        tex[4 + row, 3:4 + (row if row < 4 else 6 - row) * 2] = color
    tex[6:9, 11:14] = color
    tex[7, 12] = rgb("#26332e")
    return tex


def blast_charge_side():
    tex = np.tile(rgb("#8c2a1c"), (SIZE, SIZE, 1))
    tex = shade(tex, 0.92 + 0.16 * rng_for("blast").random((SIZE, SIZE)))
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    band = (ys >= 5) & (ys < 11)
    stripes = ((xs + ys) // 3) % 2 == 0
    tex[band & stripes] = rgb("#f2c81e")
    tex[band & ~stripes] = rgb("#22201c")
    tex[4, :] = tex[11, :] = rgb("#22201c")
    return tex


def blast_charge_top():
    tex = np.tile(rgb("#8c2a1c"), (SIZE, SIZE, 1))
    tex = shade(tex, 0.92 + 0.16 * rng_for("blast_top").random((SIZE, SIZE)))
    tex[6:10, 6:10] = rgb("#22201c")
    tex[7:9, 7:9] = rgb("#e8e0d0")
    tex[0, :] = tex[-1, :] = tex[:, 0] = tex[:, -1] = rgb("#5a1a10")
    return tex


WOOLS = [("white", "#eeeeee"), ("red", "#c0392b"), ("orange", "#e08a1e"),
         ("yellow", "#e8cf2a"), ("green", "#4a9a3a"), ("cyan", "#2aa6b0"),
         ("blue", "#2f5fc8"), ("purple", "#8a3fb0"), ("black", "#26262a")]


def build():
    """Return (names, textures): textures[i] is the (16, 16, 3) image named names[i]."""
    items = [
        ("grass_top", grass_top()), ("grass_side", grass_side()), ("dirt", dirt()),
        ("stone", stone()), ("sand", sand()), ("gravel", gravel()),
        ("snow", snow()), ("snow_side", snow_side()), ("ice", ice()),
        ("water0", water(0)), ("water1", water(1)), ("water2", water(2)), ("water3", water(3)),
        ("lava0", lava(0)), ("lava1", lava(1)), ("lava2", lava(2)), ("lava3", lava(3)),
        ("log_side", log_side()), ("log_top", log_top()), ("leaves", leaves()),
        ("pine_leaves", pine_leaves()), ("cactus_side", cactus_side()), ("cactus_top", cactus_top()),
        ("coal_ore", ore("coal_ore", ["#26262a", "#3a3a40"])),
        ("iron_ore", ore("iron_ore", ["#d8a888", "#c08c68"])),
        ("gold_ore", ore("gold_ore", ["#f8d848", "#e0b020"])),
        ("dioptase_ore", dioptase_ore()), ("dioptase_block", dioptase_block()),
        ("bedrock", bedrock()), ("obsidian", obsidian()), ("sandstone", sandstone()),
        ("mossy_stone", mossy_stone()), ("clay", clay()),
        ("planks", planks()), ("cobble", cobble()), ("brick", brick()),
        ("stone_brick", stone_brick()), ("glass", glass()), ("bookshelf", bookshelf()),
        ("crate", crate()),
        ("lantern", lantern()),
        ("wire_off", wire(False)), ("wire_on", wire(True)),
        ("switch_off", switch(False)), ("switch_on", switch(True)),
        ("lamp_off", lamp(False)), ("lamp_on", lamp(True)),
        ("inverter_off", inverter(False)), ("inverter_on", inverter(True)),
        ("blast_side", blast_charge_side()), ("blast_top", blast_charge_top()),
    ]
    items += [("wool_" + name, wool(name, color)) for name, color in WOOLS]
    names = [n for n, _ in items]
    textures = [np.clip(t, 0, 1) for _, t in items]
    return names, textures
