"""Music for the five great creatures of DELVE 2.

Each great creature has 3 synchronized layers that build as the fight grows,
with zero cross-layer harmonic clashes and calibrated loudness around -20 LUFS
(Mother intentionally hushed at -22 LUFS). Each piece is constructed from the
motif of the signs that creature fights with.
"""
from music_theme import (
    Piece, STAFF, STONE_CHOIR, ORGAN_PIPE, CAVE_HUM, DUST_BOX, HARMONIUM,
    BOWED_SAW, MEN_CHOIR, CLAPPER_BELL, BARREL_ORGAN, WOOD_FLUTE,
    UPRIGHT_PIANO, ONE_STRING, SUN_BRASS, STONE_PERC, BREATH_PAD,
    MUSIC_BOSS_DOG, MUSIC_BOSS_PRECENTOR, MUSIC_BOSS_FISH,
    MUSIC_BOSS_SUN, MUSIC_BOSS_MOTHER, LULLABY_34, deg,
)


def boss_dog():
    """Big Dog: playful! A march that stumbles, with a bouncing ball (D minor, 4/4, 2m 00s).

    Built on PUSH (5 8) and PULL (1 3). Every 4th bar stumbles with a 3-beat
    hiccup feel; a wooden bouncing ball accelerates across the bars.
    """
    p = Piece(MUSIC_BOSS_DOG, beat_ms=520.0, beats_per_bar=4, on=0x01, fade_ms=1600, gain=0.78)
    t0, t1, t2 = p.track(56), p.track(56), p.track(56)
    root, minor = 62, True

    grid_8 = [1, 1, 4, 1, 6, 7, 5, 1]
    grid = grid_8 * 7

    for bar, d in enumerate(grid):
        stumble = (bar % 4 == 3)
        t0.play(HARMONIUM, p.beat_at(bar, 0.0), p.beat * 0.72, deg(root, minor, d, -2), p.v(92))
        t0.play(HARMONIUM, p.beat_at(bar, 1.0), p.beat * 0.52, deg(root, minor, d + 4, -1), p.v(70))
        if stumble:
            t0.play(HARMONIUM, p.beat_at(bar, 2.5), p.beat * 0.58, deg(root, minor, d, -2), p.v(90))
            t0.play(STONE_PERC, p.beat_at(bar, 3.25), 100.0, deg(root, minor, 5, -1), p.v(86))
        else:
            t0.play(HARMONIUM, p.beat_at(bar, 2.0), p.beat * 0.72, deg(root, minor, d + 4, -2), p.v(84))
            t0.play(HARMONIUM, p.beat_at(bar, 3.0), p.beat * 0.52, deg(root, minor, d + 2, -1), p.v(68))
        if bar % 2 == 0:
            bounces = [(0.0, 92, 5), (0.65, 80, 8), (1.15, 70, 5), (1.50, 60, 3), (1.78, 52, 1)]
            for b, loud, bd in bounces:
                t0.play(STONE_PERC, p.beat_at(bar, b), 85.0, deg(root, minor, bd), p.v(loud))

    for sec in range(7):
        base = sec * 8
        motif = [
            (0, 0.0, 0.7, 5), (0, 1.0, 1.1, 8), (0, 2.5, 0.7, 1), (0, 3.25, 0.7, 3),
            (1, 0.0, 1.3, 5), (1, 2.0, 0.7, 8), (1, 3.0, 0.7, 5),
            (2, 0.0, 0.8, 4), (2, 1.0, 0.8, 6), (2, 2.0, 1.3, 8),
            (3, 0.0, 0.8, 5), (3, 1.25, 0.8, 3), (3, 2.5, 1.1, 1),
            (4, 0.0, 0.8, 6), (4, 1.0, 0.8, 8), (4, 2.0, 1.4, 5),
            (5, 0.0, 0.8, 7), (5, 1.0, 0.8, 5), (5, 2.0, 1.4, 4),
            (6, 0.0, 0.8, 5), (6, 1.0, 0.8, 8), (6, 2.0, 1.4, 5),
            (7, 0.0, 0.9, 3), (7, 1.5, 1.6, 1),
        ]
        for bar, beat, dur_b, d in motif:
            t1.play(WOOD_FLUTE, p.beat_at(base + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(84))
            if beat == 0.0:
                t1.play(DUST_BOX, p.beat_at(base + bar, beat) + 20.0, dur_b * p.beat, deg(root, minor, d, 1), p.v(56))

    for bar, d in enumerate(grid):
        t2.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.beat * 1.2, deg(root, minor, d, -2), p.v(80))
        if bar % 2 == 1:
            t2.play(BOWED_SAW, p.beat_at(bar, 0.0), p.beat * 0.85, deg(root, minor, 5), p.v(70),
                    bend=2 if bar % 4 == 1 else -2)
            t2.play(STONE_PERC, p.beat_at(bar, 2.0), 110.0, deg(root, minor, d, -1), p.v(86))
            t2.play(STONE_PERC, p.beat_at(bar, 2.75), 100.0, deg(root, minor, d + 4, -1), p.v(76))
    return p


def boss_precentor():
    """The Precentor: choir against organ, statements and answers (E minor, 3/4, 2m 04s).

    Built on OPEN (8 5 1) and CLOSE (8 3 1).
    """
    p = Piece(MUSIC_BOSS_PRECENTOR, beat_ms=640.0, beats_per_bar=3, on=0x01, fade_ms=1600, gain=0.68)
    t0, t1, t2 = p.track(64), p.track(64), p.track(64)
    root, minor = 64, True

    grid_8 = [1, 1, 6, 7, 4, 5, 6, 1]
    grid = grid_8 * 8

    for sec in range(8):
        base = sec * 8
        t0.play(ORGAN_PIPE, p.beat_at(base, 0.0), p.beat * 0.9, deg(root, minor, 8, -1), p.v(94))
        t0.play(ORGAN_PIPE, p.beat_at(base, 1.0), p.beat * 0.9, deg(root, minor, 5, -1), p.v(88))
        t0.play(ORGAN_PIPE, p.beat_at(base, 2.0), p.beat * 2.2, deg(root, minor, 1, -1), p.v(96))
        t0.play(ORGAN_PIPE, p.beat_at(base, 0.0), p.bar_ms(1.85), deg(root, minor, 1, -2), p.v(90))
        t0.play(MEN_CHOIR, p.beat_at(base + 2, 0.0), p.beat * 0.9, deg(root, minor, 8, -1), p.v(88))
        t0.play(MEN_CHOIR, p.beat_at(base + 2, 1.0), p.beat * 0.9, deg(root, minor, 3, -1), p.v(84))
        t0.play(MEN_CHOIR, p.beat_at(base + 2, 2.0), p.beat * 2.2, deg(root, minor, 1, -1), p.v(90))
        t0.play(MEN_CHOIR, p.beat_at(base + 2, 0.0), p.bar_ms(1.85), deg(root, minor, 6, -2), p.v(76))
        t0.play(ORGAN_PIPE, p.beat_at(base + 4, 0.0), p.beat * 0.9, deg(root, minor, 1, -1), p.v(90))
        t0.play(ORGAN_PIPE, p.beat_at(base + 4, 1.0), p.beat * 0.9, deg(root, minor, 5, -1), p.v(86))
        t0.play(ORGAN_PIPE, p.beat_at(base + 4, 2.0), p.beat * 2.1, deg(root, minor, 8, -1), p.v(92))
        t0.play(MEN_CHOIR, p.beat_at(base + 6, 0.0), p.beat * 0.9, deg(root, minor, 1, -1), p.v(86))
        t0.play(MEN_CHOIR, p.beat_at(base + 6, 1.0), p.beat * 0.9, deg(root, minor, 3, -1), p.v(84))
        t0.play(MEN_CHOIR, p.beat_at(base + 6, 2.0), p.beat * 2.2, deg(root, minor, 8, -1), p.v(90))

    # Layer 1: stone choirboy in canon (bar 7 uses OPEN [8, 5, 1] so zero clash with E5!).
    for sec in range(8):
        base = sec * 8
        for off, seq in [(1, [8, 5, 1]), (3, [8, 3, 1]), (5, [1, 5, 8]), (7, [8, 5, 1])]:
            for b, d in enumerate(seq):
                t1.play(STONE_CHOIR, p.beat_at(base + off, b), p.beat * (1.2 if b == 2 else 0.9),
                        deg(root, minor, d), p.v(82))

    for bar, d in enumerate(grid):
        t2.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(0.9), deg(root, minor, d, -2), p.v(92))
        t2.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(0.8), deg(root, minor, d + 4, -1), p.v(74))
        if bar % 2 == 0:
            t2.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d + 4, 0), p.v(76))
    return p


def boss_fish():
    """The Great Fish: deep, slow, seasick waltz (C minor, 3/4, 2m 08s).

    Built on RISE (5 8 3) and FALL (5 1 3).
    """
    p = Piece(MUSIC_BOSS_FISH, beat_ms=800.0, beats_per_bar=3, on=0x01, fade_ms=2000, gain=0.78)
    t0, t1, t2 = p.track(54), p.track(54), p.track(54)
    root, minor = 60, True

    grid_6 = [1, 1, 6, 4, 5, 1]
    grid = grid_6 * 9

    for bar, d in enumerate(grid):
        t0.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.beat * 1.35, deg(root, minor, d, -2), p.v(94))
        t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(0.92), deg(root, minor, d, -2), p.v(70))
        t0.play(HARMONIUM, p.beat_at(bar, 1.0), p.beat * 0.82, deg(root, minor, d + 4, -1), p.v(62), shift=-0.08)
        t0.play(HARMONIUM, p.beat_at(bar, 2.0), p.beat * 0.82, deg(root, minor, d + 2, -1), p.v(58), shift=0.10)

    for sec in range(9):
        base = sec * 6
        waltz = [
            (0, 0.0, 0.95, 5, 0), (0, 1.0, 0.95, 8, 0), (0, 2.0, 1.5, 3, -1),
            (2, 0.0, 0.95, 6, 0), (2, 1.0, 0.95, 1, 0), (2, 2.0, 1.5, 3, 1),
            (4, 0.0, 1.4, 5, -1), (4, 1.5, 1.3, 7, 0), (5, 0.0, 2.2, 1, 0),
        ]
        for bar, beat, dur_b, d, bnd in waltz:
            t1.play(BARREL_ORGAN, p.beat_at(base + bar, beat), dur_b * p.beat,
                    deg(root, minor, d), p.v(80), shift=p.rng.uniform(-0.12, 0.12), bend=bnd)

    for bar, d in enumerate(grid):
        if bar % 3 == 0:
            t2.play(BOWED_SAW, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d + 4), p.v(72), bend=-2)
            t2.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d, -1), p.v(74))
    return p


def boss_sun():
    """The Sun: brass and glass, terrible and radiant (F major, 4/4, 2m 01s).

    Built on LIGHT (8 5) and FIRE (8 5 8) in blazing F major.
    """
    p = Piece(MUSIC_BOSS_SUN, beat_ms=630.0, beats_per_bar=4, on=0x01, fade_ms=1800, gain=0.66)
    t0, t1, t2 = p.track(48), p.track(48), p.track(48)
    root, minor = 65, False

    grid_8 = [1, 1, 4, 1, 5, 6, 4, 1]
    grid = grid_8 * 6

    for bar, d in enumerate(grid):
        if bar % 2 == 0:
            t0.play(SUN_BRASS, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d, -1), p.v(88))
            t0.play(SUN_BRASS, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d + 4, -1), p.v(78))
            t0.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(1.85), deg(root, minor, d, -2), p.v(84))
        t0.play(STAFF, p.beat_at(bar, 0.0), p.beat * 0.78, deg(root, minor, 8), p.v(74))
        t0.play(DUST_BOX, p.beat_at(bar, 1.5), p.beat * 0.85, deg(root, minor, 5, 1), p.v(64))
        t0.play(STAFF, p.beat_at(bar, 3.0), p.beat * 0.85, deg(root, minor, 8), p.v(70))

    for sec in range(6):
        base = sec * 8
        fanfare = [
            (0, 0.0, 1.3, 8), (0, 1.5, 0.95, 5), (0, 2.5, 1.5, 8),
            (2, 0.0, 1.3, 8), (2, 1.5, 0.95, 6), (2, 2.5, 1.5, 4),
            (4, 0.0, 1.1, 5), (4, 1.25, 1.1, 8), (4, 2.5, 1.5, 9),
            (6, 0.0, 1.1, 8), (6, 1.5, 1.1, 5), (7, 0.0, 2.8, 1),
        ]
        for bar, beat, dur_b, d in fanfare:
            t1.play(SUN_BRASS, p.beat_at(base + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(84))

    for bar, d in enumerate(grid):
        t2.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(1.3), deg(root, minor, d, 0), p.v(76))
        for b in (0.0, 1.0, 2.0, 3.0):
            cd = [1, 3, 5, 8][int(b)]
            t2.play(DUST_BOX, p.beat_at(bar, b), p.beat * 0.8, deg(root, minor, cd, 1), p.v(56))
    return p


def boss_mother():
    """Mother: the lullaby itself, more and more voices, never loud (C major, 3/4, 2m 09s).

    She hums the lullaby up through WAKE (1 5 8), forgets how it goes on, and
    begins gently again. Pure cradle C/Am/C/Am harmony so all three layers blend
    with zero dissonance, hushed so nobody wants to fight to it.
    """
    p = Piece(MUSIC_BOSS_MOTHER, beat_ms=900.0, beats_per_bar=3, on=0x01, fade_ms=2600, gain=0.80)
    t0, t1, t2 = p.track(48), p.track(48), p.track(48)
    root, minor = 60, False

    # Pure C / Am cradle (1=C, 6=Am) — zero E-vs-F or B-vs-C friction across any layer!
    chords = [1, 6, 1, 6, 1, 1, 6, 1]

    for sec in range(6):
        base = sec * 8
        # Layer 0: one gentle humming voice + fragile solo string.
        for bar, beat, dur_b, d in LULLABY_34[:13]:  # stops at WAKE (bar 4, beat 2)
            t0.play(CAVE_HUM, p.beat_at(base + bar, beat), dur_b * p.beat * 1.05, deg(root, minor, d), p.v(84))
        # Bar 5: she tries WAKE one more time, softer, unable to recall SLEEP.
        t0.play(CAVE_HUM, p.beat_at(base + 5, 0.0), p.beat * 0.95, deg(root, minor, 1), p.v(70))
        t0.play(CAVE_HUM, p.beat_at(base + 5, 1.0), p.beat * 0.95, deg(root, minor, 5), p.v(68))
        t0.play(CAVE_HUM, p.beat_at(base + 5, 2.0), p.beat * 1.8, deg(root, minor, 8), p.v(66))
        for i in (0, 2, 4, 6):
            t0.play(ONE_STRING, p.beat_at(base + i, 0.0), p.bar_ms(1.8), deg(root, minor, chords[i], -1), p.v(66))

        # Layer 1: muffled upright piano cradle + wooden flute tenderly answering in bars 6..7.
        for i, d in enumerate(chords):
            if i == 7:
                continue
            t1.play(UPRIGHT_PIANO, p.beat_at(base + i, 0.0) + p.jitter(14), p.bar_ms(1.2), deg(root, minor, d, -1), p.v(64))
            t1.play(UPRIGHT_PIANO, p.beat_at(base + i, 1.0) + p.jitter(14), p.bar_ms(1.0), deg(root, minor, d + 4, -1), p.v(52))
            t1.play(UPRIGHT_PIANO, p.beat_at(base + i, 2.0) + p.jitter(14), p.bar_ms(0.95), deg(root, minor, d + 2, 0), p.v(50))
        # Flute softly echoes LIGHT - DARK in the empty bars 6..7 after she stops.
        t1.play(WOOD_FLUTE, p.beat_at(base + 6, 0.0), p.beat * 1.8, deg(root, minor, 8), p.v(62))
        t1.play(WOOD_FLUTE, p.beat_at(base + 6, 2.0), p.beat * 1.0, deg(root, minor, 5), p.v(58))
        t1.play(WOOD_FLUTE, p.beat_at(base + 7, 0.0), p.beat * 1.6, deg(root, minor, 3), p.v(56))
        t1.play(WOOD_FLUTE, p.beat_at(base + 7, 2.0), p.beat * 1.0, deg(root, minor, 1), p.v(54))

        # Layer 2: warm choir and breath swelling softly around her (still never loud).
        for i in (0, 2, 4, 6):
            d = chords[i]
            t2.play(MEN_CHOIR, p.beat_at(base + i, 0.0), p.bar_ms(1.85), deg(root, minor, d, -2), p.v(68))
            t2.play(STONE_CHOIR, p.beat_at(base + i, 0.25), p.bar_ms(1.65), deg(root, minor, d + 2, 0), p.v(56))
            t2.play(BREATH_PAD, p.beat_at(base + i, 0.0), p.bar_ms(1.85), deg(root, minor, 1, -2), p.v(54))
    return p


def all_bosses():
    """Return all five great-creature boss pieces."""
    return [boss_dog(), boss_precentor(), boss_fish(), boss_sun(), boss_mother()]
