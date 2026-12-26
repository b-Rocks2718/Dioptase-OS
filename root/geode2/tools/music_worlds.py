"""World music compositions for GEODE 2 (Title, Island, 6 main worlds, 3 hidden geodes).

Every world piece uses synchronized layers locked to a shared harmonic grid so
layers 2, 3, and 4 (the three suns) combine cleanly in any order, layer 0 stays
sparse and peaceful for half an hour alone, and layer 5 completes the world.
"""
from music_theme import (
    Piece, REED, GLASS, WHISTLE, BOX, HUM, BRONZE, PLUCK, BOW,
    SUB_PAD, CHOIR_PAD, FELT, MARIMBA, CHIME, WATER_HARP, BRASS_GEAR, WIND_FLUTE,
    MUSIC_TITLE, MUSIC_ISLAND, MUSIC_UNDERWOOD, MUSIC_STILL_SEA, MUSIC_DRIFT,
    MUSIC_WORKS, MUSIC_HUSH, MUSIC_RIND, MUSIC_EMBER, MUSIC_NURSERY, MUSIC_OBSIDIAN,
    EIGHT_NOTES, EIGHT_INSTS, SEVEN_NOTES, bass_of, voice_chord, nearest_in,
)


def title():
    """Title screen: a music box in a cathedral.

    Layer 0: sparse music box fragments of the seven-note F#m11 melody over soft
    nocturnal felt chords and breathing glass, with generous silence between phrases.
    Layer 1: quiet distant closed-mouth hum and gentle plucked echoes.
    """
    p = Piece(MUSIC_TITLE, beat_ms=760.0, beats_per_bar=4, on=0x01, fade_ms=2600, lead_ms=100.0)
    t0 = p.track(24)
    t1 = p.track(24)

    chords = [
        "F#m7", "F#m11", "Dmaj7", "Dmaj7", "Bm9", "A6", "F#m11", "F#m7",
        "F#m7", "Aadd9", "Bm7", "Dmaj9", "A69", "C#m7", "F#m11", "F#m7",
        "Dmaj7", "Bm9", "F#m11", "A6", "Bm11", "C#m7", "F#m11", "F#m7",
    ]
    prev = None
    for bar, ch in enumerate(chords):
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 54, 69, 3, prev)
        prev = vo
        if bar % 2 == 0:
            t0.play(FELT, at + p.jitter(20), p.bar_ms(1.85), bass_of(ch, 42, 53), p.v(74))
            for k, n in enumerate(vo):
                t0.play(FELT, at + k * 140 + p.jitter(15), p.bar_ms(1.6), n, p.v(56 - k * 4))
        if bar % 4 == 0:
            t0.play(SUB_PAD, at, p.bar_ms(3.7), bass_of(ch, 38, 49), p.v(64))
        if bar in (2, 10, 18):
            t0.play(GLASS, at + p.beat * 1.5, p.bar_ms(2.2), vo[-1] + 12, p.v(52))

    phrase1 = [
        (1.0, 2.0, 69), (2.0, 2.2, 73), (3.0, 2.8, 78), (4.25, 2.0, 76),
        (5.0, 3.0, 71), (6.5, 2.2, 66),
    ]
    for bar_f, dur_b, pitch in phrase1:
        t0.play(BOX, p.bar_ms(bar_f) + p.jitter(14), dur_b * p.beat, pitch, p.v(88))
    t0.play(BRONZE, p.bar_ms(6.0), p.bar_ms(2.0), 54, p.v(72))

    phrase2 = [
        (9.5, 2.0, 69), (10.5, 2.0, 73), (11.25, 2.5, 76), (12.0, 2.8, 78),
        (13.0, 2.2, 73), (13.75, 2.8, 71), (14.5, 3.2, 66),
    ]
    for bar_f, dur_b, pitch in phrase2:
        t0.play(BOX, p.bar_ms(bar_f) + p.jitter(14), dur_b * p.beat, pitch, p.v(82))

    phrase3 = [
        (17.5, 2.2, 73), (18.5, 2.5, 71), (19.5, 2.4, 69), (20.75, 2.6, 66),
    ]
    for bar_f, dur_b, pitch in phrase3:
        t0.play(CHIME, p.bar_ms(bar_f) + p.jitter(16), dur_b * p.beat, pitch + 12, p.v(64))

    hum_line = [
        (2.0, 1.8, 69), (4.0, 2.0, 71), (6.0, 2.0, 66),
        (10.0, 1.8, 73), (12.0, 2.0, 71), (14.0, 2.2, 69),
        (18.0, 2.0, 71), (20.0, 2.4, 66),
    ]
    for bar_f, dur_bar, pitch in hum_line:
        t1.play(HUM, p.bar_ms(bar_f), p.bar_ms(dur_bar * 0.9), pitch, p.v(68))
    for bar in (1, 5, 9, 13, 17, 21):
        vo = voice_chord(chords[bar], 61, 76, 3)
        for k, n in enumerate(vo):
            t1.play(PLUCK, p.bar_ms(bar) + (k + 1) * p.beat * 0.75, p.beat * 1.6, n, p.v(64))
    return p


def island():
    """The Island: dusk then night, nine synchronized layers (32 bars = 97.3 s).

    Layer 0: alone at dusk/night (sparse felt chords, wide open sky).
    Layers 1..7: one voice added for each lit world below (reed, glass, whistle,
      music box, hum, bronze bell, lullaby pluck), all inhabiting F#m11 / A69.
    Layer 8: the eighth voice (low bowed D3) entering beneath everything,
      transforming the nocturnal F#m11 sky into warm Dmaj13 morning.
    """
    p = Piece(MUSIC_ISLAND, beat_ms=760.0, beats_per_bar=4, on=0x01, fade_ms=2800)
    layers = [p.track(32) for _ in range(9)]

    # Stationary-feeling modal sky over F#m11 / A69 so D3 underneath turns every bar radiant.
    grid = [
        "F#m11", "F#m11", "A69",   "A69",
        "F#m7",  "Aadd9", "F#m11", "F#m7",
        "F#m11", "A6",    "F#m11", "A69",
        "F#m7",  "Aadd9", "F#m11", "F#m11",
    ]

    # Layer 0: Island alone at dusk/night—very spacious felt and faint sea breath.
    prev = None
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 54, 69, 3, prev)
        prev = vo
        if bar % 2 == 0:
            layers[0].play(FELT, at + p.jitter(22), p.bar_ms(1.85), vo[0], p.v(64))
            layers[0].play(FELT, at + p.beat * 1.5 + p.jitter(22), p.bar_ms(1.5), vo[2], p.v(52))
        if bar % 4 == 0:
            layers[0].play(SUB_PAD, at, p.bar_ms(3.4), 42 if bar % 8 == 0 else 45, p.v(56))

    # Layer 1 (Underwood — Gardener: soft wood reed, A4 centered).
    for bar in (1, 5, 9, 13, 17, 21, 25, 29):
        notes = [(0.0, 2.4, 69), (2.5, 2.8, 71 if bar % 8 == 1 else 66)]
        for off, dur, pitch in notes:
            layers[1].play(REED, p.bar_ms(bar) + off * p.beat, dur * p.beat, pitch, p.v(64))

    # Layer 2 (Still Sea — Diver: long water glass, C#5 / E5).
    for bar in (2, 6, 10, 14, 18, 22, 26, 30):
        pitch = 73 if bar % 4 == 2 else 76
        layers[2].play(GLASS, p.bar_ms(bar) + p.beat * 0.5, p.bar_ms(2.1), pitch, p.v(58))

    # Layer 3 (Drift — Kite Flyer: high airy whistle, F#5).
    for bar in (3, 11, 19, 27):
        layers[3].play(WHISTLE, p.bar_ms(bar) + p.beat * 0.5, p.beat * 2.8, 78, p.v(58))
        layers[3].play(WHISTLE, p.bar_ms(bar + 1) + p.beat * 0.25, p.beat * 2.2, 76, p.v(50))

    # Layer 4 (Works — Machinist: delicate music box, E5 / C#5).
    for bar in range(32):
        if bar % 4 in (0, 2):
            at = p.bar_ms(bar)
            seq = [(0.5, 76), (2.0, 73), (3.0, 69)] if bar % 4 == 0 else [(1.0, 73), (2.5, 76)]
            for off, pitch in seq:
                layers[4].play(BOX, at + off * p.beat + p.jitter(14), p.beat * 1.4, pitch, p.v(62))

    # Layer 5 (Hush — Singer: closed-mouth hummed voice, B4 aching turn).
    for bar in (4, 12, 20, 28):
        layers[5].play(HUM, p.bar_ms(bar), p.bar_ms(1.7), 71, p.v(64))
        layers[5].play(HUM, p.bar_ms(bar + 2), p.bar_ms(1.4), 69, p.v(54))

    # Layer 6 (Ember — Smith: deep bronze bell, F#3).
    for bar in range(0, 32, 4):
        layers[6].play(BRONZE, p.bar_ms(bar), p.bar_ms(3.0), 54, p.v(72))

    # Layer 7 (Nursery — Grandmother: warm plucked lullaby, F#4).
    for bar in range(32):
        if bar % 2 == 1:
            at = p.bar_ms(bar)
            layers[7].play(PLUCK, at + p.beat * 0.5 + p.jitter(12), p.beat * 1.8, 66, p.v(64))
            layers[7].play(PLUCK, at + p.beat * 2.0 + p.jitter(12), p.beat * 1.8, 69, p.v(58))
            layers[7].play(PLUCK, at + p.beat * 3.0 + p.jitter(12), p.beat * 1.8, 66, p.v(54))

    # Layer 8 (The Eighth: low bowed D3 — turns the whole F#m11 island into Dmaj13).
    for bar in range(0, 32, 4):
        layers[8].play(BOW, p.bar_ms(bar), p.bar_ms(3.6), 50, p.v(84, 0.04))
        if bar % 8 == 4:
            layers[8].play(BOW, p.bar_ms(bar + 2), p.bar_ms(1.8), 45, p.v(68, 0.04))
    return p


def underwood():
    """Underwood (Gardener, soft wood reed, A4): 6 synchronized layers."""
    p = Piece(MUSIC_UNDERWOOD, beat_ms=720.0, beats_per_bar=4, on=0x01, fade_ms=2400)
    l0 = p.track(32)
    l1 = p.track(32)
    l2 = p.track(32)
    l3 = p.track(48)
    l4 = p.track(32)
    l5 = p.track(32)

    grid = [
        "F#m7", "F#m11", "Dmaj7", "Dmaj7",
        "Bm9",  "A6",    "Eadd9", "C#m7",
        "F#m7", "Aadd9", "Bm7",   "Dmaj9",
        "A69",  "Bm11",  "F#m11", "F#m7",
    ]

    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        if bar % 4 == 0:
            l0.play(SUB_PAD, at, p.bar_ms(3.5), bass_of(ch, 38, 49), p.v(76, 0.05))
        if bar in (1, 6, 11, 17, 22, 27):
            note = nearest_in([69, 66, 71, 69, 64, 66][(bar // 5) % 6], ch)
            l0.play(FELT, at + p.beat * 1.5 + p.jitter(24), p.bar_ms(1.6), note, p.v(68, 0.08))
        if bar in (3, 13, 19, 29):
            note = nearest_in(73 if bar % 2 else 71, ch)
            l0.play(MARIMBA, at + p.beat * 2.5 + p.jitter(20), p.beat * 1.4, note, p.v(60, 0.08))

    prev = None
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 54, 69, 3, prev)
        prev = vo
        if bar % 2 == 0:
            l1.play(FELT, at + p.jitter(18), p.bar_ms(1.85), bass_of(ch, 42, 53), p.v(72))
            for k, n in enumerate(vo):
                l1.play(FELT, at + k * 130 + p.jitter(16), p.bar_ms(1.7), n, p.v(54 - k * 3))
        if bar % 4 in (1, 3):
            b0, b1, b2 = nearest_in(66, ch), nearest_in(69, ch), nearest_in(73, ch)
            l1.play(MARIMBA, at + p.beat * 0.5 + p.jitter(15), p.beat * 0.9, b0, p.v(58))
            l1.play(MARIMBA, at + p.beat * 2.0 + p.jitter(15), p.beat * 0.9, b1, p.v(54))
            if bar % 8 == 3:
                l1.play(MARIMBA, at + p.beat * 3.0 + p.jitter(15), p.beat * 1.1, b2, p.v(50))

    reed_phrases = [
        (0.5, 2.8, 69), (1.5, 2.2, 71), (2.25, 3.6, 73), (3.5, 2.4, 69),
        (5.5, 2.4, 73), (6.5, 2.6, 71), (7.5, 2.8, 68),
        (9.5, 2.2, 69), (10.25, 2.6, 74), (11.25, 3.2, 73), (12.5, 2.4, 71),
        (14.0, 3.6, 69), (15.0, 3.2, 66),
        (16.5, 2.6, 69), (17.5, 2.4, 73), (18.5, 3.4, 76), (19.5, 2.6, 74),
        (21.0, 2.6, 73), (22.0, 2.4, 71), (23.0, 3.0, 69),
        (25.5, 2.4, 71), (26.5, 2.6, 73), (27.5, 3.4, 74), (28.5, 2.6, 73),
        (30.0, 3.2, 71), (31.0, 3.4, 66),
    ]
    for bar_f, dur_b, pitch in reed_phrases:
        l2.play(REED, p.bar_ms(bar_f) + p.jitter(16), dur_b * p.beat, pitch, p.v(82, 0.06))

    for bar in range(48):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        if bar % 3 == 1:
            hi = voice_chord(ch, 69, 85, 3)
            for k, n in enumerate(hi):
                l3.play(WATER_HARP, at + (k * 1.0 + 0.5) * p.beat + p.jitter(14), p.beat * 1.9, n, p.v(64 - k * 4))
        if bar % 4 == 2:
            glint = nearest_in(81 if (bar // 4) % 2 == 0 else 85, ch)
            l3.play(CHIME, at + p.beat * 2.5 + p.jitter(18), p.beat * 2.8, glint, p.v(56))
        if bar % 6 == 4:
            l3.play(GLASS, at + p.beat * 1.0, p.bar_ms(1.9), nearest_in(78, ch), p.v(54))

    prev4 = None
    for bar in range(0, 32, 2):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 57, 73, 3, prev4)
        prev4 = vo
        l4.play(SUB_PAD, at, p.bar_ms(1.95), bass_of(ch, 38, 49), p.v(76, 0.04))
        for k, n in enumerate(vo):
            l4.play(CHOIR_PAD, at + k * 90, p.bar_ms(1.9), n, p.v(62 - k * 4, 0.04))

    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 61, 76, 3)
        if bar % 2 == 0:
            l5.play(PLUCK, at + p.beat * 0.5 + p.jitter(12), p.beat * 1.8, vo[0], p.v(70))
            l5.play(PLUCK, at + p.beat * 2.0 + p.jitter(12), p.beat * 1.8, vo[1], p.v(66))
            l5.play(PLUCK, at + p.beat * 3.0 + p.jitter(12), p.beat * 2.2, vo[2], p.v(68))
        if bar in (2, 10, 18, 26):
            l5.play(BRONZE, at, p.bar_ms(2.5), bass_of(ch, 50, 61), p.v(72))
    crown = [
        (1.0, 3.0, 69), (2.0, 2.5, 73), (3.0, 3.5, 78), (4.25, 2.5, 76),
        (5.0, 3.8, 71), (6.5, 3.0, 69), (7.5, 3.0, 66),
        (17.0, 3.0, 69), (18.0, 2.5, 73), (19.0, 3.5, 78), (20.0, 2.8, 76),
        (21.0, 3.2, 73), (22.0, 3.6, 71), (23.5, 4.0, 66),
    ]
    for bar_f, dur_b, pitch in crown:
        l5.play(GLASS, p.bar_ms(bar_f), dur_b * p.beat, pitch, p.v(66, 0.05))
        l5.play(WHISTLE, p.bar_ms(bar_f) + 80, dur_b * p.beat * 0.85, pitch, p.v(56, 0.06))
    return p


def still_sea():
    """The Still Sea (Diver, glass & water, C#5): 6 synchronized layers in slow 6/4 tide."""
    p = Piece(MUSIC_STILL_SEA, beat_ms=680.0, beats_per_bar=6, on=0x01, fade_ms=2600)
    l0 = p.track(24)                 # 97.9 s
    l1 = p.track(24)
    l2 = p.track(24)
    l3 = p.track(36)                 # 146.9 s (drifts against 24)
    l4 = p.track(24)
    l5 = p.track(24)

    grid = [
        "Bm9",  "Bm11", "Dmaj9", "A69",
        "F#m11","Em9",  "Gmaj9", "A6",
        "Bm9",  "F#m11","Dmaj7", "Aadd9",
    ]

    # Layer 0: deep subterranean sea breath + rare water droplets.
    for bar in range(24):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        if bar % 3 == 0:
            l0.play(SUB_PAD, at, p.bar_ms(2.7), bass_of(ch, 36, 47), p.v(76, 0.04))
        if bar in (1, 5, 10, 14, 19, 22):
            l0.play(WATER_HARP, at + p.beat * 2.0 + p.jitter(20), p.beat * 3.0, nearest_in(73, ch), p.v(62))

    # Layer 1: rolling liquid harp ripples (sparse, ocean-sway 6/4).
    for bar in range(24):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 57, 74, 4)
        if bar % 2 == 0:
            for k, n in enumerate(vo[:3]):
                l1.play(WATER_HARP, at + k * p.beat * 1.5 + p.jitter(16), p.beat * 2.6, n, p.v(64 - k * 4))
        else:
            l1.play(FELT, at + p.beat * 0.5, p.bar_ms(0.9), bass_of(ch, 42, 53), p.v(62))
            l1.play(FELT, at + p.beat * 3.0, p.bar_ms(0.85), vo[-1], p.v(52))

    # Layer 2 (Sun 1): Diver's long luminous water glass (C#5 centered).
    glass_line = [
        (0.25, 1.5, 73), (2.0, 1.8, 76), (4.0, 1.6, 71), (6.0, 1.8, 74), (8.0, 1.6, 73),
        (10.0, 1.6, 69), (12.25, 1.7, 73), (14.0, 1.8, 78), (16.0, 1.8, 76),
        (18.0, 1.7, 71), (20.0, 1.8, 73), (22.0, 1.8, 69),
    ]
    for bar_f, dur_bar, pitch in glass_line:
        l2.play(GLASS, p.bar_ms(bar_f), p.bar_ms(dur_bar), pitch, p.v(76, 0.05))

    # Layer 3 (Sun 2, 36 bars): sunbeams refracting through azurite water.
    for bar in range(36):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        if bar % 3 == 1:
            hi = voice_chord(ch, 73, 88, 3)
            for k, n in enumerate(hi):
                l3.play(CHIME, at + (1.0 + k * 1.5) * p.beat + p.jitter(18), p.beat * 3.2, n, p.v(58 - k * 4))
        if bar % 4 == 2:
            l3.play(WIND_FLUTE, at + p.beat * 2.0, p.beat * 4.5, nearest_in(78, ch), p.v(56))

    # Layer 4 (Sun 3): deep cathedral sea glow + slow bronze submerged bells.
    prev4 = None
    for bar in range(0, 24, 2):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 54, 71, 3, prev4)
        prev4 = vo
        for k, n in enumerate(vo):
            l4.play(CHOIR_PAD, at + k * 110, p.bar_ms(1.9), n, p.v(58 - k * 4, 0.04))
        if bar % 4 == 0:
            l4.play(BRONZE, at, p.bar_ms(2.6), bass_of(ch, 47, 58), p.v(68))

    # Layer 5 (Heart): soaring ocean hymn—Diver's glass + warm hum + deep ripples.
    hymn = [
        (0.5, 4.5, 73), (1.5, 4.0, 78), (2.5, 4.5, 76), (3.5, 4.5, 73),
        (4.5, 5.0, 71), (6.0, 5.0, 74), (7.5, 5.0, 73),
        (12.5, 4.5, 73), (13.5, 4.0, 78), (14.5, 4.5, 81), (15.5, 4.5, 78),
        (16.5, 5.0, 76), (18.0, 5.5, 73), (20.0, 5.5, 71),
    ]
    for bar_f, dur_b, pitch in hymn:
        l5.play(HUM, p.bar_ms(bar_f), dur_b * p.beat, pitch - 12 if pitch > 76 else pitch, p.v(68))
        l5.play(GLASS, p.bar_ms(bar_f) + 120, dur_b * p.beat * 1.1, pitch, p.v(62))
    return p


def drift():
    """The Drift (Kite Flyer, high whistle, F#5): 6 synchronized layers in buoyant 5/4."""
    p = Piece(MUSIC_DRIFT, beat_ms=640.0, beats_per_bar=5, on=0x01, fade_ms=2400)
    l0 = p.track(32)                 # 102.4 s
    l1 = p.track(32)
    l2 = p.track(32)
    l3 = p.track(48)                 # 153.6 s
    l4 = p.track(32)
    l5 = p.track(32)

    grid = [
        "A69",   "Dmaj9", "F#m11", "A69",
        "Bm11",  "Dmaj9", "Esus2", "Aadd9",
        "F#m11", "Dmaj9", "A69",   "Bm9",
        "Dmaj7", "A69",   "F#m11", "A69",
    ]

    # Layer 0: vast airy suspension—high sparse glass over distant cloud breath.
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        if bar % 4 == 0:
            l0.play(SUB_PAD, at, p.bar_ms(3.4), bass_of(ch, 42, 53), p.v(66))
        if bar in (1, 5, 9, 14, 18, 23, 28):
            l0.play(GLASS, at + p.beat * 1.5, p.bar_ms(1.8), nearest_in(78, ch), p.v(58))

    # Layer 1: open buoyant 5/4 (3+2) felt & plucked chords.
    prev = None
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 57, 74, 3, prev)
        prev = vo
        if bar % 2 == 0:
            l1.play(FELT, at + p.jitter(14), p.beat * 3.0, vo[0], p.v(64))
            l1.play(PLUCK, at + p.beat * 3.0 + p.jitter(12), p.beat * 2.2, vo[1], p.v(60))
            l1.play(PLUCK, at + p.beat * 4.0 + p.jitter(12), p.beat * 2.0, vo[2], p.v(56))

    # Layer 2 (Sun 1): Kite Flyer's high breath whistle soaring above the clouds.
    whistle_phrases = [
        (0.6, 3.0, 78), (1.6, 2.5, 76), (2.4, 3.8, 73), (3.8, 2.6, 76),
        (5.4, 3.2, 81), (6.4, 2.8, 78), (7.6, 3.2, 76),
        (9.6, 2.8, 78), (10.6, 2.6, 76), (11.6, 3.6, 71), (13.2, 3.0, 73),
        (16.6, 3.0, 78), (17.6, 2.8, 81), (18.6, 3.6, 78), (19.8, 2.8, 76),
        (21.4, 3.4, 74), (22.6, 2.8, 73), (24.0, 3.6, 78), (26.0, 3.6, 76),
        (28.0, 4.0, 73), (29.5, 3.8, 71),
    ]
    for bar_f, dur_b, pitch in whistle_phrases:
        l2.play(WHISTLE, p.bar_ms(bar_f) + p.jitter(16), dur_b * p.beat, pitch, p.v(76, 0.06))

    # Layer 3 (Sun 2, 48 bars): wind chimes and music-box stardust in open air.
    for bar in range(48):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        if bar % 3 == 0:
            hi = voice_chord(ch, 74, 88, 3)
            for k, n in enumerate(hi):
                l3.play(CHIME, at + (0.5 + k * 1.5) * p.beat + p.jitter(16), p.beat * 2.5, n, p.v(56 - k * 4))
        if bar % 5 == 2:
            l3.play(BOX, at + p.beat * 3.0, p.beat * 2.0, nearest_in(81, ch), p.v(58))

    # Layer 4 (Sun 3): sunlit high cloud choir & hollow wind flute.
    prev4 = None
    for bar in range(0, 32, 2):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 61, 76, 3, prev4)
        prev4 = vo
        for k, n in enumerate(vo):
            l4.play(CHOIR_PAD, at + k * 80, p.bar_ms(1.9), n, p.v(58 - k * 3, 0.04))
        if bar % 4 == 2:
            l4.play(WIND_FLUTE, at + p.beat, p.bar_ms(1.5), vo[-1], p.v(58))

    # Layer 5 (Heart): soaring sky duet—whistle, luminous glass, and rising fifths.
    for bar in range(0, 32, 2):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 64, 78, 3)
        l5.play(WATER_HARP, at + p.beat * 0.5, p.beat * 2.5, vo[0], p.v(64))
        l5.play(WATER_HARP, at + p.beat * 2.0, p.beat * 2.5, vo[1], p.v(62))
        l5.play(WATER_HARP, at + p.beat * 3.5, p.beat * 2.8, vo[2], p.v(66))
        if bar % 8 == 0:
            l5.play(GLASS, at, p.bar_ms(2.5), 78, p.v(68))
        elif bar % 8 == 4:
            l5.play(GLASS, at, p.bar_ms(2.5), 76, p.v(64))
    return p


def works():
    """The Works (Machinist, music box, E5): 6 synchronized layers of breathing clockwork."""
    p = Piece(MUSIC_WORKS, beat_ms=620.0, beats_per_bar=4, on=0x01, fade_ms=2200)
    l0 = p.track(32)                 # 79.4 s
    l1 = p.track(32)
    l2 = p.track(32)
    l3 = p.track(48)                 # 119.0 s
    l4 = p.track(32)
    l5 = p.track(32)

    grid = [
        "F#m7",  "C#m7", "A6",   "Eadd9",
        "Bm9",   "F#m11","Dmaj7","C#m7",
        "F#m7",  "Aadd9","Bm7",  "Eadd9",
        "Dmaj9", "A69",  "Bm11", "F#m7",
    ]

    # Layer 0: dormant brass hall—quiet distant gear breath and single music-box tines.
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        if bar % 4 == 0:
            l0.play(BRASS_GEAR, at, p.bar_ms(1.5), bass_of(ch, 42, 53), p.v(66, 0.05))
        if bar in (1, 5, 10, 14, 18, 23, 27, 30):
            l0.play(BOX, at + p.beat * 2.0 + p.jitter(10), p.beat * 1.8, nearest_in(76, ch), p.v(64))

    # Layer 1: delicate interlocking small gears (music box + marimba, lots of space).
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 61, 76, 3)
        if bar % 2 == 0:
            l1.play(MARIMBA, at, p.beat * 0.8, vo[0], p.v(58))
            l1.play(BOX, at + p.beat * 1.5, p.beat * 1.1, vo[2], p.v(64))
            l1.play(MARIMBA, at + p.beat * 2.5, p.beat * 0.8, vo[1], p.v(54))
        elif bar % 4 == 1:
            l1.play(BOX, at + p.beat * 1.0, p.beat * 1.4, vo[1] + 12, p.v(56))

    # Layer 2 (Sun 1): Machinist's music-box theme unfolding with crisp grace.
    box_mel = [
        (0.5, 1.5, 76), (1.0, 1.5, 73), (1.5, 2.0, 69), (2.25, 1.8, 73), (3.0, 2.5, 76),
        (4.5, 1.5, 74), (5.0, 1.8, 71), (5.75, 2.2, 69), (6.5, 2.4, 73),
        (8.5, 1.5, 76), (9.0, 1.5, 78), (9.5, 2.0, 76), (10.25, 2.0, 73), (11.0, 2.8, 71),
        (12.5, 2.0, 74), (13.25, 2.0, 73), (14.0, 2.4, 71), (15.0, 2.8, 69),
        (16.5, 1.5, 76), (17.0, 1.5, 73), (17.5, 2.0, 78), (18.5, 2.2, 76), (19.5, 2.4, 71),
        (21.0, 2.0, 73), (22.0, 2.0, 74), (23.0, 2.5, 76),
        (25.0, 2.0, 78), (26.0, 2.0, 76), (27.0, 2.2, 73), (28.5, 2.4, 71), (30.0, 3.0, 66),
    ]
    for bar_f, dur_b, pitch in box_mel:
        l2.play(BOX, p.bar_ms(bar_f) + p.jitter(8), dur_b * p.beat, pitch, p.v(80, 0.05))

    # Layer 3 (Sun 2, 48 bars): meshing brass-gear and plucked counterpoint.
    for bar in range(48):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 54, 71, 3)
        if bar % 3 == 0:
            l3.play(BRASS_GEAR, at, p.beat * 2.2, vo[0], p.v(64))
            l3.play(PLUCK, at + p.beat * 2.0, p.beat * 1.4, vo[2], p.v(62))
        if bar % 4 == 2:
            l3.play(CHIME, at + p.beat * 3.0, p.beat * 2.2, vo[-1] + 12, p.v(56))

    # Layer 4 (Sun 3): warm citrine cathedral glow + bronze hour-tolls.
    prev4 = None
    for bar in range(0, 32, 2):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 57, 73, 3, prev4)
        prev4 = vo
        l4.play(SUB_PAD, at, p.bar_ms(1.9), bass_of(ch, 38, 49), p.v(72))
        for k, n in enumerate(vo):
            l4.play(CHOIR_PAD, at + k * 70, p.bar_ms(1.85), n, p.v(58 - k * 4))
        if bar % 8 == 0:
            l4.play(BRONZE, at, p.bar_ms(2.4), bass_of(ch, 50, 61), p.v(70))

    # Layer 5 (Heart): complete living clockwork—reed + sparkling music box + chime halo.
    for bar in range(32):
        ch = grid[bar % 16]
        at = p.bar_ms(bar)
        if bar % 2 == 1:
            hi = voice_chord(ch, 69, 85, 3)
            for k, n in enumerate(hi):
                l5.play(CHIME, at + k * p.beat * 1.0 + p.beat * 0.5, p.beat * 1.8, n, p.v(60 - k * 4))
        if bar % 4 == 0:
            l5.play(REED, at + p.beat, p.bar_ms(1.6), nearest_in(69, ch), p.v(68))
    return p


def hush():
    """The Hush (Singer, closed-mouth hum, B4): nearly without music so the player's
    bells and the cathedral echo ARE the music."""
    p = Piece(MUSIC_HUSH, beat_ms=880.0, beats_per_bar=4, on=0x01, fade_ms=3200)
    l0 = p.track(32)                 # 112.6 s
    l1 = p.track(32)
    l2 = p.track(32)
    l3 = p.track(32)
    l4 = p.track(32)
    l5 = p.track(32)

    # Layer 0: almost pure silence—one quiet hummed sigh every 10 bars (~35 s).
    for bar, pitch in [(2, 71), (12, 66), (23, 69)]:
        l0.play(HUM, p.bar_ms(bar), p.bar_ms(1.6), pitch, p.v(46, 0.04))

    # Layer 1: distant faint glass harmonic every ~28 s.
    for bar, pitch in [(5, 73), (15, 78), (25, 71)]:
        l1.play(GLASS, p.bar_ms(bar), p.bar_ms(2.0), pitch, p.v(42, 0.04))

    # Layers 2, 3, 4 (three suns): whispered resonant halos in F#m11, mostly silence.
    for bar, pitch in [(3, 54), (19, 54)]:
        l2.play(SUB_PAD, p.bar_ms(bar), p.bar_ms(2.8), pitch - 12, p.v(52))
        l2.play(CHOIR_PAD, p.bar_ms(bar + 0.5), p.bar_ms(2.2), pitch + 12, p.v(44))
    for bar, pitch in [(8, 76), (24, 73)]:
        l3.play(GLASS, p.bar_ms(bar), p.bar_ms(2.5), pitch, p.v(48))
        l3.play(CHIME, p.bar_ms(bar + 1), p.bar_ms(1.8), pitch + 12, p.v(40))
    for bar, pitch in [(13, 69), (28, 71)]:
        l4.play(CHOIR_PAD, p.bar_ms(bar), p.bar_ms(2.6), pitch, p.v(48))
        l4.play(HUM, p.bar_ms(bar + 0.5), p.bar_ms(2.0), pitch, p.v(52))

    # Layer 5 (Heart): Singer's slow hushed seven-note melody floating in the cathedral.
    notes = [(1, 69), (5, 73), (9, 78), (13, 76), (17, 71), (22, 54), (26, 66)]
    for bar, pitch in notes:
        inst = BRONZE if pitch == 54 else HUM
        l5.play(inst, p.bar_ms(bar), p.bar_ms(2.2), pitch, p.v(64, 0.04))
    return p


def rind():
    """The Rind: cold, high, wide crystal dome approaching the top (6 layers)."""
    p = Piece(MUSIC_RIND, beat_ms=820.0, beats_per_bar=4, on=0x01, fade_ms=2800)
    l0 = p.track(24)                 # 78.7 s
    l1 = p.track(24)
    l2 = p.track(24)
    l3 = p.track(36)
    l4 = p.track(24)
    l5 = p.track(24)

    grid = ["F#5", "D5", "A5", "B5", "F#m11", "Dmaj9", "A69", "F#m7",
            "Bm11", "Dmaj9", "A69", "F#m11"]

    # Layer 0: cold high crystal glints over vast empty space.
    for bar in range(24):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        if bar % 4 == 0:
            l0.play(GLASS, at, p.bar_ms(2.6), nearest_in(85, ch), p.v(54))
        if bar in (2, 7, 13, 19):
            l0.play(CHIME, at + p.beat * 2.0, p.bar_ms(1.8), nearest_in(90, ch), p.v(50))

    # Layer 1: wide open tenth/twelfth felt intervals.
    for bar in range(0, 24, 2):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        b = bass_of(ch, 42, 53)
        l1.play(FELT, at, p.bar_ms(1.8), b, p.v(62))
        l1.play(FELT, at + p.beat * 1.5, p.bar_ms(1.6), b + 19, p.v(54))

    # Layer 2: hollow distant wind flute calling across the dome.
    for bar, pitch in [(1, 78), (5, 76), (9, 73), (13, 71), (17, 73), (21, 69)]:
        l2.play(WIND_FLUTE, p.bar_ms(bar), p.bar_ms(2.0), pitch, p.v(66))

    # Layer 3 (36 bars): high falling crystal snow sparkles.
    for bar in range(36):
        ch = grid[bar % 12]
        if bar % 3 == 1:
            at = p.bar_ms(bar)
            l3.play(CHIME, at + p.beat, p.beat * 2.6, nearest_in(88, ch), p.v(52))
            l3.play(CHIME, at + p.beat * 2.5, p.beat * 2.8, nearest_in(81, ch), p.v(48))

    # Layer 4: cold cathedral choir swell.
    for bar in range(0, 24, 3):
        ch = grid[bar % 12]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 61, 78, 3)
        for k, n in enumerate(vo):
            l4.play(CHOIR_PAD, at + k * 100, p.bar_ms(2.7), n, p.v(56 - k * 4))

    # Layer 5: solemn low bowed D3 & F#3 entering under the crystal shell.
    for bar in range(0, 24, 4):
        pitch = 50 if bar % 8 == 0 else 54
        l5.play(BOW, p.bar_ms(bar), p.bar_ms(3.5), pitch, p.v(78, 0.04))
        l5.play(HUM, p.bar_ms(bar + 1), p.bar_ms(2.4), 71 if bar % 8 == 0 else 69, p.v(58))
    return p


def ember():
    """The Ember (hidden geode 1 — Smith, low bronze bells, F#3): short 3-layer piece."""
    p = Piece(MUSIC_EMBER, beat_ms=760.0, beats_per_bar=4, on=0x01, fade_ms=2200, gain=1.22)
    l0, l1, l2 = p.track(16), p.track(16), p.track(16)  # 48.6 s
    grid = ["F#m7", "Dmaj7", "Bm9", "F#m11", "A6", "Bm7", "Dmaj9", "F#m7"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        if bar % 2 == 0:
            l0.play(SUB_PAD, at, p.bar_ms(1.9), bass_of(ch, 38, 49), p.v(74))
        if bar % 4 == 0:
            l0.play(BRONZE, at, p.bar_ms(3.2), 54 if bar % 8 == 0 else 50, p.v(82))
        if bar % 2 == 1:
            vo = voice_chord(ch, 54, 69, 3)
            l1.play(BRASS_GEAR, at + p.beat * 0.5, p.bar_ms(1.2), vo[0], p.v(64))
            l1.play(FELT, at + p.beat * 2.0, p.bar_ms(1.3), vo[2], p.v(58))
        if bar % 2 == 0:
            vo = voice_chord(ch, 61, 76, 3)
            for k, n in enumerate(vo):
                l2.play(CHOIR_PAD, at + k * 80, p.bar_ms(1.8), n, p.v(56 - k * 4))
        if bar in (1, 5, 9, 13):
            l2.play(BRONZE, at + p.beat, p.bar_ms(2.6), nearest_in(66, ch), p.v(70))
    return p


def nursery():
    """The Nursery (hidden geode 2 — Grandmother, plucked lullaby, F#4): short 3-layer piece."""
    p = Piece(MUSIC_NURSERY, beat_ms=700.0, beats_per_bar=6, on=0x01, fade_ms=2200, gain=1.30)
    l0, l1, l2 = p.track(16), p.track(16), p.track(16)  # 67.2 s
    grid = ["F#m11", "Dmaj9", "A69", "Bm9", "F#m7", "Dmaj7", "Aadd9", "F#m11"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 57, 73, 3)
        # Layer 0: gentle rocking plucked lullaby.
        l0.play(PLUCK, at + p.jitter(12), p.beat * 2.6, bass_of(ch, 45, 56), p.v(68))
        l0.play(PLUCK, at + p.beat * 2.0 + p.jitter(12), p.beat * 2.2, vo[0], p.v(62))
        l0.play(PLUCK, at + p.beat * 3.0 + p.jitter(12), p.beat * 2.4, vo[1], p.v(60))
        if bar % 2 == 0:
            l0.play(PLUCK, at + p.beat * 5.0 + p.jitter(12), p.beat * 1.8, vo[2], p.v(56))
        # Layer 1: warm felt blanket and music-box sparkle.
        if bar % 2 == 0:
            l1.play(FELT, at, p.bar_ms(1.8), bass_of(ch, 42, 53), p.v(64))
            l1.play(BOX, at + p.beat * 3.0, p.beat * 2.5, vo[-1] + 12, p.v(58))
        # Layer 2: tender closed-mouth hum rocking over the lullaby.
        if bar % 2 == 0:
            mel = [66, 69, 73, 71, 69, 74, 73, 66][(bar // 2) % 8]
            l2.play(HUM, at + p.beat * 0.5, p.bar_ms(1.5), mel, p.v(68))
    return p


def obsidian():
    """The Obsidian (hidden geode 3 — low bowed string, D3): short 3-layer piece."""
    p = Piece(MUSIC_OBSIDIAN, beat_ms=800.0, beats_per_bar=4, on=0x01, fade_ms=2400)
    l0, l1, l2 = p.track(16), p.track(16), p.track(16)  # 51.2 s
    grid = ["Dmaj9", "F#m11", "Bm9", "Dmaj9", "A69", "Dmaj7", "F#m11", "Dmaj9"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        # Layer 0: lone low bowed string, very simple.
        if bar % 2 == 0:
            l0.play(BOW, at, p.bar_ms(1.9), bass_of(ch, 45, 56), p.v(78, 0.04))
        # Layer 1: sparse dark-glass reflections.
        if bar in (1, 3, 6, 9, 11, 14):
            l1.play(FELT, at + p.beat, p.bar_ms(1.6), nearest_in(69, ch), p.v(62))
            l1.play(GLASS, at + p.beat * 2.5, p.bar_ms(1.9), nearest_in(73, ch), p.v(56))
        # Layer 2: warm memory of the seven-note melody meeting D3.
        if bar % 2 == 0:
            mel = [69, 73, 78, 76, 71, 66, 69, 66][(bar // 2) % 8]
            l2.play(REED if bar < 8 else HUM, at + p.beat * 0.5, p.bar_ms(1.6), mel, p.v(66))
    return p


def all_worlds():
    """Return all 11 world music pieces."""
    return [
        title(), island(), underwood(), still_sea(), drift(),
        works(), hush(), rind(), ember(), nursery(), obsidian(),
    ]
