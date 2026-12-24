"""The first pieces: the title, the Cinder Galleries, the hearth, and the
machines.

Layers (bank.Piece): 0 and 1 are what is heard while exploring, 2 and 3 come
in with danger; all four share one harmony, bar by bar, so that danger can
come and go at any moment.
"""
import instruments as I
import song
from music import CHAMBER, FOUNDRY, GALLERY, HALL, Score, chord, pitch

EXPLORE = (1.0, 0.85, 0.0)           # (near, far, from) of the layers
QUIET = (1.0, 0.55, 0.0)
DANGER = (0.0, 1.0, 0.02)
DEEP_DANGER = (0.0, 1.0, 0.5)

# The balance (see tools/sound/balance.py, which measures it): a stratum is
# heard at about -30 dB (the mean power of 400 ms, where there is sound) while
# exploring and -25 dB in full danger; the Damp at -40 and -33; the hearth at
# -31; the title at -25; a boss at -23. Marl speaks at about -17 and ducks the
# music by 6 dB, so his words stand 18 dB clear of it; effects peak at -12 to
# -6 dBFS. Each piece's level is set to that, and where its danger is too loud
# or too soft beside its exploring, the layers of danger are scaled.


def scaled(layer, k):
    """A layer's gains times k."""
    return (layer[0] * k, layer[1] * k, layer[2])


def up(notes, n):
    """The notes moved by n semitones."""
    return [p + n for p in notes]


# ---- The title -----------------------------------------------------------------


def title():
    """The whole song. A pedal and a bell; the tune in the cello, under the
    reeds, as a hymn has it in the tenor; a call of horns; the tune again in
    horns and violins over voices; and a music box that remembers its end."""
    s = Score(84, seed=1)
    reeds, cello, box, iron = I.harmonium(), I.cello(), I.celesta(), I.iron()
    low, high, horns, voices, bass, drums = I.low_strings(), I.high_strings(), I.horns(), I.choir(), I.bass(), I.timpani()

    # Bars 1-4: the pedal, a bell, and the music box.
    s.note(0, 12, low, pitch("D2"), 0.32, hold=1.0)
    s.chords(0, reeds, [chord("D4 F4 A4")], 6, 0.20)
    s.chords(6, reeds, [chord("C4 E4 G4")], 6, 0.18)
    s.note(0, 6, iron, pitch("D4"), 0.42)
    s.note(6, 6, iron, pitch("A3"), 0.30)
    s.line(6, box, "D5/2 F5/1 | A5/2 G5/1", 0.36)

    # Bars 5-20: the tune in the cello, an octave down, the reeds above it.
    v1 = 12
    s.line(v1, cello, song.MELODY, 0.62, hold=0.98, shift=-12)
    for i in range(16):
        b = v1 + 3 * i
        s.chords(b, reeds, [up(song.CHORDS[i], 12)], 3, 0.20)
        s.note(b, 3, bass, song.BASS[i], 0.5, hold=0.9)
    # The music box answers the ends of phrases.
    s.line(v1 + 10, box, "A5/1 | D6/2 C6/1", 0.30)
    s.line(v1 + 22, box, "F5/1 E5/1 D5/1", 0.27)
    s.line(v1 + 34, box, "E5/1 | C#6/3", 0.27)

    # Bars 21-24: the horns call with the head of the song.
    c = 60
    s.line(c, horns, "D4/2 F4/1 | A4/3 | G4/2 E4/1 | A4/3", 0.55)
    s.chords(c, reeds, [chord("D4 F4 A4"), chord("C4 F4 A4"), chord("C4 E4 G4"), chord("C#4 E4 A4")], 3, 0.2)
    for i, n in enumerate(("D2", "F2", "C2", "A1")):
        s.note(c + 3 * i, 3, bass, pitch(n), 0.5)
    s.note(c + 9, 3, drums, pitch("A2"), 0.45)

    # Bars 25-40: the tune in horns and violins, over voices.
    v2 = 72
    s.line(v2, horns, song.MELODY, 0.55)
    s.line(v2, high, song.MELODY, 0.32, shift=12)
    for i in range(16):
        b = v2 + 3 * i
        s.chords(b, voices, [up(song.CHORDS[i][1:], 12)], 3, 0.22)
        s.chords(b, reeds, [up(song.CHORDS[i], 12)], 3, 0.14)
        s.note(b, 3, low, song.BASS[i] + 12, 0.32, hold=0.98)
        s.note(b, 3, bass, song.BASS[i], 0.45)
        if i % 4 == 0:
            s.note(b, 3, drums, song.BASS[i] + 12, 0.40)
        # The music box turns the chords over, high up.
        top = up(song.CHORDS[i], 24)
        s.line(b, box, "%s/1 %s/1 %s/1" % tuple(name(p) for p in (top[2], top[1], top[0])), 0.13)
    s.note(v2 + 24, 6, iron, pitch("A4"), 0.30)

    # Bars 41-46: the music box remembers the end, over a pedal.
    e = 120
    s.line(e, box, "D5/2 F5/1 | A5/2 G5/1 | F5/2 E5/1 | D5/3", 0.26)
    s.chords(e, reeds, [chord("D4 F4 A4"), chord("C4 F4 A4"), chord("C4 E4 G4"), chord("D4 F4 A4")], 3, 0.17)
    s.note(e + 12, 6, reeds, pitch("D4"), 0.15)
    s.note(e + 12, 6, reeds, pitch("A4"), 0.13)
    s.note(e, 18, low, pitch("D2"), 0.28, hold=1.0)
    s.note(e + 12, 6, iron, pitch("D4"), 0.35)
    return s.piece("title", 138, again=12, level=0.55, key=0, room=HALL)


NOTE_NAMES = ("C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B")


def name(p):
    """The note name of a MIDI pitch, such as F#4 for 66."""
    return "%s%d" % (NOTE_NAMES[p % 12], p // 12 - 1)


# ---- The Cinder Galleries ---------------------------------------------------------

CINDER = {
    "Am": ("A3 C4 E4", "A1", "C2 E2 G2"), "D": ("A3 D4 F#4", "D2", "F#2 A2 C2"),
    "C": ("G3 C4 E4", "C2", "E2 G2 B1"), "G": ("G3 B3 D4", "G1", "B1 D2 F#2"),
    "Em": ("G3 B3 E4", "E2", "G2 B1 D2"), "F#o": ("F#3 A3 C4 E4", "F#1", "A1 C2 E2"),
    "E": ("G#3 B3 E4", "E2", "G#2 B1 D2"),
}
CINDER_BARS = ("Am Am D Am C G Am Em "
               "C D Am Am F#o G Em E "
               "Am D Am D C G D Am "
               "G Em C D Am G Em E").split()


def walk(s, beat, ins, bar, following, loud, layer):
    """A bar of walking bass: the root, two notes of the chord, and a step
    into the next root."""
    _, root, others = CINDER[bar]
    r = pitch(root)
    nxt = pitch(CINDER[following][1])
    tones = [pitch(n) for n in others.split()]
    approach = nxt + (1 if nxt <= r else -1) if (nxt - r) % 12 else nxt + 7
    while approach > 45:
        approach -= 12
    while approach < 33:
        approach += 12
    for k, p in enumerate([r, tones[0], tones[1], approach]):
        s.note(beat + k, 1, ins, p, loud * (1.0 if k == 0 else 0.8), layer, hold=0.85)


def cinder():
    """The first stratum, A Dorian, 4/4 at a slow walk: struck iron, reeds,
    a plucked bass. Explored for a long time, so it leaves room: the bass
    walks in some sections and only stands in others, and the reeds grow
    softer where it rests; the iron says the song's head in pieces, and in
    between a wooden flute has a tune of its own, sparse, with rests (the
    first hour of the game had no tune). Danger brings short strings, a drum,
    hammers on stone and iron (layer 2), and long low strings and kettle
    drums (layer 3)."""
    s = Score(66, seed=2)
    reeds, iron, bass, horns, flute = I.harmonium(), I.iron(), I.bass(), I.horns(), I.flute()
    short, low, drums = I.short_strings(), I.low_strings(), I.timpani()
    big, stone, clank, gravel = I.big_drum(), I.stone(), I.clank(), I.gravel()
    n = len(CINDER_BARS)
    for i, bar in enumerate(CINDER_BARS):
        b = 4 * i
        voicing, root, _ = CINDER[bar]
        nxt = CINDER_BARS[(i + 1) % n]
        section = i // 8
        # Layer 0: bass and reeds.
        if section in (1, 3):
            walk(s, b, bass, bar, nxt, 0.55, 0)
        elif section == 0:
            s.note(b, 2, bass, pitch(root), 0.55, 0, hold=0.9)
            s.note(b + 2, 2, bass, pitch(CINDER[bar][2].split()[1]), 0.42, 0, hold=0.8)
        elif i % 2 == 0:
            s.note(b, 4, bass, pitch(root), 0.5, 0, hold=0.95)
        else:
            # Where it rests, a soft answer on the third beat (the bars after
            # the flute's tune without it were heard as a little static).
            s.note(b + 2, 2, bass, pitch(CINDER[bar][2].split()[1]), 0.34, 0, hold=0.8)
        # The reeds never leave a bar bare (a bar with the bass alone was heard
        # as a hole): softer where the bass rests and on the diminished chord.
        if not (section == 0 and i < 2):
            soft = bar == "F#o" or (section == 2 and i % 2 == 1)
            s.chords(b, reeds, [chord(voicing)], 4, 0.11 if soft else 0.18 if section != 3 else 0.2, 0)
        # Layer 2: the pulse of danger.
        r2 = pitch(root) + 12
        for k, a in enumerate((1.0, 0.55, 0.75, 0.55, 0.9, 0.55, 0.75, 0.6)):
            s.note(b + 0.5 * k, 0.5, short, r2 if k % 4 else r2 - 12 if r2 > 45 else r2, 0.5 * a, 2, hold=0.5)
        s.note(b, 1, big, 60, 0.7, 2)
        s.note(b + 2, 1, big, 60, 0.45, 2)
        s.note(b + 1, 1, stone, 60, 0.55, 2)
        s.note(b + 3, 1, stone, 60, 0.6, 2)
        s.note(b + 3.5, 0.5, stone, 60, 0.3, 2)
        for k in range(8):
            s.note(b + 0.5 * k, 0.5, gravel, 60, 0.25 if k % 2 else 0.35, 2)
        if i % 2 == 1:
            s.note(b + 3.5, 0.5, clank, 60, 0.45, 2)
        # Layer 3: long low strings, kettle drums.
        s.note(b, 4, low, pitch(root) + 12, 0.36, 3, hold=1.0)
        s.note(b, 4, low, pitch(root) + 19, 0.24, 3, hold=1.0)
        if i % 4 == 0:
            s.note(b, 2, drums, pitch(root) + 12 if pitch(root) + 12 <= 50 else pitch(root), 0.5, 3)
    # Layer 1: the iron, in pieces of the song's head.
    s.line(8, iron, "A4/3 C5/1 | E5/3 D5/1 | r/2 E5/1 D5/1 | C5/2 B4/2 | A4/4", 0.40, 1)
    s.note(48, 4, iron, pitch("E5"), 0.28, 1)                  # under the flute's rest
    s.line(64, iron, "A4/4 | C5/4 | E5/4 | D5/4", 0.30, 1)
    # The flute, in the sections where the iron is silent.
    s.line(32, flute, "r/1 E5/2 D5/1 | F#5/3 E5/1 | C5/4 | r/4 | r/1 A4/1 C5/1 E5/1 | D5/3 B4/1 | E5/4 | D5/2 B4/2",
           0.36, 1, hold=0.96)
    s.line(96, flute, "r/2 G4/1 A4/1 | B4/3 G4/1 | E5/4 | D5/3 C5/1 | C5/2 B4/1 A4/1 | B4/4 | r/2 G4/1 B4/1 | G#4/4",
           0.34, 1, hold=0.96)
    # Far off, a horn: the Stokers' pumps, or somebody's memory of them.
    s.chords(112, horns, [chord("A3 E4")], 8, 0.16, 1, hold=0.95)
    return s.piece("cinder galleries", 4 * n, again=0, level=0.77, key=7,
                   layers=(EXPLORE, QUIET, DANGER, DEEP_DANGER), room=GALLERY)


# ---- The hearth ----------------------------------------------------------------


def hearth():
    """Resting beside a fire: the song as a lullaby in G, slow. A harp rolls
    one chord and lets it ring, then rocks under a music box that has the
    tune; then voices hum it with the box answering. The harp's eighths rise
    to the top of each bar and fall back softer, a little unevenly, as a hand
    plays them; the second bar of each phrase it lilts (the bass, then the
    chord twice), the last it only rolls the chord and lets it ring; low
    strings hold the bass. (Even eighths, all alike and never pausing, with no
    bass, were heard as a clockwork grid, and a bar of them before the tune
    as a bar repeated.)"""
    s = Score(66, seed=3)
    K = 5
    box, harp, hum, reeds, low = I.celesta(), I.harp(), I.hum(), I.harmonium(), I.low_strings()

    def rock(beat, voicing, bass, loud, figure="rock"):
        """A bar of the harp: down to the bass and up through the chord, or a
        lilt, or a rolled chord left to ring."""
        c = up(voicing, K + 12)

        def pluck(at, beats, p, a, hold):
            """A note of the hand: some 15 ms early or late and up to 15 %
            softer or louder than written, besides the score's own spread
            (with that alone the eighths were still heard as one velocity)."""
            s.note(at, beats, harp, p, loud * a * (1 + s.rng.uniform(-0.15, 0.15)), hold=hold, loose=0.015)

        if figure == "rock":
            for k, (p, a) in enumerate(zip((bass, c[0], c[1], c[2], c[1], c[0]), (1.0, 0.5, 0.64, 0.84, 0.58, 0.44))):
                pluck(beat + 0.5 * k, 0.5 if k < 5 else 1.0, p, a, 2.0)
        elif figure == "lilt":
            pluck(beat, 1, bass, 1.0, 2.0)
            for at, a in ((1, 0.62), (2, 0.5)):
                for k, p in enumerate(c):
                    pluck(beat + at + 0.04 * k, 1, p, a, 1.5)
        else:
            pluck(beat, 3, bass, 0.9, 1.0)
            for k, p in enumerate(c):
                pluck(beat + 0.5 + 0.12 * k, 2.5 - 0.12 * k, p, 0.72, 1.0)

    def figure(i):
        """Which figure bar i of a verse has: in every four, the rocking, a
        lilt, the rocking, and the chord left to ring."""
        return "hold" if i % 4 == 3 else "lilt" if i % 4 == 1 else "rock"

    swell = (0.92, 1.0, 1.06, 0.9)          # over each phrase of four bars
    gm = song.CHORDS[0]
    rock(0, gm, song.BASS[0] + K + 12, 0.36, "hold")
    s.chords(0, hum, [up(gm[1:], K + 12)], 3, 0.13, hold=0.98)
    s.note(0, 3, low, song.BASS[0] + K, 0.13, hold=1.0)
    v1 = 3
    s.line(v1, box, song.MELODY, 0.42, shift=K + 12)
    for i in range(16):
        b = v1 + 3 * i
        rock(b, song.CHORDS[i], song.BASS[i] + K + 12, 0.38 * swell[i % 4], figure(i))
        s.note(b, 3, low, song.BASS[i] + K, 0.13, hold=1.0)
        if i % 2 == 0 or figure(i) == "hold":
            s.chords(b, hum, [up(song.CHORDS[i][1:], K + 12)], 3, 0.16, hold=0.98)
    v2 = v1 + 48
    s.line(v2, hum, song.MELODY, 0.36, shift=K)
    for i in range(16):
        b = v2 + 3 * i
        rock(b, song.CHORDS[i], song.BASS[i] + K + 12, 0.34 * swell[i % 4], figure(i + 2))
        s.note(b, 3, low, song.BASS[i] + K, 0.13, hold=1.0)
        s.chords(b, reeds, [up(song.CHORDS[i], K + 12)], 3, 0.10)
    s.line(v2 + 9, box, "C6/1 D6/2", 0.22)
    s.line(v2 + 21, box, "A5/1 G5/2", 0.2)
    s.line(v2 + 33, box, "F#6/1 E6/2", 0.2)
    s.line(v2 + 45, box, "G5/3", 0.22)
    # Two bars of G major, warm, and back to the minor of the song.
    e = v2 + 48
    rock(e, chord("A2 D3 F3"), pitch("G3"), 0.32)
    for k, p in enumerate(("G3", "D4", "G4", "B4", "D5", "G5")):
        s.note(e + 3 + 0.5 * k, 3 - 0.5 * k, harp, pitch(p), 0.32, hold=1.0)
    s.note(e, 6, low, pitch("G2"), 0.13, hold=1.0)
    s.chords(e, hum, [chord("G3 B3 D4")], 6, 0.14)
    return s.piece("hearth", e + 6, again=v1, level=0.67, key=K, room=CHAMBER)


# ---- The machines (bosses 1 and 5) ----------------------------------------------------


def machines():
    """The train and the Foreman: E Phrygian in 7/8, grouped 2+2+3, iron and
    steam and brass. The song's head comes back in trombones, bent into the
    mode of the machines: E G B A C B A."""
    s = Score(300, seed=4)
    trom, horns, short, low, high = I.trombones(), I.horns(), I.short_strings(), I.low_strings(), I.high_strings()
    big, stone, clank, anvil, chuff, drums = I.big_drum(), I.stone(), I.clank(), I.anvil(), I.chuff(), I.timpani()
    bars = (["E"] * 4 + ["E", "E", "E", "E", "F", "F", "E", "E"] + ["F", "F", "G", "G", "D", "D", "E", "E"]
            + ["E", "E", "C", "C", "D", "D", "E", "E"] + ["E", "E", "E", "E", "F", "F", "E", "E"] + ["G", "F", "E", "E"])
    roots = {"E": "E2", "F": "F2", "G": "G2", "D": "D2", "C": "C2"}
    for i, bar in enumerate(bars):
        b = 7 * i
        r = pitch(roots[bar])
        quiet = 24 <= i < 32
        # Layer 0: the engine.
        for k, (at, p) in enumerate(((0, r), (1, r), (2, r + 12), (3, r), (4, r), (5, r + 7), (6, r + 12))):
            if quiet and at not in (0, 4):
                continue
            s.note(b + at, 1, short, p, 0.55 if at in (0, 2, 4) else 0.38, 0, hold=0.55)
        for at in (0, 2, 4):
            s.note(b + at, 1, chuff, 60, 0.5 if at == 0 else 0.38, 0)
        if i >= 4 and not quiet:
            s.note(b, 1, big, 60, 0.75, 0)
            s.note(b + 4, 1, big, 60, 0.55, 0)
            s.note(b + 2, 1, stone, 60, 0.5, 0)
            s.note(b + 6, 1, stone, 60, 0.35, 0)
        # Layer 2: iron on iron.
        if i >= 4:
            if i % 2 == 0:
                s.note(b + 4, 3, anvil, pitch("E6") + (0 if bar == "E" else 1), 0.45, 2)
            s.note(b + 6, 1, clank, 60, 0.4, 2)
            if i % 4 == 0:
                s.note(b, 7, drums, r + 12 if r + 12 <= 50 else r, 0.55, 2)
        if quiet:
            s.note(b, 7, low, r + 12, 0.4, 0, hold=1.0)
            s.note(b, 7, drums, 40 if bar == "E" else r + 12, 0.35 + 0.05 * (i - 24), 2)
        # Layer 3: violins sawing high, when it gets serious.
        if i >= 12:
            top = r + 36 if r + 36 < 80 else r + 24
            for at in range(7):
                s.note(b + at, 1, high, top + (7 if at in (2, 3) else 0), 0.22, 3, hold=0.8)
    # The whistle, at the beginning and before the return.
    for at in (0, 7 * 38):
        s.chords(at, horns, [chord("E4 F4 B4")], 10, 0.4, 1, hold=0.9)
    # Layer 1: the song's head, bent, in trombones.
    theme = "E3/2 G3/2 B3/3 | A3/2 C4/2 B3/3 | A3/7 | r/7"
    s.line(28, trom, theme, 0.6, 1)
    s.line(56, trom, "E3/2 G3/2 B3/3 | A3/2 C4/2 B3/3 | C4/2 B3/2 A3/3 | G3/7", 0.6, 1)
    s.line(84, trom, "F3/2 A3/2 C4/3 | B3/7 | G3/2 B3/2 D4/3 | C4/7", 0.62, 1)
    s.line(112, trom, "A3/2 C4/2 E4/3 | D4/7 | E4/7 | r/7", 0.62, 1)
    s.line(140, trom, "E3/2 F3/2 E3/3 | D3/7 | C3/7 | D3/7", 0.5, 1)
    s.line(168, horns, "E4/7 | r/7 | F4/7 | r/7 | C4/7 | r/7 | D4/7 | r/7", 0.35, 1)
    s.line(196, trom, theme, 0.65, 1)
    s.line(196, horns, theme, 0.45, 1, shift=12)
    s.line(224, trom, "E3/2 G3/2 B3/3 | A3/2 C4/2 B3/3 | C4/2 B3/2 A3/3 | B3/7", 0.66, 1)
    s.line(224, horns, "E3/2 G3/2 B3/3 | A3/2 C4/2 B3/3 | C4/2 B3/2 A3/3 | B3/7", 0.45, 1, shift=12)
    s.line(252, trom, "G3/2 B3/2 D4/3 | F3/2 A3/2 C4/3 | E3/7 | r/7", 0.6, 1)
    return s.piece("machines", 7 * len(bars), again=28, level=0.8, key=2,
                   layers=((1, 1, 0), (1, 1, 0), (0.85, 1, 0), (0.0, 1.0, 0.45)), room=FOUNDRY)
