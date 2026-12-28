"""Pictures of the Grand Prix that lie over the race: large numbers for the place, what comes out of the cassettes, the
lamps of the start. All are drawn eight times as large and brought down, with a dark rim that holds against a bright sky.
"""
import math
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter

K = 8
INK = (22, 18, 34)


def small(im, rim=1):
    """Down to its size, with a rim of ink round everything."""
    w, h = im.width // K, im.height // K
    out = im.resize((w, h), Image.LANCZOS)
    alpha = out.getchannel("A").point(lambda a: 255 if a > 110 else 0)
    solid = Image.new("RGBA", (w, h), INK + (255,))
    flat = Image.alpha_composite(solid, out)
    wide = alpha
    for _ in range(rim):
        wide = ImageChops.lighter(wide, wide.filter(ImageFilter.MaxFilter(3)))
    flat.paste(INK + (255,), mask=ImageChops.subtract(wide, alpha))
    flat.putalpha(wide)
    return flat


def sheet(w, h):
    im = Image.new("RGBA", (w * K, h * K), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


# A number as seven slanted bars would be dull: these are strokes of a broad brush, leaning forward.
STROKES = {
    0: [[(4, 3), (11, 3), (13, 6), (13, 19), (11, 22), (4, 22), (2, 19), (2, 6), (4, 3)]],
    1: [[(4, 7), (9, 3), (9, 22)]],
    2: [[(2, 7), (4, 3), (11, 3), (13, 6), (13, 9), (3, 19), (2, 22), (13, 22)]],
    3: [[(2, 4), (12, 3), (13, 6), (12, 11), (6, 12), (12, 13), (13, 18), (11, 22), (4, 22), (2, 19)]],
    4: [[(10, 22), (10, 3), (2, 15), (2, 16), (14, 16)]],
    5: [[(12, 3), (3, 3), (3, 11), (10, 11), (13, 14), (13, 19), (11, 22), (4, 22), (2, 20)]],
    6: [[(12, 4), (9, 3), (5, 3), (2, 8), (2, 19), (4, 22), (11, 22), (13, 19), (13, 14), (11, 11), (3, 12)]],
    7: [[(2, 3), (13, 3), (12, 7), (6, 22)]],
    8: [[(5, 3), (10, 3), (12, 6), (11, 10), (4, 13), (2, 17), (4, 22), (11, 22), (13, 18), (11, 13), (4, 10), (3, 6), (5, 3)]],
    9: [[(12, 13), (4, 13), (2, 10), (2, 6), (4, 3), (11, 3), (13, 6), (13, 17), (10, 22), (4, 22)]],
}


def digit(n, w=22, h=30, top=(255, 250, 225), foot=(255, 178, 60)):
    """One of the large ones: light above, amber below."""
    mask = Image.new("L", (w * K, h * K), 0)
    d = ImageDraw.Draw(mask)
    s = K * (h - 5) / 25
    for line in STROKES[n]:
        pts = [(x * s * 1.02 + (24 - y) * s * .17 + K * .5, y * s + K * .6) for x, y in line]
        d.line(pts, fill=255, width=int(4.1 * s), joint="curve")
        for x, y in pts:
            r = 2.05 * s
            d.ellipse((x - r, y - r, x + r, y + r), fill=255)
    fill = Image.new("RGBA", mask.size)
    f = ImageDraw.Draw(fill)
    for y in range(fill.height):
        t = min(max((y / fill.height - .25) / .55, 0), 1)
        f.line((0, y, fill.width, y), fill=tuple(int(a + (b - a) * t) for a, b in zip(top, foot)) + (255,))
    im = Image.new("RGBA", mask.size, (0, 0, 0, 0))
    im.paste(fill, mask=mask)
    return small(im)


def scaled(pts, k=K):
    return [(x * k, y * k) for x, y in pts]


def nitro(d):
    d.rounded_rectangle((7 * K, 7 * K, 17 * K, 21 * K), 3 * K, (60, 130, 240))
    d.rounded_rectangle((8.5 * K, 8 * K, 11 * K, 20 * K), K, (150, 205, 255))
    d.rectangle((9.5 * K, 3.5 * K, 14.5 * K, 7 * K), (190, 196, 210))
    d.polygon(scaled([(12.5, 10), (9.5, 15), (12, 15), (11, 19), (15, 13.5), (12.5, 13.5), (14, 10)]), (255, 240, 120))


def flare(d):
    d.polygon(scaled([(3, 21), (6, 13), (15, 6), (18, 9), (11, 18)]), (235, 70, 50))
    d.polygon(scaled([(5, 18), (7, 13), (15, 6), (16, 7), (8, 15)]), (255, 150, 110))
    for a in range(8):
        x, y = 18 + 5 * math.cos(a * math.pi / 4), 6 + 5 * math.sin(a * math.pi / 4)
        d.line(scaled([(18, 6), (x, y)]), (255, 230, 110), int(1.5 * K))
    d.ellipse((15.4 * K, 3.4 * K, 20.6 * K, 8.6 * K), (255, 252, 220))


def oil(d):
    d.polygon(scaled([(5, 9), (15, 9), (15, 21), (5, 21)]), (60, 150, 90))
    d.polygon(scaled([(5, 9), (8, 9), (8, 21), (5, 21)]), (120, 205, 140))
    d.polygon(scaled([(15, 13), (21, 5), (22, 6), (15, 18)]), (150, 160, 170))
    d.line(scaled([(6, 9), (6, 5), (13, 5), (13, 9)]), (150, 160, 170), int(1.6 * K))
    d.ellipse((8 * K, 12 * K, 13 * K, 18 * K), (25, 22, 40))
    d.ellipse((19 * K, 9 * K, 22 * K, 14 * K), (50, 40, 80))


def works(d):
    d.polygon(scaled([(12, 3), (16, 18), (8, 18)]), (255, 120, 40))
    d.polygon(scaled([(10.9, 7), (13.1, 7), (14.2, 11), (9.8, 11)]), (255, 245, 235))
    d.polygon(scaled([(9.1, 14), (14.9, 14), (15.6, 16.6), (8.4, 16.6)]), (255, 245, 235))
    d.rounded_rectangle((4 * K, 18 * K, 20 * K, 21 * K), K, (225, 90, 25))


def rope(d):
    d.arc((9 * K, 9 * K, 19 * K, 21 * K), -80, 200, (205, 212, 225), int(3 * K))
    d.polygon(scaled([(7, 13), (12, 15), (8, 18)]), (205, 212, 225))
    d.line(scaled([(14, 10), (14, 7)]), (205, 212, 225), int(2.6 * K))
    for k in range(4):
        d.line(scaled([(14 - k * 2.4, 6 - k * .9), (12.2 - k * 2.4, 5.2 - k * .9)]), (245, 190, 90) if k % 2 == 0 else (190, 130, 50), int(2.6 * K))


def horn(d):
    d.polygon(scaled([(4, 11), (10, 10), (17, 4), (17, 20), (10, 14), (4, 14)]), (250, 195, 60))
    d.polygon(scaled([(4, 11), (10, 10), (17, 4), (17, 8), (10, 12), (4, 12)]), (255, 236, 150))
    d.ellipse((2 * K, 10 * K, 6 * K, 15 * K), (70, 60, 80))
    for r in (3, 5.4):
        d.arc(((17 - r) * K, (12 - r * 1.4) * K, (18 + r) * K, (12 + r * 1.4) * K), -50, 50, (150, 225, 255), int(1.4 * K))


def blackout(d):
    d.ellipse((6 * K, 3 * K, 18 * K, 15 * K), (70, 72, 98))
    d.ellipse((8 * K, 5 * K, 12 * K, 9 * K), (120, 124, 155))
    d.rectangle((9.5 * K, 14 * K, 14.5 * K, 20 * K), (150, 155, 170))
    d.line(scaled([(9.5, 16), (14.5, 16)]), (90, 95, 110), K)
    d.line(scaled([(9.5, 18), (14.5, 18)]), (90, 95, 110), K)
    d.line(scaled([(4, 19), (20, 4)]), (235, 60, 60), int(2.2 * K))


def light(d):
    for a in range(12):
        t = a * math.pi / 6
        d.line(scaled([(12 + 6 * math.cos(t), 12 + 6 * math.sin(t)), (12 + 9.6 * math.cos(t), 12 + 9.6 * math.sin(t))]), (150, 255, 225), int(1.3 * K))
    d.ellipse((6 * K, 6 * K, 18 * K, 18 * K), (170, 255, 235))
    d.ellipse((8.5 * K, 8.5 * K, 15.5 * K, 15.5 * K), (255, 255, 250))


def bus(d):
    d.rounded_rectangle((3 * K, 4 * K, 21 * K, 19 * K), 2 * K, (235, 80, 60))
    d.rectangle((5 * K, 6.5 * K, 19 * K, 12 * K), (255, 236, 150))
    for x in (9.5, 14.5):
        d.line(scaled([(x, 6), (x, 12)]), (235, 80, 60), int(1.2 * K))
    d.rectangle((3 * K, 13 * K, 21 * K, 14.4 * K), (255, 245, 235))
    for x in (6, 18):
        d.ellipse(((x - 1.5) * K, 15 * K, (x + 1.5) * K, 18 * K), (255, 250, 200))
    for x in (6.5, 17.5):
        d.rectangle(((x - 1.7) * K, 19 * K, (x + 1.7) * K, 21.4 * K), (40, 36, 50))


ITEMS = (("nitro", nitro), ("flare", flare), ("oil", oil), ("works", works), ("rope", rope), ("horn", horn), ("blackout", blackout),
         ("light", light), ("bus", bus))


def frame(w, h, lit):
    """The slot of the radio in which the cassette sits."""
    im, d = sheet(w, h)
    d.rounded_rectangle((1 * K, 1 * K, (w - 1) * K - 1, (h - 1) * K - 1), 5 * K, (255, 196, 84) if lit else (120, 128, 150))
    d.rounded_rectangle((2.6 * K, 2.6 * K, (w - 2.6) * K, (h - 2.6) * K), 4 * K, (26, 26, 46))
    return small(im)


def lamp(colour, light_):
    """One of the four lamps over the start."""
    im, d = sheet(20, 20)
    d.ellipse((1.5 * K, 1.5 * K, 18.5 * K, 18.5 * K), (52, 50, 66))
    d.ellipse((3.5 * K, 3.5 * K, 16.5 * K, 16.5 * K), colour)
    if light_:
        d.ellipse((5.5 * K, 5 * K, 11 * K, 10 * K), light_)
    return small(im)


# ---- words ----

# Each is set in one of the metals of raceboard.py.
GOLD = ((255, 250, 220), (255, 176, 58))
STEEL = ((248, 250, 255), (120, 150, 200))
ROSE = ((255, 236, 250), (255, 74, 150))
MINT = ((236, 255, 246), (64, 214, 170))
ICE = ((255, 255, 255), (106, 190, 255))
DUSK = ((255, 226, 255), (150, 96, 236))
FIRE = ((255, 240, 190), (255, 84, 60))


WORDS = (("grand_prix", "GRAND PRIX", 26, GOLD), ("the_night", "THE NIGHT", 14, DUSK), ("cups", "CUPS", 12, STEEL), ("races", "ONE RACE", 12, STEEL),
         ("clock", "THE CLOCK", 12, STEEL), ("last", "LAST LAMP", 12, STEEL), ("lamp_cup", "LAMP CUP", 16, GOLD), ("neon_cup", "NEON CUP", 16, ROSE),
         ("snow_cup", "SNOW CUP", 16, ICE), ("midnight_cup", "MIDNIGHT CUP", 16, DUSK), ("evening", "EVENING", 18, FIRE), ("night", "NIGHT", 18, ICE),
         ("midnight", "MIDNIGHT", 18, DUSK), ("go", "GO!", 30, MINT), ("last_lap", "LAST LAP", 20, FIRE), ("wrong", "WRONG WAY", 18, FIRE),
         ("results", "RESULTS", 18, GOLD), ("standings", "STANDINGS", 18, GOLD), ("pause", "PAUSE", 22, STEEL), ("your_car", "YOUR CAR", 14, STEEL),
         ("class", "HOW FAST", 14, STEEL), ("record", "RECORD!", 14, MINT), ("out", "LAMPS OUT", 18, FIRE), ("lap", "LAP", 9, STEEL))


# ---- cassettes, one for each cup ----

def sign_lamp(d, x, y, r):
    d.ellipse((x - r * .8, y - r, x + r * .8, y + r * .6), (255, 226, 130))
    d.ellipse((x - r * .5, y - r * .75, x - r * .05, y - r * .2), (255, 255, 235))
    d.rectangle((x - r * .42, y + r * .5, x + r * .42, y + r), (120, 116, 140))


def sign_neon(d, x, y, r):
    w = int(r * .26)
    d.line([(x - r * .8, y + r * .7), (x - r * .1, y - r * .1), (x - r * .5, y - r * .1), (x + r * .6, y - r)], (255, 80, 160), w, joint="curve")
    d.line([(x - r * .3, y + r * .9), (x + r * .4, y + r * .1), (x, y + r * .1), (x + r * .9, y - r * .6)], (90, 230, 255), w, joint="curve")


def sign_snow(d, x, y, r):
    w = max(int(r * .17), 1)
    for a in range(6):
        t = a * math.pi / 3 + math.pi / 6
        ex, ey = x + r * math.cos(t), y + r * math.sin(t)
        d.line([(x, y), (ex, ey)], (235, 248, 255), w)
        for side in (-.5, .5):
            mx, my = x + r * .55 * math.cos(t), y + r * .55 * math.sin(t)
            d.line([(mx, my), (mx + r * .36 * math.cos(t + side * 1.7), my + r * .36 * math.sin(t + side * 1.7))], (170, 220, 255), w)


def sign_moon(d, x, y, r, ground=(66, 44, 120)):
    d.ellipse((x - r * .9, y - r * .9, x + r * .9, y + r * .9), (255, 240, 190))
    d.ellipse((x - r * .35, y - r * 1.05, x + r * 1.25, y + r * .6), ground)
    for u, v, q in ((.55, -.35, .13), (.8, .45, .09), (.25, .1, .08)):
        d.ellipse((x + (u - q) * r, y + (v - q) * r, x + (u + q) * r, y + (v + q) * r), (255, 255, 255))


CUPS = ((sign_lamp, (206, 110, 40), (255, 190, 90)), (sign_neon, (110, 26, 92), (44, 20, 60)), (sign_snow, (64, 120, 184), (34, 70, 128)),
        (sign_moon, (66, 44, 120), (66, 44, 120)))


def cassette(sign, shell, label, lit):
    """A tape with the sign of its cup on the label: 66 x 44 points."""
    im, d = sheet(66, 44)
    edge = (255, 214, 120) if lit else (92, 92, 116)
    d.rounded_rectangle((1 * K, 1 * K, 65 * K, 43 * K), 3 * K, edge)
    d.rounded_rectangle((2.4 * K, 2.4 * K, 63.6 * K, 41.6 * K), 2 * K, shell)
    d.rounded_rectangle((5 * K, 5 * K, 61 * K, 30 * K), K, label)
    for k, c in enumerate(((255, 255, 255), edge)):
        d.rectangle((5 * K, (25.4 + 2.4 * k) * K, 61 * K, (26.4 + 2.4 * k) * K), c)
    for x in (17, 49):
        d.ellipse(((x - 5.6) * K, 11 * K, (x + 5.6) * K, 22.2 * K), (24, 20, 36))
        d.ellipse(((x - 4) * K, 12.6 * K, (x + 4) * K, 20.6 * K), (240, 236, 226))
        for a in range(3):
            t = a * math.pi / 3 + .4
            d.line([((x - 3.6 * math.cos(t)) * K, (16.6 - 3.6 * math.sin(t)) * K), ((x + 3.6 * math.cos(t)) * K, (16.6 + 3.6 * math.sin(t)) * K)], (70, 62, 84), K)
        d.ellipse(((x - 1.6) * K, 15 * K, (x + 1.6) * K, 18.2 * K), (24, 20, 36))
    d.polygon(scaled([(13, 42), (16.5, 32), (49.5, 32), (53, 42)]), tuple(int(c * .6) for c in shell))
    for x in (21, 28, 38, 45):
        d.ellipse(((x - 1.3) * K, 36 * K, (x + 1.3) * K, 38.6 * K), (20, 16, 30))
    if sign is sign_moon:
        sign(d, 33 * K, 15.5 * K, 9 * K, label)
    else:
        sign(d, 33 * K, 15.5 * K, 9 * K)
    return small(im)


def trophy(colour, shade):
    """A small cup for the corner of a cassette."""
    im, d = sheet(15, 16)
    d.arc((1.5 * K, 2 * K, 13.5 * K, 9 * K), 0, 360, shade, int(1.3 * K))
    d.pieslice((3 * K, -4.6 * K, 12 * K, 10 * K), 0, 180, colour)
    d.rectangle((3 * K, 1.6 * K, 12 * K, 3.4 * K), colour)
    d.rectangle((4.4 * K, 2.6 * K, 5.8 * K, 7 * K), (255, 255, 245))
    d.rectangle((6.6 * K, 9.6 * K, 8.4 * K, 12.4 * K), shade)
    d.rounded_rectangle((4 * K, 12 * K, 11 * K, 14.6 * K), K * .6, colour)
    return small(im)


CARDS = Path(__file__).resolve().parent / "tracks"           # NAME.png 96 x 60, NAME_plan.png 48 x 40: tools/gp_cards.py
TRACKS = ("corniche", "harbour", "mile", "salt", "signal", "docks", "ferry", "rain", "eleven", "gondola", "hotel", "ice", "drowned", "pipes", "spiral",
          "night", "test")


def card(name):
    """A view of a track, or a grey field as long as there is none."""
    path = CARDS / f"{name}.png"
    if path.exists():
        im = Image.open(path).convert("RGB").resize((96, 60), Image.LANCZOS)
    else:
        im = Image.new("RGB", (96, 60), (34, 32, 52))
        d = ImageDraw.Draw(im)
        for k in range(-60, 100, 14):
            d.line((k, 60, k + 60, 0), (46, 44, 70), 5)
    return im.convert("RGBA")


def plan(name):
    """The plan of a track as a bright line, or nothing."""
    path = CARDS / f"{name}_plan.png"
    return Image.open(path).convert("RGBA") if path.exists() else Image.new("RGBA", (48, 40), (0, 0, 0, 0))


def pictures():
    """All of them by name, in the order in which gp_hud.c counts on them."""
    for n in range(10):
        yield f"place_{n}", digit(n)
    for name, draw in ITEMS:
        im, d = sheet(24, 24)
        draw(d)
        yield f"item_{name}", small(im)
    yield "slot_large", frame(32, 32, True)
    yield "slot_small", frame(26, 26, False)
    yield "start_dark", lamp((44, 34, 48), None)
    yield "start_red", lamp((238, 52, 48), (255, 170, 150))
    yield "start_green", lamp((70, 225, 110), (215, 255, 215))
    from .raceboard import cut
    metals = {GOLD: "gold", STEEL: "steel", ROSE: "rose", MINT: "mint", ICE: "ice", DUSK: "dusk", FIRE: "fire"}
    for name, text, high, ink in WORDS:
        yield f"say_{name}", cut(text, round(high * .74), metals[ink])
    for k, name in enumerate(("lamp", "neon", "snow", "moon")):
        for lit in (0, 1):
            yield f"cup_{name}{'_lit' if lit else ''}", cassette(*CUPS[k], lit)
    yield "trophy_gold", trophy((255, 206, 70), (214, 140, 30))
    yield "trophy_silver", trophy((214, 224, 240), (138, 150, 180))
    yield "trophy_bronze", trophy((226, 142, 84), (156, 84, 44))
    yield "trophy_none", trophy((58, 56, 80), (44, 42, 62))
    for name in TRACKS:
        yield f"track_{name}", card(name)
    for name in TRACKS:
        yield f"plan_{name}", plan(name)
