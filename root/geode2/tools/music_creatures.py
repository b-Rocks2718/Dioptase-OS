"""Great-creature themes, the final meeting, and both endings for GEODE 2.

Great creatures are ancient, majestic beings—never monsters. Each has two
layers: layer 0 (calm presence) and layer 1 (wild / awakened motion).
The final meeting is restrained and poignant. The two endings play once:
MUSIC_END_ONE (60 s solo) and MUSIC_END_ALL (90 s, all eight voices waking).
"""
from music_theme import (
    Piece, REED, GLASS, WHISTLE, BOX, HUM, BRONZE, PLUCK, BOW,
    SUB_PAD, CHOIR_PAD, FELT, MARIMBA, CHIME, WATER_HARP, BRASS_GEAR, WIND_FLUTE,
    MUSIC_GREAT_UNDERWOOD, MUSIC_GREAT_STILL_SEA, MUSIC_GREAT_DRIFT,
    MUSIC_GREAT_WORKS, MUSIC_GREAT_HUSH, MUSIC_MEETING,
    MUSIC_END_ONE, MUSIC_END_ALL,
    EIGHT_NOTES, EIGHT_INSTS, SEVEN_NOTES, bass_of, voice_chord, nearest_in,
)


def great_underwood():
    """Moth Queen (Underwood crown): slow velvet wingbeats, ancient hollow flute, spore shimmer."""
    p = Piece(MUSIC_GREAT_UNDERWOOD, beat_ms=660.0, beats_per_bar=6, on=0x01, fade_ms=2000)
    calm, wild = p.track(16), p.track(16)          # 63.4 s
    grid = ["F#m11", "Dmaj9", "Bm9", "F#m11", "A69", "Bm11", "Dmaj7", "F#m7"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        # Calm: huge slow wingbeat swell (SUB_PAD + soft hollow wind flute).
        calm.play(SUB_PAD, at, p.bar_ms(0.92), bass_of(ch, 38, 49), p.v(78))
        if bar % 2 == 0:
            calm.play(WIND_FLUTE, at + p.beat, p.beat * 4.5, nearest_in(73, ch), p.v(70))
            calm.play(REED, at + p.beat * 3.0, p.beat * 3.0, nearest_in(69, ch), p.v(64))
        # Wild: sweeping wing-draft arpeggios, shimmering spore chimes, urgent reed calls.
        vo = voice_chord(ch, 61, 78, 4)
        for k in range(6):
            n = vo[k % len(vo)] + (12 if k >= 4 else 0)
            wild.play(WATER_HARP if k % 2 == 0 else CHIME, at + k * p.beat + p.jitter(10),
                      p.beat * 1.4, n, p.v(64 if k % 3 == 0 else 52))
        if bar % 2 == 1:
            wild.play(BRONZE, at, p.bar_ms(1.4), bass_of(ch, 47, 58), p.v(72))
    return p


def great_still_sea():
    """Great Whale (Still Sea): colossal slow deep calls across dark water."""
    p = Piece(MUSIC_GREAT_STILL_SEA, beat_ms=780.0, beats_per_bar=4, on=0x01, fade_ms=2400)
    calm, wild = p.track(16), p.track(16)          # 49.9 s
    grid = ["Bm9", "Dmaj9", "F#m11", "Gmaj9", "Em9", "Bm11", "A69", "Bm9"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        if bar % 2 == 0:
            calm.play(SUB_PAD, at, p.bar_ms(1.9), bass_of(ch, 35, 46), p.v(82))
            calm.play(BOW, at + p.beat * 0.5, p.bar_ms(1.7), bass_of(ch, 47, 58), p.v(76), bend=2 if bar % 4 == 0 else -2)
        if bar % 4 == 2:
            calm.play(GLASS, at, p.bar_ms(2.0), nearest_in(76, ch), p.v(64))
        # Wild: surging ocean currents—rolling harp, deep bronze, choir swells.
        vo = voice_chord(ch, 54, 74, 4)
        for k, n in enumerate(vo):
            wild.play(WATER_HARP, at + k * p.beat + p.jitter(10), p.beat * 1.9, n, p.v(66))
        if bar % 2 == 0:
            wild.play(CHOIR_PAD, at, p.bar_ms(1.85), vo[1], p.v(66))
            wild.play(CHOIR_PAD, at + 80, p.bar_ms(1.85), vo[2], p.v(62))
            wild.play(BRONZE, at, p.bar_ms(2.0), bass_of(ch, 47, 58), p.v(74))
    return p


def great_drift():
    """Great Sky Glider (Drift): wide 5/4 thermals, soaring whistle and sunlit currents."""
    p = Piece(MUSIC_GREAT_DRIFT, beat_ms=580.0, beats_per_bar=5, on=0x01, fade_ms=2000)
    calm, wild = p.track(16), p.track(16)          # 46.4 s
    grid = ["Dmaj9", "A69", "F#m11", "Bm11", "Gmaj9", "Dmaj9", "Esus2", "A69"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        vo = voice_chord(ch, 61, 78, 3)
        if bar % 2 == 0:
            calm.play(CHOIR_PAD, at, p.bar_ms(1.9), vo[0], p.v(62))
            calm.play(CHOIR_PAD, at + 90, p.bar_ms(1.9), vo[2], p.v(56))
            calm.play(WHISTLE, at + p.beat, p.beat * 3.8, nearest_in(78, ch), p.v(72))
        # Wild: swirling updrafts—fast bright plucked/chime currents + soaring wind flute.
        for k in range(5):
            n = vo[k % 3] + (12 if k in (2, 4) else 0)
            wild.play(PLUCK if k % 2 == 0 else CHIME, at + k * p.beat + p.jitter(8),
                      p.beat * 1.3, n, p.v(66 if k == 0 else 56))
        if bar % 2 == 1:
            wild.play(WIND_FLUTE, at, p.bar_ms(1.2), nearest_in(81, ch), p.v(68))
            wild.play(SUB_PAD, at, p.bar_ms(1.5), bass_of(ch, 42, 53), p.v(70))
    return p


def great_works():
    """Great Clockwork Loom (Works): monumental turning brass wheels and crisp chimes."""
    p = Piece(MUSIC_GREAT_WORKS, beat_ms=600.0, beats_per_bar=4, on=0x01, fade_ms=1800)
    calm, wild = p.track(16), p.track(16)          # 38.4 s
    grid = ["F#m7", "Bm9", "C#m7", "F#m11", "Dmaj9", "A69", "Bm11", "F#m7"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        b = bass_of(ch, 42, 53)
        vo = voice_chord(ch, 57, 76, 3)
        # Calm: dignified slow brass turning.
        calm.play(BRASS_GEAR, at, p.beat * 2.5, b, p.v(74))
        if bar % 2 == 0:
            calm.play(BRONZE, at, p.bar_ms(1.8), b + 12, p.v(70))
            calm.play(BOX, at + p.beat * 2.0, p.beat * 1.8, vo[2], p.v(66))
        # Wild: intricate meshing gears across marimba, music box, and brass.
        for k in range(4):
            wild.play(MARIMBA, at + k * p.beat, p.beat * 0.7, vo[k % 3], p.v(64 if k == 0 else 52))
            wild.play(BOX, at + (k + 0.5) * p.beat, p.beat * 0.9, vo[(k + 1) % 3] + 12, p.v(62))
        if bar % 2 == 1:
            wild.play(BRASS_GEAR, at + p.beat * 2.0, p.beat * 1.8, vo[0], p.v(68))
    return p


def great_hush():
    """Great Listener (Hush): huge resonant hums and cathedral overtone answers."""
    p = Piece(MUSIC_GREAT_HUSH, beat_ms=760.0, beats_per_bar=4, on=0x01, fade_ms=2400)
    calm, wild = p.track(16), p.track(16)          # 48.6 s
    grid = ["F#m11", "F#m11", "Bm11", "A69", "F#m11", "Dmaj9", "C#m7", "F#m11"]

    for bar in range(16):
        ch = grid[bar % 8]
        at = p.bar_ms(bar)
        if bar % 2 == 0:
            calm.play(BRONZE, at, p.bar_ms(2.2), bass_of(ch, 47, 58), p.v(74))
            calm.play(HUM, at + p.beat, p.bar_ms(1.6), nearest_in(71, ch), p.v(68))
        # Wild: shimmering cathedral overtone waves answering in the dark.
        vo = voice_chord(ch, 64, 81, 4)
        for k, n in enumerate(vo):
            wild.play(GLASS if k % 2 == 0 else CHIME, at + k * p.beat * 0.85,
                      p.beat * 2.4, n, p.v(64 - k * 4))
        if bar % 2 == 1:
            wild.play(CHOIR_PAD, at, p.bar_ms(1.7), vo[0], p.v(64))
            wild.play(HUM, at + p.beat * 0.5, p.bar_ms(1.4), nearest_in(73, ch), p.v(66))
    return p


def meeting():
    """The final meeting: tender, quiet, unhurried dialogue—never menacing.

    Layer 0: solitary felt & glass holding the seven-note F#m11 question.
    Layer 1: the lone low bowed D3 answering gently from below.
    """
    p = Piece(MUSIC_MEETING, beat_ms=840.0, beats_per_bar=4, on=0x01, fade_ms=2600, lead_ms=160.0)
    l0, l1 = p.track(20), p.track(20)              # 67.2 s

    # Sparse questioning notes of the seven-note melody over wide silent air.
    q_notes = [
        (0.5, 2.5, 69), (1.75, 2.5, 73), (3.0, 3.2, 78), (4.5, 2.6, 76),
        (5.75, 3.6, 71), (7.5, 3.2, 66),
        (10.5, 2.6, 69), (11.75, 2.6, 73), (13.0, 3.0, 76), (14.5, 3.4, 71),
        (16.0, 3.6, 69), (17.5, 3.8, 66),
    ]
    for bar_f, dur_b, pitch in q_notes:
        l0.play(FELT, p.bar_ms(bar_f) + p.jitter(18), dur_b * p.beat, pitch, p.v(72))
    for bar in (0, 4, 8, 12, 16):
        l0.play(GLASS, p.bar_ms(bar), p.bar_ms(3.0), 73 if bar % 8 == 0 else 71, p.v(52))
    for bar in (2, 10, 14):
        l0.play(SUB_PAD, p.bar_ms(bar), p.bar_ms(3.2), 42, p.v(58))

    # Layer 1: the low bowed D3 entering quietly, gently answering without force.
    bow_ans = [
        (1.0, 2.8, 50), (5.0, 3.2, 50), (8.5, 2.4, 45),
        (11.0, 2.8, 50), (15.0, 3.6, 50),
    ]
    for bar_f, dur_bar, pitch in bow_ans:
        l1.play(BOW, p.bar_ms(bar_f), p.bar_ms(dur_bar), pitch, p.v(82, 0.04))
    for bar in (6, 16):
        l1.play(HUM, p.bar_ms(bar), p.bar_ms(2.5), 71, p.v(58))
    return p


def end_one():
    """First ending (60 s, plays once): one solitary voice alone in bright stillness.

    Only the felt keyboard speaks (with the faintest high shimmer of stars),
    playing the seven-note F#m11 melody alone—beautiful, complete, and empty.
    D3 never sounds.
    """
    p = Piece(MUSIC_END_ONE, beat_ms=1000.0, beats_per_bar=4, on=0x01, fade_ms=1200, gain=1.28, lead_ms=0.0)
    t = p.track(15, again_bars=None)               # exactly 60.0 s

    # Slow solitary seven-note melody in three breathing statements, thinning into silence.
    # Statement 1 (1..20 s)
    s1 = [
        (1.0, 3.2, 69, 78), (4.2, 3.2, 73, 76), (7.5, 4.0, 78, 80),
        (11.5, 3.0, 76, 74), (14.5, 4.2, 71, 78), (18.8, 4.5, 54, 70), (20.2, 4.5, 66, 74),
    ]
    for at_s, dur_s, pitch, vel in s1:
        t.play(FELT, at_s * 1000.0, dur_s * 1000.0, pitch, p.v(vel, 0.04))
    t.play(FELT, 1.1 * 1000.0, 6.0 * 1000.0, 54, p.v(54))
    t.play(FELT, 11.6 * 1000.0, 6.5 * 1000.0, 57, p.v(52))

    # Statement 2 (26..44 s): higher, more fragile, lingering on the B4 ache.
    s2 = [
        (26.5, 3.2, 69, 72), (29.5, 3.2, 73, 74), (32.5, 4.2, 78, 76),
        (36.8, 3.2, 76, 70), (40.0, 5.0, 71, 74), (45.2, 4.8, 66, 68),
    ]
    for at_s, dur_s, pitch, vel in s2:
        t.play(FELT, at_s * 1000.0, dur_s * 1000.0, pitch, p.v(vel, 0.04))
    t.play(FELT, 26.6 * 1000.0, 5.5 * 1000.0, 54, p.v(50))
    t.play(FELT, 40.2 * 1000.0, 5.5 * 1000.0, 49, p.v(46))

    # Final quiet farewell (50..59 s): three bare notes, fading into open air.
    t.play(FELT, 50.5 * 1000.0, 3.8 * 1000.0, 73, p.v(58))
    t.play(FELT, 53.2 * 1000.0, 4.2 * 1000.0, 71, p.v(54))
    t.play(FELT, 56.0 * 1000.0, 4.0 * 1000.0, 66, p.v(50))
    t.play(FELT, 56.2 * 1000.0, 3.8 * 1000.0, 54, p.v(44))
    return p


def end_all():
    """Second ending (90 s, plays once): all eight voices waking into morning.

    0..10 s: the lone low bowed D3 enters in quiet sunrise light.
    10..44 s: one by one, the seven other voices wake in order (1..7), each
      speaking in its own instrument and note as Dmaj13 opens around them.
    44..74 s: all eight voices together play the complete 8-note melody and
      bloom into the full sunlit Dmaj13 morning chord.
    74..90 s: warm golden meadow cadence settling peacefully into daylight.
    """
    p = Piece(MUSIC_END_ALL, beat_ms=1000.0, beats_per_bar=4, on=0x01, fade_ms=1200, lead_ms=0.0)
    t = p.track(23, again_bars=None)               # 92.0 s

    # --- 0..10 s: D3 alone, warm morning light breaking in ---
    t.play(BOW, 0.2 * 1000, 9.5 * 1000, 50, p.v(88, 0.03))
    t.play(SUB_PAD, 1.5 * 1000, 9.0 * 1000, 38, p.v(72, 0.03))
    t.play(GLASS, 4.0 * 1000, 6.0 * 1000, 74, p.v(52, 0.04))   # warm D5 shimmer

    # --- 10..44 s: One after another, the seven wake over sustained D major ---
    # 1. Gardener (10 s, REED, A4)
    t.play(BOW, 10.0 * 1000, 12.0 * 1000, 50, p.v(84))
    t.play(REED, 10.5 * 1000, 4.5 * 1000, 69, p.v(84))
    t.play(REED, 15.2 * 1000, 3.8 * 1000, 71, p.v(76))
    t.play(REED, 19.2 * 1000, 4.0 * 1000, 69, p.v(78))

    # 2. Diver (15 s, GLASS, C#5)
    t.play(GLASS, 15.0 * 1000, 6.5 * 1000, 73, p.v(78))
    t.play(WATER_HARP, 17.5 * 1000, 3.0 * 1000, 69, p.v(64))
    t.play(WATER_HARP, 18.7 * 1000, 3.2 * 1000, 73, p.v(66))

    # 3. Kite Flyer (21 s, WHISTLE, F#5)
    t.play(BOW, 22.0 * 1000, 12.0 * 1000, 50, p.v(84))
    t.play(SUB_PAD, 22.0 * 1000, 12.0 * 1000, 45, p.v(68))
    t.play(WHISTLE, 21.5 * 1000, 4.5 * 1000, 78, p.v(78))
    t.play(WHISTLE, 26.2 * 1000, 4.0 * 1000, 76, p.v(72))

    # 4. Machinist (26 s, BOX, E5)
    for k, (at_s, pitch) in enumerate([(26.0, 76), (27.2, 73), (28.4, 78), (29.8, 76), (31.2, 73)]):
        t.play(BOX, at_s * 1000, 2.2 * 1000, pitch, p.v(76 - k * 2))

    # 5. Singer (31 s, HUM, B4)
    t.play(HUM, 31.0 * 1000, 5.2 * 1000, 71, p.v(82))
    t.play(HUM, 36.5 * 1000, 4.5 * 1000, 73, p.v(76))
    t.play(CHOIR_PAD, 32.0 * 1000, 11.0 * 1000, 62, p.v(62))   # D4
    t.play(CHOIR_PAD, 33.0 * 1000, 10.0 * 1000, 69, p.v(60))   # A4

    # 6. Smith (36 s, BRONZE, F#3) & 7. Grandmother (39 s, PLUCK, F#4)
    t.play(BRONZE, 36.0 * 1000, 7.0 * 1000, 54, p.v(88))
    for k, (at_s, pitch) in enumerate([(38.8, 66), (40.0, 69), (41.2, 73), (42.4, 66)]):
        t.play(PLUCK, at_s * 1000, 2.8 * 1000, pitch, p.v(76))

    # --- 44..74 s: All eight voices together—the complete 8-note melody & sunlit Dmaj13 ---
    # Grand statement of the 8-note melody, each person singing their note in turn,
    # holding into the full radiant Dmaj13 chord.
    mel_at = [45.0, 47.0, 49.0, 51.2, 53.2, 55.6, 57.6, 60.0]
    for k in range(8):
        at_s = mel_at[k]
        pitch = EIGHT_NOTES[k]
        inst = EIGHT_INSTS[k]
        dur_s = max(4.0, 67.0 - at_s) if k in (1, 4, 5, 7) else 4.8
        t.play(inst, at_s * 1000, dur_s * 1000, pitch, p.v(88 if k == 7 else 80))

    # Warm moving Dmaj9 -> Gmaj9 -> A69 -> Dmaj13 choir & felt underneath (44..74 s).
    prog = [
        (44.5, 5.5, "Dmaj9", 38),
        (50.0, 5.2, "Gmaj9", 43),
        (55.2, 4.8, "A69",   45),
        (60.0, 14.0, "Dmaj13", 38),
    ]
    for at_s, dur_s, ch, b_note in prog:
        t.play(SUB_PAD, at_s * 1000, dur_s * 1000, b_note, p.v(78))
        vo = voice_chord(ch, 57, 73, 3)
        for k, n in enumerate(vo):
            t.play(CHOIR_PAD, (at_s + k * 0.15) * 1000, (dur_s - 0.3) * 1000, n, p.v(64 - k * 4))

    # At 60.0 s (when BOW hits D3): all eight notes ring together in sunlight.
    t.play(BRONZE, 60.0 * 1000, 8.5 * 1000, 50, p.v(92))       # deep morning D3 bell
    t.play(BOW, 60.0 * 1000, 14.0 * 1000, 50, p.v(90))         # 8: D3
    t.play(REED, 61.2 * 1000, 9.0 * 1000, 69, p.v(76))         # 1: A4
    t.play(GLASS, 61.8 * 1000, 10.5 * 1000, 73, p.v(74))       # 2: C#5
    t.play(WHISTLE, 62.6 * 1000, 8.0 * 1000, 78, p.v(70))      # 3: F#5
    t.play(BOX, 63.2 * 1000, 4.5 * 1000, 76, p.v(74))          # 4: E5
    t.play(HUM, 63.8 * 1000, 9.5 * 1000, 71, p.v(74))          # 5: B4
    t.play(PLUCK, 64.5 * 1000, 5.0 * 1000, 66, p.v(74))        # 7: F#4
    for k, (at_s, pitch) in enumerate([(65.5, 74), (66.8, 78), (68.2, 81), (69.8, 85), (71.5, 90)]):
        t.play(CHIME, at_s * 1000, 4.5 * 1000, pitch, p.v(64 - k * 4))

    # --- 74..90 s: Morning meadow stillness, warm D major exhaling into day ---
    t.play(BOW, 74.5 * 1000, 12.5 * 1000, 50, p.v(74))         # D3
    t.play(FELT, 75.0 * 1000, 10.0 * 1000, 57, p.v(66))        # A3
    t.play(FELT, 76.2 * 1000, 10.0 * 1000, 66, p.v(66))        # F#4
    t.play(PLUCK, 78.0 * 1000, 7.0 * 1000, 69, p.v(64))        # A4
    t.play(GLASS, 79.5 * 1000, 8.5 * 1000, 74, p.v(62))        # D5 pure morning tonic
    t.play(CHIME, 82.0 * 1000, 6.0 * 1000, 86, p.v(54))        # D6 last glint of sun
    return p


def all_creatures_and_endings():
    """Return the five great-creature themes, the final meeting, and both endings."""
    return [
        great_underwood(),
        great_still_sea(),
        great_drift(),
        great_works(),
        great_hush(),
        meeting(),
        end_one(),
        end_all(),
    ]
