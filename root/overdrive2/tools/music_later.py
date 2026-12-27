"""Bespoke 48-56 bar cassettes 8..14 for OVERDRIVE 2:
   8. MUSIC_RAIN_GLASS — Rain on Glass: slow jazz-noir shuffle ballad (F minor, 56 bars)
   9. MUSIC_PASS       — Snow Line: crisp double-time alpine synth-folk (B minor/D major, 56 bars)
  10. MUSIC_GALLERY    — Stone Galleries: brisk arcade-rally double-time (A minor, 56 bars)
  11. MUSIC_DROWNED    — Low Tide: spacious half-time ambient dub-ballad (Eb minor, 48 bars)
  12. MUSIC_OLD_ROAD   — Faded Tape: warm 1970s folk-pop shuffle (F major, 56 bars)
  13. MUSIC_RING       — Old Circuit: bright grand-prix touring-car sprint (E major, 56 bars)
  14. MUSIC_SUNRISE    — First Light: choir of warm oscillators at dawn (C major, 56 bars)

Every cassette uses a full multi-section form with a whistleable melody,
contrasting B section, drop-out C breath with a walking bass and one featured
instrument that enters only once, and zero cross-layer minor-second clashes.
"""
from music_theme import (
    Piece, Track, n,
    ANALOG_BASS, SUB_BASS, WARM_PAD, RHODES, NYLON, SYNTH_LEAD,
    ARP_PLUCK, BRASS_LEAD, CHOIR_OSC, GLASS_BELL,
    KICK, SNARE, HAT, RIM_CLAVE, ACID_BASS, ORGAN_SURF, NOTE_OCTAVE_OD,
)


def rain_glass():
    """Cassette 8: Rain on Glass — slow jazz-noir shuffle ballad (4/4 swing, 120 BPM, F minor, 56 bars).
    Once-only instrument: delicate NYLON raindrop guitar solo in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("F2", ["F3", "Ab3", "C4"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("Ab2", ["Eb3", "Ab3", "C4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("F2", ["F3", "Ab3", "C4"]),
        ("Bb1", ["F3", "Bb3", "Db4"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("C2", ["G3", "C4", "E4"]),
    ]
    B_prog = [
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("C2", ["G3", "C4", "Eb4"]),
        ("F2", ["F3", "Ab3", "C4"]),
        ("Bb1", ["F3", "Bb3", "Db4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("Ab2", ["Eb3", "Ab3", "C4"]),
        ("C2", ["G3", "C4", "E4"]),
    ]
    # C (Breath): noir chromatic-ish jazz walk F -> Eb -> Db -> C -> Bb -> Ab -> G -> C
    C_prog = [
        ("F2", ["F3", "Ab3", "C4"]),
        ("Eb2", ["G3", "Bb3", "Eb4"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("Bb1", ["F3", "Bb3", "Db4"]),
        ("Ab1", ["Eb3", "Ab3", "C4"]),
        ("Bb1", ["F3", "Bb3", "Db4"]),
        ("C2", ["G3", "C4", "E4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[1], A_prog[5], A_prog[7]]
    Turn_prog = [A_prog[5], A_prog[6], A_prog[7], A_prog[0]]
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): warm Rhodes raindrop chords on swung beats
        l0.chord(b, 2.3, RHODES, [n(x) for x in ch], 76 if not is_breath else 62, spread=0.06)
        if not is_breath:
            l0.chord(b + 2.67, 1.1, RHODES, [n(ch[1]), n(ch[2])], 62)

        # Layer 1 (Roll): upright walking SUB_BASS (true 4-beat jazz walk in B!) + soft pad
        if is_breath:
            l1.add(b, 3.6, SUB_BASS, n(bass), 146)
            l1.chord(b, 3.8, WARM_PAD, [n(ch[0]), n(ch[2])], 54)
        elif is_b:
            # Jazz walking bass: root -> 3rd/5th -> octave -> 5th
            l1.add(b, 0.95, SUB_BASS, n(bass), 160)
            l1.add(b + 1.0, 0.95, SUB_BASS, n(bass) + 7, 136)
            l1.add(b + 2.0, 0.95, SUB_BASS, n(bass) + 12, 144)
            l1.add(b + 3.0, 0.9, SUB_BASS, n(bass) + 7, 132)
            l1.chord(b, 3.7, WARM_PAD, [n(x) for x in ch], 72)
        else:
            l1.add(b, 1.9, SUB_BASS, n(bass), 158)
            l1.add(b + 2.0, 1.8, SUB_BASS, n(bass) + 7, 132)
            l1.chord(b, 3.7, WARM_PAD, [n(x) for x in ch], 66)

        # Layer 2 (Cruise): triplet shuffle jazz drums (ding-ding-a-ding!)
        if is_breath:
            l2.add(b + 1.0, 0.14, HAT, 68, 42)
            l2.add(b + 3.0, 0.14, HAT, 68, 44)
        elif not is_intro:
            l2.add(b, 0.42, KICK, 46, 138)
            l2.add(b + 2.67, 0.32, KICK, 46, 108)
            l2.add(b + 1.0, 0.35, SNARE, 58, 96)
            l2.add(b + 3.0, 0.35, SNARE, 58, 104)
            for off, ld in ((0.0, 56), (1.0, 64), (1.67, 46), (2.0, 54), (3.0, 64), (3.67, 46)):
                l2.add(b + off, 0.14, HAT, 72 if off in (1.0, 3.0) else 66, ld)
        else:
            for off in (1.0, 3.0):
                l2.add(b + off, 0.14, HAT, 68, 46)

        # Layer 4 (Overdrive): misty night choir + raindrop glass bells
        if not is_intro and not is_breath:
            l4.add(b, 3.7, CHOIR_OSC, n(ch[2]) + 12, 62)
            l4.add(b + 1.67, 0.9, GLASS_BELL, n(ch[1]) + 12, 54)
            l4.add(b + 3.67, 0.3, GLASS_BELL, n(ch[0]) + 12, 48)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.67, "C5"), (1.67, 1.0, "Eb5"), (2.67, 1.3, "F5"),
            (4.0, 2.3, "Ab5"), (6.67, 1.2, "F5"),
            (8.0, 1.67, "Eb5"), (9.67, 1.0, "C5"), (10.67, 1.3, "Ab4"),
            (12.0, 3.0, "Bb4"),
            (16.0, 1.67, "C5"), (17.67, 1.0, "F5"), (18.67, 1.3, "Ab5"),
            (20.0, 2.3, "F5"), (22.67, 1.2, "Db5"),
            (24.0, 2.0, "Ab5"), (26.0, 1.67, "F5"),
            (28.0, 3.2, "E5"),
        ]
        inst = SYNTH_LEAD if lifted else GLASS_BELL
        for off, dur, p in mel:
            l3.add(b0 + off, dur, inst, n(p), 124, flags=NOTE_OCTAVE_OD)
            if lifted:
                l3.add(b0 + off, dur, RHODES, n(p), 78)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.0, "Ab5"), (2.0, 1.67, "F5"),
            (4.0, 2.0, "Bb5"), (6.0, 1.67, "G5"),
            (8.0, 2.3, "G5"), (10.67, 1.2, "Eb5"),
            (12.0, 2.67, "F5"), (14.67, 1.2, "C5"),
            (16.0, 2.0, "Db5"), (18.0, 1.67, "F5"),
            (20.0, 2.0, "G5"), (22.0, 1.67, "Bb5"),
            (24.0, 2.67, "Ab5"), (26.67, 1.2, "Eb5"),
            (28.0, 3.2, "G5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 128 if climax else 120, flags=NOTE_OCTAVE_OD)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — solitary NYLON raindrop guitar solo (appears ONLY here!)
    c_nylon = [
        (0.0, 1.67, "C5"), (1.67, 1.0, "Ab4"), (2.67, 1.3, "F4"),
        (4.0, 2.0, "Bb4"), (6.0, 1.67, "G4"),
        (8.0, 2.0, "Ab4"), (10.0, 1.67, "F4"),
        (12.0, 3.0, "G4"),
        (16.0, 1.67, "F4"), (17.67, 1.0, "Bb4"), (18.67, 1.3, "Db5"),
        (20.0, 2.0, "C5"), (22.0, 1.67, "Ab4"),
        (24.0, 2.0, "Bb4"), (26.0, 1.67, "F4"),
        (28.0, 3.2, "E4"),
    ]
    for off, dur, p in c_nylon:
        l3.add(36 * 4 + off, dur, NYLON, n(p), 118)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "F5"), (2.0, 1.67, "Db5"), (4.0, 2.0, "Ab5"),
                        (6.0, 1.67, "F5"), (8.0, 2.5, "E5"), (12.0, 3.2, "F5")):
        l3.add(52 * 4 + off, dur, GLASS_BELL, n(p), 118)

    return Piece(8, [l0, l1, l2, l3, l4], on=1, fade=420, lead=0, bpm=120)


def pass_snow():
    """Cassette 9: Snow Line — crisp double-time alpine synth-folk (B minor / D major, 56 bars).
    Once-only instrument: intimate RHODES music-box solo in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("B1", ["B3", "D4", "F#4"]),
        ("G2", ["B3", "D4", "G4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("A2", ["A3", "C#4", "E4"]),
        ("B1", ["B3", "D4", "F#4"]),
        ("E2", ["B3", "E4", "G4"]),
        ("G2", ["B3", "D4", "G4"]),
        ("F#2", ["A#3", "C#4", "F#4"]),
    ]
    # B: sunlit D major alpine ridge!
    B_prog = [
        ("D2", ["A3", "D4", "F#4"]),
        ("A2", ["A3", "C#4", "E4"]),
        ("G2", ["B3", "D4", "G4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("E2", ["B3", "E4", "G4"]),
        ("A2", ["A3", "C#4", "E4"]),
        ("G2", ["B3", "D4", "G4"]),
        ("F#2", ["A#3", "C#4", "F#4"]),
    ]
    # C (Breath): high-altitude descent B -> A -> G -> F# -> E -> D -> G -> F#
    C_prog = [
        ("B1", ["B3", "D4", "F#4"]),
        ("A1", ["A3", "C#4", "E4"]),
        ("G1", ["B3", "D4", "G4"]),
        ("F#1", ["A#3", "C#4", "F#4"]),
        ("E2", ["B3", "E4", "G4"]),
        ("D2", ["A3", "D4", "F#4"]),
        ("G2", ["B3", "D4", "G4"]),
        ("F#2", ["A#3", "C#4", "F#4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[1], A_prog[2], A_prog[3]]
    Turn_prog = [A_prog[5], A_prog[6], A_prog[7], A_prog[0]]
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): crystalline snowfall ARP_PLUCK pattern
        if is_breath:
            l0.add(b, 1.8, GLASS_BELL, n(ch[2]) + 12, 62)
        else:
            for k in range(4):
                l0.add(b + k, 0.65, ARP_PLUCK, n(ch[k % 3]) + 12, 74 if k == 0 else 56)

        # Layer 1 (Roll): brisk double-time alpine bass + cold bright pad
        if is_breath:
            l1.add(b, 3.7, SUB_BASS, n(bass), 148)
            l1.chord(b, 3.85, CHOIR_OSC, [n(ch[0]), n(ch[2])], 62)
        else:
            for e in range(8):
                l1.add(b + e * 0.5, 0.38, ANALOG_BASS, n(bass) + (12 if e % 2 == 1 else 0),
                       152 if e % 2 == 0 else 124)
            l1.chord(b, 3.85, WARM_PAD, [n(x) for x in ch], 74 if not is_b else 82)

        # Layer 2 (Cruise): DOUBLE-TIME brisk mountain drums (snare on every offbeat 0.5, 1.5, 2.5, 3.5!)
        if is_breath:
            if i >= 42:
                for q in range(4):
                    l2.add(b + q + 0.5, 0.14, HAT, 74, 58)
        elif not is_intro:
            for q in range(4):
                l2.add(b + q, 0.36, KICK, 48, 164)
                l2.add(b + q + 0.5, 0.28, SNARE, 64, 128 if q % 2 == 1 else 108)
            for s in range(8):
                l2.add(b + s * 0.5, 0.1, HAT, 76 if s % 2 == 1 else 68, 66 if s % 2 == 1 else 44)
        else:
            for s in range(8):
                l2.add(b + s * 0.5, 0.1, HAT, 74, 48)

        # Layer 4 (Overdrive): sparkling high bell counter + alpine choir
        if not is_intro and not is_breath:
            for s in range(8):
                l4.add(b + s * 0.5, 0.35, GLASS_BELL, n(ch[s % 3]) + 12, 62)
            l4.add(b, 3.7, CHOIR_OSC, n(ch[2]) + 12, 74)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.0, "F#5"), (1.0, 0.5, "A5"), (1.5, 0.5, "B5"), (2.0, 2.0, "D6"),
            (4.0, 1.5, "B5"), (5.5, 0.5, "G5"), (6.0, 2.0, "D5"),
            (8.0, 1.5, "F#5"), (9.5, 0.5, "A5"), (10.0, 2.0, "F#5"),
            (12.0, 3.0, "E5"),
            (16.0, 1.0, "D5"), (17.0, 0.5, "F#5"), (17.5, 0.5, "B5"), (18.0, 2.0, "D6"),
            (20.0, 1.5, "B5"), (21.5, 0.5, "G5"), (22.0, 2.0, "E5"),
            (24.0, 1.5, "D5"), (25.5, 0.5, "G5"), (26.0, 2.0, "B5"),
            (28.0, 3.2, "A#5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, GLASS_BELL, n(p), 124, flags=NOTE_OCTAVE_OD)
            if lifted:
                l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 104)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "A5"), (1.5, 0.5, "D6"), (2.0, 2.0, "F#6"),
            (4.0, 1.5, "E6"), (5.5, 0.5, "C#6"), (6.0, 2.0, "A5"),
            (8.0, 1.5, "B5"), (9.5, 0.5, "D6"), (10.0, 2.0, "G5"),
            (12.0, 3.0, "F#5"),
            (16.0, 1.5, "G5"), (17.5, 0.5, "B5"), (18.0, 2.0, "E6"),
            (20.0, 1.5, "C#6"), (21.5, 0.5, "A5"), (22.0, 2.0, "E5"),
            (24.0, 2.0, "B5"), (26.0, 2.0, "G5"),
            (28.0, 3.2, "F#5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 130 if climax else 122, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, GLASS_BELL, n(p), 92)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — delicate RHODES snow-box solo (appears ONLY here!)
    c_rhodes = [
        (0.0, 2.0, "F#5"), (2.0, 2.0, "D5"),
        (4.0, 2.0, "E5"), (6.0, 2.0, "C#5"),
        (8.0, 2.0, "D5"), (10.0, 2.0, "B4"),
        (12.0, 3.2, "C#5"),
        (16.0, 2.0, "B4"), (18.0, 2.0, "E5"),
        (20.0, 2.0, "D5"), (22.0, 2.0, "A4"),
        (24.0, 2.0, "B4"), (26.0, 2.0, "D5"),
        (28.0, 3.2, "C#5"),
    ]
    for off, dur, p in c_rhodes:
        l3.add(36 * 4 + off, dur, RHODES, n(p), 116)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "G5"), (2.0, 2.0, "E5"), (4.0, 2.0, "D5"),
                        (6.0, 2.0, "B4"), (8.0, 2.5, "C#5"), (12.0, 3.2, "B4")):
        l3.add(52 * 4 + off, dur, GLASS_BELL, n(p), 120)

    return Piece(9, [l0, l1, l2, l3, l4], on=1, fade=380, lead=0, bpm=120)


def gallery_hairpins():
    """Cassette 10: Stone Galleries — brisk arcade-rally double-time (4/4, 120 BPM, A minor, 56 bars).
    Once-only instrument: heroic BRASS_LEAD gallery fanfare in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("A2", ["A3", "C4", "E4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("E2", ["G#3", "B3", "E4"]),
        ("A2", ["A3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("E2", ["G#3", "B3", "E4"]),
    ]
    B_prog = [
        ("F2", ["A3", "C4", "F4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("A2", ["A3", "C4", "E4"]),
        ("C3", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("E2", ["G#3", "B3", "E4"]),
        ("E2", ["G#3", "B3", "E4"]),
    ]
    # C (Breath): echoing tunnel descent A -> G -> F -> E -> D -> C -> D -> E
    C_prog = [
        ("A2", ["A3", "C4", "E4"]),
        ("G2", ["G3", "B3", "D4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("E2", ["G#3", "B3", "E4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("E2", ["G#3", "B3", "E4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[0], A_prog[2], A_prog[3]]
    Turn_prog = [A_prog[5], A_prog[6], A_prog[7], A_prog[0]]
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): bouncy Italian-rally ORGAN_SURF offbeat chords
        if is_breath:
            l0.chord(b, 2.5, ORGAN_SURF, [n(ch[0]), n(ch[2])], 56)
        else:
            for off in (0.5, 1.5, 2.5, 3.5):
                l0.chord(b + off, 0.35, ORGAN_SURF, [n(x) for x in ch], 68)

        # Layer 1 (Roll): galloping arcade octave ACID_BASS + driving pad
        if is_breath:
            l1.add(b, 3.7, SUB_BASS, n(bass), 156)
            l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 64)
        else:
            for e in range(8):
                l1.add(b + e * 0.5, 0.36, ACID_BASS, n(bass) + (12 if e % 2 == 1 else 0),
                       160 if e % 2 == 0 else 134)
            l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 74 if not is_b else 82)

        # Layer 2 (Cruise): frantic arcade-rally snare & kick gallop
        if is_breath:
            for q in range(4):
                l2.add(b + q, 0.16, RIM_CLAVE, 74, 84)
            if i >= 42:
                for e in range(8):
                    l2.add(b + e * 0.5, 0.25, SNARE, 62, 76 + (i - 42) * 32 + e * 6)
        elif not is_intro:
            for q in range(4):
                l2.add(b + q, 0.36, KICK, 46, 174)
            l2.add(b + 1.0, 0.34, SNARE, 62, 152)
            l2.add(b + 2.5, 0.28, SNARE, 60, 122)
            l2.add(b + 3.0, 0.34, SNARE, 62, 154)
            for s in range(8):
                l2.add(b + s * 0.5, 0.1, HAT, 74 if s % 2 == 1 else 68, 68 if s % 2 == 1 else 44)
        else:
            for q in range(4):
                l2.add(b + q, 0.36, KICK, 46, 152)

        # Layer 4 (Overdrive): racing 8th ARP_PLUCK + high octave organ lift
        if not is_intro and not is_breath:
            for s in range(8):
                l4.add(b + s * 0.5, 0.28, ARP_PLUCK, n(ch[s % 3]) + 12, 70)
            l4.add(b, 3.6, ORGAN_SURF, n(ch[2]) + 12, 68)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 0.5, "E5"), (0.5, 0.5, "A5"), (1.0, 1.0, "C6"), (2.0, 1.0, "A5"), (3.0, 1.0, "E5"),
            (4.0, 1.5, "G5"), (5.5, 0.5, "B5"), (6.0, 2.0, "D5"),
            (8.0, 1.5, "F5"), (9.5, 0.5, "A5"), (10.0, 2.0, "C5"),
            (12.0, 2.5, "E5"), (14.5, 1.5, "B4"),
            (16.0, 0.5, "A5"), (16.5, 0.5, "C6"), (17.0, 1.0, "E6"), (18.0, 2.0, "C6"),
            (20.0, 1.5, "D6"), (21.5, 0.5, "A5"), (22.0, 2.0, "F5"),
            (24.0, 1.5, "A5"), (25.5, 0.5, "F5"), (26.0, 2.0, "C5"),
            (28.0, 3.2, "E5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 134 if lifted else 126, flags=NOTE_OCTAVE_OD)
            if lifted and off in (0.0, 16.0):
                l3.add(b0 + off, dur, ORGAN_SURF, n(p) - 12, 84)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "A5"), (1.5, 0.5, "C6"), (2.0, 2.0, "F5"),
            (4.0, 1.5, "B5"), (5.5, 0.5, "D6"), (6.0, 2.0, "G5"),
            (8.0, 1.5, "C6"), (9.5, 0.5, "E6"), (10.0, 2.0, "A5"),
            (12.0, 2.0, "G5"), (14.0, 2.0, "E5"),
            (16.0, 1.5, "F5"), (17.5, 0.5, "A5"), (18.0, 2.0, "D6"),
            (20.0, 1.5, "C6"), (21.5, 0.5, "A5"), (22.0, 2.0, "F5"),
            (24.0, 2.0, "E5"), (26.0, 2.0, "G#5"),
            (28.0, 3.2, "B5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 136 if climax else 128, flags=NOTE_OCTAVE_OD)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — dramatic echoing BRASS_LEAD fanfare (appears ONLY here!)
    c_brass = [
        (0.0, 2.5, "A5"), (2.5, 1.5, "E5"),
        (4.0, 2.5, "G5"), (6.5, 1.5, "D5"),
        (8.0, 2.5, "F5"), (10.5, 1.5, "C5"),
        (12.0, 3.2, "E5"),
        (16.0, 2.0, "D5"), (18.0, 2.0, "F5"),
        (20.0, 2.0, "E5"), (22.0, 2.0, "G5"),
        (24.0, 2.0, "F5"), (26.0, 2.0, "A5"),
        (28.0, 3.2, "G#5"),
    ]
    for off, dur, p in c_brass:
        l3.add(36 * 4 + off, dur, BRASS_LEAD, n(p), 126)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "F5"), (2.0, 2.0, "D5"), (4.0, 2.0, "A5"),
                        (6.0, 2.0, "F5"), (8.0, 2.5, "G#5"), (12.0, 3.2, "A5")):
        l3.add(52 * 4 + off, dur, SYNTH_LEAD, n(p), 126)

    return Piece(10, [l0, l1, l2, l3, l4], on=1, fade=360, lead=0, bpm=120)


def drowned_tide():
    """Cassette 11: Low Tide — spacious half-time ambient dub-ballad (Eb minor, 48 bars).
    Once-only instrument: rippling ARP_PLUCK water-drop solo in C (bars 28..35)."""
    bars_n = 48
    beats = bars_n * 4

    A_prog = [
        ("Eb2", ["Eb3", "Gb3", "Bb3"]),
        ("Cb2", ["Eb3", "Gb3", "Cb4"]),
        ("Gb2", ["Db3", "Gb3", "Bb3"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("Eb2", ["Eb3", "Gb3", "Bb3"]),
        ("Ab1", ["Eb3", "Ab3", "Cb4"]),
        ("Cb2", ["Eb3", "Gb3", "Cb4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
    ]
    B_prog = [
        ("Gb2", ["Db3", "Gb3", "Bb3"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("Cb2", ["Eb3", "Gb3", "Cb4"]),
        ("Gb2", ["Db3", "Gb3", "Bb3"]),
        ("Ab1", ["Eb3", "Ab3", "Cb4"]),
        ("Eb2", ["Eb3", "Gb3", "Bb3"]),
        ("Cb2", ["Eb3", "Gb3", "Cb4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
    ]
    # C (Breath): rising tide walk Eb -> F -> Gb -> Ab -> Bb -> Cb -> Db -> Bb
    C_prog = [
        ("Eb2", ["Eb3", "Gb3", "Bb3"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("Gb2", ["Db3", "Gb3", "Bb3"]),
        ("Ab1", ["Eb3", "Ab3", "Cb4"]),
        ("Bb1", ["F3", "Bb3", "Db4"]),
        ("Cb2", ["Eb3", "Gb3", "Cb4"]),
        ("Db2", ["F3", "Ab3", "Db4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[1], A_prog[2], A_prog[7]]
    Turn_prog = [A_prog[5], A_prog[6], A_prog[7], A_prog[0]]
    # 48 bars: Intro(4) A(8) B(8) A'(8) C-Breath(8) B'(8) Turn(4)
    bars = Intro_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 28 <= i < 36
        is_b = (12 <= i < 20) or (36 <= i < 44)

        # Layer 0 (Stand): submerged slow Rhodes wave
        l0.chord(b, 3.6, RHODES, [n(ch[0]), n(ch[2])], 68 if not is_breath else 54, spread=0.12)

        # Layer 1 (Roll): deep tidal SUB_BASS + hollow CHOIR_OSC swell
        l1.add(b, 3.7, SUB_BASS, n(bass), 160 if not is_breath else 142)
        l1.chord(b, 3.85, CHOIR_OSC, [n(x) for x in ch], 74 if not is_breath else 56)

        # Layer 2 (Cruise): spacious HALF-TIME underwater pulse (kick 1, soft rim 3)
        if not is_intro and not is_breath:
            l2.add(b, 0.5, KICK, 42, 146)
            l2.add(b + 2.0, 0.22, RIM_CLAVE, 70, 96 if not is_b else 108)
            for q in range(4):
                l2.add(b + q + 0.5, 0.14, HAT, 64, 40)
        elif is_breath and i % 2 == 0:
            l2.add(b + 2.0, 0.2, RIM_CLAVE, 70, 64)

        # Layer 4 (Overdrive): moonlit water bells + high floating pad
        if not is_intro and not is_breath:
            l4.add(b, 3.7, WARM_PAD, n(ch[2]) + 12, 66)
            l4.add(b + 1.0, 1.5, GLASS_BELL, n(ch[1]) + 12, 60)
            l4.add(b + 3.0, 1.0, GLASS_BELL, n(ch[0]) + 12, 52)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.5, "Bb4"), (2.5, 1.5, "Gb4"),
            (4.0, 2.5, "Eb4"), (6.5, 1.5, "Gb4"),
            (8.0, 2.5, "Bb4"), (10.5, 1.5, "Db5"),
            (12.0, 3.2, "Ab4"),
            (16.0, 2.5, "Gb4"), (18.5, 1.5, "Bb4"),
            (20.0, 2.5, "Cb5"), (22.5, 1.5, "Ab4"),
            (24.0, 2.5, "Gb4"), (26.5, 1.5, "Eb4"),
            (28.0, 3.4, "F4"),
        ]
        inst = SYNTH_LEAD if lifted else RHODES
        for off, dur, p in mel:
            l3.add(b0 + off, dur, inst, n(p) + 12, 118, flags=NOTE_OCTAVE_OD)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.5, "Db5"), (2.5, 1.5, "Bb4"),
            (4.0, 2.5, "Ab4"), (6.5, 1.5, "F4"),
            (8.0, 2.5, "Gb4"), (10.5, 1.5, "Eb4"),
            (12.0, 3.0, "Db4"),
            (16.0, 2.5, "Ab4"), (18.5, 1.5, "Cb5"),
            (20.0, 2.5, "Bb4"), (22.5, 1.5, "Gb4"),
            (24.0, 2.5, "Gb4"), (26.5, 1.5, "Eb4"),
            (28.0, 3.2, "F4"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p) + 12, 124 if climax else 116, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, GLASS_BELL, n(p) + 12, 74)

    add_A(4, False)
    add_B(12, False)
    add_A(20, True)

    # Section C (bars 28..35): THE BREATH — rippling ARP_PLUCK water-drop solo (appears ONLY here!)
    c_drops = [
        (0.0, 1.0, "Bb5"), (1.5, 1.0, "Gb5"), (3.0, 1.0, "Eb5"),
        (4.0, 1.0, "Ab5"), (5.5, 1.0, "F5"), (7.0, 1.0, "Db5"),
        (8.0, 1.0, "Bb5"), (9.5, 1.0, "Gb5"), (11.0, 1.0, "Db5"),
        (12.0, 1.0, "Cb6"), (13.5, 1.0, "Ab5"), (15.0, 1.0, "Eb5"),
        (16.0, 1.0, "Db6"), (17.5, 1.0, "Bb5"), (19.0, 1.0, "F5"),
        (20.0, 1.0, "Cb6"), (21.5, 1.0, "Gb5"), (23.0, 1.0, "Eb5"),
        (24.0, 1.0, "Ab5"), (25.5, 1.0, "F5"), (27.0, 1.0, "Db5"),
        (28.0, 2.5, "Bb5"),
    ]
    for off, dur, p in c_drops:
        l3.add(28 * 4 + off, dur, ARP_PLUCK, n(p), 112)

    add_B(36, True)
    for off, dur, p in ((0.0, 2.5, "Ab5"), (4.0, 2.5, "Gb5"), (8.0, 2.5, "F5"), (12.0, 3.2, "Gb5")):
        l3.add(44 * 4 + off, dur, RHODES, n(p), 110)

    return Piece(11, [l0, l1, l2, l3, l4], on=1, fade=460, lead=0, bpm=120)


def old_road():
    """Cassette 12: Faded Tape — warm 1970s folk-pop shuffle (F major, 56 bars).
    Once-only instrument: nostalgic whistling SYNTH_LEAD solo in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("F2", ["A3", "C4", "F4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("D2", ["A3", "D4", "F4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "E4"]),
    ]
    B_prog = [
        ("D2", ["A3", "D4", "F4"]),
        ("A1", ["A3", "C4", "E4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("F2", ["A3", "C4", "F4"]),
        ("G2", ["G3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "E4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "E4"]),
    ]
    # C (Breath): nostalgic cassette bass walk Bb -> A -> G -> F -> G -> A -> Bb -> C
    C_prog = [
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("A1", ["A3", "C4", "F4"]),
        ("G1", ["G3", "Bb3", "D4"]),
        ("F1", ["A3", "C4", "F4"]),
        ("G1", ["G3", "Bb3", "D4"]),
        ("A1", ["A3", "C4", "E4"]),
        ("Bb1", ["F3", "Bb3", "D4"]),
        ("C2", ["G3", "C4", "E4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[3], A_prog[0], A_prog[7]]
    Turn_prog = [A_prog[3], A_prog[7], A_prog[0], A_prog[7]]
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): warm 1970s acoustic NYLON shuffle strumming!
        if is_breath:
            l0.chord(b, 2.2, NYLON, [n(x) for x in ch], 76, spread=0.05)
        else:
            for off, dur, ld in ((0.0, 0.8, 92), (1.0, 0.55, 76), (1.67, 0.3, 68),
                                 (2.0, 0.8, 86), (3.0, 0.55, 76), (3.67, 0.25, 68)):
                l0.chord(b + off, dur, NYLON, [n(x) for x in ch], ld, spread=0.02)

        # Layer 1 (Roll): buoyant root-5th folk SUB_BASS + warm ORGAN_SURF pad
        if is_breath:
            l1.add(b, 3.6, SUB_BASS, n(bass), 148)
            l1.chord(b, 3.7, WARM_PAD, [n(ch[0]), n(ch[2])], 58)
        else:
            l1.add(b, 1.5, SUB_BASS, n(bass), 162)
            l1.add(b + 1.67, 0.3, SUB_BASS, n(bass) + 7, 122)
            l1.add(b + 2.0, 1.5, SUB_BASS, n(bass) + 7, 146)
            l1.add(b + 3.67, 0.3, SUB_BASS, n(bass), 120)
            l1.chord(b, 3.7, ORGAN_SURF, [n(x) for x in ch], 66 if not is_b else 74)

        # Layer 2 (Cruise): warm shuffle road drums (woody clave in breath!)
        if is_breath:
            l2.add(b + 1.0, 0.16, RIM_CLAVE, 74, 78)
            l2.add(b + 3.0, 0.16, RIM_CLAVE, 74, 82)
        elif not is_intro:
            l2.add(b, 0.4, KICK, 48, 152)
            l2.add(b + 2.0, 0.4, KICK, 48, 144)
            l2.add(b + 1.0, 0.34, SNARE, 60, 118)
            l2.add(b + 3.0, 0.34, SNARE, 60, 124)
            for off, ld in ((0.0, 56), (0.67, 40), (1.0, 62), (1.67, 42),
                            (2.0, 56), (2.67, 40), (3.0, 62), (3.67, 42)):
                l2.add(b + off, 0.12, HAT, 70, ld)
        else:
            l2.add(b + 1.0, 0.16, RIM_CLAVE, 74, 86)
            l2.add(b + 3.0, 0.16, RIM_CLAVE, 74, 86)

        # Layer 4 (Overdrive): golden sunset choir + warm Rhodes sparkles
        if not is_intro and not is_breath:
            l4.add(b, 3.7, CHOIR_OSC, n(ch[2]) + 12, 66)
            l4.add(b + 1.0, 1.2, RHODES, n(ch[1]) + 12, 64)
            l4.add(b + 3.0, 0.9, RHODES, n(ch[0]) + 12, 58)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "C5"), (1.67, 0.33, "A4"), (2.0, 2.0, "F5"),
            (4.0, 1.5, "E5"), (5.67, 0.33, "C5"), (6.0, 2.0, "G5"),
            (8.0, 1.5, "F5"), (9.67, 0.33, "D5"), (10.0, 2.0, "A5"),
            (12.0, 3.0, "F5"),
            (16.0, 1.5, "A5"), (17.67, 0.33, "F5"), (18.0, 2.0, "C5"),
            (20.0, 1.5, "G5"), (21.67, 0.33, "E5"), (22.0, 2.0, "C5"),
            (24.0, 1.5, "D5"), (25.67, 0.33, "F5"), (26.0, 2.0, "Bb5"),
            (28.0, 3.2, "G5"),
        ]
        inst = ORGAN_SURF if lifted else RHODES
        for off, dur, p in mel:
            l3.add(b0 + off, dur, inst, n(p), 124, flags=NOTE_OCTAVE_OD)
            if lifted:
                l3.add(b0 + off, dur, RHODES, n(p), 86)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 2.0, "A5"), (2.0, 1.67, "F5"),
            (4.0, 2.0, "G5"), (6.0, 1.67, "E5"),
            (8.0, 2.0, "F5"), (10.0, 1.67, "D5"),
            (12.0, 2.67, "C5"), (14.67, 1.2, "A4"),
            (16.0, 2.0, "Bb4"), (18.0, 1.67, "D5"),
            (20.0, 2.0, "E5"), (22.0, 1.67, "G5"),
            (24.0, 2.0, "F5"), (26.0, 1.67, "D5"),
            (28.0, 3.2, "E5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, ORGAN_SURF, n(p), 126 if climax else 118, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, RHODES, n(p) + 12, 76)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — nostalgic whistling SYNTH_LEAD (appears ONLY here!)
    c_whistle = [
        (0.0, 2.0, "F5"), (2.0, 1.67, "D5"),
        (4.0, 2.0, "C5"), (6.0, 1.67, "A4"),
        (8.0, 2.0, "Bb4"), (10.0, 1.67, "G4"),
        (12.0, 3.0, "A4"),
        (16.0, 2.0, "Bb4"), (18.0, 1.67, "D5"),
        (20.0, 2.0, "C5"), (22.0, 1.67, "E5"),
        (24.0, 2.0, "F5"), (26.0, 1.67, "D5"),
        (28.0, 3.2, "E5"),
    ]
    for off, dur, p in c_whistle:
        l3.add(36 * 4 + off, dur, SYNTH_LEAD, n(p), 120)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "D5"), (2.0, 1.67, "F5"), (4.0, 2.0, "G5"),
                        (6.0, 1.67, "E5"), (8.0, 2.5, "A5"), (12.0, 3.2, "E5")):
        l3.add(52 * 4 + off, dur, RHODES, n(p), 122)

    return Piece(12, [l0, l1, l2, l3, l4], on=1, fade=400, lead=0, bpm=120)


def old_ring():
    """Cassette 13: Old Circuit — bright European grand-prix sprint (E major, 56 bars).
    Once-only instrument: shimmering GLASS_BELL chicane lap-timer in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("E2", ["E3", "G#3", "B3"]),
        ("B1", ["F#3", "B3", "D#4"]),
        ("C#2", ["E3", "G#3", "C#4"]),
        ("A1", ["E3", "A3", "C#4"]),
        ("E2", ["E3", "G#3", "B3"]),
        ("A1", ["E3", "A3", "C#4"]),
        ("B1", ["F#3", "B3", "D#4"]),
        ("E2", ["E3", "G#3", "B3"]),
    ]
    B_prog = [
        ("A1", ["E3", "A3", "C#4"]),
        ("B1", ["F#3", "B3", "D#4"]),
        ("G#1", ["G#3", "B3", "D#4"]),
        ("C#2", ["E3", "G#3", "C#4"]),
        ("F#2", ["F#3", "A3", "C#4"]),
        ("B1", ["F#3", "B3", "D#4"]),
        ("E2", ["E3", "G#3", "B3"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    # C (Breath): chicane tension walk C# -> B -> A -> G# -> F# -> G# -> A -> B
    C_prog = [
        ("C#2", ["E3", "G#3", "C#4"]),
        ("B1", ["F#3", "B3", "D#4"]),
        ("A1", ["E3", "A3", "C#4"]),
        ("G#1", ["G#3", "B3", "E4"]),
        ("F#1", ["F#3", "A3", "C#4"]),
        ("G#1", ["G#3", "B3", "E4"]),
        ("A1", ["E3", "A3", "C#4"]),
        ("B1", ["F#3", "B3", "D#4"]),
    ]
    Intro_prog = [A_prog[0], A_prog[3], A_prog[6], A_prog[0]]
    Turn_prog = [A_prog[3], A_prog[6], A_prog[0], A_prog[6]]
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): bright touring-car Rhodes chug
        if is_breath:
            l0.chord(b, 2.0, RHODES, [n(ch[0]), n(ch[2])], 62)
        else:
            for q in range(4):
                l0.add(b + q, 0.7, RHODES, n(ch[q % 3]) + 12, 74 if q == 0 else 58)

        # Layer 1 (Roll): energetic driving ANALOG_BASS + warm bright pad
        if is_breath:
            l1.add(b, 3.6, SUB_BASS, n(bass), 156)
            l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 64)
        else:
            for e in range(8):
                step = 7 if e in (4, 5) else (12 if e == 7 else 0)
                l1.add(b + e * 0.5, 0.4, ANALOG_BASS, n(bass) + step, 156 if e % 2 == 0 else 132)
            l1.chord(b, 3.8, WARM_PAD, [n(x) for x in ch], 74 if not is_b else 82)

        # Layer 2 (Cruise): triumphant arcade grand-prix drums
        if is_breath:
            l2.add(b, 0.16, RIM_CLAVE, 78, 86)
            l2.add(b + 2.0, 0.16, RIM_CLAVE, 78, 86)
            if i >= 42:
                for q in range(4):
                    l2.add(b + q, 0.34, SNARE, 62, 92 + (i - 42) * 28 + q * 8)
        elif not is_intro:
            for q in range(4):
                l2.add(b + q, 0.38, KICK, 48, 174)
            l2.add(b + 1.0, 0.36, SNARE, 62, 150)
            l2.add(b + 3.0, 0.36, SNARE, 62, 154)
            for s in range(8):
                l2.add(b + s * 0.5, 0.12, HAT, 74 if s % 2 == 1 else 68, 68 if s % 2 == 1 else 46)
        else:
            for q in range(4):
                l2.add(b + q, 0.36, KICK, 48, 148)

        # Layer 4 (Overdrive): racing 8th arp + soaring choir
        if not is_intro and not is_breath:
            for s in range(8):
                l4.add(b + s * 0.5, 0.3, ARP_PLUCK, n(ch[s % 3]) + 12, 70)
            l4.add(b, 3.7, CHOIR_OSC, n(ch[2]) + 12, 72)

    def add_A(bar0, lifted=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "B5"), (1.5, 0.5, "G#5"), (2.0, 2.0, "E5"),
            (4.0, 1.5, "F#5"), (5.5, 0.5, "B5"), (6.0, 2.0, "D#5"),
            (8.0, 1.5, "G#5"), (9.5, 0.5, "E5"), (10.0, 2.0, "C#5"),
            (12.0, 3.0, "E5"),
            (16.0, 1.5, "B5"), (17.5, 0.5, "E6"), (18.0, 2.0, "G#5"),
            (20.0, 1.5, "A5"), (21.5, 0.5, "C#6"), (22.0, 2.0, "E5"),
            (24.0, 1.5, "F#5"), (25.5, 0.5, "B5"), (26.0, 2.0, "D#5"),
            (28.0, 3.2, "E5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, BRASS_LEAD, n(p), 132 if lifted else 124, flags=NOTE_OCTAVE_OD)
            if lifted:
                l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 96)

    def add_B(bar0, climax=False):
        b0 = bar0 * 4
        mel = [
            (0.0, 1.5, "C#6"), (1.5, 0.5, "A5"), (2.0, 2.0, "E5"),
            (4.0, 1.5, "D#6"), (5.5, 0.5, "B5"), (6.0, 2.0, "F#5"),
            (8.0, 1.5, "B5"), (9.5, 0.5, "G#5"), (10.0, 2.0, "D#5"),
            (12.0, 3.0, "E5"),
            (16.0, 1.5, "A5"), (17.5, 0.5, "C#6"), (18.0, 2.0, "F#5"),
            (20.0, 1.5, "B5"), (21.5, 0.5, "D#6"), (22.0, 2.0, "F#5"),
            (24.0, 2.0, "G#5"), (26.0, 2.0, "B5"),
            (28.0, 3.2, "F#5"),
        ]
        for off, dur, p in mel:
            l3.add(b0 + off, dur, SYNTH_LEAD, n(p), 136 if climax else 128, flags=NOTE_OCTAVE_OD)
            if climax:
                l3.add(b0 + off, dur, BRASS_LEAD, n(p) - 12, 86)

    add_A(4, False)
    add_A(12, True)
    add_B(20, False)
    add_A(28, False)

    # Section C (bars 36..43): THE BREATH — sparkling GLASS_BELL lap-timer solo (appears ONLY here!)
    c_bells = [
        (0.0, 1.0, "G#5"), (1.0, 1.0, "E5"), (2.0, 1.0, "C#5"), (3.0, 1.0, "E5"),
        (4.0, 1.0, "F#5"), (5.0, 1.0, "D#5"), (6.0, 1.0, "B4"), (7.0, 1.0, "D#5"),
        (8.0, 1.0, "E5"), (9.0, 1.0, "C#5"), (10.0, 1.0, "A4"), (11.0, 1.0, "C#5"),
        (12.0, 2.0, "E5"), (14.0, 2.0, "B5"),
        (16.0, 1.0, "A5"), (17.0, 1.0, "F#5"), (18.0, 1.0, "C#5"), (19.0, 1.0, "F#5"),
        (20.0, 1.0, "G#5"), (21.0, 1.0, "E5"), (22.0, 1.0, "B4"), (23.0, 1.0, "E5"),
        (24.0, 1.0, "A5"), (25.0, 1.0, "E5"), (26.0, 1.0, "C#5"), (27.0, 1.0, "E5"),
        (28.0, 3.2, "B5"),
    ]
    for off, dur, p in c_bells:
        l3.add(36 * 4 + off, dur, GLASS_BELL, n(p), 118)

    add_B(44, True)
    for off, dur, p in ((0.0, 2.0, "A5"), (2.0, 2.0, "E5"), (4.0, 2.0, "F#5"),
                        (6.0, 2.0, "D#5"), (8.0, 2.5, "G#5"), (12.0, 3.2, "B5")):
        l3.add(52 * 4 + off, dur, BRASS_LEAD, n(p), 126)

    return Piece(13, [l0, l1, l2, l3, l4], on=1, fade=360, lead=0, bpm=120)


def sunrise_choir():
    """Cassette 14: First Light — choir of warm oscillators at sunrise (C major, 56 bars).
    Once-only instrument: pure morning-dew NYLON guitar solo in C (bars 36..43)."""
    bars_n = 56
    beats = bars_n * 4

    A_prog = [
        ("C2", ["C4", "E4", "G4", "C5"], "G5"),
        ("C2", ["C4", "E4", "G4", "C5"], "A5"),
        ("A1", ["A3", "C4", "E4", "G4"], "E5"),
        ("A1", ["A3", "C4", "E4", "A4"], "G5"),
        ("F2", ["A3", "C4", "F4", "A4"], "C6"),
        ("G2", ["B3", "D4", "G4", "B4"], "B5"),
        ("C2", ["C4", "E4", "G4", "C5"], "G5"),
        ("G2", ["B3", "D4", "G4", "D5"], "A5"),
    ]
    B_prog = [
        ("F2", ["A3", "C4", "F4", "C5"], "A5"),
        ("G2", ["B3", "D4", "G4", "B4"], "B5"),
        ("E2", ["G3", "B3", "E4", "B4"], "G5"),
        ("A1", ["A3", "C4", "E4", "A4"], "E5"),
        ("D2", ["A3", "D4", "F4", "A4"], "F5"),
        ("G2", ["B3", "D4", "G4", "B4"], "G5"),
        ("C2", ["C4", "E4", "G4", "C5"], "C6"),
        ("G2", ["B3", "D4", "G4", "B4"], "G5"),
    ]
    # C (Breath): luminous stepwise dawn walk C -> B -> A -> G -> F -> E -> D -> G
    C_prog = [
        ("C2", ["C4", "E4", "G4"], "E5"),
        ("B1", ["B3", "D4", "G4"], "D5"),
        ("A1", ["A3", "C4", "E4"], "C5"),
        ("G1", ["G3", "B3", "D4"], "B4"),
        ("F1", ["A3", "C4", "F4"], "A4"),
        ("E1", ["G3", "C4", "E4"], "G4"),
        ("D2", ["A3", "D4", "F4"], "A4"),
        ("G2", ["B3", "D4", "G4"], "B4"),
    ]
    Intro_prog = [A_prog[0], A_prog[2], A_prog[4], A_prog[5]]
    Turn_prog = [B_prog[4], B_prog[5], A_prog[0], A_prog[7]]
    bars = Intro_prog + A_prog + A_prog + B_prog + A_prog + C_prog + B_prog + Turn_prog
    assert len(bars) == bars_n

    l0 = Track(beats, again_beats=16)
    l1 = Track(beats, again_beats=16)
    l2 = Track(beats, again_beats=16)
    l3 = Track(beats, again_beats=16)
    l4 = Track(beats, again_beats=16)

    for i, (bass, ch, top) in enumerate(bars):
        b = i * 4
        is_intro = i < 4
        is_breath = 36 <= i < 44
        is_b = (20 <= i < 28) or (44 <= i < 52)

        # Layer 0 (Stand): pure warm oscillator choir duo
        l0.chord(b, 3.85, CHOIR_OSC, [n(ch[0]), n(ch[2])], 62 if not is_breath else 48)

        # Layer 1 (Roll): deep warm dawn SUB_BASS + full 4-part oscillator choir
        l1.add(b, 3.75, SUB_BASS, n(bass), 156 if not is_breath else 138)
        l1.chord(b, 3.85, CHOIR_OSC, [n(x) for x in ch], 74 if not is_breath else 52)

        # Layer 2 (Cruise): gentle morning heartbeat pulse (completely silent in C breath!)
        if not is_intro and not is_breath:
            l2.add(b, 0.45, KICK, 48, 138)
            l2.add(b + 2.0, 0.45, KICK, 48, 128)
            l2.add(b + 3.0, 0.35, SNARE, 60, 88 if not is_b else 102)
            for e in range(8):
                l2.add(b + e * 0.5, 0.14, HAT, 68, 46 if e % 2 == 0 else 30)

        # Layer 3 (Fast): soaring soprano choir melody (except C = pure NYLON dawn solo!)
        if not is_intro and not is_breath:
            l3.add(b, 2.8, CHOIR_OSC, n(top), 118 if not is_b else 128, flags=NOTE_OCTAVE_OD)
            l3.add(b + 2.5, 1.35, SYNTH_LEAD, n(ch[2]) + 12, 102)

        # Layer 4 (Overdrive): golden brass dawn glow + morning glass bells
        if not is_intro and not is_breath:
            l4.chord(b, 3.8, BRASS_LEAD, [n(ch[1]) + 12, n(ch[2]) + 12], 68 if not is_b else 78)
            for q in range(4):
                l4.add(b + q, 0.75, GLASS_BELL, n(ch[q % len(ch)]) + 12, 54)

    # Section C (bars 36..43): THE BREATH — pure morning-dew NYLON solo (appears ONLY here!)
    c_nylon = [
        (0.0, 1.5, "G5"), (1.5, 1.0, "E5"), (2.5, 1.5, "C5"),
        (4.0, 1.5, "G5"), (5.5, 1.0, "D5"), (6.5, 1.5, "B4"),
        (8.0, 1.5, "E5"), (9.5, 1.0, "C5"), (10.5, 1.5, "A4"),
        (12.0, 3.0, "D5"),
        (16.0, 1.5, "C5"), (17.5, 1.0, "A4"), (18.5, 1.5, "F4"),
        (20.0, 1.5, "C5"), (21.5, 1.0, "G4"), (22.5, 1.5, "E4"),
        (24.0, 1.5, "A4"), (25.5, 1.0, "D5"), (26.5, 1.5, "F5"),
        (28.0, 3.2, "G5"),
    ]
    for off, dur, p in c_nylon:
        l3.add(36 * 4 + off, dur, NYLON, n(p), 118)

    return Piece(14, [l0, l1, l2, l3, l4], on=1, fade=480, lead=0, bpm=120)


def all_later_cassettes():
    return [
        rain_glass(), pass_snow(), gallery_hairpins(),
        drowned_tide(), old_road(), old_ring(), sunrise_choir(),
    ]
