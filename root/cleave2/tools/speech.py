"""From words to the movements of a throat: turns a line of text into the frames
that voice.c speaks.

The steps are the classic ones of synthesis by rule: look the words up as
phonemes (tools/lexicon.txt), decide how long each lasts, give every phoneme
its targets for the resonances and sources, let them run into each other the
way a tongue moves, and lay a melody over it. Target values and durations
follow published measurements of American English (Klatt 1980 and 1987).
"""
import math
import os
import re

# The machine is shared: numerical libraries get one thread each.
for _name in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_name, "1")

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FRAME_MS = 8

# ---- Phonemes -----------------------------------------------------------
# Vowels: length and shortest length in ms, then F1 F2 F3 at the beginning and,
# for the gliding ones, at the end.
VOWELS = {
    "AA": (230, 100, (720, 1220, 2600), None),
    "AE": (230, 80, (660, 1720, 2430), (660, 1600, 2450)),
    "AH": (140, 60, (620, 1220, 2550), None),
    "AO": (230, 100, (600, 960, 2570), (620, 1030, 2580)),
    "OR": (210, 90, (510, 860, 2350), (490, 960, 2050)),
    "AW": (250, 100, (690, 1280, 2550), (430, 960, 2350)),
    "AX": (100, 45, (500, 1400, 2500), None),
    "AY": (240, 120, (690, 1220, 2550), (390, 1950, 2550)),
    "EH": (150, 70, (540, 1720, 2500), (580, 1620, 2520)),
    "ER": (190, 80, (470, 1300, 1600), None),
    "EY": (190, 90, (490, 1800, 2520), (340, 2100, 2650)),
    "IH": (135, 45, (410, 1850, 2570), (440, 1750, 2570)),
    "IX": (90, 40, (410, 1700, 2540), None),
    "IY": (160, 60, (300, 2150, 2950), (285, 2250, 3000)),
    "OW": (220, 90, (540, 1080, 2350), (400, 820, 2300)),
    "OY": (280, 150, (540, 900, 2400), (370, 1900, 2500)),
    "UH": (160, 60, (450, 1100, 2350), (470, 1170, 2370)),
    "UW": (200, 70, (340, 1250, 2250), (320, 980, 2200)),
}
# Voiced sounds without a stop: length, shortest, F1 F2 F3, widths, loudness.
SONORANTS = {
    "W": (80, 55, (290, 640, 2200), (60, 90, 80), 0.62),
    "Y": (90, 50, (260, 2250, 3050), (50, 220, 400), 0.50),
    "R": (80, 45, (330, 1080, 1420), (80, 110, 130), 0.70),
    "L": (80, 45, (330, 1080, 2850), (60, 110, 260), 0.68),
    "LX": (85, 50, (450, 820, 2750), (70, 110, 260), 0.72),
    "RX": (85, 50, (460, 1180, 1620), (80, 100, 130), 0.74),
}
NASALS = {
    "M": (75, 60, (300, 1150, 2130), "lab"),
    "N": (70, 50, (300, 1600, 2500), "alv"),
    "NG": (90, 60, (300, 2050, 2700), "vel"),
}
# Hissing sounds: length, shortest, place, noise 1 (frequency, width, level),
# noise 2 (frequency, level), plain noise, voicing.
FRICATIVES = {
    "F": (105, 70, "lab", (1500, 2500, 20), (7600, 18), 18, 0),
    "V": (65, 45, "lab", (1500, 2500, 7), (7600, 7), 6, 0.42),
    "TH": (95, 65, "den", (1600, 2500, 10), (7400, 20), 12, 0),
    "DH": (50, 32, "den", (1600, 2500, 3), (7400, 5), 3, 0.50),
    "S": (110, 70, "alv", (5000, 900, 16), (7600, 26), 2, 0),
    "Z": (80, 50, "alv", (5000, 900, 8), (7600, 15), 1, 0.34),
    "SH": (115, 80, "pal", (2650, 500, 54), (4300, 46), 2, 0),
    "ZH": (75, 50, "pal", (2650, 500, 26), (4300, 24), 1, 0.36),
}
# Stops: length of the closure, place, voiced; what bursts, as above; ms of
# breath after the burst before a stressed vowel and elsewhere.
STOPS = {
    "P": (85, "lab", 0, (900, 900, 26), (6500, 6), 8, 48, 18),
    "B": (70, "lab", 1, (800, 800, 20), (6500, 4), 5, 8, 6),
    "T": (70, "alv", 0, (4300, 1500, 40), (7000, 34), 4, 54, 24),
    "D": (62, "alv", 1, (4100, 1500, 28), (6800, 22), 3, 10, 8),
    "K": (75, "vel", 0, (0, 450, 58), (4800, 14), 4, 60, 28),
    "G": (65, "vel", 1, (0, 450, 44), (4800, 10), 3, 16, 12),
    "CH": (60, "pal", 0, (2750, 600, 54), (4500, 50), 3, 78, 70),
    "JH": (50, "pal", 1, (2750, 600, 40), (4500, 36), 2, 56, 50),
}
VOWEL_WIDTH = {"IY": (55, 170, 330), "IH": (60, 110, 170), "EY": (65, 120, 220), "UW": (65, 100, 130), "AA": (110, 90, 160)}

# Where the second and third resonance point to when a place of articulation
# closes: start of the vowel = a * vowel + b.
LOCI = {
    "lab": ((0.86, 90), (0.70, 560)),
    "den": ((0.55, 740), (0.60, 1020)),
    "alv": ((0.44, 1010), (0.50, 1360)),
    "pal": ((0.38, 1240), (0.50, 1320)),
    "vel": ((0.74, 650), (0.60, 850)),
}
CLOSED = {"lab": (250, 1000, 2150), "den": (280, 1350, 2540), "alv": (260, 1650, 2600), "pal": (270, 1850, 2700), "vel": (260, 2000, 2550)}

VOICED = set(VOWELS) | set(SONORANTS) | set(NASALS) | {"V", "DH", "Z", "ZH", "B", "D", "G", "JH", "DX"}

# Words that are said in passing, and how.
WEAK = {
    "the": "DH AX", "a": "AX", "an": "AX N", "of": "AX V", "to": "T AX", "and": "AX N D", "in": "IX N", "is": "IX Z",
    "it": "IX T", "that": "DH AE T", "was": "W AX Z", "for": "F ER", "on": "AA N", "you": "Y UW", "your": "Y ER",
    "at": "AE T", "as": "AX Z", "be": "B IY", "are": "ER", "or": "ER", "but": "B AX T", "with": "W IX TH",
    "from": "F R AX M", "have": "HH AE V", "has": "HH AE Z", "do": "D UW", "my": "M AY", "me": "M IY",
    "they": "DH EY", "them": "DH AX M", "there": "DH EH R", "this": "DH IH S", "will": "W IX L", "can": "K AX N",
    "it's": "IX T S", "i": "AY", "i'm": "AY M", "so": "S OW", "by": "B AY", "if": "IH F", "than": "DH AE N",
    "its": "IX T S", "their": "DH EH R", "had": "HH AE D", "am": "AE M", "could": "K UH D", "would": "W UH D",
    "should": "SH UH D", "about": "AX B AW1 T", "into": "IX N T UW", "we": "W IY", "he": "HH IY", "then": "DH EH N",
}


def load_lexicon():
    """tools/lexicon.txt as a dictionary from words to lists of phonemes."""
    words = {}
    with open(os.path.join(HERE, "lexicon.txt")) as f:
        for line in f:
            if line.strip() and not line.startswith("#"):
                word, phones = line.split(None, 1)
                words[word] = phones.split()
    return words


LEXICON = None
UNKNOWN = {}                         # words guessed by rule, and the guesses


def pronounce(word):
    """Phonemes of a word from tools/lexicon.txt; a word it lacks is guessed by
    the rules of guess.py and noted in UNKNOWN, so that the tools can say which
    words to add."""
    global LEXICON
    if LEXICON is None:
        LEXICON = load_lexicon()
    if word not in LEXICON:
        import guess
        UNKNOWN[word] = guess.guess(word)
        return list(UNKNOWN[word])
    return list(LEXICON[word])


# ---- Text to phonemes ---------------------------------------------------
class Phone:
    """One sound: its name, how strongly it is stressed (0, 1, 2 for the accent
    of a phrase), and where it stands."""

    def __init__(self, name, stress=0, word=0, first=False, last=False, content=False):
        """A phoneme, its stress and its place in the words."""
        self.name, self.stress, self.word = name, stress, word
        self.first, self.last, self.content = first, last, content
        self.ms = 0.0
        self.accent = 0
        self.firm = False            # a stop that is sung: shut tight, let go hard

    def __repr__(self):
        """The phoneme as the lexicon writes it."""
        return self.name + (str(self.stress) if self.stress else "")


def phrases(text):
    """Cut text at punctuation: a list of (words, mark)."""
    out = []
    for part in re.findall(r"[^.,?!~:;]+[.,?!~:;]*|[~]+", text):
        words = re.findall(r"[A-Za-z0-9'()]+(?:-[A-Za-z]+)*", part)
        marks = re.sub(r"[A-Za-z0-9'\s()-]", "", part)
        if words:
            out.append([[w.lower() for w in words], marks or ""])
        elif out:
            out[-1][1] += marks
    return out


def to_phones(words):
    """Phonemes of a phrase, with the sounds that depend on their neighbours."""
    phones = []
    for i, word in enumerate(words):
        for piece_no, piece in enumerate(word.split("-")):
            weak = piece in WEAK and not (len(words) == 1)
            names = WEAK[piece].split() if weak else pronounce(piece)
            content = not weak
            if piece == "the" and i + 1 < len(words):
                follow = words[i + 1].split("-")[0]
                first = (WEAK[follow].split() if follow in WEAK else pronounce(follow))[0]
                if first.rstrip("012") in VOWELS:
                    names = ["DH", "IY"]
            for k, name in enumerate(names):
                stress = 1 if name[-1] == "1" else 0
                base = name.rstrip("012")
                if base == "AH" and name[-1] == "0":
                    base = "AX"
                if base == "IH" and name[-1] == "0" and content:
                    base = "IX"
                if content and len([n for n in names if n[-1] in "12"]) == 0 and base in VOWELS and k == max(j for j, n in enumerate(names) if n.rstrip("012") in VOWELS):
                    stress = 1
                phones.append(Phone(base, stress, i, k == 0, k == len(names) - 1, content))
    for i, p in enumerate(phones):
        before = phones[i - 1].name if i else None
        after = phones[i + 1] if i + 1 < len(phones) else None
        # A dark l after a vowel, a tap for t and d between vowels.
        if p.name == "L" and before in VOWELS and not (after and after.name in VOWELS and after.word == p.word and after.stress):
            if not (after and after.name in VOWELS):
                p.name = "LX"
        if p.name == "AO" and after and after.name == "R" and after.word == p.word:
            p.name = "OR"
        if p.name == "R" and before in VOWELS and before != "ER" and not (after and after.name in VOWELS and after.word == p.word):
            p.name = "RX"
        if p.name in ("T", "D") and before and (before in VOWELS or before == "RX") and after and after.name in VOWELS and not after.stress and (after.word == p.word):
            # But not in "button", where the tongue stays up for the n.
            if not (p.name == "T" and i + 2 < len(phones) and phones[i + 2].name == "N" and after.name in ("AX", "IX")):
                p.name = "DX"
    return phones


def set_lengths(phones, rate, final=1.35, stretch=1.0):
    """How long each sound lasts, by rules after Klatt. final lengthens the last
    vowel of a phrase, stretch every vowel (a slow speaker draws them out
    more than the consonants)."""
    vowels = [i for i, p in enumerate(phones) if p.name in VOWELS]
    last_vowel = vowels[-1] if vowels else -1
    per_word = {}
    for i in vowels:
        per_word[phones[i].word] = per_word.get(phones[i].word, 0) + 1
    for i, p in enumerate(phones):
        n = p.name
        before = phones[i - 1].name if i else None
        after = phones[i + 1].name if i + 1 < len(phones) else None
        if n in VOWELS:
            full, least = VOWELS[n][:2]
            k = 1.0
            if i == last_vowel:
                k *= final
            elif i + 1 < len(phones) and not any(j > i and phones[j].word == p.word for j in vowels):
                k *= 0.92
            if per_word[p.word] > 1:
                k *= 0.86
            if not p.stress:
                k *= 0.62 if p.content else 0.60
            if p.accent == 2:
                k *= 1.12
            if after in ("P", "T", "K", "CH", "F", "TH", "S", "SH") and phones[i + 1].word == p.word:
                k *= 0.78
            elif after in ("V", "DH", "Z", "ZH"):
                k *= 1.15
            elif after in ("B", "D", "G"):
                k *= 1.08
            elif after in ("M", "N", "NG"):
                k *= 0.92
            p.ms = least + (full - least) * k if k < 1 else full * k
            if not p.stress:
                p.ms = max(p.ms * 0.92, least * 0.8)
            p.ms *= stretch
        elif n == "HH":
            # Not shorter than 50 ms, or a fast speaker's h is lost; longer
            # still where a phrase begins with it.
            p.ms = max(60, 50 / rate) + (30 if i == 0 else 0)
        elif n == "DX":
            p.ms = 26
        elif n in STOPS:
            p.ms = STOPS[n][0]
            if before in ("S",) and phones[i - 1].word == p.word:
                p.ms *= 0.75
            if after and after not in VOWELS and after not in SONORANTS:
                p.ms *= 0.85
            if before in NASALS:
                p.ms *= 0.55
        else:
            full, least = (SONORANTS.get(n) or NASALS.get(n) or FRICATIVES.get(n))[:2]
            k = 1.0
            if not (i + 1 < len(phones) and phones[i + 1].stress) and not p.first:
                k *= 0.8
            if after and after not in VOWELS:
                k *= 0.8
            if before and before not in VOWELS:
                k *= 0.8
            if i > last_vowel:
                k *= 1.35
            p.ms = max(full * k, least * 0.9)
        p.ms *= rate


# ---- Phonemes to movements ----------------------------------------------
KEYS = ("av", "ah", "f1", "f2", "f3", "b1", "b2", "b3", "nz", "n1f", "n1w", "n1", "n2f", "n2", "n0")


def place_of(name):
    """Where in the mouth a consonant is made, or None."""
    if name in STOPS:
        return STOPS[name][1]
    if name in FRICATIVES:
        return FRICATIVES[name][2]
    if name in NASALS:
        return NASALS[name][3]
    return "alv" if name == "DX" else None


def target(name, end):
    """F1 F2 F3 of a sound at its beginning or end."""
    if name in VOWELS:
        a, b = VOWELS[name][2:]
        return b if end and b else a
    if name in SONORANTS:
        return SONORANTS[name][2]
    if name in NASALS:
        return NASALS[name][2]
    return CLOSED[place_of(name) or "alv"]


def locus(place, vowel):
    """Resonances at the moment a closure opens into (or closes from) a vowel."""
    (a2, b2), (a3, b3) = LOCI[place]
    f2 = a2 * vowel[1] + b2
    f3 = a3 * vowel[2] + b3
    if place == "vel":
        f2 = 0.72 * vowel[1] + 780 if vowel[1] > 1500 else vowel[1] * 1.08 + 90
        f3 = max(min(f3, f2 + 550), f2 + 250)
    return (0.42 * vowel[0] + 150, f2, f3)


def meeting(a, b):
    """Resonances at the boundary between two sounds."""
    ta, tb = target(a, True), target(b, False)
    open_a = a in VOWELS or a in SONORANTS or a == "HH"
    open_b = b in VOWELS or b in SONORANTS or b == "HH"
    if a == "HH":
        return tb
    if b == "HH":
        return ta
    if open_a and open_b:
        # Half way, but glides keep more of their own.
        k = 0.5 if (a in VOWELS) == (b in VOWELS) else (0.42 if b in SONORANTS else 0.58)
        return tuple(x + (y - x) * (0.5 if i == 0 else 1 - k if a in SONORANTS else k) for i, (x, y) in enumerate(zip(ta, tb)))
    if open_a:
        f = locus(place_of(b), ta)
        return (0.72 * ta[0] + 70, f[1], f[2]) if b in NASALS else f
    if open_b:
        f = locus(place_of(a), tb)
        return (0.72 * tb[0] + 70, f[1], f[2]) if a in NASALS else f
    return tuple((x + y) / 2 for x, y in zip(ta, tb))


def reach(name, other):
    """How many ms of a sound its movement from or to a neighbour takes."""
    if name in VOWELS:
        if other in VOWELS:
            return 60
        if other in SONORANTS:
            return 75
        if other in NASALS:
            return 45
        return 55 if place_of(other) == "vel" else 48
    if name in SONORANTS:
        return 32
    return 28


class Tracks:
    """The movements at a resolution of one millisecond."""

    def __init__(self, ms):
        """Tracks of ms milliseconds, all at zero."""
        self.n = int(ms) + 1
        self.v = {k: np.zeros(self.n) for k in KEYS}
        self.f0 = np.zeros(self.n)

    def hold(self, key, t0, t1, value):
        """Hold a track at a value from t0 to t1 ms."""
        self.v[key][max(int(round(t0)), 0):max(int(round(t1)), 0)] = value

    def ramp(self, key, points):
        """Pass through points (ms, value) with smooth turns."""
        for (t0, v0), (t1, v1) in zip(points, points[1:]):
            a, b = int(round(t0)), int(round(t1))
            if b <= a:
                continue
            x = np.arange(b - a) / (b - a)
            self.v[key][a:b] = v0 + (v1 - v0) * (x * x * (3 - 2 * x))


def smooth(x, ms):
    """Moving average over a window of ms samples."""
    ms = int(ms)
    if ms < 2:
        return x
    pad = np.pad(x, (ms, ms), mode="edge")
    c = np.cumsum(np.insert(pad, 0, 0))
    y = (c[ms:] - c[:-ms]) / ms
    return y[ms - ms // 2:][:len(x)]


def snap(ms):
    """A length rounded to whole frames, at least one."""
    return max(FRAME_MS, int(round(ms / FRAME_MS)) * FRAME_MS)


def build(groups, style):
    """Movements for phrases: (phones, pause after in ms, melody). Returns
    Tracks. style is a dict of the voice's habits (STYLES)."""
    total = style["lead"]
    for phones, pause, _ in groups:
        for p in phones:
            p.ms = snap(p.ms)
            total += p.ms
        total += pause
    tr = Tracks(total + 200)
    v = tr.v
    for k, base in (("f1", 500), ("f2", 1500), ("f3", 2500), ("b1", 80), ("b2", 100), ("b3", 160), ("n1f", 4000), ("n1w", 1000), ("n2f", 7000), ("nz", 272)):
        v[k][:] = base
    t = float(style["lead"])
    gasps = []
    for k, (phones, pause, melody) in enumerate(groups):
        start = t
        for i, p in enumerate(phones):
            p.t0, p.t1 = t, t + p.ms
            t = p.t1
        voice_phones(tr, phones, breath=style["breath"], apart=style["apart"])
        lay_melody(tr, phones, start, t, melody, style, k)
        # Breathless: air is taken in, audibly, where there is time for it.
        if style["gasp"] and pause >= 110 and k + 1 < len(groups):
            gasps.append((t + pause * 0.25, min(pause * 0.6, 220.0)))
        t += pause
    for t0, ms in gasps:
        tr.ramp("f1", [(t0, 520), (t0 + ms, 520)])
        tr.ramp("f2", [(t0, 1500), (t0 + ms, 1500)])
        tr.ramp("f3", [(t0, 2500), (t0 + ms, 2500)])
        tr.ramp("b1", [(t0, 200), (t0 + ms, 200)])
        tr.ramp("ah", [(t0, 0), (t0 + ms * 0.7, style["gasp"]), (t0 + ms, 0)])
    # Nothing in the throat jumps.
    for k, ms in (("av", 14), ("ah", 14), ("f1", 14), ("f2", 14), ("f3", 14), ("b1", 16), ("b2", 16), ("b3", 16)):
        v[k][:] = smooth(v[k], ms)
    tr.length = t
    return tr


def voice_phones(tr, phones, held=False, breath=0.030, apart=True):
    """The movements of a row of sounds. When a vowel is held long, as in
    singing, it stays at its beginning and glides only at the end. breath is
    how much air goes with the voice; apart sets off a word that begins with a
    vowel from the one before."""
    v = tr.v
    n = len(phones)
    for i, p in enumerate(phones):
        a = phones[i - 1] if i else None
        b = phones[i + 1] if i + 1 < n else None
        name = p.name
        t0, t1 = p.t0, p.t1
        # Resonances: from the meeting point before to the one after.
        m0 = meeting(a.name, name) if a else target(name if name != "HH" else b.name, False)
        m1 = meeting(name, b.name) if b else target(name, True)
        s0, s1 = target(name, False), target(name, True)
        if name == "HH":
            s0 = s1 = target(b.name, False) if b else CLOSED["alv"]
        w0 = reach(name, a.name) if a else 0
        w1 = reach(name, b.name) if b else 0
        if w0 + w1 > p.ms * 0.9:
            k = p.ms * 0.9 / (w0 + w1)
            w0, w1 = w0 * k, w1 * k
        for f, key in enumerate(("f1", "f2", "f3")):
            pts = [(t0, m0[f]), (t0 + w0, s0[f])]
            if s1 != s0:
                pts.append((max(t0 + w0, t0 + p.ms * 0.35, t1 - 260 if held else 0), s0[f]))
                pts.append((max(t0 + p.ms * 0.8, t0 + w0 + 1, t1 - 90 if held else 0) if not b or b.name not in VOWELS else t1 - w1, s1[f]))
            pts.append((max(t1 - w1, pts[-1][0]), s1[f]))
            pts.append((t1, m1[f]))
            tr.ramp(key, pts)
        # Sources.
        if name in VOWELS:
            loud = 1.0 if p.stress else 0.80
            if name in ("AX", "IX"):
                loud = 0.70
            if name in ("IY", "UW", "IH", "UH"):
                loud *= 1.08
            tr.hold("av", t0, t1, loud)
            tr.hold("ah", t0, t1, breath)
            if apart and p.first and a and p.stress and (a.name in VOWELS or a.name in SONORANTS or a.name in NASALS):
                # A word that begins with a vowel is set off from the one before.
                tr.hold("av", t0 - 12, t0 + 12, 0.30)
            for key, w in zip(("b1", "b2", "b3"), VOWEL_WIDTH.get(name, (75, 95, 150))):
                tr.hold(key, t0, t1, w)
        elif name in SONORANTS:
            tr.hold("av", t0, t1, SONORANTS[name][4])
            tr.hold("ah", t0, t1, breath * 0.7)
            for key, w in zip(("b1", "b2", "b3"), SONORANTS[name][3]):
                tr.hold(key, t0, t1, w)
            # After a voiceless stop or in "sw" they begin with breath.
        elif name in NASALS:
            tr.hold("av", t0, t1, 0.62)
            tr.hold("nz", t0, t1, 450)
            tr.hold("b1", t0, t1, 90)
            tr.hold("b2", t0, t1, 260)
            tr.hold("b3", t0, t1, 300)
            # The nose stays open a little into the vowels around it.
            if a and a.name in VOWELS:
                tr.ramp("nz", [(t0 - 40, 285), (t0, 450)])
                tr.hold("b1", t0 - 40, t0, 130)
            if b and b.name in VOWELS:
                tr.ramp("nz", [(t1, 450), (t1 + 30, 285)])
        elif name == "HH":
            # Out of silence an h has nothing to lean on: it is breathed harder.
            tr.hold("ah", t0, t1, 0.5 if a else 0.75)
            tr.hold("av", t0, t1, 0.10 if a and a.name in VOICED else 0)
            tr.hold("b1", t0, t1, 250)
        elif name == "DX":
            tr.hold("av", t0, t1, 0.25)
            tr.hold("f1", t0 + 4, t1 - 4, 300)
        elif name in FRICATIVES:
            _, _, place, n1, n2, n0, voicing = FRICATIVES[name]
            k = 1.0 if (b and b.stress) or p.first else 0.85
            tr.ramp("n1", [(t0, n1[2] * k * 0.4), (t0 + p.ms * 0.4, n1[2] * k), (t1, n1[2] * k * 0.6)])
            tr.ramp("n2", [(t0, n2[1] * k * 0.4), (t0 + p.ms * 0.4, n2[1] * k), (t1, n2[1] * k * 0.6)])
            tr.ramp("n0", [(t0, n0 * k * 0.4), (t0 + p.ms * 0.4, n0 * k), (t1, n0 * k * 0.6)])
            tr.hold("n1f", t0 - 8, t1 + 8, n1[0])
            tr.hold("n1w", t0 - 8, t1 + 8, n1[1])
            tr.hold("n2f", t0 - 8, t1 + 8, n2[0])
            voiced = voicing
            if voicing and not b:
                voiced *= 0.6
            tr.hold("av", t0, t1, voiced)
            tr.hold("ah", t0, t1, 0.05 if not voicing else 0.02)
            tr.hold("b1", t0, t1, 200 if not voicing else 90)
        elif name in STOPS:
            stop(tr, p, a, b)


def stop(tr, p, a, b):
    """A closure, what bursts out of it, and the breath that follows."""
    _, place, voiced, n1, n2, n0, vot_full, vot_short = STOPS[p.name]
    t0, t1 = p.t0, p.t1
    tr.hold("av", t0, t1, (0.07 if p.firm else 0.16) if voiced else 0)
    tr.hold("ah", t0, t1, 0)
    tr.hold("b1", t0, t1, 100 if voiced else 250)
    if voiced:
        tr.hold("f1", t0 + 6, t1 - 6, 210)
        tr.hold("b2", t0, t1, 400)
        tr.hold("b3", t0, t1, 400)
    affricate = p.name in ("CH", "JH")
    # Held, not let go, before another closure.
    if b and not affricate and (b.name in STOPS or b.name in NASALS) and b.word != p.word:
        k = 0.35
    elif not b:
        k = 0.9
    else:
        k = 1.0 if (b.stress or b.name in SONORANTS) else 0.75
    if p.firm:
        k = 1.25
    after_s = a and a.name == "S" and a.word == p.word and not p.first
    # Breath after the burst: full before a stressed vowel, and at the start of
    # a word whatever follows ("polite" was heard as "delight" without it).
    vot = vot_full if b and (b.stress or b.name in SONORANTS or p.first) and not after_s else vot_short
    if not voiced and after_s:
        vot = 16
    if p.firm and voiced:
        vot += 10
    f1 = n1[0]
    if place == "vel":
        # The noise of k and g sits on the second resonance of what follows.
        f = target(b.name, False)[1] if b and (b.name in VOWELS or b.name in SONORANTS) else 1800
        f1 = min(max(0.72 * f + 780 if f > 1500 else f * 1.08 + 90, 1050), 2900)
    burst = (16 if place != "lab" else 10) + (8 if p.firm else 0)
    if affricate:
        end = t1 + vot
        tr.ramp("n1", [(t1, n1[2] * 0.9 * k), (t1 + vot * 0.4, n1[2] * k), (end, n1[2] * 0.3 * k)])
        tr.ramp("n2", [(t1, n2[1] * 0.9 * k), (t1 + vot * 0.4, n2[1] * k), (end, n2[1] * 0.3 * k)])
        tr.hold("n0", t1, end, n0 * k)
    else:
        end = t1 + burst
        tr.ramp("n1", [(t1, n1[2] * k), (end, n1[2] * 0.55 * k)])
        tr.ramp("n2", [(t1, n2[1] * k), (end, n2[1] * 0.45 * k)])
        tr.ramp("n0", [(t1, n0 * k), (end, n0 * 0.4 * k)])
        # It dies away in what follows.
        tail = min(vot, 30) if not voiced else 8
        tr.ramp("n1", [(end, n1[2] * 0.45 * k), (end + tail, 0)])
        tr.ramp("n2", [(end, n2[1] * 0.35 * k), (end + tail, 0)])
    tr.hold("n1f", t1 - 12, end + 30, f1)
    tr.hold("n1w", t1 - 12, end + 30, n1[1])
    tr.hold("n2f", t1 - 12, end + 30, n2[0])
    p.breath = (t1, vot, k, voiced, affricate, bool(b and (b.name in VOWELS or b.name in SONORANTS)), b is None)


def finish_stops(tr, phones):
    """Voicing starts late after voiceless stops: done last, since it reaches
    into the sounds that follow. A voiceless stop at the end of a phrase is let
    go with a breath after its burst, or "went" is heard as "win"."""
    for p in phones:
        if p.name not in STOPS or not hasattr(p, "breath"):
            continue
        t1, vot, k, voiced, affricate, open_after, final = p.breath
        if voiced and not affricate:
            continue
        if open_after or affricate:
            tr.hold("av", t1, t1 + vot, 0.16 if voiced else 0)
            if not affricate:
                tr.ramp("ah", [(t1 + 6, 0.30 * k), (t1 + vot, 0.20 * k)])
                tr.hold("b1", t1, t1 + vot, 260)
        elif final and not affricate:
            tr.ramp("ah", [(t1 + 8, 0.26), (t1 + 60, 0.0)])
            tr.hold("b1", t1, t1 + 60, 260)


def lay_melody(tr, phones, t0, t1, melody, style, number=0):
    """The pitch: a line that sinks, bumps on accented syllables, and an ending.
    A jumpy voice gives its accents sizes at random (always the same for the
    same line); one that asks lets every phrase end going up."""
    n = int(round(t1 + 60)) - int(round(t0))
    a = int(round(t0))
    x = np.arange(n) / max(n - 60, 1)
    top, low = style["high"], style["low"]
    line = top + (low - top) * np.minimum(x, 1.0) ** 0.8
    accents = [p for p in phones if p.name in VOWELS and p.stress and p.content]
    bumps = np.zeros(n)
    luck = np.random.RandomState(sum(ord(c) for p in phones for c in p.name) + 7 * number)
    for k, p in enumerate(accents):
        final = p is accents[-1]
        size = style["accent"] * (1.15 if final else 0.95 - 0.12 * min(k, 3))
        if style["jumpy"]:
            size *= luck.uniform(1 - style["jumpy"], 1 + style["jumpy"])
        mid = (p.t0 + p.t1) / 2 - t0 - (10 if final else 0)
        rise, fall = 85.0, 120.0 if final else 150.0
        s = np.arange(n) - mid
        bumps = np.maximum(bumps, size * np.where(s < 0, np.exp(-(s / rise) ** 2), np.exp(-(s / fall) ** 2)))
    pitch = line + bumps
    end = n - 60
    if melody == "?" or (style["ask"] and melody == "."):
        k = np.clip((np.arange(n) - (end - 220)) / 220.0, 0, 1)
        pitch = pitch + style["accent"] * (1.9 if melody == "?" else style["ask"]) * k * k
    elif melody == ",":
        k = np.clip((np.arange(n) - (end - 160)) / 160.0, 0, 1)
        pitch = pitch + style["accent"] * 0.55 * k * k
    else:
        k = np.clip((np.arange(n) - (end - 200)) / 200.0, 0, 1)
        pitch = pitch - (low - style["floor"]) * k
    tr.f0[a:a + n] = pitch


# How each of the four speaks. high, low, floor: Hz at the beginning of a
# phrase, at its end, and where a statement sinks to; accent: Hz an accent goes
# up by; rate: lengths against the rules (larger is slower); size: resonances
# against IDLE's (a short throat has high ones); level: loudness of the voice;
# breath: air that goes with it; final: lengthening of a phrase's last vowel;
# stretch: of every vowel; pause, tilde: lengths of the pauses at punctuation
# and at ~ against IDLE's; word_gap: ms of silence after every word; gasp: how
# loud breath is taken in where there is a pause (0: never); apart: words that
# begin with a vowel are set off; ask: how much a statement goes up at its end;
# jumpy: how much accents vary; soft: it begins softly over so many ms; trail:
# how far its loudness sinks towards the end of a phrase; tremble: how much the
# pitch wavers against IDLE's; crisp: how loud its consonants hiss and burst;
# burst: at most so many words in a breath, burst_gap: ms between two bursts
# (0, 0: as the punctuation says).
BASE = {"high": 124.0, "low": 104.0, "floor": 90.0, "accent": 24.0, "rate": 1.10, "lead": 16, "level": 118.0,
        "size": 1.0, "breath": 0.030, "final": 1.35, "stretch": 1.0, "pause": 1.0, "tilde": 1.0, "word_gap": 0,
        "gasp": 0.0, "apart": True, "ask": 0.0, "jumpy": 0.0, "soft": 0, "trail": 0.0, "tremble": 1.0, "crisp": 1.0,
        "burst": 0, "burst_gap": 0}
STYLES = {
    # Warm, dry, a little slow; older than in the first game: lower, slower, it wavers more.
    "IDLE": dict(BASE, high=117.0, low=99.0, floor=87.0, accent=22.0, rate=1.16, breath=0.04, tremble=1.5),
    # Small, high, breathy, quick to stop; narrow melody that goes up at the end.
    # Shy, not a mouse: lower and slower than it was at first.
    "YIELD": dict(BASE, high=240.0, low=216.0, floor=205.0, accent=14.0, rate=1.02, level=106.0, size=1.18,
                  breath=0.17, final=1.08, ask=0.85, soft=200, trail=0.25, pause=0.9, tremble=0.7),
    # Fast and breathless (one and a half times IDLE's tempo), bright, words run
    # into one another in bursts of three or four, with a breath between; the
    # pitch jumps.
    "SPIN": dict(BASE, high=196.0, low=168.0, floor=156.0, accent=46.0, rate=0.77, level=124.0, size=1.09,
                 breath=0.05, final=1.12, pause=0.45, tilde=0.55, gasp=0.36, apart=False, jumpy=0.65, tremble=0.8,
                 crisp=1.25, burst=4, burst_gap=140),
    # Deep, very slow, calm; long vowels, long pauses between words, hardly a tremble.
    "HALT": dict(BASE, high=84.0, low=76.0, floor=70.0, accent=9.0, rate=1.5, level=124.0, size=0.88,
                 breath=0.025, final=1.45, stretch=1.22, pause=1.6, tilde=1.9, word_gap=170, tremble=0.12, crisp=1.6),
}
STYLE = STYLES["IDLE"]


def style_of(who, extra=None):
    """The habits of a speaker, with those of a line on top."""
    return dict(STYLES[who], **(extra or {}))


def speak(text, who="IDLE", style=None):
    """Frames for a line said by one of the four: a list of 18-byte rows."""
    st = style_of(who, style)
    groups = []
    parts = phrases(text)
    for words, marks in parts:
        # Who leaves a gap after every word says each one as a phrase of its own;
        # who speaks in bursts says a few words in a breath.
        if st["word_gap"]:
            pieces = [([w], marks if i + 1 == len(words) else "") for i, w in enumerate(words)]
        elif st["burst"] and len(words) > st["burst"]:
            chunks = bursts(words, st["burst"])
            pieces = [(chunk, marks if k + 1 == len(chunks) else "") for k, chunk in enumerate(chunks)]
        else:
            pieces = [(words, marks)]
        for words, marks in pieces:
            phones = to_phones(words)
            accents = [p for p in phones if p.name in VOWELS and p.stress and p.content]
            for p in accents:
                p.accent = 1
            if accents:
                accents[-1].accent = 2
            set_lengths(phones, st["rate"], st["final"], st["stretch"])
            pause = 0
            melody = "."
            if marks.startswith(","):
                pause, melody = 120 * st["pause"], ","
            elif marks.startswith("?"):
                pause, melody = 360 * st["pause"], "?" if words[0] not in ("what", "who", "why", "how", "where") else "."
            elif marks:
                pause = 340 * st["pause"]
            elif st["word_gap"]:
                pause, melody = st["word_gap"], ","
            elif st["burst"]:
                pause, melody = st["burst_gap"], ","
            pause += 260 * st["tilde"] * marks.count("~")
            groups.append((phones, snap(pause) if pause else 0, melody))
    groups[-1] = (groups[-1][0], 80, groups[-1][2])
    tr = build(groups, st)
    for phones, _, _ in groups:
        finish_stops(tr, phones)
    tr.v["av"][:] = smooth(tr.v["av"], 10)
    tr.v["ah"][:] = smooth(tr.v["ah"], 8)
    shape_loudness(tr, groups, st)
    return frames(tr, st)


# Words after which a breath is not taken: a burst ends on a word that matters.
LEADING = {"a", "an", "the", "to", "of", "in", "on", "at", "for", "and", "or", "but", "is", "was", "i", "you",
           "it", "my", "your", "with", "from", "by", "as", "if", "so", "that", "this", "not", "no", "can", "will"}


def bursts(words, most):
    """A phrase cut into bursts of at most `most` words, as even as can be, a
    cut moved by a word where it would come after a word that leads to the
    next."""
    n = -(-len(words) // most)
    size = len(words) / float(n)
    cuts = [int(round(size * k)) for k in range(1, n)]
    for i, c in enumerate(cuts):
        if words[c - 1] in LEADING and c + 1 < len(words) and (i + 1 == len(cuts) or c + 1 < cuts[i + 1]):
            cuts[i] = c + 1
        elif words[c - 1] in LEADING and c - 1 > (cuts[i - 1] if i else 0):
            cuts[i] = c - 1
    out = []
    last = 0
    for c in cuts + [len(words)]:
        out.append(words[last:c])
        last = c
    return [b for b in out if b]


def shape_loudness(tr, groups, st):
    """A voice that begins softly and trails off: loudness rises over the first
    `soft` ms of the line, and sinks over the second half of every sentence,
    while more breath comes through."""
    av, ah = tr.v["av"], tr.v["ah"]
    if st["soft"]:
        n = int(st["soft"]) + st["lead"]
        k = np.ones(len(av))
        k[:n] = 0.4 + 0.6 * np.arange(n) / n
        av *= k
    if st["trail"]:
        begin = st["lead"]
        for phones, pause, melody in groups:
            end = phones[-1].t1
            if pause >= 200 or phones is groups[-1][0]:
                a, b = int((begin + end) / 2), int(end)
                if b > a:
                    k = np.linspace(1.0, 1.0 - st["trail"], b - a)
                    av[a:b] *= k
                    ah[a:b] *= 2.0 - k
                begin = end + pause


def frames(tr, st):
    """The movements as frames of 18 bytes for voice.c, every FRAME_MS, scaled to the speaker's throat."""
    count = int(math.ceil((tr.length + 60) / FRAME_MS)) + 1
    at = np.minimum(np.arange(count) * FRAME_MS, tr.n - 1)
    v = {k: x[at] for k, x in tr.v.items()}
    f0 = tr.f0.copy()
    # Hold the pitch through silences.
    last = st["high"]
    for i in range(len(f0)):
        if f0[i] == 0:
            f0[i] = last
        last = f0[i]
    f0 = smooth(f0, 40)[at]
    # A living voice trembles a little.
    t = at / 1000.0
    w = st["tremble"]
    f0 = f0 * (1 + w * (0.006 * np.sin(2 * math.pi * 5.1 * t) + 0.005 * np.sin(2 * math.pi * 2.3 * t + 1) + 0.003 * np.sin(2 * math.pi * 9.7 * t + 2)))
    out = np.zeros((count, 18), np.uint8)
    pitch = np.clip(f0 * 64, 0, 65535).astype(int)
    out[:, 0], out[:, 1] = pitch & 255, pitch >> 8
    s = st["size"]
    hiss = s ** 0.5                  # a smaller mouth hisses higher, but not by as much

    def put(col, x, lo=0, hi=255):
        """A column of the frames from a track, rounded and kept in range."""
        out[:, col] = np.clip(np.round(x), lo, hi)

    put(2, v["av"] * st["level"])
    put(3, v["ah"] * st["level"])
    put(4, v["f1"] * s / 4)
    put(5, v["f2"] * s / 12)
    put(6, v["f3"] * s / 16)
    put(7, v["b1"] / 4)
    put(8, v["b2"] / 4)
    put(9, v["b3"] / 4)
    put(10, v["nz"] / 4)
    put(11, v["n1f"] * hiss / 40, 1)
    put(12, v["n1w"] / 16, 1)
    put(13, v["n1"] * st["level"] * st["crisp"] / 118)
    put(14, v["n2f"] * hiss / 40, 1)
    put(15, v["n2"] * st["level"] * st["crisp"] / 118)
    put(16, v["n0"] * st["level"] * st["crisp"] / 118)
    put(17, np.full(count, 3400 * s / 20))
    out[-1, [2, 3, 13, 15, 16]] = 0
    return out


# ---- Singing ------------------------------------------------------------
# Small words are not swallowed when they are sung.
SUNG = {
    "a": "AX", "the": "DH AX", "to": "T UW", "and": "AE N D", "of": "AH V", "at": "AE T", "is": "IH Z", "it": "IH T",
    "in": "IH N", "on": "AA N", "or": "AO R", "for": "F AO R", "you": "Y UW", "your": "Y AO R", "i": "AY", "me": "M IY",
    "i'll": "AY L", "us": "AH S", "so": "S OW", "every": "EH1 V R IY", "between": "B IH T W IY1 N", "had": "HH AE D",
}
SING_LEAD = 240                      # ms from the start of a recording to its first note


def hertz(note):
    """The frequency of a note number."""
    return 440.0 * 2 ** ((note - 69) / 12.0)


def sing(words, beat_ms, who="IDLE", style=None):
    """Frames for a line sung by one of the four. words is a list of (word,
    notes), notes a list of (pitch, beats, joined): every note that is not
    joined takes the next vowel of the word, a joined one goes on with the vowel
    before at another pitch (one syllable over several notes); a word of None
    with pitches of None is a rest. The first note begins SING_LEAD ms after the
    beginning of the recording. Its vowel begins on the beat; the consonants
    before it are taken from the time before, and those that end a word before a
    rest from the end of its note."""
    st = style_of(who, style)
    # The notes in time.
    t = float(SING_LEAD)
    sounding = []                    # (start, end, pitch, word, joined)
    for wi, (word, notes) in enumerate(words):
        for pitch, beats, joined in notes:
            if pitch is not None:
                sounding.append((t, t + beats * beat_ms, pitch, wi, joined))
            t += beats * beat_ms
    # The sounds of the words.
    phones = []
    for i, (word, notes) in enumerate(words):
        if word is None:
            continue
        names = SUNG[word].split() if word in SUNG else pronounce(word)
        if word == "the":
            follow = next((w for w, _ in words[i + 1:] if w), None)
            if follow and (SUNG[follow].split() if follow in SUNG else pronounce(follow))[0].rstrip("012") in VOWELS:
                names = ["DH", "IY"]
        for k, name in enumerate(names):
            base = name.rstrip("012")
            if base == "AH" and name[-1] == "0":
                base = "AX"
            phones.append(Phone(base, 1 if name[-1] == "1" or len(names) < 4 else 0, i, k == 0, k == len(names) - 1, True))
    for i, p in enumerate(phones):
        before = phones[i - 1].name if i else None
        after = phones[i + 1] if i + 1 < len(phones) else None
        if p.name == "L" and before in VOWELS and not (after and after.name in VOWELS):
            p.name = "LX"
        if p.name == "AO" and after and after.name == "R" and after.word == p.word:
            p.name = "OR"
        if p.name == "R" and before in VOWELS and before != "ER" and not (after and after.name in VOWELS and after.word == p.word):
            p.name = "RX"
    set_lengths(phones, 1.18 * st["rate"] / STYLES["IDLE"]["rate"])
    for p in phones:
        if p.name in STOPS and p.name not in ("CH", "JH"):
            p.firm = True
            p.ms = max(p.ms, 84)
    # Each vowel with the notes it is sung on.
    vowels = [i for i, p in enumerate(phones) if p.name in VOWELS]
    groups = []
    for wi in range(len(words)):
        notes = [n for n in sounding if n[3] == wi]
        mine = [i for i in vowels if phones[i].word == wi]
        held = []
        for n in notes:
            if n[4] and held:
                held[-1].append(n)
            else:
                held.append([n])
        if len(held) != len(mine):
            raise ValueError("the word %r has %d vowels and %d notes" % (words[wi][0], len(mine), len(held)))
        groups += held
    first = vowels[0]
    t = groups[0][0][0]
    for p in reversed(phones[:first]):
        p.t1, p.t0 = t, t - p.ms
        t = p.t0
    for k, i in enumerate(vowels):
        start, end = groups[k][0][0], groups[k][-1][1]
        last = k + 1 == len(vowels)
        nxt = len(phones) if last else vowels[k + 1]
        between = phones[i + 1:nxt]
        coda = [p for p in between if p.word == phones[i].word]
        onset = [p for p in between if p.word != phones[i].word]
        following = None if last else groups[k + 1][0][0]
        if last or following > end + 1:
            # Silence after it: the vowel and the end of its word fill its
            # note; the beginning of the next word comes just before its note.
            room = end - start - (60 if last else 20)
            need = sum(p.ms for p in coda)
            squeeze = min(1.0, room * 0.45 / need) if need else 1.0
            t = start + room - need * squeeze
            phones[i].t0, phones[i].t1 = start, t
            for p in coda:
                p.t0, p.t1 = t, t + p.ms * squeeze
                t = p.t1
            t = following if following is not None else t
            for p in reversed(onset):
                p.t1, p.t0 = t, t - p.ms
                t = p.t0
        else:
            room = following - start
            need = sum(p.ms for p in between)
            squeeze = min(1.0, room * 0.55 / need) if need else 1.0
            t = start + room - need * squeeze
            phones[i].t0, phones[i].t1 = start, t
            for p in between:
                p.t0, p.t1 = t, t + p.ms * squeeze
                t = p.t1
    for p in phones:
        p.t0, p.t1 = round(p.t0 / 4) * 4.0, round(p.t1 / 4) * 4.0
        p.ms = max(p.t1 - p.t0, 4.0)
        p.t1 = p.t0 + p.ms
    total = max(p.t1 for p in phones)
    tr = Tracks(total + 300)
    v = tr.v
    for k, base in (("f1", 500), ("f2", 1500), ("f3", 2500), ("b1", 80), ("b2", 100), ("b3", 160), ("n1f", 4000), ("n1w", 1000), ("n2f", 7000), ("nz", 272)):
        v[k][:] = base
    voice_phones(tr, phones, held=True, breath=st["breath"])
    # Singers spit their consonants out.
    for k, gain in (("n1", 1.45), ("n2", 1.25), ("n0", 1.45)):
        v[k][:] *= gain
    # The tune: glide between notes, and let the long ones tremble, as much as
    # the singer trembles at all.
    tone = np.zeros(tr.n)
    shake = np.zeros(tr.n)
    for k, group in enumerate(groups):
        for m, (a0, a1, pitch, _, _) in enumerate(group):
            a = 0 if k == 0 and m == 0 else int(a0) - (45 if m == 0 else 30)
            tone[max(a, 0):] = pitch
            s = np.arange(tr.n - max(a, 0)) - (a0 - max(a, 0))
            shake[max(a, 0):] = np.clip((s - 200) / 350.0, 0, 1) * (a1 - a0 > 380)
    tone = smooth(smooth(tone, 70), 40)
    ms = np.arange(tr.n)
    tone = tone + 0.26 * min(st["tremble"], 1.2) * smooth(shake, 60) * np.sin(2 * math.pi * 5.3 * ms / 1000.0)
    tr.f0[:] = 440.0 * 2 ** ((tone - 69) / 12.0)
    v["av"][:] = smooth(v["av"], 18)
    v["ah"][:] = smooth(v["ah"], 18)
    # A note before a rest, and the last one, is let go gently.
    for k, i in enumerate(vowels):
        last = k + 1 == len(vowels)
        if last or groups[k + 1][0][0] > groups[k][-1][1] + 1:
            b = int(phones[i].t1)
            a = max(int(phones[i].t0), b - (260 if last else 120))
            v["av"][a:b] *= np.linspace(1, 0.35, b - a)
    for k, ms in (("f1", 24), ("f2", 24), ("f3", 24), ("b1", 16), ("b2", 16), ("b3", 16)):
        v[k][:] = smooth(v[k], ms)
    tr.length = total
    finish_stops(tr, phones)
    v["av"][:] = smooth(v["av"], 10)
    v["ah"][:] = smooth(v["ah"], 8)
    return frames(tr, st)
