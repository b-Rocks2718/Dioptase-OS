"""The game's letters: strokes on a grid of pixels, corners cut like the clefts.

A glyph is a list of lines, each a string of points "xy" on a grid with x 0..5
and y 0..9 (capitals), 0..6 (small letters); y counts up from the base line and
the letters a b c stand for 1, 2, 3 below it. Two equal points make a dot. The
pen is two pixels wide, or one for a line that starts with "-".
"""

GLYPHS = {
    "A": ("00 07 29 39 57 50", "04 54"),
    "B": ("00 09 49 58 56 45 05", "45 54 51 40 00"),
    "C": ("57 58 49 19 07 02 10 40 51 52",),
    "D": ("00 09 39 57 52 30 00",),
    "E": ("59 09 00 50", "05 45"),
    "F": ("59 09 00", "05 45"),
    "G": ("58 49 19 07 02 10 40 52 54 34",),
    "H": ("09 00", "59 50", "05 55"),
    "I": ("19 49", "39 30", "10 40"),
    "J": ("59 52 40 10 02",),
    "K": ("09 00", "59 55 04", "05 51 50"),
    "L": ("09 00 50",),
    "M": ("00 09", "59 50", "-28 37 36", "-48 37"),
    "N": ("00 09", "50 59", "-27 45 44", "-28 26", "-46 43"),
    "O": ("19 07 02 10 40 52 57 49 19",),
    "P": ("00 09 49 58 55 44 04",),
    "Q": ("19 07 02 10 40 52 57 49 19", "33 50"),
    "R": ("00 09 49 58 55 44 04", "34 51 50"),
    "S": ("58 49 19 08 06 15 45 54 51 40 10 01",),
    "T": ("09 59", "39 30"),
    "U": ("09 02 10 40 52 59",),
    "V": ("09 04 20 30 54 59",),
    "W": ("09 00", "50 59", "-21 32 34", "-41 32"),
    "X": ("09 07 52 50", "59 57 02 00"),
    "Y": ("09 07 25 35 57 59", "35 30"),
    "Z": ("09 59 57 02 00 50",),
    "a": ("16 46 55 50", "54 14 03 01 10 40 51"),
    "b": ("09 00 40 51 55 46 06",),
    "c": ("55 46 16 05 01 10 40 51",),
    "d": ("59 50 10 01 05 16 56",),
    "e": ("03 53 55 46 16 05 01 10 50",),
    "f": ("49 39 28 20", "05 45"),
    "g": ("56 5b 4c 1c", "50 10 01 05 16 56"),
    "h": ("09 00", "05 16 46 55 50"),
    "i": ("16 36 30", "10 50", "39 39"),
    "j": ("26 46 4b 3c 1c", "49 49"),
    "k": ("09 00", "56 03", "04 50"),
    "l": ("19 39 31 40 50",),
    "m": ("00 06", "55 50", "-26 35 32", "-46 35", "-26 46"),
    "n": ("00 06", "05 16 46 55 50"),
    "o": ("16 05 01 10 40 51 55 46 16",),
    "p": ("0c 06 46 55 51 40 00",),
    "q": ("5c 56 16 05 01 10 50",),
    "r": ("00 06", "04 26 46 55"),
    "s": ("55 46 16 05 04 13 43 52 51 40 10 01",),
    "t": ("29 21 30 40", "06 46"),
    "u": ("06 01 10 40 51", "56 50"),
    "v": ("06 03 20 30 53 56",),
    "w": ("06 01", "51 56", "-10 20 31 34", "-31 40 50"),
    "x": ("06 05 51 50", "56 55 01 00"),
    "y": ("06 02 11 51", "56 5b 4c 1c"),
    "z": ("06 56 55 01 00 50",),
    "0": ("19 07 02 10 40 52 57 49 19", "34 35"),
    "1": ("07 39 30", "10 50"),
    "2": ("07 19 49 57 56 02 00 50",),
    "3": ("08 19 49 58 56 45 25", "45 54 51 40 10 01"),
    "4": ("49 02 52", "45 40"),
    "5": ("59 09 05 45 54 51 40 10 01",),
    "6": ("49 29 06 01 10 40 51 54 45 05",),
    "7": ("09 59 57 24 20",),
    "8": ("19 08 06 15 45 56 58 49 19", "15 04 01 10 40 51 54 45"),
    "9": ("10 30 53 58 49 19 08 05 14 54",),
    ".": ("20 20", "30 30", "21 21", "31 31"),
    ",": ("30 1b", "31 30", "20 21"),
    ":": ("22 22", "32 32", "26 26", "36 36"),
    ";": ("32 1a", "36 36", "26 26", "22 22"),
    "!": ("29 23", "20 20", "39 33", "30 30"),
    "?": ("07 19 49 57 56 34 33", "30 30"),
    "'": ("39 27",),
    '"': ("19 17", "49 47"),
    "-": ("13 43",),
    "+": ("14 54", "36 32"),
    "=": ("12 42", "15 45"),
    "/": ("59 57 02 00",),
    "\\": ("09 07 52 50",),
    "(": ("49 27 22 40",),
    ")": ("19 37 32 10",),
    "[": ("49 29 20 40",),
    "]": ("19 39 30 10",),
    "<": ("48 14 40",),
    ">": ("18 44 10",),
    "%": ("08 09", "59 57 02 00", "50 51"),
    "*": ("-38 34", "-18 54", "-58 14"),
    "#": ("-28 21", "-48 41", "-16 66", "-13 63"),
    "_": ("00 50",),
    "&": ("50 06 08 19 29 38 37 03 01 10 30 53",),
    "|": ("3b 39",),
    "~": ("04 15 25 34 44 55",),
    "@": ("50 10 01 08 19 49 58 53", "-53 33 36 56"),
    "$": ("58 48 18 07 06 15 45 54 52 41 11 02", "-39 38", "-31 30"),
    "^": ("17 39 57",),
    "`": ("29 37",),
    "{": ("49 38 36 25 34 31 40",),
    "}": ("19 28 26 35 24 21 10",),
}


def points(line):
    """The corners of a stroke as (x, y) pairs."""
    out = []
    for p in line.split():
        y = {"a": -1, "b": -2, "c": -3}.get(p[1])
        out.append((int(p[0]), int(p[1]) if y is None else y))
    return out


def step(d, i, n):
    """i / n of the way along d, rounded to the nearest, halves away from 0."""
    if n == 0:
        return 0
    k = (abs(d) * i * 2 + n) // (2 * n)
    return k if d >= 0 else -k


def pixels(ch):
    """Pixels (x, y) of a glyph; x runs from 0 to 6."""
    on = set()
    for line in GLYPHS.get(ch, ()):
        thin = line[0] == "-"
        pts = points(line[thin:])
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            n = max(abs(x1 - x0), abs(y1 - y0))
            for i in range(n + 1):
                x = x0 + step(x1 - x0, i, n)
                y = y0 + step(y1 - y0, i, n)
                on.add((x, y))
                if not thin:
                    on.add((x + 1, y))
    return on


# The three larger alphabets occupy 16 by 20 texels in the middle of a decal.
# Digits are consecutive because a sign can add a signal to a picture number.
CAPS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" + ".,:;!?'\"+-/&"
FACES = {
    "hotel": (128, CAPS),
    "station": (176, CAPS),
    "kernel": (224, CAPS + "abcdefghijklmnopqrstuvwxyz()=<>_"),
}


def metrics(face, ink):
    """Horizontal centre, baseline offset and advance in picture texels."""
    if not face:
        return 3.5, 5, 8
    if face not in FACES:
        raise ValueError("wall lettering: unknown face %r, expected one of %s" % (face, ", ".join(FACES)))
    # surf.c replaces every non-clear texel with the same ink, including the
    # backing card on a station sign and the keyline on a brass letter.
    if ink and face in ("hotel", "station"):
        raise ValueError("wall lettering: omit ink for %s to keep its two colours" % face)
    return 8, 10, 20 if face == "hotel" else 16


def decal(ch, face):
    """Find a letter on the wall sheet, preserving lower case in handwriting."""
    if not face:
        return ord(ch.upper())
    if face not in FACES:
        raise ValueError("wall lettering: unknown face %r, expected one of %s" % (face, ", ".join(FACES)))
    first, letters = FACES[face]
    glyph = ch if face == "kernel" else ch.upper()
    if len(glyph) != 1 or glyph not in letters:
        raise ValueError("wall lettering: %r is missing from %s, available characters are %s" % (ch, face, letters))
    return first + letters.index(glyph)


# At twice the size of the original font there is room for continuous diagonals
# and distinct bowls. Some paths start or finish on a serif, marked separately
# below so an O never acquires the feet of a U.
DISPLAY = {
    "0": ("19 49 58 51 40 10 01 08 19", "02 57"),
    "1": ("07 39 30", "10 50"),
    "2": ("07 19 49 58 56 00 50",),
    "4": ("49 03 53", "49 40"),
    "7": ("09 59 20",),
    "A": ("00 29 39 50", "03 53"),
    "B": ("00 09 39 58 56 35 05", "35 54 51 30 00"),
    "C": ("57 49 19 07 02 10 40 52",),
    "D": ("00 09 39 57 52 30 00",),
    "E": ("59 09 00 50", "05 45"),
    "F": ("59 09 00", "05 45"),
    "I": ("19 59", "39 30", "10 50"),
    "J": ("19 59", "49 42 30 10 02"),
    "K": ("09 00", "59 03", "25 50"),
    "M": ("00 09 34 59 50",),
    "N": ("00 09 50 59",),
    "P": ("00 09 39 58 55 34 04",),
    "Q": ("19 07 02 10 40 52 57 49 19", "32 5a"),
    "R": ("00 09 39 58 55 34 04", "24 50"),
    "T": ("09 59", "39 30"),
    "U": ("09 02 10 40 52 59",),
    "V": ("09 20 30 59",),
    "W": ("09 10 35 40 59",),
    "X": ("09 50", "00 59"),
    "Y": ("09 35 59", "35 30"),
    "Z": ("09 59 00 50",),
    "m": ("00 06", "05 16 25 20", "25 46 55 50"),
    "n": ("00 06", "05 16 46 55 50"),
    "w": ("06 10 33 40 56",),
    "x": ("06 50", "00 56"),
    "v": ("06 20 30 56",),
    "z": ("06 56 00 50",),
    "i": ("36 30", "39 39"),
    "l": ("29 21 30 40",),
    ".": ("30 30",), ",": ("31 2a",), ":": ("32 32", "37 37"),
    ";": ("31 2a", "37 37"), "!": ("39 33", "30 30"),
}

FEET = {
    "A": "00 50", "B": "00 09", "D": "00 09", "E": "00 09", "F": "00 09",
    "H": "00 09 50 59", "K": "00 09 50 59", "L": "09", "M": "00 09 50 59",
    "N": "00 09 59", "P": "00 09", "R": "00 09 50", "T": "30", "U": "09 59",
    "V": "09 59", "W": "09 59", "X": "09 59 00 50", "Y": "09 59 30",
}


def pen_paths(ch, face):
    """Yield strokes in decal coordinates, plus the width of the pen in texels."""
    import math
    paths = DISPLAY.get(ch, GLYPHS[ch])
    hotel = face == "hotel"
    hand = face == "kernel"

    def place(x, y):
        """The hand leans right and the baseline rises or falls with each letter."""
        if hand:
            seed = ord(ch)
            return (15.5 + (x-2.5)*2 + .23*y + .47*math.sin(seed + x*4 + y),
                    6.7 + y*1.93 + .76*math.cos(seed*3) + .43*math.sin(x*2 - y*5 + seed))
        return (16 + (x-2.5)*(1.88 if hotel or ch in "MW" else 1.68), 7 + y*2)

    for line in paths:
        pts = points(line.lstrip("-"))
        if ch in "MW" and line == paths[0]:
            # Give the diagonal strokes room between the two uprights.
            bottom, top = (0, 9) if ch == "M" else (9, 0)
            pts = [(0, bottom), (0, top), (2.5, 4.5), (5, top), (5, bottom)]
            yield [place(x, y) for x, y in pts], 2
        elif hotel:
            for (x, y), (u, v) in zip(pts, pts[1:]):
                yield [place(x, y), place(u, v)], 2.9 if abs(v-y) > abs(u-x) else 2
        else:
            yield [place(x, y) for x, y in pts], 2.3 if hand else 2.8
    if hotel:
        for x, y in points(FEET.get(ch, "")):
            x, y = place(x, y)
            yield [(x-1.6, y), (x+1.6, y)], 2
        if ch in "EFLT":
            for x, y in {"E": [(5, 9), (5, 0)], "F": [(5, 9)], "L": [(5, 0)], "T": [(0, 9), (5, 9)]}[ch]:
                a, b = place(x, y)
                yield [(a, b), (a, b+(-2 if y else 2))], 2


if __name__ == "__main__":
    import sys
    from PIL import Image
    text = sys.argv[2:] or ["ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz", "0123456789.,:;!?'\"-+=/\\()[]<>%*#_&|~@$^`{}",
                            "The quick brown fox jumps over the lazy dog.", "I am the idle thread. I run when nobody else wants to."]
    im = Image.new("RGB", (max(map(len, text)) * 8 + 8, len(text) * 18 + 8), (40, 60, 70))
    for r, line in enumerate(text):
        for i, ch in enumerate(line):
            for x, y in pixels(ch):
                im.putpixel((4 + i * 8 + x, 4 + r * 18 + 11 - y), (230, 255, 240))
    im.resize((im.width * 3, im.height * 3), Image.NEAREST).save(sys.argv[1])
