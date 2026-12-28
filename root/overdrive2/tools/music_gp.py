"""Grand Prix mode music (pieces 25..30) for OVERDRIVE 2:
  25. MUSIC_GP_LAMP     — Lamp Cup: sunny, bright, quick coastal sprint (148 BPM, F major, 32 bars)
  26. MUSIC_GP_NEON     — Neon Cup: electric, wet night synth drive (154 BPM, G minor, 32 bars)
  27. MUSIC_GP_SNOW     — Snow Cup: bright, crisp alpine rush with bells (150 BPM, E major, 32 bars)
  28. MUSIC_GP_MIDNIGHT — Midnight Cup: dark, driving sprint with choir pad (160 BPM, C# minor, 32 bars)
  29. MUSIC_GP_MENU     — Grand Prix title and menu paddock groove (138 BPM, D major, 16 bars)
  30. MUSIC_GP_RESULTS  — Grand Prix race results warm celebratory cooldown (128 BPM, A major, 16 bars)

All six pieces are 100% original compositions designed to loop seamlessly with
5 synced layers (STAND, ROLL, CRUISE, FAST, OVERDRIVE) and to sound energetic
when transposed up one whole tone (+2 semitones) and +8% faster on the last lap.
"""
from music_theme import (
    Piece, Track, n,
    ANALOG_BASS, SUB_BASS, WARM_PAD, RHODES, NYLON, SYNTH_LEAD,
    ARP_PLUCK, BRASS_LEAD, CHOIR_OSC, GLASS_BELL,
    KICK, SNARE, HAT, RIM_CLAVE, ACID_BASS, ORGAN_SURF,
    NOTE_FILTER_OPEN, NOTE_OCTAVE_OD,
)


def gp_lamp():
    """Piece 25: MUSIC_GP_LAMP — Lamp Cup (148 BPM, F major, 32 bars, A A' B C).
    Sunny Mediterranean brass & acoustic coastal raceway with a joyful hook."""
    bpm = 148
    bars_a = [
        ("F2", ["F4", "A4", "C5"]),
        ("C2", ["E4", "G4", "C5"]),
        ("D2", ["F4", "A4", "D5"]),
        ("Bb1", ["F4", "Bb4", "D5"]),
        ("F2", ["F4", "A4", "C5"]),
        ("G2", ["G4", "Bb4", "D5"]),
        ("C2", ["G4", "Bb4", "C5"]),
        ("C2", ["E4", "G4", "C5"]),
    ]
    bars_b = [
        ("Bb1", ["F4", "Bb4", "D5"]),
        ("C2",  ["G4", "C5", "E5"]),
        ("A1",  ["E4", "A4", "C5"]),
        ("D2",  ["F4", "A4", "D5"]),
        ("G2",  ["G4", "Bb4", "D5"]),
        ("A1",  ["E4", "A4", "C5"]),
        ("Bb1", ["F4", "Bb4", "D5"]),
        ("C2",  ["G4", "C5", "E5"]),
    ]
    bars_c = [
        ("D2",  ["F4", "A4", "D5"]),
        ("A1",  ["E4", "A4", "C5"]),
        ("Bb1", ["F4", "Bb4", "D5"]),
        ("F2",  ["F4", "A4", "C5"]),
        ("G2",  ["G4", "Bb4", "D5"]),
        ("C2",  ["G4", "Bb4", "C5"]),
        ("F2",  ["F4", "A4", "C5"]),
        ("C2",  ["E4", "G4", "C5"]),
    ]
    prog = bars_a + bars_a + bars_b + bars_c  # 32 bars = 128 beats
    beats = 128
    l0, l1, l2, l3, l4 = [Track(beats, bpm=bpm) for _ in range(5)]

    for i, (bass, ch) in enumerate(prog):
        b = i * 4
        is_break = (24 <= i <= 25)

        # Layer 0 (STAND): sunny acoustic nylon rhythm guitar & warm Rhodes stabs
        for off, dur, ld in ((0.0, 0.45, 92), (0.75, 0.35, 76), (1.5, 0.45, 88), (2.5, 0.45, 86), (3.25, 0.35, 74)):
            l0.chord(b + off, dur, NYLON, [n(x) for x in ch], ld, spread=0.02)
        l0.chord(b, 1.4, RHODES, [n(x) for x in ch], 68, spread=0.03)

        # Layer 1 (ROLL): bouncy coastal octave bass + sunlit organ pad
        if is_break:
            l1.add(b, 3.6, SUB_BASS, n(bass), 156)
        else:
            l1.add(b, 0.75, SUB_BASS, n(bass), 170)
            l1.add(b + 1.0, 0.45, SUB_BASS, n(bass) + 12, 138)
            l1.add(b + 1.5, 0.45, SUB_BASS, n(bass) + 7, 146)
            l1.add(b + 2.0, 0.75, SUB_BASS, n(bass), 165)
            l1.add(b + 3.0, 0.45, SUB_BASS, n(bass) + 7, 142)
            l1.add(b + 3.5, 0.4, SUB_BASS, n(bass) + 12, 140)
        l1.chord(b, 3.7, ORGAN_SURF, [n(x) for x in ch], 58)

        # Layer 2 (CRUISE): upbeat sunny four-on-the-floor with crisp snare & rimshot
        if not is_break:
            l2.add(b, 0.36, KICK, 48, 174)
            l2.add(b + 2.0, 0.36, KICK, 48, 166)
            if i % 2 == 1:
                l2.add(b + 2.5, 0.3, KICK, 48, 136)
            l2.add(b + 1.0, 0.32, SNARE, 60, 144)
            l2.add(b + 3.0, 0.32, SNARE, 60, 150)
            l2.add(b + 1.75, 0.14, RIM_CLAVE, 78, 92)
            for e in range(8):
                l2.add(b + e * 0.5, 0.11, HAT, 74 if e % 2 == 1 else 66, 72 if e % 2 == 1 else 44)
        else:
            l2.add(b, 0.35, KICK, 48, 145)
            for q in range(4):
                l2.add(b + q, 0.14, RIM_CLAVE, 78, 94)

        # Layer 4 (OVERDRIVE): bright coastal brass stabs + sparkling arpeggio
        if not is_break:
            for e in range(8):
                l4.add(b + e * 0.5, 0.28, ARP_PLUCK, n(ch[e % 3]) + (12 if e >= 4 else 0), 78, flags=NOTE_FILTER_OPEN)
            if i % 2 == 0:
                l4.chord(b + 2.5, 0.85, BRASS_LEAD, [n(ch[1]), n(ch[2])], 92, flags=NOTE_OCTAVE_OD)

    # Layer 3 (FAST): whistleable sunlit brass + lead melody
    mel_a = [
        (0.0, 0.75, "A5"), (0.75, 0.75, "C6"), (1.5, 1.0, "F6"), (2.5, 0.5, "D6"), (3.0, 1.0, "C6"),
        (4.0, 0.75, "G5"), (4.75, 0.75, "C6"), (5.5, 1.5, "E6"), (7.0, 1.0, "D6"),
        (8.0, 0.75, "D6"), (8.75, 0.75, "A5"), (9.5, 1.0, "F5"), (10.5, 1.5, "A5"),
        (12.0, 0.75, "Bb5"), (12.75, 0.75, "D6"), (13.5, 1.5, "C6"), (15.0, 0.9, "Bb5"),
        (16.0, 0.75, "A5"), (16.75, 0.75, "C6"), (17.5, 1.0, "F6"), (18.5, 0.5, "G6"), (19.0, 1.0, "F6"),
        (20.0, 0.75, "D6"), (20.75, 0.75, "Bb5"), (21.5, 1.5, "D6"), (23.0, 1.0, "E6"),
        (24.0, 1.0, "C6"), (25.0, 0.75, "D6"), (25.75, 0.75, "E6"), (26.5, 1.5, "G6"),
        (28.0, 2.5, "E6"), (30.5, 1.3, "C6"),
    ]
    mel_b = [
        (0.0, 1.0, "D6"), (1.0, 0.5, "C6"), (1.5, 1.0, "Bb5"), (2.5, 1.5, "F6"),
        (4.0, 1.0, "E6"), (5.0, 0.5, "D6"), (5.5, 1.0, "C6"), (6.5, 1.5, "G6"),
        (8.0, 1.0, "E6"), (9.0, 0.5, "C6"), (9.5, 1.0, "A5"), (10.5, 1.5, "C6"),
        (12.0, 1.5, "D6"), (13.5, 1.0, "F6"), (14.5, 1.4, "A5"),
        (16.0, 0.75, "Bb5"), (16.75, 0.75, "D6"), (17.5, 1.5, "G6"), (19.0, 1.0, "F6"),
        (20.0, 1.0, "E6"), (21.0, 1.0, "C6"), (22.0, 1.8, "A5"),
        (24.0, 0.75, "Bb5"), (24.75, 0.75, "C6"), (25.5, 1.0, "D6"), (26.5, 1.5, "F6"),
        (28.0, 2.0, "G6"), (30.0, 1.8, "E6"),
    ]
    mel_c = [
        (0.0, 1.5, "F6"), (1.5, 1.0, "D6"), (2.5, 1.5, "A5"),
        (4.0, 1.5, "E6"), (5.5, 1.0, "C6"), (6.5, 1.5, "A5"),
        (8.0, 1.0, "D6"), (9.0, 0.5, "C6"), (9.5, 1.0, "Bb5"), (10.5, 1.5, "D6"),
        (12.0, 2.0, "C6"), (14.0, 1.8, "A5"),
        (16.0, 0.75, "Bb5"), (16.75, 0.75, "D6"), (17.5, 1.0, "G6"), (18.5, 1.5, "F6"),
        (20.0, 1.0, "E6"), (21.0, 0.75, "D6"), (21.75, 0.75, "C6"), (22.5, 1.5, "E6"),
        (24.0, 2.0, "F6"), (26.0, 1.5, "C6"),
        (28.0, 1.0, "D6"), (29.0, 1.0, "E6"), (30.0, 1.8, "G6"),
    ]
    for off, dur, p in mel_a:
        l3.add(off, dur, SYNTH_LEAD, n(p), 128, flags=NOTE_FILTER_OPEN)
        l3.add(32 + off, dur, BRASS_LEAD, n(p), 124, flags=NOTE_OCTAVE_OD)
        l3.add(32 + off, dur, SYNTH_LEAD, n(p), 90)
    for off, dur, p in mel_b:
        l3.add(64 + off, dur, BRASS_LEAD, n(p), 126, flags=NOTE_OCTAVE_OD)
        l3.add(64 + off, dur, RHODES, n(p), 86)
    for off, dur, p in mel_c:
        l3.add(96 + off, dur, SYNTH_LEAD, n(p), 130, flags=NOTE_OCTAVE_OD)
        l3.add(96 + off, dur, BRASS_LEAD, n(p), 102)

    return Piece(25, [l0, l1, l2, l3, l4], on=0x07, fade=260, lead=0, bpm=bpm)


def gp_neon():
    """Piece 26: MUSIC_GP_NEON — Neon Cup (154 BPM, G minor/Dorian, 32 bars).
    Electric wet-asphalt night circuit: snappy acid bass, glossy arps, neon lead."""
    bpm = 154
    bars_a = [
        ("G1",  ["G3", "Bb3", "D4"]),
        ("G1",  ["G3", "Bb3", "F4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("F2",  ["A3", "C4", "F4"]),
        ("G1",  ["G3", "Bb3", "D4"]),
        ("C2",  ["G3", "C4", "Eb4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("D2",  ["F#3", "A3", "D4"]),
    ]
    bars_b = [
        ("C2",  ["G3", "C4", "Eb4"]),
        ("F2",  ["A3", "C4", "F4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("C2",  ["G3", "C4", "Eb4"]),
        ("D2",  ["F#3", "A3", "D4"]),
        ("G1",  ["G3", "Bb3", "D4"]),
        ("F2",  ["A3", "C4", "F4"]),
    ]
    bars_c = [
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("F2",  ["A3", "C4", "F4"]),
        ("G1",  ["G3", "Bb3", "D4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("C2",  ["G3", "C4", "Eb4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("D2",  ["F#3", "A3", "D4"]),
        ("D2",  ["A3", "C4", "F#4"]),
    ]
    prog = bars_a + bars_a + bars_b + bars_c
    beats = 128
    l0, l1, l2, l3, l4 = [Track(beats, bpm=bpm) for _ in range(5)]

    for i, (bass, ch) in enumerate(prog):
        b = i * 4
        is_drop = (24 <= i <= 25)

        # Layer 0 (STAND): glossy wet Rhodes + pulsing neon shimmer
        l0.chord(b, 1.8, RHODES, [n(x) + 12 for x in ch], 74, spread=0.04)
        l0.chord(b + 2.0, 1.6, RHODES, [n(x) + 12 for x in ch], 64, spread=0.04)

        # Layer 1 (ROLL): driving 8th-note acid/analogue neon bassline + dark string pad
        if is_drop:
            l1.add(b, 3.6, ANALOG_BASS, n(bass), 172)
        else:
            for e in range(8):
                oct_up = 12 if e in (2, 5, 7) else 0
                l1.add(b + e * 0.5, 0.34, ACID_BASS, n(bass) + oct_up, 152 if oct_up == 0 else 132)
        l1.chord(b, 3.8, WARM_PAD, [n(x) + 12 for x in ch], 64)

        # Layer 2 (CRUISE): tight electro-night sprint drums
        if not is_drop:
            for q in range(4):
                l2.add(b + q, 0.34, KICK, 48, 178 if q % 2 == 0 else 160)
            l2.add(b + 1.0, 0.30, SNARE, 62, 152)
            l2.add(b + 3.0, 0.30, SNARE, 62, 158)
            for e in range(8):
                l2.add(b + e * 0.5, 0.10, HAT, 76 if e % 2 == 1 else 68, 76 if e % 2 == 1 else 46)
            if i % 4 == 3:
                l2.add(b + 3.5, 0.18, SNARE, 64, 138)
                l2.add(b + 3.75, 0.16, SNARE, 66, 146)
        else:
            l2.add(b, 0.36, KICK, 48, 160)
            l2.add(b + 2.0, 0.36, KICK, 48, 152)

        # Layer 4 (OVERDRIVE): fast 16th-feel electric synth arp + wet glass chimes
        for e in range(8):
            idx = [0, 1, 2, 1, 2, 0, 1, 2][e]
            l4.add(b + e * 0.5, 0.24, ARP_PLUCK, n(ch[idx]) + 24, 86 if not is_drop else 68, flags=NOTE_FILTER_OPEN)
        if i % 2 == 0 and not is_drop:
            l4.add(b, 1.4, GLASS_BELL, n(ch[2]) + 24, 56)

    # Layer 3 (FAST): electric, razor-sharp hook in G minor
    mel_a = [
        (0.0, 0.75, "G5"), (0.75, 0.75, "Bb5"), (1.5, 1.0, "D6"), (2.5, 0.5, "C6"), (3.0, 1.0, "Bb5"),
        (4.0, 0.75, "F5"), (4.75, 0.75, "Bb5"), (5.5, 1.5, "D6"), (7.0, 1.0, "C6"),
        (8.0, 0.75, "Eb6"), (8.75, 0.75, "C6"), (9.5, 1.0, "Bb5"), (10.5, 1.5, "G5"),
        (12.0, 0.75, "A5"), (12.75, 0.75, "C6"), (13.5, 1.5, "F6"), (15.0, 0.9, "D6"),
        (16.0, 0.75, "G5"), (16.75, 0.75, "Bb5"), (17.5, 1.0, "D6"), (18.5, 0.5, "F6"), (19.0, 1.0, "D6"),
        (20.0, 0.75, "C6"), (20.75, 0.75, "Eb6"), (21.5, 1.5, "G6"), (23.0, 1.0, "F6"),
        (24.0, 1.0, "Eb6"), (25.0, 0.75, "C6"), (25.75, 0.75, "Bb5"), (26.5, 1.5, "G5"),
        (28.0, 2.5, "A5"), (30.5, 1.3, "D6"),
    ]
    mel_b = [
        (0.0, 1.0, "G6"), (1.0, 0.5, "F6"), (1.5, 1.0, "Eb6"), (2.5, 1.5, "C6"),
        (4.0, 1.0, "F6"), (5.0, 0.5, "Eb6"), (5.5, 1.0, "D6"), (6.5, 1.5, "C6"),
        (8.0, 1.0, "D6"), (9.0, 0.5, "C6"), (9.5, 1.0, "Bb5"), (10.5, 1.5, "F5"),
        (12.0, 1.5, "G5"), (13.5, 1.0, "Bb5"), (14.5, 1.4, "Eb6"),
        (16.0, 0.75, "C6"), (16.75, 0.75, "Eb6"), (17.5, 1.5, "G6"), (19.0, 1.0, "F6"),
        (20.0, 1.0, "F#6"), (21.0, 1.0, "D6"), (22.0, 1.8, "A5"),
        (24.0, 0.75, "G5"), (24.75, 0.75, "Bb5"), (25.5, 1.0, "D6"), (26.5, 1.5, "G6"),
        (28.0, 2.0, "F6"), (30.0, 1.8, "C6"),
    ]
    mel_c = [
        (0.0, 1.5, "Eb6"), (1.5, 1.0, "G6"), (2.5, 1.5, "F6"),
        (4.0, 1.5, "C6"), (5.5, 1.0, "F6"), (6.5, 1.5, "Eb6"),
        (8.0, 1.0, "D6"), (9.0, 0.5, "Bb5"), (9.5, 1.0, "G5"), (10.5, 1.5, "D6"),
        (12.0, 2.0, "F6"), (14.0, 1.8, "D6"),
        (16.0, 0.75, "C6"), (16.75, 0.75, "Eb6"), (17.5, 1.0, "G6"), (18.5, 1.5, "F6"),
        (20.0, 1.0, "Eb6"), (21.0, 0.75, "C6"), (21.75, 0.75, "Bb5"), (22.5, 1.5, "G5"),
        (24.0, 1.5, "A5"), (25.5, 1.0, "D6"), (26.5, 1.5, "F#6"),
        (28.0, 2.0, "A6"), (30.0, 1.8, "F#6"),
    ]
    for off, dur, p in mel_a:
        l3.add(off, dur, SYNTH_LEAD, n(p), 132, flags=NOTE_FILTER_OPEN)
        l3.add(32 + off, dur, SYNTH_LEAD, n(p), 130, flags=NOTE_OCTAVE_OD)
        l3.add(32 + off, dur, BRASS_LEAD, n(p), 96)
    for off, dur, p in mel_b:
        l3.add(64 + off, dur, BRASS_LEAD, n(p), 124, flags=NOTE_OCTAVE_OD)
        l3.add(64 + off, dur, SYNTH_LEAD, n(p), 108)
    for off, dur, p in mel_c:
        l3.add(96 + off, dur, SYNTH_LEAD, n(p), 134, flags=NOTE_OCTAVE_OD)
        l3.add(96 + off, dur, BRASS_LEAD, n(p), 106)

    return Piece(26, [l0, l1, l2, l3, l4], on=0x07, fade=260, lead=0, bpm=bpm)


def gp_snow():
    """Piece 27: MUSIC_GP_SNOW — Snow Cup (150 BPM, E major, 32 bars).
    Bright, crisp alpine sprint sparkling with glass bells and sleigh-bell pulse."""
    bpm = 150
    bars_a = [
        ("E2",  ["E4", "G#4", "B4"]),
        ("B1",  ["D#4", "F#4", "B4"]),
        ("C#2", ["E4", "G#4", "C#5"]),
        ("A1",  ["E4", "A4", "C#5"]),
        ("E2",  ["E4", "G#4", "B4"]),
        ("F#2", ["F#4", "A4", "C#5"]),
        ("B1",  ["F#4", "A4", "B4"]),
        ("B1",  ["D#4", "F#4", "B4"]),
    ]
    bars_b = [
        ("A1",  ["E4", "A4", "C#5"]),
        ("B1",  ["F#4", "B4", "D#5"]),
        ("G#1", ["D#4", "G#4", "B4"]),
        ("C#2", ["E4", "G#4", "C#5"]),
        ("F#2", ["F#4", "A4", "C#5"]),
        ("G#1", ["D#4", "G#4", "B4"]),
        ("A1",  ["E4", "A4", "C#5"]),
        ("B1",  ["F#4", "B4", "D#5"]),
    ]
    bars_c = [
        ("C#2", ["E4", "G#4", "C#5"]),
        ("G#1", ["D#4", "G#4", "B4"]),
        ("A1",  ["E4", "A4", "C#5"]),
        ("E2",  ["E4", "G#4", "B4"]),
        ("F#2", ["F#4", "A4", "C#5"]),
        ("B1",  ["F#4", "A4", "B4"]),
        ("E2",  ["E4", "G#4", "B4"]),
        ("B1",  ["D#4", "F#4", "B4"]),
    ]
    prog = bars_a + bars_a + bars_b + bars_c
    beats = 128
    l0, l1, l2, l3, l4 = [Track(beats, bpm=bpm) for _ in range(5)]

    for i, (bass, ch) in enumerate(prog):
        b = i * 4
        is_glint = (24 <= i <= 25)

        # Layer 0 (STAND): sparkling alpine glass bells + crisp Rhodes winter chords
        for q in range(4):
            l0.add(b + q, 0.72, GLASS_BELL, n(ch[q % 3]) + 12, 84 if q % 2 == 0 else 66)
        l0.chord(b, 1.8, RHODES, [n(x) for x in ch], 68, spread=0.03)

        # Layer 1 (ROLL): buoyant bright alpine bass + shimmering warm pad
        if is_glint:
            l1.add(b, 3.6, SUB_BASS, n(bass), 152)
        else:
            l1.add(b, 0.75, SUB_BASS, n(bass), 168)
            l1.add(b + 1.0, 0.45, SUB_BASS, n(bass) + 7, 140)
            l1.add(b + 2.0, 0.75, SUB_BASS, n(bass) + 12, 148)
            l1.add(b + 3.0, 0.45, SUB_BASS, n(bass) + 7, 138)
            l1.add(b + 3.5, 0.4, SUB_BASS, n(bass) + 4, 134)
        l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 64)

        # Layer 2 (CRUISE): crisp energetic pulse with bright sleigh-bell-like high hats & rim
        if not is_glint:
            l2.add(b, 0.34, KICK, 48, 170)
            l2.add(b + 2.0, 0.34, KICK, 48, 162)
            l2.add(b + 1.0, 0.30, SNARE, 62, 138)
            l2.add(b + 3.0, 0.30, SNARE, 62, 144)
            for e in range(8):
                l2.add(b + e * 0.5, 0.11, HAT, 78, 74 if e % 2 == 0 else 52)
            l2.add(b + 0.5, 0.14, RIM_CLAVE, 84, 78)
            l2.add(b + 2.5, 0.14, RIM_CLAVE, 84, 78)
        else:
            for e in range(8):
                l2.add(b + e * 0.5, 0.10, HAT, 78, 66)

        # Layer 4 (OVERDRIVE): glittering snow-flurry bell cascade + soaring choir halo
        for e in range(8):
            l4.add(b + e * 0.5, 0.32, ARP_PLUCK, n(ch[e % 3]) + 12, 78, flags=NOTE_FILTER_OPEN)
        l4.add(b, 3.7, CHOIR_OSC, n(ch[2]) + 12, 62)

    # Layer 3 (FAST): crisp bell-bright alpine racing melody in E major
    mel_a = [
        (0.0, 0.75, "B5"), (0.75, 0.75, "E6"), (1.5, 1.0, "G#6"), (2.5, 0.5, "F#6"), (3.0, 1.0, "E6"),
        (4.0, 0.75, "D#6"), (4.75, 0.75, "F#6"), (5.5, 1.5, "B5"), (7.0, 1.0, "C#6"),
        (8.0, 0.75, "E6"), (8.75, 0.75, "C#6"), (9.5, 1.0, "G#5"), (10.5, 1.5, "C#6"),
        (12.0, 0.75, "A5"), (12.75, 0.75, "C#6"), (13.5, 1.5, "E6"), (15.0, 0.9, "C#6"),
        (16.0, 0.75, "B5"), (16.75, 0.75, "E6"), (17.5, 1.0, "G#6"), (18.5, 0.5, "A6"), (19.0, 1.0, "G#6"),
        (20.0, 0.75, "F#6"), (20.75, 0.75, "C#6"), (21.5, 1.5, "F#6"), (23.0, 1.0, "E6"),
        (24.0, 1.0, "D#6"), (25.0, 0.75, "E6"), (25.75, 0.75, "F#6"), (26.5, 1.5, "B5"),
        (28.0, 2.4, "F#6"), (30.5, 1.3, "D#6"),
    ]
    mel_b = [
        (0.0, 1.0, "C#6"), (1.0, 0.5, "B5"), (1.5, 1.0, "A5"), (2.5, 1.5, "E6"),
        (4.0, 1.0, "D#6"), (5.0, 0.5, "C#6"), (5.5, 1.0, "B5"), (6.5, 1.5, "F#6"),
        (8.0, 1.0, "G#6"), (9.0, 0.5, "F#6"), (9.5, 1.0, "D#6"), (10.5, 1.5, "B5"),
        (12.0, 1.5, "C#6"), (13.5, 1.0, "E6"), (14.5, 1.4, "G#6"),
        (16.0, 0.75, "F#6"), (16.75, 0.75, "C#6"), (17.5, 1.5, "A5"), (19.0, 1.0, "F#6"),
        (20.0, 1.0, "G#6"), (21.0, 1.0, "D#6"), (22.0, 1.8, "B5"),
        (24.0, 0.75, "A5"), (24.75, 0.75, "C#6"), (25.5, 1.0, "E6"), (26.5, 1.5, "A6"),
        (28.0, 2.0, "F#6"), (30.0, 1.8, "D#6"),
    ]
    mel_c = [
        (0.0, 1.5, "G#6"), (1.5, 1.0, "E6"), (2.5, 1.5, "C#6"),
        (4.0, 1.5, "D#6"), (5.5, 1.0, "B5"), (6.5, 1.5, "G#5"),
        (8.0, 1.0, "C#6"), (9.0, 0.5, "B5"), (9.5, 1.0, "A5"), (10.5, 1.5, "E6"),
        (12.0, 2.0, "G#6"), (14.0, 1.8, "E6"),
        (16.0, 0.75, "F#6"), (16.75, 0.75, "A6"), (17.5, 1.0, "F#6"), (18.5, 1.5, "E6"),
        (20.0, 1.0, "D#6"), (21.0, 0.75, "E6"), (21.75, 0.75, "F#6"), (22.5, 1.5, "B5"),
        (24.0, 2.0, "E6"), (26.0, 1.5, "G#6"),
        (28.0, 1.0, "F#6"), (29.0, 1.0, "D#6"), (30.0, 1.8, "B5"),
    ]
    for off, dur, p in mel_a:
        l3.add(off, dur, GLASS_BELL, n(p), 118, flags=NOTE_FILTER_OPEN)
        l3.add(off, dur, SYNTH_LEAD, n(p), 96)
        l3.add(32 + off, dur, SYNTH_LEAD, n(p), 124, flags=NOTE_OCTAVE_OD)
        l3.add(32 + off, dur, GLASS_BELL, n(p), 96)
    for off, dur, p in mel_b:
        l3.add(64 + off, dur, BRASS_LEAD, n(p), 116, flags=NOTE_OCTAVE_OD)
        l3.add(64 + off, dur, GLASS_BELL, n(p), 104)
    for off, dur, p in mel_c:
        l3.add(96 + off, dur, SYNTH_LEAD, n(p), 126, flags=NOTE_OCTAVE_OD)
        l3.add(96 + off, dur, GLASS_BELL, n(p), 112)

    return Piece(27, [l0, l1, l2, l3, l4], on=0x07, fade=260, lead=0, bpm=bpm)


def gp_midnight():
    """Piece 28: MUSIC_GP_MIDNIGHT — Midnight Cup (160 BPM, C# minor, 32 bars).
    Dark, relentless, high-speed finale driven by thunderous bass and choir pad."""
    bpm = 160
    bars_a = [
        ("C#2", ["C#4", "E4", "G#4"]),
        ("C#2", ["C#4", "E4", "B4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("B1",  ["D#4", "F#4", "B4"]),
        ("C#2", ["C#4", "E4", "G#4"]),
        ("F#1", ["C#4", "F#4", "A4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("G#1", ["C4", "D#4", "G#4"]),
    ]
    bars_b = [
        ("A1",  ["C#4", "E4", "A4"]),
        ("B1",  ["D#4", "F#4", "B4"]),
        ("G#1", ["D#4", "G#4", "B4"]),
        ("C#2", ["C#4", "E4", "G#4"]),
        ("F#1", ["C#4", "F#4", "A4"]),
        ("G#1", ["C4", "D#4", "G#4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("G#1", ["C4", "D#4", "G#4"]),
    ]
    bars_c = [
        ("F#1", ["C#4", "F#4", "A4"]),
        ("G#1", ["D#4", "G#4", "B4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("B1",  ["D#4", "F#4", "B4"]),
        ("C#2", ["C#4", "E4", "G#4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("G#1", ["C4", "D#4", "G#4"]),
        ("G#1", ["D#4", "G#4", "C5"]),
    ]
    prog = bars_a + bars_a + bars_b + bars_c
    beats = 128
    l0, l1, l2, l3, l4 = [Track(beats, bpm=bpm) for _ in range(5)]

    for i, (bass, ch) in enumerate(prog):
        b = i * 4
        is_hush = (24 <= i <= 25)

        # Layer 0 (STAND): haunting dark choir pad + tense low pulse
        l0.chord(b, 3.85, CHOIR_OSC, [n(x) for x in ch], 86)

        # Layer 1 (ROLL): relentless 160 BPM driving octave bass + dark string bed
        if is_hush:
            l1.add(b, 3.6, ANALOG_BASS, n(bass), 178)
        else:
            for e in range(8):
                oct_up = 12 if e % 2 == 1 else 0
                l1.add(b + e * 0.5, 0.36, ANALOG_BASS, n(bass) + oct_up, 166 if oct_up == 0 else 136)
        l1.chord(b, 3.8, WARM_PAD, [n(ch[0]), n(ch[2])], 70)

        # Layer 2 (CRUISE): thunderous high-speed midnight kit
        if not is_hush:
            for q in range(4):
                l2.add(b + q, 0.34, KICK, 46, 184 if q % 2 == 0 else 166)
            l2.add(b + 1.0, 0.30, SNARE, 58, 158)
            l2.add(b + 3.0, 0.30, SNARE, 58, 164)
            for e in range(8):
                l2.add(b + e * 0.5, 0.09, HAT, 74 if e % 2 == 1 else 66, 78 if e % 2 == 1 else 48)
            if i % 4 == 3:
                l2.add(b + 3.5, 0.20, SNARE, 60, 152)
                l2.add(b + 3.75, 0.16, SNARE, 62, 160)
        else:
            l2.add(b, 0.4, KICK, 46, 165)

        # Layer 4 (OVERDRIVE): dramatic upper choir octave + razor arpeggio
        l4.chord(b, 3.85, CHOIR_OSC, [n(ch[0]) + 12, n(ch[2]) + 12], 78)
        if not is_hush:
            for e in range(8):
                l4.add(b + e * 0.5, 0.24, ARP_PLUCK, n(ch[e % 3]) + 12, 84, flags=NOTE_FILTER_OPEN)

    # Layer 3 (FAST): heroic, urgent dark racing melody in C# minor
    mel_a = [
        (0.0, 1.0, "G#5"), (1.0, 0.5, "E5"), (1.5, 1.0, "C#5"), (2.5, 1.5, "G#5"),
        (4.0, 1.0, "B5"), (5.0, 0.5, "G#5"), (5.5, 1.0, "E5"), (6.5, 1.5, "B5"),
        (8.0, 1.0, "A5"), (9.0, 0.5, "F#5"), (9.5, 1.0, "E5"), (10.5, 1.5, "A5"),
        (12.0, 1.0, "B5"), (13.0, 0.5, "A5"), (13.5, 1.5, "F#5"), (15.0, 0.9, "B5"),
        (16.0, 1.0, "C#6"), (17.0, 0.5, "B5"), (17.5, 1.0, "G#5"), (18.5, 1.5, "E6"),
        (20.0, 1.0, "C#6"), (21.0, 0.5, "A5"), (21.5, 1.5, "F#5"), (23.0, 1.0, "A5"),
        (24.0, 1.5, "A5"), (25.5, 1.0, "F#5"), (26.5, 1.5, "E5"),
        (28.0, 2.5, "G#5"), (30.5, 1.3, "D#5"),
    ]
    mel_b = [
        (0.0, 1.0, "C#6"), (1.0, 0.5, "B5"), (1.5, 1.0, "A5"), (2.5, 1.5, "E6"),
        (4.0, 1.0, "D#6"), (5.0, 0.5, "C#6"), (5.5, 1.0, "B5"), (6.5, 1.5, "F#6"),
        (8.0, 1.0, "F#6"), (9.0, 0.5, "D#6"), (9.5, 1.0, "B5"), (10.5, 1.5, "G#5"),
        (12.0, 1.5, "C#6"), (13.5, 1.0, "E6"), (14.5, 1.4, "G#6"),
        (16.0, 1.0, "F#6"), (17.0, 0.5, "E6"), (17.5, 1.5, "C#6"), (19.0, 1.0, "A5"),
        (20.0, 1.5, "G#5"), (21.5, 1.0, "C6"), (22.5, 1.4, "D#6"),
        (24.0, 1.0, "E6"), (25.0, 1.0, "C#6"), (26.0, 1.8, "A5"),
        (28.0, 2.0, "G#5"), (30.0, 1.8, "C6"),
    ]
    mel_c = [
        (0.0, 1.5, "F#6"), (1.5, 1.0, "C#6"), (2.5, 1.5, "A5"),
        (4.0, 1.5, "G#6"), (5.5, 1.0, "D#6"), (6.5, 1.5, "B5"),
        (8.0, 1.0, "E6"), (9.0, 0.5, "C#6"), (9.5, 1.0, "A5"), (10.5, 1.5, "E6"),
        (12.0, 1.5, "F#6"), (13.5, 1.0, "D#6"), (14.5, 1.4, "B5"),
        (16.0, 1.0, "G#6"), (17.0, 0.5, "F#6"), (17.5, 1.0, "E6"), (18.5, 1.5, "C#6"),
        (20.0, 1.5, "E6"), (21.5, 1.0, "C#6"), (22.5, 1.5, "A5"),
        (24.0, 1.5, "G#5"), (25.5, 1.0, "C6"), (26.5, 1.5, "D#6"),
        (28.0, 2.0, "G#6"), (30.0, 1.8, "D#6"),
    ]
    for off, dur, p in mel_a:
        l3.add(off, dur, BRASS_LEAD, n(p), 128, flags=NOTE_FILTER_OPEN)
        l3.add(32 + off, dur, BRASS_LEAD, n(p), 130, flags=NOTE_OCTAVE_OD)
        l3.add(32 + off, dur, SYNTH_LEAD, n(p), 104)
    for off, dur, p in mel_b:
        l3.add(64 + off, dur, SYNTH_LEAD, n(p), 128, flags=NOTE_OCTAVE_OD)
        l3.add(64 + off, dur, BRASS_LEAD, n(p), 112)
    for off, dur, p in mel_c:
        l3.add(96 + off, dur, BRASS_LEAD, n(p), 134, flags=NOTE_OCTAVE_OD)
        l3.add(96 + off, dur, SYNTH_LEAD, n(p), 114)

    return Piece(28, [l0, l1, l2, l3, l4], on=0x07, fade=260, lead=0, bpm=bpm)


def gp_menu():
    """Piece 29: MUSIC_GP_MENU — Grand Prix title & menus (138 BPM, D major, 16 bars).
    Crisp, inviting paddock groove with Rhodes, acoustic guitar, and breezy hook."""
    bpm = 138
    prog = [
        ("D2", ["D4", "F#4", "A4"]),
        ("A1", ["C#4", "E4", "A4"]),
        ("B1", ["D4", "F#4", "B4"]),
        ("G1", ["D4", "G4", "B4"]),
        ("D2", ["D4", "F#4", "A4"]),
        ("G1", ["D4", "G4", "B4"]),
        ("E2", ["E4", "G4", "B4"]),
        ("A1", ["E4", "G4", "A4"]),
        ("G1", ["D4", "G4", "B4"]),
        ("A1", ["C#4", "E4", "A4"]),
        ("F#1", ["C#4", "F#4", "A4"]),
        ("B1", ["D4", "F#4", "B4"]),
        ("E2", ["E4", "G4", "B4"]),
        ("A1", ["C#4", "E4", "A4"]),
        ("D2", ["D4", "F#4", "A4"]),
        ("A1", ["E4", "G4", "A4"]),
    ]
    beats = 64
    l0, l1, l2, l3, l4 = [Track(beats, bpm=bpm) for _ in range(5)]

    for i, (bass, ch) in enumerate(prog):
        b = i * 4
        # Layer 0: warm Rhodes chords + nylon rhythm
        l0.chord(b, 1.5, RHODES, [n(x) for x in ch], 80, spread=0.04)
        l0.chord(b + 2.5, 1.1, RHODES, [n(x) for x in ch], 68, spread=0.04)
        for off in (0.0, 1.5, 2.5, 3.5):
            l0.add(b + off, 0.35, NYLON, n(ch[int(off) % 3]), 78)

        # Layer 1: buoyant walking bass + gentle pad
        l1.add(b, 1.2, SUB_BASS, n(bass), 162)
        l1.add(b + 1.5, 0.45, SUB_BASS, n(bass) + 7, 136)
        l1.add(b + 2.0, 1.2, SUB_BASS, n(bass) + 12, 146)
        l1.add(b + 3.5, 0.45, SUB_BASS, n(bass) + 7, 134)
        l1.chord(b, 3.7, WARM_PAD, [n(x) for x in ch], 56)

        # Layer 2: light crisp paddock kit
        l2.add(b, 0.35, KICK, 48, 152)
        l2.add(b + 2.0, 0.35, KICK, 48, 144)
        l2.add(b + 1.0, 0.28, SNARE, 62, 118)
        l2.add(b + 3.0, 0.28, SNARE, 62, 122)
        l2.add(b + 1.5, 0.14, RIM_CLAVE, 78, 84)
        for e in range(8):
            l2.add(b + e * 0.5, 0.10, HAT, 74 if e % 2 == 1 else 66, 62 if e % 2 == 1 else 36)

        # Layer 4: sparkling bell accents
        l4.add(b + 1.0, 1.2, GLASS_BELL, n(ch[2]) + 12, 58)

    mel = [
        (0.0, 0.75, "F#5"), (0.75, 0.75, "A5"), (1.5, 1.5, "D6"), (3.0, 1.0, "C#6"),
        (4.0, 1.0, "A5"), (5.0, 0.75, "B5"), (5.75, 0.75, "A5"), (6.5, 1.5, "E5"),
        (8.0, 0.75, "F#5"), (8.75, 0.75, "B5"), (9.5, 1.5, "D6"), (11.0, 1.0, "B5"),
        (12.0, 2.0, "B5"), (14.0, 1.8, "G5"),
        (16.0, 0.75, "F#5"), (16.75, 0.75, "A5"), (17.5, 1.5, "D6"), (19.0, 1.0, "E6"),
        (20.0, 1.5, "D6"), (21.5, 1.0, "B5"), (22.5, 1.5, "G5"),
        (24.0, 1.0, "G5"), (25.0, 1.0, "B5"), (26.0, 1.8, "E5"),
        (28.0, 2.0, "A5"), (30.0, 1.8, "G5"),
        (32.0, 1.0, "B5"), (33.0, 0.5, "A5"), (33.5, 1.0, "G5"), (34.5, 1.5, "D6"),
        (36.0, 1.0, "C#6"), (37.0, 0.5, "B5"), (37.5, 1.0, "A5"), (38.5, 1.5, "E6"),
        (40.0, 1.5, "C#6"), (41.5, 1.0, "A5"), (42.5, 1.5, "F#5"),
        (44.0, 2.0, "B5"), (46.0, 1.8, "D6"),
        (48.0, 1.0, "G5"), (49.0, 1.0, "B5"), (50.0, 1.8, "E6"),
        (52.0, 1.5, "C#6"), (53.5, 1.0, "B5"), (54.5, 1.5, "A5"),
        (56.0, 2.5, "D6"), (58.5, 1.5, "F#5"),
        (60.0, 2.0, "A5"), (62.0, 1.8, "E5"),
    ]
    for off, dur, p in mel:
        l3.add(off, dur, RHODES, n(p), 118, flags=NOTE_FILTER_OPEN)
        l3.add(off, dur, SYNTH_LEAD, n(p), 96)

    return Piece(29, [l0, l1, l2, l3, l4], on=0x1F, fade=300, lead=0, bpm=bpm)


def gp_results():
    """Piece 30: MUSIC_GP_RESULTS — Grand Prix results & standings (128 BPM, A major, 16 bars).
    Warm celebratory paddock groove: Rhodes, combo organ, relaxed walking bass."""
    bpm = 128
    prog = [
        ("A1",  ["A3", "C#4", "E4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("F#1", ["A3", "C#4", "F#4"]),
        ("D2",  ["A3", "D4", "F#4"]),
        ("A1",  ["A3", "C#4", "E4"]),
        ("D2",  ["A3", "D4", "F#4"]),
        ("B1",  ["B3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("D2",  ["A3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("C#2", ["G#3", "C#4", "E4"]),
        ("F#1", ["A3", "C#4", "F#4"]),
        ("B1",  ["B3", "D4", "F#4"]),
        ("E2",  ["G#3", "B3", "E4"]),
        ("A1",  ["A3", "C#4", "E4"]),
        ("E2",  ["B3", "D4", "G#4"]),
    ]
    beats = 64
    l0, l1, l2, l3, l4 = [Track(beats, bpm=bpm) for _ in range(5)]

    for i, (bass, ch) in enumerate(prog):
        b = i * 4
        # Layer 0: warm Rhodes comping + sunlit organ
        l0.chord(b, 1.8, RHODES, [n(x) + 12 for x in ch], 82, spread=0.05)
        l0.chord(b + 2.5, 1.2, RHODES, [n(x) + 12 for x in ch], 70, spread=0.05)
        l0.chord(b, 3.6, ORGAN_SURF, [n(x) + 12 for x in ch], 56)

        # Layer 1: relaxed funky sub-bass + soft warm pad
        l1.add(b, 1.2, SUB_BASS, n(bass), 160)
        l1.add(b + 1.5, 0.45, SUB_BASS, n(bass) + 7, 134)
        l1.add(b + 2.0, 1.2, SUB_BASS, n(bass) + 7, 146)
        l1.add(b + 3.5, 0.45, SUB_BASS, n(bass) + 12, 132)
        l1.chord(b, 3.7, WARM_PAD, [n(x) + 12 for x in ch], 58)

        # Layer 2: laid-back celebratory groove
        l2.add(b, 0.36, KICK, 48, 148)
        l2.add(b + 2.5, 0.32, KICK, 48, 134)
        l2.add(b + 1.0, 0.28, SNARE, 60, 114)
        l2.add(b + 3.0, 0.28, SNARE, 60, 118)
        for e in range(8):
            l2.add(b + e * 0.5, 0.11, HAT, 72 if e % 2 == 1 else 66, 56 if e % 2 == 1 else 34)

        # Layer 4: sparkling celebratory bell + nylon fill
        l4.add(b + 2.0, 1.4, GLASS_BELL, n(ch[2]) + 24, 54)

    mel = [
        (0.0, 1.0, "C#5"), (1.0, 0.5, "E5"), (1.5, 1.5, "A5"), (3.0, 1.0, "F#5"),
        (4.0, 1.5, "E5"), (5.5, 1.0, "F#5"), (6.5, 1.5, "E5"),
        (8.0, 1.0, "C#5"), (9.0, 0.5, "F#5"), (9.5, 1.5, "A5"), (11.0, 1.0, "F#5"),
        (12.0, 2.0, "F#5"), (14.0, 1.8, "D5"),
        (16.0, 1.0, "C#5"), (17.0, 0.5, "E5"), (17.5, 1.5, "A5"), (19.0, 1.0, "B5"),
        (20.0, 1.5, "A5"), (21.5, 1.0, "F#5"), (22.5, 1.5, "D5"),
        (24.0, 1.0, "D5"), (25.0, 1.0, "F#5"), (26.0, 1.8, "B5"),
        (28.0, 2.2, "G#5"), (30.2, 1.6, "E5"),
        (32.0, 1.0, "F#5"), (33.0, 0.5, "E5"), (33.5, 1.0, "D5"), (34.5, 1.5, "A5"),
        (36.0, 1.0, "G#5"), (37.0, 0.5, "F#5"), (37.5, 1.0, "E5"), (38.5, 1.5, "B5"),
        (40.0, 1.5, "G#5"), (41.5, 1.0, "E5"), (42.5, 1.5, "C#5"),
        (44.0, 2.0, "F#5"), (46.0, 1.8, "A5"),
        (48.0, 1.0, "D5"), (49.0, 1.0, "F#5"), (50.0, 1.8, "B5"),
        (52.0, 1.5, "G#5"), (53.5, 1.0, "F#5"), (54.5, 1.5, "E5"),
        (56.0, 2.5, "A5"), (58.5, 1.5, "C#5"),
        (60.0, 2.0, "E5"), (62.0, 1.8, "G#5"),
    ]
    for off, dur, p in mel:
        l3.add(off, dur, BRASS_LEAD, n(p), 108, flags=NOTE_FILTER_OPEN)
        l3.add(off, dur, RHODES, n(p), 104)

    return Piece(30, [l0, l1, l2, l3, l4], on=0x1F, fade=340, lead=0, bpm=bpm)


def all_gp_pieces():
    return [gp_lamp(), gp_neon(), gp_snow(), gp_midnight(), gp_menu(), gp_results()]
