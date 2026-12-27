"""Ending music for DELVE 2: the game of answers, the two-minute ascent, and the
three-minute credits where the lullaby is heard complete with every instrument.
"""
from music_theme import (
    Piece, STAFF, STONE_CHOIR, ORGAN_PIPE, CAVE_HUM, DUST_BOX, HARMONIUM,
    BOWED_SAW, MEN_CHOIR, CLAPPER_BELL, BARREL_ORGAN, WOOD_FLUTE,
    UPRIGHT_PIANO, ONE_STRING, SUN_BRASS, STONE_PERC, BREATH_PAD,
    MUSIC_END_GAME, MUSIC_END_ASCENT, MUSIC_CREDITS, LULLABY_34, deg,
)


def end_game():
    """The game of answers: five synced 4-bar waiting loops in C major (3/4).

    Beat is 900 ms = exact 54 ticks at 60 Hz (162 ticks/bar, 648 ticks/4 bars),
    so r_small.c's 54-tick strokes stay sample-locked to every bar.
    All five layers share a C-major cradle so they work either solo (1 << step)
    or stacked cumulatively for the endless Evening Game:
      bit 0: LIGHT (8 5) waiting for DARK — C pedal cradle
      bit 1: OPEN (8 5 1) waiting for CLOSE — adds warm music box shimmer
      bit 2: WAKE (1 5 8) waiting for SLEEP — adds wooden flute warmth
      bit 3: HELLO (8 6) waiting for GOODBYE — adds tender solo string
      bit 4: GOODBYE answered — serene tonic C resolution
    """
    p = Piece(MUSIC_END_GAME, beat_ms=900.0, beats_per_bar=3, on=0x01, fade_ms=1100, gain=1.12, lead_ms=120.0)
    t0, t1, t2, t3, t4 = p.track(4), p.track(4), p.track(4), p.track(4), p.track(4)
    root, minor = 60, False

    def cradle(tr, bass_d, mid_d):
        """Lay down the sustained breath-pad, solo-string, and piano cradle chords on track `tr`."""
        tr.play(BREATH_PAD, p.beat_at(0, 0.0), p.bar_ms(3.8), deg(root, minor, bass_d, -2), p.v(62))
        tr.play(ONE_STRING, p.beat_at(0, 0.0), p.bar_ms(3.6), deg(root, minor, mid_d, -1), p.v(58))
        tr.play(UPRIGHT_PIANO, p.beat_at(0, 0.0), p.bar_ms(1.8), deg(root, minor, bass_d, -1), p.v(56))
        tr.play(UPRIGHT_PIANO, p.beat_at(2, 0.0), p.bar_ms(1.8), deg(root, minor, mid_d, -1), p.v(50))

    # Bit 0: LIGHT (8 5) waiting for DARK on pure C pedal.
    cradle(t0, 1, 5)
    t0.play(CAVE_HUM, p.beat_at(0, 0.0), p.beat * 1.9, deg(root, minor, 8), p.v(72))
    t0.play(CAVE_HUM, p.beat_at(0, 2.0), p.beat * 2.0, deg(root, minor, 5), p.v(68))

    # Bit 1: OPEN (8 5 1) waiting for CLOSE + dusty box echo on bar 2.
    cradle(t1, 1, 5)
    t1.play(CAVE_HUM, p.beat_at(0, 0.0), p.beat * 1.0, deg(root, minor, 8), p.v(72))
    t1.play(CAVE_HUM, p.beat_at(0, 1.0), p.beat * 1.0, deg(root, minor, 5), p.v(68))
    t1.play(CAVE_HUM, p.beat_at(0, 2.0), p.beat * 2.1, deg(root, minor, 1), p.v(70))
    t1.play(DUST_BOX, p.beat_at(2, 0.0), p.beat * 1.6, deg(root, minor, 8, 1), p.v(54))
    t1.play(DUST_BOX, p.beat_at(2, 2.0), p.beat * 1.6, deg(root, minor, 5, 1), p.v(48))

    # Bit 2: WAKE (1 5 8) waiting for SLEEP + hollow flute answer on bar 2.
    cradle(t2, 1, 5)
    t2.play(CAVE_HUM, p.beat_at(0, 0.0), p.beat * 1.0, deg(root, minor, 1), p.v(72))
    t2.play(CAVE_HUM, p.beat_at(0, 1.0), p.beat * 1.0, deg(root, minor, 5), p.v(70))
    t2.play(CAVE_HUM, p.beat_at(0, 2.0), p.beat * 2.2, deg(root, minor, 8), p.v(74))
    t2.play(WOOD_FLUTE, p.beat_at(2, 0.0), p.beat * 2.0, deg(root, minor, 5), p.v(56))

    # Bit 3: HELLO (8 6) waiting for GOODBYE + tender solo string on bar 2.
    cradle(t3, 1, 5)
    t3.play(CAVE_HUM, p.beat_at(0, 0.0), p.beat * 1.9, deg(root, minor, 8), p.v(74))
    t3.play(CAVE_HUM, p.beat_at(0, 2.0), p.beat * 2.2, deg(root, minor, 6), p.v(70))
    t3.play(ONE_STRING, p.beat_at(2, 0.0), p.bar_ms(1.8), deg(root, minor, 3), p.v(60))

    # Bit 4: GOODBYE answered — serene tonic resolution settling home to C.
    cradle(t4, 1, 5)
    t4.play(CAVE_HUM, p.beat_at(0, 0.0), p.beat * 2.0, deg(root, minor, 6), p.v(68))
    t4.play(CAVE_HUM, p.beat_at(0, 2.0), p.beat * 3.5, deg(root, minor, 1), p.v(72))
    t4.play(DUST_BOX, p.beat_at(2, 1.0), p.beat * 2.4, deg(root, minor, 1, 1), p.v(54))
    return p


def end_ascent():
    """The way up through the shaft: two-minute one-shot (120 s, C major, 3/4).

    One instrument after another goes to sleep as you rise past every place:
      bars  0..11 (0..29 s):  full gentle ensemble (piano, flute, barrel organ, choir, harmonium, box, string)
      bars 12..21 (29..53 s): piano and wooden flute play a final cadence and sleep
      bars 22..31 (53..77 s): barrel organ and clapperless bell fall quiet
      bars 32..39 (77..96 s): men's choir and harmonium settle on a C fifth and sleep
      bars 40..45 (96..110 s): music box slows to a single fragment, leaving one string
      bars 46..49 (110..120 s): one solo string holds C5 -> A4 -> C4 and fades into morning
    """
    p = Piece(MUSIC_END_ASCENT, beat_ms=800.0, beats_per_bar=3, on=0x01, fade_ms=1000, gain=0.72, lead_ms=100.0)
    t0 = p.track(50, again_bars=None)  # 50 * 3 * 0.8s = 120.0 s exact!
    root, minor = 60, False

    chords = [1, 6, 4, 1, 5, 6, 4, 1]

    for bar in range(50):
        d = chords[bar % 8]
        # Warm cave breath through bar 43.
        if bar < 44 and bar % 2 == 0:
            fade = max(0.35, 1.0 - max(0, bar - 30) * 0.045)
            t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d, -2), p.v(64 * fade))

        # Upright piano & wooden flute: active bars 0..17, sleeping by bar 18.
        if bar < 18:
            fade = 1.0 if bar < 12 else (18 - bar) / 6.0
            t0.play(UPRIGHT_PIANO, p.beat_at(bar, 0.0) + p.jitter(10), p.bar_ms(1.3), deg(root, minor, d, -1), p.v(66 * fade))
            t0.play(UPRIGHT_PIANO, p.beat_at(bar, 1.0) + p.jitter(10), p.bar_ms(1.1), deg(root, minor, d + 4, -1), p.v(54 * fade))
            t0.play(UPRIGHT_PIANO, p.beat_at(bar, 2.0) + p.jitter(10), p.bar_ms(1.0), deg(root, minor, d + 2, 0), p.v(52 * fade))

        # Barrel organ & clapperless bell: active bars 0..27, sleeping by bar 28.
        if bar < 28 and bar % 2 == 0:
            fade = 1.0 if bar < 20 else (28 - bar) / 8.0
            t0.play(BARREL_ORGAN, p.beat_at(bar, 0.5), p.bar_ms(1.6), deg(root, minor, d + 4, -1), p.v(50 * fade))
            if bar % 4 == 0:
                t0.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(2.8), deg(root, minor, d, 0), p.v(54 * fade))

        # Men's choir & harmonium: active bars 0..37, sleeping by bar 38.
        if bar < 38 and bar % 2 == 0:
            fade = 1.0 if bar < 30 else (38 - bar) / 8.0
            t0.play(MEN_CHOIR, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d, -2), p.v(68 * fade))
            t0.play(HARMONIUM, p.beat_at(bar, 0.0), p.bar_ms(1.9), deg(root, minor, d + 2, -1), p.v(56 * fade))

        # Solo string: stays awake almost to the very top (bars 0..48).
        if bar < 46 and bar % 2 == 0:
            fade = 1.0 if bar < 38 else (46 - bar) / 8.0
            t0.play(ONE_STRING, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d + 4, -1), p.v(60 * fade))

    # Full lullaby statements handed from instrument to instrument as each sleeps.
    # Cycle 1 (bars 0..7): Wooden flute + upright piano.
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(WOOD_FLUTE, p.beat_at(bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(78))
    # Cycle 2 (bars 8..15): Wooden flute fading + barrel organ & cave hum.
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(WOOD_FLUTE, p.beat_at(8 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(64))
        t0.play(CAVE_HUM, p.beat_at(8 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(62))
    # Cycle 3 (bars 16..23): Barrel organ + men's choir humming softly.
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(BARREL_ORGAN, p.beat_at(16 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(66))
    # Cycle 4 (bars 24..31): Harmonium + cave hum.
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(HARMONIUM, p.beat_at(24 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(70))
    # Cycle 5 (bars 32..39): Dusty music box + solo string.
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(DUST_BOX, p.beat_at(32 + bar, beat), dur_b * p.beat * 1.1, deg(root, minor, d, 1), p.v(72))
        t0.play(ONE_STRING, p.beat_at(32 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(66))
    # Final quiet farewell (bars 40..48): music box sleeps after bar 43; solo string finishes alone.
    for bar, beat, dur_b, d in LULLABY_34[:8]:
        t0.play(DUST_BOX, p.beat_at(40 + bar, beat), dur_b * p.beat * 1.2, deg(root, minor, d, 1), p.v(56))
    t0.play(ONE_STRING, p.beat_at(44, 0.0), p.beat * 2.5, deg(root, minor, 8), p.v(64))
    t0.play(ONE_STRING, p.beat_at(45, 0.5), p.beat * 2.8, deg(root, minor, 6), p.v(58))
    t0.play(ONE_STRING, p.beat_at(46, 1.5), p.beat * 5.0, deg(root, minor, 1), p.v(56))
    return p


def credits():
    """Credits: three-minute one-shot (180 s, C major, 3/4) — the lullaby whole, with everything.

    Structure (75 bars * 3 beats * 800 ms = 180.0 s exact):
      bars  0..15 (0..38 s):  intimate dusty music box & warm upright piano stating the whole lullaby
      bars 16..31 (38..77 s): wooden flute and solo string join in tender counterpoint
      bars 32..47 (77..115 s): harmonium, barrel organ, men's choir, and stone choir swell gently
      bars 48..63 (115..154 s): grand radiant climax with sun brass, organ pipe, and clapperless bells
      bars 64..74 (154..180 s): everything falls quiet to the music box and one last HELLO -> GOODBYE
    """
    p = Piece(MUSIC_CREDITS, beat_ms=800.0, beats_per_bar=3, on=0x01, fade_ms=1000, gain=0.76, lead_ms=100.0)
    t0 = p.track(75, again_bars=None)  # 75 * 3 * 0.8 s = 180.0 s exact!
    root, minor = 60, False

    chords = [1, 6, 4, 1, 5, 6, 4, 1]

    # Section 1 (bars 0..15): Intimate music box + upright piano — the complete lullaby for the first time.
    for bar in range(0, 16):
        d = chords[bar % 8]
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 0.0) + p.jitter(10), p.bar_ms(1.4), deg(root, minor, d, -1), p.v(64))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 1.0) + p.jitter(10), p.bar_ms(1.2), deg(root, minor, d + 4, -1), p.v(52))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 2.0) + p.jitter(10), p.bar_ms(1.1), deg(root, minor, d + 2, 0), p.v(50))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(DUST_BOX, p.beat_at(bar, beat) + p.jitter(10), dur_b * p.beat * 1.15, deg(root, minor, d, 1), p.v(82))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(UPRIGHT_PIANO, p.beat_at(8 + bar, beat) + p.jitter(10), dur_b * p.beat * 1.1, deg(root, minor, d), p.v(78))
        t0.play(ONE_STRING, p.beat_at(8 + bar, beat), dur_b * p.beat, deg(root, minor, d, -1), p.v(54))

    # Section 2 (bars 16..31): Wooden flute + solo string + warm harmonium & breath.
    for bar in range(16, 32):
        d = chords[bar % 8]
        if bar % 2 == 0:
            t0.play(BREATH_PAD, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d, -2), p.v(66))
            t0.play(HARMONIUM, p.beat_at(bar, 0.0), p.bar_ms(1.9), deg(root, minor, d, -1), p.v(64))
            t0.play(HARMONIUM, p.beat_at(bar, 0.2), p.bar_ms(1.8), deg(root, minor, d + 2, -1), p.v(58))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 0.0), p.bar_ms(1.2), deg(root, minor, d, -1), p.v(60))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 1.5), p.bar_ms(1.1), deg(root, minor, d + 4, -1), p.v(52))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(WOOD_FLUTE, p.beat_at(16 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(84))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(ONE_STRING, p.beat_at(24 + bar, beat), dur_b * p.beat * 1.1, deg(root, minor, d), p.v(82))
        t0.play(WOOD_FLUTE, p.beat_at(24 + bar, beat) + p.beat * 0.5, dur_b * p.beat * 0.9, deg(root, minor, d + 2), p.v(54))

    # Section 3 (bars 32..47): Men's choir, stone choir, barrel organ, and clapperless bells join.
    for bar in range(32, 48):
        d = chords[bar % 8]
        if bar % 2 == 0:
            t0.play(MEN_CHOIR, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d, -2), p.v(76))
            t0.play(MEN_CHOIR, p.beat_at(bar, 0.1), p.bar_ms(1.9), deg(root, minor, d + 4, -2), p.v(66))
            t0.play(HARMONIUM, p.beat_at(bar, 0.0), p.bar_ms(1.9), deg(root, minor, d + 2, -1), p.v(62))
        if bar % 4 == 0:
            t0.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(3.0), deg(root, minor, d, 0), p.v(66))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(STONE_CHOIR, p.beat_at(32 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(82))
        t0.play(BARREL_ORGAN, p.beat_at(32 + bar, beat), dur_b * p.beat, deg(root, minor, d, -1), p.v(58))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(CAVE_HUM, p.beat_at(40 + bar, beat), dur_b * p.beat * 1.1, deg(root, minor, d), p.v(84))
        t0.play(STAFF, p.beat_at(40 + bar, beat), dur_b * p.beat, deg(root, minor, d, 1), p.v(64))

    # Section 4 (bars 48..63): Grand radiant climax — the lullaby whole with everything!
    for bar in range(48, 64):
        d = chords[bar % 8]
        if bar % 2 == 0:
            t0.play(ORGAN_PIPE, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d, -2), p.v(86))
            t0.play(MEN_CHOIR, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d + 4, -2), p.v(74))
            t0.play(SUN_BRASS, p.beat_at(bar, 0.0), p.bar_ms(1.9), deg(root, minor, d + 2, -1), p.v(68))
        if bar % 4 == 0:
            t0.play(CLAPPER_BELL, p.beat_at(bar, 0.0), p.bar_ms(3.2), deg(root, minor, d + 4, 0), p.v(72))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 0.0), p.bar_ms(1.2), deg(root, minor, d, -1), p.v(66))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 1.0), p.bar_ms(1.1), deg(root, minor, d + 4, -1), p.v(56))
        t0.play(UPRIGHT_PIANO, p.beat_at(bar, 2.0), p.bar_ms(1.0), deg(root, minor, d + 2, 0), p.v(56))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(SUN_BRASS, p.beat_at(48 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(78))
        t0.play(ONE_STRING, p.beat_at(48 + bar, beat), dur_b * p.beat, deg(root, minor, d, 1), p.v(68))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(STONE_CHOIR, p.beat_at(56 + bar, beat), dur_b * p.beat * 1.1, deg(root, minor, d), p.v(82))
        t0.play(WOOD_FLUTE, p.beat_at(56 + bar, beat), dur_b * p.beat, deg(root, minor, d, 1), p.v(72))
        t0.play(STAFF, p.beat_at(56 + bar, beat), dur_b * p.beat, deg(root, minor, d), p.v(70))

    # Section 5 (bars 64..74): Quiet return to solo music box, warm string, and final GOODBYE.
    for bar in range(64, 72):
        d = chords[bar % 8]
        if bar % 2 == 0:
            t0.play(ONE_STRING, p.beat_at(bar, 0.0), p.bar_ms(2.0), deg(root, minor, d, -1), p.v(56))
            t0.play(UPRIGHT_PIANO, p.beat_at(bar, 0.0), p.bar_ms(1.8), deg(root, minor, d, -1), p.v(52))
    for bar, beat, dur_b, d in LULLABY_34:
        t0.play(DUST_BOX, p.beat_at(64 + bar, beat) + p.jitter(14), dur_b * p.beat * 1.2, deg(root, minor, d, 1), p.v(76))
    # Final quiet breath: HELLO (8 6) ... GOODBYE (1) resting home on C4.
    t0.play(DUST_BOX, p.beat_at(72, 0.0), p.beat * 2.0, deg(root, minor, 8), p.v(64))
    t0.play(DUST_BOX, p.beat_at(72, 2.0), p.beat * 2.2, deg(root, minor, 6), p.v(58))
    t0.play(ONE_STRING, p.beat_at(73, 1.0), p.beat * 4.5, deg(root, minor, 1), p.v(58))
    t0.play(CAVE_HUM, p.beat_at(73, 1.0), p.beat * 4.5, deg(root, minor, 1, -1), p.v(52))
    return p


def all_endings():
    """Return the three ending pieces."""
    return [end_game(), end_ascent(), credits()]
