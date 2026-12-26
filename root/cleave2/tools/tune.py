"""The tune of the four: sixteen bars in F major, 3/4, in four parts that each
of them kept alone, and the chords under them.

    python3 tools/tune.py            prints the parts and checks how they sound together

The four once hummed it together at the barrier; each kept only its own part,
and none knows that it is a part. So each part alone must sound like a tune
with something missing, any two must fit, and all four together must be the
best thing in the game.

- IDLE has the tune of the chorus of the first game's song (song.py, CHORUS1),
  moved down to F.
- YIELD has the answers: it comes in after everybody else, on the second and
  third beat, two notes at a time, and leaves the bars where a phrase begins
  empty. Where a phrase ends it goes up, as if it asked.
- SPIN has a line of eighth notes that never rests: up the chord by leaps,
  down by steps, round and round, a wheel.
- HALT has one long note to a bar, the last two bars one note: a bass that
  walks down by half steps in the middle.

A note is (beat, beats, pitch): beats counted from the first beat of bar 1,
so the upbeat of the tune is at beat -1; pitch 60 is the middle C. Everything
here is plain data and functions of it; gen_music.py arranges it.
"""
import sys

BARS = 16
BEATS = 3                            # to a bar

# The chords, a bar each: the first game's chorus a fifth lower. A chord is
# its root and the pitch classes in it.
CHORDS = ["Bb", "C", "Am", "Dm", "Gm", "C", "F", "F7", "Bb", "Bbm", "F", "Dm", "Gm", "C", "F", "F7"]
NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
KINDS = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "M7": (0, 4, 7, 11), "m7": (0, 3, 7, 10),
         "9": (0, 4, 7, 10, 2), "add9": (0, 4, 7, 2), "madd9": (0, 3, 7, 2), "sus4": (0, 5, 7), "6": (0, 4, 7, 9)}
SCALE = (5, 7, 9, 10, 0, 2, 4)       # F major


def chord(name):
    """(root pitch class, set of pitch classes) of a chord name like Bbm or F7."""
    root = NAMES[name[0]]
    rest = name[1:]
    if rest.startswith("b"):
        root -= 1
        rest = rest[1:]
    elif rest.startswith("#"):
        root += 1
        rest = rest[1:]
    return root % 12, {(root + k) % 12 for k in KINDS[rest]}


def chord_at(beat):
    """The chord name at a beat (0 is the first beat of bar 1), cycling."""
    return CHORDS[int(beat // BEATS) % BARS]


def notes_of(bars):
    """Notes from a list of bars, each a list of (beats, pitch) with pitch None
    for a rest; bar 1 begins at beat 0."""
    out = []
    t = 0.0
    for bar in bars:
        start = t
        for beats, pitch in bar:
            if pitch is not None:
                out.append((t, beats, pitch))
            t += beats
        if abs(t - start - BEATS) > 1e-6:
            raise ValueError("a bar of %g beats: %r" % (t - start, bar))
    return out


# ---- IDLE: the tune --------------------------------------------------------
# "So go on, go home. I'll be all right. / I count to zero every night. /
# One of us at a time, that's fine: / the time you don't use is mine."
A3, Bb3, C4, Db4, D4, E3, F3, G3 = 57, 58, 60, 61, 62, 52, 53, 55
IDLE = [(-1, 1, A3)] + notes_of([
    [(1, D4), (1, C4), (1, Bb3)],
    [(2, C4), (1, G3)],
    [(2, A3), (1, C4)],
    [(2, A3), (1, G3)],
    [(2, Bb3), (1, A3)],
    [(2, G3), (1, E3)],
    [(2, F3), (1, G3)],
    [(3, A3)],
    [(1, D4), (1, D4), (1, C4)],
    [(2, Db4), (1, Bb3)],
    [(2, C4), (1, A3)],
    [(2, A3), (1, A3)],
    [(2, Bb3), (1, A3)],
    [(1, G3), (1, F3), (1, E3)],
    [(3, F3)],
    [(2, F3), (1, None)],
])
# The tune ends where the next round's upbeat begins.
IDLE_UPBEAT = (BARS * BEATS - 1, 1, A3)

# ---- YIELD: the answers ----------------------------------------------------
A4, C5, D5, Db5, E5, Eb5, F5, G5 = 69, 72, 74, 73, 76, 75, 77, 79
_ = None
YIELD = notes_of([
    [(3, _)],
    [(1, _), (1, G5), (1, E5)],
    [(1, _), (1, E5), (1, C5)],
    [(1, _), (1, D5), (1, F5)],     # goes up: a question
    [(3, _)],
    [(1, _), (1, E5), (1, C5)],
    [(1, _), (1, C5), (1, A4)],
    [(1, _), (1, C5), (1, Eb5)],    # to the seventh, and nobody answers
    [(3, _)],
    [(1, _), (1, F5), (1, Db5)],
    [(1, _), (1, C5), (1, A4)],
    [(1, _), (1, D5), (1, F5)],
    [(3, _)],
    [(1, _), (1, E5), (1, G5)],
    [(1, _), (1, F5), (1, C5)],
    [(1, _), (1, A4), (1, C5)],
])

# ---- HALT: one long note to a bar ------------------------------------------
Bb2, C3, A2, D2, G2, C2, F2, Eb2, Db2 = 46, 48, 45, 38, 43, 36, 41, 39, 37
HALT = notes_of([
    [(3, Bb2)], [(3, C3)], [(3, A2)], [(3, D2)],
    [(3, G2)], [(3, C2)], [(3, F2)], [(3, Eb2)],
    [(3, D2)], [(3, Db2)], [(3, C2)], [(3, D2)],
    [(3, G2)], [(3, C2)], [(3, F2)], [(3, _)],
])
# The last note lasts two bars.
HALT = [(t, b + (3 if t == 14 * BEATS else 0), p) for t, b, p in HALT]


# ---- SPIN: the wheel -------------------------------------------------------
# In each bar up three notes of the chord, then down by steps to a note from
# which the next bar's climb begins: round and round. Where the chord has a
# seventh or is minor, the steps down take its notes (Eb, Db, Ab); over G minor
# the line skips to A on the third beat, where IDLE sings A.
F4, G4, Ab4, Bb4, E4 = 65, 67, 68, 70, 64
SPIN_BARS = [
    [F4, Bb4, D5, C5, Bb4, A4],
    [G4, C5, E5, D5, C5, Bb4],
    [A4, C5, E5, D5, C5, Bb4],
    [F4, A4, D5, C5, Bb4, A4],
    [G4, Bb4, D5, Bb4, A4, F4],
    [G4, C5, E5, D5, C5, Bb4],
    [A4, C5, F5, E5, D5, C5],
    [A4, C5, Eb5, D5, C5, Bb4],
    [F4, Bb4, D5, C5, Bb4, A4],
    [F4, Bb4, Db5, C5, Bb4, Ab4],
    [F4, A4, C5, Bb4, A4, G4],
    [F4, A4, D5, C5, Bb4, A4],
    [G4, Bb4, D5, Bb4, A4, F4],
    [G4, C5, E5, D5, C5, Bb4],
    [A4, C5, F5, E5, D5, C5],
    [A4, C5, Eb5, D5, C5, Bb4],
]
SPIN = [(bar * BEATS + k * 0.5, 0.5, p) for bar, notes in enumerate(SPIN_BARS) for k, p in enumerate(notes)]

PARTS = {"IDLE": IDLE, "YIELD": YIELD, "SPIN": SPIN, "HALT": HALT}
ORDER = ["IDLE", "YIELD", "SPIN", "HALT"]


# ---- What the places make of a part ----------------------------------------
def moved(part, beats=0.0, up=0):
    """A part later by `beats` and higher by `up` semitones."""
    return [(t + beats, b, p + up) for t, b, p in part]


def stretched(part, k):
    """A part k times as slow."""
    return [(t * k, b * k, p) for t, b, p in part]


def in_bars(part, bars):
    """The notes of a part that begin in the given bars (counted from 0)."""
    return [(t, b, p) for t, b, p in part if int(t // BEATS) in bars]


def rounds(part, n, bars=BARS):
    """n rounds of a part, one after the other."""
    return [(t + k * bars * BEATS, b, p) for k in range(n) for t, b, p in part]


def tops(part):
    """The highest note of each bar, held for the bar."""
    out = []
    for bar in range(BARS):
        notes = in_bars(part, [bar])
        if notes:
            p = max(n[2] for n in notes)
            out.append((bar * BEATS, BEATS, p))
    return out


def firsts(part):
    """The first note of each bar, held for the bar."""
    out = []
    for bar in range(BARS):
        notes = sorted(in_bars(part, [bar]))
        if notes:
            out.append((bar * BEATS, BEATS, notes[0][2]))
    return out


def scale_step(p, d):
    """The note d steps of F major away from p (p need not be in the scale)."""
    while d:
        p += 1 if d > 0 else -1
        if p % 12 in SCALE:
            d += -1 if d > 0 else 1
    return p


def below(pitch, bar, steps=1):
    """The note of the bar's chord that is `steps` chord tones below pitch."""
    pcs = chord(CHORDS[bar % BARS])[1]
    p = pitch
    for _ in range(steps):
        p -= 1
        while p % 12 not in pcs:
            p -= 1
    return p


def chord_notes(bar, low, high):
    """The notes of a bar's chord between low and high."""
    pcs = chord(CHORDS[bar % BARS])[1]
    return [p for p in range(low, high + 1) if p % 12 in pcs]


# ---- Checking --------------------------------------------------------------
NOTE_NAMES = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]


def name_of(p):
    """A note's name, such as Bb3."""
    return "%s%d" % (NOTE_NAMES[p % 12], p // 12 - 1)


def sounding(part, t):
    """The pitch of a part that sounds at beat t, or None."""
    for s, b, p in part:
        if s <= t + 1e-6 < s + b:
            return p
    return None


HARSH = {1: "minor second", 2: "major second", 6: "tritone", 11: "major seventh"}


def clashes(names, strong_only=True):
    """Where two of the named parts sound a harsh interval at the same moment:
    on every eighth, or only where a beat begins."""
    found = []
    step = 1.0 if strong_only else 0.5
    t = 0.0
    while t < BARS * BEATS:
        ps = [(n, sounding(PARTS[n], t)) for n in names]
        ps = [(n, p) for n, p in ps if p is not None]
        for i in range(len(ps)):
            for j in range(i + 1, len(ps)):
                d = abs(ps[i][1] - ps[j][1]) % 12
                if d in HARSH:
                    # The seventh of a seventh chord against its root is meant.
                    pcs = chord(chord_at(t))[1]
                    if ps[i][1] % 12 in pcs and ps[j][1] % 12 in pcs:
                        continue
                    found.append((t, ps[i], ps[j], HARSH[d]))
        t += step
    return found


def foreign(name):
    """Notes of a part that are not in their bar's chord, where a beat begins."""
    out = []
    for s, b, p in PARTS[name]:
        if s < 0 or abs(s - round(s)) > 1e-6:
            continue
        if p % 12 not in chord(chord_at(s))[1]:
            out.append((s, name_of(p)))
    return out


def show():
    """Print the parts, the notes outside their chords, the ranges, and the harsh moments of every pair."""
    for n in ORDER:
        print("%-6s" % n, " ".join("%s@%g" % (name_of(p), s) for s, b, p in PARTS[n]))
    print()
    for n in ORDER:
        print("%-6s not in the chord on a beat: %s" % (n, foreign(n)))
    print()
    for n in ORDER:
        ps = [p for _, _, p in PARTS[n]]
        print("%-6s from %s to %s, %d notes" % (n, name_of(min(ps)), name_of(max(ps)), len(ps)))
    print()
    import itertools
    for a, b in itertools.combinations(ORDER, 2):
        c = clashes([a, b], strong_only=False)
        print("%s + %s: %d harsh moments%s" % (a, b, len(c), "" if not c else ": " + ", ".join(
            "%g %s/%s %s" % (t, name_of(x[1]), name_of(y[1]), what) for t, x, y, what in c[:8])))


if __name__ == "__main__":
    show()
