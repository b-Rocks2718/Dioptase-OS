"""From words to the movements of a throat: turns a line of text into the frames
that FIREDAMP's voice.c speaks (Marl, through a brass tube).

The steps are the classic ones of synthesis by rule: look the words up as
phonemes (lexicon.txt, or by the rules of letters.py for a word that is not
there), decide how long each lasts, give every phoneme its targets for the
resonances and sources, let them run into each other the way a tongue moves,
and lay a melody over it. Target values and durations follow published
measurements of American English (Klatt 1980 and 1987). Adapted from CLEAVE's
tools/speech.py: the throat runs at 12.5 kHz here, so no noise lies above
5.6 kHz, and a frame has a nineteenth number, the roughness of an old voice.

How Marl speaks depends on how much is left of that voice (manner): at 100 an
old stoker, low, warm, unhurried; in the thirties tired, slower, breathier and
lower; below 20 hardly more than breath, a whisper that keeps every consonant.
"""
import math
import os
import re

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FRAME_MS = 8                         # a frame of voice.c: VOICE_STEPS steps of 4 ms
TOP_NOISE = 5600                     # Hz: the throat runs at 12.5 kHz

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
    "Y": (80, 45, (270, 2150, 3000), (50, 220, 400), 0.62),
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
# noise 2 (frequency, level), plain noise, voicing. In natural speech an s is
# some 12 dB below the vowels around it, an f or th some 20; s and sh lie low
# and wide, for an old man's s is no whistle.
FRICATIVES = {
    "F": (105, 70, "lab", (1500, 2500, 6.5), (5200, 6), 6.5, 0),
    "V": (65, 45, "lab", (1500, 2500, 3.5), (5200, 3.5), 2.8, 0.42),
    "TH": (95, 65, "den", (1600, 2500, 3.4), (5200, 9), 4.8, 0),
    "DH": (50, 32, "den", (1600, 2500, 2.4), (5200, 4), 2.4, 0.50),
    "S": (110, 70, "alv", (4500, 1400, 13), (5400, 17), 1.4, 0),
    "Z": (80, 50, "alv", (4500, 1400, 7), (5400, 9), 0.8, 0.34),
    "SH": (115, 80, "pal", (2550, 600, 41), (4100, 33), 1.7, 0),
    "ZH": (75, 50, "pal", (2550, 600, 20), (4100, 17), 1, 0.36),
}
# Stops: length of the closure, place, voiced; what bursts, as above; ms of
# breath after the burst before a stressed vowel and elsewhere; and how loud
# noise 1 is the moment the closure lets go (voice.c, column 19), which is
# what tells a t from an h.
STOPS = {
    "P": (85, "lab", 0, (900, 1000, 26), (5200, 6), 8, 48, 18, 60),
    "B": (70, "lab", 1, (800, 850, 18), (5200, 4), 5, 8, 6, 34),
    "T": (70, "alv", 0, (4200, 1700, 38), (5500, 26), 4, 54, 24, 104),
    "D": (62, "alv", 1, (4000, 1800, 24), (5400, 16), 3, 10, 8, 62),
    "K": (75, "vel", 0, (0, 480, 54), (4700, 12), 4, 60, 28, 98),
    "G": (65, "vel", 1, (0, 480, 40), (4700, 9), 3, 16, 12, 62),
    "CH": (60, "pal", 0, (2700, 700, 50), (4400, 40), 3, 78, 70, 58),
    "JH": (38, "pal", 1, (2700, 700, 52), (4400, 40), 2, 70, 62, 20),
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

# Of those, the ones that keep their full form when nothing follows them in
# the phrase: "I don't know what you are", "where it came from".
STRANDED = {"are", "is", "was", "am", "be", "have", "has", "had", "do", "will", "can", "could", "would",
            "should", "of", "to", "for", "from", "at", "on", "in", "with", "about", "into", "that", "there",
            "this", "than", "then", "so", "as", "by", "or", "but"}


def load_lexicon():
    """lexicon.txt: a word and its phonemes on each line (CMU notation)."""
    words = {}
    path = os.path.join(HERE, "lexicon.txt")
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                if line.strip() and not line.startswith("#"):
                    word, phones = line.split(None, 1)
                    words[word] = phones.split()
    return words


LEXICON = None
GUESSED = {}                         # words said by the rules of letters.py, and how


def pronounce(word):
    """Phonemes of a word: from the lexicon, or else guessed from its letters
    (and remembered in GUESSED, so that the tool can list them)."""
    global LEXICON
    if LEXICON is None:
        LEXICON = load_lexicon()
    if word in LEXICON:
        return list(LEXICON[word])
    if word not in GUESSED:
        import letters
        GUESSED[word] = letters.guess(word)
    return list(GUESSED[word])


# ---- Text to phonemes ---------------------------------------------------
class Phone:
    """One sound: its name, how strongly it is stressed (0, 1, 2 for the accent
    of a phrase), and where it stands."""

    def __init__(self, name, stress=0, word=0, first=False, last=False, content=False):
        self.name, self.stress, self.word = name, stress, word
        self.first, self.last, self.content = first, last, content
        self.ms = 0.0
        self.accent = 0
        self.firm = False            # a stop that is sung: shut tight, let go hard

    def __repr__(self):
        return self.name + (str(self.stress) if self.stress else "")


# Where a long phrase without a comma takes a little breath of its own,
# before these words: "It stood there with its lamp out ^ as if nobody had come."
BREAKS = ("as if", "as though", "the way", "because", "until", "unless", "although", "though", "while")


def phrases(text):
    """Cut text at punctuation: a list of (words, mark). A phrase of seven
    words or more is also cut before one of BREAKS, with the mark "^": a short
    pause after which the melody goes on."""
    out = []
    for part in re.findall(r"[^.,?!~:;]+[.,?!~:;]*|[~]+", text):
        words = re.findall(r"[A-Za-z0-9'()]+(?:-[A-Za-z]+)*", part)
        marks = re.sub(r"[A-Za-z0-9'\s()-]", "", part)
        if words:
            out.append([[w.lower() for w in words], marks or ""])
        elif out:
            out[-1][1] += marks
    cut = []
    for words, marks in out:
        at = None
        if len(words) >= 7:
            for j in range(3, len(words) - 2):
                if " ".join(words[j:j + 2]) in BREAKS or words[j] in BREAKS:
                    at = j
                    break
        if at:
            cut.append([words[:at], "^"])
        cut.append([words[at:] if at else words, marks])
    return cut


def to_phones(words, focus=()):
    """Phonemes of a phrase, with the sounds that depend on their neighbours.
    A word in focus is never said in passing."""
    phones = []
    for i, word in enumerate(words):
        for piece_no, piece in enumerate(word.split("-")):
            weak = piece in WEAK and not (len(words) == 1) and word not in focus
            if i == len(words) - 1 and piece in STRANDED:
                weak = False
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


def set_lengths(phones, rate):
    """How long each sound lasts, by rules after Klatt."""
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
                k *= 1.35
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
        elif n == "HH":
            p.ms = 60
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
KEYS = ("av", "ah", "f1", "f2", "f3", "b1", "b2", "b3", "nz", "n1f", "n1w", "n1", "n2f", "n2", "n0", "rough", "burst")


def place_of(name):
    """Where in the mouth a consonant is made, for the movements of the
    formants into and out of it."""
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
        self.n = int(ms) + 1
        self.v = {k: np.zeros(self.n) for k in KEYS}
        self.f0 = np.zeros(self.n)

    def hold(self, key, t0, t1, value):
        """Set `key` to `value` from t0 to t1 ms."""
        self.v[key][max(int(round(t0)), 0):max(int(round(t1)), 0)] = value

    def ramp(self, key, points):
        """Pass through points (ms, value) with smooth turns; what falls
        before the start or after the end of the tracks is left out."""
        for (t0, v0), (t1, v1) in zip(points, points[1:]):
            a, b = int(round(t0)), int(round(t1))
            if b <= a:
                continue
            x = np.arange(b - a) / (b - a)
            y = v0 + (v1 - v0) * (x * x * (3 - 2 * x))
            lo, hi = max(a, 0), min(b, self.n)
            if lo < hi:
                self.v[key][lo:hi] = y[lo - a:hi - a]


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
    """ms rounded to whole frames, at least one."""
    return max(FRAME_MS, int(round(ms / FRAME_MS)) * FRAME_MS)


# When he breathes (build): ms of the sentence ahead that make him take a
# breath at a full stop however little he has said, and ms more than his air
# (VOICES) that he must have spoken to take one at a comma.
BREATH_AHEAD = 2800
BREATH_COMMA = 800


def build(groups, style):
    """Movements for phrases: (phones, pause after in ms, melody, whether it
    begins a sentence, and "after" for a few words said as an afterthought,
    low, soft and in passing). Returns Tracks. style is a dict of the voice's
    habits (manner)."""
    total = style["lead"]
    for phones, pause, _, _, _ in groups:
        for p in phones:
            p.ms = snap(p.ms)
            total += p.ms
        total += pause
    tr = Tracks(total + 200)
    v = tr.v
    for k, base in (("f1", 500), ("f2", 1500), ("f3", 2500), ("b1", 80), ("b2", 100), ("b3", 160), ("n1f", 4000), ("n1w", 1000), ("n2f", 7000), ("nz", 272)):
        v[k][:] = base
    t = float(style["lead"])
    ended = None                     # pitch at the end of the phrase before
    for phones, pause, melody, first, kind in groups:
        start = t
        for i, p in enumerate(phones):
            p.t0, p.t1 = t, t + p.ms
            t = p.t1
        voice_phones(tr, phones)
        st = style
        if kind == "after":
            st = dict(style, high=style["low"], accent=style["accent"] * 0.75)
        ended = lay_melody(tr, phones, start, t, melody, st, first, ended)
        a, b = int(start), int(t) + 1
        if kind == "after":
            v["av"][a:b] *= 0.75
            v["ah"][a:b] += 0.05
        if melody not in (",", "-"):
            # At the end of a sentence the voice lets go: its last 150 ms grow
            # softer and breathier instead of stopping short.
            c = max(a, b - 150)
            v["av"][c:b] *= np.linspace(1.0, 0.55, b - c)
            v["ah"][c:b] += np.linspace(0.0, 0.05, b - c) * (v["av"][c:b] > 0.2)
        t += pause
    # In a pause he breathes in, through a mouth half open, when he needs the
    # air: at a full stop once he has spoken style["air"] ms since his last
    # breath, or before a sentence of BREATH_AHEAD ms or more; at a comma
    # only after BREATH_COMMA ms more. Between short sentences he goes on
    # without one, the more tired the sooner he needs one (a
    # breath before every sentence was heard as mechanical). The longer the
    # pause, the deeper the breath, and no two are quite alike in depth,
    # length or the shape of the mouth.
    rng = np.random.default_rng(int(total))
    t = float(style["lead"])
    used = 0.0
    for k, (phones, pause, melody, _, _) in enumerate(groups):
        spoken = sum(p.ms for p in phones)
        t += spoken + pause
        used += spoken
        if pause < 200 or k + 1 >= len(groups) or groups[k + 1][4] == "after":
            continue                 # an afterthought follows hard on what came before
        ahead = 0.0
        for later, _, tune, _, _ in groups[k + 1:]:
            ahead += sum(p.ms for p in later)
            if tune not in (",", "-"):
                break
        if melody in (",", "-"):
            if used < style["air"] + BREATH_COMMA:
                continue
        elif used < style["air"] and ahead < BREATH_AHEAD:
            continue
        used = 0.0
        end = t - 50
        start = end - min(320, pause - 120) * rng.uniform(0.75, 1.0)
        depth = style["inhale"] * min(1.0, pause / 500.0) * rng.uniform(0.7, 1.15)
        tr.ramp("ah", [(start, 0.0), (start + rng.uniform(0.5, 0.7) * (end - start), depth), (end, 0.0)])
        for key, low, high in (("f1", 480, 620), ("f2", 1250, 1650), ("f3", 2300, 2600), ("b1", 170, 230)):
            tr.hold(key, start, end, rng.uniform(low, high))
    # Nothing in the throat jumps.
    for k, ms in (("av", 14), ("ah", 14), ("f1", 14), ("f2", 14), ("f3", 14), ("b1", 16), ("b2", 16), ("b3", 16)):
        v[k][:] = smooth(v[k], ms)
    tr.length = t
    return tr


def voice_phones(tr, phones, held=False):
    """The movements of a row of sounds. When a vowel is held long, as in
    singing, it stays at its beginning and glides only at the end."""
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
            tr.hold("ah", t0, t1, 0.030)
            if p.first and a and p.stress and (a.name in VOWELS or a.name in SONORANTS or a.name in NASALS):
                # A word that begins with a vowel is set off from the one before.
                tr.hold("av", t0 - 12, t0 + 12, 0.30)
            for key, w in zip(("b1", "b2", "b3"), VOWEL_WIDTH.get(name, (75, 95, 150))):
                tr.hold(key, t0, t1, w)
        elif name in SONORANTS:
            tr.hold("av", t0, t1, SONORANTS[name][4])
            tr.hold("ah", t0, t1, 0.02)
            for key, w in zip(("b1", "b2", "b3"), SONORANTS[name][3]):
                tr.hold(key, t0, t1, w)
            # After a voiceless stop or in "sw" they begin with breath.
        elif name in NASALS:
            tr.hold("av", t0, t1, 0.62)
            tr.hold("nz", t0, t1, 450)
            tr.hold("b1", t0, t1, 90)
            tr.hold("b2", t0, t1, 260)
            tr.hold("b3", t0, t1, 300)
            # The nose opens and closes over some 40 ms, so it stays open a
            # little into the sounds around it. It never opens at once: a gap
            # that jumps leaves the nose's resonance ringing (voice.c), and
            # where breath is most of the voice that rings out as a pop.
            if not (a and a.name in NASALS):
                tr.ramp("nz", [(t0 - 40, 285), (t0, 450)])
            if a and a.name in VOWELS:
                tr.hold("b1", t0 - 40, t0, 130)
            if not (b and b.name in NASALS):
                tr.ramp("nz", [(t1, 450), (t1 + 30, 285)])
        elif name == "HH":
            tr.hold("ah", t0, t1, 0.34)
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
    _, place, voiced, n1, n2, n0, vot_full, vot_short, bang = STOPS[p.name]
    t0, t1 = p.t0, p.t1
    # Voicing goes on through the closure of a voiced stop, faintly; through
    # that of "j" more, or it is heard as "t".
    tr.hold("av", t0, t1, (0.30 if p.name == "JH" else 0.07 if p.firm else 0.16) if voiced else 0)
    tr.hold("ah", t0, t1, 0)
    tr.hold("b1", t0, t1, 100 if voiced else 250)
    if voiced:
        tr.hold("f1", t0 + 6, t1 - 6, 210)
        tr.hold("b2", t0, t1, 400)
        tr.hold("b3", t0, t1, 400)
    affricate = p.name in ("CH", "JH")
    # Held, barely let go, before another closure. At the end of a phrase
    # Marl lets go of it properly, as an old man who wants to be understood
    # through a pipe does: the listener lost final p, t and k when he did not.
    if b and not affricate and (b.name in STOPS or b.name in NASALS) and b.word != p.word:
        k = 0.55
    elif not b:
        k = 1.1
    else:
        k = 1.0 if (b.stress or b.name in SONORANTS) else 0.75
    if p.firm:
        k = 1.25
    after_s = a and a.name == "S" and a.word == p.word and not p.first
    vot = vot_full if b and (b.stress or b.name in SONORANTS) and not after_s else vot_short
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
    # The closure lets go at t1. The frame that has a burst fires it as it
    # begins, one frame before its own time (voice.c), so the burst goes in
    # the first frame at least a frame after t1, and the noise that follows
    # starts there too: nothing of it may come before the burst.
    fb = FRAME_MS * math.ceil((t1 + FRAME_MS) / FRAME_MS)
    tr.hold("burst", fb, fb + FRAME_MS, bang * min(k, 1.0) * (1.15 if p.firm else 1.0))
    if affricate:
        end = fb + vot
        tr.ramp("n1", [(fb, n1[2] * 0.9 * k), (fb + vot * 0.4, n1[2] * k), (end, n1[2] * 0.3 * k)])
        tr.ramp("n2", [(fb, n2[1] * 0.9 * k), (fb + vot * 0.4, n2[1] * k), (end, n2[1] * 0.3 * k)])
        tr.hold("n0", fb, end, n0 * k)
    else:
        end = fb + burst
        tr.ramp("n1", [(fb, n1[2] * 0.8 * k), (end, n1[2] * 0.5 * k)])
        tr.ramp("n2", [(fb, n2[1] * 0.8 * k), (end, n2[1] * 0.4 * k)])
        tr.ramp("n0", [(fb, n0 * k), (end, n0 * 0.4 * k)])
        # It dies away in what follows.
        tail = min(vot, 30) if not voiced else 8
        tr.ramp("n1", [(end, n1[2] * 0.45 * k), (end + tail, 0)])
        tr.ramp("n2", [(end, n2[1] * 0.35 * k), (end + tail, 0)])
    tr.hold("n1f", t1 - 12, end + 30, f1)
    tr.hold("n1w", t1 - 12, end + 30, n1[1])
    tr.hold("n2f", t1 - 12, end + 30, n2[0])
    if not b and not voiced:
        # The breath that follows a stop let go at the end of a phrase.
        tr.ramp("ah", [(fb, 0.0), (fb + 6, 0.24), (fb + 50, 0.0)])
        tr.hold("b1", fb, fb + 50, 300)
    p.breath = (t1, vot, k, voiced, affricate, bool(b and (b.name in VOWELS or b.name in SONORANTS)))


def finish_stops(tr, phones):
    """Voicing starts late after voiceless stops: done last, since it reaches
    into the sounds that follow."""
    for p in phones:
        if p.name not in STOPS or not hasattr(p, "breath"):
            continue
        t1, vot, k, voiced, affricate, open_after = p.breath
        if not voiced:
            # build() smoothed the voice of what follows back into the end of
            # the closure; a voiceless closure is silent until it lets go.
            tr.hold("av", t1 - 8, t1, 0)
        if voiced and not affricate:
            continue
        if open_after or affricate:
            tr.hold("av", t1, t1 + vot, (0.30 if p.name == "JH" else 0.16) if voiced else 0)
            if not affricate:
                tr.ramp("ah", [(t1 + 6, 0.30 * k), (t1 + vot, 0.20 * k)])
                tr.hold("b1", t1, t1 + vot, 260)


VOICELESS = {"P", "T", "K", "CH", "F", "TH", "S", "SH", "HH"}
VOICED_NOISE = {"B", "D", "G", "JH", "V", "DH", "Z", "ZH"}


def nudge_pitch(tr, phones):
    """The little bends of pitch that come from the consonants: a vowel
    starts a little high after a voiceless one and a little low after a voiced
    one, and settles within some 40 ms. A voice without them is a machine's."""
    for i, p in enumerate(phones):
        if p.name not in VOWELS or i == 0:
            continue
        before = phones[i - 1].name
        d = 0.08 if before in VOICELESS else -0.04 if before in VOICED_NOISE else 0.0
        if d:
            a = int(round(p.t0))
            m = min(60, len(tr.f0) - a)
            if m > 0:
                tr.f0[a:a + m] *= 1 + d * np.exp(-np.arange(m) / 25.0)


# Accents whose peaks lie closer than this (ms) are bridged by lay_melody.
BRIDGE_MS = 480


def lay_melody(tr, phones, t0, t1, melody, style, first=True, start=None):
    """The pitch of a phrase: a line that sinks from high to low, a rise and
    fall on each accented syllable, each a step lower than the one before and
    the largest on the focus; at the end of a sentence the last syllables fall
    to the floor, and the voice creaks a little as it gets there; before a
    comma it stays up and lifts a little, and a question rises. A phrase that
    goes on from a comma starts where the one before left off (start, Hz)
    instead of high again. Returns the pitch at its end."""
    n = int(round(t1 + 60)) - int(round(t0))
    a = int(round(t0))
    x = np.arange(n) / max(n - 60, 1)
    top, low = style["high"], style["low"]
    if not first:
        top = low + (top - low) * 0.8 if start is None else max(low, start)
    line = top + (low - top) * np.minimum(x, 1.0) ** 0.8
    accents = [p for p in phones if p.name in VOWELS and p.accent]
    focus = [p for p in accents if p.accent == 2]
    bumps = np.zeros(n)
    # No two accents of a phrase alike, but the same each time it is said.
    rng = np.random.default_rng(int(t1 - t0) * 7 + len(phones))
    peaks = []
    for k, p in enumerate(accents):
        size = style["accent"] * (1.25 if p.accent == 2 else 1.0 - 0.14 * min(k, 3))
        if k == 0 and first and p.accent != 2:
            size *= 1.15             # a sentence sets out from its first accent
        size *= rng.uniform(0.8, 1.2)
        # The peak lies a little late in the syllable: a warm, unhurried rise.
        mid = p.t0 + 0.6 * (p.t1 - p.t0) - t0
        rise, fall = 90.0, 140.0 if p in focus else 170.0
        s = np.arange(n) - mid
        bumps = np.maximum(bumps, size * np.where(s < 0, np.exp(-(s / rise) ** 2), np.exp(-(s / fall) ** 2)))
        peaks.append((mid, size))
    # Between accents close together the voice stays up instead of dropping
    # back to the line between each: one arch over a group of words, not a
    # hop on every word (which was heard as stiff, evenly metered pitch).
    for (m0, s0), (m1, s1) in zip(peaks, peaks[1:]):
        if m1 - m0 < BRIDGE_MS:
            lo, hi = int(max(m0, 0)), int(min(m1, n))
            bumps[lo:hi] = np.maximum(bumps[lo:hi], 0.6 * min(s0, s1))
    pitch = line + smooth(bumps, 40)
    end = n - 60
    rough = np.zeros(n)
    if melody == "?":
        # A question asked for a yes or a no: down onto its last accent, then
        # up to the end.
        last = (accents[-1].t0 - t0) if accents else end - 260
        rise = max(end - last, 160.0)
        k = np.clip((np.arange(n) - (end - rise)) / rise, 0, 1)
        pitch = pitch - style["accent"] * 0.4 * np.sin(np.pi * np.minimum(k * 2, 1.0)) * (k < 0.5) \
            + style["accent"] * 2.6 * k * k
    elif melody == ",":
        k = np.clip((np.arange(n) - (end - 180)) / 180.0, 0, 1)
        pitch = pitch + style["accent"] * 0.6 * k * k
    elif melody == "-":
        pass
    else:
        # The fall starts after the focus and reaches the floor at the end.
        after = int(max((focus[-1].t1 if focus else t1 - 250) - t0, end - 420))
        k = np.clip((np.arange(n) - after) / max(end - after, 60.0), 0, 1)
        pitch = pitch - (pitch - style["floor"]) * k ** 1.4
        rough = style["creak"] * np.clip((np.arange(n) - (end - 200)) / 200.0, 0, 1)
    tr.f0[a:a + n] = pitch
    tr.v["rough"][a:a + n] = np.maximum(tr.v["rough"][a:a + n], rough)
    return float(pitch[max(0, end - 1)])


# Marl, by how much of the voice is left (manner). high, low, floor: Hz of the
# melody's top, the end of a phrase, and the bottom of a final fall; accent:
# Hz an accent rises; rate: how much longer than usual each sound lasts;
# level: of the buzz; breath: noise with the voice; whisper: how much of the
# voice turns into breath; size: of the formants against an average man's
# (a longer throat is lower); rough and creak: how much pitch and loudness
# waver (0..255), always and at the end of a sentence; stop and comma: ms of
# the pauses; inhale: how loud the breath he takes in a long pause is; air:
# ms he speaks on one breath before he takes another at a full stop (build).
VOICES = (
    (100, dict(high=114.0, low=90.0, floor=70.0, accent=31.0, rate=1.20, level=118.0, breath=0.13, whisper=0.0,
               size=0.95, rough=45.0, creak=70.0, stop=460, comma=210, inhale=0.10, air=2400)),
    (60, dict(high=108.0, low=87.0, floor=70.0, accent=26.0, rate=1.27, level=110.0, breath=0.15, whisper=0.0,
              size=0.95, rough=60.0, creak=90.0, stop=520, comma=230, inhale=0.12, air=2200)),
    (34, dict(high=101.0, low=83.0, floor=70.0, accent=19.0, rate=1.37, level=98.0, breath=0.17, whisper=0.12,
              size=0.95, rough=85.0, creak=100.0, stop=600, comma=250, inhale=0.16, air=1900)),
    (20, dict(high=95.0, low=81.0, floor=71.0, accent=14.0, rate=1.45, level=88.0, breath=0.17, whisper=0.5,
              size=0.95, rough=70.0, creak=70.0, stop=680, comma=270, inhale=0.18, air=1600)),
    (6, dict(high=90.0, low=80.0, floor=72.0, accent=9.0, rate=1.55, level=80.0, breath=0.2, whisper=0.9,
             size=0.95, rough=40.0, creak=40.0, stop=760, comma=290, inhale=0.18, air=1300)),
)


def manner(left):
    """The style of Marl's voice with `left` of it left (100 .. 0), between
    the anchors of VOICES."""
    left = max(VOICES[-1][0], min(VOICES[0][0], left))
    for (hi, a), (lo, b) in zip(VOICES, VOICES[1:]):
        if lo <= left <= hi:
            k = (hi - left) / float(hi - lo)
            st = {key: a[key] + (b[key] - a[key]) * k for key in a}
            st["lead"] = 16
            return st
    raise ValueError("no voice for %r" % left)


STYLE = manner(100)
LAST = []                            # the sounds of the last line spoken: (phoneme, ms from, ms to)


def speak(text, style=None, focus=(), after=False):
    """Frames for a line: an array of 20-byte rows. focus: words that carry
    the main accent of the phrase they are in, instead of its last content
    word; after: the last sentence is an afterthought (stress.py)."""
    st = dict(STYLE, **(style or {}))
    focus = set(w.lower() for w in focus)
    groups = []
    parts = phrases(text)
    sentence_start = True
    for words, marks in parts:
        phones = to_phones(words, focus)
        accents = [p for p in phones if p.name in VOWELS and p.stress and p.content]
        for p in accents:
            p.accent = 1
        chosen = [p for p in accents if words[p.word] in focus]
        if chosen:
            chosen[0].accent = 2
            # What comes after the focus is said in its shadow.
            for p in accents:
                if p.word > chosen[0].word:
                    p.accent = 0
        elif accents:
            accents[-1].accent = 2
        set_lengths(phones, st["rate"])
        pause = 0
        melody = "."
        if marks.startswith(","):
            pause, melody = st["comma"], ","
        elif marks.startswith("^"):
            pause, melody = 70, "-"
        elif marks.startswith("?"):
            pause, melody = st["stop"], "?" if words[0] not in ("what", "who", "why", "how", "where") else "."
        elif marks:
            pause = st["stop"]
        pause += 260 * marks.count("~")
        groups.append([phones, snap(pause) if pause else 0, melody, sentence_start, ""])
        sentence_start = not marks.startswith((",", "^"))
    groups[-1][1] = 80
    if after and len(groups) > 1 and groups[-1][3]:
        # It follows hard on the sentence before.
        groups[-1][4] = "after"
        groups[-2][1] = snap(groups[-2][1] * 0.6)
    tr = build(groups, st)
    LAST[:] = [(p.name, p.t0, p.t1) for phones, _, _, _, _ in groups for p in phones]
    for phones, _, _, _, _ in groups:
        finish_stops(tr, phones)
        nudge_pitch(tr, phones)
    tr.v["av"][:] = smooth(tr.v["av"], 10)
    tr.v["ah"][:] = smooth(tr.v["ah"], 8)
    return frames(tr, st)


def frames(tr, st):
    """The tracks as frames of voice.c, one every FRAME_MS."""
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
    # A living voice never holds quite still: it drifts slowly, by a percent
    # or so, and an old one trembles a little besides, never quite in time
    # (a singer less: his vibrato is in the tune).
    rng = np.random.default_rng(len(f0))
    drift = smooth(smooth(rng.standard_normal(len(f0)), 30), 30)
    drift *= 0.008 / (np.std(drift) + 1e-9)
    rate = smooth(smooth(rng.standard_normal(len(f0)), 60), 60)
    rate = 5.3 + 0.4 * rate / (np.std(rate) + 1e-9)
    turn = np.cumsum(2 * math.pi * rate * FRAME_MS / 1000.0)
    f0 = f0 * (1 + drift + st.get("tremor", 0.003) * np.sin(turn))
    out = np.zeros((count, 20), np.uint8)
    pitch = np.clip(f0 * 64, 0, 65535).astype(int)
    out[:, 0], out[:, 1] = pitch & 255, pitch >> 8
    s = st["size"]
    w = st["whisper"]

    def put(col, x, lo=0, hi=255):
        """Store x in column `col` of the frames, rounded and kept within
        lo..hi."""
        out[:, col] = np.clip(np.round(x), lo, hi)

    # A whisper: what was buzz becomes breath through the same throat, which
    # is then a little looser (wider resonances).
    put(2, v["av"] * st["level"] * (1 - w))
    breath = v["ah"] + st["breath"] * (v["av"] > 0.3) + 0.55 * w * v["av"]
    put(3, breath * st["level"])
    put(4, v["f1"] * s / 4)
    put(5, v["f2"] * s / 12)
    put(6, v["f3"] * s / 16)
    put(7, v["b1"] * (1 + 0.8 * w) / 4)
    put(8, v["b2"] * (1 + 0.4 * w) / 4)
    put(9, v["b3"] * (1 + 0.3 * w) / 4)
    put(10, v["nz"] / 4)
    put(11, np.minimum(v["n1f"], TOP_NOISE) / 40, 1)
    put(12, v["n1w"] / 16, 1)
    put(13, v["n1"] * st["level"] / 118)
    put(14, np.minimum(v["n2f"], TOP_NOISE) / 40, 1)
    put(15, v["n2"] * st["level"] / 118)
    put(16, v["n0"] * st["level"] / 118)
    put(17, np.full(count, 3300 * s / 20))
    put(18, st["rough"] + v["rough"])
    put(19, v["burst"] * st["level"] / 118)
    out[-1, [2, 3, 13, 15, 16]] = 0
    return out


# ---- Singing ------------------------------------------------------------
# Small words are not swallowed when they are sung.
SUNG = {
    "a": "AX", "the": "DH AX", "to": "T UW", "and": "AE N D", "of": "AH V", "at": "AE T", "is": "IH Z", "it": "IH T",
    "in": "IH N", "on": "AA N", "or": "AO R", "for": "F AO R", "you": "Y UW", "your": "Y AO R", "i": "AY", "me": "M IY",
    "i'll": "AY L", "our": "AW1 R", "us": "AH S", "so": "S OW", "every": "EH1 V R IY", "between": "B IH T W IY1 N", "had": "HH AE D",
}
SING_LEAD = 600                      # ms from the start of a recording to its first note
SING_INHALE = 420                    # ms of the breath he takes in that time, before the first sound


def hertz(note):
    """The frequency of a MIDI note."""
    return 440.0 * 2 ** ((note - 69) / 12.0)


def sing(words, beat_ms, style=None):
    """Frames for a sung line: words as from song.syllables. The first note is
    SING_LEAD ms after the beginning."""
    st = dict(STYLE, **(style or {}))
    phones = []
    for i, (word, notes) in enumerate(words):
        names = SUNG[word].split() if word in SUNG else pronounce(word)
        if word == "the" and i + 1 < len(words):
            follow = words[i + 1][0]
            if (SUNG[follow].split() if follow in SUNG else pronounce(follow))[0].rstrip("012") in VOWELS:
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
    set_lengths(phones, 1.18)
    for p in phones:
        if p.name in STOPS and p.name not in ("CH", "JH"):
            p.firm = True
            p.ms = max(p.ms, 84)
    # Every vowel has a note; its sound begins on the beat, and the consonants
    # before it take their time from what is before.
    notes = [n for _, ns in words for n in ns]
    vowels = [i for i, p in enumerate(phones) if p.name in VOWELS]
    if len(vowels) != len(notes):
        raise ValueError("%d vowels for %d notes: %s" % (len(vowels), len(notes), phones))
    at = [float(SING_LEAD)]
    for _, beats in notes:
        at.append(at[-1] + beats * beat_ms)
    first = vowels[0]
    t = at[0]
    for p in reversed(phones[:first]):
        p.t1, p.t0 = t, t - p.ms
        t = p.t0
    for k, i in enumerate(vowels):
        end = vowels[k + 1] if k + 1 < len(vowels) else len(phones)
        between = phones[i + 1:end]
        room = at[k + 1] - at[k]
        if k + 1 == len(vowels):
            room = min(room, 1e9) - 60
        need = sum(p.ms for p in between)
        squeeze = min(1.0, room * 0.55 / need) if need else 1.0
        t = at[k] + room - need * squeeze
        phones[i].t0, phones[i].t1 = at[k], t
        for p in between:
            p.t0, p.t1 = t, t + p.ms * squeeze
            t = p.t1
    # Voiceless stops let go a little early, so that the vowel is on the beat.
    for p in phones:
        p.t0, p.t1 = round(p.t0 / 4) * 4.0, round(p.t1 / 4) * 4.0
        p.ms = p.t1 - p.t0
    total = phones[-1].t1
    tr = Tracks(total + 300)
    v = tr.v
    for k, base in (("f1", 500), ("f2", 1500), ("f3", 2500), ("b1", 80), ("b2", 100), ("b3", 160), ("n1f", 4000), ("n1w", 1000), ("n2f", 7000), ("nz", 272)):
        v[k][:] = base
    voice_phones(tr, phones, held=True)
    # Singers spit their consonants out (s, th and the k of "dark" were
    # still lost at 1.45, 1.25 and 1.45), the weak hiss at the end of a word
    # most of all (the th of "hearth" was still heard to blur at 1.6).
    for k, gain in (("n1", 1.75), ("n2", 1.6), ("n0", 1.6)):
        v[k][:] *= gain
    for p in phones:
        if p.last and p.name in ("TH", "F", "S"):
            a, b = int(p.t0), int(p.t1) + 30
            for k in ("n1", "n2", "n0"):
                v[k][a:b] *= 1.4
    rng = np.random.default_rng(int(total) * 7 + len(notes))
    # Before the line he breathes in, through a mouth half open (lines that
    # followed each other without a breath were heard as cramped).
    end = phones[0].t0 - 60
    start = max(20.0, end - SING_INHALE * rng.uniform(0.85, 1.0))
    if end - start > 150:
        tr.ramp("ah", [(start, 0.0), (start + rng.uniform(0.55, 0.7) * (end - start), 0.28 * rng.uniform(0.85, 1.1)),
                       (end, 0.0)])
        for key, low, high in (("f1", 480, 620), ("f2", 1250, 1650), ("f3", 2300, 2600), ("b1", 170, 230)):
            tr.hold(key, start, end, rng.uniform(low, high))
    # The tune. He glides from note to note and comes into each from a
    # little below, more after a leap up or at the start of the line, and
    # lets the end of the line fall a little as he lets it go; a leap of a
    # third or more he takes more slowly, through the middle of it. On a long
    # note a vibrato grows that is never quite the same twice: its speed, its
    # depth and how late it comes differ from note to note, and its depth and
    # speed wander within the note. (Notes that changed like steps, and the
    # same vibrato on every long note, were heard as a machine; the leaps and
    # a vibrato of one speed a note, as still a little stiff.)
    ms = np.arange(tr.n, dtype=float)
    tone = np.zeros(tr.n)
    scoop = np.zeros(tr.n)
    depth = np.zeros(tr.n)
    speed = np.full(tr.n, 5.3)
    for k, i in enumerate(vowels):
        a = 0 if k == 0 else int(phones[i].t0) - 45
        t0 = phones[i].t0
        if k > 0 and abs(notes[k][0] - notes[k - 1][0]) >= 4:
            tone[max(0, a - 70):a] = 0.5 * (notes[k][0] + notes[k - 1][0])
        tone[a:] = notes[k][0]
        dip = 0.45 if k == 0 or notes[k][0] > notes[k - 1][0] else 0.22
        after = ms >= t0
        scoop[after] = -dip * rng.uniform(0.8, 1.2) * np.exp(-(ms[after] - t0) / rng.uniform(50.0, 80.0))
        if phones[i].t1 - t0 > 380:
            grow = np.clip((ms[a:] - t0 - rng.uniform(220.0, 400.0)) / rng.uniform(300.0, 500.0), 0, 1)
            breathe = 1 + 0.2 * np.sin(2 * math.pi * rng.uniform(0.5, 0.9) * ms[a:] / 1000.0 + rng.uniform(0, 2 * math.pi))
            depth[a:] = rng.uniform(0.2, 0.32) * grow * breathe
            wander = np.sin(2 * math.pi * rng.uniform(0.25, 0.5) * ms[a:] / 1000.0 + rng.uniform(0, 2 * math.pi))
            speed[a:] = rng.uniform(4.9, 5.7) + 0.35 * wander
        else:
            depth[a:] = 0.0
    fall = ms > total - 220
    scoop[fall] -= 0.3 * ((ms[fall] - (total - 220)) / 220.0) ** 2
    tone = smooth(smooth(tone, 70), 40) + scoop
    turn = np.cumsum(2 * math.pi * smooth(speed, 100) / 1000.0)
    tone = tone + smooth(depth, 60) * np.sin(turn)
    tr.f0[:] = 440.0 * 2 ** ((tone - 69) / 12.0)
    v["av"][:] = smooth(v["av"], 18)
    v["ah"][:] = smooth(v["ah"], 18)
    # The last note is let go gently.
    a, b = int(phones[-1].t1) - 260, int(phones[-1].t1)
    v["av"][a:b] *= np.linspace(1, 0.35, b - a)
    for k, ms in (("f1", 24), ("f2", 24), ("f3", 24), ("b1", 16), ("b2", 16), ("b3", 16)):
        v[k][:] = smooth(v[k], ms)
    tr.length = total
    finish_stops(tr, phones)
    v["av"][:] = smooth(v["av"], 10)
    v["ah"][:] = smooth(v["ah"], 8)
    return frames(tr, st)
