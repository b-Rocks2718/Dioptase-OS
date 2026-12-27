"""Place music compositions for DELVE 2 (Title, Home, Workings, Halls, Sea, Wood, House, Small).

Every place piece runs 2 to 3 minutes in synchronized layers locked to a shared
harmonic grid with zero cross-layer minor-second clashes, calibrated around
-20 LUFS, with generous silence so layer 0 stays peaceful and atmospheric when
heard alone for half an hour. Every piece transforms the eight-bar lullaby
(LIGHT, DARK, OPEN, CLOSE, WAKE, SLEEP, HELLO, GOODBYE) into the acoustic world
of its place.
"""
from music_theme import (
    Piece, STAFF, STONE_CHOIR, ORGAN_PIPE, CAVE_HUM, DUST_BOX, HARMONIUM,
    BOWED_SAW, MEN_CHOIR, CLAPPER_BELL, BARREL_ORGAN, WOOD_FLUTE,
    UPRIGHT_PIANO, ONE_STRING, SUN_BRASS, STONE_PERC, BREATH_PAD,
    MUSIC_TITLE, MUSIC_HOME, MUSIC_WORKINGS, MUSIC_HALLS, MUSIC_SEA,
    MUSIC_WOOD, MUSIC_HOUSE, MUSIC_SMALL, LULLABY_34, deg,
)


def title():
    """Title: a music box with stone dust in its comb (C major, 3/4, 2m 10s).

    Layer 0: solo dusty music box stating broken, hesitant fragments of the
    lullaby with stone-dust detuning and natural pauses (never more than 8 s).
    Layer 1: quiet solo string and muffled upright piano breathing underneath.
    """
    p = Piece(MUSIC_TITLE, beat_ms=900.0, beats_per_bar=3, on=0x01, fade_ms=2600, gain=1.28, lead_ms=100.0)
    t0 = p.track(48)
    t1 = p.track(48)
    root, minor = 60, False

    tine_dust = {0: -0.05, 4: 0.08, 7: -0.06, 9: 0.09, 2: -0.07, 5: 0.05, 11: -0.08}

    def box_note(track, bar, beat, dur_b, d, loud, oct_s=0):
        """Schedule one slightly detuned dusty music-box tine note on `track`."""
        midi = deg(root, minor, d, oct_s)
        sh = tine_dust.get(midi % 12, 0.0)
        track.play(DUST_BOX, p.beat_at(bar, beat) + p.jitter(20), dur_b * p.beat, midi, p.v(loud), shift=sh)

    # Phrase A (bars 0..4): LIGHT - DARK - OPEN - CLOSE.
    for bar, beat, dur_b, d in LULLABY_34[:10]:
        box_note(t0, bar, beat, dur_b * 1.1, d, 92 if beat == 0 else 78, oct_s=1)
    # Phrase B (bars 7..11): WAKE - SLEEP + lonely high LIGHT echo (only 2-bar breath before it!).
    for bar, beat, dur_b, d in LULLABY_34[10:16]:
        box_note(t0, bar + 3, beat, dur_b * 1.15, d, 88 if beat == 0 else 76, oct_s=1)
    box_note(t0, 10, 0.0, 2.0, 8, 74, oct_s=1)
    box_note(t0, 10, 2.0, 1.4, 5, 66, oct_s=1)

    # Phrase C (bars 14..19): Slow mirrored fragment (DARK - LIGHT, WAKE) in middle octave.
    frag_c = [(14, 0.0, 2.0, 3), (14, 2.0, 1.2, 1), (16, 0.0, 2.0, 8), (16, 2.0, 1.2, 5),
              (18, 0.0, 1.0, 1), (18, 1.0, 1.0, 5), (18, 2.0, 2.2, 8)]
    for bar, beat, dur_b, d in frag_c:
        box_note(t0, bar, beat, dur_b, d, 86, oct_s=0)

    # Phrase D (bars 24..30): Lullaby up to HELLO (8 6), leaving GOODBYE unanswered.
    for bar, beat, dur_b, d in LULLABY_34[:18]:
        box_note(t0, bar + 24, beat, dur_b * 1.05, d, 90 if beat == 0 else 76, oct_s=0 if bar >= 4 else 1)

    # Phrase E (bars 34..39): High fragile box reprise of LIGHT - DARK - WAKE.
    for bar, beat, dur_b, d in LULLABY_34[:4]:
        box_note(t0, bar + 34, beat, dur_b * 1.15, d, 82, oct_s=1)
    box_note(t0, 38, 0.0, 1.0, 1, 78, oct_s=1)
    box_note(t0, 38, 1.0, 1.0, 5, 76, oct_s=1)
    box_note(t0, 38, 2.0, 2.2, 8, 82, oct_s=1)

    # Phrase F (bars 42..45): Quiet echo settling before loop.
    box_note(t0, 42, 0.0, 2.0, 8, 72, oct_s=0)
    box_note(t0, 42, 2.0, 1.4, 5, 66, oct_s=0)
    box_note(t0, 44, 0.0, 2.4, 1, 68, oct_s=0)

    for bar, d in [(0, 1), (8, 6), (16, 1), (24, 1), (34, 6), (42, 1)]:
        t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(3.6), deg(root, minor, d, -2), p.v(52))

    # Layer 1: pure C / Am open-fifth cradle (no B against C, no F against E).
    grid = [1, 6, 1, 6, 1, 6, 1, 1]
    for sec in range(6):
        base = sec * 8
        for i, d in enumerate(grid):
            bar = base + i
            if i in (3, 7):
                continue
            if i % 2 == 0:
                t1.play(UPRIGHT_PIANO, p.beat_at(bar, 0.0) + p.jitter(14), p.bar_ms(1.5), deg(root, minor, d, -1), p.v(64))
                t1.play(UPRIGHT_PIANO, p.beat_at(bar, 1.0) + p.jitter(14), p.bar_ms(1.2), deg(root, minor, d + 4, -1), p.v(52))
                t1.play(ONE_STRING, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d + 2, 0), p.v(54))
    return p


def home():
    """Home and the way up in the rain (A minor, 3/4, 2m 04s).

    Layer 0: quiet opening breath so the staff in the corner is the first thing
    noticed, then a soft grandfather clock and low breath pad in the room.
    Layer 1: walking up the hill in the rain — bowed string and harmonium
    answering with two notes from far below.
    """
    p = Piece(MUSIC_HOME, beat_ms=860.0, beats_per_bar=3, on=0x01, fade_ms=2400, gain=0.92, lead_ms=250.0)
    t0 = p.track(48)
    t1 = p.track(48)
    root, minor = 57, True

    # Layer 0: open stillness on bars 0..1 so r_home.c's live staff notes lead,
    # then a soft grandfather clock and gentle room breath with pauses.
    for bar in range(2, 48):
        if bar % 12 in (10, 11):
            continue
        for b in range(3):
            pitch = 76 if (bar * 3 + b) % 2 == 0 else 72
            t0.play(STONE_PERC, p.beat_at(bar, b) + p.jitter(6), 95.0, pitch, p.v(26 if b == 0 else 18))

    # Quiet low breath pad underneath without competing with the live staff in the corner.
    for bar in (4, 12, 20, 28, 36, 44):
        t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(2.4), deg(root, minor, 1, -1), p.v(46))

    # Layer 1: rain on the hill — bars 0..3 Am (matches L0's WAKE!), bars 4..5 F, bars 6..7 Dm/Am.
    chords = [1, 1, 1, 1, 6, 6, 4, 1]
    for sec in range(6):
        base = sec * 8
        for i in (0, 2, 4, 6):
            d = chords[i]
            bar = base + i
            t1.play(HARMONIUM, p.beat_at(bar, 0.0), p.bar_ms(1.75), deg(root, minor, d, -1), p.v(68))
            t1.play(HARMONIUM, p.beat_at(bar, 0.25), p.bar_ms(1.60), deg(root, minor, d + 4, -1), p.v(56))
        # Distant two-note call (8 -> 6) over bar 4..5 (F major: A4 -> F4, pure harmony!).
        t1.play(ONE_STRING, p.beat_at(base + 4, 0.0), p.beat * 1.8, deg(root, minor, 8), p.v(70))
        t1.play(ONE_STRING, p.beat_at(base + 4, 2.0), p.beat * 2.0, deg(root, minor, 6), p.v(64))
        if sec % 2 == 1:
            t1.play(WOOD_FLUTE, p.beat_at(base + 0, 0.0), p.beat * 1.6, deg(root, minor, 5), p.v(62))
            t1.play(WOOD_FLUTE, p.beat_at(base + 0, 2.0), p.beat * 1.8, deg(root, minor, 3), p.v(58))
    return p


def workings():
    """The Workings (mine): D minor, 3/4, 64 bars (2m 45s), 4 synced layers.

    Shared clash-free modal grid (Dm - Dm - Gm - Gm - Dm - Dm - Am - Dm) so
    every combination of ground, lamps, danger, and good dog locks cleanly.
    """
    p = Piece(MUSIC_WORKINGS, beat_ms=860.0, beats_per_bar=3, on=0x01, fade_ms=2200, gain=0.78)
    t0, t1, t2, t3 = p.track(64), p.track(64), p.track(64), p.track(64)
    root, minor = 62, True

    # Strictly bar-aligned modal D-minor grid (1=Dm, 4=Gm, 5=Am).
    grid_8 = [1, 1, 4, 4, 1, 1, 5, 1]
    grid = grid_8 * 8

    # Layer 0 (ground, safe alone for 30 min): sparse stretched bass + harmonium missing keys.
    for bar in range(0, 64, 2):
        d = grid[bar]
        if bar % 8 in (6,):
            continue  # wide silent breaths
        if bar % 4 == 0:
            t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(1.85), deg(root, minor, d, -2), p.v(68))

    # Harmonium missing keys: plays lullaby fragments strictly inside Dm/Gm/Am, dropping degree 3.
    for sec in (0, 2, 4, 6):
        base = sec * 8
        # Bars 0..1 (Dm): LIGHT 8 5, then missing 3 -> only 1.
        t0.play(HARMONIUM, p.beat_at(base + 0, 0.0) + p.jitter(16), p.beat * 1.6, deg(root, minor, 8), p.v(68))
        t0.play(HARMONIUM, p.beat_at(base + 0, 2.0) + p.jitter(16), p.beat * 0.9, deg(root, minor, 5), p.v(62))
        t0.play(HARMONIUM, p.beat_at(base + 1, 2.0) + p.jitter(16), p.beat * 0.9, deg(root, minor, 1), p.v(60))
        # Bars 4..5 (Dm): WAKE 1 5 8 (short bellows breath).
        t0.play(HARMONIUM, p.beat_at(base + 4, 0.0) + p.jitter(16), p.beat * 0.9, deg(root, minor, 1), p.v(64))
        t0.play(HARMONIUM, p.beat_at(base + 4, 1.0) + p.jitter(16), p.beat * 0.9, deg(root, minor, 5), p.v(62))
        t0.play(HARMONIUM, p.beat_at(base + 4, 2.0) + p.jitter(16), p.beat * 1.4, deg(root, minor, 8), p.v(68))
    for bar in (3, 11, 19, 29, 37, 47, 57):
        t0.play(STONE_PERC, p.beat_at(bar, 2.0) + p.jitter(22), 130.0, deg(root, minor, 1, -1), p.v(58))

    # Layer 1 (lamps are lit): airy breathing harmonium (1 bar on, 1 bar off) + eerie bowed saw.
    for bar, d in enumerate(grid):
        if bar % 2 == 0 and bar % 8 != 6:
            t1.play(HARMONIUM, p.beat_at(bar, 0.0), p.bar_ms(1.1), deg(root, minor, d, -1), p.v(64))
            t1.play(HARMONIUM, p.beat_at(bar, 0.15), p.bar_ms(1.0), deg(root, minor, d + 4, -1), p.v(54))
    for sec in range(8):
        base = sec * 8
        # Singing bowed saw glides cleanly within each 2-bar chord (no bleed across changes).
        t1.play(BOWED_SAW, p.beat_at(base + 0, 0.5), p.bar_ms(1.3), deg(root, minor, 8), p.v(62), bend=-2)
        t1.play(BOWED_SAW, p.beat_at(base + 2, 0.5), p.bar_ms(1.3), deg(root, minor, 4), p.v(58), bend=2)
        t1.play(BOWED_SAW, p.beat_at(base + 4, 0.5), p.bar_ms(1.3), deg(root, minor, 5), p.v(60), bend=0)
        if sec % 2 == 1:
            t1.play(BOWED_SAW, p.beat_at(base + 6, 0.25), p.bar_ms(0.7), deg(root, minor, 5), p.v(56))

    # Layer 2 (danger): deep organ pulse + limping 3/4 stone tread + tense saw on chord 5th.
    for bar, d in enumerate(grid):
        t2.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(0.75), deg(root, minor, d, -2), p.v(82))
        t2.play(STONE_PERC, p.beat_at(bar, 0.0), 110.0, deg(root, minor, d, -1), p.v(78))
        t2.play(STONE_PERC, p.beat_at(bar, 1.5), 100.0, deg(root, minor, d + 4, -1), p.v(60))
        t2.play(STONE_PERC, p.beat_at(bar, 2.5), 95.0, deg(root, minor, d, -1), p.v(66))
        if bar % 4 == 1:
            t2.play(BOWED_SAW, p.beat_at(bar, 0.0), p.bar_ms(0.85), deg(root, minor, d + 4), p.v(64))

    # Layer 3 (good dog is with you): warm playful flute & dusty box strictly inside Dm/Gm/Am.
    for sec in range(8):
        base = sec * 8
        if sec % 2 == 0:
            notes = [(0, 0.0, 0.75, 1), (0, 1.0, 0.75, 5), (0, 2.0, 0.9, 8),
                     (1, 0.5, 0.75, 5), (1, 1.5, 1.1, 3),
                     (2, 0.0, 0.8, 4), (2, 1.0, 0.8, 6), (2, 2.0, 0.9, 8),
                     (4, 0.0, 0.8, 5), (4, 1.5, 1.2, 3), (5, 0.0, 1.5, 1)]
        else:
            notes = [(0, 0.0, 0.9, 8), (0, 1.5, 1.1, 5),
                     (2, 0.0, 0.75, 4), (2, 1.0, 0.75, 8), (2, 2.0, 0.9, 6),
                     (4, 0.0, 0.8, 5), (4, 1.0, 0.8, 3), (4, 2.0, 0.9, 1),
                     (6, 0.0, 0.8, 5), (7, 0.0, 1.6, 1)]
        for bar, beat, dur_b, d in notes:
            t3.play(WOOD_FLUTE, p.beat_at(base + bar, beat) + p.jitter(14), dur_b * p.beat, deg(root, minor, d), p.v(76))
            if beat == 0.0:
                t3.play(DUST_BOX, p.beat_at(base + bar, beat) + 35.0, dur_b * p.beat, deg(root, minor, d, 1), p.v(56))
    return p


def halls():
    """The Halls of Answer: E minor, 3/4, 64 bars (2m 53s), 4 synced layers.

    Layer 0 (ground): men's closed-mouth voices very low in open fifths, and
      distant clapperless bells swelling out of the stone.
    Layer 1 (candles/choir): stone choirboy stating OPEN (8 5 1) and CLOSE
      (8 3 1), answered two bars later by low men's voices.
    Layer 2 (danger): solemn organ pipe pedals and heavy downbeat bell tolls.
    Layer 3 (lit/clarity): luminous high open-fifth bells and upper choir halo.
    """
    p = Piece(MUSIC_HALLS, beat_ms=900.0, beats_per_bar=3, on=0x01, fade_ms=2600, gain=0.78)
    t0, t1, t2, t3 = p.track(64), p.track(64), p.track(64), p.track(64)
    root, minor = 64, True

    # Open-fifth modal progression in E minor (1=E5, 6=C5, 3=G5, 7=D5, 4=A5, 5=B5).
    grid_8 = [1, 1, 6, 3, 7, 4, 5, 1]
    grid = grid_8 * 8

    # Layer 0: low men's fifths and clapperless bells (clipped cleanly before chord changes).
    for bar, d in enumerate(grid):
        if bar % 8 in (3, 7):
            continue
        if bar % 2 == 0:
            t0.play(MEN_CHOIR, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d, -2), p.v(76))
            t0.play(MEN_CHOIR, p.beat_at(bar, 0.15), p.bar_ms(1.7), deg(root, minor, d + 4, -2), p.v(64))
        if bar % 8 in (0, 4):
            t0.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(1.75), deg(root, minor, d + 4, -1), p.v(62))

    # Layer 1: statement and answer — stone choirboy OPEN/WAKE, men answer CLOSE/SLEEP.
    for sec in range(8):
        base = sec * 8
        motif = [(0, 0.0, 0.9, 8), (0, 1.0, 0.9, 5), (0, 2.0, 1.5, 1)] if sec % 2 == 0 else [
                 (0, 0.0, 0.9, 1), (0, 1.0, 0.9, 5), (0, 2.0, 1.5, 8)]
        for bar, beat, dur_b, d in motif:
            t1.play(STONE_CHOIR, p.beat_at(base + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(76))
        ans = [(2, 0.0, 0.9, 8), (2, 1.0, 0.9, 3), (2, 2.0, 1.4, 1)] if sec % 2 == 0 else [
               (2, 0.0, 0.9, 1), (2, 1.0, 0.9, 3), (2, 2.0, 1.4, 8)]
        for bar, beat, dur_b, d in ans:
            t1.play(MEN_CHOIR, p.beat_at(base + bar, beat), dur_b * p.beat, deg(root, minor, d, -1), p.v(74))
        t1.play(STONE_CHOIR, p.beat_at(base + 5, 0.0), p.bar_ms(0.9), deg(root, minor, 4), p.v(64))
        t1.play(STONE_CHOIR, p.beat_at(base + 7, 0.0), p.bar_ms(0.95), deg(root, minor, 1), p.v(66))

    # Layer 2 (danger): organ pedals and downbeat bell tolls.
    for bar, d in enumerate(grid):
        t2.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(0.85), deg(root, minor, d, -2), p.v(88))
        if bar % 2 == 0:
            t2.play(ORGAN_PIPE, p.beat_at(bar, 1.5), p.bar_ms(0.45), deg(root, minor, d + 4, -2), p.v(70))
        if bar % 4 == 0:
            t2.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(1.75), deg(root, minor, d, -1), p.v(80))

    # Layer 3 (lit / clarity): high stone bells and upper choir fifths.
    for bar, d in enumerate(grid):
        if bar % 4 == 0:
            t3.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(1.85), deg(root, minor, d + 4, 0), p.v(66))
            t3.play(STONE_CHOIR, p.beat_at(bar, 0.5), p.bar_ms(1.4), deg(root, minor, d, 1), p.v(56))
    return p


def sea():
    """The Sea That Was Told: C minor, 3/4, 64 bars (2m 45s), 4 synced layers.

    Layer 0 (ground): long glassy stone waves swelling slowly without breaking.
    Layer 1 (underwater barrel organ): submerged carnival organ playing the
      lullaby turned upside down in a drifting 3/4 waltz.
    Layer 2 (danger): deep sub-octave organ surges and swaying bowed saw.
    Layer 3 (lighthouse): slow turquoise arpeggio beam sweeping every 8 bars.
    """
    p = Piece(MUSIC_SEA, beat_ms=860.0, beats_per_bar=3, on=0x01, fade_ms=2600, gain=0.80)
    t0, t1, t2, t3 = p.track(64), p.track(64), p.track(64), p.track(64)
    root, minor = 60, True

    # Two-bar rolling waves strictly aligned (Cm - Fm - Ab - Cm) so Ab never hits G!
    grid_8 = [1, 1, 4, 4, 6, 6, 1, 1]
    grid = grid_8 * 8

    # Layer 0: long glassy stone swells clipped cleanly inside each 2-bar wave.
    for bar in range(0, 64, 2):
        d = grid[bar]
        if bar % 8 == 6:
            continue  # quiet trough between waves
        t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(1.85), deg(root, minor, d, -2), p.v(68))
        t0.play(ONE_STRING, p.beat_at(bar, 0.25), p.bar_ms(1.6), deg(root, minor, d + 4, -1), p.v(60))
        t0.play(ONE_STRING, p.beat_at(bar, 0.5), p.bar_ms(1.35), deg(root, minor, d + 2, 0), p.v(50))

    # Layer 1: underwater barrel organ waltz (inverted lullaby locked to Cm / Fm / Ab / Cm).
    for sec in range(8):
        base = sec * 8
        if sec % 4 == 3:
            continue
        for i in range(6):
            d = grid[base + i]
            t1.play(BARREL_ORGAN, p.beat_at(base + i, 0.0), p.beat * 0.85, deg(root, minor, d, -1), p.v(64), shift=-0.08)
            t1.play(BARREL_ORGAN, p.beat_at(base + i, 1.0), p.beat * 0.65, deg(root, minor, d + 4, -1), p.v(46), shift=0.10)
            t1.play(BARREL_ORGAN, p.beat_at(base + i, 2.0), p.beat * 0.65, deg(root, minor, d + 2, -1), p.v(44), shift=-0.09)
        # Inverted lullaby contour aligned cleanly to each 2-bar wave.
        mel = [
            (0, 0.0, 1.6, 1), (0, 2.0, 0.85, 5), (1, 0.0, 1.6, 3), (1, 2.0, 0.85, 8),
            (2, 0.0, 0.85, 4), (2, 1.0, 0.85, 6), (2, 2.0, 0.9, 8),
            (3, 0.0, 0.85, 4), (3, 1.0, 0.85, 8), (3, 2.0, 0.9, 6),
            (4, 0.0, 0.9, 6), (4, 1.0, 0.9, 8), (4, 2.0, 1.6, 10),
            (6, 0.0, 1.8, 5), (6, 2.0, 1.8, 1),
        ]
        for bar, beat, dur_b, d in mel:
            t1.play(BARREL_ORGAN, p.beat_at(base + bar, beat) + p.jitter(18),
                    dur_b * p.beat, deg(root, minor, d, 0), p.v(72), shift=p.rng.uniform(-0.10, 0.10))

    # Layer 2 (danger): deep stone-floor swells + restrained eerie bowed saw.
    for bar, d in enumerate(grid):
        if bar % 2 == 0:
            t2.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(1.75), deg(root, minor, d, -2), p.v(84))
        if bar % 4 in (1, 3):
            t2.play(BOWED_SAW, p.beat_at(bar, 0.0), p.bar_ms(0.85), deg(root, minor, d + 4), p.v(56), bend=-1)

    # Layer 3 (lighthouse): slow sweeping beam of glass & box strictly in Cm (bars 0..1) and Fm (bar 2).
    for sec in range(8):
        base = sec * 8
        beam = [(0, 0.0, 1), (0, 1.0, 5), (0, 2.0, 8), (1, 0.0, 5), (1, 1.5, 3), (2, 0.0, 4)]
        for bar, beat, d in beam:
            t3.play(STAFF, p.beat_at(base + bar, beat), p.beat * 1.3, deg(root, minor, d, 0), p.v(64))
            t3.play(DUST_BOX, p.beat_at(base + bar, beat) + 45.0, p.beat * 1.2, deg(root, minor, d, 1), p.v(48))
    return p


def wood():
    """The Wood That Was Told: F minor -> F major on layer 4 (3/4, 2m 49s, 5 layers).

    Layers 0, 1, and 3 use neutral open fifths/fourths (F, Bb, C) so layer 4
    (when the sun stands: the first major chord for an hour!) turns the forest
    into warm sunlit F major with zero minor/major harmonic clash.
    """
    p = Piece(MUSIC_WOOD, beat_ms=880.0, beats_per_bar=3, on=0x01, fade_ms=2400, gain=0.88)
    t0, t1, t2, t3, t4 = p.track(64), p.track(64), p.track(64), p.track(64), p.track(64)
    root = 65  # F4

    # Neutral open-fifth grid: 1=F, 4=Bb, 5=C (common to both F minor and F major).
    grid_8 = [1, 1, 4, 4, 5, 5, 4, 1]
    grid = grid_8 * 8

    # Layer 0 (night ground): hollow wooden flutes on pure F-Bb-C (no G against Ab, no C against Db!).
    for bar in range(0, 64, 2):
        d = grid[bar]
        if bar % 8 in (4, 6):
            continue
        t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, True, d, -2), p.v(64))
    flute_calls = [
        (0, 0.0, 1.6, 8), (0, 2.0, 0.9, 5), (2, 0.0, 1.8, 4),
        (8, 0.0, 0.9, 1), (8, 1.0, 0.9, 5), (8, 2.0, 1.4, 8),
        (14, 0.0, 1.6, 4), (15, 0.0, 1.8, 1),
        (16, 0.0, 1.6, 8), (16, 2.0, 0.9, 5), (18, 0.0, 1.8, 4),
        (24, 0.0, 1.4, 5), (26, 0.0, 1.8, 4), (27, 0.0, 1.4, 1),
        (32, 0.0, 1.6, 8), (32, 2.0, 0.9, 5), (34, 0.0, 1.8, 4),
        (40, 0.0, 0.9, 1), (40, 1.0, 0.9, 5), (40, 2.0, 1.4, 8),
        (48, 0.0, 1.6, 5), (50, 0.0, 1.8, 4), (51, 0.0, 1.6, 1),
        (56, 0.0, 1.6, 8), (56, 2.0, 0.9, 5), (58, 0.0, 1.8, 4),
    ]
    for bar, beat, dur_b, d in flute_calls:
        t0.play(WOOD_FLUTE, p.beat_at(bar, beat) + p.jitter(16), dur_b * p.beat, deg(root, True, d), p.v(76))

    # Layer 1: dry hands clapping far away in the wrong time (muted mid-low percussive claps).
    for sec in range(8):
        base = sec * 8
        if sec % 3 == 2:
            continue
        claps = [
            (0, 1.75), (0, 2.50), (1, 2.25), (2, 1.50), (2, 2.75),
            (4, 0.75), (4, 2.25), (5, 1.25), (6, 2.00), (6, 2.65),
        ]
        for bar, beat in claps:
            pitch = deg(root, True, 1 if bar % 2 == 0 else 5, -1)
            t1.play(STONE_PERC, p.beat_at(base + bar, beat) + p.jitter(10), 42.0, pitch, p.v(46))

    # Layer 2 (night shadows): F minor Ab on bars 0..1/2..3 (Fm/Bbm), no clash with C5 bars 4..5!
    for sec in range(8):
        base = sec * 8
        t2.play(BOWED_SAW, p.beat_at(base + 1, 0.0), p.bar_ms(0.9), deg(root, True, 3), p.v(60), bend=-1)
        t2.play(WOOD_FLUTE, p.beat_at(base + 2, 0.0), p.beat * 1.4, deg(root, True, 6), p.v(64))
        t2.play(WOOD_FLUTE, p.beat_at(base + 3, 0.0), p.beat * 1.6, deg(root, True, 3), p.v(60))
        t2.play(BOWED_SAW, p.beat_at(base + 6, 0.0), p.bar_ms(0.9), deg(root, True, 6, -1), p.v(58))

    # Layer 3 (danger): wooden knuckle pulse and deep organ on neutral F/Bb/C.
    for bar, d in enumerate(grid):
        t3.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(0.8), deg(root, True, d, -2), p.v(82))
        t3.play(STONE_PERC, p.beat_at(bar, 0.0), 95.0, deg(root, True, d, -1), p.v(74))
        t3.play(STONE_PERC, p.beat_at(bar, 1.0), 85.0, deg(root, True, d + 4, -1), p.v(56))
        t3.play(STONE_PERC, p.beat_at(bar, 2.25), 85.0, deg(root, True, d, -1), p.v(64))

    # Layer 4 (THE SUN STANDS — the first major chord for an hour! Radiant F major).
    for bar, d in enumerate(grid):
        if bar % 2 == 0:
            # Avoid E (leading tone) against F on bar 4..5 by voicing C as open C-G + high D/A!
            t4.play(HARMONIUM, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, False, d, -1), p.v(72))
            if d != 5:
                t4.play(HARMONIUM, p.beat_at(bar, 0.1), p.bar_ms(1.7), deg(root, False, d + 2, -1), p.v(70))
            t4.play(HARMONIUM, p.beat_at(bar, 0.2), p.bar_ms(1.65), deg(root, False, d + 4, -1), p.v(64))
        if bar % 4 == 0:
            t4.play(SUN_BRASS, p.beat_at(bar, 0.0), p.bar_ms(1.85), deg(root, False, 3 if d == 1 else 6, 0), p.v(62))
            t4.play(ONE_STRING, p.beat_at(bar, 0.25), p.bar_ms(1.65), deg(root, False, d + 4, 0), p.v(62))
    # Sunlit F-major lullaby blooming on staff over warm F/Bb/C major chords.
    for sec in (0, 2, 4, 6):
        base = sec * 8
        for bar, beat, dur_b, d in LULLABY_34[:16]:
            t4.play(STAFF, p.beat_at(base + bar, beat), dur_b * p.beat, deg(root, False, d), p.v(72))
    return p


def house():
    """The House: A minor / out-of-tune C major piano next door (3/4, 2m 33s, 4 layers).

    Layer 0: an old upright piano heard through a wall, out of tune, playing the
      lullaby up to the seventh note (8 5 - 3 1 - 8 5 1) and starting over.
    Layer 1: a clock that goes wrong (stutters, skips, drifts).
    Layer 2: somebody hums on the floor above, stopping after WAKE.
    Layer 3: danger — groaning floorboards and low muffled octaves.
    """
    p = Piece(MUSIC_HOUSE, beat_ms=850.0, beats_per_bar=3, on=0x01, fade_ms=2200, gain=1.32)
    t0, t1, t2, t3 = p.track(60), p.track(60), p.track(60), p.track(60)
    c_root = 60

    bad_tune = {0: -0.14, 4: 0.16, 7: -0.18, 9: 0.12, 2: -0.15, 5: 0.14, 11: -0.19}

    def piano(track, bar, beat, dur_b, d, loud, oct_s=0):
        """Schedule one out-of-tune upright piano note using the House's detuning table."""
        midi = deg(c_root, False, d, oct_s)
        sh = bad_tune.get(midi % 12, 0.0)
        track.play(UPRIGHT_PIANO, p.beat_at(bar, beat) + p.jitter(18), dur_b * p.beat, midi, p.v(loud), shift=sh)

    starts = [0, 7, 15, 22, 30, 38, 45, 53]
    for idx, st in enumerate(starts):
        count = 7 if idx % 3 != 2 else 6
        for bar, beat, dur_b, d in LULLABY_34[:count]:
            if st + bar < 60:
                piano(t0, st + bar, beat, dur_b * 1.0, d, 82 if beat == 0 else 70)
        if st + 1 < 60:
            piano(t0, st, 0.0, 2.2, 6, 58, oct_s=-2)
            piano(t0, st + 1, 0.0, 2.2, 1, 54, oct_s=-1)
        if st + 3 < 60 and idx % 2 == 0:
            t0.play(BREATH_PAD, p.beat_at(st + 3, 0.0), p.bar_ms(2.2), deg(57, True, 1, -1), p.v(46))

    # Layer 1: a wall clock that goes wrong.
    for bar in range(60):
        mode = bar % 10
        if mode in (0, 1, 2, 5, 6):
            for b in range(3):
                t1.play(STONE_PERC, p.beat_at(bar, b), 70.0, 79 if b % 2 == 0 else 74, p.v(46))
        elif mode == 3:
            for b in (0.0, 0.45, 1.0, 2.0, 2.40):
                t1.play(STONE_PERC, p.beat_at(bar, b), 65.0, 79, p.v(48))
        elif mode == 4:
            t1.play(STONE_PERC, p.beat_at(bar, 0.0), 70.0, 79, p.v(44))
            t1.play(STONE_PERC, p.beat_at(bar, 2.35), 70.0, 74, p.v(42))
        elif mode in (7, 8):
            for k in range(4):
                t1.play(STONE_PERC, p.beat_at(bar, k * 0.75), 65.0, 79 if k % 2 == 0 else 74, p.v(44))

    # Layer 2: somebody hums on the floor above, stopping after WAKE (1 5 8).
    for sec in (0, 1, 3, 4):
        base = sec * 12 + 2
        for bar, beat, dur_b, d in LULLABY_34[:13]:
            if base + bar < 60:
                t2.play(CAVE_HUM, p.beat_at(base + bar, beat), dur_b * p.beat * 1.05,
                        deg(c_root, False, d), p.v(64))

    # Layer 3 (danger): creaking low floorboards and ominous muffled bass octaves (Am/C).
    for bar in range(60):
        d = 6 if bar % 4 < 2 else 1
        if bar % 2 == 0:
            t3.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(c_root, False, d, -2), p.v(72))
            piano(t3, bar, 0.0, 1.4, d, 72, oct_s=-2)
        if bar % 4 == 2:
            t3.play(BOWED_SAW, p.beat_at(bar, 0.5), p.bar_ms(1.5), deg(c_root, False, d + 4, -1), p.v(60))
    return p


def small_place():
    """The Small Place: nearly nothing — breath, one string (C major, 3/4, 2m 12s).

    Layer 0: vast stillness, whisper-soft breath, one lone bowed string.
    Layer 1 (lantern lit): gentle fragments of WAKE (1 5 8) and HELLO (8 6).
    """
    p = Piece(MUSIC_SMALL, beat_ms=920.0, beats_per_bar=3, on=0x01, fade_ms=3200, gain=1.08)
    t0 = p.track(48)
    t1 = p.track(48)
    root, minor = 60, False

    lone = [(0, 4.0, 1), (10, 3.8, 5), (20, 4.2, 3), (32, 4.0, 5), (42, 4.5, 1)]
    for bar, dur_bar, d in lone:
        t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(dur_bar), deg(root, minor, 1, -2), p.v(56))
        t0.play(ONE_STRING, p.beat_at(bar, 0.5), p.bar_ms(dur_bar - 0.5), deg(root, minor, d, 0), p.v(66))

    for bar in (4, 16, 28, 40):
        t1.play(CAVE_HUM, p.beat_at(bar, 0.0), p.bar_ms(3.4), deg(root, minor, 1, -1), p.v(56))
        t1.play(ONE_STRING, p.beat_at(bar, 0.0), p.beat * 1.4, deg(root, minor, 1), p.v(66))
        t1.play(ONE_STRING, p.beat_at(bar, 1.2), p.beat * 1.4, deg(root, minor, 5), p.v(64))
        t1.play(ONE_STRING, p.beat_at(bar, 2.4), p.beat * 2.4, deg(root, minor, 8), p.v(68))
    for bar in (10, 22, 34):
        t1.play(ONE_STRING, p.beat_at(bar, 0.0), p.beat * 2.0, deg(root, minor, 8), p.v(60))
        t1.play(ONE_STRING, p.beat_at(bar, 2.0), p.beat * 2.4, deg(root, minor, 6), p.v(56))
    return p


def all_places():
    """Return all eight place pieces (Title through Small Place)."""
    return [title(), home(), workings(), halls(), sea(), wood(), house(), small_place()]
