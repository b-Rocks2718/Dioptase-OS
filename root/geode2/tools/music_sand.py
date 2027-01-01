"""Sandbox music and musical moments for GEODE 2.

Original compositions written specifically for the endless sandbox (Surface,
Hollow, Edge, combat, guardians, and milestone figures). None of the story's
melodies or pieces are reused here. Every world piece is a short, self-contained
one-shot statement (~60-72 s) with a memorable melody and generous breathing
silences so it never nags across hours of play.
"""
from music_theme import (
    Piece, Moment, REED, GLASS, WHISTLE, BOX, HUM, BRONZE, PLUCK, BOW,
    SUB_PAD, CHOIR_PAD, FELT, MARIMBA, CHIME, WATER_HARP, BRASS_GEAR, WIND_FLUTE,
    MUSIC_SAND_MORNING, MUSIC_SAND_DAY, MUSIC_SAND_EVENING, MUSIC_SAND_NIGHT,
    MUSIC_SAND_CAVE, MUSIC_SAND_DEEP, MUSIC_SAND_WATER, MUSIC_SAND_HIGH,
    MUSIC_SAND_HOLLOW_GLOW, MUSIC_SAND_HOLLOW_EMBER, MUSIC_SAND_HOLLOW_BELL,
    MUSIC_SAND_EDGE, MUSIC_SAND_FIGHT, MUSIC_SAND_GUARD_SURFACE,
    MUSIC_SAND_GUARD_HOLLOW, MUSIC_SAND_ECLIPSE,
    MOMENT_SAND_HEART, MOMENT_SAND_GATE, MOMENT_SAND_STAR, MOMENT_SAND_RECIPE,
    MOMENT_SAND_SLEEP, MOMENT_SAND_WAKE,
)


def _arpeggio(track, inst, at_ms, step_ms, dur_ms, notes, vel, jitter_fn=None):
    """Lay down a gentle broken chord with optional micro-timing jitter."""
    for idx, pitch in enumerate(notes):
        off = jitter_fn() if jitter_fn else 0.0
        track.play(inst, at_ms + idx * step_ms + off, dur_ms, pitch, vel - idx * 3)


def _melody(track, p, inst, events, gain=1.0, jitter=14.0):
    """Place a list of (bar_pos, dur_beats, pitch, vel) melodic notes."""
    for bar_pos, dur_b, pitch, vel in events:
        at = p.bar_ms(bar_pos) + (p.jitter(jitter) if jitter > 0 else 0.0)
        track.play(inst, at, dur_b * p.beat, pitch, p.v(vel * gain, 0.05))


# ---------------------------------------------------------------------------
# 1. Surface world moods (morning, day, evening, night, caves, deep, water, high)
# ---------------------------------------------------------------------------

def sand_morning():
    """Surface morning: G Lydian sunrise in 3/4, dewy pluck and open wind flute (~60.5 s)."""
    p = Piece(MUSIC_SAND_MORNING, beat_ms=560.0, beats_per_bar=3, on=0x01, fade_ms=1600, lead_ms=200.0)
    t = p.track(36, again_bars=None)

    # Harmonic ground: gentle felt & plucked open voicings over 36 bars (A - B - A' - coda).
    chords = [
        # A: 0..11 (Gmaj7 - A/G - Em9 - D6)
        (0,  (55, 62, 66)), (2,  (55, 64, 69)), (4,  (52, 59, 66)), (6,  (50, 57, 66)),
        (8,  (48, 55, 64)), (10, (50, 57, 64)),
        # B: 12..21 (Em9 - Cmaj9 - Gmaj7 - Dadd9 - A7sus4)
        (12, (52, 59, 67)), (14, (48, 55, 62)), (16, (55, 62, 66)), (18, (50, 57, 64)),
        (20, (57, 64, 69)),
        # A': 22..31
        (22, (55, 62, 66)), (24, (55, 64, 69)), (26, (52, 59, 66)), (28, (50, 57, 66)),
        (30, (48, 55, 64)),
        # Coda: 32..35
        (32, (55, 62, 66)), (34, (55, 62, 69)),
    ]
    for bar, vo in chords:
        at = p.bar_ms(bar)
        t.play(FELT, at + p.jitter(16), p.bar_ms(1.9), vo[0], p.v(64))
        _arpeggio(t, PLUCK, at + p.beat * 0.5, p.beat * 0.75, p.beat * 2.2,
                  (vo[1], vo[2], vo[1] + 12), p.v(58), lambda: p.jitter(12))

    # Dewy sunrise flute melody: memorable rising Lydian turn G4-B4-D5-C#5-B4.
    flute_a = [
        (1.0, 1.8, 67, 74), (1.67, 1.2, 71, 70), (2.0, 2.5, 74, 78),
        (3.0, 1.6, 73, 72), (3.67, 2.6, 71, 74),
        (5.0, 1.6, 69, 68), (5.67, 1.2, 71, 70), (6.0, 2.4, 74, 76),
        (7.0, 1.6, 78, 72), (7.67, 1.4, 76, 68), (8.33, 2.8, 74, 70),
        (10.0, 1.8, 71, 66), (10.67, 1.6, 69, 64), (11.33, 2.4, 67, 66),
    ]
    _melody(t, p, WIND_FLUTE, flute_a)

    # B section: light expands with high chime glints and warm reed answer.
    reed_b = [
        (13.0, 2.4, 71, 66), (14.0, 2.4, 67, 64), (15.0, 2.0, 69, 66),
        (16.0, 2.8, 74, 70), (17.33, 2.2, 73, 66), (18.33, 3.0, 71, 68),
        (20.0, 2.4, 69, 62),
    ]
    _melody(t, p, REED, reed_b)
    for bar, pitch in ((12.5, 83), (14.5, 79), (16.5, 86), (18.5, 81), (20.5, 85)):
        t.play(CHIME, p.bar_ms(bar) + p.jitter(14), p.beat * 2.5, pitch, p.v(48))

    # A' return: softer, higher shimmer, then breathing morning stillness.
    flute_a2 = [
        (23.0, 1.8, 67, 70), (23.67, 1.2, 71, 68), (24.0, 2.6, 74, 74),
        (25.0, 1.8, 73, 68), (25.67, 2.6, 71, 70),
        (27.0, 2.0, 69, 64), (28.0, 2.6, 66, 62), (29.33, 2.4, 67, 64),
        (31.0, 3.2, 71, 58), (33.0, 4.2, 74, 54),
    ]
    _melody(t, p, WIND_FLUTE, flute_a2)
    t.play(CHIME, p.bar_ms(33.5), p.bar_ms(2.2), 79, p.v(46))
    return p


def sand_day():
    """Surface open day: warm C major / A minor walking stride, reed and pluck (~71.7 s)."""
    p = Piece(MUSIC_SAND_DAY, beat_ms=640.0, beats_per_bar=4, on=0x01, fade_ms=1800, lead_ms=200.0)
    t = p.track(28, again_bars=None)

    # Open pastoral progression with breathing gaps (bars 8, 17, 25 leave room for wind).
    beds = [
        (0,  48, (60, 64, 67)), (2,  53, (60, 64, 69)), (4,  57, (60, 64, 71)), (6,  55, (59, 64, 67)),
        (9,  50, (60, 65, 69)), (11, 53, (60, 64, 69)), (13, 48, (60, 67, 71)), (15, 55, (62, 67, 71)),
        (18, 48, (60, 64, 67)), (20, 53, (60, 64, 69)), (22, 57, (60, 64, 67)), (24, 55, (62, 67, 71)),
        (26, 48, (60, 67, 72)),
    ]
    for bar, bass, vo in beds:
        at = p.bar_ms(bar)
        t.play(FELT, at + p.jitter(18), p.bar_ms(1.85), bass, p.v(68))
        for k, n in enumerate(vo):
            t.play(PLUCK, at + (k + 0.5) * p.beat + p.jitter(14), p.beat * 1.9, n, p.v(56 - k * 3))
        if bar in (0, 4, 9, 13, 18, 22):
            t.play(MARIMBA, at + p.beat * 2.0, p.beat * 0.9, vo[0], p.v(52))
            t.play(MARIMBA, at + p.beat * 3.0, p.beat * 0.9, vo[1], p.v(46))

    # Main pastoral reed theme: open, memorable, unhurried.
    mel_1 = [
        (0.5, 1.4, 64, 74), (1.0, 1.6, 67, 76), (1.5, 1.6, 69, 78), (2.0, 2.8, 72, 82),
        (3.0, 1.4, 71, 74), (3.5, 1.6, 69, 72), (4.0, 2.6, 67, 76), (5.0, 2.2, 64, 68),
        (6.0, 1.5, 62, 68), (6.5, 1.6, 64, 72), (7.0, 2.8, 67, 74),
    ]
    _melody(t, p, REED, mel_1)

    # Middle sunny conversation between wind flute and plucked harp.
    flute_mid = [
        (9.5, 1.8, 69, 70), (10.25, 1.5, 72, 72), (11.0, 2.4, 76, 76),
        (12.0, 1.8, 74, 72), (12.75, 1.6, 72, 70), (13.5, 2.8, 71, 72),
        (15.0, 2.0, 67, 68), (15.75, 2.6, 69, 66),
    ]
    _melody(t, p, WIND_FLUTE, flute_mid)

    # Final quiet return of the walking tune, settling on C5.
    mel_2 = [
        (18.5, 1.5, 64, 70), (19.0, 1.6, 67, 72), (19.5, 1.6, 69, 74), (20.0, 2.8, 72, 78),
        (21.0, 1.6, 74, 74), (21.5, 1.8, 72, 72), (22.25, 2.6, 69, 70),
        (23.5, 2.4, 67, 66), (24.5, 2.6, 64, 62), (26.0, 3.8, 72, 58),
    ]
    _melody(t, p, REED, mel_2)
    t.play(CHIME, p.bar_ms(26.25), p.bar_ms(1.6), 79, p.v(46))
    return p


def sand_evening():
    """Surface evening: golden Eb major / C minor dusk in 6/4, warm hum and bow (~67.0 s)."""
    p = Piece(MUSIC_SAND_EVENING, beat_ms=620.0, beats_per_bar=6, on=0x01, fade_ms=2000, lead_ms=240.0)
    t = p.track(18, again_bars=None)

    # Warm dusk harmonic tide.
    chords = [
        (0,  51, (58, 63, 67)), (2,  48, (58, 62, 67)), (4,  44, (56, 60, 67)), (6,  46, (58, 62, 65)),
        (8,  41, (56, 60, 63)), (10, 51, (58, 63, 67)), (12, 48, (58, 62, 67)), (14, 44, (56, 60, 63)),
        (16, 51, (58, 63, 67)),
    ]
    for bar, bass, vo in chords:
        at = p.bar_ms(bar)
        t.play(BOW, at, p.bar_ms(1.85), bass, p.v(72))
        t.play(FELT, at + p.beat * 0.5 + p.jitter(16), p.bar_ms(1.5), vo[0], p.v(62))
        t.play(FELT, at + p.beat * 2.0 + p.jitter(16), p.bar_ms(1.3), vo[1], p.v(56))
        t.play(FELT, at + p.beat * 3.5 + p.jitter(16), p.bar_ms(1.1), vo[2], p.v(52))

    # Closed-mouth vocal melody arching gently downward with the sun.
    hum_mel = [
        (0.5, 2.8, 70, 74), (1.0, 2.2, 67, 72), (1.5, 2.4, 65, 70), (2.0, 4.2, 63, 74),
        (3.5, 2.2, 65, 68), (4.0, 2.6, 67, 74), (4.5, 2.4, 70, 76), (5.0, 2.4, 72, 74),
        (5.5, 3.6, 70, 72), (6.5, 3.2, 67, 66),
        (8.25, 2.6, 68, 70), (8.75, 2.4, 67, 68), (9.25, 2.6, 65, 66), (10.0, 4.4, 63, 70),
        (12.25, 2.8, 70, 68), (12.75, 2.4, 67, 66), (13.33, 2.6, 65, 64),
        (14.25, 3.2, 62, 62), (15.25, 4.6, 63, 60),
    ]
    _melody(t, p, HUM, hum_mel)

    # Distant twilight glass shimmer over the second half.
    for bar, pitch in ((10.0, 75), (12.5, 74), (14.5, 72), (16.0, 75)):
        t.play(GLASS, p.bar_ms(bar), p.bar_ms(1.8), pitch, p.v(46))
    return p


def sand_night():
    """Surface starlit night: spacious A Dorian music box and glass over dark quiet (~68.6 s)."""
    p = Piece(MUSIC_SAND_NIGHT, beat_ms=780.0, beats_per_bar=4, on=0x01, fade_ms=2200, gain=1.24, lead_ms=240.0)
    t = p.track(22, again_bars=None)

    # Very sparse nocturnal floor so monsters and night wind remain clearly audible.
    for bar, bass in ((0, 45), (4, 43), (8, 40), (12, 45), (16, 42), (19, 45)):
        t.play(SUB_PAD, p.bar_ms(bar), p.bar_ms(3.2), bass, p.v(56))
    for bar, vo in ((1, (57, 64)), (5, (55, 62)), (9, (52, 59)), (13, (57, 64)), (17, (54, 62)), (20, (57, 64))):
        t.play(FELT, p.bar_ms(bar) + p.jitter(20), p.bar_ms(2.2), vo[0], p.v(54))
        t.play(FELT, p.bar_ms(bar) + p.beat * 1.5 + p.jitter(20), p.bar_ms(1.9), vo[1], p.v(48))

    # Fragile starlight music box motif with wide silent gaps.
    box_mel = [
        (0.5, 1.8, 76, 74), (1.25, 1.8, 74, 70), (2.0, 2.2, 71, 72), (2.75, 2.6, 69, 68),
        (5.5, 1.8, 72, 70), (6.25, 2.0, 71, 68), (7.0, 2.4, 67, 66), (7.75, 2.8, 69, 64),
        (11.0, 1.8, 78, 70), (11.75, 1.8, 76, 68), (12.5, 2.2, 74, 70),
        (13.25, 2.4, 71, 66), (14.25, 3.0, 69, 64),
        (17.5, 2.0, 76, 62), (18.5, 2.4, 71, 58), (19.75, 3.2, 69, 54),
    ]
    _melody(t, p, BOX, box_mel)

    for bar, pitch in ((3.0, 76), (8.5, 74), (14.5, 71), (20.0, 76)):
        t.play(GLASS, p.bar_ms(bar), p.bar_ms(2.3), pitch, p.v(44))
    return p


def sand_cave():
    """Upper caves: D Dorian 5/4 echoing marimba drops and hollow wind flute (~66.0 s)."""
    p = Piece(MUSIC_SAND_CAVE, beat_ms=660.0, beats_per_bar=5, on=0x01, fade_ms=2000, lead_ms=200.0)
    t = p.track(20, again_bars=None)

    # Echoing mineral marimba & water-harp calls with spacious stone pauses.
    drops = [
        (0,  (62, 69, 65, 64)), (2,  (60, 67, 64, 62)), (4,  (57, 64, 62, 60)),
        (7,  (62, 67, 69, 65)), (9,  (59, 67, 64, 62)), (12, (62, 69, 72, 69)),
        (14, (60, 67, 65, 62)), (17, (62, 69, 65, 62)),
    ]
    for bar, seq in drops:
        at = p.bar_ms(bar)
        for k, pitch in enumerate(seq):
            t.play(MARIMBA, at + k * p.beat * 1.15 + p.jitter(14), p.beat * 1.2, pitch, p.v(64 - k * 4))
        if bar in (2, 7, 12, 17):
            t.play(WATER_HARP, at + p.beat * 2.5, p.beat * 2.8, seq[1] + 12, p.v(50))

    # Hollow subterranean wind flute melody answering from deeper in the tunnel.
    flute = [
        (1.2, 2.4, 74, 68), (1.8, 2.2, 72, 64), (2.4, 3.0, 69, 66),
        (5.0, 2.6, 65, 64), (5.6, 2.2, 67, 66), (6.2, 3.4, 69, 68),
        (10.0, 2.4, 76, 66), (10.6, 2.2, 74, 64), (11.2, 3.2, 72, 66), (12.0, 3.4, 69, 64),
        (15.2, 2.6, 67, 60), (16.0, 3.0, 65, 58), (17.0, 4.0, 62, 56),
    ]
    _melody(t, p, WIND_FLUTE, flute)

    for bar, bass in ((0, 50), (5, 45), (10, 48), (15, 50)):
        t.play(BOW, p.bar_ms(bar), p.bar_ms(2.2), bass, p.v(54))
    for bar, pitch in ((3.6, 81), (8.6, 79), (13.6, 84), (18.4, 74)):
        t.play(CHIME, p.bar_ms(bar), p.beat * 2.6, pitch, p.v(46))
    return p


def sand_deep():
    """Deep caves (below y 24): stark C# Phrygian bow and distant bronze (~61.9 s)."""
    p = Piece(MUSIC_SAND_DEEP, beat_ms=860.0, beats_per_bar=4, on=0x01, fade_ms=2400, lead_ms=280.0)
    t = p.track(18, again_bars=None)

    # Slow subterranean pressure: solitary bow phrases and rare deep bronze tolls.
    bow_line = [
        (0.0, 3.6, 49, 76), (1.0, 2.8, 50, 72), (2.0, 3.6, 56, 74), (3.25, 3.2, 54, 68),
        (4.5, 3.8, 52, 66), (6.0, 3.6, 49, 70),
        (9.0, 3.4, 56, 72), (10.0, 3.0, 57, 74), (11.0, 3.6, 54, 70),
        (12.25, 3.4, 50, 68), (13.5, 4.0, 49, 72),
        (15.5, 4.5, 49, 58),
    ]
    _melody(t, p, BOW, bow_line, jitter=8.0)

    for bar, pitch in ((0, 49), (6, 44), (11, 49), (15, 49)):
        t.play(BRONZE, p.bar_ms(bar), p.bar_ms(2.6), pitch, p.v(68))
    for bar, bass in ((2, 37), (9, 38), (14, 37)):
        t.play(SUB_PAD, p.bar_ms(bar), p.bar_ms(3.2), bass, p.v(58))
    # Tiny distant crystal seam glints in the dark.
    for bar, pitch in ((3.5, 80), (7.25, 81), (8.0, 76), (12.75, 80), (16.5, 73)):
        t.play(CHIME, p.bar_ms(bar), p.beat * 2.4, pitch, p.v(46))
    return p


def sand_water():
    """Sea and underwater: buoyant F Lydian 6/4 tidal ripples, water harp and glass (~70.2 s)."""
    p = Piece(MUSIC_SAND_WATER, beat_ms=650.0, beats_per_bar=6, on=0x01, fade_ms=2200, lead_ms=200.0)
    t = p.track(18, again_bars=None)

    tides = [
        (0,  41, (57, 64, 67, 72)), (2,  43, (59, 64, 67, 74)), (4,  45, (60, 64, 69, 72)),
        (6,  40, (59, 64, 67, 71)), (8,  48, (60, 67, 71, 74)), (10, 41, (57, 64, 67, 72)),
        (12, 43, (59, 64, 67, 74)), (14, 41, (57, 60, 67, 72)), (16, 41, (57, 64, 69, 72)),
    ]
    for bar, bass, vo in tides:
        at = p.bar_ms(bar)
        t.play(SUB_PAD, at, p.bar_ms(1.5), bass, p.v(64))
        _arpeggio(t, WATER_HARP, at + p.beat * 0.5, p.beat * 1.15, p.beat * 1.3, vo[:3], p.v(62), lambda: p.jitter(14))
        t.play(PLUCK, at + p.beat * 4.0 + p.jitter(14), p.beat * 1.8, vo[3], p.v(56))

    # Undulating sea melody on glass and gentle hum.
    glass_mel = [
        (0.5, 3.0, 65, 68), (1.0, 2.8, 72, 70), (1.5, 2.6, 71, 66), (2.25, 3.4, 67, 64),
        (3.25, 3.6, 69, 68),
        (6.25, 2.8, 72, 68), (6.75, 2.6, 74, 70), (7.33, 3.2, 76, 72), (8.25, 3.6, 72, 68),
        (9.25, 3.2, 71, 64), (10.25, 3.8, 69, 66),
        (13.5, 3.2, 72, 62), (14.5, 3.4, 67, 58), (15.75, 4.2, 65, 56),
    ]
    _melody(t, p, GLASS, glass_mel, jitter=10.0)
    for bar, pitch in ((4.0, 69), (8.5, 67), (12.0, 71), (15.0, 65)):
        t.play(HUM, p.bar_ms(bar), p.bar_ms(1.6), pitch, p.v(56))
    return p


def sand_high():
    """High rocks, white crown, drifts: airy Bb Lydian 5/4 whistle and chimes (~63.8 s)."""
    p = Piece(MUSIC_SAND_HIGH, beat_ms=580.0, beats_per_bar=5, on=0x01, fade_ms=2000, gain=1.28, lead_ms=180.0)
    t = p.track(22, again_bars=None)

    # Open wind-swept harmonic pillars.
    sky = [
        (0,  (58, 65, 70)), (3,  (60, 67, 72)), (6,  (55, 62, 69)), (9,  (53, 60, 67)),
        (12, (58, 65, 70)), (15, (63, 70, 74)), (18, (58, 65, 70)), (20, (58, 65, 72)),
    ]
    for bar, vo in sky:
        at = p.bar_ms(bar)
        t.play(CHOIR_PAD, at, p.bar_ms(2.0), vo[0], p.v(56))
        t.play(FELT, at + 120, p.bar_ms(2.0), vo[2], p.v(54))
        _arpeggio(t, PLUCK, at + p.beat, p.beat * 0.9, p.beat * 1.8,
                  (vo[1], vo[2], vo[1] + 12), p.v(60), lambda: p.jitter(10))

    # Crisp high breath whistle soaring over the abyss.
    whistle_mel = [
        (1.0, 2.2, 77, 72), (1.6, 1.8, 76, 68), (2.0, 2.8, 74, 72),
        (3.2, 2.0, 70, 66), (3.8, 2.8, 72, 70),
        (6.4, 2.2, 77, 72), (7.0, 2.0, 79, 74), (7.6, 2.4, 81, 70), (8.4, 3.2, 77, 68),
        (12.6, 2.2, 76, 68), (13.2, 2.4, 74, 70), (14.0, 3.0, 72, 66),
        (16.2, 2.6, 77, 66), (17.2, 2.8, 74, 62), (18.6, 3.6, 70, 58),
    ]
    _melody(t, p, WHISTLE, whistle_mel)

    for bar, pitch in ((2.4, 86), (5.2, 84), (9.4, 81), (13.6, 86), (17.6, 82), (20.4, 86)):
        t.play(CHIME, p.bar_ms(bar) + p.jitter(12), p.beat * 2.6, pitch, p.v(50))
    return p


# ---------------------------------------------------------------------------
# 2. The Hollow (three distinct moods) and the Edge
# ---------------------------------------------------------------------------

def sand_hollow_glow():
    """Hollow mood 1 (glow forest, frost grotto): luminous E Lydian / C#m9 shimmer (~63.4 s)."""
    p = Piece(MUSIC_SAND_HOLLOW_GLOW, beat_ms=720.0, beats_per_bar=4, on=0x01, fade_ms=2200, lead_ms=220.0)
    t = p.track(22, again_bars=None)

    chords = [
        (0,  49, (61, 64, 68, 71)), (3,  45, (57, 64, 68, 73)), (6,  52, (64, 68, 71, 75)),
        (9,  47, (59, 66, 68, 71)), (12, 44, (56, 63, 66, 71)), (15, 49, (61, 64, 68, 75)),
        (18, 45, (57, 64, 68, 71)), (20, 49, (61, 68, 71, 75)),
    ]
    for bar, bass, vo in chords:
        at = p.bar_ms(bar)
        t.play(CHOIR_PAD, at, p.bar_ms(2.1), bass + 12, p.v(56))
        _arpeggio(t, WATER_HARP, at + p.beat * 0.5, p.beat * 0.9, p.beat * 1.2, vo[:3], p.v(60), lambda: p.jitter(12))
        t.play(PLUCK, at + p.beat * 3.2 + p.jitter(12), p.beat * 1.8, vo[3], p.v(54))

    # Hanging-vine melody in glass and warm hum.
    mel = [
        (0.75, 2.2, 71, 70), (1.5, 2.0, 75, 72), (2.25, 2.6, 78, 74),
        (3.25, 2.2, 76, 70), (4.0, 3.0, 73, 72),
        (6.5, 2.2, 68, 68), (7.25, 2.2, 71, 70), (8.0, 2.4, 75, 72), (8.75, 3.0, 73, 68),
        (12.5, 2.4, 71, 70), (13.25, 2.2, 70, 66), (14.0, 3.2, 71, 70),
        (16.25, 2.4, 75, 66), (17.25, 2.6, 73, 64), (18.5, 3.4, 71, 60), (20.25, 3.6, 68, 56),
    ]
    _melody(t, p, HUM, mel)
    for bar, pitch in ((2.25, 78), (5.0, 76), (9.5, 75), (14.5, 78), (19.5, 75)):
        t.play(GLASS, p.bar_ms(bar), p.bar_ms(2.2), pitch, p.v(46))
    for bar, pitch in ((1.0, 83), (4.5, 85), (7.75, 87), (13.0, 83), (17.5, 85)):
        t.play(CHIME, p.bar_ms(bar), p.beat * 2.4, pitch, p.v(46))
    return p


def sand_hollow_ember():
    """Hollow mood 2 (ember coast, bone plain): stark G Phrygian bronze and bow (~64.0 s)."""
    p = Piece(MUSIC_SAND_HOLLOW_EMBER, beat_ms=800.0, beats_per_bar=4, on=0x01, fade_ms=2200, lead_ms=240.0)
    t = p.track(20, again_bars=None)

    # Smoldering volcanic pulse: deep bronze, slow bow, muted ember brass.
    for bar, bass in ((0, 43), (4, 44), (8, 41), (12, 39), (16, 43)):
        at = p.bar_ms(bar)
        t.play(BRONZE, at, p.bar_ms(2.8), bass + 12, p.v(74))
        t.play(SUB_PAD, at + 80, p.bar_ms(3.5), bass, p.v(62))
        t.play(BRASS_GEAR, at + p.beat * 2.0, p.beat * 1.8, bass + 7, p.v(56))

    # Stark Phrygian reed lament over wide ash-filled pauses.
    reed_mel = [
        (1.0, 2.2, 67, 74), (1.75, 2.0, 68, 76), (2.5, 2.8, 74, 78),
        (3.5, 2.0, 72, 72), (4.25, 3.0, 70, 74),
        (6.5, 2.4, 68, 70), (7.25, 2.4, 67, 72), (8.25, 3.2, 65, 68),
        (11.0, 2.4, 67, 72), (11.75, 2.2, 70, 74), (12.5, 2.8, 68, 72),
        (13.5, 2.4, 65, 68), (14.5, 3.0, 62, 66),
        (16.5, 3.8, 67, 62),
    ]
    _melody(t, p, REED, reed_mel)

    for bar, pitch in ((2.0, 50), (6.0, 48), (10.0, 46), (14.0, 45), (17.5, 43)):
        t.play(BOW, p.bar_ms(bar), p.bar_ms(2.4), pitch, p.v(66))
    return p


def sand_hollow_bell():
    """Hollow mood 3 (bell canyon, old city): B Dorian singing stone bells and echo (~60.8 s)."""
    p = Piece(MUSIC_SAND_HOLLOW_BELL, beat_ms=760.0, beats_per_bar=4, on=0x01, fade_ms=2200, lead_ms=220.0)
    t = p.track(20, again_bars=None)

    # Bellstone call-and-response across huge echoing canyon silences.
    bells = [
        (0.0,  2.8, 59, 76), (0.75, 2.4, 66, 72), (1.5,  2.4, 64, 68), (2.25, 3.0, 62, 70),
        (3.25, 3.2, 57, 66),
        (6.0,  2.8, 59, 74), (6.75, 2.4, 61, 70), (7.5,  2.8, 62, 72), (8.5,  3.2, 57, 68),
        (9.5,  3.4, 54, 70),
        (13.0, 2.8, 59, 70), (13.75, 2.4, 66, 68), (14.5, 2.6, 64, 64), (15.5, 3.4, 61, 62),
        (17.0, 4.0, 59, 60),
    ]
    _melody(t, p, BRONZE, bells, jitter=8.0)

    # High canyon chimes answering each bell phrase an octave above.
    echoes = [
        (2.5, 2.0, 78, 54), (3.0, 2.0, 76, 50), (3.75, 2.4, 74, 48),
        (8.75, 2.0, 73, 52), (9.25, 2.2, 74, 50), (10.0, 2.6, 78, 48),
        (15.75, 2.4, 76, 48), (16.5, 2.8, 71, 46),
    ]
    _melody(t, p, CHIME, echoes)

    # Distant stone-city hum and reed sustain underneath.
    for bar, pitch in ((1.0, 62), (5.0, 61), (10.5, 62), (14.0, 64), (17.25, 59)):
        t.play(HUM, p.bar_ms(bar), p.bar_ms(2.2), pitch, p.v(60))
    for bar, pitch in ((4.0, 57), (11.5, 59), (16.5, 54)):
        t.play(FELT, p.bar_ms(bar), p.bar_ms(2.4), pitch, p.v(56))
    return p


def sand_edge():
    """The Edge: floating fragments in black starlight around the dark star, D#m9 / F# Lydian (~61.9 s)."""
    p = Piece(MUSIC_SAND_EDGE, beat_ms=860.0, beats_per_bar=4, on=0x01, fade_ms=2600, lead_ms=260.0)
    t = p.track(18, again_bars=None)

    # Deep motionless void pedal.
    for bar, bass in ((0, 39), (5, 35), (10, 42), (14, 39)):
        t.play(SUB_PAD, p.bar_ms(bar), p.bar_ms(4.2), bass, p.v(58))
    for bar, pitch in ((1, 51), (6, 47), (11, 49), (15, 51)):
        t.play(BOW, p.bar_ms(bar), p.bar_ms(3.0), pitch, p.v(64))

    # Suspended crystalline memory fragments (music box + beating glass).
    box_frag = [
        (0.5, 2.2, 73, 72), (1.25, 2.2, 70, 68), (2.0, 2.6, 68, 70), (2.75, 3.0, 66, 66),
        (6.25, 2.2, 70, 68), (7.0, 2.2, 73, 70), (7.75, 2.6, 75, 72), (8.5, 2.8, 77, 68),
        (9.5, 3.2, 73, 64),
        (12.25, 2.4, 70, 64), (13.0, 2.6, 68, 62), (14.0, 3.0, 66, 60), (15.25, 3.6, 63, 56),
    ]
    _melody(t, p, BOX, box_frag, jitter=16.0)

    for bar, pitch in ((3.25, 75), (8.0, 78), (13.5, 73), (16.0, 75)):
        t.play(GLASS, p.bar_ms(bar), p.bar_ms(2.3), pitch, p.v(46))
    for bar, pitch in ((4.5, 85), (10.5, 82), (15.75, 87)):
        t.play(CHIME, p.bar_ms(bar), p.beat * 2.4, pitch, p.v(44))
    return p


# ---------------------------------------------------------------------------
# 3. Combat and Guardian Music (layered, tight CPU budget)
# ---------------------------------------------------------------------------

def sand_fight():
    """Ordinary fight at night / danger: agile D minor, 2 layers (0 alert, 1 full fight)."""
    p = Piece(MUSIC_SAND_FIGHT, beat_ms=390.0, beats_per_bar=4, on=0x01, fade_ms=900, lead_ms=0.0)
    l0 = p.track(16, again_bars=0.0)   # 24.96 s loop
    l1 = p.track(16, again_bars=0.0)

    # 16-bar D minor progression with tension and forward drive.
    prog = [
        (50, (57, 62, 65)), (50, (57, 62, 64)), (46, (58, 62, 65)), (48, (55, 60, 64)),
        (50, (57, 62, 65)), (53, (57, 60, 65)), (46, (53, 58, 62)), (45, (52, 57, 61)),
        (50, (57, 62, 65)), (48, (55, 60, 67)), (46, (53, 58, 65)), (45, (52, 57, 64)),
        (55, (58, 62, 67)), (53, (57, 60, 65)), (52, (55, 58, 64)), (45, (52, 57, 61)),
    ]
    for bar, (bass, vo) in enumerate(prog):
        at = p.bar_ms(bar)
        # Layer 0 (alert): low bow heartbeat + taut marimba pulse + sparse felt shadow.
        l0.play(BOW, at, p.beat * 1.8, bass - 12 if bass >= 50 else bass, p.v(70))
        l0.play(MARIMBA, at, p.beat * 0.55, bass, p.v(64))
        l0.play(MARIMBA, at + p.beat * 1.5, p.beat * 0.5, vo[0], p.v(54))
        l0.play(MARIMBA, at + p.beat * 2.5, p.beat * 0.55, bass + 7, p.v(58))
        if bar % 2 == 0:
            l0.play(FELT, at + p.beat * 2.0, p.beat * 1.7, vo[1], p.v(50))
        # Layer 1 (active fight): brass gear drive + plucked offbeats + bronze hits.
        l1.play(BRASS_GEAR, at, p.beat * 0.9, bass, p.v(66))
        l1.play(BRASS_GEAR, at + p.beat * 2.0, p.beat * 0.9, vo[0], p.v(60))
        l1.play(PLUCK, at + p.beat * 1.0, p.beat * 0.7, vo[1], p.v(58))
        l1.play(PLUCK, at + p.beat * 3.0, p.beat * 0.7, vo[2], p.v(60))
        if bar % 4 == 0:
            l1.play(BRONZE, at, p.beat * 2.2, bass, p.v(68))

    # Active combat reed melody on Layer 1: crisp, agile, memorable.
    mel = [
        (0.0, 0.9, 62, 76), (0.25, 0.7, 65, 72), (0.5, 1.2, 69, 80), (1.0, 0.9, 67, 74),
        (1.25, 0.7, 65, 70), (1.5, 1.4, 64, 72),
        (2.0, 0.9, 65, 74), (2.25, 0.7, 62, 70), (2.5, 1.2, 58, 72), (3.0, 1.6, 60, 70),
        (4.0, 0.9, 62, 76), (4.25, 0.7, 65, 74), (4.5, 1.2, 69, 82), (5.0, 1.2, 72, 80),
        (5.5, 1.2, 69, 76), (6.0, 1.4, 65, 74), (7.0, 1.8, 64, 72),
        (8.0, 0.9, 69, 78), (8.25, 0.7, 70, 76), (8.5, 1.2, 72, 82), (9.0, 1.2, 67, 76),
        (10.0, 0.9, 65, 74), (10.25, 0.7, 67, 74), (10.5, 1.4, 69, 78), (11.25, 1.4, 64, 72),
        (12.0, 1.0, 67, 76), (12.5, 1.0, 70, 78), (13.0, 1.2, 69, 78), (13.5, 1.0, 65, 74),
        (14.0, 1.2, 64, 74), (14.5, 1.0, 62, 72), (15.0, 1.8, 61, 76),
    ]
    _melody(l1, p, REED, mel, jitter=6.0)
    return p


def sand_guard_surface():
    """Guardians of the Surface (Rootmother, Tidewyrm, Gale, Dynamo): E minor heroic, 3 layers."""
    p = Piece(MUSIC_SAND_GUARD_SURFACE, beat_ms=420.0, beats_per_bar=4, on=0x01, fade_ms=1400, gain=0.82, lead_ms=120.0)
    l0 = p.track(24, again_bars=0.0)   # 40.32 s loop
    l1 = p.track(24, again_bars=0.0)
    l2 = p.track(24, again_bars=0.0)

    prog = [
        # Part A (0..7)
        (40, (52, 59, 64)), (40, (52, 59, 62)), (48, (55, 60, 64)), (50, (57, 62, 66)),
        (40, (52, 59, 64)), (43, (55, 59, 62)), (47, (54, 59, 62)), (47, (54, 59, 63)),
        # Part B (8..15)
        (45, (52, 57, 60)), (48, (55, 60, 64)), (50, (57, 62, 66)), (40, (52, 59, 64)),
        (42, (54, 57, 61)), (43, (55, 59, 62)), (45, (52, 57, 64)), (47, (54, 59, 64)),
        # Part C (16..23)
        (40, (52, 59, 64)), (50, (57, 62, 66)), (48, (55, 60, 64)), (47, (54, 59, 62)),
        (45, (52, 57, 60)), (43, (55, 59, 62)), (42, (54, 57, 64)), (47, (54, 59, 63)),
    ]
    for bar, (bass, vo) in enumerate(prog):
        at = p.bar_ms(bar)
        # Layer 0 (Phase 1): bow foundation + earthen marimba pulse.
        l0.play(BOW, at, p.bar_ms(0.9), bass, p.v(76))
        l0.play(MARIMBA, at, p.beat * 0.65, vo[0], p.v(64))
        l0.play(MARIMBA, at + p.beat * 1.5, p.beat * 0.55, vo[1], p.v(56))
        l0.play(MARIMBA, at + p.beat * 2.5, p.beat * 0.6, vo[0], p.v(60))
        l0.play(MARIMBA, at + p.beat * 3.5, p.beat * 0.45, vo[2], p.v(52))
        # Layer 1 (Phase 2): brass gear march + surging pluck + bronze accents.
        l1.play(BRASS_GEAR, at, p.beat * 1.2, bass + 12, p.v(66))
        l1.play(BRASS_GEAR, at + p.beat * 2.0, p.beat * 1.0, vo[1], p.v(60))
        l1.play(PLUCK, at + p.beat * 0.5, p.beat * 0.8, vo[1], p.v(58))
        l1.play(PLUCK, at + p.beat * 1.5, p.beat * 0.8, vo[2], p.v(56))
        l1.play(PLUCK, at + p.beat * 2.5, p.beat * 0.8, vo[1] + 12, p.v(58))
        if bar % 4 == 0:
            l1.play(BRONZE, at, p.beat * 2.8, bass + 12, p.v(72))
        # Layer 2 (Phase 3): bright chimes + urgent felt harmonic lift.
        if bar % 2 == 0:
            l2.play(CHIME, at, p.beat * 1.4, vo[2] + 12, p.v(56))
            l2.play(CHIME, at + p.beat * 2.0, p.beat * 1.2, vo[1] + 12, p.v(50))

    # Layer 0 (Phase 1) heroic reed melody.
    mel_0 = [
        (0.0, 1.4, 64, 78), (0.5, 0.8, 67, 74), (0.75, 0.9, 71, 80), (1.0, 1.8, 69, 76),
        (1.5, 0.8, 66, 72), (1.75, 0.9, 67, 74), (2.0, 2.4, 64, 78), (3.0, 2.0, 66, 74),
        (4.0, 1.4, 64, 78), (4.5, 0.8, 67, 76), (4.75, 0.9, 71, 82), (5.0, 1.8, 74, 80),
        (5.5, 1.4, 71, 76), (6.0, 2.2, 69, 74), (7.0, 2.4, 66, 76),
        (8.0, 1.6, 69, 76), (8.5, 1.4, 72, 78), (9.0, 1.8, 71, 76), (9.5, 1.4, 67, 74),
        (10.0, 2.0, 66, 76), (10.75, 1.0, 69, 74), (11.0, 2.4, 71, 78),
        (12.0, 1.6, 73, 76), (12.5, 1.4, 74, 78), (13.0, 2.0, 71, 76),
        (14.0, 2.0, 69, 74), (15.0, 2.6, 71, 78),
        (16.0, 1.4, 76, 82), (16.5, 0.9, 74, 78), (16.75, 0.9, 71, 78), (17.0, 2.2, 74, 80),
        (18.0, 1.6, 72, 78), (18.5, 1.4, 71, 76), (19.0, 2.4, 69, 76),
        (20.0, 1.6, 67, 74), (20.5, 1.4, 69, 76), (21.0, 2.2, 71, 78),
        (22.0, 1.8, 69, 74), (23.0, 2.6, 66, 78),
    ]
    _melody(l0, p, REED, mel_0, jitter=6.0)

    # Layer 2 (Phase 3) soaring whistle & hum upper counter-melody.
    mel_2 = [
        (0.0, 2.0, 76, 70), (1.0, 2.0, 78, 72), (2.0, 2.6, 79, 74), (3.0, 2.4, 78, 70),
        (4.0, 2.0, 76, 72), (5.0, 2.2, 79, 76), (6.0, 2.4, 78, 72), (7.0, 2.4, 75, 72),
        (8.0, 2.2, 81, 72), (9.0, 2.2, 79, 72), (10.0, 2.4, 78, 74), (11.0, 2.6, 76, 72),
        (16.0, 2.4, 83, 74), (17.0, 2.2, 81, 72), (18.0, 2.4, 79, 74), (19.0, 2.4, 78, 70),
        (20.0, 2.2, 76, 70), (21.0, 2.2, 79, 74), (22.0, 2.2, 81, 72), (23.0, 2.6, 78, 74),
    ]
    _melody(l2, p, WHISTLE, mel_2, jitter=6.0)
    for bar, pitch in ((8, 69), (10, 66), (12, 69), (14, 71), (16, 71), (18, 67), (20, 69), (22, 71)):
        l2.play(HUM, p.bar_ms(bar), p.bar_ms(1.7), pitch, p.v(64))
    return p


def sand_guard_hollow():
    """Guardians of the Hollow (Carillon, Kilnheart, Prism, Umbra): C Phrygian-Dorian 6/4, 3 layers."""
    p = Piece(MUSIC_SAND_GUARD_HOLLOW, beat_ms=390.0, beats_per_bar=6, on=0x01, fade_ms=1400, gain=0.74, lead_ms=120.0)
    l0 = p.track(16, again_bars=0.0)   # 37.44 s loop
    l1 = p.track(16, again_bars=0.0)
    l2 = p.track(16, again_bars=0.0)

    prog = [
        (36, (48, 55, 60)), (37, (49, 56, 61)), (36, (48, 55, 63)), (43, (50, 55, 59)),
        (44, (51, 56, 60)), (41, (48, 53, 56)), (43, (50, 55, 58)), (36, (48, 55, 60)),
        (39, (51, 55, 58)), (37, (49, 56, 61)), (36, (48, 55, 63)), (46, (50, 53, 58)),
        (44, (51, 56, 60)), (41, (48, 53, 56)), (43, (50, 55, 59)), (36, (48, 55, 60)),
    ]
    for bar, (bass, vo) in enumerate(prog):
        at = p.bar_ms(bar)
        # Layer 0 (Phase 1): deep bronze downbeat + stalking 6/4 bow bass.
        l0.play(BOW, at, p.beat * 2.8, bass, p.v(78))
        l0.play(BOW, at + p.beat * 3.0, p.beat * 2.6, bass + 7, p.v(70))
        if bar % 2 == 0:
            l0.play(BRONZE, at, p.beat * 4.5, bass + 12, p.v(74))
        # Layer 1 (Phase 2): relentless 3+3 brass gear + 2+2+2 marimba cross-rhythm + dark felt.
        l1.play(BRASS_GEAR, at, p.beat * 1.4, vo[0], p.v(68))
        l1.play(BRASS_GEAR, at + p.beat * 3.0, p.beat * 1.4, vo[1], p.v(64))
        for k in (0, 2, 4):
            l1.play(MARIMBA, at + k * p.beat, p.beat * 0.65, vo[k // 2], p.v(62))
        l1.play(FELT, at + p.beat * 1.5, p.beat * 2.0, vo[2], p.v(56))
        # Layer 2 (Phase 3): piercing music box & chime crystal cascades + double bronze.
        for k in range(6):
            pitch = vo[k % 3] + (12 if k < 3 else 24)
            l2.play(BOX if k % 2 == 0 else CHIME, at + k * p.beat, p.beat * 0.85, pitch, p.v(54))
        if bar in (4, 8, 12, 14):
            l2.play(BRONZE, at + p.beat * 3.0, p.beat * 3.0, bass + 12, p.v(72))

    # Layer 0 haunting Hollow guardian melody on reed.
    mel_0 = [
        (0.0, 2.4, 72, 78), (0.5, 1.4, 73, 76), (0.83, 1.8, 67, 74),
        (1.33, 2.2, 65, 76), (1.83, 2.4, 63, 74),
        (2.5, 2.0, 67, 76), (3.0, 2.8, 62, 74), (3.67, 2.0, 63, 72),
        (4.0, 2.6, 68, 78), (4.5, 2.0, 67, 74), (5.0, 2.8, 65, 76), (5.67, 2.0, 63, 72),
        (6.0, 2.6, 62, 74), (6.5, 2.4, 67, 76), (7.0, 4.2, 60, 76),
        (8.0, 2.4, 70, 78), (8.5, 2.0, 72, 80), (9.0, 2.6, 73, 82), (9.5, 2.2, 70, 76),
        (10.0, 2.8, 72, 80), (10.67, 2.0, 67, 74), (11.17, 2.8, 65, 76),
        (12.0, 2.6, 68, 78), (12.5, 2.2, 70, 76), (13.0, 2.8, 72, 80),
        (14.0, 2.6, 71, 80), (14.5, 2.4, 67, 76), (15.0, 4.2, 72, 78),
    ]
    _melody(l0, p, REED, mel_0, jitter=6.0)

    # Layer 2 adds an impassioned closed-mouth hum counter-voice in the upper register.
    hum_2 = [
        (0.0, 4.2, 67, 68), (1.0, 4.2, 68, 70), (2.0, 4.2, 72, 72), (3.0, 4.2, 71, 70),
        (4.0, 4.2, 72, 72), (5.0, 4.2, 73, 70), (6.0, 4.2, 74, 72), (7.0, 4.2, 72, 68),
        (8.0, 4.2, 75, 72), (9.0, 4.2, 73, 72), (10.0, 4.2, 72, 74), (11.0, 4.2, 70, 70),
        (12.0, 4.2, 72, 72), (13.0, 4.2, 75, 74), (14.0, 4.2, 74, 74), (15.0, 4.2, 72, 72),
    ]
    _melody(l2, p, HUM, hum_2, jitter=6.0)
    return p


def sand_eclipse():
    """The Eclipse (the Edge final fight): B minor rising into radiant light, 3 layers."""
    p = Piece(MUSIC_SAND_ECLIPSE, beat_ms=410.0, beats_per_bar=4, on=0x01, fade_ms=1600, gain=0.72, lead_ms=120.0)
    l0 = p.track(24, again_bars=0.0)   # 39.36 s loop
    l1 = p.track(24, again_bars=0.0)
    l2 = p.track(24, again_bars=0.0)

    prog = [
        # Part 1: Dark Sun (0..7)
        (47, (54, 59, 62)), (43, (55, 59, 62)), (50, (57, 62, 66)), (45, (57, 61, 64)),
        (40, (52, 55, 59)), (47, (54, 59, 62)), (42, (54, 57, 61)), (42, (54, 58, 61)),
        # Part 2: Ring Turning (8..15)
        (43, (55, 59, 62)), (45, (57, 61, 64)), (47, (54, 59, 62)), (50, (57, 62, 66)),
        (40, (52, 55, 59)), (43, (55, 59, 62)), (45, (57, 61, 64)), (42, (54, 58, 61)),
        # Part 3: Breaking the Dark (16..23)
        (47, (54, 59, 66)), (45, (57, 61, 64)), (43, (55, 59, 66)), (50, (57, 62, 66)),
        (40, (52, 59, 64)), (42, (54, 57, 64)), (43, (55, 59, 66)), (45, (57, 61, 66)),
    ]
    for bar, (bass, vo) in enumerate(prog):
        at = p.bar_ms(bar)
        # Layer 0 (Phase 1): cosmic bow pedal, tolling bronze, open felt chords.
        l0.play(BOW, at, p.bar_ms(0.92), bass, p.v(78))
        l0.play(FELT, at, p.beat * 1.8, vo[0], p.v(58))
        l0.play(FELT, at + p.beat * 2.0, p.beat * 1.8, vo[2], p.v(54))
        if bar % 2 == 0:
            l0.play(BRONZE, at, p.beat * 3.4, bass + 12, p.v(74))
        # Layer 1 (Phase 2): brass gear pulse + marimba drive + cosmic pluck sweeps.
        l1.play(BRASS_GEAR, at, p.beat * 1.1, bass + 12, p.v(66))
        l1.play(BRASS_GEAR, at + p.beat * 2.0, p.beat * 1.1, vo[1], p.v(62))
        for k in range(4):
            l1.play(PLUCK if k % 2 == 0 else MARIMBA, at + k * p.beat, p.beat * 0.75, vo[k % 3] + (12 if k == 3 else 0), p.v(58))
        # Layer 2 (Phase 3): starlight chimes + soaring hum & whistle finale.
        if bar % 2 == 0:
            l2.play(CHIME, at, p.beat * 1.8, vo[2] + 12, p.v(58))
            l2.play(CHIME, at + p.beat * 2.0, p.beat * 1.6, vo[1] + 12, p.v(52))
        if bar in (0, 8, 16, 20):
            l2.play(BRONZE, at + p.beat * 2.0, p.beat * 2.6, bass + 12, p.v(68))

    # Layer 0 fate-theme on reed.
    mel_0 = [
        (0.0, 1.4, 71, 80), (0.5, 1.4, 74, 78), (1.0, 2.2, 78, 82), (1.75, 1.0, 79, 80),
        (2.0, 2.0, 78, 82), (2.75, 1.0, 76, 76), (3.0, 2.4, 73, 76),
        (4.0, 1.6, 71, 76), (4.5, 1.4, 74, 78), (5.0, 2.2, 71, 78),
        (6.0, 1.8, 69, 74), (7.0, 2.6, 70, 78),
        (8.0, 1.6, 71, 78), (8.5, 1.4, 73, 78), (9.0, 2.0, 74, 80), (9.5, 1.4, 76, 80),
        (10.0, 2.4, 78, 82), (11.0, 2.4, 74, 78),
        (12.0, 1.8, 76, 78), (12.5, 1.4, 74, 76), (13.0, 2.0, 71, 76),
        (14.0, 2.0, 73, 78), (15.0, 2.6, 70, 78),
        (16.0, 2.0, 78, 84), (16.75, 1.0, 79, 82), (17.0, 2.4, 81, 84),
        (18.0, 2.2, 79, 80), (19.0, 2.6, 78, 82),
        (20.0, 1.8, 76, 78), (21.0, 2.0, 74, 78), (22.0, 2.0, 76, 80), (23.0, 2.6, 73, 80),
    ]
    _melody(l0, p, REED, mel_0, jitter=6.0)

    # Layer 2 radiant upper finale (whistle + warm hum).
    mel_2 = [
        (0.0, 2.4, 83, 70), (1.0, 2.4, 79, 68), (2.0, 2.6, 81, 72), (3.0, 2.6, 76, 68),
        (8.0, 2.4, 79, 70), (9.0, 2.4, 81, 72), (10.0, 2.6, 83, 74), (11.0, 2.6, 86, 74),
        (16.0, 2.4, 86, 76), (17.0, 2.4, 85, 74), (18.0, 2.6, 83, 74), (19.0, 2.6, 86, 76),
        (20.0, 2.2, 83, 72), (21.0, 2.2, 81, 72), (22.0, 2.2, 83, 74), (23.0, 2.6, 85, 74),
    ]
    _melody(l2, p, WHISTLE, mel_2, jitter=6.0)
    for bar, pitch in ((0, 66), (4, 67), (8, 71), (12, 71), (16, 74), (18, 71), (20, 71), (22, 74)):
        l2.play(HUM, p.bar_ms(bar), p.bar_ms(1.8), pitch, p.v(64))
    return p


def all_sandbox_pieces():
    """Return all sandbox music pieces."""
    return [
        sand_morning(),
        sand_day(),
        sand_evening(),
        sand_night(),
        sand_cave(),
        sand_deep(),
        sand_water(),
        sand_high(),
        sand_hollow_glow(),
        sand_hollow_ember(),
        sand_hollow_bell(),
        sand_edge(),
        sand_fight(),
        sand_guard_surface(),
        sand_guard_hollow(),
        sand_eclipse(),
    ]


# ---------------------------------------------------------------------------
# 4. Sandbox Milestone Moments (short figures)
# ---------------------------------------------------------------------------

def moment_sand_heart():
    """A guardian's heart is won (5.2 s): bronze strike rising into radiant Gmaj9 triumph."""
    m = Moment(MOMENT_SAND_HEART, 5.2, duck=1600)
    m.play(BRONZE, 0.00, 3.2, 55, 96)                # G3 resonant bell
    m.play(BOW, 0.04, 4.4, 43, 88)                   # G2 deep warmth
    m.play(PLUCK, 0.08, 1.2, 67, 88)                 # G4
    m.play(PLUCK, 0.28, 1.2, 71, 90)                 # B4
    m.play(PLUCK, 0.50, 1.4, 74, 92)                 # D5
    m.play(REED, 0.72, 2.8, 78, 94)                  # F#5 luminous maj7 lift
    m.play(CHIME, 0.74, 2.2, 81, 74)                 # A5 9th shimmer
    m.play(HUM, 0.95, 3.2, 74, 80)                   # D5 warm chorus
    m.play(GLASS, 1.15, 3.4, 79, 82)                 # G5 crowning tonic
    m.play(BRONZE, 1.35, 3.4, 55, 84)                # second gentle G3 ring
    m.play(FELT, 1.40, 3.0, 62, 74)                  # D4
    m.play(FELT, 1.52, 2.9, 67, 72)                  # G4
    m.play(CHIME, 1.90, 2.4, 83, 64)                 # B5 sparkle
    m.play(CHIME, 2.30, 2.4, 86, 60)                 # D6 crown
    return m


def moment_sand_gate():
    """A world gate opens (4.6 s): ancient threshold breaking into luminous open doorway."""
    m = Moment(MOMENT_SAND_GATE, 4.6, duck=1800)
    m.play(BRONZE, 0.00, 3.6, 52, 100)               # E3 heavy stone-bronze threshold
    m.play(BOW, 0.05, 4.0, 40, 92)                   # E2 open deep fifth
    m.play(BOW, 0.30, 3.8, 47, 82)                   # B2
    m.play(GLASS, 0.45, 3.4, 64, 82)                 # E4 veil awakening
    m.play(GLASS, 0.80, 3.2, 71, 80)                 # B4
    m.play(CHOIR_PAD, 0.95, 3.2, 68, 78)             # G#4 major third light breaks through
    m.play(CHIME, 1.10, 2.4, 76, 74)                 # E5
    m.play(CHIME, 1.45, 2.4, 78, 72)                 # F#5
    m.play(CHIME, 1.80, 2.6, 83, 76)                 # B5 open sky beyond
    m.play(WHISTLE, 1.60, 2.4, 76, 66)               # airy invitation
    return m


def moment_sand_star():
    """The first star metal (3.8 s): metallic bronze ring and high celestial stardust."""
    m = Moment(MOMENT_SAND_STAR, 3.8, duck=2200)
    m.play(BRONZE, 0.00, 2.8, 54, 112)               # F#3 metallic discovery
    m.play(BOX, 0.04, 1.4, 78, 108)                  # F#5
    m.play(BOX, 0.24, 1.4, 85, 104)                  # C#6
    m.play(BOX, 0.46, 1.6, 80, 106)                  # G#5
    m.play(BOX, 0.68, 1.8, 82, 110)                  # A#5 radiant major 3rd
    m.play(GLASS, 0.68, 2.8, 73, 92)                 # C#5 shimmer
    m.play(CHIME, 0.94, 2.4, 90, 96)                 # F#6 high star glint
    m.play(FELT, 0.72, 2.6, 61, 84)                  # C#4 warm anchor
    m.play(CHIME, 1.35, 2.1, 85, 76)                 # C#6 echo
    return m


def moment_sand_recipe():
    """Something new can be made (1.3 s): bright, crisp three-note craft spark."""
    m = Moment(MOMENT_SAND_RECIPE, 1.3, duck=3600)
    m.play(MARIMBA, 0.00, 0.35, 72, 98)              # C5 tactile wood spark
    m.play(BOX, 0.02, 0.55, 72, 90)
    m.play(MARIMBA, 0.14, 0.38, 76, 100)             # E5
    m.play(BOX, 0.16, 0.60, 76, 94)
    m.play(BOX, 0.30, 0.85, 79, 102)                 # G5 inviting lift
    m.play(CHIME, 0.32, 0.85, 84, 74)                # C6 soft sparkle
    return m


def moment_sand_sleep():
    """Falling asleep (2.5 s): tender descending lullaby settling into night."""
    m = Moment(MOMENT_SAND_SLEEP, 2.5, duck=2400)
    m.play(FELT, 0.00, 1.8, 55, 82)                  # G3 warm bed
    m.play(PLUCK, 0.04, 1.0, 69, 92)                 # A4
    m.play(PLUCK, 0.42, 1.0, 67, 86)                 # G4
    m.play(PLUCK, 0.84, 1.2, 64, 82)                 # E4
    m.play(PLUCK, 1.28, 1.2, 62, 76)                 # D4
    m.play(HUM, 0.60, 1.8, 62, 78)                   # D4 quiet exhale
    m.play(FELT, 1.20, 1.3, 50, 70)                  # D3 resting
    return m


def moment_sand_wake():
    """Waking to morning (2.6 s): fresh rising sunrise stretch."""
    m = Moment(MOMENT_SAND_WAKE, 2.6, duck=2600)
    m.play(PLUCK, 0.00, 1.0, 62, 86)                 # D4
    m.play(PLUCK, 0.24, 1.0, 67, 92)                 # G4
    m.play(PLUCK, 0.48, 1.2, 69, 94)                 # A4
    m.play(WIND_FLUTE, 0.65, 1.7, 71, 96)            # B4 opening breath
    m.play(WIND_FLUTE, 1.15, 1.4, 74, 92)            # D5 morning light
    m.play(CHIME, 1.18, 1.3, 79, 76)                 # G5 dewdrop glint
    m.play(FELT, 0.50, 1.9, 55, 78)                  # G3 ground
    return m


def all_sandbox_moments():
    """Return all six sandbox milestone moments."""
    return [
        moment_sand_heart(),
        moment_sand_gate(),
        moment_sand_star(),
        moment_sand_recipe(),
        moment_sand_sleep(),
        moment_sand_wake(),
    ]
