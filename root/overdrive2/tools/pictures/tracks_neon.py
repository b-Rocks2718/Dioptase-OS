"""What the tracks of the Grand Prix show by night and in tunnels: the lenses of a traffic light as high as a house, a
board of small lamps that points or forbids, people with lights in their hands, tubes of light in eight colours, the
yellow net on a road where trams cross, tiles of an underpass, a low wall with a tube along it, stalls of a night market.

A picture is drawn with a few inks. Each ink has a colour and a least light, so that what shines goes on shining in the
dark, and what is painted takes the light of the street.
"""
import numpy as np
from PIL import Image, ImageDraw
from .letters import lettering
from .paint import Brush, X, Y, tile, tone

HOLE, BLACK, NAVY, STEEL, PLUM, RED, AMBER, GREEN, PINK, CYAN, GOLD, MILK, BLUE, SKIN, WHITE, ORANGE, VIOLET, DIM = range(18)
SWATCH = np.array([[0, 0, 0], [18, 16, 26], [30, 30, 62], [96, 100, 122], [84, 34, 84], [255, 44, 40], [255, 176, 34], [44, 255, 122],
                   [250, 54, 134], [44, 206, 250], [255, 204, 92], [255, 236, 196], [44, 72, 176], [214, 142, 104], [255, 255, 250],
                   [255, 116, 34], [156, 84, 255], [52, 46, 76]])
FLOOR = np.array([0, 0, 0, 0, 0, 28, 28, 28, 24, 24, 20, 20, 12, 8, 28, 24, 24, 8])


class Sheet:
    """A picture of inks, 128 points each way."""

    def __init__(self, ground=HOLE):
        self.image = Image.new('L', (128, 128), ground)
        self.pen = ImageDraw.Draw(self.image)

    def words(self, text, box, ink, thick=4, lean=0):
        """Letters of single strokes in a rectangle."""
        self.image.paste(ink, (0, 0, 128, 128), Image.fromarray(lettering(text, box, thick, lean)))

    def done(self, name, least=None):
        """The picture as the catalogue wants it; `least`: another light for some inks."""
        a = np.asarray(self.image)
        floor = FLOOR.copy()
        for ink, light in (least or {}).items():
            floor[ink] = light
        return name, SWATCH[a], floor[a], a == HOLE


def lens(name, ink, hot):
    """One light of a signal in its black box, with a hood over it, made of points as such lamps are."""
    s = Sheet(BLACK)
    d = s.pen
    d.rectangle((0, 0, 127, 127), BLACK, STEEL, 3)
    d.ellipse((8, 8, 119, 119), DIM)
    d.ellipse((14, 14, 113, 113), ink)
    d.ellipse((38, 38, 89, 89), hot)
    a = np.asarray(s.image).copy()
    a[(X % 8 < 2) & (Y % 8 < 2) & (a == ink)] = BLACK
    s.image = Image.fromarray(a)
    ImageDraw.Draw(s.image).arc((4, 4, 123, 123), 185, 355, STEEL, 5)
    return s.done(name)


def lamps_board(name, ink, strokes, thick):
    """A sign of round lamps on black: thick strokes seen through a screen of holes."""
    s = Sheet(BLACK)
    for line in strokes:
        s.pen.line(line, ink, thick, joint='curve')
    a = np.asarray(s.image).copy()
    a[((X % 8 - 3.5) ** 2 + (Y % 8 - 3.5) ** 2 > 14) & (a == ink)] = BLACK
    s.image = Image.fromarray(a)
    ImageDraw.Draw(s.image).rectangle((0, 0, 127, 127), None, STEEL, 3)
    return s.done(name)


def people(name, seed):
    """Eight metres of people behind a wall, in the light of what they wave."""
    s = Sheet()
    d = s.pen
    rng = np.random.default_rng(seed)
    coats = [NAVY, PLUM, BLUE, DIM, STEEL, PLUM]
    sticks = [PINK, CYAN, GOLD, GREEN, ORANGE, VIOLET]
    for row, low in ((0, 40), (1, 58), (2, 80)):
        for k in range(9):
            x = int(k * 14.4 + row % 2 * 7 + rng.integers(-2, 3))
            y = int(low + rng.integers(-6, 7))
            coat = coats[rng.integers(6)]
            d.rounded_rectangle((x - 1, y + 10, x + 12, 127), 4, coat)
            d.ellipse((x + 1, y, x + 10, y + 11), SKIN)
            d.pieslice((x + 1, y - 1, x + 10, y + 9), 180, 360, coats[rng.integers(6)])
            if rng.random() < .62:
                ink = sticks[rng.integers(6)]
                up = int(rng.integers(12, 24))
                side = int(rng.integers(-7, 8))
                d.line((x + 6, y + 18, x + 6 + side, y - 4), SKIN, 3)
                d.line((x + 6 + side, y - 4, x + 6 + side + side // 2, y - up), ink, 3)
    return s.done(name)


def tubes(name):
    """Eight bands of light, sixteen points high each: red, amber, green, cyan, pink, violet, white, orange. A face
    takes the row it wants."""
    rgb = np.zeros((128, 128, 3))
    for k, ink in enumerate((RED, AMBER, GREEN, CYAN, PINK, VIOLET, WHITE, ORANGE)):
        rgb[k * 16:k * 16 + 16] = SWATCH[ink] * .86 + 34 * (abs(Y[k * 16:k * 16 + 16, :, None] % 16 - 7.5) < 4)
    return tile(name, rgb, 28)


def net(name):
    """Where nobody may stop: yellow lines crosswise in a frame, eight metres each way, with holes between them."""
    b = Brush(8)
    worn = b.n(30) > 1.35
    line = ((X + Y) % 32 < 5) | ((X - Y) % 32 < 5)
    return tile(name, tone([246, 196, 46], b.n() * 9), 12, ~line | worn)


def rails(name):
    """Two rails of a tram and nothing between them, four metres wide: they go over whatever road is there."""
    t = np.minimum(abs(X - 28), abs(X - 100))
    rgb = np.where((t < 3)[..., None], [206, 212, 232], [34, 32, 46])
    return tile(name, rgb, np.where(t < 3, 8, 0), t > 6)


def tiles(name):
    """The wall of an underpass: glazed tiles, a band in two colours with a tube over it, a dark foot."""
    b = Brush(31)
    rgb = tone([176, 190, 204], b.n(16) * 7)
    rgb[(X % 16 < 1) | (Y % 8 < 1)] = [112, 120, 142]
    rgb[(Y > 52) & (Y < 70)] = [32, 96, 170]
    rgb[(Y > 58) & (Y < 64)] = [250, 188, 48]
    rgb[Y > 108] = [44, 42, 62]
    tube = (Y > 5) & (Y < 13)
    rgb[tube] = [210, 246, 255]
    return tile(name, rgb, np.where(tube, 24, np.where((Y > 52) & (Y < 70), 12, 0)))


def low_wall(name, ink, spark):
    """Four metres of a wall one metre high: a tube along its top, arrows of light that say which way one races."""
    s = Sheet(NAVY)
    d = s.pen
    d.rectangle((0, 112, 127, 127), BLACK)
    d.rectangle((0, 0, 127, 22), ink)
    d.rectangle((0, 8, 127, 13), WHITE)
    for x in (12, 76):
        d.line([(x, 40), (x + 30, 70), (x, 100)], spark, 13, joint='curve')
    return s.done(name, {NAVY: 8})


def stall(name, cloth, seed):
    """Four metres of a night market: a striped roof, lanterns, boxes of fruit, somebody behind them."""
    s = Sheet(BLACK)
    d = s.pen
    rng = np.random.default_rng(seed)
    d.rectangle((0, 40, 127, 88), PLUM)
    for x in range(0, 128, 16):
        d.polygon([(x, 0), (x + 16, 0), (x + 16, 30), (x + 8, 38), (x, 30)], cloth if x // 16 % 2 else MILK)
    for x in (18, 62, 108):
        d.ellipse((x - 8, 40, x + 8, 56), GOLD)
        d.ellipse((x - 4, 44, x + 4, 52), WHITE)
    for x in (38, 88):
        d.rounded_rectangle((x - 9, 62, x + 9, 96), 4, BLUE if x < 60 else RED)
        d.ellipse((x - 6, 50, x + 6, 63), SKIN)
    d.rectangle((0, 84, 127, 127), DIM)
    fruit = [ORANGE, RED, GREEN, AMBER, PINK]
    for k in range(4):
        ink = fruit[(k + seed) % 5]
        for i in range(12):
            x, y = k * 32 + 4 + rng.integers(0, 24), 86 + rng.integers(0, 14)
            d.ellipse((x - 4, y - 4, x + 4, y + 4), ink)
    d.rectangle((0, 104, 127, 108), GOLD)
    return s.done(name, {MILK: 12, cloth: 12, SKIN: 12, BLUE: 8, RED: 12, GREEN: 12, ORANGE: 16, AMBER: 16, PINK: 12, PLUM: 8})


def paintings():
    """In this order for good: the game counts them."""
    yield lens('lens_red', RED, ORANGE)
    yield lens('lens_amber', AMBER, MILK)
    yield lens('lens_green', GREEN, WHITE)
    yield lamps_board('led_go', GREEN, [[(64, 112), (64, 24)], [(26, 60), (64, 20), (102, 60)]], 24)
    yield lamps_board('led_stop', RED, [[(24, 24), (104, 104)], [(104, 24), (24, 104)]], 24)
    yield people('crowd_night_a', 5)
    yield people('crowd_night_b', 23)
    yield tubes('tubes')
    yield net('road_net')
    yield rails('road_rails')
    yield tiles('tiles_under')
    yield low_wall('wall_pink', PINK, CYAN)
    yield low_wall('wall_cyan', CYAN, PINK)
    yield low_wall('wall_gold', ORANGE, GOLD)
    yield stall('stall_a', RED, 1)
    yield stall('stall_b', GREEN, 3)
