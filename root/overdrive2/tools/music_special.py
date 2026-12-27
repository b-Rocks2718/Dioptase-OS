"""Standalone bookend pieces (22..24) for OVERDRIVE 2:
  22. MUSIC_TITLE   — Engine off, evening, before one starts (D major, 24 bars, 48 s)
  23. MUSIC_HOME    — The last road: the title piece, very bare, organized across
                      layers 0..4 so the game can shed one voice after another
                      down to stillness (D major, 24 bars, 48 s)
  24. MUSIC_CREDITS — Morning, everybody together: full radiant ensemble uniting
                      the Title theme and Coast melody (D major, 48 bars, 96 s)
"""
from music_theme import (
    Piece, Track, n,
    ANALOG_BASS, SUB_BASS, WARM_PAD, RHODES, NYLON, SYNTH_LEAD,
    ARP_PLUCK, BRASS_LEAD, CHOIR_OSC, GLASS_BELL,
    KICK, SNARE, HAT, RIM_CLAVE, ORGAN_SURF, NOTE_OCTAVE_OD,
)

# Shared 24-bar evening progression in D major (A 8 bars + A' 8 bars + B 8 bars)
TITLE_A = [
    ("D2",  ["D4", "F#4", "A4"]),
    ("A1",  ["C#4", "E4", "A4"]),
    ("B1",  ["D4", "F#4", "B4"]),
    ("G1",  ["D4", "G4", "B4"]),
    ("D2",  ["D4", "F#4", "A4"]),
    ("G1",  ["D4", "G4", "B4"]),
    ("E2",  ["E4", "G4", "B4"]),
    ("A1",  ["C#4", "E4", "A4"]),
]
TITLE_B = [
    ("G1",  ["D4", "G4", "B4"]),
    ("A1",  ["C#4", "E4", "A4"]),
    ("F#1", ["C#4", "F#4", "A4"]),
    ("B1",  ["D4", "F#4", "B4"]),
    ("E2",  ["E4", "G4", "B4"]),
    ("A1",  ["C#4", "E4", "A4"]),
    ("D2",  ["D4", "F#4", "A4"]),
    ("D2",  ["D4", "F#4", "A4"]),
]
TITLE_BARS = TITLE_A + TITLE_A + TITLE_B  # 24 bars x 4 beats = 96 beats (48 s)

# Unhurried, nostalgic, whistleable evening melody shared by Title, Home, and Credits
TITLE_MEL_A = [
    (0.0, 2.0, "F#5"), (2.0, 1.0, "A5"), (3.0, 1.0, "D5"),
    (4.0, 2.5, "E5"), (6.5, 1.5, "A4"),
    (8.0, 2.0, "F#5"), (10.0, 1.0, "D5"), (11.0, 1.0, "B4"),
    (12.0, 3.0, "B4"),
    (16.0, 2.0, "F#5"), (18.0, 1.0, "A5"), (19.0, 1.0, "D6"),
    (20.0, 2.5, "B5"), (22.5, 1.5, "G5"),
    (24.0, 2.0, "G5"), (26.0, 2.0, "E5"),
    (28.0, 3.4, "E5"),
]
TITLE_MEL_B = [
    (0.0, 2.0, "B5"), (2.0, 1.0, "G5"), (3.0, 1.0, "D5"),
    (4.0, 2.5, "A5"), (6.5, 1.5, "E5"),
    (8.0, 2.0, "A5"), (10.0, 1.0, "F#5"), (11.0, 1.0, "C#5"),
    (12.0, 3.0, "D5"),
    (16.0, 2.0, "G5"), (18.0, 1.0, "E5"), (19.0, 1.0, "B4"),
    (20.0, 2.0, "E5"), (22.0, 2.0, "A5"),
    (24.0, 3.5, "F#5"),
    (28.0, 3.6, "D5"),
]


def title_evening():
    """Piece 22: MUSIC_TITLE — engine off, evening, before one starts (24 bars, D major).
    Warm standalone twilight piece with Rhodes, Nylon, Sub-Bass, Warm Pad, and Glass Bells."""
    beats = 96
    l0, l1, l2, l3, l4 = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(TITLE_BARS):
        b = i * 4
        # Layer 0: warm acoustic nylon evening arpeggio
        l0.add(b, 1.4, NYLON, n(ch[0]), 84)
        l0.add(b + 1.0, 1.2, NYLON, n(ch[1]), 72)
        l0.add(b + 2.0, 1.4, NYLON, n(ch[2]), 78)
        l0.add(b + 3.0, 0.9, NYLON, n(ch[1]), 64)

        # Layer 1: gentle round evening sub-bass + soft warm pad
        l1.add(b, 3.7, SUB_BASS, n(bass), 148)
        l1.chord(b, 3.85, WARM_PAD, [n(x) for x in ch], 72)

        # Layer 2: warm evening Rhodes chords (no drums — engine is off!)
        l2.chord(b, 2.6, RHODES, [n(x) for x in ch], 74, spread=0.08)
        if i % 2 == 1:
            l2.add(b + 2.5, 1.2, RHODES, n(ch[2]), 58)

        # Layer 4: distant evening stars on glass bell + faint horizon choir
        l4.add(b + 1.5, 1.8, GLASS_BELL, n(ch[2]) + 12, 54)
        if i >= 8:
            l4.add(b, 3.8, CHOIR_OSC, n(ch[2]) + 12, 56)

    # Layer 3: unhurried evening melody (A on Rhodes+Nylon, A' and B singing on Synth+Rhodes)
    for off, dur, p in TITLE_MEL_A:
        l3.add(off, dur, RHODES, n(p), 116)
        l3.add(32 + off, dur, SYNTH_LEAD, n(p), 118)
        l3.add(32 + off, dur, RHODES, n(p), 74)
    for off, dur, p in TITLE_MEL_B:
        l3.add(64 + off, dur, SYNTH_LEAD, n(p), 122)
        l3.add(64 + off, dur, RHODES, n(p), 78)

    return Piece(22, [l0, l1, l2, l3, l4], on=0x1F, fade=500, lead=0, bpm=120)


def home_last_road():
    """Piece 23: MUSIC_HOME — the last road: the title piece, very bare, designed
    to shed one voice after another via layers (0x1F -> 0x0F -> 0x07 -> 0x03 -> 0x01 -> 0):
      bit 4: fragile evening melody (drops first)
      bit 3: distant warm pad (drops second)
      bit 2: deep slow root bass (drops third)
      bit 1: sparse quiet Rhodes chord (drops fourth)
      bit 0: lone naked Nylon + Glass Bell thread (last voice before silence)."""
    beats = 96
    l0, l1, l2, l3, l4 = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(TITLE_BARS):
        b = i * 4
        # Bit 0 (last voice standing): lone bare nylon note + soft evening bell
        l0.add(b, 2.2, NYLON, n(ch[0]), 74)
        if i % 2 == 0:
            l0.add(b + 2.0, 1.8, GLASS_BELL, n(ch[2]), 56)

        # Bit 1: bare Rhodes sigh on beat 1 only
        l1.chord(b, 3.2, RHODES, [n(ch[0]), n(ch[2])], 62, spread=0.14)

        # Bit 2: deep quiet root bass holding the whole bar
        l2.add(b, 3.7, SUB_BASS, n(bass), 132)

        # Bit 3: soft warm distant choir/pad veil
        l3.chord(b, 3.85, CHOIR_OSC, [n(ch[0]), n(ch[2])], 56)

    # Bit 4 (first voice to fade away): fragile soft melody
    for off, dur, p in TITLE_MEL_A:
        l4.add(off, dur, RHODES, n(p), 96)
        l4.add(32 + off, dur, RHODES, n(p), 92)
    for off, dur, p in TITLE_MEL_B:
        l4.add(64 + off, dur, RHODES, n(p), 96)

    return Piece(23, [l0, l1, l2, l3, l4], on=0x1F, fade=640, lead=0, bpm=120)


def credits_morning():
    """Piece 24: MUSIC_CREDITS — morning, everybody together (48 bars, D major, 96 s).
    Unites the Title evening theme reborn in daylight (bars 0..15), the Coast
    melody in radiant B minor / D major (bars 16..31), and the full ensemble
    playing together to sunrise (bars 32..47)."""
    bars_n = 48
    beats = bars_n * 4  # 192 beats (96 s)

    # Part 1 (bars 0..15): Title theme in bright morning sunlight
    p1 = TITLE_A + TITLE_B
    # Part 2 (bars 16..31): Coast-inspired bridge in B minor -> D major
    p2 = [
        ("B1",  ["D4", "F#4", "B4"]),
        ("G1",  ["D4", "G4", "B4"]),
        ("D2",  ["D4", "F#4", "A4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("E2",  ["E4", "G4", "B4"]),
        ("B1",  ["D4", "F#4", "B4"]),
        ("G1",  ["D4", "G4", "B4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("D2",  ["D4", "F#4", "A4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("B1",  ["D4", "F#4", "B4"]),
        ("G1",  ["D4", "G4", "B4"]),
        ("E2",  ["E4", "G4", "B4"]),
        ("A1",  ["C#4", "E4", "A4"]),
        ("D2",  ["D4", "F#4", "A4"]),
        ("A1",  ["C#4", "E4", "A4"]),
    ]
    # Part 3 (bars 32..47): Everybody together — full joyful sunrise finale!
    p3 = TITLE_A + TITLE_B
    bars = p1 + p2 + p3
    assert len(bars) == bars_n

    l0, l1, l2, l3, l4 = [Track(beats) for _ in range(5)]

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_finale = i >= 32
        is_end = i >= 46

        # Layer 0: joyous acoustic nylon guitar strumming + Rhodes
        for off, dur, ld in ((0.0, 0.8, 92), (1.0, 0.6, 76), (2.0, 0.8, 86), (3.0, 0.6, 78)):
            l0.chord(b + off, dur, NYLON, [n(x) for x in ch], ld, spread=0.03)

        # Layer 1: buoyant morning bass + lush warm pad & organ
        if is_end:
            l1.add(b, 3.8, SUB_BASS, n(bass), 160)
        else:
            l1.add(b, 1.4, SUB_BASS, n(bass), 166)
            l1.add(b + 1.5, 0.45, SUB_BASS, n(bass) + 7, 134)
            l1.add(b + 2.0, 1.4, SUB_BASS, n(bass) + 7, 152)
            l1.add(b + 3.5, 0.45, SUB_BASS, n(bass) + 12, 130)
        l1.chord(b, 3.85, WARM_PAD, [n(x) for x in ch], 78)
        if is_finale:
            l1.chord(b, 3.7, ORGAN_SURF, [n(x) for x in ch], 64)

        # Layer 2: warm celebratory morning kit (settles gently on final 2 bars)
        if not is_end:
            l2.add(b, 0.4, KICK, 48, 156)
            l2.add(b + 2.0, 0.4, KICK, 48, 148)
            l2.add(b + 1.0, 0.34, SNARE, 60, 124)
            l2.add(b + 3.0, 0.34, SNARE, 60, 128)
            l2.add(b + 1.5, 0.16, RIM_CLAVE, 76, 86)
            for e in range(8):
                l2.add(b + e * 0.5, 0.12, HAT, 72 if e % 2 == 1 else 66, 60 if e % 2 == 1 else 38)
        else:
            l2.add(b, 0.45, KICK, 48, 132)

        # Layer 4: full morning choir + brass glow + sparkling sunrise bells!
        l4.chord(b, 3.85, CHOIR_OSC, [n(ch[0]) + 12, n(ch[2]) + 12], 74 if not is_finale else 86)
        if is_finale and not is_end:
            for q in range(4):
                l4.add(b + q, 0.7, GLASS_BELL, n(ch[q % 3]) + 12, 62)
        elif not is_end:
            l4.add(b + 2.0, 1.4, GLASS_BELL, n(ch[2]) + 12, 54)

    # Part 1 melody (bars 0..15): Title theme in warm morning voice
    for off, dur, p in TITLE_MEL_A:
        l3.add(off, dur, SYNTH_LEAD, n(p), 124, flags=NOTE_OCTAVE_OD)
        l3.add(off, dur, RHODES, n(p), 82)
    for off, dur, p in TITLE_MEL_B:
        l3.add(32 + off, dur, SYNTH_LEAD, n(p), 128, flags=NOTE_OCTAVE_OD)
        l3.add(32 + off, dur, RHODES, n(p), 84)

    # Part 2 melody (bars 16..31): Coast-motif reprise transposed into sunlit B minor -> D major!
    coast_morning = [
        (0.0, 2.0, "F#5"), (2.0, 1.0, "B5"), (3.0, 1.0, "A5"),
        (4.0, 2.5, "G5"), (6.5, 1.5, "D5"),
        (8.0, 2.0, "F#5"), (10.0, 1.0, "A5"), (11.0, 1.0, "F#5"),
        (12.0, 3.0, "E5"),
        (16.0, 2.0, "G5"), (18.0, 1.0, "E5"), (19.0, 1.0, "B5"),
        (20.0, 2.5, "F#5"), (22.5, 1.5, "D5"),
        (24.0, 2.0, "B5"), (26.0, 2.0, "G5"),
        (28.0, 3.2, "A5"),
        (32.0, 2.0, "A5"), (34.0, 1.0, "D6"), (35.0, 1.0, "F#5"),
        (36.0, 2.5, "E5"), (38.5, 1.5, "A5"),
        (40.0, 2.0, "F#5"), (42.0, 1.0, "B5"), (43.0, 1.0, "D6"),
        (44.0, 3.0, "B5"),
        (48.0, 2.0, "G5"), (50.0, 2.0, "B5"),
        (52.0, 2.0, "A5"), (54.0, 2.0, "E5"),
        (56.0, 2.5, "F#5"), (58.5, 1.5, "A5"),
        (60.0, 3.2, "A5"),
    ]
    for off, dur, p in coast_morning:
        l3.add(64 + off, dur, BRASS_LEAD, n(p), 126, flags=NOTE_OCTAVE_OD)
        l3.add(64 + off, dur, SYNTH_LEAD, n(p), 96)

    # Part 3 melody (bars 32..47): Everybody together singing the Title theme in full chorus!
    for off, dur, p in TITLE_MEL_A:
        l3.add(128 + off, dur, BRASS_LEAD, n(p), 130, flags=NOTE_OCTAVE_OD)
        l3.add(128 + off, dur, SYNTH_LEAD, n(p), 116)
        l3.add(128 + off, dur, RHODES, n(p), 86)
    for off, dur, p in TITLE_MEL_B:
        l3.add(160 + off, dur, BRASS_LEAD, n(p), 132, flags=NOTE_OCTAVE_OD)
        l3.add(160 + off, dur, SYNTH_LEAD, n(p), 118)
        l3.add(160 + off, dur, CHOIR_OSC, n(p), 88)

    return Piece(24, [l0, l1, l2, l3, l4], on=0x1F, fade=520, lead=0, bpm=120)


def all_special_pieces():
    return [title_evening(), home_last_road(), credits_morning()]
