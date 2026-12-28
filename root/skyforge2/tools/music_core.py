"""Core SKYFORGE 2 music: Title, Morning Downs, the five-stage Harbour, and
the eight four-bar village songs that fit over the Harbour.

Everything is built from the land's own instruments: bowed and struck glass,
hollow driftwood marimba and bass, blown shells, plucked box strings, hand
drums on damp sand, and distant wordless small voices. Bright, windy, modal
(D Lydian / Ionian), long hummable melodies over quick light patterns.
"""
from music_kit import (
    Piece, Track, NOTE_OPEN_CLIMB,
    GLASS_BOW, GLASS_STRUCK, WOOD_MARIMBA, WOOD_BASS,
    SHELL_HORN, SHELL_FLUTE, BOX_STRING, BOX_BASS,
    VOICES_FAR, VOICES_VILLAGE,
    SAND_DRUM_LOW, SAND_DRUM_MID, WOOD_CLACK, SAND_SHAKER, GLASS_HARP,
)

# MIDI notes (D4=62, E4=64, F#4=66, G4=67, G#4=68, A4=69, B4=71, C#5=73, D5=74...)
D3, E3, Fs3, G3, A3, B3, Cs4 = 50, 52, 54, 55, 57, 59, 61
D4, E4, Fs4, G4, Gs4, A4, B4, Cs5 = 62, 64, 66, 67, 68, 69, 71, 73
D5, E5, Fs5, G5, Gs5, A5, B5, Cs6, D6 = 74, 76, 78, 79, 80, 81, 83, 85, 86


def build_title():
    """MUSIC_TITLE (1): bright windy morning theme, 16 bars at 108 BPM in D Lydian."""
    p = Piece(1, "title", bpm=108, bars=16, on=1 | 2 | 8 | 32, fade=360)

    # Track 0 (GLIDE): open sunlit drone & plucked box-string arpeggios
    t0 = p.track(0)
    chords = [
        (D3, [D4, A4, E5]), (D3, [D4, A4, Fs5]),
        (A3, [E4, A4, Cs5]), (B3, [D4, Fs4, B4]),
        (G3, [D4, G4, B4]), (A3, [E4, A4, Cs5]),
        (D3, [D4, A4, E5]), (D3, [D4, Fs4, A4]),
    ] * 2
    for bar, (root, notes) in enumerate(chords):
        b = bar * 4.0
        t0.add(b, 3.8, WOOD_BASS, root, 185)
        t0.chord(b, 3.9, GLASS_BOW, notes, 92)
        pat = [notes[0], notes[1], notes[2], notes[1], notes[0] + 12, notes[2], notes[1], notes[0]]
        for s, n in enumerate(pat):
            t0.add(b + s * 0.5, 0.44, BOX_STRING, n, 122 if s % 2 == 0 else 95)

    # Track 1 (FAST): light hollow wood marimba sunlit ripple
    t1 = p.track(1)
    for bar, (root, notes) in enumerate(chords):
        b = bar * 4.0
        arp = [notes[0] + 12, notes[1] + 12, notes[2], notes[1] + 12, notes[2], notes[0] + 12, notes[1] + 12, notes[2]]
        for s, n in enumerate(arp):
            if s in (0, 2, 3, 5, 6):
                t1.add(b + s * 0.5, 0.35, WOOD_MARIMBA, n, 112 if s in (0, 3) else 88)

    # Track 3 (CLIMB): THE SKYFORGE 2 MAIN THEME — long, singing, windy, unforgettable!
    t3 = p.track(3)
    # Bars 0..7: blown shell horn plays the iconic rising-5th Lydian theme
    theme_a = [
        (D5, 1.5, 1.0), (A5, 1.5, 1.08), (Gs5, 0.5, 0.9), (A5, 0.5, 0.95),
        (Fs5, 1.5, 1.0), (E5, 1.0, 0.9), (D5, 1.5, 0.92),
        (E5, 1.0, 0.95), (Fs5, 1.0, 1.0), (A5, 1.0, 1.05), (B5, 1.0, 1.08),
        (A5, 2.0, 1.0), (Fs5, 2.0, 0.88),
        (D5, 1.0, 0.95), (E5, 1.0, 1.0), (G5, 1.0, 1.02), (B5, 1.0, 1.04),
        (A5, 1.5, 1.08), (B5, 0.5, 1.02), (A5, 1.0, 0.98), (E5, 1.0, 0.94),
        (E5, 1.5, 0.95), (Fs5, 0.5, 0.92), (E5, 1.0, 0.88), (D5, 1.0, 0.95),
        (D5, 3.0, 0.90), (None, 1.0, 0.0),
    ]
    t3.melody(0.0, theme_a, SHELL_HORN, loud=185, flags=NOTE_OPEN_CLIMB)
    # Bars 8..15: shell flute soars an answer with glass bells & distant voices
    theme_b = [
        (A5, 1.5, 1.02), (B5, 0.5, 0.98), (A5, 1.0, 0.95), (Fs5, 1.0, 0.92),
        (E5, 1.5, 0.95), (Fs5, 0.5, 0.92), (A5, 2.0, 1.0),
        (B5, 1.5, 1.05), (A5, 0.5, 0.98), (E5, 1.0, 0.95), (Cs5, 1.0, 0.92),
        (Fs5, 2.0, 0.96), (D5, 2.0, 0.90),
        (D5, 1.0, 0.95), (G5, 1.5, 1.04), (B5, 0.5, 1.02), (A5, 1.0, 0.98),
        (E5, 1.0, 0.96), (A5, 1.0, 1.02), (B5, 1.0, 1.04), (A5, 1.0, 1.0),
        (E5, 1.5, 0.95), (D5, 2.5, 0.95),
        (D5, 3.5, 0.85), (None, 0.5, 0.0),
    ]
    t3.melody(32.0, theme_b, SHELL_FLUTE, loud=178, flags=NOTE_OPEN_CLIMB)

    # Track 5 (FOUND): struck glass chimes & far-off wordless voices
    t5 = p.track(5)
    for bar in (0, 2, 4, 6, 8, 10, 12, 14):
        b = bar * 4.0
        bell_hi = A5 if bar % 4 == 0 else (E5 + 12 if bar % 8 == 2 else D6)
        bell_lo = D5 if bar % 8 == 4 else (Fs5 if bar % 4 == 0 else A5)
        t5.add(b, 2.5, GLASS_STRUCK, bell_hi, 112)
        t5.add(b + 2.0, 2.0, GLASS_HARP, bell_lo, 96)
    t5.chord(32.0, 8.0, VOICES_FAR, [D5, A5], 96)
    t5.chord(40.0, 4.0, VOICES_FAR, [E5, A5], 96)
    t5.chord(44.0, 4.0, VOICES_FAR, [Fs5, B5], 96)
    t5.chord(48.0, 4.0, VOICES_FAR, [D5, G5, B5], 98)
    t5.chord(52.0, 4.0, VOICES_FAR, [E5, A5], 96)
    t5.chord(56.0, 7.5, VOICES_FAR, [D5, A5], 94)
    return p


def build_downs():
    """MUSIC_DOWNS (2): Morning Downs — bright, windy, modal, 16 bars at 120 BPM.
    Long lyrical melody over quick light patterns; every layer responds to flight."""
    p = Piece(2, "downs", bpm=120, bars=16, on=1 | 2 | 8, fade=360)

    # Progression in D Ionian/Lydian (4-bar phrases, 4 phrases = 16 bars)
    prog = [
        (D3, [D4, Fs4, A4]), (D3, [D4, E4, A4]), (G3, [D4, G4, B4]), (A3, [E4, A4, Cs5]),
        (B3, [D4, Fs4, B4]), (G3, [D4, G4, B4]), (A3, [E4, A4, Cs5]), (D3, [D4, Fs4, A4]),
        (D3, [D4, A4, E5]), (G3, [D4, G4, B4]), (B3, [D4, Fs4, B4]), (A3, [E4, A4, Cs5]),
        (G3, [D4, G4, B4]), (A3, [E4, A4, Cs5]), (D3, [D4, Fs4, A4]), (D3, [D4, E4, A4]),
    ]

    # Track 0 (LAYER_GLIDE): gentle wind-carried box bass + translucent glass bed
    t0 = p.track(0)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        t0.add(b, 1.8, BOX_BASS, root, 148)
        t0.add(b + 2.0, 1.8, BOX_BASS, root + 7 if bar % 2 == 0 else root, 128)
        t0.chord(b, 3.8, GLASS_BOW, [tri[0], tri[2]], 64)
        # Light airy struck glass accent on bar 1 of every 2 bars
        if bar % 2 == 0:
            t0.add(b, 2.2, GLASS_STRUCK, tri[2] + 12, 82)

    # Track 1 (LAYER_FAST): quick light hollow-wood marimba & sand-shaker ostinato!
    t1 = p.track(1)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        hi = [tri[0] + 12, tri[1] + 12, tri[2] + 12, tri[1] + 12,
              tri[2] + 12, tri[0] + 24, tri[2] + 12, tri[1] + 12]
        for s, n in enumerate(hi):
            t1.add(b + s * 0.5, 0.32, WOOD_MARIMBA, n, 112 if s % 4 == 0 else (84 if s % 2 == 0 else 66))
        for s in range(8):
            t1.add(b + s * 0.5, 0.16, SAND_SHAKER, 64 + (s % 2) * 4, 82 if s % 2 == 0 else 52)

    # Track 2 (LAYER_LOW): skimming low over the sand — close plucked box-string drive
    t2 = p.track(2)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        riff = [(0.0, tri[0] + 12, 122), (0.75, tri[2] + 12, 95), (1.5, tri[1] + 12, 110),
                (2.0, tri[0] + 12, 116), (2.5, tri[2] + 12, 96), (3.25, tri[1] + 12, 102)]
        for off, n, ld in riff:
            t2.add(b + off, 0.42, BOX_STRING, n, ld)

    # Track 3 (LAYER_CLIMB): climbing in rising air — everything opens upwards!
    # Soaring long modal melody (shell flute + bowed glass counter-harmony)
    t3 = p.track(3)
    mel = [
        # Phrase 1 (bars 0..3): iconic rising 5th + warm arc
        (D5, 1.5, 1.0), (A5, 1.5, 1.08), (Fs5, 1.0, 0.96),
        (E5, 1.5, 0.94), (Fs5, 0.5, 0.95), (A5, 2.0, 1.04),
        (B5, 1.5, 1.08), (A5, 0.5, 0.98), (G5, 1.0, 0.96), (E5, 1.0, 0.94),
        (E5, 3.0, 0.94), (None, 1.0, 0.0),
        # Phrase 2 (bars 4..7): sweeping turn
        (Fs5, 1.5, 1.0), (B5, 1.5, 1.06), (A5, 1.0, 0.98),
        (G5, 1.5, 0.98), (E5, 0.5, 0.94), (D5, 2.0, 0.96),
        (E5, 1.0, 0.96), (Fs5, 1.0, 1.0), (A5, 1.0, 1.04), (E5, 1.0, 0.94),
        (D5, 3.0, 0.96), (None, 1.0, 0.0),
        # Phrase 3 (bars 8..11): lifting higher into the wind
        (A5, 1.5, 1.04), (D6, 1.5, 1.08), (A5, 1.0, 0.98),
        (B5, 1.5, 1.05), (A5, 0.5, 0.96), (G5, 2.0, 0.98),
        (Fs5, 1.0, 0.96), (A5, 1.0, 1.02), (B5, 1.0, 1.05), (A5, 1.0, 0.98),
        (E5, 3.0, 0.94), (None, 1.0, 0.0),
        # Phrase 4 (bars 12..15): sunlit homeward glide
        (G5, 1.5, 1.0), (A5, 0.5, 0.98), (B5, 1.0, 1.04), (A5, 1.0, 0.98),
        (E5, 1.5, 0.96), (Fs5, 0.5, 0.96), (A5, 2.0, 1.02),
        (Fs5, 1.5, 0.96), (E5, 0.5, 0.92), (D5, 2.0, 0.96),
        (D5, 3.0, 0.88), (None, 1.0, 0.0),
    ]
    t3.melody(0.0, mel, SHELL_FLUTE, loud=150, flags=NOTE_OPEN_CLIMB)
    # High opening glass shimmer underneath when climbing (avoid D6 over A-major bar 13)
    for bar in (0, 4, 8, 12):
        b = bar * 4.0
        t3.chord(b, 3.8, GLASS_BOW, [A5, D6] if bar in (0, 8) else ([B5, Fs5] if bar == 4 else [G5, B5]), 54)

    # Track 4 (LAYER_WORK): hand drums on damp sand when cutting/raising!
    t4 = p.track(4)
    for bar in range(16):
        b = bar * 4.0
        t4.add(b + 0.0, 0.45, SAND_DRUM_LOW, 48, 175)
        t4.add(b + 1.5, 0.35, SAND_DRUM_LOW, 48, 138)
        t4.add(b + 2.0, 0.38, SAND_DRUM_MID, 60, 150)
        t4.add(b + 2.75, 0.30, SAND_DRUM_MID, 64, 125)
        t4.add(b + 3.5, 0.30, SAND_DRUM_MID, 62, 132)
        t4.add(b + 1.0, 0.18, WOOD_CLACK, 64, 115)
        t4.add(b + 3.0, 0.18, WOOD_CLACK, 67, 122)

    # Track 5 (LAYER_FOUND): small far voices & glass bells
    t5 = p.track(5)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        if bar % 2 == 0:
            t5.chord(b, 3.6, VOICES_FAR, [tri[0] + 12, tri[2] + 12], 82)
            t5.add(b + 1.0, 2.0, GLASS_HARP, tri[2] + 12, 88)

    # Track 6 (LAYER_DANGER): deep blown shell warning pulse
    t6 = p.track(6)
    for bar in range(16):
        b = bar * 4.0
        root = prog[bar][0]
        t6.add(b, 1.6, SHELL_HORN, root + 12, 135)
        t6.add(b + 2.5, 1.2, SAND_DRUM_LOW, 44, 155)
    return p


def build_harbour_and_villages():
    """MUSIC_HARBOUR (3) (16 bars at 120 BPM in D major/Lydian) AND the eight
    4-bar settlement songs (VILLAGE_0..7, each exact 4 bars = 2000 blocks)
    sharing the same Dmaj9 | Aadd9 | Bm7 | Gmaj9 harmonic cycle."""
    bpm = 120
    p = Piece(3, "harbour", bpm=bpm, bars=16, on=1 | 2 | 4 | 8 | 16 | 32, fade=360)

    cycle = [
        (D3, [D4, Fs4, A4]),
        (A3, [E4, A4, Cs5]),
        (B3, [D4, Fs4, B4]),
        (G3, [D4, G4, B4]),
    ]
    prog = cycle * 4

    # Track 0 (GLIDE): calm coastal hollow wood + plucked string pulse
    t0 = p.track(0)
    for bar, (root, tri) in enumerate(prog):
        b = bar * 4.0
        t0.add(b + 0.0, 0.8, BOX_STRING, tri[0] + 12, 108)
        t0.add(b + 2.0, 0.8, BOX_STRING, tri[2] + 12, 92)
        if bar % 2 == 0:
            t0.add(b + 1.0, 0.3, WOOD_CLACK, 62, 85)

    # Track 6 (DANGER): low horn swell
    t6 = p.track(6)
    for bar in range(16):
        b = bar * 4.0
        t6.add(b, 2.0, SHELL_HORN, prog[bar][0] + 12, 125)

    # ---- THE EIGHT VILLAGES' 4-BAR SONGS -----------------------------------
    # Every village song is 4 bars at 120 BPM (exact 2000 blocks) over the EXACT
    # same Dmaj9 | Aadd9 | Bm7 | Gmaj9->Aadd9 harmonic cycle, avoiding all
    # minor-second clashes so ANY subset (and all 8 together!) forms one song!
    villages = {}

    # 0 VILLAGE_FIRST_LIGHT (Morning Downs): bright soprano main-theme call
    v0 = Track(4, bpm)
    v0.melody(0.0, [
        (D5, 1.5, 1.0), (A5, 1.5, 1.06), (Fs5, 1.0, 0.96),
        (E5, 2.0, 0.98), (A5, 2.0, 1.02),
        (Fs5, 1.5, 1.0), (D5, 1.5, 0.94), (Fs5, 1.0, 0.96),
        (G5, 1.0, 0.98), (A5, 1.0, 1.04), (E5, 2.0, 0.96),
    ], VOICES_VILLAGE, loud=135)
    villages[0] = v0

    # 1 VILLAGE_WHORLS (Terraced hills): gentle descending terraced steps
    v1 = Track(4, bpm)
    v1.melody(0.0, [
        (Fs5, 1.0, 0.96), (E5, 1.0, 0.94), (D5, 2.0, 0.96),
        (E5, 1.0, 0.94), (Cs5, 1.0, 0.92), (A4, 2.0, 0.92),
        (D5, 1.0, 0.96), (B4, 1.0, 0.94), (A4, 1.0, 0.92), (B4, 1.0, 0.96),
        (D5, 2.0, 0.98), (Cs5, 2.0, 0.94),
    ], VOICES_VILLAGE, loud=125)
    villages[1] = v1

    # 2 VILLAGE_FLATS (Mirror plain): high serene shimmering sustained fifths
    v2 = Track(4, bpm)
    v2.melody(0.0, [
        (A5, 4.0, 0.94),
        (A5, 2.0, 0.94), (E5, 2.0, 0.90),
        (B5, 2.0, 1.0), (A5, 2.0, 0.94),
        (B5, 2.0, 0.98), (A5, 2.0, 0.92),
    ], VOICES_VILLAGE, loud=112)
    villages[2] = v2

    # 3 VILLAGE_ROCKS (High rock pools): warm alto climbing response
    v3 = Track(4, bpm)
    v3.melody(0.0, [
        (A4, 2.0, 0.95), (D5, 2.0, 1.0),
        (Cs5, 2.0, 0.96), (E5, 2.0, 1.0),
        (D5, 1.5, 0.98), (Fs5, 1.5, 1.02), (D5, 1.0, 0.94),
        (B4, 2.0, 0.95), (A4, 2.0, 0.94),
    ], VOICES_VILLAGE, loud=122)
    villages[3] = v3

    # 4 VILLAGE_LAST_SEA (Black forest & driftwood): deep calm tenor sea-swell
    v4 = Track(4, bpm)
    v4.melody(0.0, [
        (D4, 2.0, 1.0), (Fs4, 2.0, 0.96),
        (E4, 2.0, 0.96), (A4, 2.0, 1.0),
        (Fs4, 2.0, 0.98), (B4, 2.0, 1.0),
        (G4, 2.0, 0.98), (A4, 2.0, 0.98),
    ], VOICES_VILLAGE, loud=128)
    villages[4] = v4

    # 5 VILLAGE_FUNNELS (Sand pits rim): nimble rhythmic vocal ripple
    v5 = Track(4, bpm)
    v5.melody(0.0, [
        (None, 0.5, 0), (Fs5, 0.5, 0.92), (A5, 1.0, 0.98), (Fs5, 0.5, 0.90), (E5, 0.5, 0.90), (D5, 1.0, 0.94),
        (None, 0.5, 0), (E5, 0.5, 0.92), (A5, 1.0, 0.98), (E5, 1.0, 0.92), (Cs5, 1.0, 0.90),
        (None, 0.5, 0), (D5, 0.5, 0.92), (Fs5, 1.0, 0.98), (A5, 1.0, 0.96), (Fs5, 1.0, 0.92),
        (G5, 1.0, 0.96), (B5, 1.0, 1.0), (A5, 1.0, 0.96), (E5, 1.0, 0.92),
    ], VOICES_VILLAGE, loud=118)
    villages[5] = v5

    # 6 VILLAGE_STRIPES (Woven plain): joyful bright upper descant call
    v6 = Track(4, bpm)
    v6.melody(0.0, [
        (D6, 2.0, 0.94), (A5, 2.0, 0.90),
        (Cs6, 2.0, 0.94), (A5, 2.0, 0.90),
        (B5, 1.5, 0.96), (D6, 1.5, 0.98), (A5, 1.0, 0.92),
        (B5, 2.0, 0.96), (Cs6, 2.0, 0.96),
    ], VOICES_VILLAGE, loud=105)
    villages[6] = v6

    # 7 VILLAGE_OLD_LAND (Grass dunes & old harbour): tender nostalgic 9th arch
    v7 = Track(4, bpm)
    v7.melody(0.0, [
        (E5, 2.0, 0.96), (Fs5, 2.0, 0.98),
        (E5, 1.5, 0.96), (A5, 1.5, 1.02), (E5, 1.0, 0.94),
        (Fs5, 2.0, 0.98), (B4, 1.0, 0.92), (D5, 1.0, 0.96),
        (D5, 2.0, 0.98), (E5, 2.0, 0.96),
    ], VOICES_VILLAGE, loud=122)
    villages[7] = v7

    return p, villages


def core_pieces():
    """Return (pieces_dict, villages_dict) for Title, Downs, Harbour, and 8 Villages."""
    harbour, villages = build_harbour_and_villages()
    pieces = {
        1: build_title(),
        2: build_downs(),
        3: harbour,
    }
    return pieces, villages
