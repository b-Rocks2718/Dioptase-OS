"""A workshop put together by hand. The pale stone still shows strokes of
limewash. Everything one works with has a much closer grain, from cork and
pinned scraps to the punched margins of the continuous stationery.
"""
from functools import partial

import numpy as np

from .draw import N, cloud, solid


def whitewash(v, grade):
    """Overlap passes of a broad brush, leaving dry bristles and chisel cuts at the corners."""
    side = (32, 32, 64, 128)[grade]
    n = max(N, side)
    rng = np.random.default_rng(110 + v)
    img = solid((0.884, 0.87, 0.823), n)
    y, x = np.mgrid[:n, :n]
    # Each brushful stops short in places where the bristles run out of paint.
    for _ in range(n * n // 125):
        a, b = rng.integers(-12, n, 2)
        width = rng.integers(5, 12)
        length = rng.integers(12, 32)
        slant = rng.uniform(-0.43, 0.43)
        cross = (x - a + slant * (y - b)).astype(int)
        depth = y - b - slant * (x - a)
        fringe = rng.integers(-4, 3, width)
        paint = rng.uniform(-0.079, 0.058) + rng.uniform(-0.02, 0.02, width)
        inside = (cross >= 0) & (cross < width) & (depth >= 0) & (depth < length + fringe[cross % width])
        img[inside] = (0.878, 0.867, 0.826) + paint[cross[inside], None]
    img += 0.045 * cloud(9, 310 + v, n)[..., None]
    u, w = x % side, y % side
    i, j = np.minimum(u, side - 1 - u), np.minimum(w, side - 1 - w)
    d = np.minimum(i, j)
    lip = (2, 3, 5, 8)[grade]
    img[d < lip] *= 0.92
    img[d < (lip + 1) // 2] *= 0.84
    img[d < max(1, grade)] = (0.415, 0.402, 0.368)
    if grade == 0:
        img[(u == 0) | (w == 0)] = (0.68, 0.664, 0.615)
    # Diagonal tally marks read the same on walls facing either way.
    for k in range(grade):
        line = 2 * lip + 3 + grade + (grade + 1) * k
        img[(d >= lip) & (i + j >= line) & (i + j < line + grade)] *= 0.61
    return img


def concrete(v):
    """The grain of the shuttering runs horizontally between pairs of tie holes."""
    y, x = np.mgrid[:N, :N]
    rng = np.random.default_rng(350 + v)
    img = solid((0.435, 0.424, 0.39))
    streaks = cloud(7, 352)[(y * 5) % N, x]
    faces = rng.uniform(-0.039, 0.039, (4,))[y // 16]
    img += (faces + 0.055 * streaks + 0.062 * cloud(6, 367 + v))[..., None]
    img[(y % 16 == 0) | (x == 0)] *= 0.68
    img[y % 16 == 1] *= 1.085
    hole = (abs(x - 31.5) - 24)**2 + (abs(y - 31.5) - 24)**2
    img[hole < 6.5] *= 0.69
    img[hole < 2] *= 0.47
    return img


def lino(v):
    """Flecked sheet linoleum, laid in one piece with a faint marbled swirl."""
    n = 2 * N
    x = np.arange(n)
    rng = np.random.default_rng(391)
    stone = cloud(7, 376, n)
    flecks = cloud(23, 386, n)
    img = solid((0.324, 0.448, 0.428), n)
    wave = np.sin(8 * stone + 2 * flecks + x * 6 * np.pi / n)
    img += (0.041 * wave + 0.085 * stone)[..., None]
    img[flecks > 0.438] += (0.077, 0.073, 0.049)
    img[flecks < -0.46] -= (0.05, 0.081, 0.06)
    for _ in range(130):
        a, b = rng.integers(n, size=2)
        img[a, b:b + 2] = (0.586, 0.63, 0.531) if a % 2 else (0.192, 0.316, 0.34)
    return img


def raised(v):
    """A rubber-edged access panel perforated in two banks for the fans below."""
    y, x = np.mgrid[:N, :N]
    u, w = abs(x - 31.5), abs(y - 31.5)
    img = solid((0.404, 0.442, 0.442))
    img += 0.047 * cloud(4, 401 + v)[..., None]
    img[np.maximum(u, w) > 29] *= 0.61
    img[np.maximum(u, w) > 31] = (0.102, 0.112, 0.117)
    bolt = (u - 26)**2 + (w - 26)**2
    img[bolt < 5] *= 0.46
    if v != 1:
        zone = (u < 22) & (w < 20) & (w >= 4)
        hole = zone & (x % 5 <= 2) & (y % 4 <= 1)
        img[zone] *= 0.9
        img[hole] = (0.11, 0.14, 0.136)
    return img


def cables(v, floor=False):
    """A bound loom along a wall, or sunk into a north-running floor trench."""
    y, x = np.mgrid[:N, :N]
    img = raised(1) if floor else concrete(v)
    u = abs(x - 31.5)
    if floor:
        img[u < 27] = (0.223, 0.268, 0.273)
        img[u < 25] = (0.076, 0.085, 0.089)
    # Keep ends straight so either tied or loose stretches can meet.
    bow = np.sin(np.pi * y / N)**2
    loom = ((15, 4, (0.25, 0.212, 0.18)), (22, 5, (0.219, 0.26, 0.26)),
            (30, 4, (0.62, 0.327, 0.195)), (39, 6, (0.122, 0.178, 0.191)),
            (48, 3, (0.674, 0.576, 0.342)), (45, 2, (0.168, 0.231, 0.215)),
            (34, 2, (0.373, 0.462, 0.41)), (21, 2, (0.581, 0.545, 0.462)))
    for i, (centre, radius, colour) in enumerate(loom):
        offset = bow * np.sin(i * 2 + (1 + v) * 2 * np.pi * y / N)
        d = abs(x - centre - offset * (2 if i < 5 else 7)) / radius
        img[d < 1.25] = (0.055, 0.069, 0.076)
        cable = d < 1
        img[cable] = colour * (1 - 0.47 * d[cable, None]**2)
    for a in (6, 38) if floor else (6,):
        band = (y >= a) & (y < a + 7) & (u < 27)
        img[band] = (0.329, 0.347, 0.342)
        img[band & ((y == a) | (y == a + 6))] *= 0.46
        img[band & (abs(u - 24) < 1) & (abs(y - a - 3) <= 1)] *= 0.39
    return img


def wood(v):
    """Long walnut fibres turn around an oval in the desk veneer."""
    n = 2 * N
    y, x = np.mgrid[:n, :n]
    grain = cloud(7, 424, n)[(y * 4) % n, x]
    dx = (x - 45 + n // 2) % n - n // 2
    dy = (y - 82 + n // 2) % n - n // 2
    curl = np.hypot(dx / 3.6, dy)
    cut = 2 * np.pi * (y * 24 / n + 0.29 * cloud(4, 412, n) + 1.3 * np.exp(-curl / 6))
    img = solid((0.519, 0.317, 0.178), n)
    tone = 0.032 * np.sin(cut) + 0.086 * grain + 0.034 * np.sin(cut / 4)
    img += tone[..., None] * (1.1, 0.82, 0.57)
    img[curl < 2.25] *= 0.71
    return img


def cork(v):
    """Thumbtacks, index cards and a little plan of two rooms on a cork noticeboard."""
    n = 2 * N
    y, x = np.mgrid[:n, :n]
    rng = np.random.default_rng(610)
    board = solid((0.568, 0.345, 0.199), n)
    board += (0.166 * cloud(42, 501, n) + 0.067 * cloud(8, 509, n))[..., None]
    border = np.maximum(abs(x - 63.5), abs(y - 63.5))
    board[border > 59] = (0.338, 0.211, 0.122)
    board[border > 62] *= 0.5
    cream, yellow = (0.864, 0.802, 0.655), (0.924, 0.708, 0.287)
    blue, rose = (0.538, 0.7, 0.724), (0.836, 0.437, 0.317)
    ink = (0.18, 0.202, 0.229)
    for a, b, width, height, angle, paper in (
            (29, 33, 33, 45, -0.08, cream), (66, 30, 42, 32, 0.04, blue),
            (102, 36, 25, 44, 0.11, cream), (40, 87, 46, 33, 0.06, cream),
            (44, 58, 24, 22, 0.16, yellow), (100, 72, 31, 21, -0.12, rose),
            (94, 96, 35, 25, -0.06, cream), (76, 103, 21, 19, 0.09, yellow)):
        i = np.rint(x - a + (y - b) * angle).astype(int) + width // 2
        j = np.rint(y - b - (x - a) * angle).astype(int) + height // 2
        card = (i >= 0) & (i < width) & (j >= 0) & (j < height)
        board[card] = paper
        if paper == blue:
            # A floor plan, with a door in the shared wall.
            for left, top, right, bottom in ((6, 9, 22, 25), (22, 5, 34, 21)):
                room = (i >= left) & (i <= right) & (j >= top) & (j <= bottom)
                wall = (i == left) | (i == right) | (j == top) | (j == bottom)
                board[room & wall] = ink
            board[(i == 22) & (j >= 13) & (j <= 16)] = blue
            board[(i >= 11) & (i <= 14) & (j >= 14) & (j <= 17)] = rose
        else:
            for line in range(7, height - 3, 4):
                end = rng.integers(width // 2, width - 2)
                dash = (i >= 4) & (i < end) & (j == line) & ((i + line) % 7 != 0)
                board[dash] = ink
            if paper == cream:
                board[(i >= 4) & (i < width // 2) & (j >= 4) & (j <= 5)] = rose
        pin = (i - width // 2)**2 + (j - 2)**2
        board[pin <= 5] = ink
        board[pin <= 2] = (0.801, 0.158, 0.093) if b < 60 else (0.12, 0.42, 0.35)
    return board[::-1]


def listing(v):
    """Tractor-feed holes, green bars, indented text blocks and one correction in red."""
    rng = np.random.default_rng(568 + v)
    y, x = np.mgrid[:N, :N]
    margin = np.minimum(x, 63 - x)
    img = solid((0.804, 0.813, 0.673))
    img[(y % 8 < 4) & (margin > 5)] = (0.546, 0.693, 0.491)
    img[(margin == 5) | (margin == 0)] *= 0.74
    img[(margin >= 2) & (margin <= 3) & (y % 8 < 2)] = (0.207, 0.211, 0.184)
    img[(y == 0) & (x % 4 < 2)] *= 0.55
    for j in range(3, 62, 4):
        if j in (19, 47):
            continue
        img[j, 7:11] *= 0.46
        start = 13 + (j // 8 % 4) * 2
        stop = rng.integers(32, 55)
        for i in range(start, stop, 6):
            length = rng.integers(2, 6)
            img[j, i:i + length] *= 0.35
            img[j - 1, i:i + length:2] *= 0.62
    if v == 1:
        img[36:38, 13:39] = (0.693, 0.195, 0.146)
        img[32:38, 53:55] = (0.693, 0.195, 0.146)
    return img[::-1]


def books(v):
    """Cloth bindings in uneven runs, a few repaired with paper labels."""
    rng = np.random.default_rng(627 + v)
    cloth = ((0.161, 0.292, 0.245), (0.528, 0.197, 0.136), (0.67, 0.464, 0.208),
             (0.17, 0.226, 0.294), (0.377, 0.187, 0.175), (0.527, 0.444, 0.296))
    img = solid((0.093, 0.075, 0.062))
    for shelf in (img[:32], img[32:]):
        shelf[:4] = (0.39, 0.23, 0.148)
        shelf[0] *= 0.49
        shelf[3] *= 1.21
        x = 0
        while x < N - 4:
            width = min(rng.integers(4, 9), N - x)
            height = rng.integers(16, 28)
            spine = shelf[4:4 + height, x:x + width - 1]
            spine[:] = cloth[rng.integers(len(cloth))]
            spine[[2, height - 4]] = (0.719, 0.536, 0.261)
            if rng.random() < 0.4:
                spine[4:9, 1:-1] = (0.79, 0.751, 0.61)
                spine[6, 1:-1] *= 0.42
            else:
                spine[-9:-5:2, 1:-1] *= 1.48
            spine[:, [0, -1]] *= 0.76
            x += width
    return img


def rack(v):
    """Stacked drives and vent grilles. A few lamps are still on after hours."""
    rng = np.random.default_rng(723 + v)
    img = solid((0.08, 0.093, 0.099))
    img[:, :4] = img[:, -4:] = (0.32, 0.33, 0.309)
    img[:, [0, -1]] *= 0.47
    for j in (0, 16, 32, 48):
        img[j + 6:j + 9, [1, 2, 61, 62]] *= 0.34
        panel = img[j + 1:j + 15, 5:-5]
        panel[:] = (0.265, 0.285, 0.271)
        panel[:, [1, 2, -2, -3]] *= 0.5
        if (j // 16 + v) % 3 == 0:
            panel[:, 4:50] *= 0.72
            panel[2:12, 6:39:2] *= 0.24
            panel[5:10, 42:47] = (0.089, 0.105, 0.117)
            panel[6:9, 43:46] = (0.933, 0.456, 0.133)
        else:
            panel[:, 4:38] = (0.457, 0.453, 0.393)
            panel[5:9, 7:35] = (0.062, 0.072, 0.061)
            panel[2:4, 7:15] *= 1.6
            panel[3:11, 29:32] = (0.185, 0.182, 0.145)
            panel[3:11, 39:49] *= 0.42
            for i in (40, 45):
                if rng.random() < 0.57:
                    panel[5:8, i:i + 3] = (0.482, 0.94, 0.468) if i == 40 else (0.94, 0.56, 0.155)
    return img


def monitor(v):
    """A curved green phosphor face set into old putty-coloured plastic."""
    y, x = np.mgrid[:N, :N]
    u, w = abs(x - 31.5), abs(y - 34.5)
    edge = (u / 26)**6 + (w / 20)**6
    img = solid((0.48, 0.466, 0.395))
    img[(u > 30) | (y < 2) | (y >= 62)] *= 0.54
    img[edge < 1.75] = (0.19, 0.192, 0.156)
    img[edge < 1.22] = (0.052, 0.085, 0.065)
    face = edge < 0.94
    img[face] = (0.062, 0.293, 0.164) * (1 - 0.45 * edge[face, None])
    rng = np.random.default_rng(794)
    for j, length in enumerate((26, 36, 21, 0, 32, 13, 5)):
        for i in range(0, length, 3):
            a, b = i + 12, 49 - 4 * j
            img[b:b + 2, a:a + 2] = (0.333, 0.81, 0.396)
            img[b, a + rng.integers(2)] *= 0.44
    img[24:27, 19:22] = (0.668, 0.94, 0.56)
    img[5:9, 47:55] = (0.165, 0.152, 0.139)
    img[6:8, 42:45] = (0.589, 0.918, 0.36)
    img[5:9, 8:25:2] *= 0.4
    return img


def lamp(v):
    """Green glass rolled around a warm diffuser in a narrow brass frame."""
    y, x = np.mgrid[:N, :N]
    u, w = abs(x - 31.5), abs(y - 31.5)
    img = solid((0.151, 0.129, 0.074))
    rim = np.maximum(np.maximum(u, w), u + w - 19)
    img[rim <= 30] = (0.549, 0.345, 0.134)
    img[rim <= 28] = (0.074, 0.32, 0.189)
    img[rim <= 24] = (0.082, 0.477, 0.247)
    opening = np.hypot(np.maximum(u - 9, 0), w)
    img[opening < 16] = (0.755, 0.556, 0.187)
    img[opening < 14] = (0.94, 0.685, 0.264)
    img[opening < 12] = (0.94, 0.846, 0.558)
    img[opening < 8] = (0.94, 0.914, 0.755)
    return img


def window(v):
    """A dark sash for closed walls. The lower panes hold the rooftops and an aerial."""
    y, x = np.mgrid[:N, :N]
    rng = np.random.default_rng(882 + v)
    img = solid((0.058, 0.097, 0.189))
    img += 0.124 * (1 - y / N)[..., None] * (0.53, 0.65, 0.87)
    for _ in range(16):
        a, b = rng.integers(2, 62, 2)
        img[b, a] = (0.443, 0.561, 0.703)
    for i in range(0, 64, 16):
        eave = rng.integers(8, 17)
        img[y < eave + 8 - abs(x - i - 8)] = (0.046, 0.06, 0.099)
        img[:eave, i:i + 16] = (0.073, 0.089, 0.126)
        img[:eave + 8, i + 2:i + 5] = (0.054, 0.064, 0.082)
    img[14:33, 47] = img[[27, 30], 42:53] = (0.032, 0.036, 0.044)
    frame = np.minimum(np.minimum(x, 63 - x), np.minimum(y, 63 - y))
    img[(frame <= 3) | (abs(x - 31.5) < 2) | (abs(y - 39.5) < 2)] = (0.257, 0.212, 0.173)
    img[frame == 0] *= 0.43
    return img


TEXTURES = {
    "kernel_fine": (1, 2, partial(whitewash, grade=0)),
    "kernel_plain": (1, 2, partial(whitewash, grade=1)),
    "kernel_coarse": (1, 4, partial(whitewash, grade=2)),
    "kernel_great": (2, 1, partial(whitewash, grade=3)),
    "kernel_concrete": (1, 4, concrete),
    "kernel_lino": (2, 1, lino),
    "kernel_raised": (1, 4, raised),
    "kernel_cables": (1, 2, cables),
    "kernel_channel": (1, 2, partial(cables, floor=True)),
    "kernel_wood": (2, 1, wood),
    "kernel_cork": (2, 1, cork),
    "kernel_listing": (1, 4, listing),
    "kernel_books": (1, 4, books),
    "kernel_rack": (1, 4, rack),
    "kernel_monitor": (1, 1, monitor),
    "kernel_lamp": (1, 1, lamp),
    "kernel_window": (1, 2, window),
}
