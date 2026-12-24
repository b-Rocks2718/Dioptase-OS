"""The music of strata 2 to 7 (MUSIC_STRATUM + 1 .. + 6).

Every one loops after 110 to 125 s and is built like the Cinder Galleries
(pieces_first.py): layers 0 and 1 are what is heard while exploring, sparse,
with bars of silence in them; layers 2 and 3 come in with danger, a pulse and
then the weight; all four keep to one chord a bar, so that danger can come and
go at any bar. Each stratum has its own key, metre and room, and the head of
the Stokers' song (song.py: up a minor third, up a third, down a step) in a
shape of its own:

  Rootwell          E Dorian, 6/8: in glass, lilting.
  Drowned Cistern   F minor, 4/4, slow: in bowed metal, four times as long.
  Rime Vaults       B minor, 5/4: in violins, its steps torn into wide leaps.
  Slag Foundry      G Phrygian, 9/8 as 2+2+2+3: in horns, whose bar it fills.
  Salt Cathedral    F Lydian, 3/2: in violins, its minor third made major.
  The Damp          D, almost nothing: a music box that gets it wrong.
"""
import numpy as np

import instruments as I
import song
from music import CATHEDRAL, CISTERN, GALLERY, VAULT, FOUNDRY, VOID, Score, chord, pitch
from pieces_first import DANGER, DEEP_DANGER, EXPLORE, QUIET, scaled


def bar_chords(table, bars):
    """The voicing and the bass of every bar, from a table of chord names."""
    return [(chord(table[b][0]), pitch(table[b][1])) for b in bars]


# ---- 2. Rootwell -------------------------------------------------------------------

ROOT_CHORDS = {
    "Em": ("E3 G3 B3", "E2"), "A": ("E3 A3 C#4", "A1"), "C": ("E3 G3 C4", "C2"), "D": ("D3 F#3 A3", "D2"),
    "G": ("D3 G3 B3", "G1"), "Bm": ("D3 F#3 B3", "B1"), "Am": ("E3 A3 C4", "A1"), "B": ("D#3 F#3 B3", "B1"),
}
ROOT_BARS = ("Em Em A Em C D Em Em "
             "G D C Em G D A A "
             "Em Em A Em C D Bm Em "
             "C C G G Am Am B B "
             "Em D C D Em D C B "
             "Em Em A Em C D Em Em").split()


def rootwell():
    """Roots that hang into a well, and fungi on them that ring like glass
    when a drop touches them. E Dorian in 6/8, a slow sway (a dotted quarter
    is 50 a minute). Plucked roots rock over a plucked bass, wood knocks now
    and then, and the glass has the song's head, E G B A, in the lilt of the
    metre. A middle section (bars 25-32) leaves the glass alone over a low
    drone and turns to B major, which pulls back home. Where the roots first
    rock every bar (bars 9-16) a cello sings a long line under the glass, and
    the roots swell and ebb with it; it has answered the glass once before
    (bars 5-6), and it comes to rest on E. Danger: wood and short strings in
    eighths, gravel and stone; then low strings and kettle drums. (Bars with
    the bass alone at the start were heard as dead air, and the roots in
    even eighths, all alike, as a typewriter.)"""
    s = Score(150, seed=21)                                  # eighths
    roots, wood, glass, bass, cello = I.roots(), I.wood(), I.glass(), I.bass(), I.cello()
    short, low, drums, stone, gravel, big = I.short_strings(), I.low_strings(), I.timpani(), I.stone(), I.gravel(), I.big_drum()
    bars = bar_chords(ROOT_CHORDS, ROOT_BARS)
    for i, (voicing, root) in enumerate(bars):
        b = 6 * i
        section = i // 8
        r, t, f = voicing[0], voicing[1], voicing[2]
        # Layer 0: the bass and the roots rocking; quiet in section 3.
        if section == 3:
            if i % 2 == 0:
                s.note(b, 12, low, root + 12, 0.16, 0, hold=1.0)
        else:
            s.note(b, 3, bass, root + (12 if root < 33 else 0), 0.5, 0, hold=0.9)
            if section in (1, 5) or (section in (0, 2) and i % 2 == 0) or (section == 4 and i % 4 == 0):
                rock = [(0, t + 12), (2, f + 12), (3, r + 12), (5, f + 12)]
                if section == 1 and i % 2 == 1:
                    rock.append((4, t + 12))
                # In section 1 the roots swell to its middle and ebb; elsewhere
                # they rise and fall over every four bars; in a bar the note
                # on the half bar leans and rings on, the last is softest.
                if section == 1:
                    swell = 0.8 + 0.25 * np.sin(np.pi * (i - 7.5) / 8)
                else:
                    swell = (0.86, 1.0, 1.08, 0.9)[i % 4]
                for at, p in rock:
                    lean = {0: 1.0, 2: 0.78, 3: 0.92, 4: 0.7, 5: 0.66}[at]
                    s.note(b + at, 2, roots, p, 0.4 * lean * swell, 0, hold=2.2 if at == 3 else 1.4)
            elif section in (0, 2):
                # The other bars of sections 0 and 2: the roots once more,
                # softly, over a low string that holds (the bass alone was dead
                # air).
                s.note(b + 2, 2, roots, f + 12, 0.24, 0, hold=1.4)
                s.note(b + 3, 2, roots, t + 12, 0.27, 0, hold=2.2)
            if section in (0, 2) and i % 2 == 0:
                # Fuller at the start, which was heard as bare until the cello.
                s.note(b, 12, low, root + 12, 0.15 if section == 0 else 0.11, 0, hold=1.0)
            if i % 4 == 3:
                s.note(b + 3, 3, wood, f + 12, 0.32, 0)
        # Layer 2: the pulse.
        for k, accent in enumerate((1.0, 0.5, 0.65, 0.85, 0.5, 0.65)):
            s.note(b + k, 1, wood, (r if k % 3 != 2 else f) + 12, 0.30 * accent, 2, hold=0.8)
        s.note(b, 3, short, root + 12 if root + 12 < 46 else root, 0.42, 2, hold=0.6)
        s.note(b + 3, 3, short, root + 12 if root + 12 < 46 else root, 0.32, 2, hold=0.6)
        s.note(b, 1, big, 60, 0.6, 2)
        s.note(b + 3, 1, stone, 60, 0.45, 2)
        for k in range(6):
            s.note(b + k, 1, gravel, 60, 0.28 if k % 3 == 0 else 0.18, 2)
        # Layer 3: weight.
        s.note(b, 6, low, root + 12, 0.34, 3, hold=1.0)
        s.note(b, 6, low, root + 19, 0.22, 3, hold=1.0)
        if i % 2 == 0:
            s.note(b, 3, drums, root + 12 if root + 12 <= 50 else root, 0.45, 3)
    # Layer 1: the glass, softly (louder, its hits were heard to poke out).
    s.line(12, glass, "E5/3 G5/2 B5/1 | A5/6", 0.30, 1)
    s.line(36, glass, "G5/3 F#5/2 E5/1 | B4/6", 0.26, 1)
    s.line(48, glass, "B5/3 D6/2 F#6/1 | E6/6 | D6/3 B5/3 | A5/6", 0.27, 1)
    # Under it, the cello's long line, and its own phrase when the glass rests.
    s.line(48, cello, "B3/6 | A3/3 F#3/3 | G3/3 E3/3 | B2/6 | D3/3 G3/2 B3/1 | A3/6 | C#4/3 E4/3 | A3/3 G3/3 | "
           "E3/9", 0.24, 1, hold=0.97)
    s.line(24, cello, "G3/3 E3/2 G3/1 | F#3/6", 0.2, 1, hold=0.97)          # an answer to the glass
    s.line(84, glass, "C#6/3 B5/3 | A5/6", 0.24, 1)
    s.line(108, glass, "E5/3 G5/2 B5/1 | A5/2 G5/2 F#5/2 | G5/6", 0.29, 1)
    s.line(150, glass, "G5/6", 0.22, 1)                       # the middle: the glass alone
    s.line(162, glass, "D6/3 B5/3", 0.20, 1)
    s.line(174, glass, "C6/6", 0.22, 1)
    s.line(186, glass, "D#6/3 F#6/3 | B5/6", 0.23, 1)
    s.line(198, glass, "B5/2 A5/2 G5/2 | F#5/6 | E5/2 G5/2 B5/2 | A5/6", 0.26, 1)
    s.line(228, glass, "G5/2 F#5/2 E5/2 | D#5/6", 0.24, 1)
    s.line(246, glass, "E5/3 G5/2 B5/1 | A5/3 G5/3 | E5/6", 0.27, 1)
    return s.piece("rootwell", 6 * len(bars), again=0, level=1.16, key=2,
                   layers=(EXPLORE, QUIET, scaled(DANGER, 0.7), scaled(DEEP_DANGER, 0.7)), room=GALLERY)


# ---- 3. The Drowned Cistern ------------------------------------------------------------

CISTERN_CHORDS = {
    "Fm": ("F3 Ab3 C4", "F1"), "Db": ("F3 Ab3 Db4", "Db2"), "Bbm": ("F3 Bb3 Db4", "Bb1"), "C": ("E3 G3 C4", "C2"),
    "Ab": ("Eb3 Ab3 C4", "Ab1"), "Eb": ("Eb3 G3 Bb3", "Eb2"), "Gb": ("Gb3 Bb3 Db4", "Gb1"),
}
CISTERN_BARS = ("Fm Fm Db Db Bbm Bbm C C "
                "Fm Fm Ab Ab Db Eb C C "
                "Bbm Fm Db Ab Gb C "
                "Fm Db C C").split()


def cistern():
    """A drowned hall of pillars, the water black and still, the echo five
    seconds long. F minor, 4/4, very slow (54 a minute). Drops fall into the
    pool now and then, on notes of the chord; under them a cold breath of
    low strings. A low flute has the song's head, F Ab C Bb, as a hook: it
    comes back at bars 9, 19 and 23, and once a fourth higher (Bb Db F Eb)
    as its answer; where the flute rests, bowed metal sings. The low breath
    moves with the chords, root then fifth. Danger: short strings in eighths
    with stone and dripping iron; then low strings and kettle drums. (Without
    the flute, the metal alone, four times slower, was heard as aimless
    chords with no hook; drops on sixteenths, two to four a bar, as too many
    and too regular; a softer flute that held its notes, over a breath held
    for two bars, as frozen chords.)"""
    s = Score(54, seed=31)
    drop, metal, flute, low, short = I.drop(), I.bowed_metal(), I.flute(), I.low_strings(), I.short_strings()
    drums, stone, clank, big = I.timpani(), I.stone(), I.clank(), I.big_drum()
    bars = bar_chords(CISTERN_CHORDS, CISTERN_BARS)
    rng = np.random.default_rng(32)
    for i, (voicing, root) in enumerate(bars):
        b = 4 * i
        # Layer 0: drops, none to three a bar at any moment, on chord tones
        # high up, now and then a smaller one just after; the low breath
        # every other bar.
        tones = [p + 24 for p in voicing] + [p + 36 for p in voicing[:1]]
        for k in range((1, 2, 0, 2, 1, 3, 1, 1)[i % 8]):
            at = b + rng.uniform(0.0, 3.6)
            p = int(tones[rng.integers(len(tones))])
            s.note(at, 1, drop, p, 0.17 + 0.11 * rng.random(), 0, loose=0.0)
            if rng.random() < 0.25:
                s.note(at + rng.uniform(0.18, 0.4), 1, drop, p + int(rng.choice((0, 5, 7))), 0.10, 0, loose=0.0)
        bottom = root + 24 if root + 24 < 52 else root + 12
        s.note(b, 4, low, bottom if i % 2 == 0 else bottom + 7, 0.12, 0, hold=1.0)
        # Layer 2: the pulse, on the root.
        r = root + 12 if root + 12 <= 44 else root
        third = next(((p - root) % 12 for p in voicing if (p - root) % 12 in (3, 4)), 7)
        for k, (dp, a) in enumerate(((0, 1.0), (0, 0.6), (7, 0.75), (0, 0.6), (third, 0.85), (0, 0.6), (7, 0.75), (0, 0.6))):
            s.note(b + 0.5 * k, 0.5, short, r + dp, 0.40 * a, 2, hold=0.55)
        s.note(b, 1, big, 60, 0.5, 2)
        s.note(b + 2, 1, stone, 60, 0.4, 2)
        s.note(b + 3.5, 0.5, clank, 60, 0.3, 2)
        if i % 2 == 1:
            s.note(b + 1.5, 0.5, clank, 60, 0.22, 2)
        # Layer 3: weight.
        s.note(b, 4, low, root + 12, 0.32, 3, hold=1.0)
        s.note(b, 4, drums, r if r >= 38 else r + 12, 0.42, 3)
        s.note(b + 3, 1, drums, r if r >= 38 else r + 12, 0.26, 3)
    # Layer 1: the flute's hook and its answer (bars 1-9), the hook over Db
    # (bars 12-16, the highest), again over Db (18-22) and to close (23-26).
    s.line(2, flute, "F4/1 Ab4/1 | C5/3 Bb4/1 | Ab4/2 F4/1 Ab4/1 | F4/2 Bb4/1 Db5/1 | F5/3 Eb5/1 | "
           "Db5/2 C5/1 Bb4/1 | C5/2 Bb4/1 G4/1 | E4/2 F4/1 G4/1 | Ab4/3", 0.31, 1, hold=0.9)
    s.line(46, flute, "Ab4/1 C5/1 | F5/3 Eb5/1 | Eb5/2 Db5/1 C5/1 | C5/2 Bb4/1 G4/1 | E4/3", 0.3, 1, hold=0.9)
    s.line(70, flute, "F4/1 Ab4/1 | C5/3 Bb4/1 | Ab4/2 C5/1 Eb5/1 | Db5/2 Bb4/2 | C5/2 Bb4/1 G4/1", 0.3, 1,
           hold=0.9)
    s.line(90, flute, "F4/1 Ab4/1 | C5/3 Bb4/1 | G4/2 E4/1 G4/1 | E4/3", 0.28, 1, hold=0.9)
    # Where the flute rests, the bowed metal, softly.
    s.line(36, metal, "C5/2 Db5/2 | C5/4 | Eb5/2", 0.30, 1, hold=0.97)
    s.line(64, metal, "Db5/2 F5/2 | Eb5/2 C5/2", 0.30, 1, hold=0.97)
    s.line(96, metal, "C5/8", 0.24, 1, hold=0.97)
    return s.piece("drowned cistern", 4 * len(bars), again=0, level=0.9, key=3,
                   layers=(EXPLORE, QUIET, DANGER, DEEP_DANGER), room=CISTERN)


# ---- 4. The Rime Vaults ---------------------------------------------------------------

RIME_CHORDS = {
    "Bm": ("B2 F#4 D5", "B1"), "G": ("G2 D4 B4", "G1"), "Em": ("E2 B3 G4", "E2"), "F#": ("F#2 C#4 A#4", "F#1"),
    "D": ("D2 A3 F#4", "D2"), "A": ("A2 E4 C#5", "A1"), "C": ("C3 G4 E5", "C2"),
}
RIME_BARS = ("Bm Bm G G Em F# Bm Bm "
             "D A G D Em C F# F# "
             "Bm Bm G G Em F# Bm Bm "
             "G Em C F# F# Bm").split()


def rime():
    """Vaults where everything froze: bells that hung in the cold too long,
    and violins high and thin. B minor in 5/4 (3+2), 76 a minute. Chords are
    spread wide, root low and the rest two octaves up, and the bells strike
    them; the violins have the song's head with its steps torn apart into
    leaps: B, D an octave and a third up, F# down a sixth, E up a ninth. A
    turn to C major (bar 13) is the coldest moment. Danger: short strings on
    the beats of 3+2, the crunch of gravel like ice, every fourth bar a fill
    and every eighth a break; a cello sings the head in its own shape, B D
    F# E, then G B D C# and E G B A, and comes back to it; then low strings
    and kettle drums. (Danger without the cello was heard as no tune at all,
    the same thud every bar, and mud in the low middle.)"""
    s = Score(76, seed=41)
    bells, high, low, short = I.frost_bells(), I.high_strings(), I.low_strings(), I.short_strings()
    drums, gravel, stone, cello = I.timpani(), I.gravel(), I.stone(), I.cello()
    bars = bar_chords(RIME_CHORDS, RIME_BARS)
    for i, (voicing, root) in enumerate(bars):
        b = 5 * i
        lo, mid, top = voicing
        # Layer 0: the bells strike the chord, spread; the violins hold the two
        # upper notes in some sections.
        if i % 8 not in (1, 7) or i >= 24:
            s.note(b, 5, bells, mid, 0.34, 0)
            s.note(b + 3, 2, bells, top, 0.26, 0)
        if i % 4 == 2:
            s.note(b + 1.5, 2, bells, top + 12 if top + 12 <= 88 else top, 0.18, 0)
        if 8 <= i < 16 or i >= 24:
            s.note(b, 5, high, mid + 12 if mid + 12 <= 84 else mid, 0.14, 0, hold=1.0)
        s.note(b, 5, low, lo + 12 if lo + 12 <= 50 else lo, 0.13, 0, hold=1.0)
        # Layer 2: 3+2 on the root; every fourth bar its last two beats climb
        # in eighths with the stone, every eighth they break off.
        r = root + 12 if root + 12 <= 44 else root
        fill, rest = i % 4 == 3 and i % 8 != 7, i % 8 == 7
        for at, a in ((0, 1.0), (1, 0.6), (2, 0.6), (3, 0.85), (4, 0.6)):
            if at >= 3 and (fill or rest):
                continue
            s.note(b + at, 1, short, r if at != 3 else r + 7, 0.40 * a, 2, hold=0.5)
            s.note(b + at, 1, gravel, 60, 0.26 * a, 2)
        if fill:
            for k, dp in enumerate((0, 3, 5, 7)):
                s.note(b + 3 + 0.5 * k, 0.5, short, r + dp, 0.30 + 0.04 * k, 2, hold=0.5)
                s.note(b + 3 + 0.5 * k, 0.5, stone, 60, 0.18 + 0.05 * k, 2)
        s.note(b, 1, stone, 60, 0.42, 2)
        if not fill:
            s.note(b + 3, 1, stone, 60, 0.34 if not rest else 0.24, 2)
        # Layer 3: weight, lighter where the cello sings.
        s.note(b, 5, low, r + 12, 0.26, 3, hold=1.0)
        r_drum = r if r >= 38 else r + 12
        s.note(b, 3, drums, r_drum, 0.42, 3)
        if i % 2 == 1 and not rest:
            s.note(b + 3, 2, drums, r_drum, 0.26, 3)
    # Layer 1: the violins.
    s.line(5, high, "B4/3 D6/2 | F#5/3 E6/2 | D6/5", 0.30, 1, hold=0.97)
    s.line(30, high, "C#6/3 A5/2 | B5/5", 0.26, 1, hold=0.97)
    s.line(40, high, "F#5/3 A6/2 | E6/3 C#6/2 | D6/3 B5/2 | A5/5", 0.28, 1, hold=0.97)
    s.line(65, high, "E6/3 G5/2 | F#5/5 | A#5/5", 0.26, 1, hold=0.97)          # C major, then F#
    s.line(85, high, "B4/3 D6/2 | F#5/3 E6/2 | F#6/3 E6/2 | D6/5", 0.30, 1, hold=0.97)
    s.line(120, high, "B5/3 G5/2 | E6/5 | C6/3 E6/2 | C#6/5 | A#5/5 | B5/5", 0.24, 1, hold=0.97)
    # Layer 2: the cello, in danger.
    theme = "B3/1 D4/1 F#4/1 E4/1.5 D4/0.5 | B3/3 r/2 | G3/1 B3/1 D4/1 C#4/1.5 B3/0.5 | G3/3 r/2 | " \
            "E4/1 G4/1 B4/1 A4/1 G4/1 | F#4/3 E4/1 C#4/1 | D4/3 C#4/2 | B3/5"
    s.line(0, cello, theme, 0.30, 2, hold=0.95)
    s.line(40, cello, "D4/1 F#4/1 A4/1 G4/2 | E4/3 C#4/2 | D4/1 B3/1 G3/1 A3/2 | F#3/5", 0.26, 2, hold=0.95)
    s.line(80, cello, theme, 0.30, 2, hold=0.95)
    s.line(120, cello, "G3/1 B3/1 D4/1 C#4/2 | E4/1 G4/1 B4/1 A4/2 | C4/3 B3/2 | A#3/5 | C#4/3 E4/2 | B3/3 r/2",
           0.28, 2, hold=0.95)
    return s.piece("rime vaults", 5 * len(bars), again=0, level=0.92, key=9,
                   layers=(EXPLORE, QUIET, DANGER, DEEP_DANGER), room=VAULT)


# ---- 5. The Slag Foundry ------------------------------------------------------------

FOUNDRY_CHORDS = {
    "Gm": ("G2 D3 Bb3", "G1"), "Ab": ("Ab2 Eb3 C4", "Ab1"), "Fm": ("F2 C3 Ab3", "F1"), "Eb": ("Eb2 Bb2 G3", "Eb2"),
    "Cm": ("C3 G3 Eb4", "C2"), "D": ("D3 A3 F#4", "D2"), "Bb": ("Bb2 F3 D4", "Bb1"),
}
FOUNDRY_BARS = ("Gm Gm Ab Gm Gm Gm Fm Gm "
                "Eb Eb Ab Ab Fm Fm D D "
                "Gm Ab Gm Fm Eb Ab D D "
                "Cm Cm Ab Ab Fm Fm D D "
                "Gm Gm Ab Gm Gm Gm Fm Gm "
                "Eb Fm Gm Ab Bb Ab Gm D "
                "Gm Gm Ab Ab Gm D").split()
GROUPS = (0, 2, 4, 6)                # eighths where the groups of 2+2+2+3 begin


def foundry():
    """Furnaces nobody tends and hammers that still fall: 9/8 grouped
    2+2+2+3, 250 eighths a minute, G Phrygian with its flat second. Far off,
    an anvil rings on the first of the bar and iron clanks on the long beat,
    over a drone; the horns call the song's head, G Bb D C, which fills a bar
    of 2+2+2+3 exactly, and the trombones answer. Bars 25-32 are the furnace
    breathing alone. Danger: drum and stone and steam on the groups, short
    strings, with a fill every fourth bar and a held breath every eighth;
    then the trombones' chords and kettle drums."""
    s = Score(250, seed=51)                                  # eighths
    heavy = 1.36                                             # the layers of danger, beside the rest
    horns, trom, low, short = I.horns(), I.trombones(), I.low_strings(), I.short_strings()
    anvil, clank, chuff, big, stone, drums = I.anvil(), I.clank(), I.chuff(), I.big_drum(), I.stone(), I.timpani()
    bars = bar_chords(FOUNDRY_CHORDS, FOUNDRY_BARS)
    for i, (voicing, root) in enumerate(bars):
        b = 9 * i
        section = i // 8
        # Layer 0: anvil, clank, steam and the drone.
        if i % 2 == 0 or section == 3:
            s.note(b, 4, anvil, pitch("G5") + (1 if voicing[0] % 12 == 8 else 0), 0.30 if section != 3 else 0.22, 0)
        if section != 3 or i % 2 == 1:
            s.note(b + 6, 3, clank, 60, 0.26, 0)
        if section in (1, 3, 5):
            for g in GROUPS:
                s.note(b + g, 2, chuff, 60, 0.20 if g else 0.26, 0)
        if i % 2 == 0:
            s.note(b, 18, low, root + 12, 0.15, 0, hold=1.0)
        # Layer 2: the groups. Every fourth bar fills its long beat with
        # stones and the strings climb; every eighth holds its breath until
        # the long beat (a bar that never varied was heard as hammering).
        r = root + 12 if root + 12 <= 44 else root
        breath = i % 8 == 7
        fill = i % 4 == 3 and not breath
        if not breath:
            s.note(b, 2, big, 60, 0.62 * heavy, 2)
            s.note(b + 2, 2, stone, 60, 0.42 * heavy, 2)
            s.note(b + 4, 2, stone, 60, 0.36 * heavy, 2)
        if fill:
            for k in range(3):
                s.note(b + 6 + k, 1, stone, 60, (0.34 + 0.08 * k) * heavy, 2)
        else:
            s.note(b + 6, 3, big, 60, (0.58 if breath else 0.48) * heavy, 2)
        for g, dp in zip(GROUPS, (0, 0, 7, 1 if voicing[0] % 12 == 7 else 0)):
            if breath and 0 < g < 6:
                continue
            if fill and g == 6:
                for k, up in enumerate((7, 10, 12)):
                    s.note(b + 6 + k, 1, short, r + up, (0.34 + 0.04 * k) * heavy, 2, hold=0.5)
                continue
            loud = 0.28 if breath and g == 0 else 0.44 if g == 0 else 0.34
            s.note(b + g, 2 if g < 6 else 3, short, r + dp, loud * heavy, 2, hold=0.5)
            s.note(b + g + 1, 1, chuff, 60, 0.16 * heavy, 2)
        # Layer 3: brass chords on the first and the long beat, but on the
        # first and the third group in odd bars, and only on the long beat,
        # held, where the bar holds its breath; kettle drums.
        stab = list(voicing) if voicing[0] >= 40 else [p + 12 for p in voicing]
        if breath:
            s.chords(b + 6, trom, [stab], 3, 0.32 * heavy, 3, hold=0.9)
        elif i % 2 == 1:
            s.chords(b, trom, [stab], 2, 0.30 * heavy, 3, hold=0.7)
            s.chords(b + 4, trom, [stab], 2, 0.24 * heavy, 3, hold=0.5)
        else:
            s.chords(b, trom, [stab], 2, 0.30 * heavy, 3, hold=0.7)
            s.chords(b + 6, trom, [stab], 3, 0.26 * heavy, 3, hold=0.6)
        if i % 2 == 0:
            s.note(b, 4, drums, r if r >= 38 else r + 12, 0.46 * heavy, 3)
    # Layer 1: horns and trombones.
    s.line(27, horns, "G3/2 Bb3/2 D4/2 C4/3 | Bb3/2 Ab3/2 G3/5", 0.50, 1)
    s.line(54, horns, "F3/2 Ab3/2 C4/2 Bb3/3 | G3/9", 0.46, 1)
    s.line(72, trom, "Eb3/2 G3/2 Bb3/2 Ab3/3 | G3/9", 0.50, 1)
    s.line(90, trom, "Ab3/2 C4/2 Eb4/2 C4/3 | Ab3/9", 0.50, 1)
    s.line(126, horns, "D4/2 F#4/2 A4/2 G4/3 | F#4/9", 0.46, 1)
    s.line(144, horns, "G3/2 Bb3/2 D4/2 C4/3 | C4/2 Bb3/2 Ab3/5", 0.50, 1)
    s.line(144, trom, "G2/9 | Ab2/9", 0.36, 1)
    s.line(180, horns, "G4/9", 0.30, 1)                       # the furnace alone: one call, far off
    s.line(270, horns, "F#4/9", 0.28, 1)
    s.line(288, horns, "G3/2 Bb3/2 D4/2 C4/3 | Bb3/2 Ab3/2 G3/5", 0.52, 1)
    s.line(306, trom, "C3/2 Eb3/2 Ab3/2 G3/3 | G3/9", 0.48, 1)
    s.line(360, horns, "Eb4/2 F4/2 G4/2 Bb4/3 | C5/9 | Bb4/9 | C5/2 Bb4/2 Ab4/5 | F4/2 D4/2 F4/5 | Eb4/9 | D4/9 | F#4/9",
           0.48, 1)
    s.line(432, horns, "G3/2 Bb3/2 D4/2 C4/3 | Bb3/9 | Ab3/9", 0.44, 1)
    return s.piece("slag foundry", 9 * len(bars), again=0, level=0.7, key=5,
                   layers=(EXPLORE, QUIET, DANGER, DEEP_DANGER), room=FOUNDRY)


# ---- 6. The Salt Cathedral ----------------------------------------------------------

SALT_CHORDS = {
    "F": ("A3 C4 F4", "F2"), "G": ("B3 D4 G4", "G2"), "Am": ("A3 C4 E4", "A2"), "C": ("G3 C4 E4", "C2"),
    "Dm": ("A3 D4 F4", "D2"), "Em": ("B3 E4 G4", "E2"),
}
SALT_BARS = ("F F G G Am Am G F "
             "Dm C G Am F G C C "
             "F G Am G Em Am G F "
             "Dm G C F").split()


def salt():
    """A cathedral that salt built: white, high, light coming through it.
    F Lydian, whose raised fourth (B) makes everything brighter, in 3/2 at 88
    quarters a minute. Organ and voices hold long chords; the violins sing the
    song's head with its minor third made major and its fourth raised: F A C
    B. A harp moves through the chords where the violins rest, and the organ
    lifts at the end of every second bar and stops for two beats at the end
    of every eighth. Danger: the organ's pedal in half notes and kettle drums;
    then low strings, horns and the big drum. (Its chords held without a break,
    the first of them eight seconds alone, were heard as a stuck key.)"""
    s = Score(88, seed=61)
    organ, voices, high, low = I.organ(), I.choir(), I.high_strings(), I.low_strings()
    horns, drums, big, iron, harp = I.horns(), I.timpani(), I.big_drum(), I.iron(), I.harp()
    bars = bar_chords(SALT_CHORDS, SALT_BARS)
    # The harp's figures, a bar each (beats, offset into the voicing an octave
    # up; 3 is the bottom note two octaves up): rising, falling, rolled.
    figures = {"rise": ((0, 0), (1, 1), (2, 2), (3, 3)), "fall": ((0, 3), (1, 2), (2, 1), (4, 0)),
               "turn": ((0, 1), (1.5, 2), (2, 3), (3, 2), (4.5, 1))}
    harp_bars = {0: "rise", 1: "turn", 6: "fall", 9: "rise", 22: "turn", 23: "fall", 27: "rise"}
    for i, (voicing, root) in enumerate(bars):
        b = 6 * i
        # Layer 0: organ and voices, which lift at the end of a pair of bars
        # and stop at the end of eight; the first bar only the root and a fifth.
        hold = 4.0 / 6 if i % 8 == 7 else 0.9 if i % 2 == 1 else 1.0
        s.chords(b, organ, [voicing if i else [voicing[1]]], 6, 0.20, 0, hold=hold)
        s.note(b, 6, organ, root, 0.18, 0, hold=hold)
        if i in harp_bars:
            notes = [p + 12 for p in voicing] + [voicing[0] + 24]
            for k, (at, which) in enumerate(figures[harp_bars[i]]):
                s.note(b + at, 2, harp, notes[which], 0.30 - 0.02 * k, 0)
        elif i % 4 == 1:
            s.note(b + 3, 3, harp, voicing[2] + 24, 0.20, 0)
        if (i // 4) % 2 == 1:
            s.chords(b, voices, [[p + 12 for p in voicing[1:]]], 6, 0.20, 0, hold=hold)
        if i % 8 == 0:
            s.note(b, 6, iron, voicing[2] + 12, 0.22, 0)
        # Layer 2: the pedal in halves, kettle drums.
        for k in range(3):
            s.note(b + 2 * k, 2, organ, root - 12 if root - 12 >= 33 else root, 0.24 if k == 0 else 0.17, 2, hold=0.6)
        s.note(b, 2, drums, root if root >= 38 else root + 12, 0.40, 2)
        s.note(b + 3, 2, drums, root if root >= 38 else root + 12, 0.30, 2)
        # Layer 3: low strings, horns, the big drum.
        s.note(b, 6, low, root, 0.30, 3, hold=1.0)
        s.chords(b, horns, [([p for p in voicing if 50 <= p <= 68] or [voicing[0]])[:2]], 6, 0.24, 3, hold=0.98)
        s.note(b, 1, big, 60, 0.50, 3)
        s.note(b + 3, 1, big, 60, 0.36, 3)
    # Layer 1: the violins.
    s.line(12, high, "F5/4 A5/2 | C6/4 B5/2 | A5/6 | G5/6", 0.30, 1, hold=0.98)
    s.line(42, high, "E5/4 F5/2 | A5/6", 0.24, 1, hold=0.98)
    s.line(60, high, "D6/4 C6/2 | B5/4 A5/2 | G5/4 A5/2 | B5/4 C6/2 | A5/4 G5/2 | G5/6", 0.28, 1, hold=0.98)
    s.line(96, high, "F5/4 A5/2 | C6/4 B5/2 | E6/6 | D6/4 C6/2 | B5/6 | A5/6", 0.30, 1, hold=0.98)
    s.line(132, voices, "B4/6 | A4/6", 0.24, 1, hold=0.98)
    s.line(144, high, "A5/6 | B5/6 | G5/6 | F5/6", 0.24, 1, hold=0.98)
    return s.piece("salt cathedral", 6 * len(bars), again=0, level=0.51, key=3,
                   layers=(EXPLORE, QUIET, DANGER, DEEP_DANGER), room=CATHEDRAL)


# ---- 7. The Damp ------------------------------------------------------------------


def damp_stratum():
    """The last stratum, where the Damp lives: almost nothing, and a memory.
    A low breath, a bowed note that does not resolve, a glass that rings now
    and then. A music box plays the song (the hearth's lullaby) over the
    song's own chords, held soft and high, and gets it wrong: a note too low,
    a note too late. The second time a turn stops halfway and the chords are
    gone; then it unwinds, slower and flatter, and remembers the head once
    more. D, 3/4 at 60 a minute, in a room that swallows its treble. Danger:
    a heartbeat, and bowed metal that will not agree with itself. (With only
    a few scattered notes of the box, it was heard as empty for fifteen
    seconds at a time, the chimes random, no harmony.)"""
    s = Score(60, seed=71)
    box, metal, glass, low, high = I.celesta(), I.bowed_metal(), I.glass(), I.low_strings(), I.high_strings()
    drums, big = I.timpani(), I.big_drum()
    bars = 30
    for i in range(bars):
        b = 4 * i
        # Layer 0: the breath, two bars in four.
        if i % 4 == 0:
            s.note(b, 8, low, pitch("D2"), 0.13, 0, hold=1.0)
        if i % 4 == 2 and i % 8 != 2:
            s.note(b, 8, low, pitch("A1") + 12, 0.10, 0, hold=1.0)
        # Layer 2: the heartbeat, faster when it is near.
        for at in (0, 2):
            s.note(b + at, 1, drums, pitch("D2") + 12, 0.36, 2)
            s.note(b + at + 0.35, 1, big, 60, 0.30, 2)
        # Layer 3: metal that rubs.
        if i % 2 == 0:
            s.note(b, 8, metal, pitch("D4"), 0.20, 3, hold=1.0, detune=-12)
            s.note(b, 8, metal, pitch("Eb4"), 0.16, 3, hold=1.0, detune=9)
    for at, p, loud in ((10, "A4", 0.16), (46, "Bb4", 0.15), (72, "G#4", 0.15), (102, "A4", 0.14)):
        s.note(at, 12, metal, pitch(p), loud, 0, hold=1.0, detune=-14)
    for at, p in ((52, "D6"), (74, "C#6"), (112, "F6")):
        s.note(at, 4, glass, pitch(p), 0.16, 0)
    # The song's chords under the box, a bar of 3/4 each, softly and high:
    # the whole verse the first time, its first phrase the second.
    for k, voicing in enumerate(song.CHORDS + song.CHORDS[:4]):
        at = 3 + 3 * k if k < 16 else 57 + 3 * (k - 16)
        for p in voicing:
            s.note(at, 3, high, p + 24, 0.045, 0, hold=1.0, loose=0.004)
    # Layer 1: the music box. The verse, a note too low (Bb) and one too late.
    s.line(3, box, "D5/2 F5/1 | A5/2 G5/1 | Bb5/2 A5/1 | G5/2 A5/1 | G5/2 F5/1 | E5/2 D5/1 | C5/2 E5/1 | "
           "r/0.5 D5/2.5 | A5/1 B5/1 C6/1 | D6/2 C6/1 | B5/2 G5/1 | A5/2 A4/1 | D5/2 F5/1 | A5/2 G5/1 | "
           "F5/2 E5/1 | D5/3", 0.20, 1)
    # Again, and the climb stops on its third note.
    s.line(57, box, "D5/2 F5/1 | A5/2 G5/1 | B5/2 A5/1 | G5/2 r/1 | A5/1 B5/1 C6/1.5", 0.17, 1)
    # It unwinds: the last phrase, each note later and flatter.
    at = 77.0
    for k, (p, beats) in enumerate((("D5", 2), ("F5", 1), ("A5", 2), ("G5", 1), ("F5", 2), ("E5", 1), ("D5", 3))):
        s.note(at, beats * 1.4, box, pitch(p), 0.16 - 0.009 * k, 1, detune=-6 * k, loose=0.0)
        at += beats * (1.0 + 0.12 * k)
    # And remembers the head once more, far away.
    for k, (dt, p) in enumerate(((0, "D5"), (2, "F5"), (4.5, "A5"), (8, "G5"))):
        s.note(103 + dt, 4, box, pitch(p), 0.13 - 0.02 * k, 1, detune=-8 * k)
    return s.piece("the damp", 4 * bars, again=0, level=0.72, key=0,
                   layers=(EXPLORE, QUIET, scaled(DANGER, 0.92), scaled(DEEP_DANGER, 0.92)), room=VOID)
