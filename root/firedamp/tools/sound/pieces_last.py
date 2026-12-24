"""The rest of the music: the beasts and the sorrows that guard hearths, the
last fight, the dawn, the deep shaft and the prologue (MUSIC_BOSS + 1 ..
MUSIC_PROLOGUE).

A boss's music has the layers of the strata (pieces_first.py), but nothing
in it is sparse: layers 0 and 1 are the fight itself, 2 and 3 come in as the
danger rises, the way they do in the machines. The Stokers' song (song.py)
is in all of them:

  Beasts        F minor, 12/8, a gallop: horns howl its head with the fourth
                note bent up a semitone, F Ab C B.
  Sorrow        D minor, 3/4: the whole song three times over its own bass,
                first inside the organ, in its tenor voice.
  The last fight  D Dorian, 3/4, fast: the tune against its inversion, then
                the other way up, then their heads in a stretto.
  Dawn          The song sung, by Marl and then by three, and its head in D
                major at last; the names go round in a lullaby.
  The deep      D Dorian, 4/4: the head as a riff of eighths, under the heads
                of every stratum in turn.
  The prologue  A slow lament under Marl's first words, a cello with the head.
"""
import instruments as I
import song
import speech
from music import CATHEDRAL, CHAMBER, DAWN_HALL, GALLERY, VAULT, VOID, Score, chord, pitch
from pieces_first import DANGER, DEEP_DANGER, EXPLORE, QUIET, name, scaled, up

# The layers of a boss (as the machines): the fight, its tunes, then more of it.
BOSS = ((1.0, 1.0, 0.0), (1.0, 1.0, 0.0), (0.85, 1.0, 0.0), (0.0, 1.0, 0.45))


def within(p, low, high):
    """p moved by octaves into low .. high."""
    while p > high:
        p -= 12
    while p < low:
        p += 12
    return p


# ---- 11. The beasts (the Mother of Moths, the Weir) ------------------------------------

BEAST_CHORDS = {
    "Fm": ("F5 Ab5 C6", "F2"), "Db": ("F5 Ab5 Db6", "Db2"), "Bbm": ("F5 Bb5 Db6", "Bb2"),
    "C": ("E5 G5 C6", "C2"), "C7": ("E5 Bb5 C6", "C2"), "Gb": ("Gb5 Bb5 Db6", "Gb2"),
    "Ab": ("Ab5 C6 Eb6", "Ab2"), "G7": ("F5 G5 B5", "G2"),
}
BEAST_BARS = ("Fm Fm Fm C "                          # 1-4: they come
              "Fm Db Bbm C Fm Db/C C7 Fm "            # 5-12: the horns howl
              "Db Db Bbm Bbm Gb Gb C C "              # 13-20: the trombones stamp; wings
              "Fm Db Bbm C Fm Db/C C7 Fm "            # 21-28: the howl, in three octaves
              "Fm Fm Gb C "                           # 29-32: it circles
              "Fm Db Ab G7 C Db C7 C").split()        # 33-40: the head, four times as slow
HOWL = ("F3/3> Ab3/3 C4/3 B3/3 | C4/6 Db4/3 C4/3 | Bb3/3> Db4/3 F4/3 E4/3 | F4/9 E4/3 | "
        "Ab4/3> G4/3 F4/3 E4/3 | Db4/6 C4/6 | B3/3 C4/3 Db4/3 E4/3 | F4/12")
STAMP = ("Ab3/6> Gb3/3 F3/3 | Eb3/3 F3/3 Db3/6 | Bb2/3> Db3/3 F3/3 E3/3 | F3/12 | "
         "Gb3/6> F3/3 Eb3/3 | Db3/3 Eb3/3 Gb3/6 | G3/3> Ab3/3 G3/3 F3/3 | E3/6 G3/6")
SLOW_HEAD = "F2/12> | Ab2/12 | C3/12 | B2/12 | C3/12> | Db3/6 C3/6 | Bb2/3 Ab2/3 G2/3 E2/3 | F2/6 E2/6"


def beasts():
    """Things that were never people: a moth as big as a barn, and whatever
    lives behind the weir. F minor in 12/8, a dotted quarter 96 a minute;
    strings and kettle drums gallop under it all. Horns howl the song's head
    with its last note bent up, F Ab C B, which then has to climb back to C;
    trombones stamp a tune of their own over the flat side of the key (D flat,
    G flat); the howl again in three octaves; four bars where it circles;
    then the head four times as slow, in all the brass. The first howl is
    shared: two bars of horns, two of a cello answering. Danger: the big drum,
    stone and iron; then violins that flutter like wings, and low strings."""
    s = Score(288, seed=111)                                  # eighths
    short, drums, low, high = I.short_strings(), I.timpani(), I.low_strings(), I.high_strings()
    horns, trom, big, stone, clank = I.horns(), I.trombones(), I.big_drum(), I.stone(), I.clank()
    cello = I.cello()
    bars = [b.split("/") for b in BEAST_BARS]
    for i, names in enumerate(bars):
        b = 12 * i
        circling = 28 <= i < 31
        for h, cname in enumerate(names):
            half = 12 // len(names)
            at = b + h * half
            voicing, root = chord(BEAST_CHORDS[cname][0]), within(pitch(BEAST_CHORDS[cname][1]), 36, 47)
            fifth = root + 7 if root + 7 <= 50 else root - 5
            # Layer 0: the gallop, long-short in every dotted quarter.
            if i >= 2 and not circling:
                gain = 0.6 if i == 2 else 1.0
                for k in range(half // 3):
                    p = (root, root, fifth, root + 12 if root + 12 <= 50 else root)[(at - b) // 3 + k]
                    s.note(at + 3 * k, 2, short, p, 0.5 * gain * (1.0 if k % 2 == 0 else 0.8), 0, hold=0.55)
                    s.note(at + 3 * k + 2, 1, short, p, 0.32 * gain, 0, hold=0.5)
            # The kettle drums: DUM .. da-da DUM.
            for k, (dt, loud) in enumerate(((0, 0.55), (4, 0.25), (5, 0.32), (6, 0.48), (10, 0.25), (11, 0.32))):
                if dt < h * half or dt >= (h + 1) * half:
                    continue
                if i < 2 and dt not in (0, 6):
                    continue
                if circling and dt != 0:
                    continue
                p = fifth if dt in (4, 5, 10, 11) and i >= 2 else root
                s.note(b + dt, 2 if dt in (0, 6) else 1, drums, p, loud * (0.6 + 0.2 * i if i < 2 else 1.0), 0)
            # Layer 2: the big drum, stone and iron.
            if not circling and i >= 2:
                for dt in (0, 6):
                    if h * half <= dt < (h + 1) * half:
                        s.note(b + dt, 2, big, 60, 0.62 if dt == 0 else 0.45, 2)
                for dt in (3, 9):
                    if h * half <= dt < (h + 1) * half:
                        s.note(b + dt, 2, stone, 60, 0.42, 2)
                if i % 2 == 1 and h == len(names) - 1:
                    s.note(b + 11, 1, clank, 60, 0.4, 2)
            # Layer 3: wings, and low strings.
            s.note(at, half, low, root + 12, 0.30, 3, hold=1.0)
            if not circling and i >= 4:
                top = [p + (12 if p < 70 else 0) for p in voicing]
                for k in range(half):
                    p = (top[2], top[1], top[2], top[0], top[2], top[1])[k % 6]
                    s.note(at + k, 1, high, p, 0.15 if k % 3 else 0.2, 3, hold=0.5)
    # Low strings hold the pedal while they come.
    s.note(0, 36, low, pitch("F2"), 0.26, 0, hold=1.0)
    # The horns' first cry, bent the same way, over C.
    s.line(36, horns, "C3/1.5 Eb3/1.5 G3/1.5 F#3/1.5 G3/6", 0.5, 1)
    # Layer 1: the tunes. The howl the first time: two bars of horns, two of
    # the cello answering, and again (the horns without a rest were heard as a
    # wall).
    howl = HOWL.split("|")
    for k in range(0, 8, 2):
        two = "|".join(howl[k:k + 2])
        if k in (0, 4):
            s.line(48 + 12 * k, horns, two, 0.55, 1)
        else:
            s.line(48 + 12 * k, cello, two, 0.46, 1, hold=0.95)
    s.line(144, trom, STAMP, 0.55, 1)
    for k, c in enumerate(("F3 Ab3", "F3 Ab3", "F3 Bb3", "F3 Bb3", "Gb3 Bb3", "Gb3 Bb3", "E3 G3", "E3 G3")):
        s.chords(144 + 12 * k, horns, [chord(c)], 12, 0.18, 1, hold=0.95)
    # In three octaves; its second half without the trombones, the horns softer.
    s.line(240, horns, "|".join(howl[:4]), 0.55, 1)
    s.line(288, horns, "|".join(howl[4:]), 0.42, 1)
    s.line(240, trom, "|".join(howl[:4]), 0.42, 1, shift=-12)
    s.line(240, high, HOWL, 0.26, 1, shift=12)
    # It circles: the howl far away, the trombones' answer, a bent note.
    s.line(336, horns, "F3/3 Ab3/3 C4/3 B3/3", 0.30, 1)
    s.line(348, trom, "F2/3 Ab2/3 C3/3 B2/3", 0.30, 1)
    s.line(360, horns, "Gb3/6 F3/6 | E3/12", 0.28, 1)
    for k in range(12):
        s.note(372 + k, 1, drums, pitch("C3"), 0.18 + 0.03 * k, 0)
    # The head, slow, in all the brass; the violins above it.
    s.line(384, trom, SLOW_HEAD, 0.6, 1)
    s.line(384, horns, SLOW_HEAD, 0.45, 1, shift=12)
    s.line(384, high, "C5/12 | C5/12 | Eb5/12 | D5/12 | E5/12 | F5/12 | E5/6 G5/6 | E5/12", 0.26, 1, hold=0.98)
    for k in range(12):
        s.note(468 + k, 1, drums, pitch("C3"), 0.25 + 0.03 * k, 0)
    return s.piece("beasts", 12 * len(bars), again=48, level=0.71, key=3, layers=BOSS, room=GALLERY)


# ---- 12. The sorrows (Tam, Who Sat Down; the Choir) ------------------------------------

# A line for the violins over the second time round: a sigh in every bar, a
# note that leans on the chord and falls a step into it.
SIGHS = ("E5/2 D5/1 | G5/2 F5/1 | A5/2 G5/1 | C6/2 B5/1 | A5/2 G5/1 | F5/2 E5/1 | D5/2 C5/1 | D5/3 | "
         "B5/2 A5/1 | E6/2 D6/1 | C6/2 B5/1 | D6/2 C#6/1 | A5/2 F5/1 | G5/2 F5/1 | F5/2 E5/1 | D5/3")


def sorrow():
    """Bosses that were people once: Tam, who sat down in the ice and is
    getting up, and the Choir of the Salt Cathedral. The whole song in D minor,
    3/4 at 80, three times over its own bass, which never stops, like a
    passacaglia. The first time the tune is inside the organ, in its tenor,
    between the pedal and the chords; the second time the voices have it, and
    the violins sigh above them; the third time the horns, with everything.
    Two bars on A lead back. Plucked basses keep the beat throughout. Danger:
    strings and kettle drums on every beat; then the big drum and horns."""
    s = Score(80, seed=121)
    organ, voices, high, low, horns = I.organ(), I.choir(), I.high_strings(), I.low_strings(), I.horns()
    short, drums, big, bass = I.short_strings(), I.timpani(), I.big_drum(), I.bass()
    # Two bars: the pedal alone, and the bass beginning to walk.
    s.note(0, 6, organ, pitch("D2"), 0.2, 0, hold=1.0)
    s.chords(3, organ, [up(song.CHORDS[0], 12)], 3, 0.12, 0)
    for k in range(6):
        s.note(k, 1, bass, pitch("D2") if k % 3 == 0 else pitch("A2"), 0.4 if k % 3 == 0 else 0.28, 0, hold=0.8)
    start = 6
    for time in range(3):
        v = start + 48 * time
        for i in range(16):
            b = v + 3 * i
            root = song.BASS[i]
            # Layer 0: the organ's pedal and chords, the plucked basses.
            s.note(b, 3, organ, root, 0.2, 0, hold=1.0)
            s.chords(b, organ, [up(song.CHORDS[i], 12)[1:] if time == 2 else up(song.CHORDS[i], 12)], 3,
                     0.13 if time < 2 else 0.19, 0, hold=1.0)
            for k in range(3):
                p = root + 12 if k == 0 else within(song.CHORDS[i][k] + 12, 45, 57)
                s.note(b + k, 1, bass, within(p, 33, 52), 0.42 if k == 0 else 0.28, 0, hold=0.8)
            # Layer 2: a strings' pulse on every beat, kettle drums.
            for k in range(3):
                s.note(b + k, 1, short, within(root + 12, 38, 52), 0.42 if k == 0 else 0.28, 2, hold=0.5)
            s.note(b, 2, drums, within(root, 36, 50), 0.45 if i % 4 == 0 else 0.3, 2)
            # Layer 3: the big drum and horns (the organ's pedal is the low strings' part).
            s.note(b, 1, big, 60, 0.5 if i % 2 == 0 else 0.36, 3)
            if time < 2:
                s.chords(b, horns, [[p for p in up(song.CHORDS[i], 12) if p <= 67][-2:]], 3, 0.16, 3, hold=0.98)
        if time == 0:
            # Inside the organ: the tune in its tenor, a little louder than the rest.
            s.line(v, organ, song.MELODY, 0.32, 0, hold=0.98, shift=-12)
        elif time == 1:
            s.line(v, voices, song.MELODY, 0.34, 1, hold=0.98)
            s.line(v, high, SIGHS, 0.24, 1, hold=0.95)
        else:
            s.line(v, horns, song.MELODY, 0.5, 1, hold=0.96, shift=-12)
            s.line(v, high, song.MELODY, 0.26, 1, hold=0.96, shift=12)
            for i in range(16):
                s.chords(v + 3 * i, voices, [up(song.CHORDS[i][1:], 12)], 3, 0.2, 1, hold=1.0)
                if i % 4 == 0:
                    s.note(v + 3 * i, 2, drums, within(song.BASS[i], 36, 50), 0.4, 0)
    # Two bars on A, and round again.
    e = start + 144
    s.note(e, 6, organ, pitch("A1"), 0.22, 0, hold=1.0)
    s.chords(e, organ, [chord("C#4 E4 A4")], 6, 0.16, 0, hold=1.0)
    s.line(e, horns, "A3/3 | C#4/2 E4/1", 0.4, 1)
    for k in range(6):
        s.note(e + k, 1, bass, pitch("A2") if k % 3 == 0 else pitch("E2"), 0.42 if k % 3 == 0 else 0.28, 0, hold=0.8)
        s.note(e + k, 1, short, pitch("A2"), 0.3 + 0.04 * k, 2, hold=0.5)
        s.note(e + k, 1, drums, pitch("A2"), 0.2 + 0.05 * k, 0)
    s.note(e, 6, low, pitch("A2"), 0.3, 3, hold=1.0)
    return s.piece("sorrow", e + 6, again=start, level=0.64, key=0, layers=BOSS, room=CATHEDRAL)


# ---- 13. The last fight (Its Own Shape) -------------------------------------------------

# The tune and its inversion sound together; these are the chords that both
# lie in, bar by bar, and the bass under them.
MIRROR = [(chord(c), pitch(b)) for c, b in (
    ("F3 A3 B3 D4", "D2"), ("E3 G3 A3 C4", "C2"), ("F3 A3 B3 D4", "G1"), ("E3 G3 A3 D4", "A1"),
    ("A3 C4 E4", "F2"), ("E3 G3 C4", "E2"), ("E3 A3 C4", "A1"), ("D3 F3 A3", "D2"),
    ("E3 G3 B3", "C2"), ("F3 A3 C4", "D2"), ("F3 B3 D4", "G1"), ("E3 G3 C#4", "A1"),
    ("F3 A3 B3 D4", "D2"), ("E3 G3 A3 C4", "C2"), ("F3 B3 D4", "G1"), ("D3 F3 A3", "D2"),
)]
DORIAN = (0, 2, 3, 5, 7, 9, 10)      # D Dorian, in semitones above D
HEAD = ((0, 2), (2, 1), (4, 2), (3, 1))        # the song's head as (steps of the mode from its first note, beats)
TURNED = ((0, 2), (-2, 1), (-4, 2), (-3, 1))   # and upside down


def step(p, k):
    """The note k steps of D Dorian away from p, which is in it."""
    n = 7 * ((p - 2) // 12) + DORIAN.index((p - 2) % 12) + k
    return 2 + 12 * (n // 7) + DORIAN[n % 7]


def shape(head, first):
    """A head as a line that begins on the note `first` (a name such as
    "E4") and keeps to the mode: on D it is D F A G, on F it is F A C B."""
    p = pitch(first)
    return " ".join("%s/%g" % (name(step(p, k)), beats) for k, beats in head)


def last_fight():
    """The Damp has taken Wick's shape, and the song turns upside down to meet
    itself. D Dorian, 3/4 at 132. The heads first, one above, its mirror below;
    then the whole tune in horns against its inversion in trombones, over a
    bass that both of them lie on; then the other way up, the inversion in the
    violins and the tune in the cellos; then their heads in a stretto, each
    answered a bar later, climbing a step every two bars; at the top both at
    once, and the tune against its mirror once more. Strings drive in eighths
    and kettle drums mark the bars. Danger: the big drum, stone and iron; then
    low strings, bowed metal that swells like cold, violins held high."""
    s = Score(132, seed=131)
    short, drums, bass, low, cello = I.short_strings(), I.timpani(), I.bass(), I.low_strings(), I.cello()
    horns, trom, high, metal = I.horns(), I.trombones(), I.high_strings(), I.bowed_metal()
    big, stone, clank = I.big_drum(), I.stone(), I.clank()
    plan = [(MIRROR[0][0], pitch("D2"))] * 8 + MIRROR + MIRROR
    for t in "DDEEFFGGAADA":
        root = pitch(t + "3")
        plan.append(([root, step(root, 2), step(root, 4)], within(root - 12, 33, 45)))
    plan += [(MIRROR[i][0], MIRROR[i][1]) for i in (0, 1, 2, 3, 12, 13, 14, 15)]
    plan += [(chord("D3 F3 A3"), pitch("D2")), (chord("F3 B3 D4"), pitch("G1")),
             (chord("E3 G3 B3"), pitch("E2")), (chord("E3 G3 A3 D4"), pitch("A1"))]
    for i, (voicing, root) in enumerate(plan):
        b = 3 * i
        r = within(root + 12, 40, 52)
        # Layer 0: strings in eighths, a kettle drum on the bar, a plucked bass.
        for k, accent in enumerate((1.0, 0.45, 0.6, 0.9, 0.5, 0.7)):
            p = r + 12 if k == 3 else r
            s.note(b + 0.5 * k, 0.5, short, p, 0.42 * accent, 0, hold=0.55)
        s.note(b, 2, drums, within(root, 36, 50), 0.5 if i % 4 == 0 else 0.36, 0)
        s.note(b, 2, bass, within(root, 33, 47), 0.45, 0, hold=0.9)
        # Layer 2: the big drum, stone, iron.
        s.note(b, 1, big, 60, 0.6, 2)
        s.note(b + 1, 1, stone, 60, 0.36, 2)
        s.note(b + 2, 1, stone, 60, 0.42, 2)
        if i % 2 == 1:
            s.note(b + 2.5, 0.5, clank, 60, 0.36, 2)
        # Layer 3: low strings, cold metal, trembling violins.
        s.note(b, 3, low, within(root + 12, 36, 50), 0.3, 3, hold=1.0)
        if i % 4 == 0:
            s.note(b, 12, metal, voicing[-1] + 12, 0.16, 3, hold=1.0, detune=-10)
        if i % 2 == 0:
            s.note(b, 6, high, voicing[-1] + 24, 0.16, 3, hold=1.0)
    # Bars 1-8: the heads, one above and its mirror below.
    s.line(0, high, shape(HEAD, "D5"), 0.3, 1)
    s.line(6, cello, shape(TURNED, "D3"), 0.45, 1)
    s.line(12, horns, shape(HEAD, "D4"), 0.45, 1)
    s.line(18, trom, shape(TURNED, "D3"), 0.5, 1)
    for k in range(6):
        s.note(21 + 0.5 * k, 0.5, drums, pitch("A2"), 0.2 + 0.06 * k, 0)
    # Bars 9-24: the tune against its inversion.
    s.line(24, horns, song.MELODY, 0.52, 1)
    s.line(24, trom, song.INVERSION, 0.52, 1, shift=-12)
    # Bars 25-40: the other way up.
    s.line(72, high, song.INVERSION, 0.34, 1, shift=12)
    s.line(72, cello, song.MELODY, 0.55, 1, shift=-12)
    s.line(72, low, song.MELODY, 0.22, 1, shift=-12)
    # Bars 41-50: the stretto, a step higher every two bars.
    who = ((horns, 4, 0.5), (trom, 3, 0.5), (high, 5, 0.32), (cello, 3, 0.5), (horns, 4, 0.5),
           (trom, 3, 0.5), (high, 5, 0.32), (cello, 3, 0.5))
    for k, t in enumerate("DDEEFFGG"):
        ins, octave, loud = who[k]
        s.line(120 + 3 * k, ins, shape(HEAD if k % 2 == 0 else TURNED, "%s%d" % (t, octave)), loud, 1)
    s.line(144, horns, shape(HEAD, "A3"), 0.55, 1)
    s.line(144, high, shape(HEAD, "A4"), 0.3, 1)
    s.line(144, trom, shape(TURNED, "A3"), 0.55, 1)
    s.line(144, low, shape(TURNED, "A2"), 0.25, 1)
    # Bars 51-52: both heads at once, as far apart as they will go.
    s.line(150, horns, shape(HEAD, "D4"), 0.58, 1)
    s.line(150, high, shape(HEAD, "D5"), 0.34, 1)
    s.line(150, trom, shape(TURNED, "D3"), 0.58, 1)
    s.line(150, low, shape(TURNED, "D2"), 0.28, 1)
    # Bars 53-60: the first and last phrases, tune against mirror; 61-64 the heads, slow.
    tune = song.PHRASES[0] + " | " + song.PHRASES[3]
    turned = " | ".join(song.INVERSION.split(" | ")[0:4] + song.INVERSION.split(" | ")[12:16])
    s.line(156, horns, tune, 0.55, 1)
    s.line(156, high, tune, 0.3, 1, shift=12)
    s.line(156, trom, turned, 0.55, 1, shift=-12)
    s.line(156, cello, turned, 0.4, 1, shift=-12)
    s.line(180, horns, "D4/3 | F4/3 | A4/3 | G4/3", 0.55, 1, hold=0.98)
    s.line(180, high, "D5/3 | F5/3 | A5/3 | G5/3", 0.32, 1, hold=0.98)
    s.line(180, trom, "D3/3 | B2/3 | G2/3 | A2/3", 0.58, 1, hold=0.98)
    for k in range(6):
        s.note(189 + 0.5 * k, 0.5, drums, pitch("A2"), 0.25 + 0.06 * k, 0)
    return s.piece("its own shape", 3 * len(plan), again=24, level=0.6, key=0, layers=BOSS, room=VAULT)


# ---- 14. Dawn ---------------------------------------------------------------------------

# A line for the violins above the three singers.
DESCANT = ("A5/3 | C6/3 | B5/3 | G5/2 A5/1 | G5/3 | A5/3 | E5/3 | F5/3 | "
           "E5/3 | F5/2 G5/1 | B5/3 | C#6/3 | D6/3 | C6/3 | F5/2 E5/1 | A5/3")
# The song in D major, at the end, and the chords and bass it has there.
MAJOR = song.MELODY.replace("F", "F#").replace("C", "C#")
MAJOR_CHORDS = [chord(c) for c in (
    "A2 D3 F#3", "A2 C#3 F#3", "B2 D3 G3", "B2 E3 G3", "B2 E3 G3", "C#3 E3 G3", "C#3 E3 A3", "A2 D3 F#3",
    "A2 C#3 F#3", "B2 D3 F#3", "B2 D3 G3", "C#3 E3 A3", "A2 D3 F#3", "A2 C#3 F#3", "B2 D3 G3", "A2 D3 F#3",
)]
MAJOR_BASS = [pitch(n) for n in (
    "D2", "F#2", "G2", "E2", "E2", "A1", "A1", "D2", "F#2", "B1", "G1", "A1", "D2", "F#2", "G2", "D2",
)]


def dawn():
    """The end: the Damp is warm, and Marl's first voice says good morning.
    3/4 at 72 (song.DAWN_BPM). A pedal and a music box while the pictures
    come; then Marl sings the first verse to a harp and reeds; the horns call;
    the second verse in three voices, the tune in the middle, with the whole
    orchestra and violins above; then the head in D major, D F# A G, which no
    piece has had until now, in violins and horns over voices. The names
    go by to the tune in D major on a music box and a harp, round and round.
    The bars are: 1-8 the pictures, 9-24 the first verse, 25-28 the horns,
    29-44 the second verse, 45-52 D major, 53-68 the names (and again)."""
    s = Score(song.DAWN_BPM, seed=141)
    box, harp, reeds, low, high = I.celesta(), I.harp(), I.harmonium(), I.low_strings(), I.high_strings()
    bass, horns, voices, drums, cello, iron, hum = I.bass(), I.horns(), I.choir(), I.timpani(), I.cello(), I.iron(), I.hum()

    def rock(beat, voicing, root, loud, layer=0):
        """A bar of the harp: down to the bass and up through the chord."""
        c = up(voicing, 12)
        for k, p in enumerate((root, c[0], c[1], c[2], c[1], c[0])):
            s.note(beat + 0.5 * k, 0.5 if k < 5 else 1.0, harp, p, loud * (1.0 if k == 0 else 0.72), layer, hold=2.0)

    # Bars 1-8: while the pictures come. A pedal, a harp, the music box; reeds.
    s.note(0, 24, low, pitch("D2"), 0.16, 0, hold=1.0)
    intro = [("A2 D3 F3", "D3"), ("A2 D3 F3", "D3"), ("Bb2 D3 F3", "D3"), ("C3 E3 G3", "D3"),
             ("A2 D3 F3", "D3"), ("A2 C3 F3", "F2"), ("B2 D3 G3", "G2"), ("C#3 E3 A3", "A2")]
    for i, (c, r) in enumerate(intro):
        rock(3 * i, chord(c), pitch(r), 0.3)
        if i >= 4:
            s.chords(3 * i, reeds, [up(chord(c), 12)], 3, 0.1)
    s.line(0, box, "D5/2 F5/1 | A5/2 G5/1 | F5/2 E5/1 | D5/3", 0.26)
    s.chords(18, horns, [chord("A3 E4")], 6, 0.14, hold=0.97)
    # Bars 9-24: the first verse, Marl alone.
    plan = song.sung_plan()
    lead = speech.SING_LEAD / (60000.0 / song.DAWN_BPM)
    for n, (text, throat, words, beat, length) in enumerate(plan):
        # Marl alone about 6 dB over the harp and reeds; the three together a
        # little louder, the tune in front of the other two. (8 dB over them,
        # in a drier hall, was heard as pasted on top of the music.)
        loud = (0.28 if beat < 84 else 0.25) if throat == 1 else 0.18
        s.sing(beat - lead, throat, n, loud)
    v1 = song.DAWN_VERSES[0]
    for i in range(16):
        b = v1 + 3 * i
        rock(b, song.CHORDS[i], song.BASS[i] + 12, 0.3)
        s.chords(b, reeds, [song.CHORDS[i]], 3, 0.08)
        s.note(b, 3, bass, song.BASS[i] + 12, 0.36, hold=0.9)
    s.line(v1 + 10, box, "A5/1 | D6/2 C6/1", 0.18)
    s.line(v1 + 22, box, "F5/1 E5/1 D5/1", 0.16)
    s.line(v1 + 34, box, "E5/1 | C#6/3", 0.16)
    # Bars 25-28: the horns call; the strings take a breath.
    c = v1 + 48
    s.line(c, horns, "D4/2 F4/1 | A4/3 | G4/2 E4/1 | A4/3", 0.5)
    for k, (v, r) in enumerate((("D3 F3 A3", "D2"), ("C3 F3 A3", "F2"), ("C3 E3 G3", "C2"), ("C#3 E3 A3", "A1"))):
        s.chords(c + 3 * k, reeds, [up(chord(v), 12)], 3, 0.14)
        s.note(c + 3 * k, 3, low, pitch(r) + 12, 0.24, hold=1.0)
        s.note(c + 3 * k, 3, bass, pitch(r) + 12, 0.36, hold=0.9)
    s.note(c + 9, 3, drums, pitch("A2"), 0.4)
    # Bars 29-44: the second verse, in three voices, and the orchestra.
    v2 = song.DAWN_VERSES[1]
    s.line(v2, high, DESCANT, 0.2, hold=0.97)
    for i in range(16):
        b = v2 + 3 * i
        rock(b, song.CHORDS[i], song.BASS[i] + 12, 0.26)
        s.note(b, 3, low, song.BASS[i] + 12, 0.24, hold=0.98)
        s.note(b, 3, bass, song.BASS[i], 0.36, hold=0.9)
        s.chords(b, horns, [[p for p in up(song.CHORDS[i], 12) if p >= 52][:2]], 3, 0.12, hold=0.97)
        if i % 8 == 0:
            s.note(b, 3, drums, song.BASS[i] + 12, 0.36)
    # Bars 45-52: D major at last.
    m = v2 + 48
    coda = [("A3 D4 F#4", "D2"), ("A3 C#4 F#4", "F#2"), ("B3 D4 G4", "G2"), ("A3 C#4 E4", "A1"),
            ("B3 D4 F#4", "B1"), ("B3 D4 G4", "G1"), ("A3 C#4 G4", "A1"), ("A3 D4 F#4", "D2")]
    tune = "D4/2 F#4/1 | A4/2 G4/1 | B4/2 A4/1 | G4/2 A4/1 | D5/2 C#5/1 | B4/2 A4/1 | G4/2 E4/1 | D4/3"
    s.line(m, horns, tune, 0.7, hold=0.96, shift=-12)
    s.line(m, high, tune, 0.42, hold=0.96)
    s.line(m, high, tune, 0.28, hold=0.96, shift=12)
    for i, (v, r) in enumerate(coda):
        b = m + 3 * i
        s.chords(b, voices, [up(chord(v), 12)[:3]], 3, 0.24, hold=1.0)
        s.note(b, 3, low, pitch(r) + 12, 0.42, hold=1.0)
        s.note(b, 3, bass, pitch(r), 0.55, hold=0.9)
        if 0 < i < 7:
            rock(b, up(chord(v), -12), pitch(r) + 12, 0.36)
    for at in (m, m + 21):
        s.note(at, 3, drums, pitch("D3") if at == m else pitch("A2"), 0.55)
        for k, p in enumerate(("D4", "A4", "D5", "F#5", "A5")):
            s.note(at + 0.3 * k, 3 - 0.3 * k, harp, pitch(p), 0.34, hold=1.0)
    s.note(m, 6, iron, pitch("D5"), 0.4)
    # Bars 53-68: the names, round and round: the tune in D major on the music
    # box over a harp, the cello under it the second half, voices humming.
    n = m + 24
    s.line(n, box, MAJOR, 0.3, shift=12)
    s.line(n + 24, cello, " | ".join(MAJOR.split(" | ")[8:]), 0.3, hold=0.98, shift=-12)
    for i in range(16):
        b = n + 3 * i
        rock(b, MAJOR_CHORDS[i], MAJOR_BASS[i] + 12, 0.28)
        if i % 2 == 0:
            s.chords(b, hum, [up(MAJOR_CHORDS[i][1:], 12)], 6 if i < 15 else 3, 0.12, hold=0.98)
        s.note(b, 3, low, MAJOR_BASS[i] + 12, 0.16, hold=1.0)
    return s.piece("dawn", n + 48, again=n, level=0.6, key=0, room=DAWN_HALL)


# ---- 15. The deep shaft ----------------------------------------------------------------

DEEP_CHORDS = {"Dm": ("D3 F3 A3", "D2"), "C": ("C3 E3 G3", "C2"), "F": ("C3 F3 A3", "F2"),
               "G": ("D3 G3 B3", "G2"), "Am": ("C3 E3 A3", "A1"), "A": ("C#3 E3 A3", "A1")}
DEEP_BARS = "Dm Dm C C F F G G Dm Dm C C Am Am A A".split()


def third_fourth(voicing, root):
    """The third of a chord above its root, and the fourth that D Dorian has
    above it (on F that is B, not B flat)."""
    tones = {p % 12 for p in voicing}
    third = 4 if (root + 4) % 12 in tones else 3
    fourth = 5 if (root + 5 - 2) % 12 in DORIAN else 6
    return third, fourth


def riff(s, beat, ins, voicing, root, loud, layer, turn="eighths"):
    """A bar of the head as a riff in eighths: the root, its octave, the
    third, the root, the fifth, the octave, the fourth, the third. Turned
    "quarters", its second half is the fifth and the octave in quarters; turned
    "break", it stops at the half bar."""
    r = within(root, 38, 49)
    third, fourth = third_fourth(voicing, root)
    notes = (r, r + 12, r + third, r, r + 7, r + 12, r + fourth, r + third)
    for k, p in enumerate(notes[:4]):
        s.note(beat + 0.5 * k, 0.5, ins, p, loud * (1.0 if k in (0, 3) else 0.72), layer, hold=0.7)
    if turn == "eighths":
        for k, p in enumerate(notes[4:]):
            s.note(beat + 2 + 0.5 * k, 0.5, ins, p, loud * (1.0 if k == 2 else 0.72), layer, hold=0.7)
    elif turn == "quarters":
        s.note(beat + 2, 1, ins, r + 7, loud * 0.95, layer, hold=0.8)
        s.note(beat + 3, 1, ins, r + 12, loud * 0.9, layer, hold=0.8)


def deep():
    """The deep shaft, where the floors are never the same: D Dorian, 4/4 at
    138, the song's head turned into a riff of eighths in a plucked bass that
    never stops. Sixteen bars of chords go round four times, and over them the
    heads of the strata come back one after the other: the iron of the
    Cinder Galleries, the glass of Rootwell, the bowed metal of the Cistern,
    the frozen bells of the Rime Vaults, the horns of the Foundry, the violins
    of the Cathedral, and the Damp's music box, wrong as ever; then the head
    itself, in eighths, high in the violins. The flute of the Cinder answers
    the iron. Every fourth bar the riff ends in quarters, and every eighth it
    stops at the half bar, and so do the drums but for one blow; it swells
    and ebbs over four bars and grows through each round. Danger: the
    big drum, stone and short strings; then low strings, kettle drums and
    horns. (A riff that never changed was heard as tedious, and the bars after
    the iron's head as a hole.)"""
    s = Score(138, seed=151)
    bass, iron, glass, metal, bells = I.bass(), I.iron(), I.glass(), I.bowed_metal(), I.frost_bells()
    horns, high, organ, box, flute = I.horns(), I.high_strings(), I.organ(), I.celesta(), I.flute()
    short, low, drums, big, stone, clank = I.short_strings(), I.low_strings(), I.timpani(), I.big_drum(), I.stone(), I.clank()
    for time in range(4):
        for i, cname in enumerate(DEEP_BARS):
            bar = 16 * time + i
            b = 4 * bar
            voicing, root = chord(DEEP_CHORDS[cname][0]), pitch(DEEP_CHORDS[cname][1])
            # Layer 0: the riff, softer at first; it swells and ebbs over
            # every four bars and grows a little through each round of the
            # chords (all at one loudness it was heard as a metronome).
            turn = "break" if bar % 8 == 7 else "quarters" if bar % 4 == 3 else "eighths"
            swell = (0.88, 1.0, 1.1, 0.94)[bar % 4] * (0.94 + 0.12 * i / 15)
            riff(s, b, bass, voicing, root, (0.4 if bar >= 4 else 0.24 + 0.04 * bar) * swell, 0, turn)
            # Layer 2: big drum, stone, short strings; where the riff breaks
            # off, they do too, but for one blow on the last beat.
            s.note(b, 1, big, 60, 0.68, 2)
            s.note(b + 1, 1, stone, 60, 0.45, 2)
            if turn == "break":
                s.note(b + 3, 1, big, 60, 0.6, 2)
            else:
                s.note(b + 2.5, 1, big, 60, 0.45, 2)
                s.note(b + 3, 1, stone, 60, 0.52, 2)
                if i % 2 == 1:
                    s.note(b + 3.5, 0.5, clank, 60, 0.42, 2)
            for k in range(2 if turn == "break" else 4):
                s.note(b + k, 1, short, within(voicing[k % 3] + 12, 50, 62), 0.38, 2, hold=0.4)
            # Layer 3: low strings, kettle drums, horns on the changes.
            s.note(b, 4, low, within(root + 12, 36, 50), 0.35, 3, hold=1.0)
            if i % 2 == 0:
                s.note(b, 2, drums, within(root, 36, 50), 0.52, 3)
                s.chords(b, horns, [[p + 12 for p in voicing[1:]]], 8, 0.18, 3, hold=0.9)
    # Layer 1: the heads of the strata, fitted to the chords.
    s.line(16, iron, "A4/3 C5/1 | F5/3 E5/1 | D5/2 B4/2 | G4/4", 0.34, 1)                 # the Cinder Galleries
    s.line(32, flute, "r/1 D5/2 C5/1 | E5/3 D5/1 | C5/2 A4/2 | B4/4", 0.38, 1, hold=0.96)  # and its flute
    s.line(48, glass, "E5/1.5 G5/1 C6/1.5 | A5/4 | C#6/1.5 B5/1 A5/1.5 | E5/2 G5/1 A5/1", 0.26, 1)   # Rootwell
    s.line(64, metal, "D4/4 F4/4 | G4/8 | A4/4 C5/4 | B4/8", 0.24, 1)                     # the Cistern
    s.line(96, bells, "D5/2 A5/1 F5/3 r/2 | C5/2 G5/1 E5/3 r/2 | A4/2 E5/1 C6/3 r/2 | E5/2 A5/1 C#6/3 r/2", 0.3, 1)
    s.line(128, horns, "D4/2 F4/2 A4/4 | G4/8 | F4/2 A4/2 C5/4 | B4/8", 0.4, 1)          # the Foundry
    s.line(160, high, "D5/4 F5/2 A5/2 | G5/8 | E5/4 G5/2 C6/2 | C#6/8", 0.24, 1, hold=0.98)  # the Cathedral
    s.chords(160, organ, [chord("A3 D4 F4")] * 2 + [chord("G3 C4 E4")] * 2 + [chord("A3 C4 E4")] * 2
             + [chord("A3 C#4 E4")] * 2, 4, 0.1, 1, hold=1.0)
    s.line(192, box, "D5/1 F5/1 A5/1.25 G5/2.75 r/2 | C5/1 E5/1.4 G5/1.6 r/4", 0.26, 1)   # the Damp
    s.note(204, 4, box, pitch("F5"), 0.16, 1, detune=-12)
    # The head itself, in eighths, high in the violins.
    for bar in range(52, 64):
        cname = DEEP_BARS[bar % 16]
        voicing, root = chord(DEEP_CHORDS[cname][0]), pitch(DEEP_CHORDS[cname][1])
        top = within(root + 12, 62, 73)
        third, fourth = third_fourth(voicing, root)
        head = (top, top + third, top + 7, top + fourth)
        for k in range(8):
            s.note(4 * bar + 0.5 * k, 0.5, high, head[k % 4], 0.2 if k % 4 == 0 else 0.15, 1, hold=0.7)
    return s.piece("the deep shaft", 4 * 64, again=0, level=0.6, key=0,
                   layers=(EXPLORE, QUIET, DANGER, DEEP_DANGER), room=GALLERY)


# ---- 16. The prologue ---------------------------------------------------------------------

PROLOGUE = [(chord(c), pitch(b)) for c, b in (
    ("A3 D4 F4", "D2"), ("A3 D4 F4", "D2"), ("A3 D4 E4", "C2"), ("A3 C4 F4", "C2"),
    ("Bb3 D4 F4", "Bb1"), ("Bb3 D4 G4", "Bb1"), ("A3 D4 E4", "A1"), ("A3 C#4 E4", "A1"),
    ("A3 D4 F4", "D2"), ("A3 D4 G4", "D2"), ("A3 C4 F4", "F2"), ("G3 C4 E4", "C2"),
    ("Bb3 D4 F4", "Bb1"), ("Bb3 D4 G4", "G1"), ("A3 D4 E4", "A1"), ("A3 C#4 E4", "A1"),
    ("A3 D4 F4", "D2"), ("Bb3 D4 F4", "Bb1"), ("A3 D4 F4", "D2"), ("A3 C4 F4", "F2"),
    ("G3 C4 E4", "C2"), ("A3 D4 F4", "D2"), ("A3 D4 E4", "A1"), ("A3 C#4 E4", "A1"),
)]


def prologue():
    """Under Marl's first words: a lament, slow and low, so that they can be
    heard. D minor, 3/4 at 60. Reeds hold the chords over a bass that falls
    D C B flat A, twice; a bell of iron says the hour each time round; a cello
    has the head of the song, then an answer to it, and the third time round,
    over the song's own chords, its last phrase whole. The reeds come in
    softly and move as voices: a note the next chord keeps is held, not
    struck again, and where a chord would stand for two bars one of its
    voices leans on a neighbour (a fourth over A, a sixth over C). (Struck
    again on every chord, and still for six seconds at a time, they were heard
    as blocks, frozen, and as an abrupt entry at three seconds.) Where the
    cello rests, violins far away have the song's last phrase, then an answer
    to the cello."""
    s = Score(60, seed=161)
    reeds, low, iron, cello = I.harmonium(), I.low_strings(), I.iron(), I.cello()
    for i, (voicing, root) in enumerate(PROLOGUE):
        b = 3 * i
        s.note(b, 3, low, root, 0.2, 0, hold=1.0)
        if i % 8 == 0:
            s.note(b, 6, iron, root + 24, 0.26, 0)
    # The reeds from bar 2, voice by voice: (pitch, first bar, bars) runs.
    for v in range(3):
        runs = []
        for i in range(1, len(PROLOGUE)):
            p = PROLOGUE[i][0][v]
            if runs and runs[-1][0] == p:
                runs[-1][2] += 1
            else:
                runs.append([p, i, 1])
        for p, i, bars in runs:
            loud = (0.07, 0.10)[i - 1] if i < 3 else 0.14 if i % 8 == 0 else 0.12
            s.note(3 * i, 3 * bars, reeds, p, loud, 0, hold=1.0, loose=0.004)
    # Where the cello rests, violins far away sing above the reeds (without
    # them the reeds alone were heard as frozen chords, with no tune).
    violins = I.high_strings()
    s.line(3, violins, "D5/2 F5/1 | A5/2 G5/1 | F5/2 E5/1 | D5/3", 0.17, 0, hold=0.97)
    s.line(24, violins, "A5/3 | G5/3 | F5/2 A5/1 | G5/2 E5/1", 0.16, 0, hold=0.97)
    s.line(48, violins, "F5/2 E5/1 | D5/3", 0.15, 0, hold=0.97)
    s.line(12, cello, "D3/2 F3/1 | A3/2 G3/1 | E3/3 | C#3/3", 0.34, 0, hold=0.98)
    s.line(36, cello, "F3/2 D3/1 | Bb2/2 D3/1 | C#3/3 | E3/3", 0.32, 0, hold=0.98)
    s.line(54, cello, "D3/2 F3/1 | A3/2 G3/1 | F3/2 E3/1 | D3/3 | C#3/3 | A2/3", 0.34, 0, hold=0.98)
    return s.piece("prologue", 3 * len(PROLOGUE), again=0, level=0.6, key=0, room=CHAMBER)
